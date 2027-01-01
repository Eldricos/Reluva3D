// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/player/dialogs.h"

#include "common/stream.h"
#include "graphics/standard_fonts.h"
#include "image/metafile.h"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <utility>

namespace reluva::director {

namespace {

// Windows 95's colours.
constexpr Color kFace = {192, 192, 192};
constexpr Color kLight = {255, 255, 255};
constexpr Color kShadow = {128, 128, 128};
constexpr Color kDark = {0, 0, 0};
constexpr Color kTitle = {0, 0, 128};

constexpr int kMargin = 12;
constexpr int kTitleHeight = 18;
constexpr int kLine = 14;
constexpr int kButtonWidth = 76;
constexpr int kButtonHeight = 23;
constexpr int kButtonGap = 8;
constexpr int kListWidth = 300;
constexpr int kRows = 8;
constexpr size_t kLongestName = 40;

void fill(Surface &out, Rect area, Color color) {
    area.clip({0, 0, out.w, out.h});
    for (int y = area.top; y < area.bottom; ++y) {
        for (int x = area.left; x < area.right; ++x) {
            uint8_t *pixel = out.row(y) + ptrdiff_t(x) * 4;
            pixel[0] = color.r;
            pixel[1] = color.g;
            pixel[2] = color.b;
            pixel[3] = 255;
        }
    }
}

/** An area with an edge that stands out, or is sunk in. */
void panel(Surface &out, const Rect &area, Color inside, bool sunk) {
    fill(out, area, kDark);
    fill(out, {area.left, area.top, area.right - 1, area.bottom - 1}, sunk ? kShadow : kLight);
    fill(out, {area.left + 1, area.top + 1, area.right - 1, area.bottom - 1}, sunk ? kFace : kShadow);
    fill(out, {area.left + 1, area.top + 1, area.right - 2, area.bottom - 2}, inside);
}

/** What every system takes in a file's name, but for a full stop at either end. */
bool mayBeInName(char c) {
    constexpr std::string_view kOthers = " -_'(),!&+";
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           kOthers.find(c) != std::string_view::npos;
}

} // namespace

struct Dialogs::Box {
    std::string title;
    std::vector<std::string> buttons;
    std::vector<std::string> lines; ///< of a message
    // A list to choose from, and a name to write. Without either, it is a message.
    bool hasList = false;
    std::vector<std::string> names;
    size_t chosen = 0;
    size_t first = 0; ///< the first shown
    bool hasName = false;
    std::string name;

    // Where things are, as they were laid out.
    Rect area;
    Rect list;
    Rect field;
    std::vector<Rect> places; ///< the buttons'
    int pressed = 0;

    void choose(size_t which) {
        if (names.empty())
            return;
        chosen = std::min(which, names.size() - 1);
        first = std::min(first, chosen);
        if (chosen >= first + kRows)
            first = chosen - kRows + 1;
        if (hasName)
            name = names[chosen];
    }
    bool isReady() const { return hasName ? !name.empty() : !hasList || !names.empty(); }
    void layOut(const Surface &stage, int textWidth);
};

void Dialogs::Box::layOut(const Surface &stage, int textWidth) {
    const int across = int(buttons.size()) * (kButtonWidth + kButtonGap) - kButtonGap;
    const int inside = std::max({textWidth, across, hasList ? kListWidth : 0});
    int y = kTitleHeight + kMargin;
    if (hasList) {
        list = {kMargin, y, kMargin + inside, y + kRows * kLine + 4};
        y = list.bottom + kMargin / 2;
    }
    if (hasName) {
        field = {kMargin, y, kMargin + inside, y + kLine + 7};
        y = field.bottom + kMargin / 2;
    }
    y += int(lines.size()) * kLine + kMargin / 2;
    area = {0, 0, inside + 2 * kMargin, y + kButtonHeight + kMargin};
    places.clear();
    for (size_t i = 0; i < buttons.size(); ++i) {
        const int x = (area.width() - across) / 2 + int(i) * (kButtonWidth + kButtonGap);
        places.push_back({x, y, x + kButtonWidth, y + kButtonHeight});
    }
    const int left = (stage.w - area.width()) / 2;
    const int top = (stage.h - area.height()) / 2;
    for (Rect *each : {&area, &list, &field})
        each->translate(left, top);
    for (Rect &each : places)
        each.translate(left, top);
}

void Dialogs::loadFont() {
    if (_font.loaded())
        return;
    (void)ttf::loadStandardFont(ttf::StandardFont::kArial, _font); // built in, so it loads
    constexpr float kPoints = 8;
    _pixels = _font.sizeForPoints(kPoints);
}

bool Dialogs::leaves(const Event &event) {
    if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
        _left = true;
    return _left;
}

void Dialogs::drawText(Surface &out, int x, int y, const std::string &text, Color color, Rect clip) {
    _font.draw(out, x, y, text, _pixels, color, 255, clip);
}

void Dialogs::draw(const Surface &stage, Box &box) {
    Surface out = stage;
    panel(out, box.area, kFace, false);
    const Rect title = {box.area.left + 2, box.area.top + 2, box.area.right - 3, box.area.top + kTitleHeight};
    fill(out, title, kTitle);
    drawText(out, title.left + 3, title.top + 1, box.title, kLight, title);
    int y = box.area.top + kTitleHeight + kMargin;
    for (const std::string &line : box.lines) {
        drawText(out, box.area.left + kMargin, y, line, kDark, box.area);
        y += kLine;
    }
    if (box.hasList) {
        panel(out, box.list, kLight, true);
        for (size_t row = 0; row < kRows && box.first + row < box.names.size(); ++row) {
            const Rect place = {box.list.left + 2, box.list.top + 2 + int(row) * kLine, box.list.right - 2,
                                box.list.top + 2 + int(row + 1) * kLine};
            const bool chosen = box.first + row == box.chosen && !box.hasName;
            if (chosen)
                fill(out, place, kTitle);
            drawText(out, place.left + 3, place.top, box.names[box.first + row], chosen ? kLight : kDark, place);
        }
    }
    if (box.hasName) {
        panel(out, box.field, kLight, true);
        drawText(out, box.field.left + 5, box.field.top + 3, box.name + "|", kDark, box.field);
    }
    for (size_t i = 0; i < box.places.size(); ++i) {
        const Rect &place = box.places[i];
        const bool pressed = box.pressed == int(i) + 1;
        panel(out, place, kFace, pressed);
        const int x = place.left + (place.width() - textWidth(box.buttons[i])) / 2 + pressed;
        const Color color = i == 0 && !box.isReady() ? kShadow : kDark;
        drawText(out, x, place.top + 5 + pressed, box.buttons[i], color, place);
    }
    _input.show(out);
}

int Dialogs::run(const Surface &stage, Box &box) {
    const int last = int(box.buttons.size());
    if (_left)
        return last;
    ++_shown;
    loadFont();
    int width = 0;
    for (const std::string &line : box.lines)
        width = std::max(width, textWidth(line));
    box.layOut(stage, width);
    const auto under = [&](const Event &event) {
        for (size_t i = 0; i < box.places.size(); ++i)
            if (box.places[i].contains(event.mouseX, event.mouseY))
                return int(i) + 1;
        return 0;
    };
    _sys.setMouseCursor(nullptr);
    if (box.hasName)
        _input.setTextInput(true);
    int answer = 0;
    while (answer == 0) {
        draw(stage, box);
        _sys.delayMillis(5);
        Event event;
        while (answer == 0 && _input.poll(event)) {
            if (leaves(event)) {
                answer = last;
            } else if (event.type == EventType::kMouseDown && event.button == MouseButton::kLeft) {
                box.pressed = under(event);
                const Point at(event.mouseX, event.mouseY);
                if (!box.hasList || !box.list.contains(at))
                    continue;
                const size_t row = box.first + size_t(std::max(at.y - box.list.top - 2, 0) / kLine);
                if (row < box.names.size())
                    box.choose(row);
                if (row < box.names.size() && event.clicks > 1)
                    answer = 1;
            } else if (event.type == EventType::kMouseUp && event.button == MouseButton::kLeft) {
                const int pressed = std::exchange(box.pressed, 0);
                if (pressed == under(event) && (pressed != 1 || box.isReady()))
                    answer = pressed;
            } else if (event.type == EventType::kMouseWheel) {
                const size_t most = box.names.size() > kRows ? box.names.size() - kRows : 0;
                box.first =
                    event.wheelY > 0 ? box.first - std::min<size_t>(box.first, 1) : std::min(box.first + 1, most);
            } else if (event.type == EventType::kTextInput && box.hasName) {
                for (const char c : std::string_view(event.text))
                    if (mayBeInName(c) && box.name.size() < kLongestName)
                        box.name += c;
            } else if (event.type == EventType::kKeyDown) {
                if (event.key == key::kEscape)
                    answer = last;
                else if ((event.key == key::kReturn || event.key == key::kKpEnter) && box.isReady())
                    answer = 1;
                else if (event.key == key::kUp && box.chosen > 0)
                    box.choose(box.chosen - 1);
                else if (event.key == key::kDown)
                    box.choose(box.chosen + 1);
                else if (event.key == key::kBackspace && !box.name.empty())
                    box.name.pop_back();
            }
        }
    }
    if (box.hasName)
        _input.setTextInput(false);
    return answer;
}

int Dialogs::ask(const Surface &stage, const std::string &title, const std::string &text,
                 const std::vector<std::string> &buttons) {
    loadFont();
    Box box;
    box.title = title;
    box.buttons = buttons;
    constexpr int kWidest = 320;
    box.lines = _font.wrap(text, _pixels, kWidest);
    return run(stage, box);
}

std::optional<size_t> Dialogs::choose(const Surface &stage, const std::string &title,
                                      const std::vector<std::string> &names) {
    Box box;
    box.title = title;
    box.buttons = {"Open", "Cancel"};
    box.hasList = true;
    box.names = names;
    return run(stage, box) == 1 ? std::optional<size_t>(box.chosen) : std::nullopt;
}

std::optional<std::string> Dialogs::write(const Surface &stage, const std::string &title, const std::string &name,
                                          const std::vector<std::string> &names) {
    Box box;
    box.title = title;
    box.buttons = {"Save", "Cancel"};
    box.hasList = true;
    box.hasName = true;
    box.names = names;
    box.name = name;
    if (run(stage, box) != 1)
        return std::nullopt;
    // A space at the end is dropped by Windows, and so can't be found again.
    while (!box.name.empty() && box.name.back() == ' ')
        box.name.pop_back();
    return box.name.empty() ? std::nullopt : std::optional<std::string>(box.name);
}

Error Dialogs::help(const Surface &stage, const std::filesystem::path &file,
                    const std::optional<std::filesystem::path> &contents) {
    std::vector<uint8_t> bytes;
    if (!readFile(file, bytes))
        return Error::fail("can't read " + file.filename().string());
    std::vector<uint8_t> topics;
    if (contents)
        readFile(*contents, topics); // without it the help has its own contents page
    HelpViewer viewer;
    viewer.setDrawMetafile(image::drawHelpMetafile);
    const std::string_view list(topics.empty() ? "" : reinterpret_cast<const char *>(topics.data()), topics.size());
    if (Error err = viewer.loadBrowser(std::move(bytes), _program + " Help", list))
        return Error::fail(file.filename().string() + " " + err.message);
    viewer.openContents();
    ++_shown;
    _sys.setMouseCursor(nullptr);
    _sys.setMouseCursorVisible(true); // the help takes a controller itself
    // The size HelpViewer draws at.
    Surface page;
    page.create(640, 480, PixelFormat::kRGBA32);
    const Point corner((stage.w - page.w) / 2, (stage.h - page.h) / 2);
    bool typing = false;
    while (viewer.isOpen() && !_left) {
        GamepadState pad;
        viewer.controller(_sys.readGamepad(pad) ? &pad : nullptr, _sys.getMillis());
        viewer.draw(page);
        Surface out = stage;
        for (int y = std::max(0, -corner.y); y < page.h && y + corner.y < out.h; ++y) {
            for (int x = std::max(0, -corner.x); x < page.w && x + corner.x < out.w; ++x) {
                const uint8_t *from = page.row(y) + ptrdiff_t(x) * 4;
                uint8_t *to = out.row(y + corner.y) + ptrdiff_t(x + corner.x) * 4;
                for (int i = 0; i < 3; ++i)
                    to[i] = uint8_t((from[i] * from[3] + to[i] * (255 - from[3])) / 255);
            }
        }
        _sys.updateScreen(out);
        _sys.delayMillis(10);
        Event event;
        while (viewer.isOpen() && _sys.pollEvent(event)) {
            if (leaves(event))
                break;
            event.mouseX -= corner.x;
            event.mouseY -= corner.y;
            viewer.handle(event);
        }
        if (typing != viewer.wantsTextInput()) {
            typing = !typing;
            _sys.setTextInput(typing);
        }
    }
    if (typing)
        _sys.setTextInput(false);
    return Error::success();
}

} // namespace reluva::director
