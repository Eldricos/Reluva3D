# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Select isolated engine builds without filtering the full CTest suites."""

import json
import os
from pathlib import Path
import re
import subprocess
from urllib.parse import urlencode
from urllib.request import Request, urlopen


def discover(root):
    names = []
    for line in (root / "engines.cfg").read_text().splitlines():
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        match = re.fullmatch(r"([A-Za-z0-9_]+)=(enabled|disabled)", line)
        if not match or match[1] in names or match[1] == "testbed":
            raise ValueError(f"Invalid engine configuration: {line}")
        names.append(match[1])
    names.append("testbed")
    folders = {p.name for p in (root / "src/engines").iterdir() if p.is_dir()}
    if folders != set(names):
        raise ValueError(f"Engine inventory mismatch: folders only "
                         f"{sorted(folders - set(names))}, configuration only "
                         f"{sorted(set(names) - folders)}")
    return names


def changed_paths(root, before):
    """Return None for an unavailable or ambiguous push base."""
    if not re.fullmatch(r"[0-9a-f]{40}", before) or before == "0" * 40:
        return None
    try:
        subprocess.run(["git", "merge-base", "--is-ancestor", before, "HEAD"],
                       cwd=root, check=True, capture_output=True)
        raw = subprocess.check_output(
            ["git", "diff", "--no-renames", "--name-only", "-z", before, "HEAD"],
            cwd=root)
        return [os.fsdecode(p) for p in raw.split(b"\0") if p]
    except subprocess.CalledProcessError:
        return None


def select(names, paths):
    """None or uncertain paths require all isolation and template checks."""
    if not paths:
        return names, True
    selected = set()
    for path in paths:
        parts = path.split("/")
        if parts[-1] == "CMakeLists.txt" or path.endswith(".cmake"):
            return names, True
        if ((path.startswith("docs/") and path.endswith(".md"))
                or path in {"README.md", "CONTRIBUTING.md"}):
            continue
        if (len(parts) >= 4 and parts[:2] in (["src", "engines"], ["tests", "engines"])
                and parts[2] in names and parts[2] != "testbed"):
            selected.add(parts[2])
        else:
            return names, True
    return [name for name in names if name in selected], False


def successful_base(root, before):
    """Only narrow a cancelled push chain against a confirmed successful run."""
    if changed_paths(root, before) is None:
        return ""
    try:
        query = urlencode({"branch": os.environ["GITHUB_REF_NAME"],
                           "event": "push", "status": "success", "per_page": 100})
        url = (os.environ["GITHUB_API_URL"] + "/repos/" +
               os.environ["GITHUB_REPOSITORY"] +
               "/actions/workflows/ci.yml/runs?" + query)
        request = Request(url, headers={"Authorization": "Bearer " + os.environ["GH_TOKEN"],
                                        "Accept": "application/vnd.github+json"})
        with urlopen(request, timeout=15) as response:
            runs = json.load(response)["workflow_runs"]
        for run in runs:
            sha = run["head_sha"]
            if (run["conclusion"] == "success" and run["event"] == "push"
                    and run["head_branch"] == os.environ["GITHUB_REF_NAME"]
                    and sha != os.environ["GITHUB_SHA"]
                    and changed_paths(root, sha) is not None
                    and subprocess.run(["git", "merge-base", "--is-ancestor", sha, before],
                                       cwd=root, capture_output=True).returncode == 0):
                return sha
    except (OSError, ValueError, KeyError, TypeError):
        print("Successful push history unavailable; selecting all isolation jobs.")
    return ""


def main():
    root = Path.cwd()
    names = discover(root)
    base = (successful_base(root, os.environ.get("PUSH_BEFORE", ""))
            if os.environ.get("GITHUB_EVENT_NAME") == "push" else "")
    paths = changed_paths(root, base)
    print(f"Confirmed successful push base: {base or 'none'}")
    selected, template = select(names, paths)
    print(f"Changed paths: {paths!r}")
    print(f"Isolation engines: {selected!r}; template: {template}")
    with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as out:
        print(f"base={base}", file=out)
        print(f"list={json.dumps(selected)}", file=out)
        print(f"has_isolation={str(bool(selected)).lower()}", file=out)
        print(f"template={str(template).lower()}", file=out)
    with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as out:
        print("### Engine isolation selection", file=out)
        print(f"Selected {len(selected)} of {len(names)} engines: "
              f"{', '.join(selected) or 'none'}", file=out)
        print(f"Template: {'yes' if template else 'no'}", file=out)


if __name__ == "__main__":
    main()
