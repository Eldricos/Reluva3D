// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/loading_screen.h"

#include "common/fs.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/resources.h"

#include <cstdlib>
#include <map>

namespace reluva::odyssey {

namespace {

Error readGFF(const kotor::Resources &resources, const std::string &resref, std::string_view type, GFF &gff) {
    std::vector<uint8_t> bytes;
    Error err = resources.read(resref, resourceTypeOf(type), bytes);
    if (!err)
        err = gff.read(bytes);
    return err ? Error::fail(resref + "." + std::string(type) + ": " + err.message) : Error::success();
}

Error readTable(const kotor::Resources &resources, const std::string &name, TwoDA &table) {
    std::vector<uint8_t> bytes;
    Error err = resources.read(name, resourceTypeOf("2da"), bytes);
    if (!err)
        err = table.parse(bytes);
    return err ? Error::fail(name + ".2da: " + err.message) : Error::success();
}

// The column's row `next`, or row 0 once past the last, moving `next` on
// past the row taken (0x5f0aef to 0x5f0c49).
uint32_t nextHint(const TwoDA &hints, std::string_view column, int &next) {
    if (next < 0 || size_t(next) >= hints.rows())
        next = 0;
    const std::string cell(hints.cell(size_t(next), column));
    ++next;
    return cell.empty() || cell == "****" ? 0xffffffff : uint32_t(std::strtoul(cell.c_str(), nullptr, 10));
}

} // namespace

Error LoadingScreen::open(const kotor::Resources &resources, GUIPainter &painter, HintKind kind, LoadingHints &hints) {
    _painter = &painter;
    _progress = 0;
    GFF gui;
    if (Error err = readGFF(resources, "loadscreen", "gui", gui))
        return err;
    if (Error err = _layout.read(gui))
        return Error::fail("loadscreen.gui: " + err.message);

    GFF ifo;
    GFF are;
    if (Error err = readGFF(resources, "module", "ifo", ifo))
        return err;
    const std::vector<GFFStruct> &areas = ifo.root().getList("Mod_Area_list");
    if (areas.empty())
        return Error::fail("module.ifo names no area");
    if (Error err = readGFF(resources, areas[0].getString("Area_Name"), "are", are))
        return err;
    TwoDA screens;
    if (Error err = readTable(resources, "loadscreens", screens))
        return err;
    const int64_t id = are.root().getInt("LoadScreenID");
    // A row past the table's end takes its first, `default` (guessed).
    const size_t row = id >= 0 && size_t(id) < screens.rows() ? size_t(id) : 0;
    _picture = std::string(screens.cell(row, "bmpresref"));
    _music = std::string(screens.cell(row, "musicresref"));

    TwoDA hintTable;
    if (Error err = readTable(resources, "loadscreenhints", hintTable))
        return err;
    _hint = kind == HintKind::kGameplay ? nextHint(hintTable, "gameplayhint", hints.gameplay)
                                        : nextHint(hintTable, "storyhint", hints.story);
    return Error::success();
}

void LoadingScreen::draw(Surface &overlay) const {
    std::map<std::string, GUIControlState> state;
    // The area's picture over the panel, the layout naming none (guessed).
    state[fs::toLower(_layout.panel().tag)].picture = _picture;
    GUIText t;
    t.strref = _hint;
    state["lbl_hint"].text = _hint == 0xffffffff ? " " : _painter->textOf(t);
    state["pb_progress"].value = _progress;
    _painter->draw(overlay, _layout, GUIPlacement::kCentred640, state);
}

} // namespace reluva::odyssey
