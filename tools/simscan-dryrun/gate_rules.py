"""Owner-delegated W6 rulings. Private classification inputs only."""
import ast
import recount

OC = {"OC-1", "OC-2(i)", "OC-2(ii)", "OC-2(iii)", "OC-2(iv)", "OC-3"}
CLASSES = ("F0", "F1", "F2", "F3")


def referrals(answer, blind_rules):
    excluded = answer.get("oc_exclusions")
    if not isinstance(excluded, list) or any(not isinstance(rule, str) for rule in excluded):
        return {"missing"}
    excluded = [rule.replace(" (", "(") for rule in excluded]
    if any(rule not in OC for rule in excluded):
        return {"missing"}
    if "OC-2(iv)" in excluded and blind_rules == "0.9":
        return {"missing"}
    if excluded:
        counted = answer.get("class_with_all_features")
        if counted not in CLASSES:
            return {"missing"}
        if answer.get("class") in CLASSES and counted > answer["class"]:
            return {"l"}
    return set()


def comment_sign(shared, *, matching_code, commons):
    """CT-4(a) for an already verified shared comment run, before other signs."""
    words = shared.lower().split()
    return matching_code and not commons and (len(words) >= 8 or len(" ".join(words)) >= 50)


def reviewer_packet(packet, trigger, ground=None):
    """The entire automatic referral record stays with the coordinator."""
    from copy import deepcopy
    from dryrun import GROUNDS
    out = deepcopy(packet)
    out["ground"] = None
    if trigger in ("b", "c"):
        if ground not in GROUNDS:
            raise ValueError("invalid dispute ground")
        out["ground"] = ground
    return out


def boundary_lines(text, first, last, lang, fallback):
    """Keep match bounds for measurement. Widen only the CT-3 and CT-5 view."""
    candidates = []
    if lang == "python":
        try:
            tree = ast.parse(text)
        except (SyntaxError, ValueError):
            tree = None
        for node in ast.walk(tree) if tree else ():
            if isinstance(getattr(node, "body", None), list) and hasattr(node, "lineno"):
                start = min([node.lineno] + [d.lineno for d in getattr(node, "decorator_list", [])])
                if start <= first and node.end_lineno >= last:
                    candidates.append((start, node.end_lineno))
    elif lang == "cpp":
        tokens, _ = recount.lex_cpp(text)
        stack = []
        start = None
        depth = 0
        lines = text.split("\n")
        for token in tokens:
            if start is None:
                start = token
            if token.text == "(":
                depth += 1
            elif token.text == ")":
                depth -= 1
            elif token.text == "{":
                stack.append(start)
                start = None
            elif token.text == "}":
                if not stack:
                    candidates.clear()
                    break
                opening = stack.pop()
                if opening.line <= first and last <= token.line:
                    # Token columns are one-based. Inspect raw margins too,
                    # since the lexer omits comments from the token stream.
                    before = lines[opening.line-1][:opening.col-1].strip()
                    after = lines[token.line-1][token.col:].strip()
                    if before or after not in ("", ";"):
                        raise ValueError("shared boundary line needs isolated packet")
                    candidates.append((opening.line, token.line))
                start = None
            elif token.text == ";" and depth == 0:
                start = None
        if stack:
            candidates.clear()
    if candidates:
        a, b = min(candidates, key=lambda span: span[1]-span[0])
        return a, b, False
    a, b = fallback(text, first, last, lang)
    return a, b, True
