// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimFarm's data viewer, in reluva-viewer: its farms (the scenarios and a
// player's own), crops, pictures and texts.

#include "common/fs.h"
#include "common/stream.h"
#include "engines/simfarm/formats/archive.h"
#include "engines/simfarm/formats/crop.h"
#include "engines/simfarm/formats/farm.h"
#include "engines/simfarm/formats/pictures.h"
#include "engines/viewer.h"
#include "graphics/draw.h"
#include "graphics/font.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reluva {

namespace {

using namespace simfarm;

constexpr std::array kTabs{"Farms", "Crops", "Pictures", "Texts"};
enum Tab : size_t { kFarms, kCrops, kPictures, kTexts };

constexpr int kWidth = 1000;
constexpr int kHeight = 640;
constexpr int kSidebar = 250;
constexpr int kTabWidth = 100;
constexpr int kTop = 36;    // of what's under the tabs
constexpr int kBottom = 22; // the line of keys
constexpr int kRowHeight = 20;
constexpr int kRows = (kHeight - kTop - kBottom) / kRowHeight;
constexpr int kLine = 14;
constexpr Rect kPreview{kSidebar + 12, kTop + 24, kWidth - 12, kHeight - kBottom - 6};
constexpr Color kBack{20, 25, 32};
constexpr Color kPanel{29, 36, 46};
constexpr Color kChosen{48, 73, 94};
constexpr Color kText{232, 237, 242};
constexpr Color kMuted{160, 174, 189};

// Something in a list, and what it shows.
struct Shown {
    std::string details;
    image::Image picture;
    std::vector<std::string> lines; // under the picture

    int textTop() const { return picture.h ? picture.h + kLine : 0; }
    int height() const { return lines.empty() ? picture.h : textTop() + int(lines.size()) * kLine; }
};

struct Item {
    std::string label;
    std::function<Error(Shown &)> load;
};

void fill(Surface &screen, Rect area, Color color) {
    for (int y = area.top; y < area.bottom; ++y) {
        uint8_t *pixel = screen.row(y) + size_t(area.left) * 4;
        for (int x = area.left; x < area.right; ++x, pixel += 4) {
            pixel[0] = color.r;
            pixel[1] = color.g;
            pixel[2] = color.b;
            pixel[3] = 255;
        }
    }
}

// Pictures side by side on one, as many to a row as fit in `width`.
image::Image arranged(const std::vector<image::Image> &pictures, int width) {
    constexpr int kGap = 8;
    std::vector<Point> places;
    int x = 0;
    int y = 0;
    int row = 0;
    image::Image out;
    for (const image::Image &p : pictures) {
        if (x && x + p.w > width) {
            x = 0;
            y += row + kGap;
            row = 0;
        }
        places.push_back({x, y});
        row = std::max(row, p.h);
        out.w = std::max(out.w, x + p.w);
        out.h = std::max(out.h, y + p.h);
        x += p.w + kGap;
    }
    for (int i = 0; i < out.w * out.h; ++i)
        out.rgba.insert(out.rgba.end(), {kBack.r, kBack.g, kBack.b, 255});
    for (size_t i = 0; i < pictures.size(); ++i)
        for (int line = 0; line < pictures[i].h; ++line)
            std::copy_n(pictures[i].pixel(0, line), size_t(pictures[i].w) * 4,
                        out.pixel(places[i].x, places[i].y + line));
    return out;
}

// Twice the size, which small ones need to be seen.
image::Image enlarged(const Picture &picture) {
    Picture out(picture.w * 2, picture.h * 2);
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x)
            out.dot(x, y) = picture.dot(x / 2, y / 2);
    return toImage(out);
}

std::string sizeOf(const Picture &picture) {
    return std::to_string(picture.w) + " x " + std::to_string(picture.h);
}

class SimfarmViewer : public Engine {
public:
    SimfarmViewer(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        if (Error err = collect())
            return err;
        if (Error err = _sys.initGraphics(kWidth, kHeight, PixelFormat::kRGBA32))
            return err;
        _sys.setMouseCursorVisible(true);
        _sys.setWindowTitle("Reluva - SimFarm - Data Viewer");
        _screen.create(kWidth, kHeight, PixelFormat::kRGBA32);
        load();
        while (true) {
            Event event;
            while (_sys.pollEvent(event)) {
                if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher ||
                    (event.type == EventType::kKeyDown && event.key == key::kEscape))
                    return Error::success();
                handle(event);
            }
            if (_dirty)
                draw();
            _sys.delayMillis(10);
        }
    }

private:
    std::vector<uint8_t> bytesOf(const char *name) const {
        std::vector<uint8_t> bytes;
        if (const auto file = fs::findFile(_target.path, name))
            readFile(*file, bytes);
        return bytes;
    }

    Error collect() {
        if (Error err = readArchive(bytesOf("MEGADATA.IDX"), bytesOf("MEGADATA.EEA"), _archive))
            return Error::fail("MEGADATA: " + err.message);
        if (Error err = readProgramPictures(bytesOf("WSIMFARM.EXE"), _program))
            return Error::fail("WSIMFARM.EXE: " + err.message);
        std::vector<std::filesystem::path> files;
        for (const std::filesystem::path &folder : {_target.path, _target.savePath}) {
            std::error_code error;
            for (std::filesystem::recursive_directory_iterator it(folder, error), end; !error && it != end;
                 it.increment(error))
                if (it->is_regular_file(error))
                    files.push_back(it->path());
        }
        std::stable_sort(files.begin(), files.end(), [](const auto &a, const auto &b) {
            return fs::windowsNameLess(a.filename().string(), b.filename().string());
        });
        for (const std::filesystem::path &file : files) {
            const std::string ending = fs::toLower(file.extension().string());
            const std::string name = file.filename().string();
            if (ending == ".ssm" || ending == ".sfm") {
                _items[kFarms].push_back({name, [this, file](Shown &out) { return showFarm(file, out); }});
                _items[kFarms].push_back(
                    {name + ", on the Map", [this, file](Shown &out) { return showOverview(file, out); }});
            } else if (ending == ".crp") {
                _items[kCrops].push_back({name, [file](Shown &out) { return showCrop(file, out); }});
            }
        }
        collectPictures();
        collectTexts();
        return Error::success();
    }

    void collectPictures() {
        for (const ArchiveFile &file : _archive) {
            if (file.name.ends_with(".btl"))
                _items[kPictures].push_back({file.name, [&file](Shown &out) {
                                                 std::vector<Picture> pictures;
                                                 const Error err = readPictures(file.data, pictures);
                                                 std::vector<image::Image> images;
                                                 for (const Picture &p : pictures)
                                                     images.push_back(toImage(p));
                                                 out.details = std::to_string(pictures.size()) + " pictures";
                                                 out.picture = arranged(images, kPreview.width());
                                                 return err;
                                             }});
            else if (file.name.ends_with(".til"))
                _items[kPictures].push_back({file.name, [&file](Shown &out) {
                                                 const Picture tiles = readTiles(file.data, 20);
                                                 out.details = "Tiles of 16 x 16";
                                                 out.picture = enlarged(tiles);
                                                 return Error::success();
                                             }});
        }
        for (const ProgramPicture &p : _program)
            _items[kPictures].push_back({p.name, [&p](Shown &out) {
                                             out.details = sizeOf(p.picture) + ", in the program";
                                             out.picture = toImage(p.picture);
                                             return Error::success();
                                         }});
    }

    void collectTexts() {
        for (const ArchiveFile &file : _archive)
            if (file.name.ends_with(".dat") || file.name.ends_with(".txt") || file.name.ends_with(".odt"))
                _items[kTexts].push_back({file.name, [&file](Shown &out) {
                                              out.lines = readableLines(
                                                  {reinterpret_cast<const char *>(file.data.data()), file.data.size()});
                                              out.details = std::to_string(out.lines.size()) + " lines";
                                              return Error::success();
                                          }});
    }

    static Error farmIn(const std::filesystem::path &file, Farm &out) {
        std::vector<uint8_t> bytes;
        return readFile(file, bytes) ? readFarm(bytes, out) : Error::fail("can't be read");
    }

    Error showFarm(const std::filesystem::path &file, Shown &out) const {
        Farm farm;
        if (Error err = farmIn(file, farm))
            return err;
        std::array<Picture, kFarmCrops> stages;
        for (size_t i = 0; i < stages.size(); ++i) {
            Crop crop;
            if (!readCrop(bytesOf(("CROPS/" + farm.crops[i]).c_str()), crop))
                stages[i] = std::move(crop.stages);
            out.details += (i ? ", " : "") + fs::toLower(farm.crops[i].substr(0, farm.crops[i].find('.')));
        }
        const auto tiles = std::ranges::find(_program, "WTILE", &ProgramPicture::name);
        if (tiles == _program.end())
            return Error::fail("the program has no WTILE");
        Picture whole;
        const Error err = drawFarm(farm, tiles->picture, stages, whole);
        out.picture = toImage(whole);
        return err;
    }

    Error showOverview(const std::filesystem::path &file, Shown &out) const {
        Farm farm;
        if (Error err = farmIn(file, farm))
            return err;
        const ArchiveFile *dots = findIn(_archive, "far_mapc.mbm");
        if (!dots)
            return Error::fail("the archive has no far_mapc.mbm");
        Picture map;
        const Error err = drawOverview(farm, dots->data, map);
        out.details = "As the Map window's first view, without what it adds";
        out.picture = enlarged(map);
        return err;
    }

    static Error showCrop(const std::filesystem::path &file, Shown &out) {
        std::vector<uint8_t> bytes;
        Crop crop;
        if (!readFile(file, bytes))
            return Error::fail("can't be read");
        if (Error err = readCrop(bytes, crop))
            return err;
        out.details = crop.name;
        out.picture =
            arranged({enlarged(crop.closeUp), enlarged(crop.icon), enlarged(crop.buttons), enlarged(crop.stages)},
                     enlarged(crop.closeUp).w * 2);
        out.lines = crop.advice;
        out.lines.emplace_back();
        out.lines.insert(out.lines.end(), crop.needs.begin(), crop.needs.end());
        return Error::success();
    }

    const std::vector<Item> &items() const { return _items[_tab]; }

    void load() {
        _shown = {};
        _scroll = {};
        _dirty = true;
        if (items().empty())
            return;
        if (Error err = items()[size_t(_selected)].load(_shown))
            _shown = {err.message, {}, {}};
    }

    void select(int index) {
        index = std::clamp(index, 0, std::max(0, int(items().size()) - 1));
        if (index == _selected)
            return;
        _selected = index;
        _first = std::clamp(_first, std::max(0, index - kRows + 1), index);
        load();
    }

    void openTab(size_t tab) {
        _tab = tab;
        _selected = _first = 0;
        load();
    }

    // Moves what's shown when it's larger than there's room for.
    void scroll(int dx, int dy) {
        _scroll.x = std::clamp(_scroll.x + dx, 0, std::max(0, _shown.picture.w - kPreview.width()));
        _scroll.y = std::clamp(_scroll.y + dy, 0, std::max(0, _shown.height() - kPreview.height()));
        _dirty = true;
    }

    void handle(const Event &event) {
        constexpr int kStep = 48;
        const bool inList = event.mouseX < kSidebar;
        if (event.type == EventType::kMouseWheel) {
            if (_pointer.x < kSidebar)
                select(_selected - event.wheelY);
            else
                scroll(0, -event.wheelY * kStep);
        } else if (event.type == EventType::kMouseMove) {
            if (_dragging)
                scroll(_pointer.x - event.mouseX, _pointer.y - event.mouseY);
            _pointer = {event.mouseX, event.mouseY};
        } else if (event.type == EventType::kMouseUp) {
            _dragging = false;
        } else if (event.type == EventType::kMouseDown && event.button == MouseButton::kLeft) {
            _pointer = {event.mouseX, event.mouseY};
            if (event.mouseY < kTop) {
                if (const size_t tab = size_t(std::max(0, event.mouseX)) / kTabWidth; tab < kTabs.size())
                    openTab(tab);
            } else if (inList) {
                if (const int index = _first + (event.mouseY - kTop) / kRowHeight; index < int(items().size()))
                    select(index);
            } else {
                _dragging = true;
            }
        } else if (event.type == EventType::kKeyDown) {
            handleKey(event);
        }
    }

    void handleKey(const Event &event) {
        constexpr int kStep = 48;
        const bool shift = event.mods & keymod::kShift;
        switch (event.key) {
        case key::kTab:
            openTab((_tab + (shift ? kTabs.size() - 1 : 1)) % kTabs.size());
            break;
        case key::kUp:
            shift ? scroll(0, -kStep) : select(_selected - 1);
            break;
        case key::kDown:
            shift ? scroll(0, kStep) : select(_selected + 1);
            break;
        case key::kLeft:
            scroll(-kStep, 0);
            break;
        case key::kRight:
            scroll(kStep, 0);
            break;
        case key::kPageUp:
            scroll(0, -kPreview.height());
            break;
        case key::kPageDown:
            scroll(0, kPreview.height());
            break;
        case key::kHome:
            select(0);
            break;
        case key::kEnd:
            select(int(items().size()) - 1);
            break;
        default:
            break;
        }
    }

    void draw() {
        _dirty = false;
        constexpr font::RasterFont kLabel{6, 10, font::Spacing::kProportional};
        fill(_screen, {0, 0, kWidth, kHeight}, kBack);
        fill(_screen, {0, 0, kWidth, kTop}, kPanel);
        fill(_screen, {0, kTop, kSidebar, kHeight}, kPanel);
        for (size_t i = 0; i < kTabs.size(); ++i) {
            const int left = int(i) * kTabWidth;
            if (i == _tab)
                fill(_screen, {left, 0, left + kTabWidth, kTop}, kChosen);
            font::drawText(_screen, left + 14, 14, kTabs[i], i == _tab ? kText : kMuted);
        }
        for (int row = 0; row < kRows && _first + row < int(items().size()); ++row) {
            const int index = _first + row;
            const int top = kTop + row * kRowHeight;
            if (index == _selected)
                fill(_screen, {0, top, kSidebar, top + kRowHeight}, kChosen);
            kLabel.draw(_screen, 14, top + 5, items()[size_t(index)].label, index == _selected ? kText : kMuted,
                        {14, top, kSidebar - 6, top + kRowHeight});
        }
        kLabel.draw(_screen, kPreview.left, kTop + 8, items().empty() ? "There are none" : _shown.details, kText,
                    {kPreview.left, kTop, kPreview.right, kPreview.top});
        const image::Image &picture = _shown.picture;
        const int width = std::min(picture.w, kPreview.width());
        const int height = std::min(picture.h - _scroll.y, kPreview.height());
        for (int y = 0; y < height; ++y)
            std::copy_n(picture.pixel(_scroll.x, _scroll.y + y), size_t(width) * 4,
                        _screen.row(kPreview.top + y) + size_t(kPreview.left) * 4);
        int y = kPreview.top + _shown.textTop() - _scroll.y;
        for (const std::string &line : _shown.lines) {
            if (y >= kPreview.top && y + kLine <= kPreview.bottom)
                font::drawText(_screen, kPreview.left, y, line, kText);
            y += kLine;
        }
        font::drawText(_screen, 14, kHeight - 15,
                       "Tab: next page   Up/Down: choose   Left/Right, Shift+Up/Down, Page Up/Down or drag: move   "
                       "Esc: close",
                       kMuted, 1, font::Spacing::kProportional);
        _sys.updateScreen(_screen);
    }

    System &_sys;
    GameTarget _target;
    std::vector<ArchiveFile> _archive;
    std::vector<ProgramPicture> _program;
    std::array<std::vector<Item>, kTabs.size()> _items;
    size_t _tab = kFarms;
    int _selected = 0;
    int _first = 0;
    Shown _shown;
    Point _scroll;
    Point _pointer;
    bool _dragging = false;
    bool _dirty = true;
    Surface _screen;
};

class SimfarmMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "simfarm"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<SimfarmViewer>(system, target);
    }
};

} // namespace

const MetaViewer &simfarmMetaViewer() {
    static const SimfarmMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
