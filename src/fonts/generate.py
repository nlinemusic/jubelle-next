"""Offline SPEC-031 R-11/12 generator. Input is public standard metadata only."""
import hashlib
import json
import pathlib
import sys

# https://github.com/w3c/smufl/tree/753f551ca6f96bf24ba38aa2d8a317e706238c51/metadata
# v1.4, retrieved 2026-12-31. Do not emit descriptions.
PINS = {
    "glyphnames": "1d05352599a20983d1c901635dc75d76f063c0987a7bee65f145325fc3e0d29f",
    "classes": "6c063a55a60954c98af1fe0339df5bfe35d5fadb72000db73f93e5de7939e8d9",
    "ranges": "a22be610edadf823de387f4c11716beee0ba2a11534c2bae1897b23fb6869531",
}


def load(directory, name):
    data = (directory / (name + ".json")).read_bytes()
    if hashlib.sha256(data).hexdigest() != PINS[name]:
        raise ValueError("SMuFL 1.4 digest mismatch for " + name)
    return json.loads(data)


def literal(text):
    return '"' + ''.join(chr(b) if 32 <= b <= 126 and b not in (34, 92)
                         else f'\\{b:03o}' for b in text.encode('utf-8')) + '"'


def generate(directory, output):
    glyphs, classes, ranges = (load(directory, key) for key in PINS)
    rows = ['#pragma once', '#include "jubelle/fonts/fonts.h"',
            'namespace jubelle::fonts {', 'inline const Tables& standard14() {',
            '    static const Tables data = [] {', '    Tables t;',
            '    struct SymbolRow { const char* name; Code cp, alt; };',
            '    static constexpr SymbolRow symbols[] = {']
    codes = set()
    for name, entry in sorted(glyphs.items()):
        cp = int(entry['codepoint'][2:], 16)
        alternate = int(entry.get('alternateCodepoint', 'U+0000')[2:], 16)
        if cp in codes:
            raise ValueError(name)
        codes.add(cp)
        rows.append(f'        {{{literal(name)}, {cp}, {alternate}}},')
    rows.extend(['    };', '    for (auto row : symbols) t.add(row.name, row.cp, row.alt);',
                 '    struct Pair { const char *tag, *name; };', '    static constexpr Pair ranges[] = {'])
    assigned = set()
    for tag, entry in sorted(ranges.items()):
        for name in entry['glyphs']:
            if name not in glyphs or name in assigned:
                raise ValueError(name)
            assigned.add(name)
            rows.append(f'        {{{literal(tag)}, {literal(name)}}},')
    if assigned != set(glyphs):
        raise ValueError('incomplete ranges')
    rows.extend(['    };', '    for (auto row : ranges) t.range(row.tag, row.name);',
                 '    static constexpr Pair classes[] = {'])
    for tag, names in sorted(classes.items()):
        for name in names:
            if name not in glyphs:
                raise ValueError(name)
            rows.append(f'        {{{literal(tag)}, {literal(name)}}},')
    rows.extend(['    };', '    for (auto row : classes) t.classify(row.tag, row.name);',
                 '    return t;', '    }();', '    return data;', '}', '}', ''])
    output.write_bytes('\n'.join(rows).encode('ascii'))


if __name__ == '__main__':
    generate(pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]))
