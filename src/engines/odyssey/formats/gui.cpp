// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/formats/gui.h"

#include "common/text.h"

namespace reluva::odyssey {

namespace {

std::optional<GUIBorder> borderOf(const GFFStruct &s, const char *label) {
    const GFFStruct *b = s.getStruct(label);
    if (!b)
        return std::nullopt;
    GUIBorder out;
    out.corner = b->getString("CORNER");
    out.edge = b->getString("EDGE");
    out.fill = b->getString("FILL");
    out.fillStyle = int32_t(b->getInt("FILLSTYLE"));
    out.dimension = int32_t(b->getInt("DIMENSION"));
    out.innerOffset = int32_t(b->getInt("INNEROFFSET"));
    out.color = b->getFloat3("COLOR", {1, 1, 1});
    out.pulsing = b->getBool("PULSING");
    return out;
}

std::optional<GUIImage> imageOf(const GFFStruct &s, const char *label) {
    const GFFStruct *i = s.getStruct(label);
    if (!i)
        return std::nullopt;
    GUIImage out;
    out.image = i->getString("IMAGE");
    out.alignment = int32_t(i->getInt("ALIGNMENT"));
    out.drawStyle = int32_t(i->getInt("DRAWSTYLE"));
    out.flipStyle = int32_t(i->getInt("FLIPSTYLE"));
    out.rotate = i->getFloat("ROTATE");
    return out;
}

} // namespace

GUIControl readGUIControl(const GFFStruct &s) {
    GUIControl c;
    c.type = int32_t(s.getInt("CONTROLTYPE"));
    c.id = int32_t(s.getInt("ID", -1));
    c.tag = s.getString("TAG");
    if (const GFFStruct *e = s.getStruct("EXTENT"))
        c.extent = {int32_t(e->getInt("LEFT")), int32_t(e->getInt("TOP")), int32_t(e->getInt("WIDTH")),
                    int32_t(e->getInt("HEIGHT"))};
    c.border = borderOf(s, "BORDER");
    c.highlight = borderOf(s, "HILIGHT");
    c.selected = borderOf(s, "SELECTED");
    c.highlightSelected = borderOf(s, "HILIGHTSELECTED");
    c.progress = borderOf(s, "PROGRESS");
    c.thumb = imageOf(s, "THUMB");
    c.dir = imageOf(s, "DIR");
    if (const GFFStruct *t = s.getStruct("TEXT")) {
        GUIText text;
        text.font = t->getString("FONT");
        text.text = t->getString("TEXT");
        text.strref = uint32_t(t->getInt("STRREF", 0xffffffff));
        text.alignment = int32_t(t->getInt("ALIGNMENT"));
        if (t->find("COLOR"))
            text.color = t->getFloat3("COLOR");
        text.pulsing = t->getBool("PULSING");
        c.text = std::move(text);
    }
    if (s.find("COLOR"))
        c.color = s.getFloat3("COLOR");
    if (s.find("ALPHA"))
        c.alpha = s.getFloat("ALPHA");
    c.isSelected = s.getBool("ISSELECTED");
    c.maxValue = int32_t(s.getInt("MAXVALUE"));
    c.curValue = int32_t(s.getInt("CURVALUE"));
    c.drawMode = int32_t(s.getInt("DRAWMODE"));
    c.startFromLeft = s.getBool("STARTFROMLEFT");
    c.padding = int32_t(s.getInt("PADDING"));
    if (const GFFStruct *p = s.getStruct("PROTOITEM"))
        c.protoItem.push_back(readGUIControl(*p));
    if (const GFFStruct *b = s.getStruct("SCROLLBAR"))
        c.scrollBar.push_back(readGUIControl(*b));
    return c;
}

Error GUILayout::read(const GFF &gff) {
    _controls.clear();
    if (gff.kind() != "GUI ")
        return Error::fail("not a GUI file but " + gff.kind());
    _panel = readGUIControl(gff.root());
    if (_panel.type != int32_t(GUIControlType::kPanel))
        return Error::fail("its root isn't a panel but type " + std::to_string(_panel.type));
    for (const GFFStruct &s : gff.root().getList("CONTROLS"))
        _controls.push_back(readGUIControl(s));
    return Error::success();
}

const GUIControl *GUILayout::find(std::string_view tag) const {
    for (const GUIControl &c : _controls)
        if (text::equalsIgnoreCase(c.tag, tag))
            return &c;
    return nullptr;
}

} // namespace reluva::odyssey
