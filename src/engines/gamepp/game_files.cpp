// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/game_files.h"

#include "engines/gamepp/formats/model.h"

#include "audio/decode.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/stream.h"
#include "common/text.h"
#include "common/zip.h"
#include "engines/gamepp/detection.h"
#include "engines/gamepp/formats/keyboard.h"
#include "engines/gamepp/formats/text.h"
#include "image/bmp.h"

#include <algorithm>
#include <system_error>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr const char *kMovies = "Resource/Movies";
constexpr const char *kMusic = "Resource/Music";
constexpr const char *kKeyboard = "Resource/forcecommand/Focom Translation/keyboard.txt";
constexpr const char *kSubtitles = "Resource/forcecommand/Focom Translation/subtext.txt";

std::vector<std::string> filesIn(const std::filesystem::path &gameFolder, const char *folder, const char *extension) {
    std::vector<std::string> out;
    std::error_code ec;
    if (const auto found = fs::findDirectory(gameFolder, folder))
        for (const auto &file : std::filesystem::directory_iterator(*found, ec))
            if (text::toLower(file.path().extension().string()) == extension)
                out.push_back(file.path().filename().string());
    std::stable_sort(out.begin(), out.end());
    return out;
}

Error readFrom(const std::filesystem::path &gameFolder, const char *folder, const std::string &name,
               std::vector<uint8_t> &data) {
    const auto file = fs::findFile(gameFolder, std::string(folder) + "/" + name);
    return file && readFile(*file, data) ? Error::success() : Error::fail("can't be read");
}

} // namespace

Error GameFiles::open(const std::filesystem::path &gameFolder) {
    const auto main = fs::findFile(gameFolder, kMainArchive);
    if (!main)
        return Error::fail(std::string(kMainArchive) + " isn't there");
    if (Error err = _main.open(*main))
        return Error::fail(std::string(kMainArchive) + " " + err.message);
    if (const auto patch = fs::findFile(gameFolder, kPatchArchive)) {
        RpkArchive over;
        if (Error err = over.open(*patch))
            return Error::fail(std::string(kPatchArchive) + " " + err.message);
        _main.putOver(over);
    }
    const auto speech = fs::findFile(gameFolder, kSpeechArchive);
    if (speech)
        if (Error err = _speech.open(*speech))
            return Error::fail(std::string(kSpeechArchive) + " " + err.message);
    _folder = gameFolder;
    _movies = filesIn(gameFolder, kMovies, ".znm");
    _music = filesIn(gameFolder, kMusic, ".imu");
    return Error::success();
}

uint32_t GameFiles::number() const {
    uint32_t number = 0;
    for (const RpkArchive::Entry &e : _main.entries()) {
        number = crc32(reinterpret_cast<const uint8_t *>(e.name.data()), e.name.size(), number);
        number = (number << 1 | number >> 31) ^ e.size;
    }
    return number;
}

Error GameFiles::readMovie(const std::string &name, std::vector<uint8_t> &data) const {
    return readFrom(_folder, kMovies, name, data);
}

Error GameFiles::readMusic(const std::string &name, std::vector<uint8_t> &data) const {
    return readFrom(_folder, kMusic, name, data);
}

std::shared_ptr<const audio::Sound> GameFiles::sound(const RpkArchive &archive, const std::string &name) const {
    std::vector<uint8_t> data;
    auto out = std::make_shared<audio::Sound>();
    Error err = archive.read(name, data);
    if (!err)
        err = audio::decodeSound(data, *out);
    if (!err)
        return out;
    log::warning("%s: %s", name.c_str(), err.message.c_str());
    return nullptr;
}

std::string subtitleName(const std::string &file) {
    std::string out = file.substr(0, file.rfind('.'));
    for (char &c : out)
        if (c >= 'a' && c <= 'z')
            c = char(c - 'a' + 'A');
    return out;
}

std::vector<int32_t> GameFiles::keyboard() const {
    std::vector<uint8_t> data;
    const auto file = fs::findFile(_folder, kKeyboard);
    return file && readFile(*file, data) ? readKeyboard(data) : std::vector<int32_t>();
}

std::map<std::string, std::string> GameFiles::subtitles() const {
    std::map<std::string, std::string> out;
    std::vector<uint8_t> data;
    const auto file = fs::findFile(_folder, kSubtitles);
    if (!file || !readFile(*file, data))
        return out;
    // A line each: the name, a tab, what's said.
    std::string name;
    std::string said;
    bool inName = true;
    for (const uint8_t b : data) {
        const char c = char(b);
        if (c == '\n') {
            if (!inName)
                out[name] = said;
            name.clear();
            said.clear();
            inName = true;
        } else if (c == '\t' && inName) {
            inName = false;
        } else if (c != '\r') {
            (inName ? name : said) += c;
        }
    }
    return out;
}

std::vector<std::string> GameFiles::withExtension(std::string_view extension) const {
    std::vector<std::string> out;
    for (const RpkArchive::Entry &e : _main.entries())
        if (e.name.size() > extension.size() &&
            text::toLower(e.name.substr(e.name.size() - extension.size())) == extension)
            out.push_back(e.name);
    std::stable_sort(out.begin(), out.end());
    return out;
}

std::map<uint32_t, ScriptWords::Enumeration> GameFiles::enumerations() const {
    std::map<uint32_t, ScriptWords::Enumeration> out;
    std::vector<uint8_t> data;
    for (const RpkArchive::Entry &e : _main.entries()) {
        if (text::toLower(fileName(e.name)) != "enumset.pro")
            continue;
        const std::string folder = folderOf(e.name);
        Properties properties;
        ScriptWords::Enumeration enumeration;
        enumeration.name = fileName(folder);
        if (_main.read(e.name, data) || readEnumeration(data, enumeration.options) ||
            _main.read(folder + "/info.pro", data) || readProperties(data, properties))
            continue;
        if (const int32_t id = properties.number("enumID", -1); id >= 0)
            out[uint32_t(id)] = std::move(enumeration);
    }
    return out;
}

Error GameFiles::picture(const std::string &name, image::Image &out) const {
    std::vector<uint8_t> data;
    if (Error err = _main.read(name, data))
        return err;
    return decodePicture(data, out);
}

Error GameFiles::shape(const std::string &name, std::vector<uint8_t> &out) const {
    const size_t slash = name.rfind('/') + 1;
    const std::string stem = name.substr(0, name.rfind('.'));
    const bool model = name.ends_with(".rto");
    std::vector<uint8_t> data;
    int32_t id = 0;
    if (Error err = _main.read(stem + (model ? ".3dm" : ".3da"), data))
        return err;
    if (Error err = readModelId(data, id))
        return err;
    return _main.read(std::string("Subsystems/RE3D/") + (model ? "Models/" : "Animations/") + std::to_string(id) + "_" +
                          name.substr(slash),
                      out);
}

Error decodePicture(const std::vector<uint8_t> &data, image::Image &out) {
    if (data.size() < 2 || data[0] != 'B' || data[1] != 'M')
        return image::decode(data, out);
    image::Bitmap bitmap;
    if (Error err = image::decodeBmp(data, bitmap))
        return err;
    out.w = bitmap.surface.w;
    out.h = bitmap.surface.h;
    out.rgba.resize(size_t(out.w) * size_t(out.h) * 4);
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x) {
            uint8_t *to = &out.rgba[(size_t(y) * size_t(out.w) + size_t(x)) * 4];
            const uint8_t *from = bitmap.surface.row(y) + ptrdiff_t(x) * (bitmap.indexed() ? 1 : 4);
            if (bitmap.indexed())
                bitmap.palette.getColor(*from, to[0], to[1], to[2]);
            else
                std::copy_n(from, 3, to);
            to[3] = 255;
        }
    return Error::success();
}

std::string fileName(const std::string &path) {
    return path.substr(path.rfind('/') + 1);
}

std::string folderOf(const std::string &path) {
    const size_t slash = path.rfind('/');
    return slash == std::string::npos ? "" : path.substr(0, slash);
}

} // namespace reluva::gamepp
