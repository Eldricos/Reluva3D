// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/help_viewer.h"

#include "common/help_translation.h"

#include "common/text.h"
#include "graphics/draw.h"
#include "graphics/font.h"

#include <algorithm>
#include <array>
#include <sstream>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace reluva {

namespace {

constexpr int kFrameW = 640;
constexpr int kFrameH = 480;
constexpr int kLeft = 24;
constexpr int kTop = 52;
constexpr int kBottom = kFrameH - 30;
constexpr int kRow = 14;
constexpr int kColumns = (kFrameW - 2 * kLeft) / font::kAdvance; // characters on a line
constexpr int kTab = 24;                                         // a table's second column
constexpr size_t kBullet = 3; // characters before a tab that are a list's bullet (or number)
// the most a picture's shown at
constexpr int kPictureWidth = kFrameW - 2 * kLeft;
constexpr int kPictureHeight = 300;
const Color kText{235, 235, 235};
const Color kLink{120, 230, 140};
const Color kChosen{255, 255, 120};
constexpr int kBrowserListTop = 102;
constexpr int kScrollLeft = 605;
constexpr int kScrollRight = 616;
constexpr int kBrowserRight = kScrollLeft - 5;
constexpr std::array<Rect, 3> kTabs{{{24, 47, 112, 69}, {118, 47, 206, 69}, {212, 47, 300, 69}}};
constexpr Rect kQueryField{24, 75, 616, 96};
constexpr Rect kPrintButton{224, 452, 340, 478};
constexpr Rect kBackButton{346, 452, 426, 478};
constexpr Rect kTopicsButton{432, 452, 517, 478};
constexpr Rect kCloseButton{523, 452, 616, 478};
constexpr int kPrintLeft = 34;
constexpr int kPrintRight = kFrameW - kPrintLeft;
constexpr int kPrintInset = 16;
constexpr int kPathColumns = (kPrintRight - kPrintLeft - 2 * kPrintInset) / font::kAdvance;
constexpr int kMaxPathRows = 16;

// The links' keys where there's no printing, in English, which is shorter.
constexpr std::string_view kLinkKeysAlone = "Tab: next link  Enter: follow";

struct HelpLabels {
    std::array<std::string_view, 3> tabs;
    std::string_view keyword;
    std::string_view search;
    std::string_view noMatches;
    std::string_view readKeys;
    std::string_view print;
    std::string_view back;
    std::string_view topics;
    std::string_view close;
    std::string_view linkKeys;
    std::string_view printSuccess;
    std::string_view printFailure;
    std::string_view printInstructions;
    std::string_view done;
};

const HelpLabels &labelsFor(std::string_view language) {
    static constexpr HelpLabels kFrench{
        .tabs = {"Sommaire", "Index", "Rechercher"},
        .keyword = "Saisissez un mot-clé",
        .search = "Rechercher dans l'aide",
        .noMatches = "Aucune rubrique trouvée",
        .readKeys = "Haut/Bas, Entrée : lire   Échap : fermer",
        .print = "Enreg. pour impr.",
        .back = "Retour",
        .topics = "Rubriques",
        .close = "Fermer",
        .linkKeys = "Tab/Entrée : lien",
        .printSuccess = "Prêt à imprimer",
        .printFailure = "Échec de l'enregistrement",
        .printInstructions = "Ouvrez le fichier HTML dans un navigateur et choisissez Imprimer.",
        .done = "Terminé",
    };
    static constexpr HelpLabels kGerman{
        .tabs = {"Inhalt", "Index", "Suchen"},
        .keyword = "Stichwort eingeben",
        .search = "Hilfetext durchsuchen",
        .noMatches = "Keine passenden Themen",
        .readKeys = "Auf/Ab, Eingabe: lesen   Esc: schließen",
        .print = "Druckdatei sichern",
        .back = "Zurück",
        .topics = "Themen",
        .close = "Schließen",
        .linkKeys = "Tab/Eingabe: Link",
        .printSuccess = "Druckdatei gespeichert",
        .printFailure = "Speichern fehlgeschlagen",
        .printInstructions = "Öffnen Sie die HTML-Datei im Browser und wählen Sie Drucken.",
        .done = "Fertig",
    };
    static constexpr HelpLabels kEnglish{
        .tabs = {"Contents", "Index", "Find"},
        .keyword = "Type a keyword",
        .search = "Search help text",
        .noMatches = "No matching topics",
        .readKeys = "Up/Down, Enter: read   Esc: close",
        .print = "Save for Print",
        .back = "Back",
        .topics = "Topics",
        .close = "Close",
        .linkKeys = "Tab/Enter: follow link",
        .printSuccess = "Saved for print",
        .printFailure = "Couldn't save for print",
        .printInstructions = "Open this HTML file in a browser and choose Print.",
        .done = "Done",
    };
    if (language == "fr")
        return kFrench;
    if (language == "de")
        return kGerman;
    return kEnglish;
}

void fill(Surface &o, int x, int y, int w, int h, Color c, uint8_t alpha) {
    for (int yy = std::max(0, y); yy < std::min(o.h, y + h); ++yy)
        for (int xx = std::max(0, x); xx < std::min(o.w, x + w); ++xx) {
            uint8_t *p = o.row(yy) + xx * 4;
            p[0] = c.r, p[1] = c.g, p[2] = c.b, p[3] = alpha;
        }
}

// The size a picture is shown at: as it is, or smaller to fit.
void shownSize(const winhelp::Picture &p, int widthLimit, int &w, int &h) {
    const float scale = std::min(
        {1.0f, float(widthLimit) / float(std::max(1, p.width)), float(kPictureHeight) / float(std::max(1, p.height))});
    w = std::max(1, int(float(p.width) * scale));
    h = std::max(1, int(float(p.height) * scale));
}

void button(Surface &surface, Rect bounds, std::string_view label) {
    fill(surface, bounds.left, bounds.top, bounds.width(), bounds.height(), {44, 49, 103}, 255);
    const int width = int(font::length(label)) * font::kAdvance;
    font::drawText(surface, bounds.left + (bounds.width() - width) / 2, bounds.top + 9, label, kText);
}

Rect printDone(Rect dialog) {
    return {275, dialog.bottom - 40, 365, dialog.bottom - 14};
}

Rect printDialog(size_t rows) {
    const int height = 132 + int(std::max(size_t(1), rows)) * kRow;
    const int top = (kFrameH - height) / 2;
    return {kPrintLeft, top, kPrintRight, top + height};
}

std::vector<std::string> printPathLines(const std::filesystem::path &path) {
    const auto utf8 = path.u8string();
    std::string_view remaining(reinterpret_cast<const char *>(utf8.data()), utf8.size());
    std::vector<std::string> lines;
    while (!remaining.empty() && lines.size() < kMaxPathRows) {
        size_t end = 0;
        for (int n = 0; n < kPathColumns && end < remaining.size(); ++n)
            text::nextUtf8(remaining, end);
        if (end < remaining.size()) {
            const size_t separator = remaining.substr(0, end).find_last_of("/\\");
            if (separator != std::string_view::npos && separator != 0)
                end = separator + 1;
        }
        lines.emplace_back(remaining.substr(0, end));
        remaining.remove_prefix(end);
    }
    if (!remaining.empty())
        lines.emplace_back("...");
    return lines;
}

} // namespace

std::vector<std::string_view> HelpViewer::ownText() {
    const HelpLabels &labels = labelsFor("en");
    std::vector<std::string_view> out(labels.tabs.begin(), labels.tabs.end());
    for (const std::string_view line : {labels.keyword, labels.search, labels.noMatches, labels.readKeys, labels.print,
                                        labels.back, labels.topics, labels.close, labels.linkKeys, labels.printSuccess,
                                        labels.printFailure, labels.printInstructions, labels.done, kLinkKeysAlone})
        out.push_back(line);
    return out;
}

std::string HelpViewer::say(std::string_view english) const {
    return _say ? _say(english) : std::string(english);
}

Error HelpViewer::load(std::vector<uint8_t> file, std::string title, bool useTextTitles) {
    _browser = false;
    _language = "en";
    return loadFile(std::move(file), std::move(title), useTextTitles, {});
}

Error HelpViewer::loadBrowser(std::vector<uint8_t> file, std::string title, std::string_view contents,
                              std::string_view language) {
    _browser = true;
    _language = language == "fr" ? "fr" : language == "de" ? "de" : "en";
    return loadFile(std::move(file), std::move(title), true, contents);
}

Error HelpViewer::loadFile(std::vector<uint8_t> file, std::string title, bool useTextTitles,
                           std::string_view contents) {
    _open = false;
    _list.clear();
    _pictures.clear();
    _file = std::move(file);
    _title = std::move(title);
    _navigation = {};
    _printPage = {};
    _printResult.reset();
    _scrollDrag = -1;
    _expanded.clear();
    _searchable.clear();
    if (Error err = winhelp::readHelp(_file, _topics, _browser ? &_navigation : nullptr, contents))
        return err;
    translateHelp(_topics, _navigation, _words);
    for (size_t i = 0; i < _topics.size(); ++i) {
        auto &topic = _topics[i];
        if (_editTitle)
            topic.title = _editTitle(topic.title);
        const std::string body = winhelp::plainText(topic.text);
        if (useTextTitles && topic.title.empty())
            topic.title = text::trim(body.substr(0, body.find('\n')));
        if (!topic.title.empty() && !body.empty())
            _list.push_back(int(i));
        if (_browser) {
            std::string searchable = text::toLowerLettersUtf8(topic.title + "\n" + body);
            std::replace_if(searchable.begin(), searchable.end(), [](char c) { return c == '\n' || c == '\t'; }, ' ');
            _searchable.push_back(std::move(searchable));
        }
    }
    _expanded.resize(_navigation.contents.size());
    _row = _top = 0;
    return loaded() ? Error::success() : Error::fail("no readable help topics");
}

void HelpViewer::openContents() {
    open();
    if (_open && _navigation.contentsTopic >= 0) {
        openTopic(_navigation.contentsTopic, false);
        _openedAtTopic = _reading >= 0;
    }
}

void HelpViewer::openContext(uint32_t number) {
    openContents();
    const auto topic = _navigation.contexts.find(number);
    if (_open && topic != _navigation.contexts.end()) {
        openTopic(topic->second, false);
        _openedAtTopic = _reading >= 0;
    }
}

void HelpViewer::showList() {
    _reading = -1;
    _openedAtTopic = false;
    _back.clear();
}

void HelpViewer::open() {
    _open = loaded();
    _openedAtTopic = false;
    _padHeld = 0;
    _padIgnored.reset();
    _reading = -1;
    _back.clear();
    _printResult.reset();
    _scrollDrag = -1;
    if (_browser)
        setTab(Tab::kContents);
}

bool HelpViewer::wantsTextInput() const {
    return _open && _browser && _reading < 0 && _tab != Tab::kContents;
}

int HelpViewer::listTop() const {
    return _browser && _reading < 0 ? kBrowserListTop : kTop;
}

int HelpViewer::visibleRows() const {
    return (kBottom - listTop()) / kRow;
}

int HelpViewer::listSize() const {
    return int(_browser ? _browserRows.size() : _list.size());
}

void HelpViewer::setTab(Tab tab) {
    _tab = tab;
    showList();
    _query.clear();
    _querySelected = false;
    _row = _top = 0;
    rebuildBrowser();
}

void HelpViewer::rebuildBrowser() {
    _browserRows.clear();
    const std::string query = text::toLowerLettersUtf8(text::trim(_query));
    if (_tab == Tab::kContents && !_navigation.contents.empty()) {
        int collapsedDepth = 0;
        for (size_t i = 0; i < _navigation.contents.size(); ++i) {
            const auto &entry = _navigation.contents[i];
            if (collapsedDepth && entry.depth > collapsedDepth)
                continue;
            collapsedDepth = 0;
            const bool group = entry.topic < 0;
            _browserRows.push_back({entry.label, entry.topic, entry.depth - 1, group ? int(i) : -1});
            if (group && !_expanded[i])
                collapsedDepth = entry.depth;
        }
    } else if (_tab == Tab::kIndex && !_navigation.keywords.empty()) {
        for (const auto &keyword : _navigation.keywords) {
            if (!text::toLowerLettersUtf8(keyword.label).starts_with(query))
                continue;
            for (const int topic : keyword.topics) {
                if (size_t(topic) >= _topics.size())
                    continue;
                auto label = keyword.label;
                if (keyword.topics.size() > 1)
                    label += " - " + _topics[size_t(topic)].title;
                _browserRows.push_back({std::move(label), topic});
            }
        }
    } else {
        std::vector<std::string> terms;
        std::istringstream words(query);
        for (std::string word; words >> word;)
            terms.push_back(word);
        if (_tab == Tab::kFind && terms.empty())
            return;
        for (const int topic : _list) {
            const auto &title = _topics[size_t(topic)].title;
            const auto matches = [&] {
                const auto &body = _searchable[size_t(topic)];
                return std::all_of(terms.begin(), terms.end(),
                                   [&](const auto &term) { return body.find(term) != std::string::npos; });
            };
            if (_tab == Tab::kContents || (_tab == Tab::kFind && matches()) ||
                (_tab == Tab::kIndex && text::toLowerLettersUtf8(title).starts_with(query)))
                _browserRows.push_back({title, topic});
        }
        if (_tab == Tab::kIndex)
            std::stable_sort(_browserRows.begin(), _browserRows.end(), [](const auto &a, const auto &b) {
                return text::toLowerLettersUtf8(a.label) < text::toLowerLettersUtf8(b.label);
            });
    }
}

void HelpViewer::activateRow() {
    if (_row >= listSize())
        return;
    _back.clear();
    if (!_browser) {
        openTopic(_list[size_t(_row)], false);
        return;
    }
    const auto &row = _browserRows[size_t(_row)];
    if (row.group >= 0) {
        _expanded[size_t(row.group)] = !_expanded[size_t(row.group)];
        rebuildBrowser();
    } else {
        openTopic(row.topic, false);
    }
}

void HelpViewer::moveInContents(bool right) {
    if (_row >= listSize())
        return;
    const auto &row = _browserRows[size_t(_row)];
    const int group = row.group;
    if (right) {
        if (group >= 0 && _expanded[size_t(group)]) {
            if (_row + 1 < listSize() && _browserRows[size_t(_row + 1)].depth > row.depth)
                scroll(1);
        } else {
            activateRow();
        }
    } else if (group >= 0 && _expanded[size_t(group)]) {
        activateRow();
    } else {
        for (int parent = _row - 1; parent >= 0; --parent) {
            const auto &candidate = _browserRows[size_t(parent)];
            if (candidate.group >= 0 && candidate.depth < row.depth) {
                scroll(parent - _row);
                break;
            }
        }
    }
}

const winhelp::Picture *HelpViewer::picture(int number) const {
    auto it = _pictures.find(number);
    if (it == _pictures.end()) {
        winhelp::Picture p;
        if (winhelp::readPicture(_file, number, p, _drawMetafile))
            p = winhelp::Picture{}; // not read: nothing shown
        it = _pictures.emplace(number, std::move(p)).first;
    }
    return it->second.width > 0 ? &it->second : nullptr;
}

int HelpViewer::pictureLines(const winhelp::Picture &p) const {
    int w = 0;
    int h = 0;
    shownSize(p, _browser ? kBrowserRight - kLeft : kPictureWidth, w, h);
    return (h + kRow - 1) / kRow + 1;
}

void HelpViewer::printPage() {
    if (_reading >= 0 && _printPage) {
        _scrollDrag = -1;
        _printResult = _printPage(_reading, _topics[size_t(_reading)], _file);
    }
}

void HelpViewer::drawPrintResult(Surface &surface) const {
    const auto &labels = labelsFor(_language);
    const auto &result = *_printResult;
    const auto lines = printPathLines(result.path);
    const Rect dialog = printDialog(lines.size());
    const auto done = printDone(dialog);
    const int x = dialog.left + kPrintInset;
    const int top = dialog.top;
    fill(surface, dialog.left, top, dialog.width(), dialog.height(), {30, 30, 90}, 255);
    font::drawText(surface, x, top + 17, say(result.error ? labels.printFailure : labels.printSuccess), kChosen, 2);
    font::drawText(surface, x, top + 48, result.error ? result.error.message : say(labels.printInstructions), kText);
    int y = top + 78;
    for (const auto &line : lines) {
        font::drawText(surface, x, y, line, kText);
        y += kRow;
    }
    button(surface, done, say(labels.done));
}

void HelpViewer::openTopic(int index, bool remember) {
    if (index < 0 || index >= int(_topics.size()))
        return;
    if (remember && _reading >= 0)
        _back.push_back({_reading, _line, _link});
    _printResult.reset();
    _scrollDrag = -1;
    _reading = index;
    layOut();
    _line = 0;
    _link = _links.empty() ? -1 : 0;
}

void HelpViewer::layOut() {
    // The topic's text in lines of at most the available width, broken
    // between words, each character with its link; a tab moves on to the
    // next column (a table's second goes on under it); a picture on lines
    // of its own.
    _lines.clear();
    _links.clear();
    const size_t columns = _browser ? (kBrowserRight - kLeft) / font::kAdvance : kColumns;
    const std::string &text = _topics[size_t(_reading)].text;
    size_t at = 0;
    int link = -1; // a link's picture is on a line after its mark
    while (at <= text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos)
            end = text.size();
        Line para;
        bool onlyMarks = false;
        size_t firstStop = 0;
        for (size_t i = at; i < end; ++i) {
            const char c = text[i];
            if (c == winhelp::kPictureMark) {
                const size_t close = text.find(c, i + 1);
                const int number = std::atoi(text.c_str() + i + 1);
                i = close == std::string::npos ? end : close;
                if (const winhelp::Picture *p = picture(number)) {
                    Line l;
                    l.picture = number;
                    l.pictureLink = link;
                    _lines.push_back(l);
                    for (int k = 1; k < pictureLines(*p); ++k)
                        _lines.emplace_back();
                }
            } else if (c == winhelp::kLinkMark) {
                const size_t close = text.find(c, i + 1);
                _links.push_back(std::atoi(text.c_str() + i + 1));
                link = int(_links.size()) - 1;
                onlyMarks = true;
                i = close == std::string::npos ? end : close;
            } else if (c == winhelp::kLinkEnd) {
                link = -1;
                onlyMarks = true;
            } else if (c == '\t') {
                // After a list's bullet, a little way on; else to the
                // second column.
                const size_t column = font::length(para.text);
                const size_t stop = column <= kBullet ? kBullet + 1 : size_t(kTab);
                const size_t n = column < stop ? stop - column : 2;
                if (firstStop == 0)
                    firstStop = column + n;
                para.text.append(n, ' ');
                para.link.insert(para.link.end(), n, -1);
            } else {
                para.text += c;
                para.link.push_back(link);
            }
        }
        const size_t indent = std::min(firstStop, size_t(kTab));
        if (para.text.empty() && !onlyMarks && (_lines.empty() || _lines.back().picture < 0))
            _lines.emplace_back();
        while (!para.text.empty()) {
            const size_t limit = text::utf8PrefixBytes(para.text, columns);
            if (limit == para.text.size()) {
                _lines.push_back(para);
                break;
            }
            size_t cut = para.text.rfind(' ', limit);
            if (cut == std::string::npos || cut <= indent)
                cut = limit;
            Line l;
            l.text = para.text.substr(0, cut);
            l.link.assign(para.link.begin(), para.link.begin() + std::ptrdiff_t(cut));
            _lines.push_back(l);
            const size_t from = para.text[cut] == ' ' ? cut + 1 : cut;
            para.text = std::string(indent, ' ') + para.text.substr(from);
            para.link.erase(para.link.begin(), para.link.begin() + std::ptrdiff_t(from));
            para.link.insert(para.link.begin(), indent, -1);
        }
        at = end + 1;
    }
}

void HelpViewer::scroll(int lines) {
    if (_reading >= 0) {
        _line = std::clamp(_line + lines, 0, std::max(0, int(_lines.size()) - visibleRows()));
        return;
    }
    _row = std::clamp(_row + lines, 0, std::max(0, listSize() - 1));
    if (_row < _top)
        _top = _row;
    if (_row >= _top + visibleRows())
        _top = _row - visibleRows() + 1;
}

int HelpViewer::scrollRange() const {
    const int count = _reading >= 0 ? int(_lines.size()) : listSize();
    return std::max(0, count - visibleRows());
}

void HelpViewer::setScrollOffset(int offset) {
    offset = std::clamp(offset, 0, scrollRange());
    if (_reading >= 0) {
        _line = offset;
    } else {
        _top = offset;
        _row = std::clamp(_row, _top, _top + visibleRows() - 1);
    }
}

Rect HelpViewer::scrollThumb() const {
    const int rows = visibleRows();
    const int range = scrollRange();
    const int track = rows * kRow;
    const int height = std::max(kRow, track * rows / (rows + range));
    const int offset = _reading >= 0 ? _line : _top;
    const int top = listTop() + (range ? (track - height) * offset / range : 0);
    return {kScrollLeft, top, kScrollRight, top + height};
}

bool HelpViewer::handleScrollbar(const Event &ev) {
    if (!_browser)
        return false;
    if ((ev.type == EventType::kMouseUp && ev.button == MouseButton::kLeft) || ev.type == EventType::kFocusLost) {
        const bool wasDragging = _scrollDrag >= 0;
        _scrollDrag = -1;
        return wasDragging;
    }
    const int range = scrollRange();
    if (!range)
        return false;
    const Rect thumb = scrollThumb();
    const Rect track{kScrollLeft, listTop(), kScrollRight, listTop() + visibleRows() * kRow};
    if (ev.type == EventType::kMouseMove && _scrollDrag >= 0) {
        const int travel = track.height() - thumb.height();
        const int position = std::clamp(ev.mouseY - _scrollDrag - track.top, 0, travel);
        setScrollOffset(int((int64_t(position) * range + travel / 2) / travel));
        return true;
    }
    if (ev.type != EventType::kMouseDown || ev.button != MouseButton::kLeft || !track.contains(ev.mouseX, ev.mouseY))
        return false;
    if (thumb.contains(ev.mouseX, ev.mouseY)) {
        _scrollDrag = ev.mouseY - thumb.top;
    } else {
        const int offset = _reading >= 0 ? _line : _top;
        setScrollOffset(offset + (ev.mouseY < thumb.top ? -1 : 1) * (visibleRows() - 1));
    }
    return true;
}

void HelpViewer::showLink(int link) {
    for (int i = 0; i < int(_lines.size()); ++i)
        if (_lines[size_t(i)].pictureLink == link ||
            std::find(_lines[size_t(i)].link.begin(), _lines[size_t(i)].link.end(), link) !=
                _lines[size_t(i)].link.end()) {
            if (i < _line || i >= _line + visibleRows())
                _line = std::clamp(i - visibleRows() / 3, 0, std::max(0, int(_lines.size()) - visibleRows()));
            return;
        }
}

int HelpViewer::pictureLinkAt(int x, int y) const {
    const int row = _line + (y - kTop) / kRow;
    for (int i = std::min(row, int(_lines.size()) - 1); i >= 0 && _lines[size_t(i)].text.empty(); --i) {
        const Line &l = _lines[size_t(i)];
        const winhelp::Picture *p = l.picture >= 0 ? picture(l.picture) : nullptr;
        if (!p)
            continue;
        int w = 0;
        int h = 0;
        shownSize(*p, _browser ? kBrowserRight - kLeft : kPictureWidth, w, h);
        return x < kLeft + w && y < kTop + (i - _line) * kRow + h ? l.pictureLink : -1;
    }
    return -1;
}

void HelpViewer::follow(int link) {
    if (link >= 0 && link < int(_links.size()))
        openTopic(_links[size_t(link)]);
}

void HelpViewer::handle(const Event &ev) {
    if (!_open)
        return;
    if (_printResult) {
        if ((ev.type == EventType::kKeyDown &&
             (ev.key == key::kEscape || ev.key == key::kReturn || ev.key == key::kKpEnter)) ||
            (ev.type == EventType::kMouseUp && ev.button == MouseButton::kLeft &&
             printDone(printDialog(printPathLines(_printResult->path).size())).contains(ev.mouseX, ev.mouseY)))
            _printResult.reset();
        return;
    }
    if (handleScrollbar(ev))
        return;
    const int page = visibleRows() - 1;
    auto back = [&] {
        if (!_back.empty()) {
            const auto page = _back.back();
            _back.pop_back();
            openTopic(page.topic, false);
            _line = page.line;
            _link = page.link;
        } else {
            showList();
        }
    };
    if (_browser && ev.type == EventType::kKeyDown && (ev.mods & keymod::kCtrl)) {
        if (ev.key == 'f')
            setTab(Tab::kFind);
        else if (ev.key == 'i')
            setTab(Tab::kIndex);
        else if (ev.key == 'p')
            printPage();
        else if (ev.key == 'a' && wantsTextInput())
            _querySelected = true;
        else if (ev.key == key::kTab) {
            const size_t offset = (ev.mods & keymod::kShift) ? kTabs.size() - 1 : 1;
            setTab(static_cast<Tab>((size_t(_tab) + offset) % kTabs.size()));
        }
        return;
    }
    if (wantsTextInput() &&
        (ev.type == EventType::kTextInput ||
         (ev.type == EventType::kKeyDown && (ev.key == key::kBackspace || ev.key == key::kDelete)))) {
        if (_querySelected) {
            _query.clear();
            _querySelected = false;
        } else if (ev.type == EventType::kKeyDown && ev.key == key::kBackspace && !_query.empty()) {
            _query.resize(text::utf8PrefixBytes(_query, font::length(_query) - 1));
        }
        if (ev.type == EventType::kTextInput) {
            const std::string_view input(ev.text);
            size_t length = font::length(_query);
            for (size_t i = 0; i < input.size() && length < 90;) {
                const size_t start = i;
                const uint32_t cp = text::nextUtf8(input, i);
                if (cp >= 32 && (cp < 127 || cp >= 160) && cp != 0xfffd) {
                    _query += input.substr(start, i - start);
                    ++length;
                }
            }
        }
        _row = _top = 0;
        rebuildBrowser();
        return;
    }
    if (ev.type == EventType::kMouseWheel) {
        if (_browser)
            setScrollOffset((_reading >= 0 ? _line : _top) - ev.wheelY * 3);
        else
            scroll(-ev.wheelY * 3);
        return;
    }
    if (ev.type == EventType::kMouseUp && ev.button == MouseButton::kLeft) {
        if (kCloseButton.contains(ev.mouseX, ev.mouseY))
            _open = false;
        else if (_reading >= 0 && kPrintButton.contains(ev.mouseX, ev.mouseY))
            printPage();
        else if (_reading >= 0 && kTopicsButton.contains(ev.mouseX, ev.mouseY)) {
            showList();
        } else if (_reading >= 0 && kBackButton.contains(ev.mouseX, ev.mouseY)) {
            back();
        } else if (_browser && _reading < 0) {
            for (size_t i = 0; i < kTabs.size(); ++i)
                if (kTabs[i].contains(ev.mouseX, ev.mouseY))
                    setTab(static_cast<Tab>(i));
        }
        return;
    }
    if (ev.type == EventType::kMouseDown) {
        if (ev.button == MouseButton::kRight) {
            if (_reading >= 0)
                back();
            else
                _open = false;
        } else if (ev.button == MouseButton::kLeft && ev.mouseX >= kLeft &&
                   ev.mouseX < (_browser ? kBrowserRight : kFrameW - kLeft) && ev.mouseY >= listTop() &&
                   ev.mouseY < listTop() + visibleRows() * kRow) {
            const int row = (ev.mouseY - listTop()) / kRow;
            if (_reading < 0) {
                const int at = _top + row;
                if (at < listSize()) {
                    _row = at;
                    activateRow();
                }
            } else if (_line + row < int(_lines.size())) {
                // A link's picture clicked, or its words.
                if (const int link = pictureLinkAt(ev.mouseX, ev.mouseY); link >= 0) {
                    follow(link);
                    return;
                }
                const Line &l = _lines[size_t(_line + row)];
                const size_t column = size_t((ev.mouseX - kLeft) / font::kAdvance);
                const size_t offset = text::utf8PrefixBytes(l.text, column);
                if (offset < l.link.size() && l.link[offset] >= 0)
                    follow(l.link[offset]);
            }
        }
        return;
    }
    if (ev.type != EventType::kKeyDown)
        return;
    switch (ev.key) {
    case key::kUp:
        scroll(-1);
        break;
    case key::kDown:
        scroll(1);
        break;
    case key::kPageUp:
        scroll(-page);
        break;
    case key::kPageDown:
        scroll(page);
        break;
    case key::kSpace:
        if (!wantsTextInput())
            scroll(page);
        break;
    case key::kHome:
        scroll(-100000);
        break;
    case key::kEnd:
        scroll(100000);
        break;
    case key::kTab: // the next link (Shift: the one before)
        if (_reading >= 0 && !_links.empty()) {
            const int n = int(_links.size());
            _link = ((_link < 0 ? 0 : _link) + ((ev.mods & keymod::kShift) ? n - 1 : 1)) % n;
            showLink(_link);
        }
        break;
    case key::kReturn:
    case key::kKpEnter:
        if (_reading < 0) {
            activateRow();
        } else {
            follow(_link);
        }
        break;
    case key::kRight:
        if (_reading < 0) {
            if (_browser && _tab == Tab::kContents)
                moveInContents(true);
            else
                activateRow();
        }
        break;
    case key::kEscape:
        if (_reading >= 0 && !_openedAtTopic)
            showList();
        else
            _open = false;
        break;
    case key::kBackspace:
    case key::kLeft:
        if (_reading >= 0)
            back();
        else if (ev.key == key::kLeft && _browser && _tab == Tab::kContents)
            moveInContents(false);
        break;
    default:
        break;
    }
}

bool HelpViewer::controller(const GamepadState *pad, uint64_t now) {
    if (!_open)
        return false;
    if (!pad || !pad->inputReady) {
        _padHeld = 0;
        return false;
    }
    constexpr float kPushed = 0.5f;
    constexpr uint64_t kRepeatAfterMs = 400;
    constexpr uint64_t kRepeatEveryMs = 60;
    constexpr uint32_t kRepeating = 1u << kPadUp | 1u << kPadDown | 1u << kPadLeftShoulder | 1u << kPadRightShoulder;
    uint32_t down = pad->buttons;
    down |= pad->axes[0] < -kPushed ? 1u << kPadLeft : pad->axes[0] > kPushed ? 1u << kPadRight : 0;
    down |= pad->axes[1] < -kPushed ? 1u << kPadUp : pad->axes[1] > kPushed ? 1u << kPadDown : 0;
    _padIgnored = _padIgnored.value_or(down) & down;
    down &= ~*_padIgnored;
    const uint32_t before = std::exchange(_padHeld, down);
    uint32_t pressed = down & ~before;
    if (pressed)
        _padRepeatAt = now + kRepeatAfterMs;
    else if (now >= _padRepeatAt && (down & kRepeating)) {
        pressed = down & kRepeating;
        _padRepeatAt = now + kRepeatEveryMs;
    }
    const uint32_t gone = before & ~down;
    for (int i = 0; i < kPadButtons && _open; ++i) {
        if (pressed >> i & 1)
            press(GamepadButton(i));
        if (gone >> i & 1)
            let(GamepadButton(i));
    }
    return pressed || gone;
}

void HelpViewer::press(GamepadButton button) {
    const auto key = [this](uint32_t k, uint16_t mods = 0) {
        handle({.type = EventType::kKeyDown, .key = k, .mods = mods});
    };
    switch (button) {
    case kPadUp:
        key(key::kUp);
        break;
    case kPadDown:
        key(key::kDown);
        break;
    case kPadLeftShoulder:
        key(key::kPageUp);
        break;
    case kPadRightShoulder:
        key(key::kPageDown);
        break;
    case kPadLeft: // a page's links, or the tabs
        key(key::kTab, uint16_t(keymod::kShift | (_reading < 0 ? keymod::kCtrl : 0)));
        break;
    case kPadRight:
        key(key::kTab, uint16_t(_reading < 0 ? keymod::kCtrl : 0));
        break;
    case kPadSouth:
        key(key::kReturn);
        break;
    case kPadNorth:
        if (_reading >= 0 && !_printResult)
            showList();
        break;
    default:
        break;
    }
}

// What may close it waits until it's let go, so the game doesn't see it down.
void HelpViewer::let(GamepadButton button) {
    if (button == kPadStart)
        _open = false;
    else if (button == kPadEast)
        handle({.type = EventType::kKeyDown,
                .key = _reading >= 0 && !_back.empty() && !_printResult ? key::kBackspace : key::kEscape});
}

void HelpViewer::draw(Surface &o) const {
    if (!_open)
        return;
    const auto &labels = labelsFor(_language);
    fill(o, 0, 0, kFrameW, kFrameH, {10, 12, 40}, 235);
    fill(o, 0, 0, kFrameW, 40, {30, 30, 90}, 255);
    std::string_view heading = _reading >= 0 ? _topics[size_t(_reading)].title : _title;
    heading = heading.substr(0, text::utf8PrefixBytes(heading, kColumns / 2));
    font::drawText(o, kLeft, 12, heading, {255, 230, 140}, 2);
    if (_reading >= 0) {
        if (_printPage)
            button(o, kPrintButton, say(labels.print));
        button(o, kBackButton, say(labels.back));
        button(o, kTopicsButton, say(labels.topics));
    }
    button(o, kCloseButton, say(labels.close));
    const int rows = visibleRows();
    if (_browser && scrollRange()) {
        const auto thumb = scrollThumb();
        fill(o, kScrollLeft, listTop(), kScrollRight - kScrollLeft, rows * kRow, {44, 49, 103}, 255);
        fill(o, thumb.left + 1, thumb.top, thumb.width() - 2, thumb.height(), {112, 125, 204}, 255);
    }
    if (_reading < 0) {
        if (_browser) {
            for (size_t i = 0; i < kTabs.size(); ++i) {
                const auto &bounds = kTabs[i];
                const bool selected = size_t(_tab) == i;
                fill(o, bounds.left, bounds.top, bounds.width(), bounds.height(),
                     selected ? Color{60, 60, 140} : Color{44, 49, 103}, 255);
                font::drawText(o, bounds.left + 9, bounds.top + 6, say(labels.tabs[i]), selected ? kChosen : kText);
            }
            if (wantsTextInput()) {
                fill(o, kQueryField.left, kQueryField.top, kQueryField.width(), kQueryField.height(), {44, 49, 103},
                     255);
                if (_querySelected && !_query.empty())
                    fill(o, kQueryField.left + 4, kQueryField.top + 4, int(font::length(_query)) * font::kAdvance + 2,
                         kRow, {60, 60, 140}, 255);
                const std::string prompt = say(_tab == Tab::kIndex ? labels.keyword : labels.search);
                font::drawText(o, kQueryField.left + 5, kQueryField.top + 6, _query.empty() ? prompt : _query,
                               _query.empty() ? Color{150, 200, 255} : kText);
                if (_browserRows.empty() && !_query.empty())
                    font::drawText(o, kLeft, kBrowserListTop, say(labels.noMatches), kText);
            }
        }
        for (int i = 0; i < rows && _top + i < listSize(); ++i) {
            const int t = _top + i;
            const bool chosen = t == _row;
            const int y = listTop() + i * kRow;
            if (chosen)
                fill(o, kLeft - 4, y - 2, (_browser ? kBrowserRight : kFrameW - kLeft + 4) - (kLeft - 4), kRow,
                     {60, 60, 140}, 255);
            const auto ink = chosen ? kChosen : Color{210, 210, 255};
            if (!_browser) {
                font::drawText(o, kLeft, y, _topics[size_t(_list[size_t(t)])].title, ink);
                continue;
            }
            const auto &row = _browserRows[size_t(t)];
            const int indent = row.depth * 16;
            if (row.group >= 0)
                font::drawText(o, kLeft + indent, y, _expanded[size_t(row.group)] ? "-" : "+", ink);
            const size_t columns = size_t(std::max(0, (kBrowserRight - kLeft - indent - 14) / font::kAdvance));
            const std::string_view label(row.label);
            font::drawText(o, kLeft + indent + 14, y, label.substr(0, text::utf8PrefixBytes(label, columns)), ink);
        }
        font::drawText(o, kLeft, kFrameH - 20, say(labels.readKeys), {150, 200, 255});
        return;
    }
    // Pictures first (one starting above the top shows its lower part),
    // clipped to the page; then the words, links coloured.
    for (int i = std::max(0, _line - kPictureHeight / kRow - 1); i < _line + rows && i < int(_lines.size()); ++i) {
        const Line &l = _lines[size_t(i)];
        const winhelp::Picture *p = l.picture >= 0 ? picture(l.picture) : nullptr;
        if (!p)
            continue;
        int w = 0;
        int h = 0;
        shownSize(*p, _browser ? kBrowserRight - kLeft : kPictureWidth, w, h);
        const int y0 = kTop + (i - _line) * kRow;
        const int x0 = kLeft;
        for (int y = std::max(0, kTop - y0); y < h && y0 + y < kBottom; ++y) {
            uint8_t *to = o.row(y0 + y) + x0 * 4;
            const int sy = y * p->height / h;
            for (int x = 0; x < w && x0 + x < o.w; ++x, to += 4) {
                const uint8_t *from = p->rgba.data() + (size_t(sy) * size_t(p->width) + size_t(x * p->width / w)) * 4;
                to[0] = from[0], to[1] = from[1], to[2] = from[2], to[3] = 255;
            }
        }
        if (l.pictureLink >= 0) { // framed, where words would be underlined
            const Color c = l.pictureLink == _link ? kChosen : kLink;
            const int top = std::max(kTop, y0 - 1);
            const int bottom = std::min(kBottom, y0 + h + 1);
            fill(o, x0 - 1, y0 - 1, w + 2, y0 - 1 == top ? 1 : 0, c, 255);
            fill(o, x0 - 1, bottom - 1, w + 2, bottom == y0 + h + 1 ? 1 : 0, c, 255);
            fill(o, x0 - 1, top, 1, bottom - top, c, 255);
            fill(o, x0 + w, top, 1, bottom - top, c, 255);
        }
    }
    for (int i = 0; i < rows && _line + i < int(_lines.size()); ++i) {
        const Line &l = _lines[size_t(_line + i)];
        const int y = kTop + i * kRow;
        // Runs of the same link (or none) drawn together.
        int x = kLeft;
        for (size_t a = 0; a < l.text.size();) {
            size_t b = a;
            while (b < l.text.size() && l.link[b] == l.link[a])
                ++b;
            const int link = l.link[a];
            const Color c = link < 0 ? kText : link == _link ? kChosen : kLink;
            const int next = font::drawText(o, x, y, std::string_view(l.text).substr(a, b - a), c);
            if (link >= 0) // underlined
                fill(o, x, y + font::kLineHeight - 1, next - x, 1, c, 255);
            x = next;
            a = b;
        }
    }
    char where[64];
    std::snprintf(where, sizeof where, "%d/%zu", std::min(_line + rows, int(_lines.size())), _lines.size());
    font::drawText(o, kLeft, kFrameH - 20, where, {150, 150, 200});
    if (!_links.empty())
        font::drawText(o, kLeft + (_printPage ? 65 : 80), kFrameH - 20,
                       say(_printPage || _language != "en" ? labels.linkKeys : kLinkKeysAlone), {150, 200, 255});
    if (_printResult)
        drawPrintResult(o);
}

} // namespace reluva
