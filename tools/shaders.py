#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Builds Reluva's GPU shaders into the C++ headers committed beside them:
SPIR-V for Vulkan (glslangValidator) and Metal source (spirv-cross), from
the GLSL sources listed in HEADERS below.

    python3 tools/shaders.py              build every header
    python3 tools/shaders.py <path>...    only the headers of those sources,
                                          headers or folders
    python3 tools/shaders.py --check      without the tools: say which
                                          headers don't match their
                                          sources; exit 1 if any
    python3 tools/shaders.py --verify     build every header again aside
                                          and compare it, byte for byte,
                                          with the one committed; exit 1
                                          if any differs

Building Reluva needs none of this: only a change to a shader does. The
tools are pinned, as the same source gives other bytes in another version:
glslang 15.1.0 and spirv-cross 2021.01.15, Ubuntu 24.04's packages
(`sudo apt install glslang-tools spirv-cross`). Set GLSLANG_VALIDATOR or
SPIRV_CROSS to the programs to use. spirv-cross prints no version of its
own except as a package, so where dpkg doesn't know it, set
SPIRV_CROSS_VERSION to the version it is; --verify, which CI runs with
Ubuntu's, is what proves a header.

Each header records the versions it was built with, and a SHA-256 of its
sources and of the way it's built (its entry below), which --check compares.
"""

import dataclasses
import hashlib
import os
import re
import subprocess
import sys
import tempfile

GLSLANG_VERSION = "15.1.0"
SPIRV_CROSS_VERSION = "2021.01.15"


@dataclasses.dataclass(frozen=True)
class Header:
    """One header: its shaders, the namespace they're in, and for compute
    kernels the Metal buffers in the order SDL's GPU API binds them (uniforms,
    then read-only, then read-write), as spirv-cross numbers them otherwise."""

    path: str
    namespace: str
    shaders: tuple  # (source beside the header, the C++ name's stem)
    metal_buffers: tuple = ()

    def folder(self):
        return os.path.dirname(self.path)

    def sources(self):
        return [os.path.join(self.folder(), source) for source, _ in self.shaders]


COMPUTE_BUFFERS = ("constant Params&", "const device Batch&", "const device TexMem&", "device Frame&")

HEADERS = (
    Header("src/backends/graphics/sdl3/shaders/compiled.h", "reluva::shaders",
           (("draw.vert", "kDrawVertex"), ("draw.frag", "kDrawFragment"))),
    Header("src/backends/graphics/sdl3/shaders/smooth.h", "reluva::shaders",
           (("smooth.vert", "kSmoothVertex"), ("edges.frag", "kEdgesFragment"), ("weights.frag", "kWeightsFragment"),
            ("smooth.frag", "kSmoothFragment"))),
    Header("src/backends/platform/sdl3/shaders/post.h", "reluva::shaders", (("post.frag", "kPostFragment"), ("blur.frag", "kBlurFragment"), ("source.frag", "kSourceFragment"))),
    Header("src/graphics/glide/shaders/glide_kernels.h", "reluva::glide::shaders",
           (("rasterize.comp", "kRasterize"),), COMPUTE_BUFFERS),
    Header("src/emulation/x86/directx/shaders/dx_kernels.h", "reluva::x86::dx::shaders",
           (("rasterize.comp", "kRasterize"),), COMPUTE_BUFFERS + ("device Depth&",)),
)

INPUTS_LINE = re.compile(r"^// Inputs' SHA-256: ([0-9a-f]{64})$", re.MULTILINE)


def root():
    return os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def inputs_hash(header):
    """A SHA-256 of what the header is made from: its entry here, the tools'
    versions, and each source's bytes."""
    h = hashlib.sha256()
    h.update(repr((header, GLSLANG_VERSION, SPIRV_CROSS_VERSION)).encode())
    for source in header.sources():
        with open(source, "rb") as f:
            data = f.read()
        h.update(len(data).to_bytes(8, "little"))
        h.update(data)
    return h.hexdigest()


def run(*args):
    """What a tool prints; exits saying what failed if it fails."""
    try:
        return subprocess.run(args, check=True, capture_output=True, text=True).stdout
    except FileNotFoundError:
        sys.exit(f"{args[0]} not found: install glslang-tools and spirv-cross (see tools/shaders.py)")
    except subprocess.CalledProcessError as e:
        sys.exit(f"{' '.join(args)} failed:\n{e.stdout}{e.stderr}")


def tools():
    """The two programs, of the pinned versions, or exit saying why."""
    glslang = os.environ.get("GLSLANG_VALIDATOR", "glslangValidator")
    cross = os.environ.get("SPIRV_CROSS", "spirv-cross")
    found = re.search(r"Glslang Version: (?:\d+:)?([\d.]+)", run(glslang, "--version"))
    if not found or found.group(1) != GLSLANG_VERSION:
        sys.exit(f"{glslang} is version {found.group(1) if found else '?'}; "
                 f"the shaders are built with glslang {GLSLANG_VERSION}")
    version = os.environ.get("SPIRV_CROSS_VERSION", "")
    if not version:
        try:
            version = subprocess.run(["dpkg-query", "-W", "-f", "${Version}", "spirv-cross"], check=True,
                                     capture_output=True, text=True).stdout
        except (OSError, subprocess.CalledProcessError):
            sys.exit(f"{cross}'s version isn't known: set SPIRV_CROSS_VERSION to it")
    if version.split("+")[0] != SPIRV_CROSS_VERSION:
        sys.exit(f"{cross} is version {version}; the shaders are built with spirv-cross {SPIRV_CROSS_VERSION}")
    return glslang, cross


def renumber(msl, buffers):
    """The kernel's Metal buffers numbered in `buffers`' order."""
    lines = msl.split("\n")
    for i, line in enumerate(lines):
        if "kernel void main0" not in line:
            continue
        for n, kind in enumerate(buffers):
            line = re.sub(r"(" + re.escape(kind) + r" [A-Za-z0-9_]*) \[\[buffer\([0-9]*\)\]\]",
                          lambda m, n=n: f"{m.group(1)} [[buffer({n})]]", line, count=1)
        lines[i] = line
    return "\n".join(lines)


def spirv_table(data):
    """The bytes as C, sixteen to a line."""
    out = []
    for at in range(0, len(data), 16):
        out.append("   " + "".join(f"0x{b:02x}," for b in data[at:at + 16]))
    return out


def build(header, glslang, cross):
    """The header's text."""
    names = " and ".join(source for source, _ in header.shaders)
    lines = [
        "// SPDX-License-Identifier: GPL-3.0-or-later",
        "// Copyright (C) 2026 The Reluva contributors",
        f"// Generated by tools/shaders.py from {names}, with glslang {GLSLANG_VERSION} and",
        f"// spirv-cross {SPIRV_CROSS_VERSION}. Do not edit.",
        f"// Inputs' SHA-256: {inputs_hash(header)}",
        "#pragma once",
        "#include <cstddef>",
        "#include <cstdint>",
        f"namespace {header.namespace} {{",
    ]
    with tempfile.TemporaryDirectory() as tmp:
        for source, name in header.shaders:
            spv = os.path.join(tmp, source + ".spv")
            metal = os.path.join(tmp, source + ".metal")
            run(glslang, "-V", "--quiet", os.path.join(header.folder(), source), "-o", spv)
            run(cross, "--msl", "--msl-version", "20000", spv, "--output", metal)
            with open(spv, "rb") as f:
                code = f.read()
            with open(metal, encoding="utf-8", newline="") as f:
                msl = f.read()
            if header.metal_buffers:
                msl = renumber(msl, header.metal_buffers)
            lines.append(f"alignas(4) inline const uint8_t {name}Spirv[] = {{")
            lines += spirv_table(code)
            lines.append("};")
            # One literal per line: Visual Studio refuses literals over 16 KB.
            lines.append(f"inline const char {name}Msl[] =")
            lines += [f'    R"msl({line}\n)msl"' for line in msl.split("\n")[:-1]]
            lines.append("    ;")
    lines.append(f"}} // namespace {header.namespace}")
    return "\n".join(lines) + "\n"


def chosen(paths):
    """The headers of the given sources, headers or folders: every one if none."""
    if not paths:
        return list(HEADERS)
    wanted = [os.path.relpath(os.path.abspath(p), root()) for p in paths]
    out = []
    for header in HEADERS:
        files = [header.path, *header.sources()]
        if any(f == w or f.startswith(w.rstrip("/") + "/") or w == "." for f in files for w in wanted):
            out.append(header)
    if not out:
        sys.exit("no shader header is made from " + ", ".join(paths))
    return out


def check():
    """Headers whose recorded inputs aren't their sources'."""
    stale = 0
    for header in HEADERS:
        with open(header.path, encoding="utf-8") as f:
            found = INPUTS_LINE.search(f.read())
        if not found or found.group(1) != inputs_hash(header):
            print(f"{header.path}: doesn't match {', '.join(header.sources())}; run python3 tools/shaders.py")
            stale += 1
    print(f"{stale} of {len(HEADERS)} shader headers out of date")
    return 1 if stale else 0


def verify():
    """Headers that, built again, differ from the ones committed."""
    glslang, cross = tools()
    differ = 0
    for header in HEADERS:
        with open(header.path, encoding="utf-8", newline="") as f:
            if f.read() != build(header, glslang, cross):
                print(f"{header.path}: built again, it differs; run python3 tools/shaders.py")
                differ += 1
    print(f"{differ} of {len(HEADERS)} shader headers differ when built again")
    return 1 if differ else 0


def main(args):
    os.chdir(root())
    if args == ["--check"]:
        return check()
    if args == ["--verify"]:
        return verify()
    if any(a.startswith("-") for a in args):
        sys.exit(__doc__)
    glslang, cross = tools()
    for header in chosen(args):
        text = build(header, glslang, cross)
        with open(header.path, "w", encoding="utf-8", newline="") as f:
            f.write(text)
        print(f"wrote {header.path}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
