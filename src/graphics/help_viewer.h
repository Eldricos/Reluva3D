// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/types.h"
#include "common/winhelp.h"

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva {

struct Rect;

/** The help's pages over the menus: the list of topics, or a topic. */
class HelpViewer {
public:
    /** Reads help data. When requested, use the first line to label topics with empty title records. */
    Error load(std::vector<uint8_t> file, std::string title, bool useTextTitles = false);
    /** Reads help with Contents, Index and Find. Browser controls use the given language code. */
    Error loadBrowser(std::vector<uint8_t> file, std::string title, std::string_view contents,
                      std::string_view language = "en");
    /** The destination of a printable topic and any error writing it. */
    struct PrintResult {
        std::filesystem::path path;
        Error error;
    };
    /** Supplies printable output for this browser using the topic and its source file. */
    using PrintPage = std::function<PrintResult(int, const winhelp::Topic &, const std::vector<uint8_t> &)>;
    /** Sets the action for Save for Print and Ctrl+P. */
    void setPrintPage(PrintPage action) { _printPage = std::move(action); }
    /** Sets what draws the help's metafiles (image::drawHelpMetafile); without it, only their whole bitmaps show. */
    void setDrawMetafile(winhelp::DrawMetafile draw) { _drawMetafile = std::move(draw); }
    /** Sets a translation's words for the help (common/help_translation.h): by key, as reluva-help.txt gives them. Before loading. */
    void setWords(std::map<std::string, std::string, std::less<>> words) { _words = std::move(words); }
    /** Sets what gives the viewer's own words (ownText()) as a translation has them; without it, as they are. */
    void setSay(std::function<std::string(std::string_view)> say) { _say = std::move(say); }
    /** The viewer's own words in English, for a translation's table. */
    static std::vector<std::string_view> ownText();
    /** Sets what gives a title as it's to be shown, for a file whose own have more in them. Before loading. */
    void setEditTitle(std::function<std::string(const std::string &)> edit) { _editTitle = std::move(edit); }
    /** Whether the desktop should send text input to the search field. */
    bool wantsTextInput() const;
    /** Whether load() found topics to list. */
    bool loaded() const { return !_list.empty(); }

    /** Opens it at the list of topics, and whether it's open. */
    ///@{
    void open();
    bool isOpen() const { return _open; }
    ///@}
    /**
     * Opens it at a topic, which Esc then closes: the file's own contents, or
     * the one a program gives a number for (HELP_CONTEXT); the contents if
     * there's none, and the list if there's neither. Only after loadBrowser().
     */
    ///@{
    void openContents();
    void openContext(uint32_t number);
    ///@}
    /** Takes the keys and clicks while open. */
    void handle(const Event &ev);
    /**
     * Takes a controller's state while open, once a tick; null for none. The
     * D-pad or left stick scrolls and chooses links or tabs, the south button
     * reads, east goes back and closes, north lists the topics, Start closes
     * and the shoulders turn pages. Whether anything changed.
     */
    bool controller(const GamepadState *pad, uint64_t now);
    /** Draws it over a 640 x 480 overlay. */
    void draw(Surface &overlay) const;

    /**
     * For tests: the topic being read (-1: the list), its links (each the
     * topic it goes to), the one chosen.
     */
    ///@{
    int reading() const { return _reading; }
    const std::vector<int> &links() const { return _links; }
    int chosenLink() const { return _link; }
    ///@}

private:
    // A line of the topic as it's laid out: its UTF-8 bytes, each one's link
    // (an index into _links, or -1); or a picture's rows.
    struct Line {
        std::string text;
        std::vector<int> link;
        int picture = -1;     // the picture starting on this line
        int pictureLink = -1; // and its link
    };
    enum class Tab { kContents, kIndex, kFind };
    struct BrowserRow {
        std::string label;
        int topic = -1;
        int depth = 0;
        int group = -1;
    };
    Error loadFile(std::vector<uint8_t> file, std::string title, bool useTextTitles, std::string_view contents);
    std::string say(std::string_view english) const;
    void setTab(Tab tab);
    void rebuildBrowser();
    void activateRow();
    void moveInContents(bool right);
    int listTop() const;
    int listSize() const;
    void printPage();
    void drawPrintResult(Surface &overlay) const;
    void openTopic(int index, bool remember = true);
    void showList();
    void layOut();
    void scroll(int lines);
    int scrollRange() const;
    void setScrollOffset(int offset);
    Rect scrollThumb() const;
    bool handleScrollbar(const Event &ev);
    void press(GamepadButton button);
    void let(GamepadButton button);
    int pictureLinkAt(int x, int y) const;
    void follow(int link);
    void showLink(int link); // scrolled into view
    int visibleRows() const;
    const winhelp::Picture *picture(int number) const;
    int pictureLines(const winhelp::Picture &p) const;

    std::vector<uint8_t> _file; // the help, for its pictures
    std::string _title;
    std::string_view _language = "en";
    std::vector<winhelp::Topic> _topics;               // every topic (links go to any)
    std::vector<int> _list;                            // those listed: with a title and text
    mutable std::map<int, winhelp::Picture> _pictures; // read when first shown
    bool _open = false;
    bool _openedAtTopic = false; // and the list not seen since
    bool _browser = false;
    Tab _tab = Tab::kContents;
    winhelp::Navigation _navigation;
    std::vector<bool> _expanded;
    std::vector<BrowserRow> _browserRows;
    std::vector<std::string> _searchable;
    std::string _query;
    bool _querySelected = false;
    int _scrollDrag = -1;
    PrintPage _printPage;
    // The controller's buttons down, a bit each; those down since before it
    // opened, which do nothing until let go; and when the held one repeats.
    uint32_t _padHeld = 0;
    std::optional<uint32_t> _padIgnored;
    uint64_t _padRepeatAt = 0;
    winhelp::DrawMetafile _drawMetafile;
    std::function<std::string(const std::string &)> _editTitle;
    std::map<std::string, std::string, std::less<>> _words;
    std::function<std::string(std::string_view)> _say;
    std::optional<PrintResult> _printResult;
    // the list's chosen topic, and its first shown
    int _row = 0;
    int _top = 0;
    int _reading = -1; // the topic open, or -1 for the list
    struct HistoryPage {
        int topic;
        int line;
        int link;
    };
    std::vector<HistoryPage> _back;
    std::vector<Line> _lines;
    std::vector<int> _links; // the topic's links' targets
    int _link = -1;          // the link chosen (Tab)
    int _line = 0;           // the first line shown
};

} // namespace reluva
