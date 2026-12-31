// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/interface/canvas.h"
#include "engines/tgb/interface/control.h"
#include "engines/tgb/interface/interface.h"
#include "engines/tgb/interface/scroll.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::tgb {

namespace {

constexpr int kRowGap = 2; // that a row is taller than its letters

/** What the two kinds of list have in common: rows of one height, in a scrolling control or not. */
class List : public Control {
public:
    using Control::Control;

protected:
    const Font *font() const {
        const Profile *const looks = profile();
        return looks ? looks->font() : nullptr;
    }
    int rowHeight() const {
        const Font *const letters = font();
        return letters ? letters->lineHeight + kRowGap : 0;
    }
    /** The row under the mouse; none is `rows` or more. */
    size_t rowAt(const MouseInput &mouse) const {
        const int down = mouse.at.y - onCanvas().y;
        return rowHeight() > 0 && down >= 0 ? size_t(down / rowHeight()) : SIZE_MAX;
    }
};

/** GuiListBoxCtrl: a list to choose from. */
class ListBox : public List {
public:
    using List::List;

    static void describe(Fields &fields) {
        fields.add("AllowMultipleSelections", &ListBox::_choosesSeveral);
        fields.add("fitParentWidth", &ListBox::_fitsParent);
    }

    const std::vector<std::string> &items() const { return _items; }
    const std::vector<int> &selected() const { return _selected; }

    void add(const std::string &item) {
        _items.push_back(item);
        fit();
    }
    void removeItem(int index) {
        _items.erase(_items.begin() + index);
        std::vector<int> kept;
        for (const int one : _selected)
            if (one != index)
                kept.push_back(one > index ? one - 1 : one);
        _selected = std::move(kept);
        fit();
    }
    // The size stays until something's added.
    void clear() {
        _items.clear();
        _selected.clear();
    }
    bool hasItem(int index) const { return index >= 0 && size_t(index) < _items.size(); }
    void select(int index, bool isSelected) {
        const auto found = std::find(_selected.begin(), _selected.end(), index);
        if (!isSelected && found != _selected.end()) {
            _selected.erase(found);
        } else if (isSelected && found == _selected.end()) {
            if (!_choosesSeveral)
                _selected.clear();
            _selected.push_back(index);
            machine().callMethod(*this, "onSelect", {integerText(index), _items[size_t(index)]});
        }
    }
    void clearSelection() { _selected.clear(); }

    void draw(Painter &painter, Point at) override {
        const Profile *const looks = profile();
        const Font *const letters = font();
        if (!letters)
            return;
        for (size_t n = 0; n < _items.size(); n++) {
            const int top = at.y + int(n) * rowHeight();
            const Rect row(at.x, top, at.x + extent().x, top + rowHeight());
            if (!row.intersects(painter.clip()))
                continue;
            if (std::find(_selected.begin(), _selected.end(), int(n)) != _selected.end())
                painter.fill(row, looks->fill);
            painter.text(*letters, at.x + kIndent, top + kRowGap / 2, _items[n], looks->fontColours[Profile::kText]);
        }
        drawChildren(painter, at);
    }

    void mouseDown(const MouseInput &mouse) override {
        const size_t row = rowAt(mouse);
        if (!isActive() || row >= _items.size())
            return;
        select(int(row), true);
        if (mouse.clicks == 2) {
            machine().callMethod(*this, "onDoubleClick", {});
            runAltCommand();
        }
    }

protected:
    void onWake() override { fit(); }

private:
    static constexpr int kIndent = 2;
    static constexpr int kSpare = 6; // that the list is wider than its longest text

    void fit() {
        const Font *const letters = font();
        if (!letters)
            return;
        int width = 0;
        for (const std::string &item : _items)
            width = std::max(width, textWidth(*letters, item) + kSpare);
        const Control *const outer = parent();
        if (_fitsParent && outer)
            width = std::max(width, widthWithin(*outer));
        resize(position(), {width, int(_items.size()) * rowHeight()});
    }
    static int widthWithin(const Control &outer);

    std::vector<std::string> _items;
    std::vector<int> _selected;
    bool _choosesSeveral = true;
    bool _fitsParent = true;
};

int ListBox::widthWithin(const Control &outer) {
    return isScroll(outer) ? scrollRoom(outer) : 0;
}

/** GuiTextListCtrl: rows with numbers of the scripts' own, and perhaps columns, a tab between them. */
class TextList : public List {
public:
    struct Row {
        int id;
        std::string text;
        bool isActive = true;
    };

    using List::List;

    static void describe(Fields &fields) {
        fields.add("enumerate", &TextList::_isNumbered);
        fields.add("resizeCell", &TextList::_fitsText);
        fields.add("columns", &TextList::_columns);
        fields.add("fitParentWidth", &TextList::_fitsParent);
        fields.add("clipColumnText", &TextList::_clipsColumns);
    }

    std::vector<Row> &rows() { return _rows; }
    int selectedRow() const { return _selected; }
    int find(int id) const {
        for (size_t n = 0; n < _rows.size(); n++)
            if (_rows[n].id == id)
                return int(n);
        return -1;
    }
    void insert(const Row &row, int place) {
        const bool isLast = place < 0 || size_t(place) > _rows.size();
        _rows.insert(isLast ? _rows.end() : _rows.begin() + place, row);
        fit();
    }
    void remove(int place) {
        if (place < 0 || size_t(place) >= _rows.size())
            return;
        _rows.erase(_rows.begin() + place);
        if (_selected >= int(_rows.size()))
            _selected = -1;
        fit();
    }
    void clear() {
        _rows.clear();
        _selected = -1;
        fit();
    }
    void select(int place) {
        if (place < 0 || size_t(place) >= _rows.size()) {
            _selected = -1;
            return;
        }
        _selected = place;
        const Row chosen = _rows[size_t(place)];
        machine().callMethod(*this, "onSelect", {integerText(chosen.id), chosen.text});
        runCommand();
    }

    void draw(Painter &painter, Point at) override {
        const Profile *const looks = profile();
        const Font *const letters = font();
        if (!letters)
            return;
        for (size_t n = 0; n < _rows.size(); n++) {
            const int top = at.y + int(n) * rowHeight();
            const Rect row(at.x, top, at.x + extent().x, top + rowHeight());
            if (!row.intersects(painter.clip()))
                continue;
            const bool isSelected = int(n) == _selected;
            if (isSelected || (looks->overIsSelected && int(n) == _over))
                painter.fill(row, looks->fillOver);
            // The rest of its frame is under the rows next to it.
            if (isSelected) {
                painter.fill(Rect(row.left, row.top, row.left + 1, row.bottom), looks->borderColourOver);
                painter.fill(Rect(row.right - 1, row.top, row.right, row.bottom), looks->borderColourOver);
            }
            const int colour = !_rows[n].isActive              ? Profile::kTextOff
                               : isSelected || int(n) == _over ? Profile::kTextOver
                                                               : Profile::kText;
            drawColumns(painter, *letters, row, _rows[n].text, looks->fontColours[size_t(colour)], looks->fontColours);
        }
        drawChildren(painter, at);
    }

    void mouseDown(const MouseInput &mouse) override {
        const size_t row = rowAt(mouse);
        if (!isActive() || row >= _rows.size())
            return;
        if (mouse.clicks == 2 && int(row) == _selected)
            runAltCommand();
        else
            select(int(row));
    }
    void mouseMoved(const MouseInput &mouse) override { _over = int(std::min(rowAt(mouse), size_t(INT32_MAX))); }
    void mouseLeft() override { _over = -1; }

    void fit() {
        const Font *const letters = font();
        if (!letters)
            return;
        int width = kLeastWidth;
        if (_fitsText)
            for (const Row &row : _rows) {
                const std::vector<std::string> texts = split(row.text, '\t');
                const size_t last = std::min(texts.size(), columnPlaces().size()) - 1;
                width = std::max(width, columnPlaces()[last] + textWidth(*letters, texts[last]) + kSpare);
            }
        resize(position(), {width, int(_rows.size()) * rowHeight()});
    }

protected:
    void onWake() override { fit(); }

private:
    static constexpr int kIndent = 4;
    static constexpr int kSpare = 8;
    static constexpr int kLeastWidth = 80;

    static std::vector<std::string> split(const std::string &text, char between) {
        std::vector<std::string> parts;
        size_t at = 0;
        while (true) {
            const size_t end = text.find(between, at);
            parts.push_back(text.substr(at, end - at));
            if (end == std::string::npos)
                return parts;
            at = end + 1;
        }
    }
    std::vector<int> columnPlaces() const {
        std::vector<int> places;
        for (const std::string &column : split(_columns, ' '))
            places.push_back(textInteger(column));
        return places;
    }

    void drawColumns(Painter &painter, const Font &letters, const Rect &row, const std::string &text, Colour colour,
                     const TextColours &colours) const {
        const std::vector<std::string> texts = split(text, '\t');
        const std::vector<int> places = columnPlaces();
        for (size_t n = 0; n < std::min(texts.size(), places.size()); n++)
            painter.text(letters, row.left + kIndent + places[n], row.top, texts[n], colour, &colours);
    }

    std::vector<Row> _rows;
    int _selected = -1;
    int _over = -1;
    bool _isNumbered = false;
    bool _fitsText = true;
    std::string _columns = "0";
    bool _fitsParent = true;
    bool _clipsColumns = false;
};

void addListBox(Interface &interface) {
    interface.addClass<ListBox>("GuiListBoxCtrl", "GuiControl");
    const auto add = [&](std::string_view name, size_t least, size_t most,
                         const std::function<Answer(ListBox &, const Arguments &)> &run) {
        interface.addMethod<ListBox>("GuiListBoxCtrl", name, least, most, run);
    };
    const auto complain = [&interface](const char *function) {
        interface.machine().log(Machine::Tone::kWarning,
                                std::string("GuiListBoxCtrl::") + function + "- index out of range!");
    };
    add("addItem", 1, 2, [](ListBox &list, const Arguments &a) -> Answer {
        list.add(a[0]);
        return {};
    });
    add("deleteItem", 1, 1, [complain](ListBox &list, const Arguments &a) -> Answer {
        if (const int index = textInteger(a[0]); list.hasItem(index))
            list.removeItem(index);
        else
            complain("deleteItem ");
        return {};
    });
    add("clearItems", 0, 0, [](ListBox &list, const Arguments &) -> Answer {
        list.clear();
        return {};
    });
    add("getItemCount", 0, 0, [](ListBox &list, const Arguments &) -> Answer { return int32_t(list.items().size()); });
    add("getItemText", 1, 1, [complain](ListBox &list, const Arguments &a) -> Answer {
        const int index = textInteger(a[0]);
        if (list.hasItem(index))
            return list.items()[size_t(index)];
        complain("getItemText ");
        return {};
    });
    add("findItemText", 1, 2, [](ListBox &list, const Arguments &a) -> Answer {
        const auto found = std::find(list.items().begin(), list.items().end(), a[0]);
        return found == list.items().end() ? -1 : int32_t(found - list.items().begin());
    });
    add("setSelected", 1, 2, [complain](ListBox &list, const Arguments &a) -> Answer {
        const int index = textInteger(a[0]);
        if (list.hasItem(index))
            list.select(index, a.size() < 2 || textTruth(a[1]));
        else
            complain("addSelection");
        return {};
    });
    add("getSelectedItem", 0, 0, [](ListBox &list, const Arguments &) -> Answer {
        return list.selected().empty() ? -1 : int32_t(list.selected().front());
    });
    add("getSelectedItems", 0, 0, [](ListBox &list, const Arguments &) -> Answer {
        std::string all;
        for (const int index : list.selected())
            all += integerText(index) + " ";
        if (list.selected().size() == 1)
            all.pop_back();
        return all;
    });
    add("clearSelection", 0, 0, [](ListBox &list, const Arguments &) -> Answer {
        list.clearSelection();
        return {};
    });
}

void addTextList(Interface &interface) {
    interface.addClass<TextList>("GuiTextListCtrl", "GuiControl");
    const auto add = [&](std::string_view name, size_t least, size_t most,
                         const std::function<Answer(TextList &, const Arguments &)> &run) {
        interface.addMethod<TextList>("GuiTextListCtrl", name, least, most, run);
    };
    const auto rowOf = [](TextList &list, int place) {
        return place >= 0 && size_t(place) < list.rows().size() ? &list.rows()[size_t(place)] : nullptr;
    };
    add("addRow", 2, 3, [](TextList &list, const Arguments &a) -> Answer {
        list.insert({textInteger(a[0]), a[1]}, a.size() > 2 ? textInteger(a[2]) : -1);
        return list.find(textInteger(a[0]));
    });
    add("setRowById", 2, 2, [rowOf](TextList &list, const Arguments &a) -> Answer {
        if (TextList::Row *const row = rowOf(list, list.find(textInteger(a[0]))))
            row->text = a[1];
        else
            list.insert({textInteger(a[0]), a[1]}, -1);
        list.fit();
        return {};
    });
    add("removeRow", 1, 1, [](TextList &list, const Arguments &a) -> Answer {
        list.remove(textInteger(a[0]));
        return {};
    });
    add("removeRowById", 1, 1, [](TextList &list, const Arguments &a) -> Answer {
        list.remove(list.find(textInteger(a[0])));
        return {};
    });
    add("clear", 0, 0, [](TextList &list, const Arguments &) -> Answer {
        list.clear();
        return {};
    });
    add("rowCount", 0, 0, [](TextList &list, const Arguments &) -> Answer { return int32_t(list.rows().size()); });
    add("getRowId", 1, 1, [rowOf](TextList &list, const Arguments &a) -> Answer {
        const TextList::Row *const row = rowOf(list, textInteger(a[0]));
        return row ? row->id : -1;
    });
    add("getRowNumById", 1, 1,
        [](TextList &list, const Arguments &a) -> Answer { return list.find(textInteger(a[0])); });
    add("getRowText", 1, 1, [rowOf](TextList &list, const Arguments &a) -> Answer {
        const TextList::Row *const row = rowOf(list, textInteger(a[0]));
        return row ? row->text : "";
    });
    add("getRowTextById", 1, 1, [rowOf](TextList &list, const Arguments &a) -> Answer {
        const TextList::Row *const row = rowOf(list, list.find(textInteger(a[0])));
        return row ? row->text : "";
    });
    add("getSelectedId", 0, 0, [rowOf](TextList &list, const Arguments &) -> Answer {
        const TextList::Row *const row = rowOf(list, list.selectedRow());
        return row ? row->id : -1;
    });
    add("setSelectedRow", 1, 1, [](TextList &list, const Arguments &a) -> Answer {
        list.select(textInteger(a[0]));
        return {};
    });
    add("setSelectedById", 1, 1, [](TextList &list, const Arguments &a) -> Answer {
        list.select(list.find(textInteger(a[0])));
        return {};
    });
    add("clearSelection", 0, 0, [](TextList &list, const Arguments &) -> Answer {
        list.select(-1);
        return {};
    });
}

} // namespace

void addLists(Interface &interface) {
    addListBox(interface);
    addTextList(interface);
}

} // namespace reluva::tgb
