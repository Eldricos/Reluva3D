// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/key_mapping.h"

#include "common/fs.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/resources.h"

#include <algorithm>
#include <cstdlib>
#include <map>

namespace reluva::odyssey {

namespace {

constexpr uint32_t kNoString = 0xffffffff;
// dialog.tlk's: "Key Mapping", "Key", "None Set", "Invalid Key", "Key already used".
constexpr uint32_t kTitleString = 48142;
constexpr uint32_t kKeyString = 48015;
constexpr uint32_t kNoneSetString = 48144;
constexpr uint32_t kInvalidString = 48145;
constexpr uint32_t kUsedString = 48146;

Error readLayout(const kotor::Resources &resources, const std::string &name, GUILayout &layout) {
    std::vector<uint8_t> bytes;
    GFF gff;
    Error err = resources.read(name, resourceTypeOf("gui"), bytes);
    if (!err)
        err = gff.read(bytes);
    if (!err)
        err = layout.read(gff);
    return err ? Error::fail(name + ".gui: " + err.message) : Error::success();
}

Error readTable(const kotor::Resources &resources, const std::string &name, TwoDA &table) {
    std::vector<uint8_t> bytes;
    Error err = resources.read(name, resourceTypeOf("2da"), bytes);
    if (!err)
        err = table.parse(bytes);
    return err ? Error::fail(name + ".2da: " + err.message) : Error::success();
}

uint32_t number(std::string_view cell) {
    return cell.empty() || cell == "****" ? kNoString : uint32_t(std::strtoul(std::string(cell).c_str(), nullptr, 10));
}

const GUIControl *find(const GUILayout &layout, std::string_view tag) {
    for (const GUIControl &c : layout.controls())
        if (fs::toLower(c.tag) == tag)
            return &c;
    return nullptr;
}

bool inside(const GUIExtent &box, int x, int y) {
    return x >= box.left && x < box.left + box.width && y >= box.top && y < box.top + box.height;
}

} // namespace

Error KeyMapping::open(const kotor::Resources &resources, GUIPainter &painter, const std::vector<kotor::KeyCode> &keys,
                       int width, int height) {
    _painter = &painter;
    _keys = keys;
    _width = width;
    _height = height;
    _awaiting = -1;
    if (Error err = readLayout(resources, "optkeymapping", _list))
        return err;
    if (Error err = readLayout(resources, "optkeyentry", _entry))
        return err;
    TwoDA keymap;
    TwoDA bindable;
    if (Error err = readTable(resources, "keymap", keymap))
        return err;
    if (Error err = readTable(resources, "bindablekeys", bindable))
        return err;
    _labels.clear();
    _descriptions.clear();
    for (const kotor::ControlAction &a : kotor::controlTable()) {
        const int row = keymap.rowIndex(a.row);
        _labels.push_back(row < 0 ? kNoString : number(keymap.cell(size_t(row), "actionstrref")));
        _descriptions.push_back(row < 0 ? kNoString : number(keymap.cell(size_t(row), "descstrref")));
    }
    _keyNames.clear();
    for (size_t row = 0; row < bindable.rows(); ++row)
        _keyNames.push_back({number(bindable.cell(row, "keynamestrref")), bindable.cell(row, "bindable") == "1"});
    showPage(0);
    return Error::success();
}

void KeyMapping::showPage(int page) {
    _page = page;
    _first = 0;
    _rows.clear();
    for (size_t i = 0; i < kotor::controlTable().size(); ++i)
        if (kotor::controlTable()[i].page == page)
            _rows.push_back(i);
    // By their place on the page, as the table's sortpos gives it.
    std::stable_sort(_rows.begin(), _rows.end(), [](size_t a, size_t b) {
        return kotor::controlTable()[a].sortPos < kotor::controlTable()[b].sortPos;
    });
}

std::string KeyMapping::text(uint32_t strref) const {
    GUIText t;
    t.strref = strref;
    return _painter->textOf(t);
}

std::string KeyMapping::rowText(size_t action) const {
    const kotor::KeyCode row = _keys[action] - kotor::kFirstKeyCode;
    const uint32_t name = row >= 0 && size_t(row) < _keyNames.size() ? _keyNames[size_t(row)].strref : kNoneSetString;
    return text(_labels[action]) + ": " + text(name);
}

GUIExtent KeyMapping::box(const GUILayout &layout) const {
    return placePanel(layout.panel().extent, GUIPlacement::kCentred640, _width, _height);
}

const GUIControl *KeyMapping::controlAt(const GUILayout &layout, int x, int y) const {
    const GUIExtent p = box(layout);
    const GUIControl *found = nullptr;
    for (const GUIControl &c : layout.controls())
        if (GUIControlType(c.type) == GUIControlType::kButton &&
            inside({p.left + c.extent.left, p.top + c.extent.top, c.extent.width, c.extent.height}, x, y))
            found = &c;
    return found;
}

int KeyMapping::visibleRows() const {
    const GUIControl *list = find(_list, "lst_eventlist");
    if (!list || list->protoItem.empty() || list->protoItem[0].extent.height <= 0)
        return 0;
    return list->extent.height / (list->protoItem[0].extent.height + list->padding);
}

int KeyMapping::rowAt(int x, int y) const {
    const GUIControl *list = find(_list, "lst_eventlist");
    if (!list || list->protoItem.empty())
        return -1;
    const GUIControl &proto = list->protoItem[0];
    const GUIExtent p = box(_list);
    for (int i = 0; i < visibleRows() && _first + i < int(_rows.size()); ++i) {
        const GUIExtent at{p.left + proto.extent.left,
                           p.top + proto.extent.top + i * (proto.extent.height + list->padding), proto.extent.width,
                           proto.extent.height};
        if (inside(at, x, y))
            return _first + i;
    }
    return -1;
}

void KeyMapping::giveKey(kotor::KeyCode code) {
    const kotor::KeyCode row = code - kotor::kFirstKeyCode;
    if (code < 0 || row < 0 || size_t(row) >= _keyNames.size() || !_keyNames[size_t(row)].bindable) {
        _note = kInvalidString;
        return;
    }
    // Two actions that work in the same place can't share a key (guessed).
    const std::string_view context = kotor::controlTable()[size_t(_awaiting)].context;
    for (size_t i = 0; i < _keys.size(); ++i)
        if (int(i) != _awaiting && _keys[i] == code && kotor::controlTable()[i].context == context) {
            _note = kUsedString;
            return;
        }
    _keys[size_t(_awaiting)] = code;
    _awaiting = -1;
}

KeyMappingResult KeyMapping::event(const Event &ev) {
    if (_awaiting >= 0) {
        // The next key pressed is the action's; Escape or Cancel leaves it as it was (guessed).
        if (ev.type == EventType::kKeyDown && !ev.repeat) {
            if (ev.key == key::kEscape)
                _awaiting = -1;
            else
                giveKey(kotor::eventKey(ev.key));
        } else if (ev.type == EventType::kMouseUp) {
            const GUIControl *c = controlAt(_entry, ev.mouseX, ev.mouseY);
            if (c && fs::toLower(c->tag) == "btn_cancel")
                _awaiting = -1;
        }
        return KeyMappingResult::kOpen;
    }
    switch (ev.type) {
    case EventType::kMouseMove: {
        const GUIControl *c = controlAt(_list, ev.mouseX, ev.mouseY);
        _hovered = c ? fs::toLower(c->tag) : std::string();
        _hoveredRow = rowAt(ev.mouseX, ev.mouseY);
        break;
    }
    case EventType::kMouseDown: {
        const GUIControl *c = controlAt(_list, ev.mouseX, ev.mouseY);
        _pressed = c ? fs::toLower(c->tag) : rowAt(ev.mouseX, ev.mouseY) >= 0 ? "row" : std::string();
        break;
    }
    case EventType::kMouseUp: {
        const GUIControl *c = controlAt(_list, ev.mouseX, ev.mouseY);
        const std::string at = c ? fs::toLower(c->tag) : std::string();
        const int row = rowAt(ev.mouseX, ev.mouseY);
        const std::string pressed = _pressed;
        _pressed.clear();
        if (pressed == "row" && row >= 0) {
            _awaiting = int(_rows[size_t(row)]);
            _note = kNoString;
        } else if (pressed.empty() || at != pressed) {
            break;
        } else if (at == "btn_accept") {
            return KeyMappingResult::kAccepted;
        } else if (at == "btn_cancel") {
            return KeyMappingResult::kCancelled;
        } else if (at == "btn_default") {
            for (size_t i = 0; i < _keys.size(); ++i)
                _keys[i] = kotor::controlTable()[i].key;
        } else if (at == "btn_filter_move") {
            showPage(0);
        } else if (at == "btn_filter_game") {
            showPage(1);
        } else if (at == "btn_filter_mini") {
            showPage(2);
        }
        break;
    }
    case EventType::kMouseWheel:
        _first = std::clamp(_first - ev.wheelY, 0, std::max(0, int(_rows.size()) - visibleRows()));
        break;
    case EventType::kKeyDown:
        if (ev.key == key::kEscape)
            return KeyMappingResult::kCancelled;
        break;
    default:
        break;
    }
    return KeyMappingResult::kOpen;
}

void KeyMapping::draw(Surface &overlay) const {
    std::map<std::string, GUIControlState> state;
    if (_awaiting < 0 && !_hovered.empty())
        state[_hovered].highlighted = true;
    _painter->draw(overlay, _list, GUIPlacement::kCentred640, state);
    // The page's rows, the list's prototype stepped down by its height.
    const GUIControl *list = find(_list, "lst_eventlist");
    if (list && !list->protoItem.empty()) {
        const GUIControl &proto = list->protoItem[0];
        const GUIExtent p = box(_list);
        for (int i = 0; i < visibleRows() && _first + i < int(_rows.size()); ++i) {
            GUIControlState row;
            row.text = rowText(_rows[size_t(_first + i)]);
            row.highlighted = _awaiting < 0 && _hoveredRow == _first + i;
            _painter->drawControl(overlay, proto, p.left, p.top + i * (proto.extent.height + list->padding), row);
        }
    }
    if (_awaiting < 0)
        return;
    // The key's box: which action, what it does, its key now (guessed).
    const size_t a = size_t(_awaiting);
    std::map<std::string, GUIControlState> entry;
    entry["lbl_title"].text = text(kTitleString);
    entry["lbl_eventname"].text = text(_labels[a]);
    entry["lbl_instructions"].text = text(_descriptions[a]);
    entry["lbl_newkey"].text = text(kKeyString);
    const std::string current = rowText(a);
    entry["edt_newkey"].text = current.substr(current.find(": ") + 2);
    if (_note != kNoString)
        entry["lbl_desc"].text = text(_note);
    _painter->draw(overlay, _entry, GUIPlacement::kCentred640, entry);
}

} // namespace reluva::odyssey
