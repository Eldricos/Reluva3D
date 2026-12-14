// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Evil Under the Sun's windows, one shown at a time in place of Orient
// Express's window and its pages (euts.exe 0x41afc0;
// docs/engines/awe/games/euts/systems/inventory.md): the inventory, examine,
// the notebook and the instructions. Places are from the window's corner.

#include "engines/awe/game/scene_page.h"

#include "common/fs.h"
#include "engines/awe/formats/tables.h"
#include "engines/awe/game/interface_draw.h"

#include <algorithm>
#include <cstdlib>
#include <optional>

namespace reluva::awe {

using interface_draw::blend;
using interface_draw::inside;
using interface_draw::translated;
using interface_draw::unquoted;

namespace {

constexpr int kTop = 10;
constexpr const char *kWindows[4] = {"inventory/interface/windowinventory.png", "inventory/interface/windowexamine.png",
                                     "inventory/interface/windownotebook.png",
                                     "inventory/interface/windowinstructions.png"};
constexpr int kInventory = 0;
constexpr int kExamine = 1;
constexpr int kNotebook = 2;
constexpr int kInstructions = 3;

// The "?" and the X (0x41cea0, 0x41c1d0, 0x41c780).
constexpr int kHelp[4] = {8, 15, 27, 35};
constexpr int kClose[4] = {480, 15, 500, 35};
// The line along the top: its arrows (0x41e9f0), the blip's run
// (0x483860, 0x48385c, 0x483954).
constexpr int kBack[4] = {38, 35, 59, 46};
constexpr int kOn[4] = {448, 35, 468, 46};
constexpr int kBlipLeft = 59;
constexpr int kBlipSpan = 374;
constexpr int kBlipTop = 33;
// The grid (0x483858, 0x483854) and the description bar (0x41eb50).
constexpr int kGridLeft = 40;
constexpr int kGridTop = 56;
constexpr int kBar[4] = {45, 515, 465, 563};
// Examine (0x41b9b0, 0x41c1d0): the picture's box, the arrow back to
// the inventory, the magnifier and its greyed picture's place; a back
// bigger than this is shown full screen.
constexpr int kPictureBox[4] = {40, 56, 472, 376};
constexpr int kReturn[4] = {152, 391, 247, 487};
constexpr int kMagnifier[4] = {265, 391, 358, 487};
constexpr int kMagGrey[2] = {266, 394};
constexpr int kFullW = 450;
constexpr int kFullH = 350;
// The notebook (0x41f100, 0x420290, 0x420540): the contents, the right
// page and its right edge, the page's foot, the arrows.
constexpr int kContents[2] = {62, 46};
constexpr int kRight[2] = {415, 46};
constexpr int kRightEdge = 720;
constexpr int kFoot = 555;
constexpr int kArrowBack[2] = {412, 555};
constexpr int kArrowOn[2] = {685, 555};
// The sections by their row in contents.txt (0x41f8f2).
constexpr const char *kNoteFiles[6] = {"instructions", "suspects", "timetable", "maps", "docs", "travel"};
constexpr int kNoteInstructions = 0;
constexpr int kNoteSuspects = 1;
constexpr int kNoteTimetable = 2;
constexpr int kNoteDocs = 4;
constexpr int kNoteTravel = 5;
// The suspects whose portraits show over their names (0x490558).
constexpr const char *kPortraits[] = {"albert", "arlena", "barry",   "carrie",   "christine", "emily",   "george",
                                      "gladys", "henry",  "hilary",  "horace",   "hughes",    "kenneth", "lane",
                                      "linda",  "oakley", "patrick", "rosamund", "weston",    "will",    "north"};

bool in(int x, int y, int wx, const int (&r)[4]) {
    return inside(x, y, wx + r[0], kTop + r[1], wx + r[2], kTop + r[3]);
}

bool isList(int section) {
    return section == kNoteSuspects || section == 3 || section == kNoteDocs;
}

// A list of names: an item list's commands' first words.
std::vector<std::string> names(const std::string &list) {
    std::vector<std::string> out;
    for (const Command &c : parseCommands(unquoted(list)))
        if (!c.words.empty())
            out.push_back(fs::toLower(c.words[0]));
    return out;
}

// Whether a script's leading "(condition)" holds; none holds.
bool leadHolds(const std::string &script, const GameState &state) {
    if (script.empty() || script[0] != '(')
        return true;
    const size_t close = script.find(')');
    return close != std::string::npos && testCondition(script.substr(1, close - 1), state);
}

} // namespace

bool ScenePage::windows() const {
    return _ctx.game && _ctx.game->inventory.windows;
}

const image::Image &ScenePage::windowPicture(int window) {
    return picture(kWindows[std::clamp(window, 0, 3)]);
}

int ScenePage::windowLeft(int window) {
    return (frameW() - windowPicture(window).w) / 2;
}

// Opening and closing (0x41b1a0, 0x41b210, 0x41b490).

void ScenePage::toggleWindow(int window) {
    // Any window open is closed; with none and an item in hand, the item
    // only goes back.
    if (_ui.open) {
        closeInventory();
        return;
    }
    if (!_state.held.empty()) {
        releaseHeld();
        return;
    }
    _ui.open = true;
    _ui.page = window;
    _ui.fade = 1;
    _ui.alpha = 0;
    _ui.fromInventory = false;
    if (window == kExamine)
        examineFirst();
}

void ScenePage::switchWindow(int window) {
    // At once, no crossfade.
    _ui.fromPage = _ui.page;
    _ui.page = window;
    if (window == kExamine)
        examineFirst();
}

bool ScenePage::windowClick(int x, int y) {
    // A click on the window's picture is the window's; off it, the
    // notebook closes, and the inventory and examine too with nothing in
    // hand (with something, it's used on the scene). The instructions
    // take any click.
    const image::Image &pic = windowPicture(_ui.page);
    const int wx = windowLeft(_ui.page);
    const bool onPicture = inside(x, y, wx, kTop, wx + pic.w, kTop + pic.h) && pic.pixel(x - wx, y - kTop)[3] != 0;
    if (_ui.fade != 0 && onPicture)
        return true;
    bool taken = false;
    if (_ui.page == kInventory)
        taken = inventoryClick(x, y);
    else if (_ui.page == kExamine)
        taken = examineClick(x, y);
    else if (_ui.page == kNotebook)
        taken = notebookClick(x, y);
    else if (in(x, y, wx, kClose))
        toggleWindow(kInstructions), taken = true;
    else
        switchWindow(_ui.fromPage), taken = true;
    if (taken || onPicture)
        return true;
    if (_ui.page == kNotebook || _state.held.empty()) {
        closeInventory();
        return true;
    }
    return false;
}

bool ScenePage::windowRightClick() {
    // 0x4192a0: the inventory, once it's been given; in act 1 before
    // that, only the notebook closed.
    if (std::atoi(_state.act.c_str()) > 1 || testCondition("tag interface_inventory", _state))
        toggleWindow(kInventory);
    else if (_ui.open && testCondition("act 1, tag interface_notebook", _state))
        toggleWindow(kInventory);
    return true;
}

// The line along the top: its arrows step, its blip is dragged.

bool ScenePage::lineClick(int x, int y, int count, int &at, bool widened) {
    // The inventory's arrows reach to the blip (0x41d006, 0x41d095).
    if (count <= 1)
        return false;
    const int wx = windowLeft(_ui.page);
    const int bx = wx + kBlipLeft + at * kBlipSpan / (count - 1);
    const int backR = widened ? bx : wx + kBack[2];
    const int onL = widened ? bx + picture("inventory/interface/blip.png").w : wx + kOn[0];
    if (y < kTop + kBack[1] || y >= kTop + kBack[3] || x < wx + kBack[0] || x >= wx + kOn[2])
        return false;
    if (x < backR) {
        at = at > 0 ? at - 1 : count - 1;
        playSound("select1");
    } else if (x >= onL) {
        at = at + 1 < count ? at + 1 : 0;
        playSound("select1");
    } else {
        _ui.dragging = 1;
        playSound("mouseover1");
    }
    return true;
}

void ScenePage::windowDrag(int x) {
    // The blip let go: the nearest place (0x41cca0).
    if (_ui.dragging != 1)
        return;
    const bool items = _ui.page == kInventory;
    const std::vector<std::string> bag = bagItems();
    const int count = items ? itemPages() : int(bag.size());
    if (count <= 1)
        return;
    const float step = float(kBlipSpan) / float(count - 1);
    const float at = float(x - picture("inventory/interface/blip.png").w / 2 - windowLeft(_ui.page) - kBlipLeft);
    int i = 0;
    while (i < count - 1 && at > float(i) * step + step * 0.5f)
        i++;
    if (items) {
        _state.itemPage = i;
    } else if (_ui.page == kExamine) {
        _ui.examined = bag[size_t(i)];
        _ui.examinedAt = i;
        _ui.back = false;
    }
}

void ScenePage::drawLine(int count, int at, int alpha) {
    // 0x41ebc0: along the line, or under the mouse while dragged.
    const image::Image &blip = picture("inventory/interface/blip.png");
    const int wx = windowLeft(_ui.page);
    int x = wx + kBlipLeft + (count > 1 ? at * kBlipSpan / (count - 1) : 0);
    if (_ui.dragging == 1)
        x = std::clamp(_lastMouseX - blip.w / 2, wx + kBlipLeft, wx + kBlipLeft + kBlipSpan);
    blend(_ctx.screen, blip, x, kTop + kBlipTop, alpha);
}

// The inventory (0x41c830).

std::string ScenePage::inventoryItemAt(int x, int y, int *slot) {
    // The box under the mouse (0x41d350, 0x41d490): 4 by 4, 96 square, 112
    // apart.
    const int wx = windowLeft(kInventory);
    if (slot)
        *slot = -1;
    for (int box = 0; box < 16; box++) {
        const int bx = wx + kGridLeft + 112 * (box % 4);
        const int by = kTop + kGridTop + 112 * (box / 4);
        if (inside(x, y, bx, by, bx + 96, by + 96)) {
            if (slot)
                *slot = _state.itemPage * 16 + box;
            return itemInSlot(_state.itemPage * 16 + box);
        }
    }
    return {};
}

bool ScenePage::inventoryClick(int x, int y) {
    const int wx = windowLeft(kInventory);
    if (in(x, y, wx, kHelp)) {
        switchWindow(kInstructions);
        return true;
    }
    if (in(x, y, wx, kClose)) {
        toggleWindow(kInventory);
        return true;
    }
    int page = _state.itemPage;
    if (lineClick(x, y, itemPages(), page, true)) {
        _state.itemPage = page;
        return true;
    }
    int slot = -1;
    const std::string there = inventoryItemAt(x, y, &slot);
    if (slot < 0)
        return false;
    if (_state.held.empty()) {
        if (there.empty())
            return false;
        playItemSound(there);
        endFresh();
        holdItem(there, slot);
        _ui.heldFrom = slot;
        _ui.heldFor = 0;
        return true;
    }
    if (!there.empty()) {
        combineOnto(there, slot);
        return true;
    }
    // Put back where it came from within a third of a second: a double
    // click, which examines it ([0x48390c]).
    if (slot == _ui.heldFrom && _ui.heldFor < 0.33f) {
        switchWindow(kExamine);
        return true;
    }
    playItemSound(_state.held);
    if (GameState::Item *i = _state.findItem(_state.held, {3}))
        i->slot = slot;
    releaseHeld();
    return true;
}

int ScenePage::combineRow(const std::string &held, const std::string &target) {
    // 0x41e780: the first row each of whose Parts is one of the two, that
    // can be combined, whose Condition holds.
    const InventoryRules rules = _ctx.game ? _ctx.game->inventory : InventoryRules{};
    const Table &t = itemTable(rules.combinations);
    for (size_t r = 0; r < t.rows.size(); r++) {
        const std::vector<std::string> parts = names(t.cell(r, 0));
        if (parts.empty() || std::atoi(unquoted(t.cell(r, 3)).c_str()) == 0)
            continue;
        if (std::all_of(parts.begin(), parts.end(), [&](const std::string &p) { return p == held || p == target; }) &&
            testCondition(unquoted(t.cell(r, 4)), _state))
            return int(r);
    }
    return -1;
}

void ScenePage::combineOnto(const std::string &target, int slot) {
    // The item in hand put on another (0x41e6a0): the other used up, the
    // one in hand too unless it's among the Results; the rest given in the
    // bag, the first in the other's box; then the Event.
    const std::string held = _state.held;
    const int r = combineRow(held, target);
    if (r < 0) {
        runFromInventory("talk gen_nocombine", true);
        return;
    }
    const InventoryRules rules = _ctx.game ? _ctx.game->inventory : InventoryRules{};
    const Table &t = itemTable(rules.combinations);
    const std::vector<std::string> results = names(t.cell(size_t(r), 1));
    for (GameState::Item &i : _state.items)
        if (i.name == target && (i.state == 1 || i.state == 2) && i.slot == slot) {
            i.state = 4;
            break;
        }
    const bool kept = std::find(results.begin(), results.end(), held) != results.end();
    if (GameState::Item *i = _state.findItem(held, {3}))
        i->state = kept ? 2 : 4;
    _state.held.clear();
    bool first = true;
    for (const std::string &item : results)
        if (item != held) {
            addItem(_state, item, 2, first ? slot : -1);
            first = false;
        }
    const std::string event = unquoted(t.cell(size_t(r), 5));
    logScript("combine: " + event);
    runFromInventory(event.empty() || event == "0" ? "talk gen_combine" : event, true);
}

void ScenePage::drawInventory(int alpha) {
    // 0x41cd50, 0x41d970: the items at their boxes' corners, one just
    // taken blinking; the description of the one under the mouse.
    const int wx = windowLeft(kInventory);
    drawLine(itemPages(), _state.itemPage, alpha);
    for (const GameState::Item &i : _state.items) {
        if ((i.state != 1 && i.state != 2) || i.slot / 16 != _state.itemPage || (i.state == 1 && !_caretOn))
            continue;
        const int box = i.slot % 16;
        blend(_ctx.screen, picture(itemPicture(i.name, "inv")), wx + kGridLeft + 112 * (box % 4),
              kTop + kGridTop + 112 * (box / 4), alpha);
    }
    const std::string hovered = _state.held.empty() ? inventoryItemAt(_lastMouseX, _lastMouseY) : std::string();
    if (!hovered.empty())
        uiText(6, 6, wx + kBar[0], kTop + kBar[1], wx + kBar[2], kTop + kBar[3], 5, itemInfo(hovered).description,
               alpha);
}

// Examine (0x41b7b0).

void ScenePage::examineFirst() {
    // 0x41bd30: the item in hand, put back; else the one examined before
    // if it's still there; else the first.
    const std::vector<std::string> items = bagItems();
    if (!_state.held.empty()) {
        _ui.examined = _state.held;
        releaseHeld();
    } else if (std::find(items.begin(), items.end(), _ui.examined) == items.end()) {
        _ui.examined = items.empty() ? std::string() : items.front();
    }
    _ui.examinedAt = -1;
    _ui.back = false;
}

bool ScenePage::canMagnify() {
    // 0x41c5b0: on the front, with a back to see, or an Examine Event
    // whose leading condition holds.
    if (_ui.examined.empty() || _ui.back)
        return false;
    if (!itemPicture(_ui.examined, "ex2").empty())
        return true;
    const std::string event = itemInfo(_ui.examined).event;
    return event.size() > 1 && leadHolds(event, _state);
}

bool ScenePage::examineClick(int x, int y) {
    const int wx = windowLeft(kExamine);
    if (in(x, y, wx, kHelp)) {
        switchWindow(kInstructions);
        return true;
    }
    if (in(x, y, wx, kClose)) {
        toggleWindow(kExamine);
        return true;
    }
    const std::vector<std::string> items = bagItems();
    int at = examinedAt(items);
    if (at < int(items.size()) && lineClick(x, y, int(items.size()), at, false)) {
        if (!_ui.dragging) {
            _ui.examined = items[size_t(at)];
            _ui.examinedAt = at;
            _ui.back = false;
        }
        return true;
    }
    if (in(x, y, wx, kReturn)) {
        switchWindow(kInventory);
        return true;
    }
    if (in(x, y, wx, kMagnifier) && canMagnify()) {
        // The back: full screen if it's bigger than the box (0x41bf3c),
        // the Examine Event run.
        playSound("select1");
        _ui.back = true;
        playSound("discovery");
        const std::string back = itemPicture(_ui.examined, "ex2");
        if (!back.empty() && (picture(back).w > kFullW || picture(back).h > kFullH))
            _ui.zoom = back;
        const std::string event = itemInfo(_ui.examined).event;
        if (event.size() > 1)
            runFromInventory(event, true);
        return true;
    }
    return false;
}

void ScenePage::drawExamine(int alpha) {
    // 0x41bec0: the picture or its back, its text, the magnifier greyed
    // when there's nothing to see.
    if (_ui.examined.empty())
        return;
    const int wx = windowLeft(kExamine);
    const std::vector<std::string> items = bagItems();
    if (items.size() > 1)
        drawLine(int(items.size()), examinedAt(items), alpha);
    if (!canMagnify())
        blend(_ctx.screen, picture("inventory/interface/maggrey.jpg"), wx + kMagGrey[0], kTop + kMagGrey[1], alpha);
    if (!_ui.zoom.empty())
        return;
    std::string pic = _ui.back ? itemPicture(_ui.examined, "ex2") : std::string();
    if (pic.empty())
        pic = itemPicture(_ui.examined, "exa");
    if (pic.empty())
        pic = itemPicture(_ui.examined, "inv");
    const image::Image &img = picture(pic);
    const int bw = kPictureBox[2] - kPictureBox[0];
    const int bh = kPictureBox[3] - kPictureBox[1];
    blend(_ctx.screen, img, wx + kPictureBox[0] + (bw - img.w) / 2, kTop + kPictureBox[1] + (bh - img.h) / 2, alpha);
    const ItemInfo info = itemInfo(_ui.examined);
    const std::string text = _ui.back && !info.flipped.empty() ? info.flipped : info.examine;
    uiText(6, 6, wx + kBar[0], kTop + kBar[1], wx + kBar[2], kTop + kBar[3], 5, text, alpha);
}

// The notebook (0x41ee10).

std::vector<ScenePage::NoteRow> ScenePage::noteRows(int section) {
    // Text\Scrapbook\<section>.txt (0x41f870): Sub-Heading, its
    // translation, Condition, Entry, its translation, a second Entry and
    // its translation. The instructions: Visible Condition, Act Notes,
    // Checkmark Condition, Entry; the routes a second Condition, the
    // minutes known once it holds.
    std::vector<NoteRow> out;
    if (section < 0 || section > 5)
        return out;
    const std::string file = std::string("scrapbook/") + kNoteFiles[section] + ".txt";
    const Table &t = itemTable(file.c_str());
    for (size_t r = 0; r < t.rows.size(); r++) {
        if (unquoted(t.cell(r, 0)).empty())
            continue;
        NoteRow row;
        std::string shown = unquoted(t.cell(r, 2));
        std::string ticked;
        if (section == kNoteInstructions) {
            shown = unquoted(t.cell(r, 0));
            ticked = unquoted(t.cell(r, 2));
        } else {
            row.name = translated(t, r, 0);
            row.entry2 = section == kNoteTravel ? std::string() : translated(t, r, 5);
            row.event = unquoted(t.cell(r, 5));
            if (section == kNoteTravel)
                ticked = unquoted(t.cell(r, 5));
        }
        row.entry = translated(t, r, 3);
        row.shown = testCondition(shown, _state);
        row.ticked = !ticked.empty() && testCondition(ticked, _state);
        out.push_back(row);
    }
    return out;
}

std::vector<ScenePage::NoteLine> ScenePage::noteLines(int &pages) {
    // The right page's lines (0x41f400): from its top, a new page where a
    // line would reach the foot.
    std::vector<NoteLine> out;
    pages = 1;
    const int section = _ui.note;
    if (section < 0)
        return out;
    const int wx = windowLeft(kNotebook);
    const int left = wx + kRight[0];
    const int right = wx + kRightEdge;
    int y = kTop + kRight[1];
    int page = 0;
    auto place = [&](NoteLine line, int h, int gap) {
        if (y + h >= kTop + kFoot && y > kTop + kRight[1])
            page++, y = kTop + kRight[1];
        line.page = page;
        line.t = y;
        line.b = y + h;
        out.push_back(line);
        y += h + gap;
    };
    auto width = [&](int font, const std::string &text) {
        if (!_ctx.fonts || size_t(font) >= _ctx.fonts->styles().size() || !_ctx.fonts->styles()[size_t(font)].font)
            return 0;
        const TextStyle &s = _ctx.fonts->styles()[size_t(font)];
        return s.font->width(text, s.pixels);
    };
    const std::vector<NoteRow> rows = noteRows(section);
    if (isList(section) && _ui.level <= 1) {
        // The names, each once (a name inside one listed is taken for it,
        // 0x420540); unread ones blink (0x420720).
        std::vector<std::string> listed;
        for (const NoteRow &row : rows) {
            const std::string name = fs::toLower(row.name);
            if (!row.shown ||
                std::any_of(listed.begin(), listed.end(), [&](const std::string &l) { return l.find(name) != l.npos; }))
                continue;
            listed.push_back(name);
            bool unread = false;
            if (section == kNoteSuspects) {
                int facts = 0;
                for (const NoteRow &r : rows)
                    facts += r.shown && fs::toLower(r.name) == name;
                const auto read = _state.tags.find("read_" + name);
                unread = (read == _state.tags.end() ? -99 : read->second) < facts;
            } else if (section == kNoteDocs) {
                unread = !_state.tags.count("read_" + fs::toLower(row.entry));
            }
            NoteLine line;
            line.l = left;
            line.r = left + width(4, row.name);
            line.text = row.name;
            line.opens = row.name;
            line.colour = unread && !_caretOn ? 14 : 13;
            place(line, textHeight(4, right - left, row.name), 5);
        }
    } else if (section == kNoteSuspects) {
        // A suspect: the labels, then the facts from past the widest label
        // (0x420df0); one page however long.
        int widest = 0;
        for (const NoteRow &row : rows)
            if (fs::toLower(row.name) == fs::toLower(_ui.entry))
                widest = std::max(widest, width(4, row.entry));
        for (const NoteRow &row : rows) {
            if (!row.shown || fs::toLower(row.name) != fs::toLower(_ui.entry))
                continue;
            NoteLine label;
            label.l = left, label.r = right, label.text = row.entry;
            NoteLine fact;
            fact.l = left + widest + 25, fact.r = right, fact.text = row.entry2;
            const int h = std::max(textHeight(4, right - left, row.entry), textHeight(4, right - fact.l, row.entry2));
            place(label, h, 0);
            y -= h;
            place(fact, h, 5);
        }
        for (NoteLine &line : out)
            if (line.page > 0)
                line.text.clear();
        return out;
    } else if (section == kNoteInstructions || section == kNoteTravel || section == kNoteTimetable) {
        // The instructions struck through once done (0x421080); the routes'
        // minutes once timed twice (0x421250); the timetable's times, the
        // entries past twice the first's width (0x420b80).
        int timeWidth = 0;
        for (const NoteRow &row : rows) {
            if (!row.shown)
                continue;
            NoteLine line;
            line.l = left, line.r = right;
            if (section == kNoteInstructions) {
                line.text = row.entry;
                line.flags = row.ticked ? 0x1000 : 0;
            } else if (section == kNoteTravel) {
                line.text = row.name + " - " + (row.ticked ? row.entry : "TBD");
            } else {
                if (!timeWidth)
                    timeWidth = 2 * width(4, row.name);
                NoteLine time;
                time.l = left, time.r = right, time.text = row.name;
                line.l = left + timeWidth;
                line.text = row.entry;
                const int h = textHeight(4, right - line.l, row.entry);
                place(time, h, 0);
                y -= h;
                place(line, h, 5);
                continue;
            }
            place(line, textHeight(4, right - left, line.text), section == kNoteTravel ? 10 : 5);
        }
    }
    for (const NoteLine &line : out)
        pages = std::max(pages, line.page + 1);
    return out;
}

bool ScenePage::notebookClick(int x, int y) {
    // The contents (0x420410), the arrows (0x420160, 0x4201c0), a name in a
    // list (0x41f62c, 0x4209f0).
    const int wx = windowLeft(kNotebook);
    const std::vector<NoteRow> contents = [&] {
        const Table &t = itemTable("scrapbook/contents.txt");
        std::vector<NoteRow> rows;
        for (size_t r = 0; r < t.rows.size(); r++) {
            NoteRow row;
            row.name = translated(t, r, 0);
            row.shown = !row.name.empty() && testCondition(unquoted(t.cell(r, 2)), _state);
            rows.push_back(row);
        }
        return rows;
    }();
    int cy = kTop + kContents[1];
    for (size_t i = 0; i < contents.size(); i++) {
        if (!contents[i].shown)
            continue;
        const int font = int(i) == _ui.note ? 5 : 4;
        const int h = textHeight(font, 300, contents[i].name);
        const TextStyle *s =
            _ctx.fonts && size_t(font) < _ctx.fonts->styles().size() ? &_ctx.fonts->styles()[size_t(font)] : nullptr;
        const int w = s && s->font ? s->font->width(contents[i].name, s->pixels) : 0;
        if (inside(x, y, wx + kContents[0], cy, wx + kContents[0] + w, cy + h)) {
            playSound("select1");
            _ui.note = int(i);
            _ui.level = isList(_ui.note) ? 1 : 2;
            _ui.at[_ui.level] = 0;
            return true;
        }
        cy += h + 5;
    }
    if (_ui.note < 0)
        return false;
    int pages = 1;
    const std::vector<NoteLine> lines = noteLines(pages);
    const int level = std::clamp(_ui.level, 0, 2);
    int &at = _ui.at[level];
    at = std::clamp(at, 0, pages - 1);
    const bool suspect = _ui.note == kNoteSuspects && _ui.level == 2;
    const image::Image &backPic = picture("inventory/interface/scraparrowbackward.png");
    const image::Image &onPic = picture("inventory/interface/scraparrowforward.png");
    if ((suspect || at > 0) && inside(x, y, wx + kArrowBack[0], kTop + kArrowBack[1], wx + kArrowBack[0] + backPic.w,
                                      kTop + kArrowBack[1] + backPic.h)) {
        playSound("mouseover1");
        if (at > 0)
            at--;
        else if (suspect)
            _ui.level = 1;
        return true;
    }
    if (at < pages - 1 &&
        inside(x, y, wx + kArrowOn[0], kTop + kArrowOn[1], wx + kArrowOn[0] + onPic.w, kTop + kArrowOn[1] + onPic.h)) {
        playSound("mouseover1");
        at++;
        return true;
    }
    for (const NoteLine &line : lines) {
        if (line.opens.empty() || line.page != at || !inside(x, y, line.l, line.t, line.r, line.b))
            continue;
        const std::vector<NoteRow> rows = noteRows(_ui.note);
        if (_ui.note == kNoteSuspects) {
            // Read: as many facts as are shown now (0x41f750).
            playSound("select1");
            int facts = 0;
            for (const NoteRow &r : rows)
                facts += r.shown && fs::toLower(r.name) == fs::toLower(line.opens);
            _state.tags["read_" + fs::toLower(line.opens)] = facts;
            _ui.entry = line.opens;
            _ui.level = 2;
            _ui.at[2] = 0;
            return true;
        }
        // A document full screen over the scene darkened; its Event.
        for (const NoteRow &r : rows)
            if (r.shown && r.name == line.opens) {
                _state.tags["read_" + fs::toLower(r.entry)] = 0;
                _ui.zoom = "inventory/scrapbook/" + r.entry;
                if (r.event.size() > 1)
                    _runner->run(r.event);
                break;
            }
        return true;
    }
    return false;
}

std::vector<std::string> ScenePage::readableDocuments() {
    // The notebook's documents whose Event a click on the name runs: the
    // first shown row of each name, as the click finds it.
    std::vector<std::string> out;
    if (!windows())
        return out;
    std::vector<std::string> seen;
    for (const NoteRow &r : noteRows(kNoteDocs)) {
        if (!r.shown || std::find(seen.begin(), seen.end(), r.name) != seen.end())
            continue;
        seen.push_back(r.name);
        if (r.event.size() > 1)
            out.push_back(r.name);
    }
    return out;
}

bool ScenePage::readDocument(const std::string &name) {
    const std::vector<std::string> docs = readableDocuments();
    if (std::find(docs.begin(), docs.end(), name) == docs.end())
        return false;
    if (!_runner->idle())
        _runner->clear();
    for (const NoteRow &r : noteRows(kNoteDocs))
        if (r.shown && r.name == name) {
            _state.tags["read_" + fs::toLower(r.entry)] = 0;
            _runner->run(r.event);
            break;
        }
    return true;
}

ScenePage::HandInput ScenePage::handStepWindows(HandGoal &goal) {
    // As a player works the windows: I opens and closes the inventory and
    // puts an item in hand back (0x4196e1), the drop-down's notebook opens
    // the notebook, X closes a window.
    using In = HandInput;
    auto click = [](int x, int y) { return In{In::Kind::kClick, x, y, 0}; };
    const In keyI{In::Kind::kKey, 0, 0, 'i'};
    if (_ui.fade != 0)
        return {};
    const int wx = windowLeft(_ui.page);
    const In closeX = click(wx + (kClose[0] + kClose[2]) / 2, kTop + (kClose[1] + kClose[3]) / 2);
    auto shut = [&]() -> In {
        if (_ui.page == kNotebook)
            return click(5, kScreenH - 30); // off it
        return _ui.page == kInstructions || _ui.page == kInventory || _ui.page == kExamine ? closeX : keyI;
    };
    // The inventory open on its own page, nothing in hand but `want`.
    auto toInventory = [&](const std::string &want) -> std::optional<In> {
        if (!_ui.open)
            return keyI; // opens it, or first puts the item in hand back
        if (_ui.page == kExamine)
            return click(wx + (kReturn[0] + kReturn[2]) / 2, kTop + (kReturn[1] + kReturn[3]) / 2);
        if (_ui.page != kInventory)
            return shut();
        if (_ui.alpha < 255)
            return In{};
        if (!_state.held.empty() && _state.held != want)
            return closeX; // then I puts it back
        return std::nullopt;
    };
    // The item's box clicked, its page turned to first.
    bool onBox = false; // box()'s click is on the box, not a page arrow
    auto box = [&](const std::string &item) -> In {
        onBox = false;
        int slot = item == _state.held ? _ui.heldFrom : -1;
        for (int k = 0; k < itemPages() * 16 && slot < 0; k++)
            if (itemInSlot(k) == item)
                slot = k;
        if (slot < 0) {
            goal.failed = true;
            return {};
        }
        if (_state.itemPage != slot / 16)
            return _state.itemPage < slot / 16 ? click(wx + kOn[2] - 4, kTop + (kOn[1] + kOn[3]) / 2)
                                               : click(wx + kBack[0] + 4, kTop + (kBack[1] + kBack[3]) / 2);
        const int b = slot % 16;
        onBox = true;
        return click(wx + kGridLeft + 112 * (b % 4) + 48, kTop + kGridTop + 112 * (b / 4) + 48);
    };
    switch (goal.kind) {
    case HandGoal::Kind::kClick:
    case HandGoal::Kind::kUse: {
        const std::string want = goal.kind == HandGoal::Kind::kUse ? goal.items.at(0) : std::string();
        if (_state.held != want) {
            if (want.empty())
                return _ui.open ? shut() : keyI;
            if (const std::optional<In> in = toInventory(want))
                return *in;
            return box(want);
        }
        if (_ui.open)
            return shut(); // the item kept in hand
        int x;
        int y;
        if (!pointFor(goal.target, x, y, want)) {
            goal.failed = true;
            return {};
        }
        goal.done = true;
        return click(x, y);
    }
    case HandGoal::Kind::kCombine: {
        // The first part taken up and clicked on the second (0x41e6a0).
        if (goal.items.size() != 2) {
            goal.failed = true;
            return {};
        }
        if (const std::optional<In> in = toInventory(goal.items[0]))
            return *in;
        if (_state.held != goal.items[0])
            return box(goal.items[0]);
        const In in = box(goal.items[1]);
        goal.done = onBox;
        return in;
    }
    case HandGoal::Kind::kFlip: {
        // Examined by a double click on its box, turned over by the
        // magnifier.
        const std::string &item = goal.items.at(0);
        if (_ui.open && _ui.page == kExamine && _ui.alpha >= 255 && _state.held.empty()) {
            if (_ui.examined != item) {
                goal.failed = true;
                return {};
            }
            goal.done = true;
            return click(wx + (kMagnifier[0] + kMagnifier[2]) / 2, kTop + (kMagnifier[1] + kMagnifier[3]) / 2);
        }
        if (const std::optional<In> in = toInventory(item))
            return *in;
        return box(item); // taken up, then put back at once
    }
    case HandGoal::Kind::kRead: {
        const std::string &doc = goal.items.at(0);
        if (!_ui.open || _ui.page != kNotebook) {
            if (_ui.open || !_state.held.empty())
                return _ui.open ? shut() : keyI;
            bool clicked = false;
            return dropInput(3, clicked);
        }
        if (_ui.alpha < 255)
            return {};
        int x;
        int y;
        bool name = false;
        if (!notebookPoint(doc, x, y, name)) {
            goal.failed = true;
            return {};
        }
        goal.done = name;
        return click(x, y);
    }
    case HandGoal::Kind::kTravel:
        return _ui.open ? shut() : keyI; // (handStep takes it from there)
    case HandGoal::Kind::kCompare:
    case HandGoal::Kind::kExamine:
        break;
    }
    goal.failed = true;
    return {};
}

bool ScenePage::notebookPoint(const std::string &doc, int &x, int &y, bool &name) {
    // The documents' contents row, then the page the name is on, then the
    // name, where notebookClick finds them.
    name = false;
    const int wx = windowLeft(kNotebook);
    if (_ui.note != kNoteDocs || _ui.level != 1) {
        const Table &t = itemTable("scrapbook/contents.txt");
        int cy = kTop + kContents[1];
        for (size_t r = 0; r < t.rows.size(); r++) {
            const std::string name = translated(t, r, 0);
            if (name.empty() || !testCondition(unquoted(t.cell(r, 2)), _state))
                continue;
            const int font = int(r) == _ui.note ? 5 : 4;
            const int h = textHeight(font, 300, name);
            if (int(r) == kNoteDocs) {
                x = wx + kContents[0] + 4;
                y = cy + h / 2;
                return true;
            }
            cy += h + 5;
        }
        return false;
    }
    int pages = 1;
    const std::vector<NoteLine> lines = noteLines(pages);
    const int at = std::clamp(_ui.at[1], 0, pages - 1);
    for (const NoteLine &line : lines) {
        if (line.opens != doc)
            continue;
        if (line.page != at) {
            const bool on = line.page > at;
            x = wx + (on ? kArrowOn[0] : kArrowBack[0]) + 8;
            y = kTop + (on ? kArrowOn[1] : kArrowBack[1]) + 8;
        } else {
            x = (line.l + std::max(line.l + 1, line.r)) / 2;
            y = (line.t + line.b) / 2;
            name = true;
        }
        return true;
    }
    return false;
}

void ScenePage::drawNotebook(int alpha) {
    // 0x41f400: the contents on the left, the section on the right, the
    // arrows.
    const int wx = windowLeft(kNotebook);
    const Table &t = itemTable("scrapbook/contents.txt");
    int cy = kTop + kContents[1];
    for (size_t r = 0; r < t.rows.size(); r++) {
        const std::string name = translated(t, r, 0);
        if (name.empty() || !testCondition(unquoted(t.cell(r, 2)), _state))
            continue;
        cy += uiText(int(r) == _ui.note ? 5 : 4, 13, wx + kContents[0], cy, wx + kContents[0] + 300, cy + 100, 0, name,
                     alpha) +
              5;
    }
    if (_ui.note < 0)
        return;
    int pages = 1;
    const std::vector<NoteLine> lines = noteLines(pages);
    const int at = std::clamp(_ui.at[std::clamp(_ui.level, 0, 2)], 0, pages - 1);
    for (const NoteLine &line : lines)
        if (line.page == at && !line.text.empty())
            uiText(line.font, line.colour, line.l, line.t, line.r, line.b, line.flags, line.text, alpha);
    if ((_ui.note == kNoteSuspects && _ui.level == 2) || at > 0)
        blend(_ctx.screen, picture("inventory/interface/scraparrowbackward.png"), wx + kArrowBack[0],
              kTop + kArrowBack[1], alpha);
    if (at < pages - 1)
        blend(_ctx.screen, picture("inventory/interface/scraparrowforward.png"), wx + kArrowOn[0], kTop + kArrowOn[1],
              alpha);
}

std::string ScenePage::notePortrait() {
    // 0x41f330: over a name in the suspects' list, the first portrait whose
    // name is in it.
    if (!windows() || !_ui.open || _ui.page != kNotebook || _ui.note != kNoteSuspects || _ui.level > 1)
        return {};
    int pages = 1;
    const std::vector<NoteLine> lines = noteLines(pages);
    const int at = std::clamp(_ui.at[1], 0, pages - 1);
    for (const NoteLine &line : lines)
        if (line.page == at && inside(_lastMouseX, _lastMouseY, line.l, line.t, line.r, line.b)) {
            const std::string name = fs::toLower(line.opens);
            for (const char *p : kPortraits)
                if (name.find(p) != std::string::npos)
                    return std::string("locations/poirot.flat/cutouts/cursor_") + p + ".tga";
        }
    return {};
}

bool ScenePage::instructionsLeft() {
    // "notevalid" (0x41ff30): an instruction shown and not done; the
    // notebook turns to the instructions as it asks.
    if (!windows())
        return false;
    _ui.note = kNoteInstructions;
    const std::vector<NoteRow> rows = noteRows(kNoteInstructions);
    return std::any_of(rows.begin(), rows.end(), [](const NoteRow &r) { return r.shown && !r.ticked; });
}

void ScenePage::drawWindow() {
    // 0x41b320: the window shown, at the fade's alpha; a picture full
    // screen over the scene darkened.
    const int a = int(_ui.alpha);
    blend(_ctx.screen, windowPicture(_ui.page), windowLeft(_ui.page), kTop, a);
    if (_ui.page == kInventory)
        drawInventory(a);
    else if (_ui.page == kExamine)
        drawExamine(a);
    else if (_ui.page == kNotebook)
        drawNotebook(a);
    if (!_ui.zoom.empty()) {
        interface_draw::darken(_ctx.screen, 0xc0);
        const image::Image &z = picture(_ui.zoom);
        blend(_ctx.screen, z, (kScreenW - z.w) / 2, (kScreenH - z.h) / 2, 255);
    }
}

} // namespace reluva::awe
