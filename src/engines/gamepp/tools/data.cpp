// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Game++ commands for what the archives' files hold.

#include "common/headless_system.h"
#include "common/md5.h"
#include "common/stream.h"
#include "common/text.h"
#include "devtools/tool.h"
#include "engines/gamepp/detection.h"
#include "engines/gamepp/formats/maps.h"
#include "engines/gamepp/formats/model.h"
#include "engines/gamepp/formats/script_listing.h"
#include "engines/gamepp/formats/text.h"
#include "engines/gamepp/game_files.h"
#include "engines/gamepp/host/script_commands.h"
#include "engines/gamepp/pages/picture.h"
#include "engines/viewer.h"
#include "engines/viewer_registry.h"
#include "audio/wav.h"
#include "image/image.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva::tool;
using namespace reluva::gamepp;
using reluva::Error;
using reluva::text::format;

bool openGame(GameFiles &files, const char *folder) {
    const Error err = files.open(folder);
    if (err)
        std::fprintf(stderr, "%s: %s\n", folder, err.message.c_str());
    return !err;
}

// How many there are of what files of a kind hold, by name.
using Counts = std::map<std::string, uint64_t>;
using ReadFile = std::function<Error(const std::vector<uint8_t> &data, Counts &counts)>;

Error checkModel(const std::vector<uint8_t> &data, Counts &counts) {
    Model model;
    if (Error err = readModel(data, model))
        return err;
    counts["parts"] += model.parts.size();
    counts["joints"] += model.joints.size();
    for (const Model::VertexList &list : model.vertexLists)
        counts["vertices"] += list.vertices.size();
    for (const Model::PrimitiveList &list : model.primitiveLists)
        counts["triangles"] += list.triangles.size() / 3;
    return Error::success();
}

Error checkAnimation(const std::vector<uint8_t> &data, Counts &counts) {
    Animation animation;
    if (Error err = readAnimation(data, animation))
        return err;
    counts["frames"] += animation.frames.size();
    return Error::success();
}

Error checkScript(const std::vector<uint8_t> &data, Counts &counts) {
    Script script;
    if (Error err = readScript(data, script))
        return err;
    const ScriptReading reading = readingOf(script, {});
    counts["lines"] += reading.lines;
    counts["variables"] += script.variables.size();
    counts["messages"] += script.messages.size();
    counts["events"] += script.events.size();
    counts["threads"] += script.threads.size();
    return Error::success();
}

Error checkVisible(const std::vector<uint8_t> &data, Counts &counts) {
    VisibleMap map;
    if (Error err = readVisibleMap(data, map))
        return err;
    for (uint32_t cell = 0; cell < map.views.size(); ++cell)
        for (const VisibleMap::Run &run : map.view(cell))
            counts["cells seen"] += run.count;
    return Error::success();
}

// Every file whose contents are known read, by kind.
int cmdData(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool gamepp data <game folder>\n");
        return 2;
    }
    GameFiles files;
    if (!openGame(files, argv[2]))
        return 1;
    const auto picture = [](const std::vector<uint8_t> &data, Counts &counts) {
        reluva::image::Image image;
        const Error err = decodePicture(data, image);
        counts["pixels"] += err ? 0 : uint64_t(image.w) * uint64_t(image.h);
        return err;
    };
    const std::vector<std::pair<std::string, ReadFile>> kinds = {
        {".rto", checkModel},
        {".rta", checkAnimation},
        {".3dm",
         [](const auto &data, Counts &) {
             int32_t id = 0;
             return readModelId(data, id);
         }},
        {".3da",
         [](const auto &data, Counts &) {
             int32_t id = 0;
             return readModelId(data, id);
         }},
        {".hmp",
         [](const auto &data, Counts &counts) {
             HeightMap map;
             const Error err = readHeightMap(data, map);
             counts["points"] += map.heights.size();
             return err;
         }},
        {".gmp",
         [](const auto &data, Counts &counts) {
             GradeMap map;
             const Error err = readGradeMap(data, map);
             counts["points"] += map.grades.size();
             return err;
         }},
        {".vmp", checkVisible},
        {".foc",
         [](const auto &data, Counts &counts) {
             PassabilityMap map;
             const Error err = readPassabilityMap(data, map);
             counts["regions"] += map.regions.size();
             return err;
         }},
        {".fnt",
         [](const auto &data, Counts &) {
             GameFont font;
             return readFont(data, font);
         }},
        {".gtx",
         [](const auto &data, Counts &counts) {
             GameText text;
             const Error err = readText(data, text);
             counts["texts"] += text.entries.size();
             return err;
         }},
        {"/info.pro",
         [](const auto &data, Counts &) {
             Properties properties;
             return readProperties(data, properties);
         }},
        {"/enumset.pro",
         [](const auto &data, Counts &counts) {
             std::map<int32_t, std::string> options;
             const Error err = readEnumeration(data, options);
             counts["options"] += options.size();
             return err;
         }},
        {"/code.bin", checkScript},
        {".tga", picture},
        {".bmp", picture},
        {".wav",
         [](const auto &data, Counts &counts) {
             reluva::audio::Sound sound;
             const Error err = reluva::audio::decodeWav(data, sound);
             counts["samples"] += sound.samples.size();
             return err;
         }},
    };
    int failed = 0;
    std::vector<uint8_t> data;
    for (const auto &[extension, read] : kinds) {
        Counts counts;
        int good = 0;
        for (const std::string &name : files.withExtension(extension)) {
            Error err = files.main().read(name, data);
            if (!err)
                err = read(data, counts);
            if (err) {
                std::printf("%s: %s\n", name.c_str(), err.message.c_str());
                ++failed;
            }
            good += !err;
        }
        std::string holds;
        for (const auto &[what, n] : counts)
            holds += format(", %llu %s", static_cast<unsigned long long>(n), what.c_str());
        std::printf("%s: %d read%s\n", extension.c_str(), good, holds.c_str());
    }
    std::printf("%d not read\n", failed);
    return failed ? 1 : 0;
}

// An object's script as text; or for "-all", how much of every script can be.
int cmdScript(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool gamepp script <game folder> <object's folder>|-all [-numbers]\n"
                             "  e.g. script . \"I01M01/Tactics & Strategies/Ambush A Tactic\"\n");
        return 2;
    }
    GameFiles files;
    if (!openGame(files, argv[2]))
        return 1;
    ScriptWords words;
    words.enumerations = files.enumerations();
    if (argc < 5 || std::strcmp(argv[4], "-numbers") != 0)
        if (Error err = readScriptLibraries(argv[2], words.libraries))
            std::fprintf(stderr, "no names for the commands: %s\n", err.message.c_str());
    const bool all = std::strcmp(argv[3], "-all") == 0;
    std::vector<uint8_t> data;
    ScriptReading total;
    int failed = 0;
    reluva::Md5 md5;
    for (const std::string &name :
         all ? files.withExtension("/code.bin") : std::vector<std::string>{std::string(argv[3]) + "/code.bin"}) {
        Script script;
        Error err = files.main().read(name, data);
        if (!err)
            err = readScript(data, script);
        if (err) {
            std::fprintf(stderr, "%s: %s\n", name.c_str(), err.message.c_str());
            ++failed;
            continue;
        }
        for (const std::string &line : listScript(script, words)) {
            md5.update(line.data(), line.size());
            if (!all)
                std::printf("%s\n", line.c_str());
        }
        const ScriptReading reading = readingOf(script, words);
        total.lines += reading.lines;
        total.withUnknownWords += reading.withUnknownWords;
    }
    if (all)
        std::printf("%llu lines, %llu with words that aren't known, %d scripts not read; %s\n",
                    static_cast<unsigned long long>(total.lines),
                    static_cast<unsigned long long>(total.withUnknownWords), failed, md5.hexDigest().c_str());
    return failed ? 1 : 0;
}

// The first file of that extension with this in its name.
std::string named(const GameFiles &files, const char *extension, const std::string &part) {
    for (const std::string &name : files.withExtension(extension))
        if (reluva::text::toLower(name).find(reluva::text::toLower(part)) != std::string::npos)
            return name;
    return "";
}

bool savePicture(const std::filesystem::path &file, const reluva::Surface &screen) {
    reluva::image::Image picture;
    picture.w = screen.w;
    picture.h = screen.h;
    picture.rgba = screen.pixels;
    for (size_t i = 3; i < picture.rgba.size(); i += 4)
        picture.rgba[i] = 255;
    return reluva::writeFile(file, reluva::image::encodePng(picture));
}

int cmdPicture(int argc, char **argv) {
    if (argc < 5) {
        std::fprintf(stderr, "usage: reluva-tool gamepp picture <game folder> <model's name> <out.png> "
                             "[-animation name frame] [-turn degrees]\n");
        return 2;
    }
    GameFiles files;
    if (!openGame(files, argv[2]))
        return 1;
    std::string animationName;
    size_t frame = 0;
    float yaw = 0.6f;
    for (int i = 5; i < argc; ++i) {
        if (std::strcmp(argv[i], "-animation") == 0 && i + 2 < argc) {
            animationName = named(files, ".rta", argv[++i]);
            frame = size_t(std::max(0, std::atoi(argv[++i])));
        } else if (std::strcmp(argv[i], "-turn") == 0 && i + 1 < argc) {
            yaw = float(std::atof(argv[++i])) * 3.14159265f / 180;
        }
    }
    const std::string name = named(files, ".rto", argv[3]);
    std::vector<uint8_t> data;
    Model model;
    Error err = files.main().read(name, data);
    if (!err)
        err = readModel(data, model);
    Animation animation;
    if (!err && !animationName.empty()) {
        err = files.main().read(animationName, data);
        if (!err)
            err = readAnimation(data, animation);
    }
    if (err) {
        std::fprintf(stderr, "%s: %s\n", argv[3], err.message.c_str());
        return 1;
    }
    const std::vector<JointPose> pose =
        animation.frames.empty() ? poseOf(model, {})
                                 : poseOf(model, animation.frames[std::min(frame, animation.frames.size() - 1)]);
    const Extent extent = extentOf(model, pose);
    reluva::Surface screen;
    screen.create(960, 720, reluva::PixelFormat::kRGBA32);
    TextureStore textures(files);
    const reluva::soft3d::OrbitCamera camera(extent.centre, yaw, 0.35f, extent.radius * 2.6f, screen.w, screen.h);
    const size_t triangles = drawModel(screen, camera, model, pose, textures);
    std::printf("%s: %zu triangles, %zu joints, %.2f across\n", name.c_str(), triangles, model.joints.size(),
                double(extent.radius) * 2);
    for (const std::string &m : textures.missing())
        std::printf("missing texture: %s\n", m.c_str());
    return savePicture(argv[4], screen) ? 0 : 1;
}

// The keys of the "view" command by name; a letter is itself.
uint32_t keyNamed(const std::string &name) {
    namespace key = reluva::key;
    static const std::map<std::string, uint32_t> kNames = {
        {"tab", key::kTab},       {"left", key::kLeft},    {"right", key::kRight},      {"up", key::kUp},
        {"down", key::kDown},     {"home", key::kHome},    {"end", key::kEnd},          {"space", key::kSpace},
        {"pageup", key::kPageUp}, {"enter", key::kReturn}, {"pagedown", key::kPageDown}};
    const auto it = kNames.find(name);
    return it != kNames.end() ? it->second : name.size() == 1 ? uint32_t(uint8_t(name[0])) : key::kUnknown;
}

// A player for the data viewer: types each key, then looks at what it shows.
class ViewerKeys : public reluva::HeadlessSystem {
public:
    ViewerKeys(std::vector<std::string> keys, std::string folder) : _keys(std::move(keys)), _folder(std::move(folder)) {
        _keys.insert(_keys.begin(), "");
    }

    void updateScreen(const reluva::Surface &s) override {
        HeadlessSystem::updateScreen(s);
        // A moment for what moves.
        if (_next == 0 || getMillis() < _typed + 100 || _seen == _next)
            return;
        _seen = _next;
        const std::string &k = _keys[_next - 1];
        reluva::Md5 md5;
        md5.update(s.pixels.data(), s.pixels.size());
        std::printf("%2zu %-8s %s  %s\n", _next - 1, k.c_str(), md5.hexDigest().c_str(), title().c_str());
        if (!_folder.empty())
            _saved = savePicture(std::filesystem::path(_folder) / format("%02zu.png", _next - 1), s) && _saved;
    }
    bool pollEvent(reluva::Event &ev) override {
        if (_next > 0 && _seen != _next)
            return false;
        ev = reluva::Event();
        ev.type = reluva::EventType::kKeyDown;
        // Out of a name being typed, then out of the viewer.
        ev.key = _next < _keys.size() ? keyNamed(_keys[_next]) : reluva::key::kEscape;
        if (_next < _keys.size())
            ++_next;
        _typed = getMillis();
        return true;
    }
    bool saved() const { return _saved; }

private:
    std::vector<std::string> _keys;
    std::string _folder;
    size_t _next = 0;
    size_t _seen = 0;
    uint64_t _typed = 0;
    bool _saved = true;
};

int cmdView(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool gamepp view <game folder> <keys> [folder for pictures]\n"
                             "  e.g. view . tab,right,v,tab\n");
        return 2;
    }
    std::vector<std::string> keys;
    const std::string all = argv[3];
    for (size_t at = 0; at <= all.size();) {
        const size_t end = std::min(all.find(',', at), all.size());
        keys.push_back(all.substr(at, end - at));
        at = end + 1;
    }
    const reluva::MetaViewer *viewer = reluva::findViewer("gamepp");
    if (!viewer)
        return 1;
    reluva::GameTarget target;
    target.engineId = "gamepp";
    target.gameId = kGameId;
    target.description = "Force Commander";
    target.path = argv[2];
    ViewerKeys system(std::move(keys), argc > 4 ? argv[4] : "");
    const Error err = viewer->create(system, target)->run();
    if (err)
        std::fprintf(stderr, "%s\n", err.message.c_str());
    return err || !system.saved() ? 1 : 0;
}

const Commands kCommands(
    "gamepp",
    {
        {"data", "<game folder>", "read every file whose contents are known, and count what they hold", cmdData},
        {"script", "<game folder> <object's folder>|-all [-numbers]",
         "an object's script as text, or how much of all of them can be; the commands' names come from "
         "the game's program, run for a moment, unless -numbers",
         cmdScript},
        {"picture", "<game folder> <model's name> <out.png> [-animation name frame] [-turn degrees]",
         "a model drawn as the data viewer draws it", cmdPicture},
        {"view", "<game folder> <keys> [folder for pictures]",
         "the data viewer with these keys typed (tab,right,v): a checksum of the screen after each, "
         "and its picture",
         cmdView},
    });

} // namespace
