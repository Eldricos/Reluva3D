// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Director engine's data viewer, in reluva-viewer: a title's cast
// members, its movies' scores and its scripts (see viewers.h for each
// page's keys). Left/Right, PageUp/PageDown and Home/End go through a file,
// Enter to the next file, Tab to the next page, Esc leaves.

#include "engines/viewer.h"

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/settings.h"
#include "common/text.h"
#include "engines/director/pages/viewers.h"
#include "graphics/font.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <system_error>
#include <utility>

namespace reluva {

namespace director {

namespace {

constexpr int kMargin = 4;
constexpr size_t kTextRows = size_t((kViewerHeight - 2 * kHeadingHeight) / font::kLineHeight);

} // namespace

void TextLines::set(const std::vector<std::string> &lines) {
    // Long ones go on under themselves.
    constexpr size_t kColumns = size_t((kViewerWidth - 2 * kMargin) / font::kAdvance);
    _first = 0;
    _lines.clear();
    for (const std::string &line : lines)
        for (size_t at = 0; at == 0 || at < line.size(); at += kColumns)
            _lines.push_back(line.substr(at, kColumns));
}

void TextLines::handleKey(uint32_t key) {
    const size_t last = _lines.size() > kTextRows ? _lines.size() - kTextRows : 0;
    if (key == key::kDown)
        _first = std::min(_first + 1, last);
    else if (key == key::kSpace)
        _first = std::min(_first + kTextRows, last);
    else if (key == key::kUp && _first > 0)
        --_first;
}

void TextLines::draw(Surface &screen) const {
    for (size_t i = 0; i < kTextRows && _first + i < _lines.size(); ++i)
        font::drawText(screen, kMargin, kHeadingHeight + int(i) * font::kLineHeight,
                       text::windows1252ToUtf8(_lines[_first + i]), {200, 210, 200});
}

void drawPicture(Surface &screen, const Surface &picture) {
    if (picture.w < 1 || picture.h < 1)
        return;
    const int room = screen.h - 2 * kHeadingHeight;
    const double scale = std::min({1.0, double(screen.w) / picture.w, double(room) / picture.h});
    const int width = int(picture.w * scale);
    const int height = int(picture.h * scale);
    const int left = (screen.w - width) / 2;
    const int top = kHeadingHeight + (room - height) / 2;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            std::copy_n(picture.row(int(y / scale)) + ptrdiff_t(x / scale) * 4, 3,
                        screen.row(top + y) + ptrdiff_t(left + x) * 4);
}

void drawHeading(Surface &screen, const std::string &text) {
    font::drawText(screen, kMargin, kMargin, text::windows1252ToUtf8(text), {230, 230, 230});
}

void drawKeys(Surface &screen, const std::string &text) {
    font::drawText(screen, kMargin, screen.h - 12, text + "  Tab: next page", {150, 150, 170});
}

} // namespace director

namespace {

using director::CastPage;
using director::kViewerHeight;
using director::kViewerWidth;
using director::ScorePage;
using director::ScriptPage;
using director::ViewerPage;

/** The files in a folder with one of two extensions, by name. */
std::vector<std::filesystem::path> filesOf(const std::filesystem::path &folder, const char *extension,
                                           const char *other) {
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(folder, ec)) {
        const std::string found = fs::toLower(entry.path().extension().string());
        if (found == extension || found == other)
            files.push_back(entry.path());
    }
    std::stable_sort(files.begin(), files.end(), [](const auto &a, const auto &b) {
        return fs::toLower(a.filename().string()) < fs::toLower(b.filename().string());
    });
    return files;
}

class DirectorViewer : public Engine {
public:
    DirectorViewer(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (Error err = _sys.initGraphics(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32))
            return err;
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool heard = !audio::startMixerOutput(_sys, mixer);
        const Error result = show(heard ? &mixer : nullptr);
        if (heard)
            _sys.stopAudio();
        return result;
    }

private:
    /** A page, and where it was left. */
    struct Place {
        ViewerPage *page;
        size_t file = 0;
        size_t count = 0; // of things in that file
        size_t shown = 0;

        void open(size_t which) {
            file = which;
            shown = 0;
            count = page->open(file);
            if (count > 0)
                page->select(0);
        }
    };

    Error show(audio::Mixer *mixer) {
        const std::vector<std::filesystem::path> movies = filesOf(_target.path, ".dxr", ".dir");
        std::vector<std::filesystem::path> all = movies;
        const std::vector<std::filesystem::path> casts = filesOf(_target.path, ".cxt", ".cst");
        all.insert(all.end(), casts.begin(), casts.end());
        if (all.empty())
            return Error::fail("Nothing to show in " + _target.path.string());
        CastPage members(all, mixer);
        ScorePage scores(movies);
        ScriptPage scripts(all);
        std::array<Place, 3> places = {Place{&members}, Place{&scores}, Place{&scripts}};
        for (Place &place : places)
            if (place.page->files() > 0)
                place.open(0);
        size_t at = 0;

        Surface screen;
        screen.create(kViewerWidth, kViewerHeight, PixelFormat::kRGBA32);
        _sys.setWindowTitle("Reluva - Director Data");
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape))
                    return Error::success();
                if (ev.type != EventType::kKeyDown)
                    continue;
                Place &place = places[at];
                if (ev.key == key::kTab) {
                    place.page->leave();
                    do
                        at = (at + 1) % places.size();
                    while (places[at].page->files() == 0);
                } else if (ev.key == key::kReturn) {
                    place.open((place.file + 1) % place.page->files());
                } else if (const size_t next = moved(ev.key, place.shown, place.count); next != place.shown) {
                    place.shown = next;
                    place.page->select(next);
                } else {
                    place.page->handleKey(ev.key);
                }
            }
            for (size_t n = 0; n < screen.pixels.size(); n++)
                screen.pixels[n] = n % 4 == 3 ? 255 : 0; // black, and not see-through
            places[at].page->draw(screen, _sys.getMillis());
            _sys.updateScreen(screen);
            _sys.delayMillis(10);
        }
    }

    static size_t moved(uint32_t key, size_t at, size_t count) {
        constexpr size_t kJump = 10;
        if (count == 0)
            return at;
        if (key == key::kRight)
            return (at + 1) % count;
        if (key == key::kLeft)
            return (at + count - 1) % count;
        if (key == key::kPageDown)
            return std::min(at + kJump, count - 1);
        if (key == key::kPageUp)
            return at - std::min(at, kJump);
        if (key == key::kHome)
            return 0;
        return key == key::kEnd ? count - 1 : at;
    }

    System &_sys;
    GameTarget _target;
};

class DirectorMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "director"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<DirectorViewer>(system, target);
    }
};

} // namespace

const MetaViewer &directorMetaViewer() {
    static const DirectorMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
