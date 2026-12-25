// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/formats/level.h"

#include "common/fs.h"

#include <algorithm>

namespace reluva::jedi {

namespace {

/** Reads a level's lines in the one order they may have (0x13880). */
class LevelReader {
public:
    LevelReader(const std::vector<uint8_t> &data, Level &out) : _lines(data, Comments::kHash), _out(out) {}

    Error read() {
        int major = 0;
        int minor = 0;
        if (!next().is("LEV").number(major).is(".").number(minor).ok() || major != 2 || minor != 1)
            return _lines.fail("not LEV 2.1");
        if (!next().is("LEVELNAME").word(_out.name).ok())
            return _lines.fail("no LEVELNAME");
        if (!next().is("PALETTE").word(_out.palette).ok())
            return _lines.fail("no PALETTE");
        // Only MUSIC may be left out.
        if (next().is("MUSIC").word(_out.music).ok())
            _lines.next();
        if (!line().is("PARALLAX").fixed(_out.parallaxX).fixed(_out.parallaxY).ok())
            return _lines.fail("no PARALLAX");
        int sectors = 0;
        if (Error err = readTextures(); err || (err = readCount("NUMSECTORS", sectors)))
            return err;
        for (int i = 0; i < sectors; ++i) {
            _lines.next();
            if (Error err = readSector())
                return err;
        }
        return check();
    }

private:
    LineScan line() const { return LineScan(_lines.text()); }
    LineScan next() {
        _lines.next();
        return line();
    }

    // The count a line gives after `keyword`: how many of something follow.
    Error readCount(const char *keyword, int &count) {
        if (!line().is(keyword).number(count).ok() || count < 0)
            return _lines.fail(std::string("no ") + keyword);
        return Error::success();
    }

    // The names go on for as long as there are lines of them; the count
    // before them only makes room, so too few is no fault.
    Error readTextures() {
        int count = 0;
        _lines.next();
        if (Error err = readCount("TEXTURES", count))
            return err;
        std::string name;
        while (next().is("TEXTURE:").word(name).ok()) {
            if (int(_out.textures.size()) == count)
                return _lines.fail("more than " + std::to_string(count) + " textures");
            _out.textures.push_back(fs::toLower(name) == "<notexture>" ? "" : name);
        }
        return Error::success();
    }

    Error readSector() {
        Level::Sector s;
        int unused = 0;
        if (!line().is("SECTOR").number(s.number).ok())
            return _lines.fail("no SECTOR");
        if (!next().is("NAME").ok())
            return _lines.fail("no NAME");
        line().is("NAME").word(s.name);
        if (!next().is("AMBIENT").number(s.light).ok())
            return _lines.fail("no AMBIENT");
        if (!surface(next().is("FLOOR").is("TEXTURE"), s.floor).number(unused).ok())
            return _lines.fail("no FLOOR TEXTURE");
        if (!next().is("FLOOR").is("ALTITUDE").fixed(s.floorHeight).ok())
            return _lines.fail("no FLOOR ALTITUDE");
        if (!surface(next().is("CEILING").is("TEXTURE"), s.ceiling).number(unused).ok())
            return _lines.fail("no CEILING TEXTURE");
        if (!next().is("CEILING").is("ALTITUDE").fixed(s.ceilingHeight).ok())
            return _lines.fail("no CEILING ALTITUDE");
        if (!next().is("SECOND").is("ALTITUDE").fixed(s.secondHeight).ok())
            return _lines.fail("no SECOND ALTITUDE");
        if (!next().is("FLAGS").number(s.flags[0]).number(s.flags[1]).number(s.flags[2]).ok())
            return _lines.fail("no FLAGS");
        if (!next().is("LAYER").number(s.layer).ok())
            return _lines.fail("no LAYER");

        int count = 0;
        _lines.next();
        if (Error err = readCount("VERTICES", count))
            return err;
        for (int i = 0; i < count; ++i) {
            Level::Vertex v;
            if (!next().is("X:").fixed(v.x).is("Z:").fixed(v.z).ok())
                return _lines.fail("not a vertex");
            s.vertices.push_back(v);
        }
        _lines.next();
        if (Error err = readCount("WALLS", count))
            return err;
        for (int i = 0; i < count; ++i) {
            Level::Wall wall;
            _lines.next();
            if (!readWall(wall))
                return _lines.fail("not a wall");
            const int corners = int(s.vertices.size());
            if (wall.left < 0 || wall.left >= corners || wall.right < 0 || wall.right >= corners)
                return _lines.fail("the wall ends at a vertex that isn't there");
            s.walls.push_back(wall);
        }
        _out.sectors.push_back(std::move(s));
        return Error::success();
    }

    static LineScan &surface(LineScan &&scan, Level::Surface &out) { return surface(scan, out); }
    static LineScan &surface(LineScan &scan, Level::Surface &out) {
        return scan.number(out.texture).fixed(out.x).fixed(out.y);
    }

    bool readWall(Level::Wall &wall) const {
        // The number after each texture but the sign's, and the sector after
        // WALK, are read by the game and never used.
        int unused = 0;
        LineScan scan = line();
        scan.is("WALL").is("LEFT:").number(wall.left).is("RIGHT:").number(wall.right);
        surface(scan.is("MID:"), wall.middle).number(unused);
        surface(scan.is("TOP:"), wall.top).number(unused);
        surface(scan.is("BOT:"), wall.bottom).number(unused);
        surface(scan.is("SIGN:"), wall.sign);
        scan.is("ADJOIN:").number(wall.adjoin).is("MIRROR:").number(wall.mirror).is("WALK:").number(unused);
        scan.is("FLAGS:").number(wall.flags[0]).number(wall.flags[1]).number(wall.flags[2]);
        return scan.is("LIGHT:").number(wall.light).ok();
    }

    // What the game follows without a look: textures and adjoining walls.
    Error check() const {
        const auto badTexture = [this](const Level::Surface &s) {
            return s.texture < -1 || s.texture >= int(_out.textures.size());
        };
        for (const Level::Sector &s : _out.sectors) {
            const std::string name = "sector " + std::to_string(s.number);
            if (badTexture(s.floor) || badTexture(s.ceiling))
                return Error::fail(name + " has a texture that isn't there");
            for (size_t i = 0; i < s.walls.size(); ++i) {
                const Level::Wall &wall = s.walls[i];
                const std::string which = name + "'s wall " + std::to_string(i);
                if (badTexture(wall.middle) || badTexture(wall.top) || badTexture(wall.bottom) || badTexture(wall.sign))
                    return Error::fail(which + " has a texture that isn't there");
                if (wall.adjoin == -1)
                    continue;
                if (wall.adjoin < 0 || wall.adjoin >= int(_out.sectors.size()) || wall.mirror < 0 ||
                    wall.mirror >= int(_out.sectors[size_t(wall.adjoin)].walls.size()))
                    return Error::fail(which + " opens on a wall that isn't there");
            }
        }
        return Error::success();
    }

    TextLines _lines;
    Level &_out;
};

} // namespace

Error parseLevel(const std::vector<uint8_t> &data, Level &out) {
    out = {};
    return LevelReader(data, out).read();
}

} // namespace reluva::jedi
