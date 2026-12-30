// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/party_screen.h"

#include "common/fs.h"
#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/gui/painter.h"
#include "engines/odyssey/kotor/resources.h"

#include <map>

namespace reluva::odyssey {

namespace {

constexpr uint32_t kNoString = 0xffffffff;
// dialog.tlk's, as 0x6b9020, 0x6b98a4, 0x6b96ce, 0x6b96eb and 0x6b91d8 push them.
constexpr uint32_t kAddString = 38455;
constexpr uint32_t kRemoveString = 38456;
constexpr uint32_t kSureString = 38328;       // "Are you sure this is the party configuration you want?"
constexpr uint32_t kFewString = 38329;        // "You have less than 3 characters in your party. ..."
constexpr uint32_t kCantJoinString = 42376;   // "... currently unable to join the party."
constexpr uint32_t kCantCancelString = 42405; // "You cannot cancel from this screen at this time. ..."
constexpr uint32_t kMustStayString = 42406;   // "This character must be a member of your party at this time."
constexpr uint32_t kOKString = 1580;
constexpr uint32_t kCancelString = 1581;

// A chosen member's border, 0x6b86d0's; the Accept button's text with no
// room left, and with room, 0x6b9054's and 0x6b90a0's.
constexpr std::array<float, 3> kChosenColor{0.28f, 0.92f, 0.11f};
constexpr std::array<float, 3> kFullColor{0.0f, 0.33f, 0.49f};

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

bool inside(const GUIExtent &box, int x, int y) {
    return x >= box.left && x < box.left + box.width && y >= box.top && y < box.top + box.height;
}

std::string slotTag(const char *name, int slot) {
    return name + std::to_string(slot);
}

// The slot a tag such as "btn_npc4" names, or -1.
int slotOf(const std::string &tag) {
    const std::string prefix = "btn_npc";
    if (tag.size() != prefix.size() + 1 || tag.compare(0, prefix.size(), prefix) != 0)
        return -1;
    const int n = tag.back() - '0';
    return n >= 0 && n < 9 ? n : -1;
}

} // namespace

Error PartyScreen::open(const kotor::Resources &resources, GUIPainter &painter, const std::array<PartySlot, 9> &slots,
                        int width, int height) {
    _painter = &painter;
    _width = width;
    _height = height;
    if (Error err = readLayout(resources, "partyselection", _layout))
        return err;
    if (Error err = readLayout(resources, "confirm", _confirm))
        return err;
    _slots = slots;
    _in.fill(false);
    for (int i = 0; i < 9; ++i)
        if (_slots[size_t(i)].available && (_slots[size_t(i)].chosen || _slots[size_t(i)].forced))
            _in[size_t(i)] = true;
    // The first forced member, else the first chosen, shows first (guessed).
    _selected = -1;
    for (int i = 0; i < 9 && _selected < 0; ++i)
        if (_in[size_t(i)] && _slots[size_t(i)].forced)
            _selected = i;
    for (int i = 0; i < 9 && _selected < 0; ++i)
        if (_in[size_t(i)])
            _selected = i;
    _message = kNoString;
    _hovered.clear();
    _pressed.clear();
    return Error::success();
}

int PartyScreen::chosenCount() const {
    int n = 0;
    for (const bool in : _in)
        n += in;
    return n;
}

std::vector<int> PartyScreen::chosen() const {
    std::vector<int> out;
    for (int i = 0; i < 9; ++i)
        if (_in[size_t(i)])
            out.push_back(i);
    return out;
}

// Only one that can join and isn't forced comes in or out, and none comes
// in past two; the others say why not (0x6b9600).
void PartyScreen::toggle(int slot) {
    const PartySlot &s = _slots[size_t(slot)];
    if (!s.available || s.forced) {
        _message = s.forced ? kMustStayString : kCantJoinString;
        _question = false;
        return;
    }
    if (_in[size_t(slot)])
        _in[size_t(slot)] = false;
    else if (chosenCount() < kMostChosen)
        _in[size_t(slot)] = true;
}

// Back leaves the party as it was, unless a member is forced (0x6b9140).
PartyScreenResult PartyScreen::back() {
    for (const PartySlot &s : _slots)
        if (s.forced) {
            _message = kCantCancelString;
            _question = false;
            return PartyScreenResult::kOpen;
        }
    return PartyScreenResult::kCancelled;
}

GUIExtent PartyScreen::box() const {
    return placePanel(_layout.panel().extent, GUIPlacement::kCentred640, _width, _height);
}

std::string PartyScreen::buttonAt(int x, int y) const {
    const GUIExtent p = box();
    std::string found;
    for (const GUIControl &c : _layout.controls())
        if ((GUIControlType(c.type) == GUIControlType::kButton || GUIControlType(c.type) == GUIControlType::kToggle) &&
            inside({p.left + c.extent.left, p.top + c.extent.top, c.extent.width, c.extent.height}, x, y))
            found = fs::toLower(c.tag);
    return found;
}

std::string PartyScreen::text(uint32_t strref) const {
    GUIText t;
    t.strref = strref;
    return _painter->textOf(t);
}

PartyScreenResult PartyScreen::event(const Event &ev) {
    if (_message != kNoString) {
        if (ev.type == EventType::kMouseMove) {
            _hovered = messageButtonAt(ev.mouseX, ev.mouseY);
        } else if (ev.type == EventType::kMouseUp) {
            const std::string at = messageButtonAt(ev.mouseX, ev.mouseY);
            if (at.empty())
                return PartyScreenResult::kOpen;
            const bool done = _question && at == "btn_ok";
            _message = kNoString;
            _hovered.clear();
            if (done)
                return PartyScreenResult::kDone;
        } else if (ev.type == EventType::kKeyDown && !ev.repeat && ev.key == key::kEscape) {
            _message = kNoString;
        }
        return PartyScreenResult::kOpen;
    }
    switch (ev.type) {
    case EventType::kMouseMove:
        _hovered = buttonAt(ev.mouseX, ev.mouseY);
        break;
    case EventType::kMouseDown:
        _pressed = buttonAt(ev.mouseX, ev.mouseY);
        break;
    case EventType::kMouseUp: {
        const std::string at = buttonAt(ev.mouseX, ev.mouseY);
        const std::string pressed = _pressed;
        _pressed.clear();
        if (at.empty() || at != pressed)
            break;
        // A click on a member shows them; a double click, as Add or Remove
        // does, brings them in or out (guessed: 0x6b9600 takes two of the
        // button's events, 0x27 and 0x2d, which aren't traced).
        if (const int slot = slotOf(at); slot >= 0) {
            _selected = slot;
            if (ev.clicks >= 2)
                toggle(slot);
        } else if (at == "btn_accept" && _selected >= 0) {
            toggle(_selected);
        } else if (at == "btn_done") {
            // Fewer than two besides the player asks again more sharply (0x6b98a4).
            _message = chosenCount() < kMostChosen ? kFewString : kSureString;
            _question = true;
        } else if (at == "btn_back") {
            return back();
        }
        break;
    }
    case EventType::kKeyDown:
        if (!ev.repeat && ev.key == key::kEscape)
            return back();
        break;
    default:
        break;
    }
    return PartyScreenResult::kOpen;
}

void PartyScreen::draw(Surface &overlay) const {
    std::map<std::string, GUIControlState> state;
    for (int i = 0; i < 9; ++i) {
        const PartySlot &s = _slots[size_t(i)];
        // One who can join shows their portrait; the others, the
        // layout's shadow of them (0x6b92e1's loop, inferred).
        GUIControlState &portrait = state[slotTag("lbl_char", i)];
        portrait.hidden = !s.available;
        portrait.picture = s.portrait;
        state[slotTag("lbl_na", i)].hidden = s.available;
        state[slotTag("btn_npc", i)].hidden = true;
    }
    state["lbl_count"].text = std::to_string(kMostChosen - chosenCount());
    const PartySlot *shown = _selected >= 0 ? &_slots[size_t(_selected)] : nullptr;
    state["lbl_npc_name"].text = shown && shown->available ? shown->name : std::string();
    state["lbl_npc_level"].text = shown && shown->available ? shown->level : std::string();
    state["btn_accept"].hidden = true;
    if (_message == kNoString && !_hovered.empty())
        state[_hovered].highlighted = true;
    _painter->draw(overlay, _layout, GUIPlacement::kCentred640, state);

    const GUIExtent p = box();
    // Each member's button: all green round one chosen; else only its
    // highlight under the pointer and its selection round the one shown
    // (0x6b86d0 sets two colours and an alpha, which controls' inferred).
    for (int i = 0; i < 9; ++i) {
        const GUIControl *c = _layout.find(slotTag("btn_npc", i));
        if (!c)
            continue;
        GUIControl b = *c;
        GUIControlState st;
        st.highlighted = _message == kNoString && _hovered == fs::toLower(c->tag);
        st.selected = i == _selected;
        if (_in[size_t(i)]) {
            for (std::optional<GUIBorder> *border : {&b.border, &b.highlight, &b.selected, &b.highlightSelected})
                if (*border)
                    (*border)->color = kChosenColor;
        } else if (!st.highlighted && !st.selected) {
            b.border.reset();
        }
        _painter->drawControl(overlay, b, p.left, p.top, st);
    }
    if (const GUIControl *c = _layout.find("btn_accept")) {
        GUIControl b = *c;
        GUIControlState st;
        st.highlighted = _message == kNoString && _hovered == "btn_accept";
        const bool adding = _selected < 0 || !_in[size_t(_selected)];
        st.text = text(adding ? kAddString : kRemoveString);
        if (adding && chosenCount() >= kMostChosen && b.text)
            b.text->color = kFullColor;
        _painter->drawControl(overlay, b, p.left, p.top, st);
    }
    drawMessage(overlay);
}

std::optional<MessageBoxPlaces> PartyScreen::messagePlaces() const {
    if (_message == kNoString)
        return std::nullopt;
    const GUIControl *message = _confirm.find("lb_message");
    if (!message || message->protoItem.empty() || !message->protoItem[0].text)
        return std::nullopt;
    const std::string s = text(_message);
    const std::string &font = message->protoItem[0].text->font;
    MessageBoxPlaces places;
    if (placeMessageBox(
            _confirm, _question, false, _painter->lineHeight(font),
            [&](int width) { return _painter->lineCount(font, s, width); }, places))
        return std::nullopt;
    const GUIExtent given = _confirm.panel().extent;
    const GUIExtent at = placePanel(given, GUIPlacement::kCentred640, _width, _height);
    places.panel.left += at.left - given.left;
    places.panel.top += at.top - given.top;
    return places;
}

std::string PartyScreen::messageButtonAt(int x, int y) const {
    const std::optional<MessageBoxPlaces> p = messagePlaces();
    if (!p)
        return {};
    auto on = [&](const GUIExtent &b) {
        return inside({p->panel.left + b.left, p->panel.top + b.top, b.width, b.height}, x, y);
    };
    if (on(p->ok))
        return "btn_ok";
    if (_question && on(p->cancel))
        return "btn_cancel";
    return {};
}

void PartyScreen::drawMessage(Surface &overlay) const {
    const std::optional<MessageBoxPlaces> p = messagePlaces();
    if (!p)
        return;
    GUIControl panel = _confirm.panel();
    panel.extent = p->panel;
    _painter->drawControl(overlay, panel, 0, 0, {});
    const GUIControl &message = *_confirm.find("lb_message");
    const GUIText &style = *message.protoItem[0].text;
    const int x = p->panel.left;
    const int y = p->panel.top;
    _painter->drawText(overlay, style.font, text(_message),
                       {x + p->message.left + message.padding, y + p->message.top + message.padding, p->textWidth,
                        p->message.height - 2 * message.padding},
                       style.alignment, style.color.value_or(std::array<float, 3>{1, 1, 1}), 1.0f, true);
    const std::array<std::pair<const char *, uint32_t>, 2> buttons{
        {{"btn_ok", kOKString}, {"btn_cancel", kCancelString}}};
    for (const auto &[tag, strref] : buttons) {
        const GUIControl *c = _confirm.find(tag);
        const bool cancel = std::string_view(tag) == "btn_cancel";
        if (!c || (cancel && !_question))
            continue;
        GUIControl button = *c;
        button.extent = cancel ? p->cancel : p->ok;
        GUIControlState st;
        st.highlighted = _hovered == tag;
        st.text = text(strref);
        _painter->drawControl(overlay, button, x, y, st);
    }
}

} // namespace reluva::odyssey
