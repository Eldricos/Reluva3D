#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
#
# Rebuilds compiled.h from the built-in shaders here, draw.vert and
# draw.frag, by the shared script (tools/build_shaders.sh, which says what
# it needs). Only needed after changing a shader; building Reluva uses the
# committed compiled.h. --check only compares.
set -eu
here=$(dirname "$0")
exec "$here/../../../../../tools/build_shaders.sh" "$@" "$here" reluva::shaders
