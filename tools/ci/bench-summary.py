# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""The emulator's speed, from `reluva-tool x86-bench -json` files, as a
Markdown table, one column of millions of instructions a second for
each file; added to the job's summary when run in GitHub Actions
(docs/common/benchmark.md)."""

import json
import os
import sys


def rates(bench):
    """Each measure's name and millions a second (or times real time)."""
    out = {}
    for loop in bench["loops"]:
        out[loop["name"] + " (loop)"] = loop["instructions"] / loop["loop_ms"] / 1000
        if "jit_ms" in loop:
            out[loop["name"] + " (JIT)"] = loop["instructions"] / loop["jit_ms"] / 1000
    out["OPL3 (times real time)"] = bench["opl3_seconds"] * 1000 / bench["opl3_ms"]
    return out


def main(paths):
    if not paths:
        print("usage: bench-summary.py file.json...", file=sys.stderr)
        return 2
    benches = []
    for path in paths:
        with open(path, encoding="utf-8") as f:
            benches.append(json.load(f))
    columns = [rates(b) for b in benches]
    names = []
    for column in columns:
        names += [n for n in column if n not in names]
    lines = ["| Millions of instructions a second | " + " | ".join(b["platform"] for b in benches) + " |",
             "|---" * (len(benches) + 1) + "|"]
    for name in names:
        cells = ["%.0f" % c[name] if name in c else "-" for c in columns]
        lines.append("| " + name + " | " + " | ".join(cells) + " |")
    text = "\n".join(lines) + "\n"
    print(text, end="")
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as f:
            f.write("\n### Emulator speed\n\n" + text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
