// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/options_menu.h"

#include "common/fs.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/resources.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <optional>
#include <string_view>

namespace reluva::odyssey {

namespace {

constexpr int kScreens = 6;

// A switch, a slider or a choice and the option it sets, matched by the
// control's label, which names the option's ini key (inferred).
struct Binding {
    OptionsScreen screen;
    std::string_view tag; // in lower case; a choice's, its left and right buttons the tag and "left", "right"
    std::string_view option;
};

constexpr Binding kBindings[] = {
    {OptionsScreen::kGameplay, "cb_invertcam", "mouse_look"},
    {OptionsScreen::kGameplay, "cb_levelup", "auto_level_up"},
    {OptionsScreen::kGameplay, "cb_autosave", "autosave"},
    {OptionsScreen::kGameplay, "cb_reverse", "reverse_minigame_y"},
    {OptionsScreen::kGameplay, "cb_disablemove", "combat_movement"},
    {OptionsScreen::kGameplay, "btn_diff", "difficulty"},
    {OptionsScreen::kAutoPause, "cb_enemysighted", "pause_enemy_sighted"},
    {OptionsScreen::kAutoPause, "cb_partykilled", "pause_party_killed"},
    {OptionsScreen::kAutoPause, "cb_actionmenu", "pause_action_menu"},
    {OptionsScreen::kAutoPause, "cb_endround", "pause_end_of_round"},
    {OptionsScreen::kAutoPause, "cb_triggers", "pause_new_target"},
    {OptionsScreen::kAutoPause, "cb_minesighted", "pause_mine_sighted"},
    {OptionsScreen::kGraphics, "sli_gamma", "brightness"},
    {OptionsScreen::kGraphics, "cb_shadows", "shadows"},
    {OptionsScreen::kGraphics, "cb_grass", "grass"},
    {OptionsScreen::kSound, "sli_music", "music_volume"},
    {OptionsScreen::kSound, "sli_vo", "voice_volume"},
    {OptionsScreen::kSound, "sli_fx", "effects_volume"},
    {OptionsScreen::kSound, "sli_movie", "movie_volume"},
    {OptionsScreen::kMouse, "sli_mousesen", "mouse_sensitivity"},
    {OptionsScreen::kMouse, "cb_revbuttons", "reverse_mouse_buttons"},
};

// The binding a control sets, and for a choice's arrows, the way: the
// difficulty is btn_difficulty, its arrows btn_diffleft and btn_diffright.
const Binding *bindingOf(OptionsScreen screen, const std::string &tag, int &step) {
    step = 0;
    for (const Binding &b : kBindings) {
        if (b.screen != screen)
            continue;
        if (tag == b.tag)
            return &b;
        if (b.option == "difficulty") {
            if (tag == std::string(b.tag) + "left")
                step = -1;
            else if (tag == std::string(b.tag) + "right")
                step = 1;
            else if (tag != "btn_difficulty")
                continue;
            return &b;
        }
    }
    return nullptr;
}

// Where a screen's button leads.
std::optional<OptionsScreen> leadsTo(OptionsScreen screen, const std::string &tag) {
    if (screen == OptionsScreen::kMain) {
        if (tag == "btn_gameplay")
            return OptionsScreen::kGameplay;
        if (tag == "btn_autopause")
            return OptionsScreen::kAutoPause;
        if (tag == "btn_graphics")
            return OptionsScreen::kGraphics;
        if (tag == "btn_sound")
            return OptionsScreen::kSound;
        return std::nullopt;
    }
    if (screen == OptionsScreen::kGameplay && tag == "btn_mouse")
        return OptionsScreen::kMouse;
    if (tag == "btn_back")
        return screen == OptionsScreen::kMouse ? OptionsScreen::kGameplay : OptionsScreen::kMain;
    return std::nullopt;
}

bool answers(const GUIControl &c) {
    const auto t = GUIControlType(c.type);
    return t == GUIControlType::kButton || t == GUIControlType::kToggle || t == GUIControlType::kSlider;
}

} // namespace

const char *optionsLayout(OptionsScreen screen) {
    static const char *const kNames[kScreens] = {"optionsmain", "optgameplay", "optautopause",
                                                 "optgraphics", "optsound",    "optmouse"};
    return kNames[size_t(screen)];
}

Error OptionsMenu::open(const kotor::Resources &resources, GUIPainter &painter, const kotor::GameOptions &options,
                        const std::vector<kotor::KeyCode> &keys, int width, int height) {
    _resources = &resources;
    _painter = &painter;
    _options = options;
    _keys = keys;
    _mappingKeys = false;
    _width = width;
    _height = height;
    _screen = OptionsScreen::kMain;
    _pages.assign(kScreens, {});
    for (int i = 0; i < kScreens; ++i) {
        const std::string name = optionsLayout(OptionsScreen(i));
        std::vector<uint8_t> bytes;
        GFF gff;
        Error err = resources.read(name, resourceTypeOf("gui"), bytes);
        if (!err)
            err = gff.read(bytes);
        if (!err)
            err = _pages[size_t(i)].layout.read(gff);
        if (err)
            return Error::fail(name + ".gui: " + err.message);
    }
    // The difficulties' names, by level (the Gameplay screen's choice).
    _difficulties.clear();
    std::vector<uint8_t> bytes;
    TwoDA table;
    if (!resources.read("difficultyopt", resourceTypeOf("2da"), bytes) && !table.parse(bytes))
        for (size_t row = 0; row < table.rows(); ++row) {
            const std::string_view name = table.cell(row, "name");
            if (!name.empty() && name != "****")
                _difficulties.push_back(uint32_t(std::strtoul(std::string(name).c_str(), nullptr, 10)));
        }
    return Error::success();
}

GUIExtent OptionsMenu::box() const {
    // Centred in the window as the screens' 640 x 480 (guessed: which
    // panels the program moves isn't traced).
    return placePanel(page().layout.panel().extent, GUIPlacement::kCentred640, _width, _height);
}

const GUIControl *OptionsMenu::controlAt(int x, int y) const {
    const GUIExtent p = box();
    const GUIControl *found = nullptr;
    for (const GUIControl &c : page().layout.controls()) {
        if (!answers(c))
            continue;
        const int cx = p.left + c.extent.left;
        const int cy = p.top + c.extent.top;
        if (x >= cx && x < cx + c.extent.width && y >= cy && y < cy + c.extent.height)
            found = &c;
    }
    return found;
}

void OptionsMenu::slide(const GUIControl &c, int x) {
    int step = 0;
    const Binding *b = bindingOf(_screen, fs::toLower(c.tag), step);
    if (!b || c.extent.width <= 0)
        return;
    const int at = x - box().left - c.extent.left;
    _options.set(b->option, (std::clamp(at, 0, c.extent.width) * c.maxValue + c.extent.width / 2) / c.extent.width);
}

void OptionsMenu::resetScreen() {
    const kotor::GameOptions defaults;
    for (const Binding &b : kBindings)
        if (b.screen == _screen)
            _options.set(b.option, defaults.get(b.option));
}

void OptionsMenu::press(const GUIControl &c) {
    const std::string tag = fs::toLower(c.tag);
    if (tag == "btn_back" && _screen == OptionsScreen::kMain)
        return;
    if (const std::optional<OptionsScreen> next = leadsTo(_screen, tag)) {
        _screen = *next;
        return;
    }
    if (_screen == OptionsScreen::kGameplay && tag == "btn_keymap") {
        if (!_mapping.open(*_resources, *_painter, _keys, _width, _height))
            _mappingKeys = true;
        return;
    }
    if (tag == "btn_default") {
        resetScreen();
        return;
    }
    int step = 0;
    const Binding *b = bindingOf(_screen, tag, step);
    if (!b || GUIControlType(c.type) == GUIControlType::kSlider)
        return;
    if (GUIControlType(c.type) == GUIControlType::kToggle)
        _options.set(b->option, !_options.get(b->option));
    else if (step != 0)
        _options.set(b->option, _options.get(b->option) + step);
}

bool OptionsMenu::event(const Event &ev) {
    if (_mappingKeys) {
        // OK keeps the screen's keys, Cancel the ones there were.
        const KeyMappingResult r = _mapping.event(ev);
        if (r == KeyMappingResult::kAccepted)
            _keys = _mapping.keys();
        _mappingKeys = r == KeyMappingResult::kOpen;
        return false;
    }
    const GUIControl *at = nullptr;
    switch (ev.type) {
    case EventType::kMouseMove:
        at = controlAt(ev.mouseX, ev.mouseY);
        _hovered = at ? at->tag : std::string();
        if (_sliding && at && fs::toLower(at->tag) == _pressed)
            slide(*at, ev.mouseX);
        break;
    case EventType::kMouseDown:
        at = controlAt(ev.mouseX, ev.mouseY);
        _hovered = at ? at->tag : std::string();
        _pressed = at ? fs::toLower(at->tag) : std::string();
        _sliding = at && GUIControlType(at->type) == GUIControlType::kSlider;
        if (_sliding)
            slide(*at, ev.mouseX);
        break;
    case EventType::kMouseUp: {
        at = controlAt(ev.mouseX, ev.mouseY);
        const bool chosen = at && fs::toLower(at->tag) == _pressed;
        _pressed.clear();
        _sliding = false;
        if (!chosen)
            break;
        // The first screen's Close closes the menu.
        if (_screen == OptionsScreen::kMain && fs::toLower(at->tag) == "btn_back")
            return true;
        press(*at);
        _hovered.clear();
        break;
    }
    case EventType::kKeyDown:
        // Escape as a screen's Close (guessed).
        if (ev.key == key::kEscape) {
            if (_screen == OptionsScreen::kMain)
                return true;
            _screen = _screen == OptionsScreen::kMouse ? OptionsScreen::kGameplay : OptionsScreen::kMain;
        }
        break;
    default:
        break;
    }
    return false;
}

void OptionsMenu::draw(Surface &overlay) const {
    if (_mappingKeys) {
        _mapping.draw(overlay);
        return;
    }
    std::map<std::string, GUIControlState> state;
    if (!_hovered.empty())
        state[fs::toLower(_hovered)].highlighted = true;
    for (const Binding &b : kBindings) {
        if (b.screen != _screen)
            continue;
        const int value = _options.get(b.option);
        if (b.option == "difficulty") {
            GUIText t;
            t.strref = size_t(value) < _difficulties.size() ? _difficulties[size_t(value)] : 0xffffffff;
            state["btn_difficulty"].text = _painter->textOf(t);
        } else if (b.tag.starts_with("sli_")) {
            state[std::string(b.tag)].value = value;
        } else {
            state[std::string(b.tag)].selected = value != 0;
        }
    }
    _painter->draw(overlay, page().layout, GUIPlacement::kCentred640, state);
}

} // namespace reluva::odyssey
