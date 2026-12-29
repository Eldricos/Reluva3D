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
#include <array>
#include <cstdlib>
#include <map>
#include <optional>
#include <string_view>

namespace reluva::odyssey {

namespace {

constexpr int kScreens = 10;

// The Screen Resolution screen's sizes: the display's 32-bit modes of
// these, the only ones the game takes (0x6db218).
constexpr std::pair<int, int> kResolutions[] = {{800, 600}, {1024, 768}, {1280, 960}, {1600, 1200}};

// The Feedback screen's list: each row's name, description and option
// (0x6dbc00, its order from the jump table at 0x6dbea8; each row's
// handler flips its bit of the game options, 0x6d8f70 to 0x6d94c0).
struct FeedbackRow {
    uint32_t name;
    uint32_t description;
    std::string_view option;
};

constexpr FeedbackRow kFeedbackRows[] = {
    {42279, 42286, "hide_unequippable"}, {42280, 42287, "tutorial_popups"},  {42281, 42288, "subtitles"},
    {42283, 42289, "mini_map"},          {42285, 42291, "floating_numbers"}, {42450, 42451, "status_summary"},
    {49061, 49065, "hide_gui"},          {49062, 49066, "small_fonts"},      {49115, 49114, "tooltips"},
};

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
    {OptionsScreen::kGraphicsAdvanced, "btn_texqual", "texture_quality"},
    {OptionsScreen::kGraphicsAdvanced, "cb_framebuff", "frame_buffer"},
    {OptionsScreen::kGraphicsAdvanced, "cb_softshadows", "soft_shadows"},
    {OptionsScreen::kGraphicsAdvanced, "cb_vsync", "vsync"},
    {OptionsScreen::kSoundAdvanced, "cb_forcesoftware", "force_software"},
};

// A choice of set values: its button shows the value's name, and its
// arrows, the button's tag and "left" or "right", step to the one
// before or after. A list ends at its fifth value or a -1.
struct Choice {
    OptionsScreen screen;
    std::string_view tag;
    std::string_view option;
    std::array<int, 5> values;
    std::array<uint32_t, 5> names;
};

constexpr Choice kChoices[] = {
    // Named at 0x6d9b20; the program's arrows stop at the most the card
    // takes (0x6dae90, 0x44ed20), here the most named (Reluva's).
    {OptionsScreen::kGraphicsAdvanced,
     "btn_antialias",
     "anti_aliasing",
     {0, 2, 4, 6, 8},
     {47996, 47997, 47999, 49124, 49125}},
    // Halved down to 1 and doubled up to the card's most (0x6daf30,
    // 0x6daf80), named at 0x6d9c20; the most as for anti-aliasing.
    {OptionsScreen::kGraphicsAdvanced,
     "btn_anisotropy",
     "anisotropy",
     {1, 2, 4, 8, 16},
     {49079, 49080, 49081, 49082, 49083}},
    // Named at 0x6d87b4; up to 3 or the sound card's most (0x6da550),
    // here 3.
    {OptionsScreen::kSoundAdvanced, "btn_eax", "eax", {0, 1, 2, 3, -1}, {48573, 48574, 48575, 48576, 0xffffffff}},
};

// The list's place of a value: the last at or under it, or the first.
size_t placeOf(const Choice &c, int value) {
    size_t at = 0;
    for (size_t i = 0; i < c.values.size() && c.values[i] >= 0; ++i)
        if (c.values[i] <= value)
            at = i;
    return at;
}

// The choice whose arrow a tag is, and which way: -1 or 1.
const Choice *choiceArrow(OptionsScreen screen, const std::string &tag, int &step) {
    for (const Choice &c : kChoices) {
        if (c.screen != screen)
            continue;
        if (tag == std::string(c.tag) + "left")
            step = -1;
        else if (tag == std::string(c.tag) + "right")
            step = 1;
        else
            continue;
        return &c;
    }
    return nullptr;
}

// The screen a screen's OK, Close or Escape goes back to.
OptionsScreen parentOf(OptionsScreen screen) {
    switch (screen) {
    case OptionsScreen::kMouse:
        return OptionsScreen::kGameplay;
    case OptionsScreen::kResolution:
    case OptionsScreen::kGraphicsAdvanced:
        return OptionsScreen::kGraphics;
    case OptionsScreen::kSoundAdvanced:
        return OptionsScreen::kSound;
    default:
        return OptionsScreen::kMain;
    }
}

// The binding a control sets, and for a choice's arrows, the way: the
// difficulty is btn_difficulty, its arrows btn_diffleft and btn_diffright.
const Binding *bindingOf(OptionsScreen screen, const std::string &tag, int &step) {
    step = 0;
    for (const Binding &b : kBindings) {
        if (b.screen != screen)
            continue;
        if (tag == b.tag)
            return &b;
        if (b.option == "difficulty" || b.option == "texture_quality") {
            if (tag == std::string(b.tag) + "left")
                step = -1;
            else if (tag == std::string(b.tag) + "right")
                step = 1;
            else if (tag != "btn_difficulty" && tag != b.tag)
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
        if (tag == "btn_feedback")
            return OptionsScreen::kFeedback;
        return std::nullopt;
    }
    if (screen == OptionsScreen::kGameplay && tag == "btn_mouse")
        return OptionsScreen::kMouse;
    if (screen == OptionsScreen::kGraphics && tag == "btn_resolution")
        return OptionsScreen::kResolution;
    if (screen == OptionsScreen::kGraphics && tag == "btn_advanced")
        return OptionsScreen::kGraphicsAdvanced;
    if (screen == OptionsScreen::kSound && tag == "btn_advanced")
        return OptionsScreen::kSoundAdvanced;
    if (screen == OptionsScreen::kResolution && tag == "btn_cancel")
        return OptionsScreen::kGraphics;
    if (tag == "btn_back")
        return parentOf(screen);
    return std::nullopt;
}

bool answers(const GUIControl &c) {
    const auto t = GUIControlType(c.type);
    return t == GUIControlType::kButton || t == GUIControlType::kToggle || t == GUIControlType::kSlider;
}

} // namespace

const char *optionsLayout(OptionsScreen screen) {
    static const char *const kNames[kScreens] = {"optionsmain",    "optgameplay", "optautopause", "optgraphics",
                                                 "optsound",       "optmouse",    "optfeedback",  "optresolution",
                                                 "optgraphicsadv", "optsoundadv"};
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
    // Texture quality's names, by its level, the table's row (0x6d99d0).
    _texturePacks.clear();
    TwoDA packs;
    if (!resources.read("texpacks", resourceTypeOf("2da"), bytes) && !packs.parse(bytes))
        for (size_t row = 0; row < packs.rows(); ++row)
            _texturePacks.push_back(
                uint32_t(std::strtoul(std::string(packs.cell(row, "strrefname")).c_str(), nullptr, 10)));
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
    if (_screen == OptionsScreen::kFeedback)
        for (const FeedbackRow &r : kFeedbackRows)
            _options.set(r.option, defaults.get(r.option));
    for (const Choice &c : kChoices)
        if (c.screen == _screen)
            _options.set(c.option, defaults.get(c.option));
}

void OptionsMenu::leaveAdvanced(bool keep) {
    // OK keeps the screen's options, Cancel the ones there were (0x6db7a1).
    if (!keep)
        _options = _beforeAdvanced;
    _screen = parentOf(_screen);
}

int OptionsMenu::resolutionRowAt(int x, int y) const {
    if (_screen != OptionsScreen::kResolution)
        return -1;
    const GUIControl *list = page().layout.find("lb_resolutions");
    if (!list || list->protoItem.empty())
        return -1;
    const GUIControl &item = list->protoItem[0];
    const GUIExtent p = box();
    const int pitch = std::max(1, item.extent.height + list->padding);
    const int ix = p.left + item.extent.left;
    const int top = p.top + item.extent.top;
    if (x < ix || x >= ix + item.extent.width || y < top || y >= p.top + list->extent.top + list->extent.height)
        return -1;
    const int row = (y - top) / pitch;
    return row < int(std::size(kResolutions)) ? row : -1;
}

void OptionsMenu::chooseResolution(int row) {
    // A row or OK sets the mode and closes the screen (0x6d9ff0); here
    // it's written for the next start.
    if (row >= 0 && row < int(std::size(kResolutions)))
        _resolution = kResolutions[size_t(row)];
    _screen = OptionsScreen::kGraphics;
}

void OptionsMenu::drawResolutions(Surface &overlay) const {
    const GUIControl *list = page().layout.find("lb_resolutions");
    if (!list || list->protoItem.empty())
        return;
    const GUIControl &item = list->protoItem[0];
    const GUIExtent p = box();
    const int pitch = std::max(1, item.extent.height + list->padding);
    for (int i = 0; i < int(std::size(kResolutions)); ++i) {
        const auto [w, h] = kResolutions[size_t(i)];
        GUIControl at = item;
        at.extent.top += i * pitch;
        GUIControlState st;
        // The mode there is picked, as the program's list has it (0x6db4e4).
        st.selected = kResolutions[size_t(i)] == _resolution;
        st.highlighted = st.selected || i == _resolutionHovered;
        st.text = std::to_string(w) + " x " + std::to_string(h);
        _painter->drawControl(overlay, at, p.left, p.top, st);
    }
}

void OptionsMenu::scrollFeedback(int by) {
    const GUIControl *list = page().layout.find("lb_options");
    const int pitch = list && !list->protoItem.empty() ? list->protoItem[0].extent.height + list->padding : 0;
    const int shown = pitch > 0 ? list->extent.height / pitch : 1;
    const int last = std::max(0, int(std::size(kFeedbackRows)) - shown);
    _feedbackTop = std::clamp(_feedbackTop + by, 0, last);
}

int OptionsMenu::feedbackRowAt(int x, int y) const {
    if (_screen != OptionsScreen::kFeedback)
        return -1;
    const GUIControl *list = page().layout.find("lb_options");
    if (!list || list->protoItem.empty())
        return -1;
    const GUIControl &item = list->protoItem[0];
    const GUIExtent p = box();
    const int pitch = std::max(1, item.extent.height + list->padding);
    const int ix = p.left + item.extent.left;
    const int top = p.top + item.extent.top;
    if (x < ix || x >= ix + item.extent.width || y < top || y >= p.top + list->extent.top + list->extent.height)
        return -1;
    const int row = _feedbackTop + (y - top) / pitch;
    return row < int(std::size(kFeedbackRows)) ? row : -1;
}

void OptionsMenu::drawFeedback(Surface &overlay) const {
    const GUIControl *list = page().layout.find("lb_options");
    if (!list || list->protoItem.empty())
        return;
    const GUIControl &item = list->protoItem[0];
    const GUIExtent p = box();
    const int pitch = std::max(1, item.extent.height + list->padding);
    const int shown = (list->extent.top + list->extent.height - item.extent.top + list->padding) / pitch;
    if (!list->scrollBar.empty())
        _painter->drawScrollBar(overlay, list->scrollBar[0], p.left, p.top, _feedbackTop, shown,
                                int(std::size(kFeedbackRows)));
    for (int i = 0; i < shown && _feedbackTop + i < int(std::size(kFeedbackRows)); ++i) {
        const FeedbackRow &r = kFeedbackRows[size_t(_feedbackTop + i)];
        GUIControl at = item;
        at.extent.top += i * pitch;
        GUIControlState st;
        st.selected = _options.get(r.option) != 0;
        st.highlighted = _feedbackTop + i == _feedbackHovered;
        GUIText t;
        t.strref = r.name;
        st.text = _painter->textOf(t);
        _painter->drawControl(overlay, at, p.left, p.top, st);
    }
    const GUIControl *desc = page().layout.find("lb_desc");
    if (!desc || desc->protoItem.empty() || !desc->protoItem[0].text || _feedbackText == 0xffffffff)
        return;
    const GUIText &style = *desc->protoItem[0].text;
    GUIText t;
    t.strref = _feedbackText;
    _painter->drawText(
        overlay, style.font, _painter->textOf(t),
        {p.left + desc->extent.left, p.top + desc->extent.top, desc->protoItem[0].extent.width, desc->extent.height},
        style.alignment, style.color.value_or(std::array<float, 3>{1, 1, 1}), 1.0f, true);
}

void OptionsMenu::press(const GUIControl &c) {
    const std::string tag = fs::toLower(c.tag);
    if (tag == "btn_back" && _screen == OptionsScreen::kMain)
        return;
    const bool advanced = _screen == OptionsScreen::kGraphicsAdvanced || _screen == OptionsScreen::kSoundAdvanced;
    if (advanced && (tag == "btn_back" || tag == "btn_cancel")) {
        leaveAdvanced(tag == "btn_back");
        return;
    }
    if (const std::optional<OptionsScreen> next = leadsTo(_screen, tag)) {
        if (*next == OptionsScreen::kGraphicsAdvanced || *next == OptionsScreen::kSoundAdvanced)
            _beforeAdvanced = _options;
        _screen = *next;
        _feedbackTop = 0;
        _feedbackHovered = -1;
        _feedbackText = 0xffffffff;
        return;
    }
    if (_screen == OptionsScreen::kResolution && tag == "btn_ok") {
        int row = -1;
        for (size_t i = 0; i < std::size(kResolutions); ++i)
            if (kResolutions[i] == _resolution)
                row = int(i);
        chooseResolution(row);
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
    if (const Choice *choice = choiceArrow(_screen, tag, step)) {
        const size_t at = placeOf(*choice, _options.get(choice->option));
        const size_t to = step < 0 ? (at > 0 ? at - 1 : 0) : at + 1;
        if (to < choice->values.size() && choice->values[to] >= 0)
            _options.set(choice->option, choice->values[to]);
        return;
    }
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
        // A row hovered shows its description, which stays (0x6daa90).
        _feedbackHovered = feedbackRowAt(ev.mouseX, ev.mouseY);
        _resolutionHovered = resolutionRowAt(ev.mouseX, ev.mouseY);
        if (_feedbackHovered >= 0)
            _feedbackText = kFeedbackRows[size_t(_feedbackHovered)].description;
        at = controlAt(ev.mouseX, ev.mouseY);
        _hovered = at ? at->tag : std::string();
        if (_sliding && at && fs::toLower(at->tag) == _pressed)
            slide(*at, ev.mouseX);
        break;
    case EventType::kMouseWheel:
        // A row a notch (guessed).
        if (_screen == OptionsScreen::kFeedback && ev.wheelY != 0)
            scrollFeedback(-ev.wheelY);
        break;
    case EventType::kMouseDown:
        // The list's scroll bar's arrows move it a row (guessed).
        if (_screen == OptionsScreen::kFeedback)
            if (const GUIControl *list = page().layout.find("lb_options"); list && !list->scrollBar.empty())
                if (const int by =
                        _painter->scrollBarArrowAt(list->scrollBar[0], box().left, box().top, ev.mouseX, ev.mouseY)) {
                    scrollFeedback(by);
                    break;
                }
        _feedbackPressed = feedbackRowAt(ev.mouseX, ev.mouseY);
        _resolutionPressed = resolutionRowAt(ev.mouseX, ev.mouseY);
        at = controlAt(ev.mouseX, ev.mouseY);
        _hovered = at ? at->tag : std::string();
        _pressed = at ? fs::toLower(at->tag) : std::string();
        _sliding = at && GUIControlType(at->type) == GUIControlType::kSlider;
        if (_sliding)
            slide(*at, ev.mouseX);
        break;
    case EventType::kMouseUp: {
        const int row = feedbackRowAt(ev.mouseX, ev.mouseY);
        if (row >= 0 && row == _feedbackPressed) {
            const std::string_view option = kFeedbackRows[size_t(row)].option;
            _options.set(option, !_options.get(option));
        }
        _feedbackPressed = -1;
        const int resolution = resolutionRowAt(ev.mouseX, ev.mouseY);
        const bool resolutionChosen = resolution >= 0 && resolution == _resolutionPressed;
        _resolutionPressed = -1;
        if (resolutionChosen) {
            chooseResolution(resolution);
            _resolutionHovered = -1;
            break;
        }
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
            // An Advanced screen's as its Cancel (guessed).
            if (_screen == OptionsScreen::kGraphicsAdvanced || _screen == OptionsScreen::kSoundAdvanced)
                leaveAdvanced(false);
            else
                _screen = parentOf(_screen);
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
    std::map<std::string, GUIControlState> state = stateOf(_screen);
    if (!_hovered.empty())
        state[fs::toLower(_hovered)].highlighted = true;
    // The Screen Resolution screen is a window over the Graphics screen.
    if (_screen == OptionsScreen::kResolution)
        _painter->draw(overlay, _pages[size_t(OptionsScreen::kGraphics)].layout, GUIPlacement::kCentred640,
                       stateOf(OptionsScreen::kGraphics));
    _painter->draw(overlay, page().layout, GUIPlacement::kCentred640, state);
    if (_screen == OptionsScreen::kFeedback)
        drawFeedback(overlay);
    if (_screen == OptionsScreen::kResolution)
        drawResolutions(overlay);
}

std::map<std::string, GUIControlState> OptionsMenu::stateOf(OptionsScreen screen) const {
    std::map<std::string, GUIControlState> state;
    for (const Binding &b : kBindings) {
        if (b.screen != screen)
            continue;
        const int value = _options.get(b.option);
        if (b.option == "difficulty") {
            GUIText t;
            t.strref = size_t(value) < _difficulties.size() ? _difficulties[size_t(value)] : 0xffffffff;
            state["btn_difficulty"].text = _painter->textOf(t);
        } else if (b.option == "texture_quality") {
            GUIText t;
            t.strref = size_t(value) < _texturePacks.size() ? _texturePacks[size_t(value)] : 0xffffffff;
            state["btn_texqual"].text = _painter->textOf(t);
        } else if (b.tag.starts_with("sli_")) {
            state[std::string(b.tag)].value = value;
        } else {
            state[std::string(b.tag)].selected = value != 0;
        }
    }
    for (const Choice &c : kChoices) {
        if (c.screen != screen)
            continue;
        GUIText t;
        t.strref = c.names[placeOf(c, _options.get(c.option))];
        state[std::string(c.tag)].text = _painter->textOf(t);
    }
    return state;
}

} // namespace reluva::odyssey
