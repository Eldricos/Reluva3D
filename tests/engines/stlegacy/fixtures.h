// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Files made up for Star Trek: Legacy's tests, laid out as the game's are:
// none of the game's data.

#include "common/md5.h"
#include "engines/stlegacy/formats/m3d.h"
#include "engines/stlegacy/formats/sol.h"

#include "tests/support/cabinet_writer.h"
#include "tests/support/installshield_launcher_writer.h"
#include "tests/support/msi_writer.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace reluva::stlegacy::testing {

/** Writes `bytes` to `path`, making its folders. */
inline void writeBytes(const std::filesystem::path &path, const std::vector<uint8_t> &bytes) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

/** Little-endian bytes, as the game's files hold them. */
struct Bytes {
    std::vector<uint8_t> data;

    Bytes &u8(uint8_t v) {
        data.insert(data.end(), v); // not push_back, which GCC 13 at -O3 warns of wrongly (-Wstringop-overflow)
        return *this;
    }
    Bytes &u16(uint16_t v) { return u8(uint8_t(v)).u8(uint8_t(v >> 8)); }
    Bytes &u32(uint32_t v) { return u16(uint16_t(v)).u16(uint16_t(v >> 16)); }
    Bytes &f32(float v) {
        uint32_t bits;
        std::memcpy(&bits, &v, sizeof bits);
        return u32(bits);
    }
    Bytes &floats(std::initializer_list<float> list) {
        for (const float f : list)
            f32(f);
        return *this;
    }
    Bytes &raw(const std::string &s) {
        data.insert(data.end(), s.begin(), s.end());
        return *this;
    }
    // A model's string: a u16 length, then its bytes.
    Bytes &str(const std::string &s) { return u16(uint16_t(s.size())).raw(s); }
};

/** A map's binary records, a string written as the program writes one. */
struct Map {
    Bytes out;
    int version;

    explicit Map(int v) : version(v) {
        out.raw("version [1] =\r\n" + std::to_string(v) + "\r\nBinaryMode [1] =\r\ntrue\r\n");
    }
    Map &record(uint32_t type, const Bytes &data) {
        out.u32(type).u32(uint32_t(data.data.size()));
        out.data.insert(out.data.end(), data.data.begin(), data.data.end());
        return *this;
    }
    Map &i(int32_t v) { return record(kSolInt, Bytes().u32(uint32_t(v))); }
    Map &f(float v) { return record(kSolFloat, Bytes().f32(v)); }
    Map &b(bool v) { return record(kSolBool, Bytes().u8(v)); }
    Map &vec(float x, float y, float z) { return record(kSolVector, Bytes().floats({x, y, z})); }
    Map &s(const std::string &v) {
        i(int32_t(v.size()));
        return v.empty() ? *this : record(version < 3003 ? kSolRaw : kSolBytes, Bytes().raw(v));
    }
    // A fixed buffer, NUL-padded.
    Map &buf(const std::string &v, size_t size) {
        Bytes b;
        b.raw(v);
        b.data.resize(size);
        return record(kSolBytes, b);
    }
    /** An identity matrix, at `at`. */
    Map &matrix(const std::array<float, 3> &at = {0, 0, 0}) {
        Bytes b;
        for (int k = 0; k < 9; ++k)
            b.f32(k == 0 || k == 4 || k == 8 ? 1.0f : 0.0f);
        b.f32(at[0]).f32(at[1]).f32(at[2]);
        return record(kSolMatrix, b);
    }
    Map &object(const std::string &odf, int32_t id, int32_t team, const std::string &label,
                const std::array<float, 3> &at = {0, 0, 0}) {
        Bytes name;
        name.raw(odf).u8(0);
        record(kSolShort, Bytes().u16(uint16_t(name.data.size())));
        record(kSolBytes, name);
        i(id).vec(1, 2, 3).i(team).buf(label, 40);
        record(kSolPointer, Bytes().u32(0x1234));
        return matrix(at);
    }
};

/** An object of a made-up map. */
struct MadeObject {
    std::string odf;
    int32_t id = 0;
    int32_t team = 0;
    std::string label;
    std::array<float, 3> at = {0, 0, 0};
};

/**
 * A map of `version`, its objects `objects` (unless given, two: a ship
 * and a starbase), and with `withMission` the mission's class, script and
 * rules after them.
 */
inline Map makeMap(int version, bool withMission,
                   const std::vector<MadeObject> &objects = {{"ship.odf", 0x101, 1, "first"},
                                                             {"base.odf", 0x102, 2, "second"}}) {
    Map m(version);
    m.s("").i(0);
    if (version >= 3001)
        m.i(1160000000);
    m.i(5).s("mp-regular").s("{guid}").s("Made Up").s("C:\\maps\\made.sol").s("made.sol").s("someone");
    m.vec(0, -10, 0).vec(20, 20, 20).f(1234.5f).s("").s("").b(true).b(false).b(true).f(60).f(2.5f).i(3).i(2);
    for (int slot = 0; slot < 9; ++slot)
        m.vec(float(slot), 0, 0)
            .s(slot < 2 ? "player" : "empty")
            .i(-1)
            .s("")
            .f(100)
            .f(200)
            .f(300)
            .f(400)
            .s("")
            .s("empty");
    if (version >= 3004)
        m.i(6).i(4);
    if (version >= 3011)
        m.i(11);
    m.i(1).s("LoadBarGameObject").i(2);
    m.i(77);
    for (int k = 0; k < 6; ++k)
        m.f(float(k));
    m.b(true).buf("nebula", 100).f(0.5f).buf("stars", 100).matrix().f(1).f(0.25f).buf("fed", 128);
    m.i(int32_t(objects.size()));
    // Between them, what a class's own part might hold.
    for (size_t n = 0; n < objects.size(); ++n) {
        const MadeObject &o = objects[n];
        m.object(o.odf, o.id, o.team, o.label, o.at);
        if (n + 1 < objects.size())
            m.i(7).f(8).i(9);
    }
    m.f(3);
    if (withMission) {
        m.buf("EmptyMission", 40);
        m.record(kSolPointer, Bytes().u32(0));
        m.buf("madeS.dsl", 64).buf("madeR.drl", 64);
    }
    return m;
}

/** A node of no more than its name and place, under another by id, for makeModel. */
struct ModelNode {
    std::string name;
    uint32_t id = 0;
    uint32_t parent = 0;
    std::array<float, 12> transform = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
};

/**
 * A 2.06 model: a root and a mesh with one triangle, its five textures;
 * `extra` nodes after its sprite node.
 */
inline Bytes makeModel(float version, uint32_t meshFlags, const std::vector<ModelNode> &extra = {}) {
    Bytes b;
    b.raw(std::string("Mad3D_SW\0\0", 10)).f32(version);
    b.u16(1).str("1 - Default").floats({0.5f, 0.5f, 0.5f, 1, 1, 1, 0, 0, 0, 10}).u32(2).u32(0x21);
    b.u16(uint16_t(3 + extra.size()));
    b.str("scene root").u32(1).u16(kM3dNode).u32(0).floats({1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0});
    b.str("hull").u32(2).u16(kM3dMeshNode).u32(1).floats({1, 0, 0, 0, 1, 0, 0, 0, 1, 4, 5, 6});
    b.u32(meshFlags).u16(0).u16(3).u16(3).u16(3).u16(1);
    b.floats({0, 0, 0, 1, 0, 0, 0, 1, 0});
    if (meshFlags & M3dMesh::kNormals)
        b.floats({0, 0, 1, 0, 0, 1, 0, 0, 1});
    b.floats({0, 0, 1, 0, 0, 1});
    b.u16(1).str("1 - Default");
    b.str("hulltex").u32(0).str("hulltex_bump").u32(0).str("").u32(0).str("").u32(0).str("hulltex_glow").u32(0);
    b.str("default").str("");
    b.u32(0).u32(1).u32(2).u32(3);
    for (uint32_t v = 0; v < 3; ++v)
        b.u32(v).u32(v).u32(v);
    if (meshFlags & M3dMesh::kTangents)
        for (int k = 0; k < 18; ++k)
            b.f32(0);
    b.floats({0, 0, 0, 1, 1, 0}).u32(1).u32(0).u32(0).u32(1).u16(0).u16(0);
    b.u8(1);
    b.str("whitestrobe_2").u32(3).u16(kM3dSprite).u32(1).floats({1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0});
    b.str("lintensity_.5;");
    for (const ModelNode &n : extra) {
        b.str(n.name).u32(n.id).u16(kM3dNode).u32(n.parent);
        for (const float f : n.transform)
            b.f32(f);
    }
    b.u16(1).str("spin").u32(9).u16(2).f32(1).u8(5).u8(1).floats({0, 1}).floats({0, 1});
    b.u32(4);
    b.u16(1).u8(4).str("hull").str("tex4x4").u32(0);
    return b;
}

/** A chunk material file of one material, its diffuse texture "plate". */
inline Bytes makeChunkMaterials() {
    Bytes materials;
    materials.raw(std::string("Mad3D_SW\0\0", 10)).f32(2.05f).u32(1);
    materials.str("plate").str("plate").u32(0).str("").u32(0).str("").u32(0).str("").u32(0).str("").u32(0);
    materials.str("damageburn").str("").u32(2);
    return materials;
}

/**
 * A chunk geometry file: one chunk of a triangle in two groups, of the
 * program's default material and of one past the material file's.
 */
inline Bytes makeChunkGeometry() {
    Bytes geometry;
    geometry.raw(std::string("Mad3D_SW\0\0", 10)).f32(2.06f).floats({1, 2, 3, 4, 5, 6, 7, 8}).u32(1);
    geometry.u32(1).u32(0x11).u16(0).u16(3).u16(3).u16(3).u16(2);
    geometry.floats({0, 0, 0, 1, 0, 0, 0, 1, 0}).floats({0, 0, 1, 0, 0, 1, 0, 0, 1}).floats({0, 0, 1, 0, 0, 1});
    for (int group = 0; group < 2; ++group) {
        geometry.u16(1).u32(0).u32(1).u32(2).u32(3);
        for (uint32_t v = 0; v < 3; ++v)
            geometry.u32(v).u32(v).u32(v);
        geometry.floats({0, 0, 0, 1, 1, 0}).u32(0).u32(0).u16(0);
    }
    geometry.u8(1).u32(0xffffffff).u32(4);
    return geometry;
}

/**
 * A Bink movie of `frames` frames at 25 a second, 20 x 10, its video data
 * zeros, with one track of a silent audio block on the first frame.
 */
inline std::vector<uint8_t> makeMovie(uint32_t frames) {
    std::vector<uint8_t> f = {'B', 'I', 'K', 'i'};
    auto u32 = [&](uint32_t v) {
        for (int i = 0; i < 4; i++)
            f.push_back(uint8_t(v >> (8 * i)));
    };
    auto u16 = [&](uint16_t v) { f.push_back(uint8_t(v)), f.push_back(uint8_t(v >> 8)); };
    u32(0), u32(frames), u32(512), u32(frames), u32(20), u32(10), u32(25), u32(1), u32(0), u32(1);
    u16(0), u16(2);            // the track's largest decoded size
    u16(22050), u16(1u << 12); // rate; DCT, mono
    u32(1);                    // its ID
    const size_t index = f.size();
    for (uint32_t i = 0; i <= frames; ++i)
        u32(0);
    // An audio packet: the 1,920 bytes it decodes to, then a block of
    // zeros, which is silence.
    std::vector<uint8_t> block(4 + 32, 0);
    block[0] = uint8_t(1920 & 0xff), block[1] = uint8_t(1920 >> 8);
    for (uint32_t i = 0; i < frames; ++i) {
        const uint32_t at = uint32_t(f.size());
        for (int b = 0; b < 4; b++)
            f[index + 4 * i + size_t(b)] = uint8_t((at | (i == 0 ? 1 : 0)) >> (8 * b));
        const std::vector<uint8_t> packet = i == 0 ? block : std::vector<uint8_t>{};
        u32(uint32_t(packet.size()));
        f.insert(f.end(), packet.begin(), packet.end());
        f.insert(f.end(), 64, 0);
    }
    const uint32_t end = uint32_t(f.size());
    for (int b = 0; b < 4; b++)
        f[index + 4 * frames + size_t(b)] = uint8_t(end >> (8 * b));
    return f;
}

/** A file of the made-up DVD's setup: where it's installed, and what it holds. */
struct DvdFile {
    std::string path;
    std::string text;
};

/**
 * What the made-up DVD's setup installs: the files detection knows, some of
 * the others (an empty one, names with spaces), the DirectX setup, and a
 * movie that runs from the first cabinet into the second.
 */
inline std::vector<DvdFile> dvdFiles() {
    std::string movie;
    for (int i = 0; movie.size() < 20000; ++i)
        movie += "frame " + std::to_string(i % 89) + " ";
    return {{"Legacy.exe", "a program"},         {"NetworkManager.dll", "a library"},
            {"animations/STL_intro.bik", movie}, {"db.pak", "a database"},
            {"Readme.txt", "the readme"},        {"Input.map", "keys"},
            {"odf/ships/a.odf", "an object"},    {"Textures/DDS/weapon empty.dds", "a texture"},
            {"odf/chunkgen/e.odf", ""},          {"DirectX/DXSETUP.exe", "Microsoft's"},
            {"DirectX/dxnt.cab", "Microsoft's"}, {"I AM AN ENGLISH FILE.txt", "a marker"}};
}

/**
 * The made-up DVD's files by name: its Windows Installer database and the
 * two cabinets it names, and InstallShield's launcher and settings (made
 * up too). Its product is English 1.0's where `known`, another's else.
 */
inline std::vector<std::pair<std::string, std::vector<uint8_t>>> makeDvd(bool known = true) {
    using test::MsiCell;
    const MsiCell null;
    // Each folder's key, parent and DefaultDir, as an InstallShield setup names them.
    const std::vector<std::vector<MsiCell>> dirs = {
        {"TARGETDIR", null, "SourceDir"},
        {"ProgramFilesFolder", "TARGETDIR", ".:PROGRA~1|program files"},
        {"BETHESDA_SOFTWORKS", "ProgramFilesFolder", "BETHES~1|Bethesda Softworks"},
        {"ISMyProductDir", "BETHESDA_SOFTWORKS", "STARTR~1|Star Trek Legacy"},
        {"INSTALLDIR", "ISMyProductDir", "."},
        {"ISYourDataBaseDir", "INSTALLDIR", "Database"},
        {"_ANIM", "INSTALLDIR", "ANIMAT~1|animations"},
        {"_ODF", "INSTALLDIR", "odf"},
        {"_SHIPS", "_ODF", "ships"},
        {"_CHUNKGEN", "_ODF", "chunkgen"},
        {"_TEXTURES", "INSTALLDIR", "Textures"},
        {"_DDS", "_TEXTURES", "DDS"},
        {"_DIRECTX", "INSTALLDIR", "DirectX"}};
    // Each file's folder, by its key above, and its name as the File table has it.
    const std::vector<std::pair<std::string, std::string>> where = {
        {"INSTALLDIR", "Legacy.exe"},
        {"INSTALLDIR", "NETWOR~1.DLL|NetworkManager.dll"},
        {"_ANIM", "STL_IN~1.BIK|STL_intro.bik"},
        {"INSTALLDIR", "db.pak"},
        {"INSTALLDIR", "Readme.txt"},
        {"INSTALLDIR", "Input.map"},
        {"_SHIPS", "a.odf"},
        {"_DDS", "WEAPON~1.DDS|weapon empty.dds"},
        {"_CHUNKGEN", "e.odf"},
        {"_DIRECTX", "DXSETUP.exe"},
        {"_DIRECTX", "dxnt.cab"},
        {"INSTALLDIR", "IAMANE~1.TXT|I AM AN ENGLISH FILE.txt"}};
    const std::vector<DvdFile> files = dvdFiles();
    std::vector<std::vector<MsiCell>> components;
    std::vector<std::vector<MsiCell>> fileRows;
    std::vector<test::CabFolder> folders(2);
    for (size_t i = 0; i < files.size(); ++i) {
        const std::string key = "_F" + std::to_string(i);
        const std::string component = "C" + std::to_string(i);
        // The English marker's component is installed for English alone, as the DVD's is.
        components.push_back({component.c_str(), "{0}", where[i].first.c_str(), 0,
                              i + 1 == files.size() ? "ProductLanguage=1033" : MsiCell(), MsiCell()});
        fileRows.push_back({key.c_str(), component.c_str(), where[i].second.c_str(), int32_t(files[i].text.size()),
                            i < 2 ? "43.0.0.0" : MsiCell(), MsiCell(), 0x4000, int32_t(i + 1)});
        folders[i < 2 ? 0 : 1].files.push_back({key, {files[i].text.begin(), files[i].text.end()}});
    }
    const std::vector<test::MsiTableData> tables = {
        {"Property",
         {{"Property", 0x2d48}, {"Value", 0x0f00}},
         {{"ProductName", "Star Trek Legacy"},
          {"ProductCode", known ? "{287A4E96-AC57-4A19-9B51-C5EED2EAB382}" : "{00000000-0000-0000-0000-000000000001}"},
          {"ProductLanguage", "1033"}}},
        {"Directory", {{"Directory", 0x2d48}, {"Directory_Parent", 0x1d48}, {"DefaultDir", 0x0fff}}, dirs},
        {"Component",
         {{"Component", 0x2d48},
          {"ComponentId", 0x1d26},
          {"Directory_", 0x0d48},
          {"Attributes", 0x0502},
          {"Condition", 0x1dff},
          {"KeyPath", 0x1d48}},
         components},
        {"File",
         {{"File", 0x2d48},
          {"Component_", 0x0d48},
          {"FileName", 0x0fff},
          {"FileSize", 0x0104},
          {"Version", 0x1d48},
          {"Language", 0x1d14},
          {"Attributes", 0x1502},
          {"Sequence", 0x0502}},
         fileRows},
        {"Media",
         {{"DiskId", 0x2502},
          {"LastSequence", 0x0502},
          {"DiskPrompt", 0x1f40},
          {"Cabinet", 0x1dff},
          {"VolumeLabel", 0x1d20},
          {"Source", 0x1d48}},
         {{1, 3, null, "Data1.cab", "DISK1", null}, {2, int32_t(files.size()), null, "Data11.cab", "DISK1", null}}},
    };
    test::CabLayout layout;
    layout.blockSize = 4096;
    // Cut in the movie's second block: the file and the block run on into Data11.cab.
    layout.cuts = {{1, 1, 40}};
    layout.names = {"Data1.cab", "Data11.cab"};
    const std::vector<std::vector<uint8_t>> cabs = test::makeCabinets(folders, layout);
    const std::string ini = "[Startup]\r\nProduct=Star Trek Legacy\r\n";
    return {{"Star Trek Legacy.msi", test::makeMsi(tables)},
            {"Data1.cab", cabs[0]},
            {"Data11.cab", cabs[1]},
            {"setup.exe", {'M', 'Z'}},
            {"Setup.ini", {ini.begin(), ini.end()}}};
}

/** A file a made-up patch installs, under the game's folder (in the DVD's spelling), and what it holds. */
struct PatchFile {
    std::string path;
    std::string text;
    /** A program's or library's: its version in the File table, and no MD5 in MsiFileHash. */
    bool versioned = false;
};

/**
 * What the made-up patch `version` ("1.1" or "1.2") installs: a program
 * over the DVD's, a file in a folder the setup spells in other case than
 * the DVD's ("ODF/ships"), a new file in a new folder, and for 1.2 the
 * network library and a file at the top.
 */
inline std::vector<PatchFile> patchFiles(const std::string &version) {
    std::string program = "patched program " + version + " ";
    // Calls, as a program has them, for the cabinet's x86 translation.
    for (int i = 0; program.size() < 70000; ++i)
        program += std::string("\xe8\x10\x20\x00\x00 call ") + std::to_string(i % 97) + " ";
    std::vector<PatchFile> out = {{"Legacy.exe", program, true},
                                  {"Input.map", "keys of " + version},
                                  {"odf/ships/b.odf", "a new object of " + version},
                                  {"Shaders/PostProcess/glow.fx", "a shader of " + version}};
    if (version == "1.2") {
        out.push_back({"NetworkManager.dll", "a library of 1.2"});
        out.push_back({"Notes.txt", "what 1.2 changes"});
    }
    return out;
}

/** How a made-up patch is broken, if it is. */
struct PatchFaults {
    /** Another product's database. */
    bool otherProduct = false;
    /** An MD5 in MsiFileHash that isn't its file's. */
    bool wrongHash = false;
    /** The Media table's cabinet not in the database. */
    bool noCabinet = false;
};

/**
 * The made-up patch `version`: an InstallShield launcher carrying the
 * settings files and a Windows Installer database of patchFiles(version),
 * an LZX cabinet in its stream as the patches' have it. Its ProductCode
 * is the real patch's, as made-up DVD's is the DVD's.
 */
inline std::vector<uint8_t> makePatch(const std::string &version, const PatchFaults &faults = {}) {
    using test::MsiCell;
    const MsiCell null;
    const std::vector<std::vector<MsiCell>> dirs = {
        {"TARGETDIR", null, "SourceDir"},
        {"ProgramFilesFolder", "TARGETDIR", ".:PROGRA~1|program files"},
        {"BETHESDA_SOFTWORKS", "ProgramFilesFolder", "BETHES~1|Bethesda Softworks"},
        {"ISMyProductDir", "BETHESDA_SOFTWORKS", "STARTR~1|Star Trek Legacy"},
        {"INSTALLDIR", "ISMyProductDir", "."},
        {"_ODF", "INSTALLDIR", "ODF"},
        {"_SHIPS", "_ODF", "ships"},
        {"_SHADERS", "INSTALLDIR", "Shaders"},
        {"_POST", "_SHADERS", "POSTPR~1|PostProcess"}};
    const std::vector<PatchFile> files = patchFiles(version);
    std::vector<std::vector<MsiCell>> components;
    std::vector<std::vector<MsiCell>> fileRows;
    std::vector<std::vector<MsiCell>> hashRows;
    std::vector<test::CabFolder> folders(1);
    folders[0].compression = 0x1503;
    // The made-up names of the files' folders and their names in the File table.
    std::vector<std::string> names;
    std::vector<std::string> keys;
    for (const PatchFile &f : files) {
        const size_t slash = f.path.rfind('/');
        const std::string folder = f.path.starts_with("odf/")       ? "_SHIPS"
                                   : f.path.starts_with("Shaders/") ? "_POST"
                                                                    : "INSTALLDIR";
        names.push_back(slash == std::string::npos ? f.path : f.path.substr(slash + 1));
        keys.push_back("_P" + std::to_string(keys.size()));
        components.push_back({("C" + keys.back()).c_str(), "{0}", folder.c_str(), 0, MsiCell(), MsiCell()});
    }
    for (size_t i = 0; i < files.size(); ++i) {
        const std::string &text = files[i].text;
        fileRows.push_back({keys[i].c_str(), ("C" + keys[i]).c_str(), names[i].c_str(), int32_t(text.size()),
                            files[i].versioned ? "43.0.0.0" : MsiCell(), MsiCell(), 0x4000, int32_t(i + 1)});
        folders[0].files.push_back({keys[i], {text.begin(), text.end()}});
        if (files[i].versioned)
            continue;
        Md5 md5;
        md5.update(text.data(), text.size());
        std::array<uint8_t, 16> digest = md5.digest();
        if (faults.wrongHash)
            digest[5] ^= 1;
        std::vector<MsiCell> row = {keys[i].c_str(), 0};
        for (size_t part = 0; part < 4; ++part)
            row.emplace_back(int32_t(uint32_t(digest[part * 4]) | uint32_t(digest[part * 4 + 1]) << 8 |
                                     uint32_t(digest[part * 4 + 2]) << 16 | uint32_t(digest[part * 4 + 3]) << 24));
        hashRows.push_back(row);
    }
    const char *product = faults.otherProduct ? "{00000000-0000-0000-0000-000000000002}"
                          : version == "1.1"  ? "{CF937220-C6A5-438F-AB5C-8C7CD5F6DEA3}"
                                              : "{A0595C97-DB17-429D-AB24-8594019B9A6C}";
    const std::vector<test::MsiTableData> tables = {
        {"Property",
         {{"Property", 0x2d48}, {"Value", 0x0f00}},
         {{"ProductName", ("Made Up Patch " + version).c_str()}, {"ProductCode", product}}},
        {"Directory", {{"Directory", 0x2d48}, {"Directory_Parent", 0x1d48}, {"DefaultDir", 0x0fff}}, dirs},
        {"Component",
         {{"Component", 0x2d48},
          {"ComponentId", 0x1d26},
          {"Directory_", 0x0d48},
          {"Attributes", 0x0502},
          {"Condition", 0x1dff},
          {"KeyPath", 0x1d48}},
         components},
        {"File",
         {{"File", 0x2d48},
          {"Component_", 0x0d48},
          {"FileName", 0x0fff},
          {"FileSize", 0x0104},
          {"Version", 0x1d48},
          {"Language", 0x1d14},
          {"Attributes", 0x1502},
          {"Sequence", 0x0502}},
         fileRows},
        {"MsiFileHash",
         {{"File_", 0x2d48},
          {"Options", 0x0502},
          {"HashPart1", 0x0104},
          {"HashPart2", 0x0104},
          {"HashPart3", 0x0104},
          {"HashPart4", 0x0104}},
         hashRows},
        {"Media",
         {{"DiskId", 0x2502},
          {"LastSequence", 0x0502},
          {"DiskPrompt", 0x1f40},
          {"Cabinet", 0x1dff},
          {"VolumeLabel", 0x1d20},
          {"Source", 0x1d48}},
         {{1, int32_t(files.size()), null, "#Data1.cab", "DISK1", null}}},
    };
    test::CabLayout layout;
    layout.names = {"Data1.cab"};
    layout.lzx.resize(1);
    layout.lzx[0].translationSize = 12000000;
    test::MsiLayout msi;
    if (!faults.noCabinet)
        msi.streams = {{"Data1.cab", test::makeCabinets(folders, layout)[0]}};
    const std::string ini = "[Startup]\r\nProduct=Made Up Patch\r\n";
    return test::makeInstallShieldLauncher({{"0x0409.ini", {ini.begin(), ini.end()}},
                                            {"Made Up Patch v" + version + ".msi", test::makeMsi(tables, msi)},
                                            {"Setup.ini", {ini.begin(), ini.end()}}});
}

} // namespace reluva::stlegacy::testing
