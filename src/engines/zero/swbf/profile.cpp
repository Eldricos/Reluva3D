// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/swbf/profile.h"

#include "common/save_replace.h"
#include "common/text.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <locale>
#include <map>
#include <sstream>

namespace reluva::zero::swbf {

namespace {

constexpr const char *kHeading = "Zero profile 1";

constexpr ControlCode device(int number) {
    return ControlCode((number + 1) << 8);
}

constexpr ControlCode kMouse1 = device(kMouseButtonControl);
constexpr ControlCode kMouse2 = device(kMouseButtonControl + 1);
constexpr ControlCode kMouse3 = device(kMouseButtonControl + 2);
constexpr ControlCode kMouse4 = device(kMouseButtonControl + 3);
constexpr ControlCode kWheelUp = device(kMouseWheelControl);
constexpr ControlCode kWheelDown = device(kMouseWheelControl + 1);

using Keys = std::array<std::array<ControlCode, 2>, kControlActions>;

// On foot and in vehicles: a DirectInput key code, or a device's button, for
// each action in the program's order.
constexpr Keys kGroundKeys = {
    {{kMouse1, 0}, {kMouse2, 0xb8}, {0x39, 0},    {0x2e, 0x9d}, {0x2c, kMouse3}, {0x10, kMouse4},  {0x13, 0x1c},
     {0x12, 0x52}, {0x3b, 0},       {0x3c, 0},    {0x3d, 0},    {0x3e, 0},       {0x21, kWheelUp}, {0, kWheelDown},
     {0x22, 0},    {0, 0},          {0x2d, 0},    {0x0f, 0},    {0x14, 0},       {0x15, 0},        {0x3f, 0},
     {0x40, 0},    {0x41, 0},       {0x42, 0},    {0x43, 0},    {0x44, 0},       {0x57, 0},        {0x58, 0},
     {0x32, 0},    {0x19, 0},       {0, 0},       {0, 0},       {device(64), 0}, {device(65), 0},  {0, 0},
     {0x20, 0xcd}, {0x1e, 0xcb},    {0x11, 0xc8}, {0x1f, 0xd0}, {0, 0},          {0, 0},           {0, 0},
     {0, 0}}};

// In a flyer the keys that step aside turn instead.
constexpr Keys flyerKeys() {
    Keys keys = kGroundKeys;
    keys[35] = {0, 0xcd};
    keys[36] = {0, 0xcb};
    keys[39] = {0x20, 0};
    keys[40] = {0x1e, 0};
    return keys;
}

// Reads and writes a profile's fields by name, whichever way.
class Fields {
public:
    /** Writing. */
    Fields() { _out.imbue(std::locale::classic()); }
    /** Reading what `text` has. */
    explicit Fields(const std::string &text) : _reading(true) {
        std::istringstream in(text);
        for (std::string line; std::getline(in, line);)
            if (const size_t space = line.find(' '); space != std::string::npos)
                _lines[line.substr(0, space)] = line.substr(space + 1);
    }

    template<typename T>
    void value(const std::string &name, T &field) {
        if (!_reading) {
            _out << name << ' ' << +field << '\n';
            return;
        }
        const auto it = _lines.find(name);
        if (it == _lines.end())
            return;
        std::istringstream in(it->second);
        in.imbue(std::locale::classic());
        if constexpr (std::is_same_v<T, float>) {
            // Not from_chars, which some compilers lack for floats.
            float v = 0;
            if (in >> v)
                field = v;
        } else {
            long long v = 0;
            if (in >> v)
                field = T(v);
        }
    }
    void value(const std::string &name, std::string &field) {
        if (!_reading)
            _out << name << ' ' << field << '\n';
        else if (const auto it = _lines.find(name); it != _lines.end())
            field = it->second;
    }
    template<typename List>
    void list(const std::string &name, List &fields) {
        int i = 0;
        for (auto &field : fields)
            value(name + std::to_string(i++), field);
    }
    std::string text() const { return _out.str(); }

private:
    bool _reading = false;
    std::map<std::string, std::string> _lines;
    std::ostringstream _out;
};

void visit(Fields &f, Profile &p) {
    std::string name = toUtf8(p.name);
    f.value("name", name);
    p.name = toUtf16(name);
    f.value("difficulty", p.difficulty);
    f.value("autoAim", p.autoAim);
    f.value("heroes", p.heroes);
    f.value("firstPerson", p.firstPerson);
    f.value("allMetagameMaps", p.allMetagameMaps);
    f.value("friendlyFire", p.friendlyFire);
    f.value("toolTips", p.toolTips);
    f.list("progress", p.progress);
    f.value("unlocked", p.unlocked);
    f.value("music", p.music);
    f.value("effects", p.effects);
    f.value("voice", p.voice);
    f.value("master", p.master);
    f.value("mixConfig", p.mixConfig);
    f.value("hardwareEffects", p.hardwareEffects);
    f.value("bassManagement", p.bassManagement);
    f.list("flipped", p.flipped);
    f.list("mouseSpeed", p.mouseSpeed);
    f.list("stickSpeed", p.stickSpeed);
    for (size_t mode = 0; mode < p.keys.size(); ++mode)
        for (size_t action = 0; action < p.keys[mode].size(); ++action)
            f.list("key" + std::to_string(mode) + "." + std::to_string(action) + ".", p.keys[mode][action]);
    f.value("width", p.video.width);
    f.value("height", p.video.height);
    f.value("multisampleType", p.video.multisampleType);
    f.value("multisampleQuality", p.video.multisampleQuality);
    f.value("textureDetail", p.video.textureDetail);
    f.value("textureQuality", p.video.textureQuality);
    f.value("waterQuality", p.video.waterQuality);
    f.value("terrainQuality", p.video.terrainQuality);
    f.value("particleQuality", p.video.particleQuality);
    f.value("shadowQuality", p.video.shadowQuality);
    f.value("specularQuality", p.video.specularQuality);
    f.value("bumpMapping", p.video.bumpMapping);
    f.value("motionBlur", p.video.motionBlur);
    f.value("distortion", p.video.distortion);
    f.value("windowed", p.video.windowed);
    f.value("vsync", p.video.vsync);
    f.value("brightness", p.video.brightness);
    f.value("contrast", p.video.contrast);
    f.value("viewDistance", p.video.viewDistance);
    f.value("lodDistance", p.video.lodDistance);
    f.value("appearOffline", p.appearOffline);
    f.value("voiceMask", p.voiceMask);
    f.value("televisionVolume", p.televisionVolume);
    f.value("recordVolume", p.recordVolume);
    f.value("playVolume", p.playVolume);
    f.value("connection", p.connection);
    f.value("turnsPerSecond", p.turnsPerSecond);
    f.value("icon", p.icon);
    f.value("joinAddress", p.joinAddress);
    f.value("accountName", p.account[0]);
    f.value("accountAddress", p.account[1]);
    f.value("accountKept", p.accountKept);
}

} // namespace

std::array<std::array<std::array<ControlCode, 2>, kControlActions>, kControlModes> Profile::defaultKeys() {
    return {kGroundKeys, kGroundKeys, flyerKeys()};
}

void Profile::resetControls(int mode) {
    if (mode < 0 || mode >= kControlModes)
        return;
    const auto m = size_t(mode);
    keys[m] = defaultKeys()[m];
    flipped[m] = mode == 2;
    mouseSpeed[m] = 5;
    stickSpeed[m] = 5;
    changed = true;
}

void Profile::resetSound() {
    const Profile fresh;
    music = fresh.music;
    effects = fresh.effects;
    voice = fresh.voice;
    master = fresh.master;
    mixConfig = fresh.mixConfig;
    hardwareEffects = fresh.hardwareEffects;
    bassManagement = fresh.bassManagement;
    changed = true;
}

void Profile::resetGame() {
    const Profile fresh;
    difficulty = fresh.difficulty;
    autoAim = fresh.autoAim;
    heroes = fresh.heroes;
    firstPerson = fresh.firstPerson;
    allMetagameMaps = fresh.allMetagameMaps;
    friendlyFire = fresh.friendlyFire;
    changed = true;
}

std::string Profile::write() const {
    Fields fields;
    Profile copy = *this;
    visit(fields, copy);
    return std::string(kHeading) + "\n" + fields.text();
}

Error Profile::read(const std::string &text) {
    if (text.compare(0, std::string(kHeading).size(), kHeading) != 0)
        return Error::fail("This isn't a player's profile");
    Fields fields(text);
    Profile read;
    visit(fields, read);
    read.changed = false;
    *this = std::move(read);
    return Error::success();
}

std::string toUtf8(const std::u16string &text) {
    return text::utf16leToUtf8(reinterpret_cast<const uint16_t *>(text.data()), text.size());
}

std::u16string toUtf16(const std::string &text) {
    std::u16string out;
    for (size_t i = 0; i < text.size();) {
        const uint32_t code = text::nextUtf8(text, i);
        if (code >= 0x10000) {
            out += char16_t(0xd800 + ((code - 0x10000) >> 10));
            out += char16_t(0xdc00 + ((code - 0x10000) & 0x3ff));
        } else {
            out += char16_t(code);
        }
    }
    return out;
}

std::filesystem::path SavedFiles::pathOf(const std::u16string &name) const {
    // Any name has a file: what a file's name can't have is written as its code.
    std::string file;
    for (const char c : toUtf8(name)) {
        const auto byte = uint8_t(c);
        if (std::isalnum(byte) || c == ' ' || c == '-' || c == '_')
            file += c;
        else
            file += text::format("%%%02x", unsigned(byte));
    }
    return _folder / (file + _extension);
}

std::vector<SavedFiles::Entry> SavedFiles::list() const {
    std::vector<Entry> out;
    std::error_code ec;
    for (const auto &file : std::filesystem::directory_iterator(_folder, ec)) {
        if (file.path().extension() != _extension)
            continue;
        const std::string stem = file.path().stem().string();
        std::string name;
        for (size_t i = 0; i < stem.size(); ++i) {
            if (stem[i] == '%' && i + 2 < stem.size()) {
                name += char(std::strtoul(stem.substr(i + 1, 2).c_str(), nullptr, 16));
                i += 2;
            } else {
                name += stem[i];
            }
        }
        Entry entry;
        entry.name = toUtf16(name);
        const auto age = std::filesystem::file_time_type::clock::now() - file.last_write_time(ec);
        const auto when = std::chrono::system_clock::now() - age;
        entry.modified = std::chrono::duration_cast<std::chrono::seconds>(when.time_since_epoch()).count();
        out.push_back(std::move(entry));
    }
    std::stable_sort(out.begin(), out.end(), [](const Entry &a, const Entry &b) { return a.name < b.name; });
    return out;
}

bool SavedFiles::has(const std::u16string &name) const {
    std::error_code ec;
    return std::filesystem::is_regular_file(pathOf(name), ec);
}

std::optional<std::string> SavedFiles::load(const std::u16string &name) const {
    std::ifstream in(pathOf(name), std::ios::binary);
    if (!in)
        return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(in), {});
}

bool SavedFiles::save(const std::u16string &name, const std::string &text) const {
    return replaceSaveFile(pathOf(name), {reinterpret_cast<const uint8_t *>(text.data()), text.size()});
}

bool SavedFiles::remove(const std::u16string &name) const {
    std::error_code ec;
    return std::filesystem::remove(pathOf(name), ec);
}

} // namespace reluva::zero::swbf
