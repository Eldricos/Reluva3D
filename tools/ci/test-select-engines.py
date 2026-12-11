# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Regression tests for engine isolation selection."""

import importlib.util
import io
import json
from unittest.mock import patch
from pathlib import Path
import subprocess
import tempfile
import unittest

spec = importlib.util.spec_from_file_location(
    "selector", Path(__file__).with_name("select-engines.py"))
selector = importlib.util.module_from_spec(spec)
spec.loader.exec_module(selector)


class SelectionTests(unittest.TestCase):
    names = ["awe", "newworlds", "sith", "testbed"]

    def test_single_engine(self):
        self.assertEqual(selector.select(self.names, ["src/engines/awe/a.cpp"]),
                         (["awe"], False))

    def test_multiple_and_disabled(self):
        self.assertEqual(selector.select(self.names, [
            "tests/engines/newworlds/test.cpp", "src/engines/sith/a.cpp",
            "docs/guide.md"]), (["newworlds", "sith"], False))

    def test_docs(self):
        self.assertEqual(selector.select(self.names, ["docs/guide.md", "README.md"]),
                         ([], False))

    def test_conservative(self):
        for paths in (None, [], ["src/engines/engine.h"], ["tests/common/a.cpp"],
                      ["src/engines/testbed/a.cpp"], ["engines.cfg"],
                      [".github/workflows/ci.yml"], ["unknown"],
                      ["src/engines/removed/a.cpp"], ["src/engines/awe/CMakeLists.txt"],
                      ["src/engines/awe/a.cpp", "src/common/a.cpp"]):
            with self.subTest(paths=paths):
                self.assertEqual(selector.select(self.names, paths), (self.names, True))

    def test_inventory(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for name in self.names:
                (root / "src/engines" / name).mkdir(parents=True)
            (root / "engines.cfg").write_text(
                "# engines\nawe=enabled\nnewworlds=disabled\nsith=enabled\n")
            self.assertEqual(selector.discover(root), self.names)
            (root / "src/engines/unlisted").mkdir()
            with self.assertRaises(ValueError):
                selector.discover(root)

    def test_git_history(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)

            def git(*args):
                return subprocess.check_output(["git", *args], cwd=root,
                                               stderr=subprocess.DEVNULL).decode().strip()

            git("init")
            git("config", "user.name", "Test")
            git("config", "user.email", "test@example.com")
            first = root / "src/engines/awe/a.cpp"
            second = root / "src/engines/sith/a.cpp"
            first.parent.mkdir(parents=True)
            second.parent.mkdir(parents=True)
            first.write_text("a")
            git("add", ".")
            git("commit", "-m", "base")
            base = git("rev-parse", "HEAD")
            first.rename(second)
            git("add", "-A")
            git("commit", "-m", "rename")
            third = root / "tests/engines/newworlds/t.cpp"
            third.parent.mkdir(parents=True)
            third.write_text("test")
            git("add", ".")
            git("commit", "-m", "test")
            head = git("rev-parse", "HEAD")
            before = git("rev-parse", "HEAD^")
            env = {"GITHUB_REF_NAME": "branch", "GITHUB_API_URL": "https://api.github.com",
                   "GITHUB_REPOSITORY": "owner/repo", "GH_TOKEN": "test",
                   "GITHUB_SHA": head}
            runs = {"workflow_runs": [
                {"head_sha": head, "conclusion": "success", "event": "push",
                 "head_branch": "branch"},
                {"head_sha": base, "conclusion": "success", "event": "push",
                 "head_branch": "branch"}]}
            with patch.dict(selector.os.environ, env), patch.object(
                    selector, "urlopen", return_value=io.StringIO(json.dumps(runs))):
                self.assertEqual(selector.successful_base(root, before), base)
            with patch.dict(selector.os.environ, env), patch.object(
                    selector, "urlopen", side_effect=OSError):
                self.assertEqual(selector.successful_base(root, before), "")
            paths = selector.changed_paths(root, base)
            self.assertEqual(set(paths), {str(p.relative_to(root))
                                         for p in (first, second, third)})
            self.assertEqual(selector.select(self.names, paths),
                             (self.names[:-1], False))
            for invalid in ("", "0" * 40, "f" * 40):
                self.assertIsNone(selector.changed_paths(root, invalid))


if __name__ == "__main__":
    unittest.main()
