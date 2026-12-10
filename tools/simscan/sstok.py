"""Tokenizers of the similarity scanner (SPEC-906-R-70, R-73, R-74, R-75).

Each tokenizer turns one source file into a Lexed value:
  tokens  normalised code tokens (Tok), each with its line and column in the file;
  texts   comment and string runs for L-TXT, as lists of (word, line);
  idents  raw identifiers with their lines, for L-ID;
  opaque  lines that lie inside a multi-line comment or string (not a safe
          place to insert a canary, R-106).

Normalisation (R-70): identifiers become ID, numeric literals NUM, string
literals STR, character literals CHR; keywords, operators and punctuation stay
as written; whitespace, layout and comments are dropped (comments go to the
texts list); macros are not expanded.

Languages: C and C++ (with preprocessor lines), Python, CMake, shell, batch,
JSON, XML; Markdown (code in fenced blocks only; prose goes to L-TXT); plain
text (L-TXT only); anything else through a generic C-like tokenizer.
Python 3 standard library only.
"""
import keyword
import os
import re

ID, NUM, STR, CHR = "ID", "NUM", "STR", "CHR"


class Tok:
    __slots__ = ("norm", "text", "line", "col")

    def __init__(self, norm, text, line, col):
        self.norm, self.text, self.line, self.col = norm, text, line, col

    def __repr__(self):
        return f"Tok({self.norm!r}, {self.text!r}, {self.line}, {self.col})"


class Lexed:
    __slots__ = ("lang", "tokens", "texts", "idents", "opaque", "line_count")

    def __init__(self, lang):
        self.lang = lang
        self.tokens = []
        self.texts = []
        self.idents = []
        self.opaque = set()
        self.line_count = 0


CPP_KEYWORDS = frozenset("""
alignas alignof and and_eq asm auto bitand bitor bool break case catch char char8_t char16_t
char32_t class compl concept const consteval constexpr constinit const_cast continue co_await
co_return co_yield decltype default delete do double dynamic_cast else enum explicit export
extern false float for friend goto if inline int long mutable namespace new noexcept not not_eq
nullptr operator or or_eq private protected public register reinterpret_cast requires return
short signed sizeof static static_assert static_cast struct switch template this thread_local
throw true try typedef typeid typename union unsigned using virtual void volatile wchar_t while
xor xor_eq final override import module
""".split())

# [confirm] SPEC-906-R-70 against R-103 and T-CAL-2: R-70 keeps keywords as
# written, but a copy that changes a built-in type throughout ("float" to
# "double") then escapes L-TOK wherever that type is dense. Built-in
# arithmetic type keywords are therefore normalised to the class token TYPE,
# as identifiers are to ID. The calibration record reports recall both ways.
TYPE = "TYPE"
CPP_BUILTIN_TYPES = frozenset("""
bool char char8_t char16_t char32_t wchar_t short int long float double signed unsigned
""".split())
TYPE_CLASS = True

PP_DIRECTIVES = frozenset("""
include define undef if ifdef ifndef elif elifdef elifndef else endif line error warning pragma
import include_next
""".split())

CMAKE_KEYWORDS = frozenset("""
add_compile_definitions add_compile_options add_custom_command add_custom_target add_dependencies
add_executable add_library add_subdirectory add_test cmake_minimum_required configure_file
else elseif endforeach endfunction endif endmacro endwhile enable_testing file find_package
foreach function get_filename_component if include include_directories install list macro
message option project return set set_property set_target_properties string target_compile_definitions
target_compile_features target_compile_options target_include_directories target_link_libraries
target_sources while unset math break continue cmake_parse_arguments execute_process
""".split())

SHELL_KEYWORDS = frozenset("""
if then else elif fi for while until do done case esac function in select time return exit
local export readonly set shift echo printf read cd test break continue
""".split())

BATCH_KEYWORDS = frozenset("""
if else for in do goto call set echo exit setlocal endlocal not exist defined errorlevel
equ neq lss leq gtr geq pushd popd shift
""".split())

PY_KEYWORDS = frozenset(keyword.kwlist) | frozenset(getattr(keyword, "softkwlist", []))

CPP_OPS = sorted("""
>>= <<= <=> ->* ... :: -> ++ -- << >> <= >= == != && || += -= *= /= %= &= |= ^= .* ##
""".split(), key=len, reverse=True)
PY_OPS = sorted("""
**= //= >>= <<= ... -> := ** // == != <= >= << >> += -= *= /= %= &= |= ^= @=
""".split(), key=len, reverse=True)

RE_WS = re.compile(r"[ \t\r\f\v]+")
RE_IDENT = re.compile(r"[^\W\d]\w*|\$\w*")
RE_PPNUM = re.compile(r"\.?\d(?:[eEpP][+-]|'[0-9A-Za-z_]|[0-9A-Za-z_.])*")
RE_CPP_STR = re.compile(r'(?:u8|u|U|L)?"(?:[^"\\\n]|\\.)*"?')
RE_CPP_CHR = re.compile(r"(?:u8|u|U|L)?'(?:[^'\\\n]|\\.)*'?")
RE_CPP_RAW = re.compile(r'(?:u8|u|U|L)?R"([^ ()\\\t\v\f\n]{0,16})\(')
RE_PY_STR_START = re.compile(r"(?i)(?:rb|br|fr|rf|r|b|f|u)?('''|\"\"\"|'|\")")
RE_PY_NUM = re.compile(r"(?:0[xX][0-9a-fA-F_]+|0[oO][0-7_]+|0[bB][01_]+|(?:\d[\d_]*\.?[\d_]*|\.\d[\d_]*)(?:[eE][+-]?\d[\d_]*)?[jJ]?)")
RE_GEN_NUM = re.compile(r"\d[\w.]*")

TEXT_EXT = {".md": "markdown", ".markdown": "markdown", ".txt": "text", ".rst": "text"}
LANG_BY_EXT = {
    ".c": "cpp", ".h": "cpp", ".cc": "cpp", ".cpp": "cpp", ".cxx": "cpp", ".hpp": "cpp", ".hh": "cpp",
    ".hxx": "cpp", ".ipp": "cpp", ".inl": "cpp", ".mm": "cpp", ".m": "cpp",
    ".py": "python", ".pyi": "python",
    ".cmake": "cmake",
    ".sh": "shell", ".bash": "shell",
    ".bat": "batch", ".cmd": "batch",
    ".json": "json",
    ".xml": "xml", ".musicxml": "xml", ".svg": "xml", ".xsd": "xml", ".plist": "xml",
    ".yml": "yaml", ".yaml": "yaml", ".toml": "yaml", ".ini": "yaml",
}
LANG_BY_EXT.update(TEXT_EXT)


def language_of(path):
    name = os.path.basename(path)
    if name == "CMakeLists.txt":
        return "cmake"
    ext = os.path.splitext(name)[1].lower()
    return LANG_BY_EXT.get(ext, "generic")


def _words_with_lines(text, first_line):
    """Splits comment or string text into (word, line) pairs."""
    out = []
    line = first_line
    for part in re.split(r"(\n)", text):
        if part == "\n":
            line += 1
            continue
        for w in part.split():
            out.append((w, line))
    return out


def _strip_block_comment(body):
    lines = body.split("\n")
    return "\n".join(re.sub(r"^\s*\*+(?!/)", "", ln) for ln in lines)


class _Cursor:
    """Walks a source string keeping line and column (1-based)."""

    def __init__(self, src):
        self.src = src
        self.i = 0
        self.line = 1
        self.bol = 0  # index of the start of the current line
        self.n = len(src)

    @property
    def col(self):
        return self.i - self.bol + 1

    def advance(self, k):
        seg = self.src[self.i:self.i + k]
        nl = seg.count("\n")
        if nl:
            self.line += nl
            self.bol = self.i + seg.rfind("\n") + 1
        self.i += k
        return seg


def _add_comment(lx, comments, text, line_first, line_last, same_line_code):
    """Adds a comment; consecutive whole-line comments merge into one run."""
    words = _words_with_lines(text, line_first)
    if not words:
        return
    if (comments and not same_line_code and comments[-1][2]
            and comments[-1][1] == line_first - 1):
        comments[-1][0].extend(words)
        comments[-1][1] = line_last
    else:
        comments.append([words, line_last, not same_line_code])


def lex_cpp(src):
    lx = Lexed("cpp")
    c = _Cursor(src)
    comments = []
    line_has_code = False
    pp_line = False         # inside a preprocessor directive
    pp_tokens = 0
    pp_include = False
    cur_line = 1
    while c.i < c.n:
        if c.line != cur_line:
            cur_line = c.line
            line_has_code = False
        ch = src[c.i]
        if ch == "\n":
            c.advance(1)
            pp_line = False
            continue
        m = RE_WS.match(src, c.i)
        if m:
            c.advance(m.end() - c.i)
            continue
        if ch == "\\" and src.startswith("\\\n", c.i):
            c.advance(2)
            continue
        if src.startswith("//", c.i):
            end = src.find("\n", c.i)
            end = c.n if end < 0 else end
            line = c.line
            text = c.advance(end - c.i)[2:]
            _add_comment(lx, comments, text, line, line, line_has_code)
            continue
        if src.startswith("/*", c.i):
            end = src.find("*/", c.i + 2)
            end = c.n if end < 0 else end + 2
            l0 = c.line
            body = c.advance(end - c.i)
            body = body[2:-2] if body.endswith("*/") else body[2:]
            l1 = c.line
            for ln in range(l0 + 1, l1 + 1):
                lx.opaque.add(ln)
            _add_comment(lx, comments, _strip_block_comment(body), l0, l1, line_has_code)
            continue
        line, col = c.line, c.col
        if ch == "#" and not line_has_code:
            c.advance(1)
            lx.tokens.append(Tok("#", "#", line, col))
            line_has_code = True
            pp_line, pp_tokens, pp_include = True, 0, False
            continue
        if pp_include and ch == "<":
            end = src.find(">", c.i)
            nl = src.find("\n", c.i)
            if end > 0 and (nl < 0 or end < nl):
                text = c.advance(end + 1 - c.i)
                lx.tokens.append(Tok(STR, text, line, col))
                pp_include = False
                continue
        m = RE_CPP_RAW.match(src, c.i)
        if m:
            close = ")" + m.group(1) + '"'
            end = src.find(close, m.end())
            end = c.n if end < 0 else end + len(close)
            text = c.advance(end - c.i)
            for ln in range(line + 1, c.line + 1):
                lx.opaque.add(ln)
            body = text[m.end() - m.start():-len(close)] if text.endswith(close) else text
            lx.tokens.append(Tok(STR, text, line, col))
            lx.texts.append(_words_with_lines(body, line))
            line_has_code = True
            continue
        if ch.isdigit() or (ch == "." and c.i + 1 < c.n and src[c.i + 1].isdigit()):
            m = RE_PPNUM.match(src, c.i)
            text = c.advance(m.end() - c.i)
            lx.tokens.append(Tok(NUM, text, line, col))
            line_has_code = True
            continue
        m = RE_CPP_STR.match(src, c.i)
        if m:
            text = c.advance(m.end() - c.i)
            lx.tokens.append(Tok(STR, text, line, col))
            body = text[text.find('"') + 1:]
            body = body[:-1] if body.endswith('"') else body
            lx.texts.append(_words_with_lines(body, line))
            line_has_code = True
            pp_include = False
            continue
        m = RE_CPP_CHR.match(src, c.i)
        if m:
            text = c.advance(m.end() - c.i)
            lx.tokens.append(Tok(CHR, text, line, col))
            line_has_code = True
            continue
        m = RE_IDENT.match(src, c.i)
        if m:
            text = c.advance(m.end() - c.i)
            if pp_line and pp_tokens == 0 and text in PP_DIRECTIVES:
                lx.tokens.append(Tok(text, text, line, col))
                pp_include = text in ("include", "import", "include_next")
            elif text in CPP_KEYWORDS:
                norm = TYPE if TYPE_CLASS and text in CPP_BUILTIN_TYPES else text
                lx.tokens.append(Tok(norm, text, line, col))
            else:
                lx.tokens.append(Tok(ID, text, line, col))
                lx.idents.append((text, line))
            pp_tokens += 1
            line_has_code = True
            continue
        for op in CPP_OPS:
            if src.startswith(op, c.i):
                break
        else:
            op = ch
        c.advance(len(op))
        lx.tokens.append(Tok(op, op, line, col))
        pp_tokens += 1
        line_has_code = True
    lx.texts.extend(cm[0] for cm in comments)
    lx.line_count = src.count("\n") + (0 if src.endswith("\n") or not src else 1)
    return lx


def lex_python(src):
    lx = Lexed("python")
    c = _Cursor(src)
    comments = []
    line_has_code = False
    cur_line = 1
    while c.i < c.n:
        if c.line != cur_line:
            cur_line = c.line
            line_has_code = False
        ch = src[c.i]
        if ch == "\n":
            c.advance(1)
            continue
        m = RE_WS.match(src, c.i)
        if m:
            c.advance(m.end() - c.i)
            continue
        if src.startswith("\\\n", c.i):
            c.advance(2)
            continue
        if ch == "#":
            end = src.find("\n", c.i)
            end = c.n if end < 0 else end
            line = c.line
            text = c.advance(end - c.i)[1:]
            _add_comment(lx, comments, text, line, line, line_has_code)
            continue
        line, col = c.line, c.col
        m = RE_PY_STR_START.match(src, c.i)
        if m:
            q = m.group(1)
            j = m.end()
            if len(q) == 3:
                end = src.find(q, j)
                end = c.n if end < 0 else end + 3
            else:
                k = j
                while k < c.n and src[k] != q and src[k] != "\n":
                    k += 2 if src[k] == "\\" else 1
                end = min(k + 1, c.n) if k < c.n and src[k] == q else k
            text = c.advance(end - c.i)
            for ln in range(line + 1, c.line + 1):
                lx.opaque.add(ln)
            body = text[m.end() - m.start():]
            if body.endswith(q):
                body = body[:-len(q)]
            lx.tokens.append(Tok(STR, text, line, col))
            lx.texts.append(_words_with_lines(body, line))
            line_has_code = True
            continue
        if ch.isdigit() or (ch == "." and c.i + 1 < c.n and src[c.i + 1].isdigit()):
            m = RE_PY_NUM.match(src, c.i)
            k = max(m.end(), c.i + 1)
            text = c.advance(k - c.i)
            lx.tokens.append(Tok(NUM, text, line, col))
            line_has_code = True
            continue
        m = RE_IDENT.match(src, c.i)
        if m:
            text = c.advance(m.end() - c.i)
            if text in PY_KEYWORDS:
                lx.tokens.append(Tok(text, text, line, col))
            else:
                lx.tokens.append(Tok(ID, text, line, col))
                lx.idents.append((text, line))
            line_has_code = True
            continue
        for op in PY_OPS:
            if src.startswith(op, c.i):
                break
        else:
            op = ch
        c.advance(len(op))
        lx.tokens.append(Tok(op, op, line, col))
        line_has_code = True
    lx.texts.extend(cm[0] for cm in comments)
    lx.line_count = src.count("\n") + (0 if src.endswith("\n") or not src else 1)
    return lx


def lex_generic(src, lang="generic", line_comments=("//", "#"), block=("/*", "*/"),
                quotes=('"', "'"), keywords=frozenset(), case_insensitive_kw=False):
    """A C-like tokenizer, configurable per language."""
    lx = Lexed(lang)
    c = _Cursor(src)
    comments = []
    line_has_code = False
    cur_line = 1
    while c.i < c.n:
        if c.line != cur_line:
            cur_line = c.line
            line_has_code = False
        ch = src[c.i]
        if ch == "\n":
            c.advance(1)
            continue
        m = RE_WS.match(src, c.i)
        if m:
            c.advance(m.end() - c.i)
            continue
        if block and src.startswith(block[0], c.i):
            end = src.find(block[1], c.i + len(block[0]))
            end = c.n if end < 0 else end + len(block[1])
            l0 = c.line
            body = c.advance(end - c.i)[len(block[0]):]
            if body.endswith(block[1]):
                body = body[:-len(block[1])]
            for ln in range(l0 + 1, c.line + 1):
                lx.opaque.add(ln)
            _add_comment(lx, comments, _strip_block_comment(body), l0, c.line, line_has_code)
            continue
        lc = next((p for p in line_comments if src.startswith(p, c.i)
                   and (p != "rem" or not line_has_code)), None)
        if lc is not None:
            end = src.find("\n", c.i)
            end = c.n if end < 0 else end
            line = c.line
            text = c.advance(end - c.i)[len(lc):]
            _add_comment(lx, comments, text, line, line, line_has_code)
            continue
        line, col = c.line, c.col
        if ch in quotes:
            k = c.i + 1
            while k < c.n and src[k] != ch:
                k += 2 if src[k] == "\\" else 1
            end = min(k + 1, c.n)
            text = c.advance(end - c.i)
            for ln in range(line + 1, c.line + 1):
                lx.opaque.add(ln)
            body = text[1:-1] if len(text) >= 2 and text.endswith(ch) else text[1:]
            lx.tokens.append(Tok(STR, text, line, col))
            lx.texts.append(_words_with_lines(body, line))
            line_has_code = True
            continue
        if ch.isdigit():
            m = RE_GEN_NUM.match(src, c.i)
            text = c.advance(m.end() - c.i)
            lx.tokens.append(Tok(NUM, text, line, col))
            line_has_code = True
            continue
        m = RE_IDENT.match(src, c.i)
        if m:
            text = c.advance(m.end() - c.i)
            key = text.lower() if case_insensitive_kw else text
            if key in keywords:
                lx.tokens.append(Tok(key, text, line, col))
            else:
                lx.tokens.append(Tok(ID, text, line, col))
                lx.idents.append((text, line))
            line_has_code = True
            continue
        for op in CPP_OPS:
            if src.startswith(op, c.i):
                break
        else:
            op = ch
        c.advance(len(op))
        lx.tokens.append(Tok(op, op, line, col))
        line_has_code = True
    lx.texts.extend(cm[0] for cm in comments)
    lx.line_count = src.count("\n") + (0 if src.endswith("\n") or not src else 1)
    return lx


RE_XML_NAME = re.compile(r"[A-Za-z_:][\w:.\-]*")


def lex_xml(src):
    """XML: tag and attribute names become ID, attribute values and text
    content STR; comments and text content also go to L-TXT."""
    lx = Lexed("xml")
    c = _Cursor(src)
    in_tag = False
    while c.i < c.n:
        ch = src[c.i]
        if ch.isspace():
            c.advance(1)
            continue
        line, col = c.line, c.col
        if src.startswith("<!--", c.i):
            end = src.find("-->", c.i)
            end = c.n if end < 0 else end + 3
            body = c.advance(end - c.i)[4:-3]
            for ln in range(line + 1, c.line + 1):
                lx.opaque.add(ln)
            words = _words_with_lines(body, line)
            if words:
                lx.texts.append(words)
            continue
        if src.startswith("<![CDATA[", c.i):
            end = src.find("]]>", c.i)
            end = c.n if end < 0 else end + 3
            body = c.advance(end - c.i)[9:-3]
            lx.tokens.append(Tok(STR, body, line, col))
            words = _words_with_lines(body, line)
            if words:
                lx.texts.append(words)
            continue
        if not in_tag:
            if ch == "<":
                in_tag = True
                for op in ("</", "<?", "<!", "<"):
                    if src.startswith(op, c.i):
                        break
                c.advance(len(op))
                lx.tokens.append(Tok(op, op, line, col))
                continue
            end = src.find("<", c.i)
            end = c.n if end < 0 else end
            body = c.advance(end - c.i)
            text = body.strip()
            if text:
                lx.tokens.append(Tok(STR, text, line, col))
                words = _words_with_lines(body, line)
                if words:
                    lx.texts.append(words)
            continue
        if ch in "\"'":
            end = src.find(ch, c.i + 1)
            end = c.n if end < 0 else end + 1
            text = c.advance(end - c.i)
            lx.tokens.append(Tok(STR, text, line, col))
            words = _words_with_lines(text[1:-1], line)
            if words:
                lx.texts.append(words)
            continue
        for op in ("/>", "?>", ">"):
            if src.startswith(op, c.i):
                c.advance(len(op))
                lx.tokens.append(Tok(op, op, line, col))
                in_tag = False
                break
        else:
            m = RE_XML_NAME.match(src, c.i)
            if m:
                text = c.advance(m.end() - c.i)
                lx.tokens.append(Tok(ID, text, line, col))
                lx.idents.append((text, line))
            else:
                text = c.advance(1)
                lx.tokens.append(Tok(text, text, line, col))
    lx.line_count = src.count("\n") + (0 if src.endswith("\n") or not src else 1)
    return lx


def lex_text(src, lang="text"):
    """Prose: every paragraph is one L-TXT run; no L-TOK tokens."""
    lx = Lexed(lang)
    run = []
    for n, line in enumerate(src.split("\n"), 1):
        words = line.split()
        if words:
            run.extend((w, n) for w in words)
        elif run:
            lx.texts.append(run)
            run = []
    if run:
        lx.texts.append(run)
    lx.line_count = src.count("\n") + (0 if src.endswith("\n") or not src else 1)
    return lx


RE_FENCE = re.compile(r"^\s*(```|~~~)")


def lex_markdown(src):
    """Markdown: prose to L-TXT; fenced code blocks through the generic
    tokenizer, with their own line numbers kept (R-55: code in prompts)."""
    lx = Lexed("markdown")
    lines = src.split("\n")
    prose, code_blocks, block, fence = [], [], None, None
    for n, line in enumerate(lines, 1):
        m = RE_FENCE.match(line)
        if block is None and m:
            block, fence = [], m.group(1)
            continue
        if block is not None:
            if line.strip().startswith(fence):
                code_blocks.append(block)
                block = None
            else:
                block.append((n, line))
            continue
        prose.append((n, line))
    if block:
        code_blocks.append(block)
    run = []
    for n, line in prose:
        words = line.split()
        if words:
            run.extend((w, n) for w in words)
        elif run:
            lx.texts.append(run)
            run = []
    if run:
        lx.texts.append(run)
    for blk in code_blocks:
        first = blk[0][0]
        sub = lex_generic("\n".join(t for _, t in blk))
        for t in sub.tokens:
            lx.tokens.append(Tok(t.norm, t.text, t.line + first - 1, t.col))
        lx.texts.extend([(w, ln + first - 1) for w, ln in r] for r in sub.texts)
        lx.idents.extend((name, ln + first - 1) for name, ln in sub.idents)
        lx.opaque.update(ln + first - 1 for ln in sub.opaque)
    lx.line_count = len(lines) - (1 if src.endswith("\n") else 0)
    return lx


def lex(path, src):
    """Tokenizes 'src' according to the language of 'path'."""
    lang = language_of(path)
    if lang == "cpp":
        return lex_cpp(src)
    if lang == "python":
        return lex_python(src)
    if lang == "cmake":
        return lex_generic(src, "cmake", line_comments=("#",), block=("#[[", "]]"), quotes=('"',),
                           keywords=CMAKE_KEYWORDS, case_insensitive_kw=True)
    if lang == "shell":
        return lex_generic(src, "shell", line_comments=("#",), block=None, quotes=('"', "'"),
                           keywords=SHELL_KEYWORDS)
    if lang == "batch":
        return lex_generic(src, "batch", line_comments=("::", "rem", "REM", "Rem"), block=None,
                           quotes=('"',), keywords=BATCH_KEYWORDS, case_insensitive_kw=True)
    if lang == "json":
        return lex_generic(src, "json", line_comments=(), block=None, quotes=('"',),
                           keywords=frozenset({"true", "false", "null"}))
    if lang == "yaml":
        return lex_generic(src, "yaml", line_comments=("#",), block=None, quotes=('"', "'"))
    if lang == "xml":
        return lex_xml(src)
    if lang == "markdown":
        return lex_markdown(src)
    if lang == "text":
        return lex_text(src)
    return lex_generic(src)


def render(tokens, newline_after=(";", "{", "}"), indent="    "):
    """Re-emits tokens as source with a new layout (used by the calibration
    generator for type-1 layout changes and by the self-recall check)."""
    out, line, depth = [], [], 0
    for t in tokens:
        if t.text == "}":
            depth = max(0, depth - 1)
            if line:
                out.append(indent * depth + " ".join(line))
                line = []
        line.append(t.text)
        if t.text == "{":
            depth += 1
        if t.text in newline_after:
            out.append(indent * (depth - (1 if t.text == "{" else 0)) + " ".join(line))
            line = []
    if line:
        out.append(indent * depth + " ".join(line))
    return "\n".join(out) + "\n"


def rewrite_tokens(text, path, fn):
    """Rebuilds 'text' with every single-line token t replaced by fn(t) when
    that returns a string (in place, so the layout and every other byte
    stay as they were)."""
    lx = lex(path, text)
    lines = text.split("\n")
    edits = {}
    for t in lx.tokens:
        if "\n" in t.text:
            continue
        new = fn(t)
        if new is not None:
            edits.setdefault(t.line, []).append((t.col - 1, len(t.text), new))
    for ln, es in edits.items():
        s = lines[ln - 1]
        for c, n, new in sorted(es, reverse=True):
            s = s[:c] + new + s[c + n:]
        lines[ln - 1] = s
    return "\n".join(lines)
