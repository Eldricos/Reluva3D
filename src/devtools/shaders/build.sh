#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
#
# Rebuilds compiled.h from the program here for trying programs (the
# render check's and common.unit.renderer3d's), by the shared script
# (tools/build_shaders.sh, which says what it needs). --check only compares.
set -eu
here=$(dirname "$0")
exec "$here/../../../tools/build_shaders.sh" "$@" "$here" reluva::probe::shaders
