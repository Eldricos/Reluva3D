// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's StarCraft commands for what's in the game's archives and
// maps (docs/engines/starcraft/REVERSE_ENGINEERING.md, The tools).

#include "common/fs.h"
#include "common/mpq.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/starcraft/formats/data_table.h"
#include "engines/starcraft/formats/dialog.h"
#include "engines/starcraft/formats/game_files.h"
#include "engines/starcraft/formats/overlay.h"
#include "engines/starcraft/formats/pictures.h"
#include "engines/starcraft/formats/scenario.h"
#include "engines/starcraft/formats/scripts.h"
#include "engines/starcraft/formats/tileset.h"
#include "engines/starcraft/formats/trigger.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::starcraft;
using tool::Bytes;

int fail(const std::string &why) {
    std::fprintf(stderr, "%s\n", why.c_str());
    return 1;
}

/** A command's arguments, with "-disc <INSTALL.EXE>" and flags taken out. */
struct Arguments {
    std::vector<std::string> plain;
    std::filesystem::path disc;
    bool walk = false;

    Arguments(int argc, char **argv) {
        for (int i = 2; i < argc; ++i) {
            const std::string text = argv[i];
            if (text == "-disc" && i + 1 < argc)
                disc = argv[++i];
            else if (text == "-walk")
                walk = true;
            else
                plain.push_back(text);
        }
    }
};

int usage(const char *text) {
    std::fprintf(stderr, "usage: reluva-tool starcraft %s\n", text);
    return 2;
}

/** The archives of a game's folder, or the one archive `path` is. */
Error openArchives(const Arguments &arguments, GameFiles &game, MpqArchive &one,
                   std::vector<const MpqArchive *> &archives) {
    const std::filesystem::path path = arguments.plain[0];
    if (!std::filesystem::is_directory(path)) {
        archives = {&one};
        return one.open(path);
    }
    if (Error err = game.open(path, arguments.disc))
        return err;
    for (const MpqArchive &archive : game.archives())
        archives.push_back(&archive);
    return Error::success();
}

int cmdList(int argc, char **argv) {
    const Arguments arguments(argc, argv);
    if (arguments.plain.size() != 1)
        return usage("list <game folder or archive> [-disc <INSTALL.EXE>]");
    GameFiles game;
    MpqArchive one;
    std::vector<const MpqArchive *> archives;
    if (Error err = openArchives(arguments, game, one, archives))
        return fail(err.message);
    for (const MpqArchive *archive : archives) {
        const std::vector<std::string> names = archive->list();
        size_t named = 0;
        for (const std::string &name : names)
            named += archive->languages(name).size();
        std::printf("%s: %zu files, %zu of them named\n", archive->describe().c_str(), archive->fileCount(), named);
        for (const std::string &name : names) {
            MpqArchive::Entry entry;
            const bool neutral = archive->stat(name, entry);
            std::string languages;
            for (const uint16_t language : archive->languages(name))
                if (language != 0) {
                    char text[8];
                    std::snprintf(text, sizeof(text), " %x", language);
                    languages += text;
                }
            std::printf("%10u %10u  %s%s%s\n", entry.size, entry.packedSize, name.c_str(),
                        neutral ? "" : " (not neutral)", languages.empty() ? "" : (" also in" + languages).c_str());
        }
    }
    return 0;
}

int cmdExtract(int argc, char **argv) {
    const Arguments arguments(argc, argv);
    if (arguments.plain.size() != 3)
        return usage("extract <game folder or archive> <name> <file to write> [-disc <INSTALL.EXE>]");
    const std::string &name = arguments.plain[1];
    if (isPlayersOwn(name))
        return fail(name + " holds data made from the player's CD key, and isn't copied");
    GameFiles game;
    MpqArchive one;
    std::vector<const MpqArchive *> archives;
    if (Error err = openArchives(arguments, game, one, archives))
        return fail(err.message);
    for (const MpqArchive *archive : archives)
        if (archive->has(name)) {
            Bytes data;
            if (Error err = archive->read(name, data))
                return fail(err.message);
            return writeFile(arguments.plain[2], data) ? 0 : fail("Couldn't write " + arguments.plain[2]);
        }
    return fail(name + " isn't there");
}

/** Opens the game and reads one file of it. */
Error openAndRead(const Arguments &arguments, const std::string &name, GameFiles &game, Bytes &data) {
    if (isPlayersOwn(name))
        return Error::fail(name + " holds data made from the player's CD key, and isn't shown");
    if (Error err = game.open(arguments.plain[0], arguments.disc))
        return err;
    return game.read(name, data);
}

int writePng(const image::Image &picture, const std::string &path) {
    std::printf("%s: %d x %d\n", path.c_str(), picture.w, picture.h);
    return writeFile(path, image::encodePng(picture)) ? 0 : fail("Couldn't write " + path);
}

/** A palette from a .pcx or a .wpe. */
Error readPalette(const GameFiles &game, const std::string &name, Palette &palette) {
    Bytes data;
    if (Error err = game.read(name, data))
        return err;
    if (tool::extensionOf(fs::toLower(name)) == ".wpe")
        return readWpe(data, palette);
    IndexedImage unused;
    return readPcx(data, unused, palette);
}

/** Copies a picture into a bigger one, where it fits. */
void place(const IndexedImage &from, IndexedImage &to, int x, int y) {
    for (int row = 0; row < from.h; ++row)
        std::copy_n(from.pixels.begin() + long(row) * from.w, from.w, to.pixels.begin() + long(y + row) * to.w + x);
}

int cmdPicture(int argc, char **argv) {
    const Arguments arguments(argc, argv);
    if (arguments.plain.size() != 3 && arguments.plain.size() != 4)
        return usage("picture <game folder> <name> <.png to write> [<.pcx or .wpe with its palette>] "
                     "[-disc <INSTALL.EXE>]");
    const std::string &name = arguments.plain[1];
    GameFiles game;
    Bytes data;
    if (Error err = openAndRead(arguments, name, game, data))
        return fail(err.message);
    IndexedImage picture;
    Palette palette = {};
    const std::string extension = tool::extensionOf(fs::toLower(name));
    if (extension == ".pcx") {
        if (Error err = readPcx(data, picture, palette))
            return fail(name + ": " + err.message);
    } else if (extension == ".grp") {
        Grp grp;
        if (Error err = grp.open(data))
            return fail(name + ": " + err.message);
        // Units' frames come in rows of 17 directions.
        constexpr int kAcross = 17;
        const int down = (int(grp.frames()) + kAcross - 1) / kAcross;
        const int across = std::min(kAcross, int(grp.frames()));
        picture = {grp.width() * across, grp.height() * down, {}};
        picture.pixels.resize(size_t(picture.w) * size_t(picture.h));
        for (size_t i = 0; i < grp.frames(); ++i)
            place(grp.frame(i), picture, int(i) % kAcross * grp.width(), int(i) / kAcross * grp.height());
    } else {
        return fail(name + " isn't a .pcx or a .grp");
    }
    if (arguments.plain.size() == 4 || extension == ".grp") {
        const std::string from = arguments.plain.size() == 4 ? arguments.plain[3] : "tileset/jungle.wpe";
        if (Error err = readPalette(game, from, palette))
            return fail(from + ": " + err.message);
    }
    return writePng(colour(picture, palette, extension == ".grp"), arguments.plain[2]);
}

ReadFile reader(const GameFiles &game) {
    return [&game](const std::string &name, Bytes &out) { return game.read(name, out); };
}

int cmdTerrain(int argc, char **argv) {
    const Arguments arguments(argc, argv);
    if (arguments.plain.size() != 3)
        return usage("terrain <game folder> <badlands, platform, install, ashworld or jungle> <.png to write>");
    GameFiles game;
    Tileset tileset;
    if (Error err = game.open(arguments.plain[0]))
        return fail(err.message);
    if (Error err = tileset.open(arguments.plain[1], reader(game)))
        return fail(err.message);
    // Two groups to a row.
    constexpr int kAcross = 32;
    const int tiles = int(tileset.groups()) * 16;
    IndexedImage picture = {kAcross * Tileset::kTilePixels, (tiles + kAcross - 1) / kAcross * Tileset::kTilePixels, {}};
    picture.pixels.resize(size_t(picture.w) * size_t(picture.h));
    for (int i = 0; i < tiles; ++i)
        tileset.draw(uint16_t(i), picture, i % kAcross * Tileset::kTilePixels, i / kAcross * Tileset::kTilePixels);
    return writePng(colour(picture, tileset.palette()), arguments.plain[2]);
}

/** A map from its own file, or from the game's archives (a campaign's). */
Error readMap(const GameFiles &game, const std::string &name, Scenario &map) {
    Bytes data;
    if (std::filesystem::is_regular_file(name)) {
        MpqArchive archive;
        if (Error err = archive.open(name))
            return err;
        if (Error err = archive.read("staredit/scenario.chk", data))
            return err;
    } else if (Error err = game.read(name + "/staredit/scenario.chk", data)) {
        return err;
    }
    return map.open(data);
}

/** The picture of a map's ground, 32 pixels to a tile, with what can't be walked on darkened if `walk`. */
image::Image drawMap(const Scenario &map, const Tileset &tileset, bool walk) {
    IndexedImage ground = {map.width * Tileset::kTilePixels, map.height * Tileset::kTilePixels, {}};
    ground.pixels.resize(size_t(ground.w) * size_t(ground.h));
    for (int i = 0; i < int(map.tiles.size()); ++i)
        tileset.draw(map.tiles[size_t(i)], ground, i % map.width * Tileset::kTilePixels,
                     i / map.width * Tileset::kTilePixels);
    image::Image picture = colour(ground, tileset.palette());
    for (int y = 0; walk && y < picture.h; ++y)
        for (int x = 0; x < picture.w; ++x) {
            const uint16_t tile = map.tiles[size_t(y / 32 * map.width + x / 32)];
            if (!(tileset.square(tile, y % 32 / 8 * 4 + x % 32 / 8) & Tileset::kWalkable))
                std::for_each_n(picture.pixel(x, y), 3, [](uint8_t &part) { part = uint8_t(part / 4); });
        }
    // The units, as squares of a colour for each player.
    static const uint8_t kColours[][3] = {{255, 0, 0},   {0, 90, 255},  {0, 220, 180},   {170, 60, 220},
                                          {255, 140, 0}, {130, 70, 20}, {255, 255, 255}, {255, 255, 0}};
    static const uint8_t kNeutralColour[] = {0, 255, 255};
    for (const Scenario::Unit &unit : map.units)
        for (int y = std::max(0, unit.y - 12); y < std::min(picture.h, unit.y + 12); ++y)
            for (int x = std::max(0, unit.x - 12); x < std::min(picture.w, unit.x + 12); ++x)
                std::copy_n(unit.player < 8 ? kColours[unit.player] : kNeutralColour, 3, picture.pixel(x, y));
    return picture;
}

int cmdMap(int argc, char **argv) {
    const Arguments arguments(argc, argv);
    if (arguments.plain.size() != 2 && arguments.plain.size() != 3)
        return usage("map <game folder> <.scm, or a campaign map's folder> [<.png to write>] [-walk] "
                     "[-disc <INSTALL.EXE>]");
    GameFiles game;
    Scenario map;
    if (Error err = game.open(arguments.plain[0], arguments.disc))
        return fail(err.message);
    if (Error err = readMap(game, arguments.plain[1], map))
        return fail(err.message);
    std::printf("%s\n%s\n%d x %d tiles, %s, version %u; %d for people, %d for the computer; %zu units\n",
                plainText(map.name).c_str(), plainText(map.description).c_str(), map.width, map.height,
                Tileset::nameOf(map.tileset).c_str(), map.version, map.count(Scenario::kHuman),
                map.count(Scenario::kComputer), map.units.size());
    if (arguments.plain.size() == 2)
        return 0;
    Tileset tileset;
    if (Error err = tileset.open(Tileset::nameOf(map.tileset), reader(game)))
        return fail(err.message);
    return writePng(drawMap(map, tileset, arguments.walk), arguments.plain[2]);
}

int cmdStrings(int argc, char **argv) {
    const Arguments arguments(argc, argv);
    if (arguments.plain.size() != 2)
        return usage("strings <game folder> <a .tbl's name>");
    GameFiles game;
    Bytes data;
    std::vector<std::string> strings;
    if (Error err = openAndRead(arguments, arguments.plain[1], game, data))
        return fail(err.message);
    if (Error err = readStrings(data, strings))
        return fail(arguments.plain[1] + ": " + err.message);
    for (size_t i = 1; i < strings.size(); ++i)
        std::printf("%5zu  %s\n", i, plainText(strings[i]).c_str());
    return 0;
}

int cmdTable(int argc, char **argv) {
    const Arguments arguments(argc, argv);
    if (arguments.plain.size() != 2) {
        std::string kinds;
        for (const std::string &kind : DataTable::kinds())
            kinds += " " + kind;
        usage("table <game folder> <table>");
        return fail("the tables:" + kinds);
    }
    const std::string &kind = arguments.plain[1];
    GameFiles game;
    Bytes data;
    DataTable table;
    std::vector<std::string> strings;
    if (Error err = openAndRead(arguments, "arr/" + kind + ".dat", game, data))
        return fail(err.message);
    if (Error err = table.open(kind, data))
        return fail(err.message);
    if (Error err = game.read("rez/stat_txt.tbl", data))
        return fail(err.message);
    if (Error err = readStrings(data, strings))
        return fail(err.message);
    for (size_t row = 0; row < table.rows(); ++row) {
        // The first texts are the units' names; other tables have a column for theirs.
        const size_t name = kind == "units" ? row + 1 : table.value("name", row);
        std::printf("%zu %s\n", row, name < strings.size() ? plainText(strings[name]).c_str() : "");
        for (size_t c = 0; c < table.columns().size(); ++c) {
            const DataTable::Column &column = table.columns()[c];
            if (row < column.first || row >= size_t{column.first} + column.rows)
                continue;
            std::printf("    %2zu %-15s", c, column.name ? column.name : "?");
            for (size_t which = 0; which < column.each; ++which)
                std::printf(" %u", table.value(c, row, which));
            std::printf("\n");
        }
    }
    return 0;
}

void print(const Dialog &dialog) {
    for (const Dialog::Part &part : dialog.parts) {
        std::printf("kind %2u, id %3d, at %d %d to %d %d, flags %x: %s\n", part.kind, part.id, part.place.left,
                    part.place.top, part.place.right, part.place.bottom, part.flags, plainText(part.text).c_str());
        for (const Dialog::Movie &movie : part.movies)
            std::printf("    %s at %d %d, flags %x\n", movie.file.c_str(), movie.x, movie.y, movie.flags);
    }
}

void print(const Overlay &overlay) {
    for (size_t i = 0; i < overlay.frames.size(); ++i) {
        std::printf("%3zu:", i);
        for (const Overlay::Point &point : overlay.frames[i])
            point.none() ? (void)std::printf(" -") : (void)std::printf(" %d,%d", point.x, point.y);
        std::printf("\n");
    }
}

/** With the map's texts, if it's a map's. */
void print(const std::vector<Trigger> &triggers, bool briefing, const std::vector<std::string> &texts) {
    const auto text = [&](uint32_t number) {
        return number != 0 && number < texts.size() ? " \"" + plainText(texts[number]) + "\"" : std::string();
    };
    for (size_t i = 0; i < triggers.size(); ++i) {
        const Trigger &trigger = triggers[i];
        std::printf("%s %zu, for", briefing ? "briefing" : "trigger", i + 1);
        for (size_t p = 0; p < trigger.players.size(); ++p)
            if (trigger.players[p])
                std::printf(" %zu", p + 1);
        std::printf("\n");
        for (const Trigger::Condition &c : trigger.conditions)
            std::printf("    if %s: location %u, group %u, number %u, unit %u, comparison %u, resource %u\n",
                        conditionName(c.kind).c_str(), c.location, c.group, c.number, c.unit, c.comparison, c.resource);
        for (const Trigger::Action &a : trigger.actions)
            std::printf("    %s: location %u, group %u, target %u, unit %u, count %u, time %u%s%s\n",
                        actionName(a.kind, briefing).c_str(), a.location, a.group, a.target, a.unit, a.count, a.time,
                        text(a.text).c_str(), text(a.sound).c_str());
    }
}

void print(const ScriptFile &file) {
    std::multimap<uint16_t, std::string> labels;
    for (const ScriptFile::Script &script : file.scripts)
        for (size_t i = 0; i < script.starts.size(); ++i)
            if (script.starts[i] != 0)
                labels.emplace(script.starts[i], file.kind == ScriptFile::Kind::kAnimations
                                                     ? script.name + ", " + animationName(i)
                                                     : script.name);
    for (const auto &[at, command] : file.commands) {
        const auto [first, last] = labels.equal_range(at);
        for (auto label = first; label != last; ++label)
            std::printf("%s:\n", label->second.c_str());
        std::printf("    %5u  %s\n", at, file.describe(command).c_str());
    }
}

/** Prints what a file says; fails for one of a kind that isn't text of a sort. */
Error describe(const std::string &name, const Bytes &data) {
    const std::filesystem::path path(fs::toLower(normalizeArchiveName(name)));
    const std::string extension = path.extension().string();
    if (const std::optional<ScriptFile::Kind> kind = scriptKind(name)) {
        ScriptFile file;
        if (Error err = file.open(data, *kind))
            return err;
        print(file);
    } else if (extension == ".bin") {
        Dialog dialog;
        if (Error err = dialog.open(data))
            return err;
        print(dialog);
    } else if (extension.starts_with(".lo")) {
        Overlay overlay;
        if (Error err = overlay.open(data))
            return err;
        print(overlay);
    } else if (extension == ".trg") {
        std::vector<Trigger> triggers;
        if (Error err = readTriggers(data, false, triggers))
            return err;
        print(triggers, false, {});
    } else if (extension == ".chk") {
        Scenario map;
        if (Error err = map.open(data))
            return err;
        print(map.briefings, true, map.texts);
        print(map.triggers, false, map.texts);
    } else if (extension == ".got") {
        GameKind game;
        if (Error err = game.open(data))
            return err;
        std::printf("%s, kind %u; choice %u: %u %s\n", game.name.c_str(), game.kind, game.variant, game.value,
                    game.choice.c_str());
    } else {
        return Error::fail("it isn't a dialog, a script, triggers, a kind of game or a .lo? file");
    }
    return Error::success();
}

int cmdDescribe(int argc, char **argv) {
    const Arguments arguments(argc, argv);
    if (arguments.plain.size() != 2)
        return usage("describe <game folder> <name> [-disc <INSTALL.EXE>]");
    GameFiles game;
    Bytes data;
    if (Error err = openAndRead(arguments, arguments.plain[1], game, data))
        return fail(err.message);
    if (Error err = describe(arguments.plain[1], data))
        return fail(arguments.plain[1] + ": " + err.message);
    return 0;
}

const tool::Commands kCommands(
    "starcraft",
    {
        {"list", "<game folder or archive> [-disc <INSTALL.EXE>]",
         "list the archives' files whose names are known, with their sizes", cmdList},
        {"extract", "<game folder or archive> <name> <file to write> [-disc <INSTALL.EXE>]",
         "copy a file out of an archive", cmdExtract},
        {"picture", "<game folder> <name> <.png to write> [<palette's .pcx or .wpe>] [-disc <INSTALL.EXE>]",
         "a .pcx, or every frame of a .grp, as a PNG", cmdPicture},
        {"terrain", "<game folder> <tileset> <.png to write>", "every tile of a tileset as a PNG", cmdTerrain},
        {"map", "<game folder> <.scm or campaign map> [<.png to write>] [-walk] [-disc <INSTALL.EXE>]",
         "what a map is, and its ground and units as a PNG; -walk darkens where nobody can walk", cmdMap},
        {"strings", "<game folder> <.tbl's name>", "a list of the game's texts", cmdStrings},
        {"describe", "<game folder> <name> [-disc <INSTALL.EXE>]",
         "what a dialog (.bin), a script (scripts/), a map's or a .trg's triggers, a .lo? or a .got says", cmdDescribe},
        {"table", "<game folder> <table>", "one of the game's tables: units, weapons and so on", cmdTable},
    });

} // namespace
