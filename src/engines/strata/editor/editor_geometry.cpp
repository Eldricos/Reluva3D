// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The editor's joining of what's dropped to what it touches
// (docs/engines/strata/systems/editor.md).

#include "engines/strata/editor/editor.h"

#include <string>
#include <vector>

namespace reluva::strata {

namespace {

std::string joinedText(const edit::Joined &j) {
    std::string out;
    const auto part = [&out](int n, const char *one, const char *many) {
        if (n == 0)
            return;
        out += out.empty() ? "" : ", ";
        out += n == 1 ? std::string(one) : std::to_string(n) + " " + many;
    };
    part(j.vertices, "a vertex merged", "vertices merged");
    part(j.splits, "a wall split", "walls split");
    part(j.openings, "an opening made", "openings made");
    part(j.removed, "a wall removed", "walls removed");
    part(int(j.goneSectors.size()), "a sector of no area removed", "sectors of no area removed");
    return out;
}

} // namespace

void Editor::joinDropped(const std::vector<int> &vertices) {
    const edit::Joined joined = edit::joinMoved(_level, vertices);
    if (!joined.any())
        return;
    // Vertex and wall numbers have changed; sector numbers only if one went.
    if (_mode != Mode::kSectors || !joined.goneSectors.empty())
        _selection.clear();
    status("Joined: " + joinedText(joined) + ".");
}

} // namespace reluva::strata
