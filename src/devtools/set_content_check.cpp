// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "devtools/set_content_check.h"

#include "common/archive.h"
#include "common/headless_system.h"
#include "common/md5.h"

#include <array>
#include <cstdio>

namespace reluva::tool {

namespace {

// A System that presses the keys given and closes the window at the end,
// its clock moved by the game's waits and each screen by `frame`; the
// checksum of every screen.
class RunSystem : public HeadlessSystem {
public:
    RunSystem(const std::vector<std::pair<uint64_t, uint32_t>> &keys, uint64_t until, uint32_t frame,
              const Renderer3DMaker &renderer3D)
        : _frame(frame), _maker(renderer3D) {
        for (const auto &[at, code] : keys) {
            Event e;
            e.type = EventType::kKeyDown;
            e.key = code;
            _events.push_back({at, e});
            e.type = EventType::kKeyUp;
            _events.push_back({at + 50, e});
        }
        Event quit;
        quit.type = EventType::kQuit;
        _events.push_back({until, quit});
    }
    Error initGraphics(int w, int h, PixelFormat format) override {
        _in3D = false;
        return HeadlessSystem::initGraphics(w, h, format);
    }
    Error init3D(int w, int h, gfx::Renderer3D *&out) override {
        out = nullptr;
        if (!_maker)
            return System::init3D(w, h, out);
        _renderer = _maker(w, h);
        if (!_renderer)
            return Error::fail("3D rendering is not available");
        _renderer->captureNextFrame();
        _in3D = true;
        out = _renderer.get();
        return Error::success();
    }
    void setPalette(const Color *colors, int start, int count) override {
        for (int i = 0; i < count && start + i < int(_palette.size()); ++i)
            _palette[size_t(start + i)] = colors[i];
    }
    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        // In 3D the screen is the frame the renderer last finished; a call
        // with none since shows the one before again.
        if (_in3D && _renderer->takeCapture(_frame3D))
            _renderer->captureNextFrame();
        const std::vector<uint8_t> &pixels = _in3D ? _frame3D : s.pixels;
        Md5 one;
        one.update(pixels.data(), pixels.size());
        _screens.update(pixels.data(), pixels.size());
        // An 8-bit screen's colours are its palette's.
        if (!_in3D && s.format == PixelFormat::kCLUT8) {
            one.update(_palette.data(), sizeof(_palette));
            _screens.update(_palette.data(), sizeof(_palette));
        }
        _each.emplace_back(getMillis(), one.hexDigest());
        ++_shown;
        delayMillis(_frame);
    }
    bool pollEvent(Event &ev) override {
        if (_next < _events.size() && _events[_next].first <= getMillis()) {
            ev = _events[_next++].second;
            return true;
        }
        return false;
    }
    std::string screens() { return std::to_string(_shown) + " " + _screens.hexDigest(); }
    ScreenLog &each() { return _each; }

private:
    ScreenLog _each;
    std::vector<std::pair<uint64_t, Event>> _events;
    size_t _next = 0;
    Md5 _screens;
    int _shown = 0;
    uint32_t _frame;
    const Renderer3DMaker &_maker;
    std::unique_ptr<gfx::Renderer3D> _renderer;
    std::vector<uint8_t> _frame3D;
    bool _in3D = false;
    std::array<Color, 256> _palette{};
};

int runGame(const SetContentGame &game, const GameTarget &target, std::string *screens = nullptr,
            ScreenLog *each = nullptr) {
    std::string shown;
    uint64_t millis = 0;
    const Error err = runHeadless(*game.meta, target, game.keys, game.runMillis, game.frameMillis, &shown, &millis,
                                  each, game.renderer3D);
    std::printf("  %s; screens: %s, %.1f s\n", err ? ("error: " + err.message).c_str() : "ok", shown.c_str(),
                double(millis) / 1000);
    if (screens)
        *screens = shown;
    return err ? 1 : 0;
}

void fail(const Error &err) {
    std::fprintf(stderr, "%s\n", err.message.c_str());
}

// The game run with the mod of the file it shows enabled too, chosen for
// that file: the same screens as without a profile until it shows it,
// then not. The problems found.
int runShown(const SetContentGame &game, ContentCheck &check, const ScreenLog &none, const std::string &bytes,
             std::shared_ptr<const SearchSet> &set) {
    GameTarget target;
    ContentScriptFolders scripts;
    std::vector<std::string> printed;
    if (Error err = check.use("shown", true);
        err || (err = check.choose(game.shown, "shown")) || (err = check.launch(*game.meta, true, target)) ||
        (err = game.runScripts(target, scripts, printed)) || (err = game.mount(target.content.get(), scripts, set))) {
        fail(err);
        return 1;
    }
    int problems = 0;
    const FileDigests played = playedFiles(*set, problems);
    if (!played.count(game.shown) || played.at(game.shown) != digestBytes(bytes)) {
        std::printf("  the shown mod's %s isn't played\n", game.shown.c_str());
        ++problems;
    }
    std::printf("the game run with the shown mod too:\n");
    ScreenLog shown;
    problems += runGame(game, target, nullptr, &shown);
    const size_t at = firstChangedScreen(none, shown);
    if (at == shown.size()) {
        std::printf("  the same screens as without a profile: %s never shown changed\n", game.shown.c_str());
        ++problems;
    } else {
        std::printf(
            "  the same screens as without a profile to screen %zu; changed from screen %zu of %zu, at %.1f s\n", at,
            at + 1, shown.size(), double(shown[at].first) / 1000);
    }
    // Left so: what follows, safe mode, plays no profile.
    return problems;
}

} // namespace

Error runHeadless(const MetaEngine &meta, const GameTarget &target,
                  const std::vector<std::pair<uint64_t, uint32_t>> &keys, uint64_t millis, uint32_t frameMillis,
                  std::string *screens, uint64_t *ran, ScreenLog *each, const Renderer3DMaker &renderer3D) {
    RunSystem sys(keys, millis, frameMillis, renderer3D);
    const Error err = meta.create(sys, target)->run();
    if (screens)
        *screens = sys.screens();
    if (ran)
        *ran = sys.getMillis();
    if (each)
        *each = std::move(sys.each());
    return err;
}

size_t firstChangedScreen(const ScreenLog &base, const ScreenLog &changed) {
    for (size_t i = 0; i < changed.size(); ++i)
        if (i >= base.size() || base[i].second != changed[i].second)
            return i;
    return changed.size();
}

FileDigests playedFiles(const SearchSet &set, int &problems) {
    FileDigests out;
    std::vector<uint8_t> bytes;
    for (const std::string &name : set.list()) {
        const std::string key = normalizeArchiveName(name);
        // A file the release has damaged is compared as that: a profile
        // mustn't make it readable or not.
        const std::string digest =
            set.read(name, bytes) ? std::string("(unreadable)") : digestBytes(std::string(bytes.begin(), bytes.end()));
        if (!out.emplace(key, digest).second) {
            std::printf("  listed twice: %s\n", name.c_str());
            ++problems;
        }
    }
    return out;
}

int setContentCheck(const SetContentGame &game, const std::filesystem::path &scratch) {
    const std::filesystem::path &gameDir = game.base.path;
    const FileDigests installBefore = digestFiles(gameDir);
    std::printf("install: %zu files\n", installBefore.size());
    int problems = 0;

    std::shared_ptr<const SearchSet> set;
    if (Error err = game.mount(nullptr, {}, set)) {
        fail(err);
        return 1;
    }
    const FileDigests vanilla = playedFiles(*set, problems);
    std::printf("played without a profile: %zu files\n", vanilla.size());
    for (const auto &[name, digest] : vanilla)
        if (digest == "(unreadable)")
            std::printf("  the release's, unreadable: %s\n", name.c_str());
    // The test mod gives one of the game's files a line more; a rival mod,
    // enabled after it so above it, changes that file and another, but the
    // profile takes the first from the test mod and the second from the
    // game's own release (P6.1), so only the rival's own file is played.
    std::string replaced;
    std::string second;
    for (const auto &[name, digest] : vanilla) {
        if (digest == "(unreadable)")
            continue;
        if (replaced.empty() && game.replaceable(name))
            replaced = name;
        else if (second.empty() && name != replaced && name.find('/') != std::string::npos)
            second = name;
    }
    if (replaced.empty() || second.empty()) {
        std::fprintf(stderr, "no file for the test mod to replace\n");
        return 1;
    }
    std::vector<uint8_t> original;
    std::vector<uint8_t> secondBytes;
    set->read(replaced, original);
    set->read(second, secondBytes);
    const std::string modded = std::string(original.begin(), original.end()) + "\r\n";
    const std::string marker = "RELUVA-UNUSED-MOD-MARKER";
    std::printf("the test mod replaces %s\n", replaced.c_str());
    std::printf("a rival mod above it replaces %s too, and %s\n", replaced.c_str(), second.c_str());
    // A mod above them both has a script (P6.8), which reads the two files
    // as they are under its mod and writes one saying how long they were.
    const std::string script = "-- reluva-script 1\n-- level content\nfunction build()\n"
                               "    local tuned = reluva.read('" +
                               replaced + "')\n    local other = reluva.read('" + second +
                               "')\n"
                               "    reluva.write('reluva-script.txt', 'written by a script from ' .. #tuned .. ' and ' "
                               ".. #other .. ' bytes')\nend\n";
    const std::string scriptFile = "written by a script from " + std::to_string(modded.size()) + " and " +
                                   std::to_string(secondBytes.size()) + " bytes";

    ContentCheck check;
    check.runCode = true;
    const std::optional<ContentLayout> layout = game.meta->contentLayout(game.base);
    // The test mod as a player's package: in a folder of its own with a
    // readme, laid out by the game's layout, which leaves the folder out
    // and keeps the readme in the mod's Readme folder.
    const std::string wrap = "Reluva Test Mod/";
    if (Error err = check.open(scratch, game.base);
        err ||
        (err = check.addPackage("test",
                                {{wrap + replaced, modded},
                                 {wrap + "reluva-check.ini", "added by the test mod"},
                                 {wrap + "readme.txt", "the test mod's readme"}},
                                true, layout ? &*layout : nullptr)) ||
        (err = check.addMod("rival", {{replaced, marker}, {second, marker}, {"reluva-rival.txt", "the rival's own"}},
                            true)) ||
        (err = check.choose(replaced, "test")) || (err = check.choose(second, "")) ||
        // Code runs only from a mod with a version.
        (err = check.addMod(
             "scripted",
             {{"reluva.mod.ini", "[mod]\nschema=1\nname=Scripted\nversion=1\n"}, {"reluva.mod.lua", script}}, true)) ||
        (err = check.addMod("unused", {{replaced, marker}, {"reluva-unused.txt", marker}}, false))) {
        fail(err);
        return 1;
    }
    // The file the game shows, changed, in a mod of its own: unused until
    // the test mod's run is done.
    std::string shownBytes;
    if (!game.shown.empty()) {
        std::vector<uint8_t> bytes;
        if (!vanilla.count(game.shown) || set->read(game.shown, bytes)) {
            std::fprintf(stderr, "the game has no %s to show changed\n", game.shown.c_str());
            return 1;
        }
        shownBytes = game.showChanged(std::string(bytes.begin(), bytes.end()));
        if (Error err = check.addMod("shown", {{game.shown, shownBytes}}, false)) {
            fail(err);
            return 1;
        }
        std::printf("a mod of the file the game shows: %s, changed\n", game.shown.c_str());
    }
    const FileDigests modsBefore = digestFiles(scratch / "mods");
    const FileDigests packageBefore = digestFiles(check.modFolder("test"));
    ScreenLog noneScreens;
    for (const bool withMod : {false, true}) {
        GameTarget target;
        if (Error err = check.launch(*game.meta, withMod, target)) {
            fail(err);
            return 1;
        }
        ContentScriptFolders scripts;
        std::vector<std::string> printed;
        if (Error err = game.runScripts(target, scripts, printed);
            err || (err = game.mount(target.content.get(), scripts, set))) {
            fail(err);
            return 1;
        }
        if (target.content->approvedScripts().size() != (withMod ? 1u : 0u) || scripts.size() != (withMod ? 1u : 0u)) {
            std::printf("  %zu script(s) agreed to, %zu wrote files\n", target.content->approvedScripts().size(),
                        scripts.size());
            ++problems;
        }
        const FileDigests played = playedFiles(*set, problems);
        if (!withMod) {
            problems += compareDigests(vanilla, played, "played with an empty profile, against none");
            std::string none;
            std::string empty;
            std::printf("the game run without a profile:\n");
            GameTarget plain = game.base;
            plain.savePath = scratch / "plain";
            problems += runGame(game, plain, &none, &noneScreens);
            std::printf("the game run with an empty profile:\n");
            problems += runGame(game, target, &empty);
            if (none != empty) {
                std::printf("  not the same screens\n");
                ++problems;
            }
            continue;
        }
        problems += compareDigests(vanilla, played, "played with the test mod, against none",
                                   {replaced, "reluva-check.ini", "readme/reluva test mod/readme.txt",
                                    "reluva-rival.txt", "reluva.mod.lua", "reluva-script.txt"});
        if (played.count(replaced) == 0 || played.at(replaced) != digestBytes(modded) ||
            played.count("reluva-check.ini") == 0 || played.count("readme/reluva test mod/readme.txt") == 0) {
            std::printf("  the test mod's files aren't played: %s\n", replaced.c_str());
            ++problems;
        }
        if (played.count("reluva-script.txt") == 0 || played.at("reluva-script.txt") != digestBytes(scriptFile)) {
            std::printf("  the script's file isn't played as expected\n");
            ++problems;
        }
        if (played.count("reluva-rival.txt") == 0 || played.count("reluva-unused.txt") != 0) {
            std::printf("  the rival's own file isn't played, or the unused mod's is\n");
            ++problems;
        }
        std::printf("the game run with the test mod:\n");
        ScreenLog modded;
        problems += runGame(game, target, nullptr, &modded);
        // None of their files is one the game shows.
        if (const size_t at = firstChangedScreen(noneScreens, modded); at < modded.size()) {
            std::printf("  not the screens without a profile, from screen %zu, at %.1f s\n", at + 1,
                        double(modded[at].first) / 1000);
            ++problems;
        }
        if (!game.shown.empty())
            problems += runShown(game, check, noneScreens, shownBytes, set);
        const FileDigests written = digestFiles(scratch / "saves");
        std::printf("written by the launches and the runs: %zu files\n", written.size());
        for (const auto &[name, digest] : written) {
            const auto within = (scratch / "saves" / name).lexically_relative(target.savePath);
            if (within.empty() || *within.begin() == "..") {
                std::printf("  written outside the profile's folder: %s\n", name.c_str());
                ++problems;
            } else {
                // Within its folder, whose name (the profile's ID) differs each time.
                std::printf("  the profile's %s\n", within.generic_string().c_str());
            }
        }
    }
    // Safe mode, the modded profile selected: what no profile plays, the
    // game's own save folder, and the profile left as it was (P6.2).
    {
        if (Error err = check.select(true)) {
            fail(err);
            return 1;
        }
        const FileDigests dataBefore = digestFiles(check.dataFolder());
        GameTarget target;
        if (Error err = check.launchSafe(*game.meta, target)) {
            fail(err);
            return 1;
        }
        if (Error err = game.mount(target.content.get(), {}, set)) {
            fail(err);
            return 1;
        }
        problems += compareDigests(vanilla, playedFiles(*set, problems), "played in safe mode, against none");
        if (target.content || target.savePath != sharedSavePath(target) || !target.official.empty()) {
            std::printf("  safe mode isn't the game without a profile: %s\n", target.savePath.string().c_str());
            ++problems;
        }
        problems += compareDigests(dataBefore, digestFiles(check.dataFolder()), "the content system after safe mode");
    }
    problems += compareDigests(modsBefore, digestFiles(scratch / "mods"), "the mods after");
    problems += compareDigests(packageBefore, digestFiles(check.modFolder("test")), "the package's mod after");
    problems += compareDigests(installBefore, digestFiles(gameDir), "the install after");
    std::printf("content check: %d problem(s)\n", problems);
    return problems;
}

} // namespace reluva::tool
