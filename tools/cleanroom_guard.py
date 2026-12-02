#!/usr/bin/env python3
"""Clean-room guard for Jubelle Next.

Scans source files for identifiers, paths and licence markers that must never
appear in this repository (see CLEANROOM.md). Exits 1 and lists the findings if
any are found.

Usage: cleanroom_guard.py [ROOT]      (default: repository root)
"""
import os
import re
import sys

# Identifiers and paths of MuseScore's code base and of other GPL notation
# programs. This is a tripwire: a match doesn't prove copying, but it must be
# looked at before the change goes in.
DENY_PATTERNS = [
    (r"\bmu::(engraving|notation|playback|palette|inspector|appshell)\b", "MuseScore namespace"),
    (r"\bmuse::", "MuseScore framework namespace"),
    (r"\bMs::", "MuseScore 3 namespace"),
    (r"\blibmscore\b", "MuseScore 3 library path"),
    (r"src/engraving/", "MuseScore source path"),
    (r"src/framework/", "MuseScore source path"),
    (r"\bmscore\b", "MuseScore internal name"),
    (r"MuseScore-(Studio-)?CLA-applies", "MuseScore licence header"),
    (r"\bSid::[A-Za-z]", "MuseScore style id enum"),
    (r"\bje::", "legacy Jubelle engine namespace"),
    (r"jubelle_engine/", "legacy Jubelle engine path"),
    (r"stavelle", "legacy repository name"),
    (r"SPDX-License-Identifier:\s*(GPL|AGPL|LGPL)", "copyleft licence header"),
    (r"GNU (Affero |Lesser )?General Public License", "copyleft licence text"),
]

# Product names may appear in documentation as black-box observations, but
# never in code.
CODE_ONLY_PATTERNS = [
    (r"(?i)musescore", "product name in code"),
]

CODE_EXT = {".h", ".hpp", ".c", ".cc", ".cpp", ".cxx", ".mm", ".m", ".py", ".cmake", ".qml", ".js", ".ts", ".rs", ".swift"}
SKIP_DIRS = {".git", "build", "out", "third_party", "specs"}
SELF = os.path.abspath(__file__)
# Policy documents name the forbidden material on purpose.
POLICY_FILES = {"CLEANROOM.md", "PROVENANCE.md", "THIRD_PARTY_NOTICES.md"}


def scan(root):
    findings = []
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = [d for d in dirnames if d not in SKIP_DIRS and not d.startswith("build")]
        for name in filenames:
            path = os.path.join(dirpath, name)
            if os.path.abspath(path) == SELF or (dirpath == root and name in POLICY_FILES):
                continue
            ext = os.path.splitext(name)[1].lower()
            if ext not in CODE_EXT and name != "CMakeLists.txt" and ext not in {".md", ".txt", ".json", ".toml", ".yml", ".yaml"}:
                continue
            try:
                with open(path, encoding="utf-8", errors="replace") as f:
                    text = f.read()
            except OSError:
                continue
            patterns = list(DENY_PATTERNS)
            if ext in CODE_EXT or name == "CMakeLists.txt":
                patterns += CODE_ONLY_PATTERNS
            for line_no, line in enumerate(text.splitlines(), 1):
                for pattern, why in patterns:
                    if re.search(pattern, line):
                        findings.append((os.path.relpath(path, root), line_no, why, line.strip()[:120]))
    return findings


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    findings = scan(root)
    for path, line_no, why, text in findings:
        print(f"{path}:{line_no}: {why}: {text}")
    if findings:
        print(f"cleanroom_guard: {len(findings)} finding(s)")
        return 1
    print("cleanroom_guard: clean")
    return 0


if __name__ == "__main__":
    sys.exit(main())
