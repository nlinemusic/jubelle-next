"""Independent recount of a candidate's span and longest type-1 stretch
(SPEC-906 v0.10 R-137 Rules, R-138; R-145 D4: "it verifies the tooling's
automated span and longest type-1 measurements").

Written for T-M01-04t from the specification text only (R-70 normalisation,
R-137 Rules: span and type-1 match), so that the check of case 10 does not
share a code path with the scanner: this module imports nothing from
tools/simscan or tools/blindset. It has its own lexer, its own reading of
the region and its own longest-common-run routine. Its inputs are what a
reviewer sees: our file's text, the region as the review packet states it
(first and last line, and for a token region the line and column of the
first and last token), the lane, and the text of each matched corpus file.

Definitions used (R-70, R-137 Rules):

* tokens: per language; whitespace, layout and comments removed; C and C++
  preprocessor lines are tokenised like other lines; macros not expanded;
* span: the number of tokens of our file from the first to the last token
  of the region, gaps included; for a comment candidate (L-TXT) the number
  of tokens of the matched comment words read as plain text;
* type-1 stretch: the longest run of consecutive tokens of our region that
  is identical, token for token and before identifiers and literals are
  replaced by class tokens, to consecutive tokens of one matched corpus
  file; for a comment candidate it is measured over the code tokens on the
  candidate's lines.
"""
import re

CPP_EXT = (".c", ".h", ".cc", ".cpp", ".cxx", ".hpp", ".hh", ".hxx", ".ipp", ".inl")
PY_EXT = (".py", ".pyi")

# C++ punctuators ([lex.operators]), longest first, so that the longest
# match is taken.
_CPP_PUNCT = sorted(set("""
%:%: ... ->* <=> <<= >>= :: -> ++ -- << >> <= >= == != && || += -= *= /= %= &= |= ^= .* ## <: :> <% %> %:
{ } [ ] ( ) ; : ? . ~ ! + - * / % ^ & | = < > , #
""".split()), key=len, reverse=True)
_PY_PUNCT = sorted(set("""
**= //= >>= <<= ... -> := ** // == != <= >= << >> += -= *= /= %= &= |= ^= @=
( ) [ ] { } , : ; . @ = + - * / % & | ^ ~ < > !
""".split()), key=len, reverse=True)

_IDENT = re.compile(r"[A-Za-z_$\u0080-\U0010ffff][A-Za-z0-9_$\u0080-\U0010ffff]*")
_CPP_NUMBER = re.compile(r"\.?[0-9](?:[eEpP][+-]|'[0-9A-Za-z_]|[0-9A-Za-z_.])*")
_STR_PREFIX = re.compile(r"(?:u8|u|U|L)?(?=[\"'])")
_RAW_PREFIX = re.compile(r"(?:u8|u|U|L)?R\"([^ ()\\\t\v\f\n]{0,16})\(")
_PY_STR_PREFIX = re.compile(r"(?i)(?:rb|br|fr|rf|r|b|f|u)?(?=[\"'])")
_PY_NUMBER = re.compile(r"(?:0[xXoObB][0-9a-fA-F_]+|(?:[0-9][0-9_]*\.?[0-9_]*|\.[0-9][0-9_]*)(?:[eE][+-]?[0-9_]+)?[jJ]?)")


class Token:
    __slots__ = ("text", "line", "col")

    def __init__(self, text, line, col):
        self.text, self.line, self.col = text, line, col

    def __repr__(self):
        return f"Token({self.text!r}, {self.line}, {self.col})"


def language(path):
    p = path.lower()
    if p.endswith(CPP_EXT):
        return "cpp"
    if p.endswith(PY_EXT):
        return "python"
    return None


class _Reader:
    def __init__(self, text):
        self.s, self.i, self.line, self.bol = text, 0, 1, 0

    def col(self):
        return self.i - self.bol + 1

    def step(self, n):
        chunk = self.s[self.i:self.i + n]
        nl = chunk.count("\n")
        if nl:
            self.line += nl
            self.bol = self.i + chunk.rindex("\n") + 1
        self.i += n


def _after_include(toks, line):
    """Whether the tokens so far on this line are '#' and 'include' (or
    'include_next' or 'import') at the start of a preprocessor line."""
    if len(toks) < 2:
        return False
    a, b = toks[-2], toks[-1]
    return (a.text in ("#", "%:") and a.line == line == b.line and b.text in ("include", "include_next", "import")
            and (len(toks) == 2 or toks[-3].line < line))


def lex_cpp(text):
    """(code tokens, comments) of C or C++ source. comments: [(first line,
    last line, body text without the comment markers)]."""
    r, toks, comments = _Reader(text), [], []
    s = text
    while r.i < len(s):
        c = s[r.i]
        if c in " \t\r\f\v\n":
            r.step(1)
            continue
        if c == "\\" and s.startswith("\\\n", r.i):
            r.step(2)
            continue
        if s.startswith("//", r.i):
            j = r.i
            while True:
                e = s.find("\n", j)
                e = len(s) if e < 0 else e
                if e > j and s[e - 1] == "\\" and e < len(s):
                    j = e + 1
                    continue
                break
            line = r.line
            comments.append((line, line + s.count("\n", r.i, e), s[r.i + 2:e]))
            r.step(e - r.i)
            continue
        if s.startswith("/*", r.i):
            e = s.find("*/", r.i + 2)
            e = len(s) if e < 0 else e + 2
            line = r.line
            comments.append((line, line + s.count("\n", r.i, e), s[r.i + 2:max(r.i + 2, e - 2)]))
            r.step(e - r.i)
            continue
        line, col = r.line, r.col()
        if c == "<" and _after_include(toks, line):
            e = s.find(">", r.i)
            nl = s.find("\n", r.i)
            if e > 0 and (nl < 0 or e < nl):
                toks.append(Token(s[r.i:e + 1], line, col))  # a header-name is one token ([lex.header])
                r.step(e + 1 - r.i)
                continue
        m = _RAW_PREFIX.match(s, r.i)
        if m:
            end = s.find(")" + m.group(1) + "\"", m.end())
            end = len(s) if end < 0 else end + len(m.group(1)) + 2
            toks.append(Token(s[r.i:end], line, col))
            r.step(end - r.i)
            continue
        m = _STR_PREFIX.match(s, r.i)
        if m and (m.end() > r.i or c in "\"'"):
            q = s[m.end()]
            j = m.end() + 1
            while j < len(s) and s[j] != q and s[j] != "\n":
                j += 2 if s[j] == "\\" else 1
            j = min(j + 1, len(s))
            toks.append(Token(s[r.i:j], line, col))
            r.step(j - r.i)
            continue
        m = _CPP_NUMBER.match(s, r.i)
        if m:
            toks.append(Token(m.group(0), line, col))
            r.step(m.end() - r.i)
            continue
        m = _IDENT.match(s, r.i)
        if m:
            toks.append(Token(m.group(0), line, col))
            r.step(m.end() - r.i)
            continue
        for p in _CPP_PUNCT:
            if s.startswith(p, r.i):
                toks.append(Token(p, line, col))
                r.step(len(p))
                break
        else:
            toks.append(Token(c, line, col))
            r.step(1)
    return toks, comments


def lex_python(text):
    r, toks, comments = _Reader(text), [], []
    s = text
    while r.i < len(s):
        c = s[r.i]
        if c in " \t\r\f\v\n" or s.startswith("\\\n", r.i):
            r.step(2 if c == "\\" else 1)
            continue
        if c == "#":
            e = s.find("\n", r.i)
            e = len(s) if e < 0 else e
            comments.append((r.line, r.line, s[r.i + 1:e]))
            r.step(e - r.i)
            continue
        line, col = r.line, r.col()
        m = _PY_STR_PREFIX.match(s, r.i)
        if m and m.end() < len(s) and s[m.end()] in "\"'":
            q = s[m.end()]
            triple = s.startswith(q * 3, m.end())
            j = m.end() + (3 if triple else 1)
            while j < len(s):
                if s[j] == "\\":
                    j += 2
                    continue
                if triple and s.startswith(q * 3, j):
                    j += 3
                    break
                if not triple and (s[j] == q or s[j] == "\n"):
                    j += 1
                    break
                j += 1
            toks.append(Token(s[r.i:j], line, col))
            r.step(j - r.i)
            continue
        m = _PY_NUMBER.match(s, r.i)
        if m and m.end() > r.i and (c.isdigit() or (c == "." and r.i + 1 < len(s) and s[r.i + 1].isdigit())):
            toks.append(Token(m.group(0), line, col))
            r.step(m.end() - r.i)
            continue
        m = _IDENT.match(s, r.i)
        if m:
            toks.append(Token(m.group(0), line, col))
            r.step(m.end() - r.i)
            continue
        for p in _PY_PUNCT:
            if s.startswith(p, r.i):
                toks.append(Token(p, line, col))
                r.step(len(p))
                break
        else:
            toks.append(Token(c, line, col))
            r.step(1)
    return toks, comments


def lex(path, text):
    lang = language(path)
    if lang == "cpp":
        return lex_cpp(text)
    if lang == "python":
        return lex_python(text)
    raise ValueError(f"recount: no lexer for {path}")


def plain_words(text):
    """Comment words read as code text without literals: a word (a letter or
    underscore followed by letters, digits and underscores) is one token, a
    number in the pp-number sense (a digit followed by letters, digits,
    underscores and dots, so '7.' is one token) is one token, punctuation is
    read by the C++ punctuator rule (longest match, so '...' is one token),
    a quote opens no literal, and every other visible character is one
    token."""
    punct = "|".join(re.escape(p) for p in _CPP_PUNCT)
    return re.findall(r"[A-Za-z_][A-Za-z0-9_]*|[0-9][A-Za-z0-9_.]*|" + punct + r"|[^\sA-Za-z0-9_]", text)


def longest_run(a, b):
    """Longest run of consecutive equal items shared by a and b, by a
    diagonal scan: for every offset of b against a, the longest run of
    equal aligned items (O(len(a) x len(b)), no table)."""
    best = 0
    n, m = len(a), len(b)
    for d in range(-(m - 1), n):
        run = 0
        i, j = max(0, d), max(0, -d)
        while i < n and j < m:
            if a[i] == b[j]:
                run += 1
                if run > best:
                    best = run
            else:
                run = 0
            i += 1
            j += 1
    return best


def region_tokens(tokens, region):
    """The tokens of our region. region: {'first': [line, col] or line,
    'last': [line, col] or line}; a line alone means whole lines."""
    f, l = region["first"], region["last"]
    if isinstance(f, (list, tuple)):
        lo, hi = (f[0], f[1]), (l[0], l[1])
        return [t for t in tokens if lo <= (t.line, t.col) <= hi]
    return [t for t in tokens if f <= t.line <= l]


def recount(path, text, lane, region, corpus_files):
    """{'span': n, 'type1': n} for a candidate, from our file's text, the
    region as stated in the packet and the matched corpus files
    [(path, text)]."""
    toks, comments = lex(path, text)
    ours = region_tokens(toks, region)
    first = region["first"][0] if isinstance(region["first"], (list, tuple)) else region["first"]
    last = region["last"][0] if isinstance(region["last"], (list, tuple)) else region["last"]
    if lane == "L-TXT":
        words = []
        for a, b, body in comments:
            if a >= first and b <= last:
                words += plain_words(body)
        span = len(words)
        ours = [t for t in toks if first <= t.line <= last]
    else:
        span = len(ours)
    mine = [t.text for t in ours]
    type1 = 0
    for cpath, ctext in corpus_files:
        theirs = [t.text for t in lex(cpath, ctext)[0]]
        type1 = max(type1, longest_run(mine, theirs))
    return {"span": span, "type1": type1}


_REGION = re.compile(r"^- Region, our side: line (\d+)(?: column (\d+))? to line (\d+)(?: column (\d+))?", re.M)


def region_of_packet(packet_text):
    """The region as a review packet states it (dryrun.render_item's
    'Region, our side' line)."""
    m = _REGION.search(packet_text)
    if not m:
        raise ValueError("recount: the packet states no region")
    a, ca, b, cb = m.groups()
    if ca and cb:
        return {"first": [int(a), int(ca)], "last": [int(b), int(cb)]}
    return {"first": int(a), "last": int(b)}
