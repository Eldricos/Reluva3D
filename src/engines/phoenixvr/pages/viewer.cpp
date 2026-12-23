// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's data viewer, in reluva-viewer: a tab for each kind of the
// game's files, which are loose in its folder.
//   Pictures: the .vr stills and panoramas (Left/Right: looking round, all
//             six faces or one; A: the next animation, Space plays it) and
//             the .tga pictures. Looking round, a click holds the mouse to
//             turn the view, M changes the pointer's mode, +/- zoom.
//   Movies:   the .4xm movies, with their sound (Space: play or stop)
//   Sounds:   the .wav sounds (Space: play or stop)
//   Text:     the text lists, numbered as the scripts number them, and the
//             scripts (Left/Right: a page back or on)
// Tab moves between the tabs, Up/Down through the files, Esc leaves.

#include "audio/decode.h"
#include "audio/mixer.h"
#include "audio/stream.h"
#include "common/fs.h"
#include "common/settings.h"
#include "common/stream.h"
#include "engines/phoenixvr/formats/hotspots.h"
#include "engines/phoenixvr/formats/text.h"
#include "engines/phoenixvr/formats/vr.h"
#include "engines/phoenixvr/game/look.h"
#include "engines/phoenixvr/game/pointers.h"
#include "engines/phoenixvr/render/panorama.h"
#include "engines/viewer.h"
#include "graphics/draw.h"
#include "graphics/font.h"
#include "image/image.h"
#include "video/fourxm.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <optional>

namespace reluva {

namespace {

using namespace phoenixvr;

enum class Category { kPictures, kMovies, kSounds, kText };

constexpr std::array kTabs{"Pictures", "Movies", "Sounds", "Text"};
constexpr int kWidth = 1000;
constexpr int kHeight = 600;
constexpr int kSidebar = 318;
constexpr int kTabsBottom = 77;
constexpr int kListTop = 94;
constexpr int kRowHeight = 22;
constexpr int kRows = 21;
constexpr Rect kPreview{kSidebar + 18, 152, kWidth - 18, kHeight - 43};
constexpr int kTextRows = (kPreview.bottom - kPreview.top) / 12;
// Most Play_Animbloc calls end in 30, likely frames a second; not yet
// read in game.exe (formats/vr.md, Open questions).
constexpr uint64_t kAnimationFrameMs = 33;
// The game steps its look once a frame, however fast it draws; 60 a second
// here, the rate it was recorded at (systems/panorama.md).
constexpr uint64_t kLookStepsASecond = 60;
// Looking round: 4:3 like the game's 640 x 480, as large as the preview takes.
constexpr int kLookHeight = kPreview.bottom - kPreview.top;
constexpr int kLookWidth = kLookHeight * 4 / 3;
constexpr int kLookLeft = (kPreview.left + kPreview.right - kLookWidth) / 2;
constexpr Rect kLookArea{kLookLeft, kPreview.top, kLookLeft + kLookWidth, kPreview.bottom};
constexpr Color kText{232, 237, 242};
constexpr Color kMuted{160, 174, 189};
constexpr font::RasterFont kLabel{6, 10, font::Spacing::kProportional};
// Fixed, so a list's numbers line up.
constexpr font::RasterFont kMono{6, 10, font::Spacing::kFixed};

struct Asset {
    std::filesystem::path path;
    std::string label;
};

using Assets = std::array<std::vector<Asset>, kTabs.size()>;

Error collectAssets(const std::filesystem::path &game, Assets &assets) {
    std::vector<std::filesystem::path> files;
    std::error_code error;
    for (std::filesystem::recursive_directory_iterator it(game, error), end; !error && it != end; it.increment(error))
        if (it->is_regular_file(error))
            files.push_back(it->path());
    if (error)
        return Error::fail("Couldn't list the game's files: " + error.message());
    std::stable_sort(files.begin(), files.end(), [](const auto &a, const auto &b) {
        return fs::windowsNameLess(a.generic_string(), b.generic_string());
    });
    for (const auto &file : files) {
        const std::string ext = fs::toLower(file.extension().string());
        Category category;
        if (ext == ".vr" || ext == ".tga")
            category = Category::kPictures;
        else if (ext == ".4xm")
            category = Category::kMovies;
        else if (ext == ".wav")
            category = Category::kSounds;
        else if (ext == ".txt" || ext == ".lst")
            category = Category::kText;
        else
            continue;
        assets[size_t(category)].push_back({file, file.lexically_relative(game).generic_string()});
    }
    return Error::success();
}

void fill(Surface &screen, Rect area, Color color) {
    const std::array<uint8_t, 4> rgba{color.r, color.g, color.b, 255};
    for (int y = area.top; y < area.bottom; ++y) {
        auto *pixel = screen.row(y) + area.left * 4;
        for (int x = area.left; x < area.right; ++x, pixel += 4)
            std::copy(rgba.begin(), rgba.end(), pixel);
    }
}

void drawPreview(Surface &screen, const image::Image &picture) {
    const double scale = std::min({4.0, double(kPreview.width()) / picture.w, double(kPreview.height()) / picture.h});
    const int width = std::max(1, int(picture.w * scale));
    const int height = std::max(1, int(picture.h * scale));
    const int left = kPreview.left + (kPreview.width() - width) / 2;
    const int top = kPreview.top + (kPreview.height() - height) / 2;
    image::Image scaled{width, height, std::vector<uint8_t>(size_t(width) * height * 4)};
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            std::copy_n(picture.pixel(x * picture.w / width, y * picture.h / height), 4, scaled.pixel(x, y));
    image::blit(screen, scaled, left, top);
}

// A panorama's six faces in a grid: the four sides along the top, then the
// ceiling and the floor, a gap between them.
image::Image facesGrid(const image::Image &strip) {
    constexpr int kGap = 16;
    constexpr int kCell = kFaceSize + kGap;
    image::Image grid{4 * kCell - kGap, 2 * kCell - kGap,
                      std::vector<uint8_t>(size_t(4 * kCell - kGap) * (2 * kCell - kGap) * 4, 0)};
    for (int face = 0; face < 6; ++face) {
        const image::Image f = panoramaFace(strip, face);
        const int left = (face % 4) * kCell;
        const int top = (face / 4) * kCell;
        for (int y = 0; y < f.h; ++y)
            std::copy_n(f.pixel(0, y), size_t(f.w) * 4, grid.pixel(left, top + y));
    }
    return grid;
}

class PhoenixvrViewer : public Engine {
public:
    PhoenixvrViewer(System &system, const GameTarget &target)
        : _sys(system), _target(target), _mixer(system.audioRate()) {}

    Error run() override {
        if (Error err = collectAssets(_target.path, _assets))
            return err;
        if (Error err = _sys.initGraphics(kWidth, kHeight, PixelFormat::kRGBA32))
            return err;
        _sys.setMouseCursorVisible(true);
        _screen.create(kWidth, kHeight, PixelFormat::kRGBA32);
        _mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        _audioOut = !audio::startMixerOutput(_sys, _mixer);
        _sys.setWindowTitle(("Reluva - " + _target.description + " - data viewer").c_str());
        // Without them, looking round draws no pointer.
        if (loadCursors(_target.path, _pointers))
            _pointers = {};
        loadSelection();
        while (true) {
            Event event;
            while (_sys.pollEvent(event)) {
                if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher ||
                    (event.type == EventType::kKeyDown && event.key == key::kEscape)) {
                    stopPlayback();
                    if (_audioOut)
                        _sys.stopAudio();
                    return Error::success();
                }
                handle(event);
            }
            updateMovie();
            updateAnimation();
            updateLook();
            if (!_movieStart && _handle != audio::kNoSound && !_mixer.isPlaying(_handle)) {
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

    void handle(const Event &event) {
        if (event.type == EventType::kMouseWheel) {
            if (event.mouseX >= kSidebar && _category == Category::kText)
                scrollText(-event.wheelY * 3);
            else
                select(_selected - event.wheelY * 3);
        } else if (event.type == EventType::kMouseMove && _held) {
            _moveX += event.moveX;
            _moveY += event.moveY;
            const float dx = std::trunc(_moveX);
            const float dy = std::trunc(_moveY);
            _look.moveMouse(int(dx), int(dy));
            _moveX -= dx;
            _moveY -= dy;
        } else if (event.type == EventType::kMouseDown && _held) {
            hold(false);
        } else if (event.type == EventType::kMouseDown && event.button == MouseButton::kLeft) {
            if (looking() && event.mouseX >= kLookArea.left && event.mouseX < kLookArea.right &&
                event.mouseY >= kLookArea.top && event.mouseY < kLookArea.bottom)
                hold(true);
            else if (event.mouseY >= 43 && event.mouseY < kTabsBottom && event.mouseX >= 14 &&
                     event.mouseX < 14 + int(kTabs.size()) * 116)
                switchTab(size_t(event.mouseX - 14) / 116);
            else if (event.mouseX < kSidebar && event.mouseY >= kListTop &&
                     event.mouseY < kListTop + kRows * kRowHeight) {
                const int index = _first + (event.mouseY - kListTop) / kRowHeight;
                if (index < int(assets().size())) {
                    select(index);
                    if (event.clicks == 2)
                        togglePlayback();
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
            case key::kLeft:
                step(-1);
                break;
            case key::kRight:
                step(1);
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
                    togglePlayback();
                break;
            case 'm':
                if (looking())
                    nextLookMode();
                break;
            case '=':
            case '-':
            case key::kKpPlus:
            case key::kKpMinus:
                if (looking()) {
                    _look.zoom(event.key == '=' || event.key == key::kKpPlus);
                    showVr();
                }
                break;
            case 'a':
                nextAnimation();
                break;
            default:
                break;
            }
        }
    }

    // Left/Right: a panorama's face, or a page of text.
    void step(int direction) {
        if (_category == Category::kText) {
            scrollText(direction * kTextRows);
        } else if (_vr && _vr->panorama) {
            // 0 is looking round, 1 all six faces, 2 to 7 one each.
            _face = (_face + direction + 8) % 8;
            hold(false);
            showVr();
        }
    }

    void scrollText(int lines) {
        const int last = std::max(0, int(_lines.size()) - kTextRows);
        const int top = std::clamp(_textTop + lines, 0, last);
        if (top != _textTop) {
            _textTop = top;
            _dirty = true;
        }
    }

    void nextAnimation() {
        if (!_vr || _vr->animations.empty())
            return;
        _animationStart.reset();
        _animation = (_animation + 2) % (int(_vr->animations.size()) + 1) - 1;
        _animationFrame = 0;
        _vrPicture = _vrBase;
        showVr();
    }

    void stopPlayback() {
        _movieStart.reset();
        _movieAudio.reset();
        _animationStart.reset();
        if (_handle != audio::kNoSound)
            _mixer.stop(_handle);
        _handle = audio::kNoSound;
        _dirty = true;
    }

    void loadSelection() {
        stopPlayback();
        hold(false);
        _look = Look{};
        _look.setDefaultMode(PointerMode::kBound);
        _spots.clear();
        _movie.reset();
        _sound.reset();
        _vr.reset();
        _picture = {};
        _lines.clear();
        _textTop = 0;
        _details.clear();
        _face = 0;
        _animation = -1;
        _animationFrame = 0;
        if (assets().empty())
            return;
        const auto &asset = assets()[size_t(_selected)];
        std::vector<uint8_t> bytes;
        if (!readFile(asset.path, bytes)) {
            _details = "Couldn't read this file";
            return;
        }
        Error error;
        switch (_category) {
        case Category::kPictures:
            if (fs::toLower(asset.path.extension().string()) == ".vr") {
                _vr = std::make_unique<VrFile>();
                error = parseVr(bytes, *_vr);
                if (!error)
                    error = decodeVrPicture(*_vr, _vrBase);
                if (error) {
                    _vr.reset();
                } else {
                    _vrPicture = _vrBase;
                    if (_vr->panorama)
                        loadHotSpots(asset.path);
                    showVr();
                }
            } else {
                error = image::decode(bytes, _picture);
            }
            break;
        case Category::kMovies:
            _movie = std::make_unique<fourxm::Decoder>();
            error = _movie->open(std::move(bytes));
            if (!error)
                error = _movie->decodeNextFrame();
            if (error) {
                _movie.reset();
            } else {
                moviePicture();
                movieDetails();
            }
            break;
        case Category::kSounds: {
            auto sound = std::make_shared<audio::Sound>();
            error = audio::decodeSound(bytes, *sound);
            if (!error) {
                char details[96];
                std::snprintf(details, sizeof(details), "%s   %d Hz   %s   %d-bit   %.2f s",
                              audio::formatName(sound->format), sound->rate, sound->channels == 2 ? "Stereo" : "Mono",
                              sound->sourceBits, sound->rate ? double(sound->frames()) / sound->rate : 0.0);
                _details = details;
                _sound = std::move(sound);
            }
            break;
        }
        case Category::kText:
            loadText(asset, bytes);
            break;
        }
        if (error)
            _details = error.message;
        else if (_details.empty() && !_picture.rgba.empty())
            _details = std::to_string(_picture.w) + " x " + std::to_string(_picture.h);
        _dirty = true;
    }

    // A text list's entries numbered from 1, as display_message and
    // add_item name them; a script's lines as they are.
    void loadText(const Asset &asset, const std::vector<uint8_t> &bytes) {
        const bool script = fs::toLower(asset.path.extension().string()) == ".lst";
        const std::vector<std::string> lines = parseTextList(bytes);
        for (size_t i = 0; i < lines.size(); ++i) {
            std::string line;
            for (const char c : lines[i])
                line += c == '\t' ? std::string(4, ' ') : std::string(1, c);
            if (!script) {
                char number[24];
                std::snprintf(number, sizeof(number), "%4zu  ", i + 1);
                line = number + line;
            }
            _lines.push_back(std::move(line));
        }
        _details = std::to_string(lines.size()) + (script ? " lines" : " entries");
    }

    void showVr() {
        _dirty = true;
        if (!_vr)
            return;
        if (!_vr->panorama)
            _picture = _vrPicture;
        else if (_face == 0)
            _picture = {};
        else if (_face == 1)
            _picture = facesGrid(_vrPicture);
        else
            _picture = panoramaFace(_vrPicture, _face - 2);
        std::string details = _vr->panorama ? "Panorama" : "Still 640 x 480";
        if (looking())
            details += lookDetails();
        else if (_vr->panorama)
            details += _face == 1 ? ", all six faces" : ", face " + std::to_string(_face - 1) + " of 6";
        if (!_vr->animations.empty()) {
            const size_t count = _vr->animations.size();
            details += "   " + std::to_string(count) + (count == 1 ? " animation" : " animations");
            if (_animation >= 0) {
                const VrAnimation &a = _vr->animations[size_t(_animation)];
                details += ": " + a.name + ", frame " + std::to_string(_animationFrame) + " / " +
                           std::to_string(a.frames.size());
            }
        }
        _details = details;
    }

    bool looking() const { return _category == Category::kPictures && _vr && _vr->panorama && _face == 0; }

    void hold(bool on) {
        if (_held == on)
            return;
        _held = on;
        _sys.setRelativeMouse(on);
        _sys.setMouseCursorVisible(!on);
        _moveX = _moveY = 0;
        _dirty = true;
    }

    void loadHotSpots(const std::filesystem::path &vr) {
        std::filesystem::path tst = vr;
        tst.replace_extension(".tst");
        const auto found = fs::findFile(tst.parent_path(), tst.filename().string());
        std::vector<uint8_t> data;
        if (!found || !readFile(*found, data) || parseHotSpots(data, _spots))
            _spots.clear();
    }

    // As the game's own debugging key M does (0x43eb42), but past Windows' cursor.
    void nextLookMode() {
        switch (_look.mode()) {
        case PointerMode::kStatic:
            _look.setDefaultMode(PointerMode::kBound);
            break;
        case PointerMode::kBound:
            _look.setDefaultMode(PointerMode::kFollow);
            break;
        default:
            _look.setDefaultMode(PointerMode::kStatic);
            break;
        }
        updateLook(true);
    }

    std::string lookDetails() const {
        static constexpr std::array kModes{"system", "static", "bound", "follow"};
        constexpr float kDegrees = 180 / 3.14159265f;
        char text[96];
        std::snprintf(text, sizeof text, ", looking round: yaw %.0f, pitch %.0f, zoom %.0f, pointer %s",
                      double(_look.view().yaw * kDegrees), double(_look.view().pitch * kDegrees),
                      double(_look.view().fov * kDegrees), kModes[size_t(_look.mode())]);
        std::string details = text;
        if (const int spot = spotUnderPointer(); spot >= 0)
            details += ", over hot spot " + std::to_string(spot);
        return details;
    }

    int spotUnderPointer() const {
        for (size_t n = 0; n < _spots.size(); ++n)
            if (_spots[n].contains(_look.pointerYaw(), _look.pointerPitch()))
                return int(n);
        return -1;
    }

    // Steps the look as the time since the last step says; `now` steps it
    // once at once, as after a change of mode.
    void updateLook(bool now = false) {
        if (!looking()) {
            _lookTime.reset();
            return;
        }
        const uint64_t time = _sys.getMillis();
        if (!_lookTime) {
            _lookTime = time;
            _lookSteps = 0;
        }
        const auto due = int64_t((time - *_lookTime) * kLookStepsASecond / 1000);
        // Ahead after a step at once, it waits for the time to come up.
        int steps = int(std::max<int64_t>(due - _lookSteps, 0));
        if (now)
            steps = std::max(steps, 1);
        if (steps == 0)
            return;
        _lookSteps += steps;
        const ViewAngles before = _look.view();
        const float x = _look.pointerX();
        const float y = _look.pointerY();
        // Not to catch up for ever after a stall.
        for (int i = 0; i < std::min(steps, 10); ++i)
            _look.step(false, kLookWidth, kLookHeight);
        const ViewAngles &after = _look.view();
        if (now || after.yaw != before.yaw || after.pitch != before.pitch || after.fov != before.fov ||
            _look.pointerX() != x || _look.pointerY() != y)
            showVr();
    }

    void drawLook() {
        if (_lookView.w != kLookWidth || _lookView.h != kLookHeight)
            _lookView.create(kLookWidth, kLookHeight, PixelFormat::kRGBA32);
        drawPanorama(_vrPicture, _look.view(), _lookView);
        // The game's pointers as the levels choose them at first: the
        // pipe over nothing, the hand over a hot spot.
        const Pointer *pointer = _pointers.shown(spotUnderPointer() >= 0);
        if (const auto place = pointerPlace(_look, kLookWidth, kLookHeight); pointer && place)
            drawPointer(_lookView, *pointer, place->first, place->second);
        for (int y = 0; y < kLookHeight; ++y)
            std::copy_n(_lookView.row(y), size_t(kLookWidth) * 4, _screen.row(kLookArea.top + y) + kLookArea.left * 4);
    }

    void updateAnimation() {
        if (!_animationStart || !_vr || _animation < 0)
            return;
        const VrAnimation &a = _vr->animations[size_t(_animation)];
        const uint64_t due = (_sys.getMillis() - *_animationStart) / kAnimationFrameMs;
        bool changed = false;
        while (size_t(_animationFrame) < a.frames.size() && uint64_t(_animationFrame) < due) {
            if (Error err = applyVrFrame(a.frames[size_t(_animationFrame)], _vrPicture)) {
                _animationStart.reset();
                _details = err.message;
                _dirty = true;
                return;
            }
            _animationFrame++;
            changed = true;
        }
        if (size_t(_animationFrame) >= a.frames.size())
            _animationStart.reset();
        if (changed)
            showVr();
    }

    void togglePlayback() {
        if (_movieStart || _animationStart || (_handle != audio::kNoSound && _mixer.isPlaying(_handle))) {
            stopPlayback();
            return;
        }
        if (_sound && _audioOut) {
            _handle = _mixer.play(_sound, audio::SoundType::kEffects);
        } else if (_vr && _animation >= 0) {
            _vrPicture = _vrBase;
            _animationFrame = 0;
            _animationStart = _sys.getMillis();
            showVr();
        } else if (_movie) {
            loadSelection();
            if (!_movie)
                return;
            if (_audioOut && _movie->hasAudio()) {
                _movieAudio = std::make_shared<audio::QueuingStream>(_movie->audioRate(), _movie->audioStereo());
                _movieAudio->queue(_movie->takeAudio());
                _handle = _mixer.play(_movieAudio, audio::SoundType::kMusic);
            }
            _movieStart = _sys.getMillis();
        }
        _dirty = true;
    }

    void moviePicture() {
        Surface frame;
        _movie->toSurface(frame);
        _picture = {frame.w, frame.h, std::vector<uint8_t>(frame.pixels.begin(), frame.pixels.end())};
    }

    void movieDetails() {
        char details[128];
        std::snprintf(details, sizeof(details), "%d x %d   %.0f fps   frame %d / %d", _movie->width(), _movie->height(),
                      double(_movie->frameRate()), _movie->framesDecoded(), _movie->frameCount());
        _details = details;
        if (_movie->hasAudio())
            _details += "   sound " + std::to_string(_movie->audioRate()) + " Hz " +
                        (_movie->audioStereo() ? "stereo" : "mono");
    }

    void updateMovie() {
        if (!_movieStart || !_movie)
            return;
        const double elapsed = double(_sys.getMillis() - *_movieStart) / 1000.0;
        bool changed = false;
        while (!_movie->endOfVideo() && _movie->framesDecoded() < int(elapsed * _movie->frameRate()) + 1) {
            if (Error err = _movie->decodeNextFrame()) {
                stopPlayback();
                _details = err.message;
                return;
            }
            const std::vector<int16_t> audio = _movie->takeAudio();
            if (_movieAudio)
                _movieAudio->queue(audio);
            changed = true;
        }
        if (changed) {
            moviePicture();
            movieDetails();
            _dirty = true;
        }
        if (_movie->endOfVideo()) {
            _movieStart.reset();
            _dirty = true;
            if (_movieAudio)
                _movieAudio->finish();
        }
    }

    void drawText() {
        fill(_screen, kPreview, {14, 18, 24});
        for (int row = 0; row < kTextRows && _textTop + row < int(_lines.size()); ++row)
            kMono.draw(_screen, kPreview.left + 6, kPreview.top + 4 + row * 12, _lines[size_t(_textTop + row)], kText,
                       {kPreview.left + 6, kPreview.top, kPreview.right - 6, kPreview.bottom});
    }

    void draw() {
        _dirty = false;
        fill(_screen, {0, 0, kWidth, kHeight}, {20, 25, 32});
        fill(_screen, {0, 0, kWidth, kTabsBottom}, {29, 36, 46});
        fill(_screen, {0, kTabsBottom, kSidebar, kHeight}, {26, 32, 41});
        font::drawText(_screen, 15, 11, _target.description, kText, 2, font::Spacing::kProportional);
        for (size_t index = 0; index < kTabs.size(); ++index) {
            const int left = 14 + int(index) * 116;
            if (index == size_t(_category))
                fill(_screen, {left, 43, left + 108, kTabsBottom}, {48, 73, 94});
            font::drawText(_screen, left + 9, 53,
                           std::string(kTabs[index]) + " " + std::to_string(_assets[index].size()),
                           index == size_t(_category) ? kText : kMuted);
        }
        for (int row = 0; row < kRows && _first + row < int(assets().size()); ++row) {
            const int index = _first + row;
            const int top = kListTop + row * kRowHeight;
            if (index == _selected)
                fill(_screen, {8, top, kSidebar - 7, top + kRowHeight}, {46, 68, 88});
            kLabel.draw(_screen, 16, top + 5, assets()[size_t(index)].label, index == _selected ? kText : kMuted,
                        {16, top, kSidebar - 12, top + kRowHeight});
        }
        std::string keys = "Tab: Category   Up/Down: File   Esc: Close";
        if (assets().empty()) {
            font::drawText(_screen, kSidebar + 18, 109, "No files of this kind", kMuted);
        } else {
            const auto &asset = assets()[size_t(_selected)];
            kLabel.draw(_screen, kSidebar + 18, 96, asset.label, kText, {kSidebar + 18, 94, kWidth - 18, 113});
            font::drawText(_screen, kSidebar + 18, 119, _details, kMuted, 1, font::Spacing::kProportional);
            if (_category == Category::kText)
                drawText();
            else if (looking())
                drawLook();
            else if (!_picture.rgba.empty())
                drawPreview(_screen, _picture);
            if (_sound && !_audioOut)
                font::drawText(_screen, kSidebar + 18, 151, "Audio output unavailable", kMuted);
            if (_vr && _vr->panorama)
                keys += "   Left/Right: View";
            if (looking())
                keys += _held ? "   Click: Let go   M: Pointer   +/-: Zoom" : "   Click: Look   M: Pointer   +/-: Zoom";
            if (_vr && !_vr->animations.empty())
                keys += "   A: Animation";
            if (_category == Category::kText)
                keys += "   Left/Right: Page";
            if ((_sound && _audioOut) || _movie || (_vr && _animation >= 0)) {
                const bool playing =
                    _movieStart || _animationStart || (_handle != audio::kNoSound && _mixer.isPlaying(_handle));
                keys += playing ? "   Space: Stop" : "   Space: Play";
            }
        }
        font::drawText(_screen, 16, kHeight - 27, keys, kMuted, 1, font::Spacing::kProportional);
        _sys.updateScreen(_screen);
    }

    System &_sys;
    GameTarget _target;
    audio::Mixer _mixer;
    Assets _assets;
    Surface _screen;
    Category _category = Category::kPictures;
    int _selected = 0;
    int _first = 0;
    std::string _details;
    image::Image _picture; // what the preview shows
    std::unique_ptr<VrFile> _vr;
    image::Image _vrBase;    // the .vr's picture as decoded, a panorama as its strip
    image::Image _vrPicture; // the same with the animation's frames so far
    int _face = 0;           // a panorama's: 0 looking round, 1 all six faces, 2 to 7 one
    int _animation = -1;     // none
    int _animationFrame = 0; // frames applied
    std::optional<uint64_t> _animationStart;
    std::unique_ptr<fourxm::Decoder> _movie;
    std::optional<uint64_t> _movieStart;
    std::shared_ptr<audio::QueuingStream> _movieAudio;
    std::shared_ptr<audio::Sound> _sound;
    std::vector<std::string> _lines;
    int _textTop = 0;
    audio::SoundHandle _handle = audio::kNoSound;
    bool _audioOut = false;
    bool _dirty = true;
    Look _look;
    Pointers _pointers;
    std::vector<HotSpot> _spots;       // the panorama's, from its .tst
    std::optional<uint64_t> _lookTime; // when the look began stepping
    int64_t _lookSteps = 0;            // and its steps since
    Surface _lookView;
    bool _held = false; // the mouse held for looking
    float _moveX = 0;   // motion short of a whole unit
    float _moveY = 0;
};

class PhoenixvrMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "phoenixvr"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<PhoenixvrViewer>(system, target);
    }
};

} // namespace

const MetaViewer &phoenixvrMetaViewer() {
    static const PhoenixvrMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
