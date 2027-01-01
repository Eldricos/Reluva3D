// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool run-copy: one copy of a game as reluva starts it (a mod
// profile through ContentStart, then the engine's own run), without a
// window, on one of the machine's addresses, so that two copies can play
// each other on one machine (P8.5). It is driven by a file of keys read as
// they are added, and its screen is saved as it goes.

#include "backends/networking/sockets/socket_net.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "common/content_dedup.h"
#include "common/fs.h"
#include "common/headless_system.h"
#include "common/net_bound.h"
#include "devtools/content_check.h"
#include "devtools/tool.h"
#include "engines/registry.h"
#include "graphics/gfx3d.h"
#include "image/image.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace reluva::tool {

namespace {

// The key a file's line names: enter, esc, up..., f1-f12, or one character.
uint32_t keyNamed(const std::string &name) {
    static const std::map<std::string, uint32_t> kNames{
        {"enter", key::kReturn},        {"esc", key::kEscape},       {"tab", key::kTab},   {"space", key::kSpace},
        {"backspace", key::kBackspace}, {"delete", key::kDelete},    {"up", key::kUp},     {"down", key::kDown},
        {"left", key::kLeft},           {"right", key::kRight},      {"home", key::kHome}, {"end", key::kEnd},
        {"pageup", key::kPageUp},       {"pagedown", key::kPageDown}};
    if (const auto it = kNames.find(name); it != kNames.end())
        return it->second;
    if (name.size() >= 2 && name[0] == 'f' && std::atoi(name.c_str() + 1) >= 1 && std::atoi(name.c_str() + 1) <= 12)
        return key::kF1 + uint32_t(std::atoi(name.c_str() + 1) - 1);
    if (name.size() == 1)
        return uint8_t(name[0]);
    return key::kUnknown;
}

// The 3D renderer passed on to, with a frame copied whenever `due` says,
// the game's 2D over it as it's shown, for `save`. A frame the game asked
// for is still its own.
class SavingRenderer : public gfx::Renderer3D {
public:
    SavingRenderer(gfx::Renderer3D &to, std::function<bool()> due, std::function<void(const Surface &frame)> save)
        : _to(to), _due(std::move(due)), _save(std::move(save)) {}

    Error createTexture(int width, int height, const uint8_t *rgba, const gfx::TextureParams &params,
                        gfx::TextureId &out) override {
        return _to.createTexture(width, height, rgba, params, out);
    }
    void destroyTexture(gfx::TextureId id) override { _to.destroyTexture(id); }
    Error updateTextures(const std::vector<gfx::TextureRegion> &regions) override {
        return _to.updateTextures(regions);
    }
    Error createMesh(const std::vector<gfx::Vertex> &vertices, const std::vector<uint32_t> &indices,
                     gfx::MeshId &out) override {
        return _to.createMesh(vertices, indices, out);
    }
    Error createIndexedMesh(gfx::MeshId vertices, const std::vector<uint32_t> &indices, gfx::MeshId &out) override {
        return _to.createIndexedMesh(vertices, indices, out);
    }
    Error setMeshIndices(gfx::MeshId id, const std::vector<uint32_t> &indices) override {
        return _to.setMeshIndices(id, indices);
    }
    Error setMeshVertices(gfx::MeshId id, const std::vector<gfx::Vertex> &vertices) override {
        return _to.setMeshVertices(id, vertices);
    }
    void destroyMesh(gfx::MeshId id) override { _to.destroyMesh(id); }
    void setKeepFrame(bool keep) override { _to.setKeepFrame(keep); }
    void setFrameAlphaUnused(bool unused) override { _to.setFrameAlphaUnused(unused); }
    int width() const override { return _to.width(); }
    int height() const override { return _to.height(); }
    std::string deviceName() const override { return _to.deviceName(); }
    void beginFrame(const gfx::Mat4 &viewProj, const gfx::Vec3 &eye, Color clear) override {
        _to.beginFrame(viewProj, eye, clear);
    }
    void draw(const gfx::DrawCall &call) override { _to.draw(call); }
    void setView(const gfx::Mat4 &viewProj, const gfx::Vec3 &eye) override { _to.setView(viewProj, eye); }
    void setDynamicLights(const std::vector<gfx::DynamicLight> &lights) override { _to.setDynamicLights(lights); }
    void setVolumeLights(const std::vector<gfx::DynamicLight> &lights) override { _to.setVolumeLights(lights); }
    void setViewport(int x, int y, int w, int h) override { _to.setViewport(x, y, w, h); }
    void setDepthRange(float maxDepth) override { _to.setDepthRange(maxDepth); }
    void clearDepth() override { _to.clearDepth(); }
    void clearDepthAndStencil() override { _to.clearDepthAndStencil(); }
    bool hasStencil() const override { return _to.hasStencil(); }
    void setStencilMode(StencilMode mode) override { _to.setStencilMode(mode); }
    void setStencilLevel(uint8_t level) override { _to.setStencilLevel(level); }
    void setMirrored(bool mirrored) override { _to.setMirrored(mirrored); }
    void setGamma(float gamma) override { _to.setGamma(gamma); }
    void setStencilReference(uint8_t ref) override { _to.setStencilReference(ref); }
    int setMultisampling(int samples) override { return _to.setMultisampling(samples); }
    void captureNextFrame() override { _gameAsked = true; }
    bool takeCapture(std::vector<uint8_t> &rgba) override {
        if (!_gameHas)
            return false;
        rgba = std::move(_gameFrame);
        _gameHas = false;
        return true;
    }
    void endFrame(const Surface *overlay) override {
        // Each copy waits for the GPU: only when wanted.
        const bool due = _due();
        if (!due && !_gameAsked) {
            _to.endFrame(overlay);
            return;
        }
        _to.captureNextFrame();
        _to.endFrame(overlay);
        std::vector<uint8_t> rgba;
        if (!_to.takeCapture(rgba))
            return;
        if (_gameAsked) {
            _gameFrame = rgba;
            _gameHas = true;
            _gameAsked = false;
        }
        Surface frame;
        frame.create(width(), height(), PixelFormat::kRGBA32);
        if (rgba.size() != frame.pixels.size())
            return;
        if (!due)
            return;
        frame.pixels = std::move(rgba);
        if (overlay && overlay->w == frame.w && overlay->h == frame.h && overlay->format == PixelFormat::kRGBA32)
            for (int y = 0; y < frame.h; y++) {
                uint8_t *to = frame.row(y);
                const uint8_t *from = overlay->row(y);
                for (int x = 0; x < frame.w * 4; x += 4)
                    for (int c = 0; c < 3; c++)
                        to[x + c] = uint8_t((from[x + c] * from[x + 3] + to[x + c] * (255 - from[x + 3])) / 255);
            }
        _save(frame);
    }

private:
    gfx::Renderer3D &_to;
    std::function<bool()> _due;
    std::function<void(const Surface &frame)> _save;
    bool _gameAsked = false;
    bool _gameHas = false;
    std::vector<uint8_t> _gameFrame;
};

// A System for one copy: the machine's clock, the keys file's events, the
// screen saved every so often, and the network kept to one address.
class CopySystem : public HeadlessSystem {
public:
    std::filesystem::path keysFile;
    std::filesystem::path framesFolder;
    uint32_t everyMs = 1000;
    std::shared_ptr<net::BoundSockets> network;
    /** For a game's 3D: SDL's, its window off screen; null for none. */
    std::unique_ptr<SdlSystem> gpu;

    CopySystem() : _start(std::chrono::steady_clock::now()) {}

    uint64_t getMillis() const override {
        return uint64_t(
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - _start).count());
    }
    void delayMillis(uint32_t ms) override { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

    void setPalette(const Color *colors, int first, int count) override {
        for (int i = 0; i < count && first + i < 256; i++)
            _palette[size_t(first + i)] = colors[i];
    }
    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        const uint64_t now = getMillis();
        // While 3D frames are shown the screen is theirs; what a game hands
        // here then is its 2D surface, left black under the 3D (Midtown
        // Madness 2). Jedi Knight's menus are 2D beside a renderer.
        if (framesFolder.empty() || now < _last3D + 500)
            return;
        // One shown too soon after the last is kept for later: a menu is
        // often shown only when it changes.
        _screen = s;
        _screenWaiting = true;
        saveWaiting();
    }
    void saveWaiting() {
        const uint64_t now = getMillis();
        if (!_screenWaiting || (_saved && now < _lastSaved + everyMs))
            return;
        _screenWaiting = false;
        _saved = true;
        _lastSaved = now;
        save(_screen, now);
    }
    Error init3D(int width, int height, gfx::Renderer3D *&out) override {
        if (!gpu)
            return HeadlessSystem::init3D(width, height, out);
        if (!_gpuReady) {
            if (Error err = gpu->init())
                return err;
            _gpuReady = true;
        }
        gfx::Renderer3D *renderer = nullptr;
        if (Error err = gpu->init3D(width, height, renderer))
            return err;
        _renderers.push_back(std::make_unique<SavingRenderer>(
            *renderer,
            [this] {
                _last3D = getMillis();
                return !framesFolder.empty() && (!_saved || _last3D >= _lastSaved + everyMs);
            },
            [this](const Surface &frame) {
                _saved = true;
                _lastSaved = getMillis();
                save(frame, _lastSaved);
            }));
        out = _renderers.back().get();
        return Error::success();
    }
    bool pollEvent(Event &ev) override {
        if (gpu && _gpuReady) {
            // SDL's own (the window's), which the keys file stands in for.
            Event ignored;
            while (gpu->pollEvent(ignored)) {}
        }
        readKeys();
        saveWaiting();
        const std::lock_guard lock(_mutex);
        if (_events.empty() || _events.front().first > getMillis())
            return false;
        ev = _events.front().second;
        _events.pop_front();
        return true;
    }

    Error openUdp(uint16_t port, std::unique_ptr<net::UdpSocket> &out) override {
        std::string error;
        out = network ? net::openSocketsUdp(network, port, error) : nullptr;
        return out ? Error::success() : Error::fail(network ? error : "No network");
    }
    bool resolveHost(const std::string &host, uint32_t &ip) override { return net::resolveSystemHost(host, ip); }
    std::vector<uint32_t> broadcastAddresses() override {
        return network ? network->broadcasts() : std::vector<uint32_t>{};
    }
    std::shared_ptr<net::Sockets> sockets() override { return network; }

    /** Ask the game to end, as closing its window does. */
    void quit() {
        Event ev;
        ev.type = EventType::kQuit;
        const std::lock_guard lock(_mutex);
        _events.emplace_back(0, ev);
    }

private:
    // The lines added to the keys file since it was last read, each an
    // event or a few, a short while after the one before.
    void readKeys() {
        if (keysFile.empty())
            return;
        std::ifstream in(keysFile);
        in.seekg(std::streamoff(_keysRead));
        std::string line;
        while (std::getline(in, line)) {
            if (in.eof())
                break; // not finished yet
            _keysRead += line.size() + 1;
            add(line);
        }
    }
    void add(const std::string &line) {
        const std::lock_guard lock(_mutex);
        uint64_t at = std::max(getMillis(), _events.empty() ? 0 : _events.back().first + 150);
        Event ev;
        if (line.rfind("wait:", 0) == 0) {
            _waitUntil = at + uint64_t(std::atoi(line.c_str() + 5));
            return;
        }
        at = std::max(at, _waitUntil);
        if (line == "quit") {
            ev.type = EventType::kQuit;
            _events.emplace_back(at, ev);
        } else if (line.rfind("text:", 0) == 0) {
            ev.type = EventType::kTextInput;
            std::snprintf(ev.text, sizeof ev.text, "%s", line.c_str() + 5);
            _events.emplace_back(at, ev);
        } else if (int x = 0, y = 0; std::sscanf(line.c_str(), "click:%d,%d", &x, &y) == 2) {
            ev.mouseX = x;
            ev.mouseY = y;
            // How far too, for a game that reads the mouse's motion and
            // not where it is (NFS III's program, through DirectInput);
            // its cursor, wherever it was put (it moves it to each dialog),
            // is first pushed to the corner.
            ev.moveX = ev.moveY = -4096;
            ev.type = EventType::kMouseMove;
            _events.emplace_back(at, ev);
            at += 50;
            ev.moveX = float(x);
            ev.moveY = float(y);
            ev.type = EventType::kMouseMove;
            _events.emplace_back(at, ev);
            ev.moveX = ev.moveY = 0;
            ev.button = MouseButton::kLeft;
            ev.clicks = 1;
            ev.type = EventType::kMouseDown;
            _events.emplace_back(at + 50, ev);
            ev.type = EventType::kMouseUp;
            _events.emplace_back(at + 100, ev);
        } else if (const uint32_t k = keyNamed(line); k != key::kUnknown) {
            ev.key = k;
            ev.type = EventType::kKeyDown;
            _events.emplace_back(at, ev);
            ev.type = EventType::kKeyUp;
            _events.emplace_back(at + 80, ev);
        } else {
            std::fprintf(stderr, "keys: not a key: %s\n", line.c_str());
        }
    }
    // The screen as a PNG file named by the moment it was shown.
    void save(const Surface &s, uint64_t now) {
        image::Image img;
        img.w = s.w;
        img.h = s.h;
        img.rgba.resize(size_t(s.w) * size_t(s.h) * 4);
        for (int y = 0; y < s.h; y++) {
            const uint8_t *p = s.row(y);
            uint8_t *to = img.rgba.data() + size_t(y) * size_t(s.w) * 4;
            for (int x = 0; x < s.w; x++) {
                const Color c =
                    s.format == PixelFormat::kCLUT8 ? _palette[p[x]] : Color{p[x * 4], p[x * 4 + 1], p[x * 4 + 2]};
                to[x * 4] = c.r;
                to[x * 4 + 1] = c.g;
                to[x * 4 + 2] = c.b;
                to[x * 4 + 3] = 255;
            }
        }
        const std::vector<uint8_t> png = image::encodePng(img);
        char name[32];
        std::snprintf(name, sizeof name, "/frame%07llu.png", static_cast<unsigned long long>(now));
        std::ofstream(framesFolder.string() + name, std::ios::binary)
            .write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    }

    std::chrono::steady_clock::time_point _start;
    bool _gpuReady = false;
    // Each init3D's: the engine may keep the first while asking again.
    std::vector<std::unique_ptr<SavingRenderer>> _renderers;
    Color _palette[256] = {};
    bool _saved = false;
    uint64_t _lastSaved = 0;
    uint64_t _last3D = 0; // when a 3D frame last ended
    Surface _screen;      // the last 2D screen not yet saved
    bool _screenWaiting = false;
    std::mutex _mutex;
    std::deque<std::pair<uint64_t, Event>> _events;
    uint64_t _waitUntil = 0;
    size_t _keysRead = 0;
};

bool parseIp(const std::string &text, uint32_t &ip) {
    net::Address a;
    if (!net::parseAddress(text, 0, a))
        return false;
    ip = a.ip;
    return true;
}

int cmdRunCopy(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool run-copy <game folder> <scratch folder> [options]\n");
        return 1;
    }
    const std::filesystem::path game = argv[2];
    const std::filesystem::path scratch = argv[3];
    CopySystem sys;
    std::vector<std::string> mods;
    std::map<std::string, std::string> settings;
    std::vector<std::pair<std::filesystem::path, bool>> addOns;
    bool release = false;
    bool kept = false;
    bool runCode = false;
    uint32_t address = 0;
    std::vector<uint32_t> broadcasts;
    int seconds = 600;
    for (int i = 4; i < argc; i++) {
        const std::string a = argv[i];
        const bool more = i + 1 < argc;
        if (a == "-mod" && more)
            mods.emplace_back(argv[++i]);
        else if ((a == "-patch" || a == "-expansion") && more)
            addOns.emplace_back(argv[++i], a == "-expansion");
        else if (a == "-release")
            release = true;
        else if (a == "-kept")
            kept = true;
        else if (a == "-runcode")
            runCode = true;
        else if (a == "-gpu")
            sys.gpu = std::make_unique<SdlSystem>();
        else if (a == "-set" && more) {
            const std::string pair = argv[++i];
            const size_t eq = pair.find('=');
            if (eq == std::string::npos) {
                std::fprintf(stderr, "-set wants key=value: %s\n", pair.c_str());
                return 1;
            }
            settings[pair.substr(0, eq)] = pair.substr(eq + 1);
        } else if (a == "-netaddr" && more) {
            if (!parseIp(argv[++i], address)) {
                std::fprintf(stderr, "not an address: %s\n", argv[i]);
                return 1;
            }
        } else if (a == "-broadcast" && more) {
            uint32_t ip = 0;
            if (!parseIp(argv[++i], ip)) {
                std::fprintf(stderr, "not an address: %s\n", argv[i]);
                return 1;
            }
            broadcasts.push_back(ip);
        } else if (a == "-keysfile" && more)
            sys.keysFile = argv[++i];
        else if (a == "-frames" && more)
            sys.framesFolder = argv[++i];
        else if (a == "-every" && more)
            sys.everyMs = uint32_t(std::atoi(argv[++i]));
        else if (a == "-seconds" && more)
            seconds = std::atoi(argv[++i]);
        else {
            std::fprintf(stderr, "unknown option %s\n", a.c_str());
            return 1;
        }
    }
    if (address)
        sys.network = std::make_shared<net::BoundSockets>(net::systemSockets(), address, broadcasts);
    if (!sys.framesFolder.empty())
        std::filesystem::create_directories(sys.framesFolder);

    const auto found = detectGames(game);
    const MetaEngine *meta = found.empty() ? nullptr : findEngine(found[0].engineId);
    if (!meta) {
        std::fprintf(stderr, "No game in %s\n", game.string().c_str());
        return 1;
    }
    std::printf("game: %s %s %s\n", found[0].engineId.c_str(), found[0].gameId.c_str(), found[0].description.c_str());
    GameTarget target{found[0].description,
                      found[0].engineId,
                      found[0].gameId,
                      found[0].description,
                      game,
                      scratch / "saves",
                      settings,
                      {}};
    if (kept && (!mods.empty() || !addOns.empty())) {
        std::fprintf(stderr, "-kept starts the mods and layers kept before: no -mod, -patch or -expansion\n");
        return 1;
    }
    if (!release || !addOns.empty() || kept) {
        // Each mod a file of its own, so that copies given other mods play other files.
        ContentCheck check;
        check.runCode = runCode;
        Error err = check.open(scratch / "content", target, kept);
        for (const auto &[from, expansion] : addOns)
            if (!err)
                err = check.addAddOn(*meta, from, expansion);
        for (const std::string &name : mods)
            if (!err)
                err = check.addMod(name, {{"reluva-" + name + ".txt", "the " + name + " mod's"}}, true);
        GameTarget started;
        if (!err)
            err = release ? check.launchSafe(*meta, started) : check.launch(*meta, !mods.empty(), started);
        if (!err && release) {
            std::printf("official layers:");
            for (const OfficialContent &layer : started.official)
                std::printf(" %s", layer.id.c_str());
            std::printf("\n");
        }
        if (err) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        started.settings = settings;
        target = std::move(started);
    }
    std::printf("profile: %s, %zu mod(s); network at %s\n", release ? "none" : "a session", mods.size(),
                address ? net::Address{address, 0}.toString().c_str() : "none");
    std::fflush(stdout);
    // Asked to end when the time is up; a game that doesn't is ended.
    std::thread([&sys, seconds] {
        std::this_thread::sleep_for(std::chrono::seconds(seconds));
        sys.quit();
        std::this_thread::sleep_for(std::chrono::seconds(10));
        std::fflush(nullptr);
        std::_Exit(2);
    }).detach();
    const auto engine = meta->create(sys, target);
    const Error err = engine ? engine->run() : Error::fail("The engine can't be made");
    std::printf("result: %s; %d screens\n", err ? ("error: " + err.message).c_str() : "ok", sys.frames());
    std::fflush(nullptr);
    // The game's threads may still be running.
    std::_Exit(err ? 1 : 0);
}

// Share Identical Files over folders named, as the Mods window does over
// the content system's stores, with nothing of the launcher's around it.
int cmdShareFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool share-files <folder>...\n");
        return 1;
    }
    std::vector<std::filesystem::path> stores(argv + 2, argv + argc);
    ContentDedupReport report;
    if (Error err = dedupContentStores(stores, report)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::printf("shared identical files: %zu looked at, %zu shared (%llu bytes), %zu on a disk that can't share, "
                "%zu problems\n",
                report.files, report.shared, static_cast<unsigned long long>(report.bytes), report.unsupported,
                report.problems.size());
    for (const std::string &problem : report.problems)
        std::printf("  %s\n", problem.c_str());
    return report.problems.empty() ? 0 : 1;
}

const Commands kCommands(
    "",
    {{"share-files", "<folder>...",
      "let the identical files of the folders named (a content system's stores) share their disk blocks, as the "
      "Mods window's Share Identical Files does, where the disk can (Btrfs, XFS, APFS)",
      cmdShareFiles},
     {"run-copy",
      "<game folder> <scratch folder> [-mod name]... [-patch file] [-expansion folder] [-release] [-kept] [-runcode] [-gpu] [-set key=value]... [-netaddr a.b.c.d] "
      "[-broadcast a.b.c.d]... [-keysfile file] [-frames folder] [-every ms] [-seconds N]",
      "run one copy of a game as reluva starts it, without a window: a profile in the scratch folder with a "
      "mod for each -mod (none: an empty profile; -release: no profile), each -patch and -expansion kept as "
      "official layers as the launcher keeps them (-kept: those kept in the scratch folder before, with its profiles, as they are), the entry's settings, 3D with -gpu (SDL's, its window off screen: SDL_VIDEODRIVER=offscreen), the network "
      "kept to -netaddr with broadcasts to -broadcast; keys from a file as lines are added (enter, esc, up, "
      "a..., f1, text:abc, click:x,y, wait:ms, quit), the screen saved every -every ms as PNG files",
      cmdRunCopy}});

} // namespace

} // namespace reluva::tool
