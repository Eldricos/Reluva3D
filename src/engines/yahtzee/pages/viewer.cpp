// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/decode.h"
#include "audio/mixer.h"
#include "audio/stream.h"
#include "common/fs.h"
#include "common/settings.h"
#include "common/stream.h"
#include "common/winhelp.h"
#include "engines/viewer.h"
#include "engines/yahtzee/pages/rle.h"
#include "graphics/font.h"
#include "image/image.h"
#include "image/metafile.h"
#include "video/smacker.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <optional>

namespace reluva {

namespace {

enum class Category { kImages, kSounds, kMovies, kHelp };

constexpr std::array kTabs{"Images", "Sounds", "Movies", "Help"};
constexpr int kWidth = 1000;
constexpr int kHeight = 600;
constexpr int kSidebar = 318;
constexpr int kTabsBottom = 77;
constexpr int kListTop = 94;
constexpr int kRowHeight = 22;
constexpr int kRows = 21;
constexpr Rect kPreviousFrame{kWidth - 109, 92, kWidth - 69, 124};
constexpr Rect kNextFrame{kWidth - 59, 92, kWidth - 19, 124};
constexpr Rect kPlayback{kSidebar + 18, kHeight - 35, kSidebar + 118, kHeight - 8};
constexpr Color kText{232, 237, 242};
constexpr Color kMuted{160, 174, 189};
constexpr font::RasterFont kLabel{6, 10, font::Spacing::kProportional};

struct Asset {
    std::filesystem::path path;
    std::string label;
    int picture = -1;
};

using Assets = std::array<std::vector<Asset>, kTabs.size()>;

void addAsset(Assets &assets, const std::filesystem::path &path, std::string label) {
    const auto extension = fs::toLower(path.extension().string());
    if (extension == ".bmp" || extension == ".rle")
        assets[size_t(Category::kImages)].push_back({path, std::move(label)});
    else if (extension == ".wav" || extension == ".mp3")
        assets[size_t(Category::kSounds)].push_back({path, std::move(label)});
    else if (extension == ".smk")
        assets[size_t(Category::kMovies)].push_back({path, std::move(label)});
    else if (extension == ".hlp") {
        std::vector<uint8_t> bytes;
        std::vector<int> pictures;
        if (!readFile(path, bytes) || winhelp::listPictures(bytes, pictures))
            return;
        for (const int picture : pictures)
            assets[size_t(Category::kHelp)].push_back({path, label + " / " + std::to_string(picture), picture});
    }
}

Error collectAssets(const std::filesystem::path &source, Assets &assets) {
    const auto game = fs::findDirectory(source, "YAHTZEE").value_or(source);
    std::vector<std::filesystem::path> files;
    std::error_code error;
    for (std::filesystem::recursive_directory_iterator it(game, error), end; !error && it != end; it.increment(error)) {
        if (it->is_regular_file(error))
            files.push_back(it->path());
    }
    if (error)
        return Error::fail("Couldn't list game assets: " + error.message());
    std::stable_sort(files.begin(), files.end(), [](const auto &a, const auto &b) {
        return fs::windowsNameLess(a.generic_string(), b.generic_string());
    });
    for (const auto &file : files)
        addAsset(assets, file, file.lexically_relative(game).generic_string());
    const auto disc = game.parent_path();
    if (!disc.empty() && fs::findFile(disc, "YAHTZEE.ID")) {
        for (const char *name : {"YAHTZEE.SMK", "CREDITS.SMK", "YAHTZEE.HLP", "FYAHTZEE.HLP", "DYAHTZEE.HLP"})
            if (!fs::findFile(game, name))
                if (const auto file = fs::findFile(disc, name))
                    addAsset(assets, *file, name);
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
    constexpr Rect kPreview{kSidebar + 18, 152, kWidth - 18, kHeight - 43};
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

class YahtzeeViewer : public Engine {
public:
    YahtzeeViewer(System &system, const GameTarget &target)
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
        _sys.setWindowTitle("Ultimate Yahtzee - Asset Viewer");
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
            select(_selected - event.wheelY * 3);
        } else if (event.type == EventType::kMouseDown && event.button == MouseButton::kLeft) {
            const Point mouse{event.mouseX, event.mouseY};
            if (event.mouseY >= 43 && event.mouseY < kTabsBottom && event.mouseX >= 14 && event.mouseX < 478)
                switchTab(size_t(event.mouseX - 14) / 116);
            else if (kPreviousFrame.contains(mouse))
                selectFrame(-1);
            else if (kNextFrame.contains(mouse))
                selectFrame(1);
            else if (kPlayback.contains(mouse))
                togglePlayback();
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
                selectFrame(-1);
                break;
            case key::kRight:
                selectFrame(1);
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
            default:
                break;
            }
        }
    }

    void stopPlayback() {
        _movieStart.reset();
        _movieAudio.reset();
        if (_handle != audio::kNoSound)
            _mixer.stop(_handle);
        _handle = audio::kNoSound;
        _dirty = true;
    }

    void loadSelection() {
        stopPlayback();
        _movie.close();
        _sound.reset();
        _rle.reset();
        _rleFrame = 0;
        _picture = {};
        _details.clear();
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
        case Category::kImages:
            if (fs::toLower(asset.path.extension().string()) == ".rle") {
                _rle = std::make_unique<yahtzee::RleImage>();
                error = _rle->load(std::move(bytes));
                if (!error)
                    showRleFrame();
            } else {
                error = image::decode(bytes, _picture);
            }
            break;
        case Category::kHelp: {
            winhelp::Picture picture;
            error = winhelp::readPicture(bytes, asset.picture, picture, image::drawHelpMetafile);
            if (!error)
                _picture = {picture.width, picture.height, std::move(picture.rgba)};
            break;
        }
        case Category::kSounds: {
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
            break;
        }
        case Category::kMovies:
            if (_movie.load(std::make_unique<MemoryReadStream>(std::move(bytes))) && _movie.decodeNextFrame()) {
                moviePicture();
                _details = std::to_string(_movie.width()) + " x " + std::to_string(_movie.height()) + "   " +
                           std::to_string(_movie.frameCount()) + " frames";
            } else {
                _movie.close();
                error = Error::fail("Couldn't decode this Smacker movie");
            }
            break;
        }
        if (error)
            _details = error.message;
        else if (_details.empty() && !_picture.rgba.empty())
            _details = std::to_string(_picture.w) + " x " + std::to_string(_picture.h);
    }

    void selectFrame(int direction) {
        if (!_rle || _rle->frameCount() <= 1)
            return;
        const int next = std::clamp(int(_rleFrame) + direction, 0, int(_rle->frameCount()) - 1);
        if (size_t(next) != _rleFrame) {
            _rleFrame = size_t(next);
            showRleFrame();
        }
    }

    void showRleFrame() {
        _dirty = true;
        if (Error err = _rle->frame(_rleFrame, _picture)) {
            _details = err.message;
            return;
        }
        _details = std::to_string(_picture.w) + " x " + std::to_string(_picture.h) + "   " +
                   std::to_string(_rle->depth()) + "-bit   Frame " + std::to_string(_rleFrame + 1) + " / " +
                   std::to_string(_rle->frameCount());
    }

    void togglePlayback() {
        if (_movieStart || (_handle != audio::kNoSound && _mixer.isPlaying(_handle))) {
            stopPlayback();
            return;
        }
        if (_sound && _audioOut) {
            _handle = _mixer.play(_sound, audio::SoundType::kEffects);
        } else if (_movie.isLoaded()) {
            loadSelection();
            if (!_movie.isLoaded())
                return;
            if (_audioOut && _movie.hasAudio()) {
                _movieAudio = std::make_shared<audio::QueuingStream>(_movie.audioRate(), _movie.audioStereo());
                _movieAudio->queue(_movie.takeAudio());
                _handle = _mixer.play(_movieAudio, audio::SoundType::kMusic);
            }
            _movieStart = _sys.getMillis();
        }
        _dirty = true;
    }

    void moviePicture() {
        const auto &frame = _movie.surface();
        _picture = {frame.w, frame.h, std::vector<uint8_t>(size_t(frame.w) * frame.h * 4)};
        for (int y = 0; y < frame.h; ++y)
            for (int x = 0; x < frame.w; ++x) {
                auto *pixel = _picture.pixel(x, y);
                std::copy_n(_movie.palette() + frame.row(y)[x] * 3, 3, pixel);
                pixel[3] = 255;
            }
    }

    void updateMovie() {
        if (!_movieStart)
            return;
        const uint64_t elapsed = (_sys.getMillis() - *_movieStart) * 1000;
        bool changed = false;
        while (!_movie.endOfVideo() && uint64_t(_movie.currentFrame() + 1) * _movie.frameMicros() <= elapsed) {
            if (!_movie.decodeNextFrame()) {
                stopPlayback();
                _details = "Couldn't decode this Smacker frame";
                return;
            }
            auto audio = _movie.takeAudio();
            if (_movieAudio)
                _movieAudio->queue(audio);
            changed = true;
        }
        if (changed) {
            moviePicture();
            _dirty = true;
        }
        if (uint64_t(_movie.frameCount()) * _movie.frameMicros() <= elapsed) {
            _movieStart.reset();
            _dirty = true;
            if (_movieAudio)
                _movieAudio->finish();
        }
    }

    void draw() {
        _dirty = false;
        fill(_screen, {0, 0, kWidth, kHeight}, {20, 25, 32});
        fill(_screen, {0, 0, kWidth, kTabsBottom}, {29, 36, 46});
        fill(_screen, {0, kTabsBottom, kSidebar, kHeight}, {26, 32, 41});
        font::drawText(_screen, 15, 11, "Ultimate Yahtzee", kText, 2, font::Spacing::kProportional);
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
            font::drawText(_screen, kSidebar + 18, 109, "No assets in this category", kMuted);
        } else {
            const auto &asset = assets()[size_t(_selected)];
            const bool frames = _rle && _rle->frameCount() > 1;
            const int right = frames ? kPreviousFrame.left - 6 : kWidth - 18;
            kLabel.draw(_screen, kSidebar + 18, 96, asset.label, kText, {kSidebar + 18, 94, right, 113});
            font::drawText(_screen, kSidebar + 18, 119, _details, kMuted, 1, font::Spacing::kProportional);
            if (frames) {
                fill(_screen, kPreviousFrame, {46, 68, 88});
                fill(_screen, kNextFrame, {46, 68, 88});
                font::drawText(_screen, kPreviousFrame.left + 16, 103, "<", kText);
                font::drawText(_screen, kNextFrame.left + 16, 103, ">", kText);
                font::drawText(_screen, kSidebar + 18, kHeight - 27, "Left/Right: Frame", kMuted);
            }
            if (!_picture.rgba.empty())
                drawPreview(_screen, _picture);
            if (_sound && !_audioOut)
                font::drawText(_screen, kSidebar + 18, 151, "Audio output unavailable", kMuted);
        }
        font::drawText(_screen, 16, kHeight - 27, "Tab: Category   Up/Down: Asset   Esc: Close", kMuted, 1,
                       font::Spacing::kProportional);
        if ((_sound && _audioOut) || _movie.isLoaded()) {
            fill(_screen, kPlayback, {46, 68, 88});
            const bool playing = _movieStart || (_handle != audio::kNoSound && _mixer.isPlaying(_handle));
            font::drawText(_screen, kPlayback.left + 13, kHeight - 27, playing ? "Stop" : "Play", kText);
            font::drawText(_screen, kPlayback.right + 12, kHeight - 27, "Space", kMuted);
        }
        _sys.updateScreen(_screen);
    }

    System &_sys;
    GameTarget _target;
    audio::Mixer _mixer;
    Assets _assets;
    Surface _screen;
    Category _category = Category::kImages;
    int _selected = 0;
    int _first = 0;
    std::string _details;
    image::Image _picture;
    std::unique_ptr<yahtzee::RleImage> _rle;
    size_t _rleFrame = 0;
    smacker::Decoder _movie;
    std::optional<uint64_t> _movieStart;
    std::shared_ptr<audio::QueuingStream> _movieAudio;
    std::shared_ptr<audio::Sound> _sound;
    audio::SoundHandle _handle = audio::kNoSound;
    bool _audioOut = false;
    bool _dirty = true;
};

class YahtzeeMetaViewer : public MetaViewer {
public:
    const char *engineId() const override { return "yahtzee"; }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<YahtzeeViewer>(system, target);
    }
};

} // namespace

const MetaViewer &yahtzeeMetaViewer() {
    static const YahtzeeMetaViewer kInstance;
    return kInstance;
}

} // namespace reluva
