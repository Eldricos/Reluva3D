// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/chargen_menu.h"

#include "common/fs.h"
#include "common/random.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/kotor/names.h"
#include "engines/odyssey/kotor/resources.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::odyssey {

// By their descriptions, Scoundrel's, Scout's and Soldier's, in the
// program's table at 0x799444; its class bytes are filled in as it runs
// (inferred).
const std::array<ClassButton, 6> kClassButtons = {{
    {2, 0, 32109},
    {1, 0, 32110},
    {0, 0, 32111},
    {0, 1, 32111},
    {1, 1, 32110},
    {2, 1, 32109},
}};

namespace {

constexpr uint32_t kNoString = 0xffffffff;
constexpr size_t kNameLength = 24;      // the most a name typed can have (guessed)
constexpr uint32_t kMaleString = 646;   // dialog.tlk's "Male" (0x6d64d9)
constexpr uint32_t kFemaleString = 647; // and "Female"

// The layouts, by the screen's place in them.
const std::array<std::string_view, 11> kLayoutNames = {
    "classsel", "maincg",   "qorcpnl",  "quickpnl", "custpnl", "portcust",
    "abchrgen", "skchrgen", "ftchrgen", "name",     "confirm",
};

// tutorial.2da's rows for the skill and feat screens (0x6ef2b9, 0x6ed855).
constexpr int kSkillsTutorial = 17;
constexpr int kFeatsTutorial = 18;

// The tutorial window's button: Continue while another message follows,
// else OK (0x6a756a).
constexpr uint32_t kContinueString = 38623;
constexpr uint32_t kOKString = 1580;

// The ability screen's tags' prefixes, by kotor::kScreenAbilities.
const std::array<std::string_view, kotor::kAbilities> kAbilityTags = {"str", "dex", "con", "int", "wis", "cha"};

// The skill screen's: each skill's points button's, then its arrows'.
const std::array<std::pair<std::string_view, std::string_view>, kotor::kSkills> kSkillTags = {{
    {"computer_use", "com"},
    {"demolitions", "dem"},
    {"stealth", "ste"},
    {"awareness", "awa"},
    {"persuade", "per"},
    {"repair", "rep"},
    {"security", "sec"},
    {"treat_injury", "tre"},
}};

// The summary's labels a new character has nothing for: a level-up's old
// and new values (guessed).
const std::array<std::string_view, 20> kLevelUpLabels = {
    "old_fort_lbl",  "old_refl_lbl",   "old_will_lbl",   "new_fort_lbl",   "new_refl_lbl",
    "new_will_lbl",  "fort_arrow_lbl", "refl_arrow_lbl", "will_arrow_lbl", "old_lbl",
    "new_lbl",       "old_vit_lbl",    "old_def_lbl",    "new_vit_lbl",    "new_def_lbl",
    "vit_arrow_lbl", "def_arrow_lbl",  "lbl_fortitude",  "lbl_reflex",     "lbl_will",
};

Error readLayout(const kotor::Resources &resources, std::string_view name, GUILayout &layout) {
    std::vector<uint8_t> bytes;
    GFF gff;
    Error err = resources.read(std::string(name), resourceTypeOf("gui"), bytes);
    if (!err)
        err = gff.read(bytes);
    if (!err)
        err = layout.read(gff);
    return err ? Error::fail(std::string(name) + ".gui: " + err.message) : Error::success();
}

Error readTable(const kotor::Resources &resources, const std::string &name, TwoDA &table) {
    std::vector<uint8_t> bytes;
    Error err = resources.read(name, resourceTypeOf("2da"), bytes);
    if (!err)
        err = table.parse(bytes);
    return err ? Error::fail(name + ".2da: " + err.message) : Error::success();
}

bool inside(const GUIExtent &box, int x, int y) {
    return x >= box.left && x < box.left + box.width && y >= box.top && y < box.top + box.height;
}

// A number shown in a label.
GUIControlState shows(int n) {
    GUIControlState s;
    s.text = std::to_string(n);
    return s;
}

} // namespace

CharacterCreation::CharacterCreation() = default;
CharacterCreation::~CharacterCreation() = default;

Error CharacterCreation::open(const kotor::Resources &resources, GUIPainter &painter, int width, int height,
                              uint32_t seed, bool tutorials) {
    _painter = &painter;
    _tutorialPopups = tutorials;
    _width = width;
    _height = height;
    _random.seed(seed);
    _layouts.clear();
    for (const std::string_view name : kLayoutNames) {
        GUILayout layout;
        if (Error err = readLayout(resources, name, layout))
            return err;
        _layouts.emplace_back(std::string(name), std::move(layout));
    }
    TwoDA classes;
    TwoDA skills;
    TwoDA portraits;
    if (Error err = readTable(resources, "classes", classes))
        return err;
    if (Error err = readTable(resources, "skills", skills))
        return err;
    if (Error err = readTable(resources, "portraits", portraits))
        return err;
    if (Error err = kotor::creationClasses(classes, skills, _classes))
        return err;
    // The skill screen's descriptions (0x6f009f, by 0x5ca5e0).
    for (size_t row = 0; row < _skillDescriptions.size(); ++row)
        _skillDescriptions[row] =
            uint32_t(std::strtoul(std::string(skills.cell(row, "description")).c_str(), nullptr, 10));
    TwoDA feats;
    TwoDA featGain;
    if (Error err = readTable(resources, "feat", feats))
        return err;
    if (Error err = readTable(resources, "featgain", featGain))
        return err;
    _classFeats.clear();
    for (const kotor::CreationClass &c : _classes) {
        std::pair<std::vector<kotor::CreationFeat>, int> f;
        if (Error err = kotor::creationFeats(feats, featGain, c, f.first, f.second))
            return err;
        _classFeats.push_back(std::move(f));
    }
    // A human's men's, women's and last names: the name screen's people
    // are all human (inferred, names.md).
    const std::array<std::string_view, 3> letters = {"humanm", "humanf", "humanl"};
    for (size_t i = 0; i < letters.size(); ++i) {
        std::vector<uint8_t> bytes;
        Error err = resources.read(std::string(letters[i]), resourceTypeOf("ltr"), bytes);
        if (!err)
            err = _names[i].read(bytes);
        if (err)
            return Error::fail(std::string(letters[i]) + ".ltr: " + err.message);
    }
    TwoDA filter;
    if (Error err = readTable(resources, "namefilter", filter))
        return err;
    _nameFilter.clear();
    for (size_t row = 0; row < filter.rows(); ++row)
        _nameFilter.emplace_back(filter.cell(row, "name"));
    TwoDA tutorialTable;
    if (Error err = readTable(resources, "tutorial", tutorialTable))
        return err;
    _tutorials.clear();
    for (size_t row = 0; row < tutorialTable.rows(); ++row) {
        TutorialRow t;
        // Message0 on, while the next is there (0x6a74c1).
        for (int m = 0;; ++m) {
            const std::string_view cell = tutorialTable.cell(row, "message" + std::to_string(m));
            if (cell.empty())
                break;
            t.messages.push_back(uint32_t(std::strtoul(std::string(cell).c_str(), nullptr, 10)));
        }
        t.icon = std::string(tutorialTable.cell(row, "icon"));
        _tutorials.push_back(std::move(t));
    }
    _tutorialsShown.assign(_tutorials.size(), false);
    _tutorial = -1;
    _afterTutorial.reset();
    _notice.reset();
    _skillNames.clear();
    for (size_t row = 0; row < skills.rows(); ++row)
        _skillNames.push_back(uint32_t(std::strtoul(std::string(skills.cell(row, "name")).c_str(), nullptr, 10)));
    // The portraits marked for the player, by sex (the program's lists at 0x6d70fe).
    _portraits.clear();
    for (size_t row = 0; row < portraits.rows(); ++row)
        if (portraits.cell(row, "forpc") == "1")
            _portraits.push_back({int(row), std::atoi(std::string(portraits.cell(row, "sex")).c_str()),
                                  std::string(portraits.cell(row, "baseresref"))});
    // Each button a portrait of its sex, no two the same (0x6d7400).
    std::array<std::vector<int>, 2> left;
    for (size_t i = 0; i < _portraits.size(); ++i)
        if (_portraits[i].sex == 0 || _portraits[i].sex == 1)
            left[size_t(_portraits[i].sex)].push_back(int(i));
    for (size_t b = 0; b < kClassButtons.size(); ++b) {
        std::vector<int> &from = left[size_t(kClassButtons[b].sex)];
        if (from.empty())
            return Error::fail("portraits.2da has too few portraits for the player");
        const uint32_t pick = random::below(_random, uint32_t(from.size()));
        _buttonPortraits[b] = from[pick];
        from.erase(from.begin() + pick);
    }
    _screen = CreationScreen::kClass;
    _character = {};
    _chosen = false;
    _nextStep = 0;
    return Error::success();
}

const GUILayout &CharacterCreation::layoutOf(std::string_view name) const {
    for (const auto &[n, layout] : _layouts)
        if (n == name)
            return layout;
    return _layouts.front().second;
}

const kotor::CreationClass &CharacterCreation::classOf() const {
    for (const kotor::CreationClass &c : _classes)
        if (c.row == _character.classRow)
            return c;
    return _classes.front();
}

std::string CharacterCreation::text(uint32_t strref) const {
    GUIText t;
    t.strref = strref;
    return _painter->textOf(t);
}

std::vector<int> CharacterCreation::portraitsOf(int sex) const {
    std::vector<int> out;
    for (size_t i = 0; i < _portraits.size(); ++i)
        if (_portraits[i].sex == sex)
            out.push_back(int(i));
    return out;
}

void CharacterCreation::newFeats() {
    for (size_t i = 0; i < _classes.size(); ++i)
        if (_classes[i].row == _character.classRow)
            _feats = std::make_unique<kotor::FeatChoice>(_classFeats[i].first, _classFeats[i].second);
    _featPicked = -1;
    _featTop = 0;
}

bool CharacterCreation::showTutorial(int row) {
    // With the option on, a row with a message, once each (0x627c50; the
    // program keeps which were shown for the whole game).
    if (!_tutorialPopups || row < 0 || row >= int(_tutorials.size()) || _tutorialsShown[size_t(row)] ||
        _tutorials[size_t(row)].messages.empty())
        return false;
    _tutorialsShown[size_t(row)] = true;
    _tutorial = row;
    _tutorialMessage = 0;
    _windowPressed.clear();
    return true;
}

void CharacterCreation::showNotice(std::string text, bool question) {
    _notice = Notice{std::move(text), question};
    _windowPressed.clear();
}

std::string CharacterCreation::windowText() const {
    if (_tutorial >= 0)
        return text(_tutorials[size_t(_tutorial)].messages[size_t(_tutorialMessage)]);
    return _notice ? _notice->text : std::string();
}

std::optional<MessageBoxPlaces> CharacterCreation::windowPlaces() const {
    if (!windowOpen())
        return std::nullopt;
    const GUILayout &l = layoutOf("confirm");
    const GUIControl *message = l.find("lb_message");
    if (!message || message->protoItem.empty() || !message->protoItem[0].text)
        return std::nullopt;
    const bool icon = _tutorial >= 0 && !_tutorials[size_t(_tutorial)].icon.empty();
    const std::string s = windowText();
    const std::string &font = message->protoItem[0].text->font;
    MessageBoxPlaces places;
    if (placeMessageBox(
            l, _tutorial < 0 && _notice->question, icon, _painter->lineHeight(font),
            [&](int width) { return _painter->lineCount(font, s, width); }, places))
        return std::nullopt;
    // Moved as the layout's own panel is (0x61d960 keeps its centre).
    const GUIExtent given = l.panel().extent;
    const GUIExtent at = placePanel(given, GUIPlacement::kCentred640, _width, _height);
    places.panel.left += at.left - given.left;
    places.panel.top += at.top - given.top;
    return places;
}

std::string CharacterCreation::windowButtonAt(int x, int y) const {
    const std::optional<MessageBoxPlaces> p = windowPlaces();
    if (!p)
        return {};
    auto on = [&](const GUIExtent &b) {
        return inside({p->panel.left + b.left, p->panel.top + b.top, b.width, b.height}, x, y);
    };
    if (on(p->ok))
        return "btn_ok";
    if (_tutorial < 0 && _notice->question && on(p->cancel))
        return "btn_cancel";
    return {};
}

void CharacterCreation::closeWindow(bool ok) {
    if (_tutorial < 0) {
        const bool goOn = ok && _notice->question;
        _notice.reset();
        if (goOn)
            finishStep();
        return;
    }
    // Its next message, or the window closed (0x6a7480).
    if (++_tutorialMessage < int(_tutorials[size_t(_tutorial)].messages.size()))
        return;
    _tutorial = -1;
    if (_afterTutorial)
        _screen = *_afterTutorial;
    _afterTutorial.reset();
}

void CharacterCreation::drawWindow(Surface &overlay) const {
    const std::optional<MessageBoxPlaces> p = windowPlaces();
    if (!p)
        return;
    const GUILayout &l = layoutOf("confirm");
    GUIControl panel = l.panel();
    panel.extent = p->panel;
    _painter->drawControl(overlay, panel, 0, 0, {});
    const GUIControl &message = *l.find("lb_message");
    const GUIText &style = *message.protoItem[0].text;
    const int x = p->panel.left;
    const int y = p->panel.top;
    _painter->drawText(overlay, style.font, windowText(),
                       {x + p->message.left + message.padding, y + p->message.top + message.padding, p->textWidth,
                        p->message.height - 2 * message.padding},
                       style.alignment, style.color.value_or(std::array<float, 3>{1, 1, 1}), 1.0f, true);
    if (const GUIControl *ok = l.find("btn_ok")) {
        GUIControl button = *ok;
        button.extent = p->ok;
        GUIControlState st;
        st.highlighted = _hovered == "btn_ok";
        const bool more = _tutorial >= 0 && _tutorialMessage + 1 < int(_tutorials[size_t(_tutorial)].messages.size());
        st.text = text(more ? kContinueString : kOKString);
        _painter->drawControl(overlay, button, x, y, st);
    }
    if (const GUIControl *cancel = l.find("btn_cancel"); cancel && _tutorial < 0 && _notice->question) {
        GUIControl button = *cancel;
        button.extent = p->cancel;
        GUIControlState st;
        st.highlighted = _hovered == "btn_cancel";
        _painter->drawControl(overlay, button, x, y, st);
    }
    if (_tutorial >= 0 && !_tutorials[size_t(_tutorial)].icon.empty()) {
        const GUIPicture &icon = _painter->pictures().get(_tutorials[size_t(_tutorial)].icon);
        if (icon.read)
            drawPicture(overlay, icon, 0, 0, 1, 1, x + p->icon.left, y + p->icon.top, p->icon.width, p->icon.height,
                        {1, 1, 1}, 1.0f);
    }
}

std::vector<int> CharacterCreation::featRows() const {
    // The feats had first, then those that can be had, each in feat.2da's
    // order (guessed).
    std::vector<int> out;
    for (const int pass : {0, 1})
        for (const kotor::CreationFeat &f : _feats->feats())
            if (_feats->shown(f.row) && _feats->has(f.row) == (pass == 0))
                out.push_back(f.row);
    return out;
}

void CharacterCreation::featLabels(std::map<std::string, GUIControlState> &state) const {
    state["std_remaining_selections_lbl"] = shows(_feats->remaining());
    // Add takes back a feat chosen, and is hidden for one granted (guessed).
    bool granted = false;
    for (const kotor::CreationFeat &f : _feats->feats())
        if (f.row == _featPicked)
            granted = f.granted;
    state["btn_select"].hidden = _featPicked < 0 || granted;
    // The feat picked named over the list, its description beside it (guessed).
    state["lbl_name"].text = " ";
    for (const kotor::CreationFeat &f : _feats->feats())
        if (f.row == _featPicked)
            state["lbl_name"].text = text(f.name);
}

int CharacterCreation::featRowAt(int x, int y) const {
    const GUILayout &l = layoutOf("ftchrgen");
    const GUIExtent p = placePanel(l.panel().extent, GUIPlacement::kCentred640, _width, _height);
    for (const GUIControl &c : l.controls()) {
        if (fs::toLower(c.tag) != "lb_feats" || c.protoItem.empty())
            continue;
        const GUIExtent &item = c.protoItem[0].extent;
        const int pitch = item.height + c.padding;
        const int rows = (c.extent.top + c.extent.height - item.top + c.padding) / std::max(1, pitch);
        for (int i = 0; i < rows; ++i)
            if (inside({p.left + item.left, p.top + item.top + i * pitch, item.width, item.height}, x, y))
                return _featTop + i < int(featRows().size()) ? _featTop + i : -1;
    }
    return -1;
}

void CharacterCreation::drawFeats(Surface &overlay) const {
    const GUILayout &l = layoutOf("ftchrgen");
    const GUIExtent p = placePanel(l.panel().extent, GUIPlacement::kCentred640, _width, _height);
    const std::vector<int> rows = featRows();
    for (const GUIControl &c : l.controls()) {
        const std::string tag = fs::toLower(c.tag);
        if (tag == "lb_desc")
            for (const kotor::CreationFeat &f : _feats->feats())
                if (f.row == _featPicked)
                    drawDescription(overlay, "ftchrgen", f.description);
        if (tag != "lb_feats" || c.protoItem.empty())
            continue;
        const GUIControl &item = c.protoItem[0];
        const int pitch = item.extent.height + c.padding;
        const int shown = (c.extent.top + c.extent.height - item.extent.top + c.padding) / std::max(1, pitch);
        if (!c.scrollBar.empty())
            _painter->drawScrollBar(overlay, c.scrollBar[0], p.left, p.top, _featTop, shown, int(rows.size()));
        for (int i = 0; i < shown && _featTop + i < int(rows.size()); ++i) {
            const int row = rows[size_t(_featTop + i)];
            const kotor::CreationFeat *feat = nullptr;
            for (const kotor::CreationFeat &f : _feats->feats())
                if (f.row == row)
                    feat = &f;
            GUIControl at = item;
            at.extent.top += i * pitch;
            GUIControlState st;
            // A feat had, the one picked, or the one under the pointer, lit (guessed).
            st.highlighted = _feats->has(row) || row == _featPicked || _featTop + i == _featHovered;
            st.text = " ";
            _painter->drawControl(overlay, at, p.left, p.top, st);
            const int x = p.left + at.extent.left;
            const int y = p.top + at.extent.top;
            const int side = at.extent.height - 8;
            // The icon at the row's left, its name beside it (guessed).
            const GUIPicture &icon = _painter->pictures().get(feat->icon);
            if (icon.read)
                drawPicture(overlay, icon, 0, 0, 1, 1, x + 4, y + 4, side, side, {1, 1, 1}, 1.0f);
            if (item.text)
                _painter->drawText(overlay, item.text->font, text(feat->name),
                                   {x + side + 10, y, at.extent.width - side - 14, at.extent.height},
                                   item.text->alignment, item.text->color.value_or(std::array<float, 3>{1, 1, 1}),
                                   1.0f);
        }
    }
}

void CharacterCreation::drawDescription(Surface &overlay, std::string_view layout, uint32_t strref) const {
    const GUILayout &l = layoutOf(layout);
    const GUIControl *c = l.find("lb_desc");
    if (!c || c->protoItem.empty() || !c->protoItem[0].text)
        return;
    const GUIExtent p = placePanel(l.panel().extent, GUIPlacement::kCentred640, _width, _height);
    const GUIText &t = *c->protoItem[0].text;
    const int first = strref == _descriptionOf ? _descriptionTop : 0;
    _painter->drawText(overlay, t.font, text(strref),
                       {p.left + c->extent.left, p.top + c->extent.top, c->protoItem[0].extent.width, c->extent.height},
                       1 | 8, t.color.value_or(std::array<float, 3>{1, 1, 1}), 1.0f, true, first);
    if (!c->scrollBar.empty()) {
        int shown = 0;
        int total = 0;
        descriptionLines(shown, total);
        _painter->drawScrollBar(overlay, c->scrollBar[0], p.left, p.top, first, shown, total);
    }
}

std::string_view CharacterCreation::shownLayout() const {
    switch (_screen) {
    case CreationScreen::kAbilities:
        return "abchrgen";
    case CreationScreen::kSkills:
        return "skchrgen";
    case CreationScreen::kFeats:
        return "ftchrgen";
    default:
        return {};
    }
}

uint32_t CharacterCreation::shownDescription() const {
    if (_screen == CreationScreen::kAbilities)
        return kotor::abilityDescription(kotor::kScreenAbilities[size_t(_abilityShown)]);
    if (_screen == CreationScreen::kSkills)
        return _skillDescriptions[size_t(_skillShown)];
    if (_screen == CreationScreen::kFeats && _feats)
        for (const kotor::CreationFeat &f : _feats->feats())
            if (f.row == _featPicked)
                return f.description;
    return 0xffffffff;
}

void CharacterCreation::descriptionLines(int &shown, int &total) const {
    shown = 0;
    total = 0;
    if (shownLayout().empty())
        return;
    const GUIControl *c = layoutOf(shownLayout()).find("lb_desc");
    if (!c || c->protoItem.empty() || !c->protoItem[0].text || shownDescription() == 0xffffffff)
        return;
    const std::string &font = c->protoItem[0].text->font;
    shown = c->extent.height / std::max(1, _painter->lineHeight(font));
    // Within a row's width, the scroll bar beside it.
    total = _painter->lineCount(font, text(shownDescription()), c->protoItem[0].extent.width);
}

bool CharacterCreation::scrollDescription(int by) {
    // A line a notch or an arrow's click, kept for the description shown
    // (guessed: the list's own scrolling isn't traced).
    int shown = 0;
    int total = 0;
    descriptionLines(shown, total);
    if (_descriptionOf != shownDescription()) {
        _descriptionOf = shownDescription();
        _descriptionTop = 0;
    }
    const int top = std::clamp(_descriptionTop + by, 0, std::max(0, total - shown));
    const bool moved = top != _descriptionTop;
    _descriptionTop = top;
    return moved;
}

void CharacterCreation::abilityLabels(std::map<std::string, GUIControlState> &state) const {
    for (size_t i = 0; i < kAbilityTags.size(); ++i)
        state[std::string(kAbilityTags[i]) + "_points_btn"] = shows(_abilities.score(kotor::kScreenAbilities[i]));
    const int score = _abilities.score(kotor::kScreenAbilities[size_t(_abilityShown)]);
    state["remaining_selections_lbl"] = shows(_abilities.remaining());
    state["cost_points_lbl"] = shows(kotor::raiseCost(score));
    // "+2", "-" for 0 and "-1" (0x6f1ad5).
    const int modifier = kotor::abilityModifier(score);
    state["lbl_ability_mod"].text = modifier > 0    ? "+" + std::to_string(modifier)
                                    : modifier == 0 ? "-"
                                                    : std::to_string(modifier);
}

void CharacterCreation::skillLabels(std::map<std::string, GUIControlState> &state) const {
    for (int s = 0; s < kotor::kSkills; ++s)
        state[std::string(kSkillTags[size_t(s)].first) + "_points_btn"] = shows(_skills->rank(s));
    state["remaining_selections_lbl"] = shows(_skills->remaining());
    state["cost_points_lbl"] = shows(_skills->cost(_skillShown));
    // Class Skill or Cross-class Skill (0x6ef5e7).
    state["classskl_lbl"].text =
        text(classOf().classSkills[size_t(_skillShown)] ? kotor::kClassSkillString : kotor::kCrossClassSkillString);
}

std::vector<CharacterCreation::Shown> CharacterCreation::shown() const {
    std::vector<Shown> out;
    auto add = [&](std::string_view name) -> std::map<std::string, GUIControlState> & {
        out.push_back({&layoutOf(name), {}});
        return out.back().state;
    };
    switch (_screen) {
    case CreationScreen::kClass: {
        std::map<std::string, GUIControlState> &state = add("classsel");
        // The hovered button's class and sex, and its description (0x6d64c0).
        int hovered = -1;
        for (int b = 0; b < 6; ++b)
            if (_hovered == "btn_sel" + std::to_string(b + 1))
                hovered = b;
        if (hovered >= 0) {
            const ClassButton &c = kClassButtons[size_t(hovered)];
            for (const kotor::CreationClass &k : _classes)
                if (k.row == c.classRow)
                    state["lbl_class"].text = text(c.sex == 0 ? kMaleString : kFemaleString) + " " + text(k.name);
            state["lbl_desc"].text = text(c.description);
        } else {
            state["lbl_class"].text = " ";
        }
        break;
    }
    case CreationScreen::kSummary: {
        std::map<std::string, GUIControlState> &state = add("maincg");
        for (const std::string_view tag : kLevelUpLabels)
            state[std::string(tag)].hidden = true;
        const kotor::CreationClass &c = classOf();
        state["lbl_class"].text = text(c.name);
        state["lbl_name"].text = _character.name.empty() ? " " : _character.name;
        state["lbl_level_val"].text = "1";
        state["portrait_lbl"].picture = _portraits[size_t(_portraitShown)].picture;
        const std::array<std::string_view, kotor::kAbilities> labels = {"str_ab_lbl", "dex_ab_lbl", "con_ab_lbl",
                                                                        "int_ab_lbl", "wis_ab_lbl", "cha_ab_lbl"};
        for (size_t i = 0; i < labels.size(); ++i)
            state[std::string(labels[i])] = shows(_abilities.score(kotor::kScreenAbilities[i]));
        // Vitality the hit die and Constitution's modifier, Defense 10 and
        // Dexterity's, as d20's first level has them (guessed).
        state["lbl_vit"] =
            shows(std::max(1, c.hitDie + kotor::abilityModifier(_abilities.score(kotor::Ability::kCon))));
        state["lbl_def"] = shows(10 + kotor::abilityModifier(_abilities.score(kotor::Ability::kDex)));
        if (!_chosen) {
            add("qorcpnl");
        } else {
            std::map<std::string, GUIControlState> &steps = add(_character.custom ? "custpnl" : "quickpnl");
            const int count = _character.custom ? 6 : 3;
            for (int i = 0; i < count; ++i) {
                const std::string n = std::to_string(i + 1);
                steps["lbl_num" + n].text = n;
                // A step's button is lit once done (guessed).
                steps["btn_stepname" + n].selected = i < _nextStep;
            }
        }
        break;
    }
    case CreationScreen::kPortrait: {
        std::map<std::string, GUIControlState> &state = add("portcust");
        state["lbl_portrait"].picture = _portraits[size_t(_portraitShown)].picture;
        break;
    }
    case CreationScreen::kAbilities:
        abilityLabels(add("abchrgen"));
        break;
    case CreationScreen::kSkills:
        skillLabels(add("skchrgen"));
        break;
    case CreationScreen::kFeats:
        featLabels(add("ftchrgen"));
        break;
    case CreationScreen::kName: {
        std::map<std::string, GUIControlState> &state = add("name");
        // The caret after what's typed (guessed).
        state["name_box_edit"].text = _typed + "_";
        break;
    }
    }
    for (Shown &s : out)
        if (!_hovered.empty())
            s.state[_hovered].highlighted = true;
    return out;
}

std::string CharacterCreation::layoutNames() const {
    std::string names;
    for (const Shown &s : shown())
        for (const auto &[n, layout] : _layouts)
            if (&layout == s.layout)
                names += (names.empty() ? "" : "+") + n;
    if (windowOpen())
        names += "+confirm";
    return names;
}

const GUIControl *CharacterCreation::buttonAt(int x, int y) const {
    // The top layout's buttons first; the ones under it don't take the pointer.
    const std::vector<Shown> layers = shown();
    const Shown &top = layers.back();
    const GUIExtent p = placePanel(top.layout->panel().extent, GUIPlacement::kCentred640, _width, _height);
    const GUIControl *found = nullptr;
    for (const GUIControl &c : top.layout->controls()) {
        if (GUIControlType(c.type) != GUIControlType::kButton)
            continue;
        const auto st = top.state.find(fs::toLower(c.tag));
        if (st != top.state.end() && st->second.hidden)
            continue;
        if (inside({p.left + c.extent.left, p.top + c.extent.top, c.extent.width, c.extent.height}, x, y))
            found = &c;
    }
    return found;
}

void CharacterCreation::quickRules() {
    // A Quick Character takes the class's recommended scores and skills (guessed).
    _abilities.recommend(classOf());
    _skills = std::make_unique<kotor::SkillPoints>(classOf(), _abilities.score(kotor::Ability::kInt));
    _skills->recommend();
    newFeats();
    _feats->recommend();
}

void CharacterCreation::pressClass(int button) {
    const ClassButton &c = kClassButtons[size_t(button)];
    _character = {};
    _character.classRow = c.classRow;
    _character.sex = c.sex;
    _portraitShown = _buttonPortraits[size_t(button)];
    _chosen = false;
    _nextStep = 0;
    _abilities = kotor::AbilityPoints();
    quickRules();
    _screen = CreationScreen::kSummary;
}

void CharacterCreation::finishStep() {
    _nextStep = std::max(_nextStep, 0);
    ++_nextStep;
    _screen = CreationScreen::kSummary;
}

void CharacterCreation::pressStep(int step) {
    // Only the next step, or one done, can be chosen (guessed).
    if (step > _nextStep)
        return;
    const bool custom = _character.custom;
    const int play = custom ? 5 : 2;
    if (step == play) {
        _character.portrait = _portraits[size_t(_portraitShown)].row;
        for (int a = 0; a < kotor::kAbilities; ++a)
            _character.abilities[size_t(a)] = _abilities.score(kotor::Ability(a));
        for (int s = 0; s < kotor::kSkills; ++s)
            _character.skills[size_t(s)] = _skills->rank(s);
        _character.feats = _feats->had();
        _screen = CreationScreen::kSummary;
        _nextStep = play + 1;
        return;
    }
    if (step == 0) {
        _screen = CreationScreen::kPortrait;
    } else if (step == (custom ? 4 : 1)) {
        _typed = _character.name;
        _screen = CreationScreen::kName;
    } else if (step == 1) {
        _abilitiesBefore = _abilities;
        _screen = CreationScreen::kAbilities;
    } else if (step == 2) {
        // The points follow the intelligence the abilities left (guessed).
        if (!_skills || _skillsIntelligence != _abilities.score(kotor::Ability::kInt)) {
            _skillsIntelligence = _abilities.score(kotor::Ability::kInt);
            _skills = std::make_unique<kotor::SkillPoints>(classOf(), _skillsIntelligence);
        }
        _skillsBefore = std::make_unique<kotor::SkillPoints>(*_skills);
        _screen = CreationScreen::kSkills;
        // Over the screen, as it opens (0x6ef2a0).
        showTutorial(kSkillsTutorial);
    } else if (step == 3) {
        _featsBefore = std::make_unique<kotor::FeatChoice>(*_feats);
        _featPicked = -1;
        _featTop = 0;
        // Before the screen, which opens as it closes (0x6ed830).
        if (showTutorial(kFeatsTutorial))
            _afterTutorial = CreationScreen::kFeats;
        else
            _screen = CreationScreen::kFeats;
    }
    // A step chosen again undoes the ones after it (guessed).
    _nextStep = step;
}

void CharacterCreation::press(const std::string &tag) {
    switch (_screen) {
    case CreationScreen::kClass:
        for (int b = 0; b < 6; ++b)
            if (tag == "btn_sel" + std::to_string(b + 1))
                pressClass(b);
        break;
    case CreationScreen::kSummary:
        if (!_chosen) {
            if (tag == "quick_char_btn" || tag == "cust_char_btn") {
                _chosen = true;
                _character.custom = tag == "cust_char_btn";
                _nextStep = 0;
                if (_character.custom) {
                    _abilities = kotor::AbilityPoints();
                    _skills = std::make_unique<kotor::SkillPoints>(classOf(), _abilities.score(kotor::Ability::kInt));
                    newFeats();
                } else {
                    quickRules();
                }
            } else if (tag == "btn_back") {
                _screen = CreationScreen::kClass;
            }
        } else if (tag.rfind("btn_stepname", 0) == 0) {
            pressStep(std::atoi(tag.c_str() + 12) - 1);
        } else if (tag == "btn_back") {
            _chosen = false;
            quickRules();
        } else if (tag == "btn_cancel") {
            _screen = CreationScreen::kClass;
        }
        break;
    case CreationScreen::kPortrait: {
        const std::vector<int> mine = portraitsOf(_character.sex);
        const auto at = std::find(mine.begin(), mine.end(), _portraitShown);
        const int i = at == mine.end() ? 0 : int(at - mine.begin());
        const int n = int(mine.size());
        if (tag == "btn_arrl" && n > 0)
            _portraitShown = mine[size_t((i + n - 1) % n)];
        else if (tag == "btn_arrr" && n > 0)
            _portraitShown = mine[size_t((i + 1) % n)];
        else if (tag == "btn_accept")
            finishStep();
        else if (tag == "btn_back")
            _screen = CreationScreen::kSummary;
        break;
    }
    case CreationScreen::kAbilities:
        for (size_t i = 0; i < kAbilityTags.size(); ++i) {
            const std::string p(kAbilityTags[i]);
            if (tag == p + "_plus_btn" || tag == p + "_minus_btn" || tag == p + "_points_btn")
                _abilityShown = int(i);
            // A limit's complaint in a window (0x6f2ce9, 0x6f2ecb).
            uint32_t complaint = 0;
            if (tag == p + "_plus_btn")
                complaint = _abilities.raise(kotor::kScreenAbilities[i]);
            else if (tag == p + "_minus_btn")
                complaint = _abilities.lower(kotor::kScreenAbilities[i]);
            if (complaint != 0)
                showNotice(text(complaint));
        }
        if (tag == "btn_recommended") {
            _abilities.recommend(classOf());
        } else if (tag == "btn_accept") {
            finishStep();
        } else if (tag == "btn_back") {
            _abilities = _abilitiesBefore;
            _screen = CreationScreen::kSummary;
        }
        break;
    case CreationScreen::kSkills:
        for (int s = 0; s < kotor::kSkills; ++s) {
            const auto &[name, arrows] = kSkillTags[size_t(s)];
            const std::string a(arrows);
            if (tag == a + "_plus_btn" || tag == a + "_minus_btn" || tag == std::string(name) + "_points_btn")
                _skillShown = s;
            if (tag == a + "_plus_btn" && !_skills->raise(s)) {
                // Too few points, or the most ranks (0x6f114d, 0x6f119a).
                if (_skills->rank(s) >= _skills->highest(s)) {
                    std::string t = text(classOf().classSkills[size_t(s)] ? kotor::kClassSkillLimitString
                                                                          : kotor::kCrossClassSkillLimitString);
                    if (const size_t at = t.find("<CUSTOM0>"); at != std::string::npos)
                        t.replace(at, 9, std::to_string(_skills->highest(s)));
                    showNotice(t);
                } else {
                    showNotice(text(kotor::kSkillPointsString));
                }
            } else if (tag == a + "_minus_btn")
                _skills->lower(s);
        }
        if (tag == "btn_recommended")
            _skills->recommend();
        else if (tag == "btn_accept" && _skills->remaining() > 0)
            showNotice(text(kotor::kUnspentSkillPointsString), true); // 0x6f1283
        else if (tag == "btn_accept")
            finishStep();
        else if (tag == "btn_back") {
            *_skills = *_skillsBefore;
            _screen = CreationScreen::kSummary;
        }
        break;
    case CreationScreen::kFeats:
        if (tag == "btn_select") {
            if (_feats->chosen(_featPicked))
                _feats->unchoose(_featPicked);
            else
                _feats->choose(_featPicked);
        } else if (tag == "btn_recommended") {
            _feats->recommend();
        } else if (tag == "btn_accept") {
            finishStep();
        } else if (tag == "btn_back") {
            *_feats = *_featsBefore;
            _screen = CreationScreen::kSummary;
        }
        break;
    case CreationScreen::kName:
        // A name is needed to end (guessed).
        if (tag == "btn_random") {
            // A first name for the character's sex and a last name, cut to
            // the name's longest (guessed).
            _typed = kotor::makeName(_names[_character.sex == 1 ? 1 : 0], _random, _nameFilter);
            const std::string last = kotor::makeName(_names[2], _random, _nameFilter);
            if (!last.empty())
                _typed += " " + last;
            _typed.resize(std::min(_typed.size(), kNameLength));
        } else if (tag == "end_btn" && !_typed.empty()) {
            _character.name = _typed;
            finishStep();
        } else if (tag == "btn_back") {
            _screen = CreationScreen::kSummary;
        }
        break;
    }
}

CreationResult CharacterCreation::event(const Event &ev) {
    // A window takes every event until it closes.
    if (windowOpen()) {
        if (ev.type == EventType::kMouseMove) {
            _hovered = windowButtonAt(ev.mouseX, ev.mouseY);
        } else if (ev.type == EventType::kMouseDown) {
            _windowPressed = windowButtonAt(ev.mouseX, ev.mouseY);
        } else if (ev.type == EventType::kMouseUp) {
            const std::string at = windowButtonAt(ev.mouseX, ev.mouseY);
            const bool pressed = !at.empty() && at == _windowPressed;
            _windowPressed.clear();
            if (pressed) {
                closeWindow(at == "btn_ok");
                _hovered = windowOpen() ? windowButtonAt(ev.mouseX, ev.mouseY) : std::string();
            }
        }
        return CreationResult::kOpen;
    }
    switch (ev.type) {
    case EventType::kMouseMove: {
        _pointerX = ev.mouseX;
        _pointerY = ev.mouseY;
        const GUIControl *c = buttonAt(ev.mouseX, ev.mouseY);
        _hovered = c ? fs::toLower(c->tag) : std::string();
        _featHovered = _screen == CreationScreen::kFeats ? featRowAt(ev.mouseX, ev.mouseY) : -1;
        // An ability or skill hovered is the one shown, and stays (0x6f19e0,
        // 0x6ef4f0); any of its buttons (guessed: one of them has the handler).
        if (_screen == CreationScreen::kAbilities)
            for (size_t i = 0; i < kAbilityTags.size(); ++i)
                if (_hovered.starts_with(std::string(kAbilityTags[i]) + "_"))
                    _abilityShown = int(i);
        if (_screen == CreationScreen::kSkills)
            for (size_t i = 0; i < kSkillTags.size(); ++i)
                if (_hovered == std::string(kSkillTags[i].first) + "_points_btn" ||
                    _hovered.starts_with(std::string(kSkillTags[i].second) + "_"))
                    _skillShown = int(i);
        break;
    }
    case EventType::kMouseWheel: {
        // The wheel scrolls the description under the pointer a line a
        // notch, or else the feats a row (guessed).
        const GUILayout *l = shownLayout().empty() ? nullptr : &layoutOf(shownLayout());
        const GUIControl *desc = l ? l->find("lb_desc") : nullptr;
        if (desc && ev.wheelY != 0) {
            const GUIExtent p = placePanel(l->panel().extent, GUIPlacement::kCentred640, _width, _height);
            if (inside({p.left + desc->extent.left, p.top + desc->extent.top, desc->extent.width, desc->extent.height},
                       _pointerX, _pointerY)) {
                scrollDescription(-ev.wheelY);
                break;
            }
        }
        if (_screen == CreationScreen::kFeats && ev.wheelY != 0) {
            const int last = std::max(0, int(featRows().size()) - 4);
            _featTop = std::clamp(_featTop - ev.wheelY, 0, last);
        }
        break;
    }
    case EventType::kMouseDown: {
        // A scroll bar's arrow moves its list by one (guessed).
        if (!shownLayout().empty()) {
            const GUILayout &l = layoutOf(shownLayout());
            const GUIExtent p = placePanel(l.panel().extent, GUIPlacement::kCentred640, _width, _height);
            const GUIControl *desc = l.find("lb_desc");
            if (desc && !desc->scrollBar.empty())
                if (const int by =
                        _painter->scrollBarArrowAt(desc->scrollBar[0], p.left, p.top, ev.mouseX, ev.mouseY)) {
                    scrollDescription(by);
                    break;
                }
            const GUIControl *feats = l.find("lb_feats");
            if (_screen == CreationScreen::kFeats && feats && !feats->scrollBar.empty())
                if (const int by =
                        _painter->scrollBarArrowAt(feats->scrollBar[0], p.left, p.top, ev.mouseX, ev.mouseY)) {
                    const int last = std::max(0, int(featRows().size()) - 4);
                    _featTop = std::clamp(_featTop + by, 0, last);
                    break;
                }
        }
        const GUIControl *c = buttonAt(ev.mouseX, ev.mouseY);
        _pressed = c ? fs::toLower(c->tag) : std::string();
        break;
    }
    case EventType::kMouseUp: {
        if (_screen == CreationScreen::kFeats) {
            const int i = featRowAt(ev.mouseX, ev.mouseY);
            if (i >= 0)
                _featPicked = featRows()[size_t(i)];
        }
        const GUIControl *c = buttonAt(ev.mouseX, ev.mouseY);
        const std::string at = c ? fs::toLower(c->tag) : std::string();
        const std::string pressed = _pressed;
        _pressed.clear();
        if (pressed.empty() || at != pressed)
            break;
        // Cancel on the class screen leaves character creation.
        if (_screen == CreationScreen::kClass && at == "btn_back")
            return CreationResult::kCancelled;
        const bool custom = _character.custom;
        if (_screen == CreationScreen::kSummary && _chosen && at == "btn_stepname" + std::to_string(custom ? 6 : 3) &&
            _nextStep >= (custom ? 5 : 2)) {
            press(at);
            return CreationResult::kDone;
        }
        press(at);
        if (windowOpen()) {
            _hovered = windowButtonAt(ev.mouseX, ev.mouseY);
            break;
        }
        const GUIControl *now = buttonAt(ev.mouseX, ev.mouseY);
        _hovered = now ? fs::toLower(now->tag) : std::string();
        break;
    }
    case EventType::kTextInput:
        if (_screen == CreationScreen::kName) {
            // Printable ASCII, up to the box's width (guessed).
            for (const char *p = ev.text; *p; ++p)
                if (*p >= 32 && *p < 127 && _typed.size() < kNameLength)
                    _typed += *p;
        }
        break;
    case EventType::kKeyDown:
        if (_screen == CreationScreen::kName && ev.key == key::kBackspace && !_typed.empty())
            _typed.pop_back();
        break;
    default:
        break;
    }
    return CreationResult::kOpen;
}

void CharacterCreation::draw(Surface &overlay) const {
    for (const Shown &s : shown())
        _painter->draw(overlay, *s.layout, GUIPlacement::kCentred640, s.state);
    if (_screen == CreationScreen::kFeats)
        drawFeats(overlay);
    // The ability or skill last hovered, described (0x6f18a0, 0x6ef3b0).
    if (_screen == CreationScreen::kAbilities)
        drawDescription(overlay, "abchrgen", kotor::abilityDescription(kotor::kScreenAbilities[size_t(_abilityShown)]));
    if (_screen == CreationScreen::kSkills)
        drawDescription(overlay, "skchrgen", _skillDescriptions[size_t(_skillShown)]);
    drawWindow(overlay);
}

} // namespace reluva::odyssey
