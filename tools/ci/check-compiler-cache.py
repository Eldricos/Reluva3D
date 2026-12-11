# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Check that cached compilations track source, header and option changes."""

import os
import subprocess
import sys
import tempfile
from pathlib import Path


def check(cache, compiler):
    with tempfile.TemporaryDirectory(prefix="reluva-cache-probe-") as directory:
        root = Path(directory)
        source = root / "probe.cpp"
        header = root / "dependency.h"
        windows = os.name == "nt"
        obj = root / ("probe.obj" if windows else "probe.o")
        exe = root / ("probe.exe" if windows else "probe")
        header.write_text("#define DEPENDENCY 1\n", encoding="utf-8")
        source.write_text(
            '#include "dependency.h"\nint main() { return DEPENDENCY + OPTION; }\n',
            encoding="utf-8",
        )

        def build(label, option, expected):
            if obj.exists():
                obj.unlink()
            if exe.exists():
                exe.unlink()
            if windows:
                compile_args = ["/nologo", "/O2", "/c", f"/DOPTION={option}",
                                "probe.cpp", "/Foprobe.obj"]
                link_args = ["/nologo", "probe.obj", "/Fe:probe.exe"]
            else:
                compile_args = ["-O2", "-c", f"-DOPTION={option}",
                                "probe.cpp", "-o", "probe.o"]
                link_args = ["probe.o", "-o", "probe"]
            subprocess.run([cache, compiler, *compile_args], cwd=root, check=True)
            subprocess.run([compiler, *link_args], cwd=root, check=True)
            actual = subprocess.run([str(exe)], cwd=root, check=False).returncode
            if actual != expected:
                raise RuntimeError(f"{label}: expected {expected}, got {actual}")
            print(f"PASS: {label}", flush=True)

        build("initial compilation", 2, 3)
        build("unchanged compilation", 2, 3)
        source.write_text(
            '#include "dependency.h"\nint main() { return DEPENDENCY + OPTION + 4; }\n',
            encoding="utf-8",
        )
        build("source change", 2, 7)
        header.write_text("#define DEPENDENCY 5\n", encoding="utf-8")
        build("dependency header change", 2, 11)
        build("compiler option change", 3, 12)


if __name__ == "__main__":
    check(*sys.argv[1:])
