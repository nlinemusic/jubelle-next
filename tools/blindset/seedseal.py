"""Publication boundary for future sets. No CLI seed, prompt, log or default."""
import hashlib
import os
from pathlib import Path
import secrets


def public_files(files, seed):
    """Discard historical reproduction instructions and reject other seed leaks."""
    marker = str(seed)
    if type(seed) is not int or seed.bit_length() != 256 or seed < 0:
        raise ValueError("fresh 256-bit seed required")
    commitment = hashlib.sha256(marker.encode("ascii")).hexdigest()
    safe = dict(files)
    lines = safe["SEALED.md"].splitlines()
    if not any(line == "- Builder seed: " + marker for line in lines):
        raise ValueError("unrecognised seal")
    safe["SEALED.md"] = "\n".join(
        "- Builder seed SHA-256 (decimal ASCII): " + commitment if line == "- Builder seed: " + marker
        else "    Reproduction requires the private seed after classification." if "--seed " + marker in line
        else line for line in lines) + "\n"
    for path, text in safe.items():
        if (Path(path).is_absolute() or ".." in Path(path).parts or
                marker in path or marker in text or format(seed, "x") in text.lower()):
            raise ValueError("unsafe package output")
    return safe


def publish(builder, write, cal, out, key, root):
    target, private = Path(out).resolve(), Path(key).resolve()
    if (private.is_relative_to(Path(root).resolve()) or private.is_relative_to(target)
            or target.exists() and any(target.iterdir())):
        raise ValueError("require new output and external private storage")
    seed = secrets.randbits(255) | (1 << 255)
    files, _, key_text, key_sha = builder(cal, seed)
    safe = public_files(files, seed)
    if hashlib.sha256(key_text.encode()).hexdigest() != key_sha or key_sha not in safe["SEALED.md"]:
        raise ValueError("key commitment mismatch")
    private.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
    fd = os.open(private, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
    with os.fdopen(fd, "w", encoding="utf-8", newline="\n") as f:
        f.write(key_text)
    write(safe, str(target))
    print(f"{len(safe)} files written; key SHA-256 {key_sha}")
    return 0
