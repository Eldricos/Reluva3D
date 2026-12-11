# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Compare CTest registrations and outcomes from two Windows generators."""

import json
import sys
import xml.etree.ElementTree as ET
from pathlib import Path


def inventory(directory):
    tests = json.loads((directory / "inventory.json").read_text(encoding="utf-8-sig"))["tests"]
    result = {}
    for test in tests:
        name = test["name"]
        if name in result:
            raise ValueError(f"Duplicate registration: {name}")
        labels = next((p["value"] for p in test.get("properties", [])
                       if p["name"] == "LABELS"), [])
        result[name] = sorted(labels)
    if not result or "tests.coverage" not in result:
        raise ValueError("Missing test inventory or tests.coverage")
    return result


def outcomes(directory):
    result = {}
    for case in ET.parse(directory / "results.xml").iter("testcase"):
        name = case.attrib["name"]
        if name in result:
            raise ValueError(f"Duplicate result: {name}")
        if case.find("failure") is not None or case.find("error") is not None:
            result[name] = "failed"
        elif case.find("skipped") is not None:
            result[name] = "skipped"
        else:
            result[name] = "passed"
    return result


def compare(left, right):
    first, second = inventory(left), inventory(right)
    a, b = outcomes(left), outcomes(right)
    if a.keys() != first.keys() or b.keys() != second.keys():
        raise ValueError("CTest results do not cover the complete inventory")
    differences = []
    for name in sorted(first.keys() | second.keys()):
        if name not in first or name not in second:
            differences.append(f"{name}: missing registration")
        elif first[name] != second[name]:
            differences.append(f"{name}: different labels")
        elif a[name] != b[name] or a[name] == "failed":
            differences.append(f"{name}: {a[name]} / {b[name]}")
    if a.get("tests.coverage") != "passed" or b.get("tests.coverage") != "passed":
        differences.append("tests.coverage must pass on both generators")
    for difference in differences:
        print(difference)
    print(f"MSBuild: {len(first)} registered, {list(a.values()).count('passed')} passed, "
          f"{list(a.values()).count('skipped')} skipped")
    print(f"Ninja: {len(second)} registered, {list(b.values()).count('passed')} passed, "
          f"{list(b.values()).count('skipped')} skipped")
    return bool(differences)


if __name__ == "__main__":
    try:
        sys.exit(compare(Path(sys.argv[1]), Path(sys.argv[2])))
    except (OSError, ValueError, KeyError, ET.ParseError) as error:
        sys.exit(str(error))
