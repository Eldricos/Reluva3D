// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Artech's data viewer, in reluva-viewer: the data archives' pictures and
// sounds, the movies, and the puzzles. See
// docs/engines/artech/games/wof2003/TESTING.md.

#include "audio/decode.h"
#include "audio/mixer.h"
#include "common/fs.h"
#include "common/settings.h"
#include "common/stream.h"
#include "engines/artech/formats/dat.h"
#include "engines/artech/formats/puzzles.h"
#include "engines/artech/formats/uap.h"
#include "engines/viewer.h"
#include "graphics/draw.h"
#include "graphics/font.h"
#include "image/image.h"
#include "video/movie.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

namespace reluva {

namespace {

enum class Category { kPictures, kSounds, kMovies, kPuzzles };

constexpr std::array kTabs{"Pictures", "Sounds", "Movies", "Puzzles"};
constexpr int kWidth = 1000;
constexpr int kHeight = 600;
constexpr int kSidebar = 318;
constexpr int kTabsBottom = 77;
constexpr int kListTop = 94;
constexpr int kRowHeight = 22;
constexpr int kRows = 21;
constexpr Rect kPreview{kSidebar + 18, 152, kWidth - 18, kHeight - 43};
constexpr Rect kPlayback{kSidebar + 18, kHeight - 35, kSidebar + 118, kHeight - 8};
constexpr Color kText{232, 237, 242};
constexpr Color kMuted{160, 174, 189};
constexpr font::RasterFont kLabel{6, 10, font::Spacing::kProportional};

/** One thing to show: an archive's entry, a movie's file, or a puzzle. */
struct Asset {
    int archive = -1; // into the viewer's archives
    size_t index = 0; // the archive's entry, or the puzzle
    std::filesystem::path path;
    std::string label;
};

using Assets = std::array<std::vector<Asset>, kTabs.size()>;

void fill(Surface &screen, Rect area, Color color) {
    const std::array<uint8_t, 4> rgba{color.r, color.g, color.b, 255};
    for (int y = std::max(0, area.top); y < std::min(screen.h, area.bottom); ++y) {
        auto *pixel = screen.row(y) + std::max(0, area.left) * 4;
        for (int x = std::max(0, area.left); x < std::min(screen.w, area.right); ++x, pixel += 4)
            std::copy(rgba.begin(), rgba.end(), pixel);
    }
}

// Scaled to fit the preview, never more than twice its size, over a
// checkerboard so a sprite's clear parts show.
void drawPreview(Surface &screen, const image::Image &picture) {
    const double scale = std::min({2.0, double(kPreview.width()) / picture.w, double(kPreview.height()) / picture.h});
    const int width = std::max(1, int(picture.w * scale));
    const int height = std::max(1, int(picture.h * scale));
    const int left = kPreview.left + (kPreview.width() - width) / 2;
    const int top = kPreview.top + (kPreview.height() - height) / 2;
    for (int y = 0; y < height; y += 8)
        for (int x = 0; x < width; x += 8)
            fill(screen, {left + x, top + y, left + std::min(width, x + 8), top + std::min(height, y + 8)},
                 (x / 8 + y / 8) % 2 ? Color{70, 70, 70} : Color{100, 100, 100});
    image::Image scaled{width, height, std::vector<uint8_t>(size_t(width) * height * 4)};
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            std::copy_n(picture.pixel(x * picture.w / width, y * picture.h / height), 4, scaled.pixel(x, y));
    image::blit(screen, scaled, left, top);
}

// The board as the game lays it out: its middle rows two cells longer.
void drawBoard(Surface &screen, const artech::Puzzle &puzzle) {
    constexpr int kCell = 42;
    constexpr int kGap = 3;
    constexpr int kBoardWidth = 14 * (kCell + kGap);
    const int left = kPreview.left + (kPreview.width() - kBoardWidth) / 2;
    for (size_t row = 0; row < puzzle.rows.size(); ++row) {
        const auto &cells = puzzle.rows[row];
        const int rowLeft = left + (14 - int(cells.size())) * (kCell + kGap) / 2;
        const int top = kPreview.top + 10 + int(row) * (kCell + 8 + kGap);
        for (size_t i = 0; i < cells.size(); ++i) {
            const int x = rowLeft + int(i) * (kCell + kGap);
            const bool letter = cells[i] != ' ';
            fill(screen, {x, top, x + kCell, top + kCell + 8}, letter ? Color{236, 236, 230} : Color{38, 110, 92});
            if (letter)
                font::drawText(screen, x + 12, top + 15, std::string(1, cells[i]), {20, 20, 20}, 3);
        }
    }
}

class ArtechViewer : public Engine {
public:
    ArtechViewer(System &system, const GameTarget &target)
        : _sys(system), _target(target), _mixer(system.audioRate()) {}

    Error run() override {
        collect();
        if (Error err = _sys.initGraphics(kWidth, kHeight, PixelFormat::kRGBA32))
            return err;
        _sys.setMouseCursorVisible(true);
        _screen.create(kWidth, kHeight, PixelFormat::kRGBA32);
        _mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        _audioOut = !audio::startMixerOutput(_sys, _mixer);
        _sys.setWindowTitle("Wheel of Fortune 2003 - Data Viewer");
        loadSelection();
        while (true) {
            Event event;
            while (_sys.pollEvent(event)) {
                if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher ||
                    (event.type == EventType::kKeyDown && event.key == key::kEscape)) {
                    stopSound();
                    if (_audioOut)
                        _sys.stopAudio();
                    return Error::success();
                }
                if (Error err = handle(event))
                    return err;
                if (_quit)
                    return Error::success();
            }
            if (_handle != audio::kNoSound && !_mixer.isPlaying(_handle)) {
                _handle = audio::kNoSound;
                _dirty = true;
            }
            if (_dirty)
                draw();
            _sys.delayMillis(10);
        }
    }

private:
    const std::vector<Asset> &assets() const { return _assets[size_t(_category)]; }

    // Every archive in Data, the movies in Video and both puzzle files.
    void collect() {
        const auto data = fs::findDirectory(_target.path, "Data").value_or(_target.path);
        std::vector<std::filesystem::path> files;
        std::error_code error;
        for (std::filesystem::directory_iterator it(data, error), end; !error && it != end; it.increment(error))
            if (it->is_regular_file(error) && fs::toLower(it->path().extension().string()) == ".dat")
                files.push_back(it->path());
        std::sort(files.begin(), files.end(), [](const auto &a, const auto &b) {
            return fs::windowsNameLess(a.filename().string(), b.filename().string());
        });
        for (const auto &file : files) {
            artech::DatArchive archive;
            if (archive.open(file))
                continue;
            const int number = int(_archives.size());
            const std::string name = file.filename().string();
            for (size_t i = 0; i < archive.entries().size(); ++i) {
                const uint32_t type = archive.entries()[i].type;
                const std::string label = name + " " + std::to_string(i) + "  " + artech::dataTypeName(type);
                if (type == artech::kTypeBmp || type == artech::kTypeUap)
                    _assets[size_t(Category::kPictures)].push_back({number, i, {}, label});
                else if (type == artech::kTypeWave)
                    _assets[size_t(Category::kSounds)].push_back({number, i, {}, label});
            }
            _archives.push_back(std::move(archive));
        }

        if (const auto video = fs::findDirectory(_target.path, "Video")) {
            std::vector<std::filesystem::path> movies;
            for (std::filesystem::directory_iterator it(*video, error), end; !error && it != end; it.increment(error))
                if (it->is_regular_file(error) && fs::toLower(it->path().extension().string()) == ".avi")
                    movies.push_back(it->path());
            std::sort(movies.begin(), movies.end(), [](const auto &a, const auto &b) {
                return fs::windowsNameLess(a.filename().string(), b.filename().string());
            });
            for (const auto &movie : movies)
                _assets[size_t(Category::kMovies)].push_back({-1, 0, movie, movie.filename().string()});
        }

        for (const char *name : {"Regular.bin", "Bonus.bin"}) {
            const auto file = fs::findFile(_target.path, name);
            std::vector<uint8_t> bytes;
            std::vector<artech::Puzzle> puzzles;
            if (!file || !readFile(*file, bytes) || artech::parsePuzzles(bytes, puzzles))
                continue;
            const std::string prefix = std::string(name, std::strlen(name) - 4) + " ";
            for (size_t i = 0; i < puzzles.size(); ++i) {
                _assets[size_t(Category::kPuzzles)].push_back(
                    {-1, _puzzles.size(), *file, prefix + std::to_string(i) + "  " + puzzles[i].solution()});
                _puzzles.push_back(std::move(puzzles[i]));
            }
        }
    }

    void select(int index) {
        if (assets().empty())
            return;
        index = std::clamp(index, 0, int(assets().size()) - 1);
        if (_selected == index)
            return;
        _selected = index;
        _first = std::clamp(_first, std::max(0, index - kRows + 1), index);
        loadSelection();
    }

    void switchTab(size_t tab) {
        if (tab == size_t(_category))
            return;
        _category = Category(tab);
        _selected = 0;
        _first = 0;
        loadSelection();
    }

    Error handle(const Event &event) {
        if (event.type == EventType::kMouseWheel) {
            select(_selected - event.wheelY * 3);
        } else if (event.type == EventType::kMouseDown && event.button == MouseButton::kLeft) {
            const Point mouse{event.mouseX, event.mouseY};
            if (event.mouseY >= 43 && event.mouseY < kTabsBottom && event.mouseX >= 14 && event.mouseX < 478)
                switchTab(size_t(event.mouseX - 14) / 116);
            else if (kPlayback.contains(mouse))
                return play();
            else if (event.mouseX < kSidebar && event.mouseY >= kListTop &&
                     event.mouseY < kListTop + kRows * kRowHeight) {
                const int index = _first + (event.mouseY - kListTop) / kRowHeight;
                if (index < int(assets().size())) {
                    select(index);
                    if (event.clicks == 2)
                        return play();
                }
            }
        } else if (event.type == EventType::kKeyDown) {
            switch (event.key) {
            case key::kTab:
                switchTab((size_t(_category) + (event.mods & keymod::kShift ? kTabs.size() - 1 : 1)) % kTabs.size());
                break;
            case key::kUp:
                select(_selected - 1);
                break;
            case key::kDown:
                select(_selected + 1);
                break;
            case key::kPageUp:
                select(_selected - kRows);
                break;
            case key::kPageDown:
                select(_selected + kRows);
                break;
            case key::kHome:
                select(0);
                break;
            case key::kEnd:
                select(int(assets().size()) - 1);
                break;
            case key::kReturn:
            case key::kSpace:
                if (!event.repeat)
                    return play();
                break;
            default:
                break;
            }
        }
        return Error::success();
    }

    void stopSound() {
        if (_handle != audio::kNoSound)
            _mixer.stop(_handle);
        _handle = audio::kNoSound;
        _dirty = true;
    }

    void loadSelection() {
        stopSound();
        _sound.reset();
        _picture = {};
        _details.clear();
        _dirty = true;
        if (assets().empty())
            return;
        const auto &asset = assets()[size_t(_selected)];
        if (_category == Category::kMovies) {
            _details = "Space: play it (a key or click stops it)";
            return;
        }
        if (_category == Category::kPuzzles) {
            const auto &puzzle = _puzzles[asset.index];
            _details = std::string("Category: ") + artech::puzzleCategoryName(puzzle.category) + " (" +
                       std::to_string(puzzle.category) + ")";
            return;
        }
        const auto &archive = _archives[size_t(asset.archive)];
        std::vector<uint8_t> bytes;
        Error error = archive.read(asset.index, bytes);
        if (!error && _category == Category::kPictures) {
            if (archive.entries()[asset.index].type == artech::kTypeUap) {
                artech::Sprite sprite;
                error = artech::decodeUap(bytes, sprite);
                if (!error) {
                    char details[96];
                    std::snprintf(details, sizeof(details), "UAP kind %u   %d x %d   at %d, %d", sprite.kind,
                                  sprite.image.w, sprite.image.h, sprite.x, sprite.y);
                    _details = details;
                    _picture = std::move(sprite.image);
                }
            } else {
                error = image::decode(bytes, _picture);
                if (!error)
                    _details = "BMP   " + std::to_string(_picture.w) + " x " + std::to_string(_picture.h);
            }
        } else if (!error) {
            auto sound = std::make_shared<audio::Sound>();
            error = audio::decodeSound(bytes, *sound);
            if (!error) {
                char details[96];
                std::snprintf(details, sizeof(details), "%s   %d Hz   %s   %.2f s", audio::formatName(sound->format),
                              sound->rate, sound->channels == 2 ? "Stereo" : "Mono",
                              sound->rate ? double(sound->frames()) / sound->rate : 0.0);
                _details = details;
                _sound = std::move(sound);
            }
        }
        if (error)
            _details = error.message;
    }

    Error play() {
        if (assets().empty())
            return Error::success();
        if (_handle != audio::kNoSound && _mixer.isPlaying(_handle)) {
            stopSound();
        } else if (_sound && _audioOut) {
            _handle = _mixer.play(_sound, audio::SoundType::kEffects);
        } else if (_category == Category::kMovies) {
            // The movie takes the window over until it ends or is skipped.
            const Error played = video::playMovie(_sys, _audioOut ? &_mixer : nullptr, assets()[size_t(_selected)].path,
                                                  _quit, {kWidth, kHeight, {}});
            if (Error err = _sys.initGraphics(kWidth, kHeight, PixelFormat::kRGBA32))
                return err;
            _details = played ? played.message : "Space: play it again";
        }
        _dirty = true;
        return Error::success();
    }

    void draw() {
        _dirty = false;
        fill(_screen, {0, 0, kWidth, kHeight}, {20, 25, 32});
        fill(_screen, {0, 0, kWidth, kTabsBottom}, {29, 36, 46});
        fill(_screen, {0, kTabsBottom, kSidebar, kHeight}, {26, 32, 41});
        font::drawText(_screen, 15, 11, "Wheel of Fortune 2003", kText, 2, font::Spacing::kProportional);
        for (size_t index = 0; index < kTabs.size(); ++index) {
            const int left = 14 + int(index) * 116;
            if (index == size_t(_category))
                fill(_screen, {left, 43, left + 108, kTabsBottom}, {48, 73, 94});
            font::drawText(_screen, left + 9, 53, kTabs[index], index == size_t(_category) ? kText : kMuted);
        }
        for (int row = 0; row < kRows && _first + row < int(assets().size()); ++row) {
            const int index = _first + row;
            const int top = kListTop + row * kRowHeight;
            if (index == _selected)
                fill(_screen, {8, top, kSidebar - 7, top + kRowHeight}, {46, 68, 88});
            kLabel.draw(_screen, 16, top + 5, assets()[size_t(index)].label, index == _selected ? kText : kMuted,
                        {16, top, kSidebar - 12, top + kRowHeight});
        }
        if (assets().empty()) {
            font::drawText(_screen, kSidebar + 18, 109, "Nothing of this kind found", kMuted);
        } else {
            const auto &asset = assets()[size_t(_selected)];
            kLabel.draw(_screen, kSidebar + 18, 96, asset.label, kText, {kSidebar + 18, 94, kWidth - 18, 113});
            font::drawText(_screen, kSidebar + 18, 119, _details, kMuted, 1, font::Spacing::kProportional);
            if (!_picture.rgba.empty())
                drawPreview(_screen, _picture);
            if (_category == Category::kPuzzles)
                drawPuzzle(_puzzles[asset.index]);
            if (_sound && !_audioOut)
                font::drawText(_screen, kSidebar + 18, 135, "Audio output unavailable", kMuted);
        }
        font::drawText(_screen, 16, kHeight - 27, "Tab: Category   Up/Down: Item   Esc: Close", kMuted, 1,
                       font::Spacing::kProportional);
        if ((_sound && _audioOut) || (_category == Category::kMovies && !assets().empty())) {
            fill(_screen, kPlayback, {46, 68, 88});
            const bool playing = _handle != audio::kNoSound && _mixer.isPlaying(_handle);
            font::drawText(_screen, kPlayback.left + 13, kHeight - 27, playing ? "Stop" : "Play", kText);
            font::drawText(_screen, kPlayback.right + 12, kHeight - 27, "Space", kMuted);
        }
        _sys.updateScreen(_screen);
    }

    void drawPuzzle(const artech::Puzzle &puzzle) {
        drawBoard(_screen, puzzle);
        int y = kPreview.top + 230;
        font::drawText(_screen, kPreview.left, y, puzzle.solution(), kText, 1, font::Spacing::kProportional);
        for (size_t i = 0; i < puzzle.choices.size(); ++i) {
            y += 20;
            const bool right = int(i) == puzzle.answer;
            font::drawText(_screen, kPreview.left, y,
                           std::string(1, char('A' + i)) + ". " + puzzle.choices[i] + (right ? "   (right)" : ""),
                           right ? kText : kMuted, 1, font::Spacing::kProportional);
        }
    }

    System &_sys;
    GameTarget _target;
    audio::Mixer _mixer;
    std::vector<artech::DatArchive> _archives;
    std::vector<artech::Puzzle> _puzzles;
    Assets _assets;
    Surface _screen;
    Category _category = Category::kPictures;
    int _selected = 0;
    int _first = 0;
    std::string _details;
    image::Image _picture;
    std::shared_ptr<audio::Sound> _sound;
    audio::SoundHandle _handle = audio::kNoSound;
    bool _audioOut = false;
    bool _quit = false;
    bool _dirty = true;
};

class ArtechMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "artech"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<ArtechViewer>(system, target);
    }
};

} // namespace

const MetaViewer &artechMetaViewer() {
    static const ArtechMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
