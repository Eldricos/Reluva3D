// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The pages' shared drawing and settings.

#include "engines/idtech3/client/page.h"

#include "graphics/font.h"
#include "common/fs.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <chrono>
#include "common/log.h"

namespace reluva::idtech3 {

void Page::clear(uint8_t r, uint8_t g, uint8_t b) {
    fill(0, 0, _ctx.screen.w, _ctx.screen.h, r, g, b);
}

void Page::fill(int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b) {
    Surface &s = _ctx.screen;
    const int x0 = std::max(x, 0);
    const int y0 = std::max(y, 0);
    const int x1 = std::min(x + w, s.w);
    const int y1 = std::min(y + h, s.h);
    for (int yy = y0; yy < y1; ++yy) {
        uint8_t *p = s.row(yy) + x0 * 4;
        for (int xx = x0; xx < x1; ++xx, p += 4) {
            p[0] = r;
            p[1] = g;
            p[2] = b;
            p[3] = 255;
        }
    }
}

void Page::text(int x, int y, const std::string &s, Color c) {
    font::drawText(_ctx.screen, x, y, s, c);
}

void Page::setTitle(const std::string &detail) {
    // With the mod played, if any.
    _ctx.sys.setWindowTitle(std::string("Reluva - ") + _ctx.game.name +
                            (_ctx.gameDir.empty() ? "" : " (" + _ctx.gameDir + ")") + " - " + name() + ": " + detail);
}

namespace {
constexpr const char *kConfigName = "reluva.cfg";
constexpr const char *kSpConfigName = "reluva-sp.cfg";

bool readConfigSnapshot(const std::filesystem::path &path, bool &exists, std::string &bytes) {
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(path, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        return false;
    exists = std::filesystem::exists(status);
    bytes.clear();
    if (!exists)
        return true;
    if (!std::filesystem::is_regular_file(status))
        return false;
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    bytes.assign(std::istreambuf_iterator<char>(in), {});
    return !in.bad();
}

} // namespace

void loadConfig(PageContext &ctx, bool singlePlayer) {
    ctx.configSnapshotPath = ctx.savePath / (singlePlayer ? kSpConfigName : kConfigName);
    ctx.configSnapshotValid =
        !ctx.savePath.empty() &&
        readConfigSnapshot(ctx.configSnapshotPath, ctx.configSnapshotExists, ctx.configSnapshotBytes);
    auto readFile = [&](const std::string &name, std::string &out) {
        // The player's own files first, then the game's.
        if (!ctx.savePath.empty()) {
            std::ifstream in(ctx.savePath / name, std::ios::binary);
            if (in) {
                out.assign(std::istreambuf_iterator<char>(in), {});
                return true;
            }
        }
        std::vector<uint8_t> data;
        if (ctx.files.read(name, data))
            return false;
        out.assign(data.begin(), data.end());
        return true;
    };
    // The engine's own settings, which its config file keeps (Archive)
    // like the game code's: the menus show and change them.
    static const char *const kEngineCvars[][2] = {
        // Video.
        {"r_mode", "5"},
        {"r_fullscreen", "0"},
        {"r_customwidth", "1600"},
        {"r_customheight", "1024"},
        {"r_picmip", "0"},
        {"r_texturemode", "GL_LINEAR_MIPMAP_NEAREST"},
        {"r_vertexLight", "0"},
        {"r_subdivisions", "4"},
        {"r_lodbias", "0"},
        {"r_fastsky", "0"},
        {"r_gamma", "1"},
        {"r_dynamiclight", "1"},
        {"r_ext_texture_filter_anisotropic", "0"},
        {"r_lowEndVideo", "0"},
        {"r_glDriver", "opengl32"},
        {"r_allowExtensions", "1"},
        {"r_colorbits", "32"},
        {"r_texturebits", "32"},
        {"r_ext_compress_textures", "0"},
        // Input.
        {"sensitivity", "5"},
        {"m_pitch", "0.022"},
        {"m_yaw", "0.022"},
        {"m_filter", "0"},
        {"cl_freelook", "1"},
        {"cl_run", "1"},
        {"cl_yawspeed", "140"},
        {"cl_pitchspeed", "140"},
        {"cl_anglespeedkey", "1.5"},
        // Sound.
        {"s_volume", "0.8"},
        {"s_musicvolume", "0.25"},
    };
    // The game's own first: where it gives an engine setting another
    // default (Jedi Outcast's video settings), that one stands.
    // (The server's are multiplayer's.)
    if (!singlePlayer)
        for (const GameInfo::StartCvar &c : ctx.game.serverCvars)
            ctx.cvars.create(c.name, c.value, c.flags);
    for (const GameInfo::StartCvar &c : ctx.game.clientCvars)
        ctx.cvars.create(c.name, c.value, c.flags);
    for (const auto &[name, value] : kEngineCvars)
        ctx.cvars.create(name, value, CvarStore::kArchive);
    std::string text;
    std::vector<uint8_t> data;
    if (!ctx.files.read(singlePlayer ? ctx.game.spDefaultConfig : ctx.game.defaultConfig, data))
        ctx.bindings.execute(std::string(data.begin(), data.end()), ctx.cvars, nullptr, readFile);
    bool ownSettings = false; // the player's file, even one without bindings
    if (ctx.configSnapshotValid && ctx.configSnapshotExists) {
        text = ctx.configSnapshotBytes;
        ownSettings = !text.empty();
        ctx.bindings.execute(text, ctx.cvars, nullptr, readFile);
    }
    // Then autoexec.cfg, as each game's engine runs it (jk2mp.exe at 0x429acf).
    if (readFile("autoexec.cfg", text))
        ctx.bindings.execute(text, ctx.cvars, nullptr, readFile);
    if (ctx.bindings.empty() && !ownSettings) {
        // No default config: the usual keys, so there's something to play with.
        ctx.bindings.execute("bind w +forward; bind s +back; bind a +moveleft; bind d +moveright;"
                             "bind SPACE +moveup; bind c +movedown; bind MOUSE1 +attack; bind MOUSE2 +altattack;"
                             "bind MWHEELUP weapprev; bind MWHEELDOWN weapnext; bind SHIFT +speed;"
                             "bind 1 \"weapon 1\"; bind 2 \"weapon 2\"; bind 3 \"weapon 3\"; bind 4 \"weapon 4\";"
                             "bind 5 \"weapon 5\"; bind 6 \"weapon 6\"; bind 7 \"weapon 7\"; bind 8 \"weapon 8\";"
                             "bind 9 \"weapon 9\"",
                             ctx.cvars);
    }
    ctx.bindings.changed = false;
}

float brightness(const PageContext &ctx) {
    const CvarStore::Cvar *gamma = ctx.cvars.find("r_gamma");
    return gamma ? std::clamp(ctx.cvars.value("r_gamma"), 0.5f, 3.0f) : 1.0f;
}

VideoSettings videoSettings(const CvarStore &c) {
    VideoSettings v;
    auto integer = [&](const char *name, int fallback) { return c.find(name) ? c.integer(name) : fallback; };
    // r_mode: Quake III's list of sizes; -1 the custom size.
    static const int kModes[][2] = {{320, 240},  {400, 300},  {512, 384},   {640, 480},   {800, 600},   {960, 720},
                                    {1024, 768}, {1152, 864}, {1280, 1024}, {1600, 1200}, {2048, 1536}, {856, 480}};
    if (c.find("r_mode")) {
        const int mode = c.integer("r_mode");
        if (mode == -1) {
            v.width = std::clamp(integer("r_customwidth", 1600), 320, 7680);
            v.height = std::clamp(integer("r_customheight", 1024), 240, 4320);
        } else if (mode >= 0 && mode < int(std::size(kModes))) {
            v.width = kModes[mode][0];
            v.height = kModes[mode][1];
        }
    }
    v.fullscreen = integer("r_fullscreen", 0) != 0;
    v.picmip = std::clamp(integer("r_picmip", 0), 0, 4);
    if (c.find("r_texturemode")) {
        std::string mode = c.string("r_texturemode");
        for (char &ch : mode)
            ch = char(std::toupper(static_cast<unsigned char>(ch)));
        // GL_<filter>[_MIPMAP_<between levels>]
        v.nearest = mode.rfind("GL_NEAREST", 0) == 0;
        v.mipmaps = mode.find("MIPMAP") != std::string::npos;
        v.mipNearest = mode.size() >= 8 && mode.compare(mode.size() - 8, 8, "_NEAREST") == 0;
    }
    v.anisotropic = integer("r_ext_texture_filter_anisotropic", 0) != 0;
    v.vertexLight = integer("r_vertexLight", 0) != 0;
    if (c.find("r_subdivisions"))
        v.subdivisions = std::clamp(c.value("r_subdivisions"), 1.0f, 80.0f);
    v.lodBias = std::clamp(integer("r_lodBias", 0), 0, 2);
    v.fastSky = integer("r_fastsky", 0) != 0;
    return v;
}

void applyVideoSettings(const VideoSettings &v, ShaderCache &shaders, WorldRenderer *world, ModelCache *models) {
    shaders.setTextureOptions({v.picmip, v.nearest, v.mipmaps, v.mipNearest, v.anisotropic});
    if (world)
        world->setOptions(v.vertexLight, v.subdivisions, v.fastSky);
    if (models)
        models->setLodBias(v.lodBias);
}

bool nativeConfigUnchanged(const PageContext &ctx) {
    bool exists = false;
    std::string bytes;
    const auto path = ctx.savePath / kConfigName;
    return ctx.configSnapshotValid && ctx.configSnapshotPath == path && readConfigSnapshot(path, exists, bytes) &&
           exists == ctx.configSnapshotExists && bytes == ctx.configSnapshotBytes;
}

bool saveConfig(PageContext &ctx, bool singlePlayer) {
    if (ctx.savePath.empty())
        return false;
    std::string text = "// Reluva's settings for this game: key bindings and kept settings\n";
    text += ctx.bindings.write();
    for (const CvarStore::Cvar &cv : ctx.cvars.all())
        if (cv.flags & CvarStore::kArchive)
            text += "seta " + cv.name + " \"" + (cv.hasLatched ? cv.latched : cv.value) + "\"\n";
    const auto path = ctx.savePath / (singlePlayer ? kSpConfigName : kConfigName);
    if (!ctx.configSnapshotValid || ctx.configSnapshotPath != path ||
        !saveConfigFile(path, text, ctx.configSnapshotExists, ctx.configSnapshotBytes))
        return false;
    ctx.bindings.changed = false;
    return true;
}

bool saveConfigFile(const std::filesystem::path &path, const std::string &text, bool &expectedExists,
                    std::string &expectedBytes) {
    auto unchanged = [&] {
        bool exists = false;
        std::string bytes;
        return readConfigSnapshot(path, exists, bytes) && exists == expectedExists && bytes == expectedBytes;
    };
    if (!unchanged()) {
        log::warning("Native configuration changed externally or could not be read; refusing to overwrite");
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec)
        return false;
    const auto staging =
        path.string() + ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    if (!std::filesystem::create_directory(staging, ec))
        return false;
    const auto temp = std::filesystem::path(staging) / "config.cfg";
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    out << text;
    out.close();
    if (!out || !unchanged()) {
        std::filesystem::remove(temp, ec);
        std::filesystem::remove(staging, ec);
        log::warning("Cannot save id Tech 3 configuration or file changed during save");
        return false;
    }
    std::filesystem::rename(temp, path, ec);
    if (ec) {
        std::filesystem::remove(temp, ec);
        std::filesystem::remove(staging, ec);
        log::warning("Cannot replace id Tech 3 configuration");
        return false;
    }
    std::filesystem::remove(staging, ec);
    expectedBytes = text;
    expectedExists = true;
    return true;
}

std::vector<uint32_t> decodeUtf8(const char *s) {
    std::vector<uint32_t> out;
    for (size_t i = 0; s[i];) {
        const auto c = static_cast<unsigned char>(s[i]);
        const int extra = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
        if (extra < 0) {
            ++i;
            continue;
        }
        uint32_t cp = extra == 0 ? c : c & (0x3f >> extra);
        size_t j = 1;
        for (; j <= size_t(extra) && (static_cast<unsigned char>(s[i + j]) >> 6) == 2; ++j)
            cp = (cp << 6) | (static_cast<unsigned char>(s[i + j]) & 0x3f);
        if (j == size_t(extra) + 1)
            out.push_back(cp);
        i += j;
    }
    return out;
}

} // namespace reluva::idtech3
