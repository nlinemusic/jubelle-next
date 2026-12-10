#!/usr/bin/env python3
"""Pseudo-foreign calibration code (invented for the scanner's self-test).

Summarises exported pseudo-beta score statistics: notes per instrument,
pitch ranges, densest bars and the distribution of durations, as a text
table or CSV.
"""
import csv
import io
import json
import statistics
import sys
from collections import Counter, defaultdict

NOTE_NAMES = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]


def pitch_name(midi):
    return "%s%d" % (NOTE_NAMES[midi % 12], midi // 12 - 1)


def load_events(path):
    with open(path, encoding="utf-8") as f:
        doc = json.load(f)
    events = []
    for part in doc.get("parts", []):
        name = part.get("name", "?")
        for bar_index, bar in enumerate(part.get("bars", [])):
            for ev in bar.get("events", []):
                if ev.get("rest"):
                    continue
                for p in ev.get("pitches", []):
                    events.append((name, bar_index, p, ev.get("duration", 0)))
    return events


def summarise(events):
    per_inst = defaultdict(list)
    per_bar = Counter()
    durations = Counter()
    for inst, bar, pitch, dur in events:
        per_inst[inst].append(pitch)
        per_bar[bar] += 1
        durations[dur] += 1
    rows = []
    for inst in sorted(per_inst):
        pitches = per_inst[inst]
        rows.append({
            "instrument": inst,
            "notes": len(pitches),
            "lowest": pitch_name(min(pitches)),
            "highest": pitch_name(max(pitches)),
            "median": pitch_name(int(statistics.median(pitches))),
            "spread": max(pitches) - min(pitches),
        })
    densest = per_bar.most_common(5)
    return rows, densest, durations


def as_table(rows):
    if not rows:
        return "(no notes)\n"
    cols = list(rows[0].keys())
    widths = {c: max(len(c), max(len(str(r[c])) for r in rows)) for c in cols}
    out = io.StringIO()
    out.write("  ".join(c.ljust(widths[c]) for c in cols) + "\n")
    out.write("  ".join("-" * widths[c] for c in cols) + "\n")
    for r in rows:
        out.write("  ".join(str(r[c]).ljust(widths[c]) for c in cols) + "\n")
    return out.getvalue()


def as_csv(rows):
    out = io.StringIO()
    if rows:
        w = csv.DictWriter(out, fieldnames=list(rows[0].keys()))
        w.writeheader()
        w.writerows(rows)
    return out.getvalue()


def duration_histogram(durations, width=40):
    if not durations:
        return ""
    top = max(durations.values())
    lines = []
    for dur in sorted(durations):
        bar = "#" * max(1, round(width * durations[dur] / top))
        lines.append("%8s | %s %d" % (dur, bar, durations[dur]))
    return "\n".join(lines) + "\n"


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    if not argv:
        print("usage: report_stats.py FILE.json [--csv]", file=sys.stderr)
        return 2
    events = load_events(argv[0])
    rows, densest, durations = summarise(events)
    if "--csv" in argv:
        sys.stdout.write(as_csv(rows))
        return 0
    sys.stdout.write(as_table(rows))
    sys.stdout.write("\nDensest bars:\n")
    for bar, count in densest:
        sys.stdout.write("  bar %d: %d notes\n" % (bar + 1, count))
    sys.stdout.write("\nDurations:\n")
    sys.stdout.write(duration_histogram(durations))
    return 0


if __name__ == "__main__":
    sys.exit(main())
