// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey command that decodes every sound and film of an
// install: the stream folders' `.wav` files past their wrapping, the
// archives' WAV resources, and every frame of every film with its sound.

#include "audio/sound.h"
#include "common/fs.h"
#include "common/md5.h"
#include "devtools/tool.h"
#include "engines/odyssey/formats/erf_archive.h"
#include "engines/odyssey/formats/key.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/rim_archive.h"
#include "engines/odyssey/formats/sound.h"
#include "engines/odyssey/tools/checks.h"
#include "video/bink.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
namespace stdfs = std::filesystem;
using odyssey::tools::InstallArchive;

constexpr uint16_t kWAVType = 4;

class MediaCheck {
public:
    explicit MediaCheck(bool hash) : _hash(hash) {}

    void sound(const std::string &name, const std::vector<uint8_t> &data) {
        size_t start = 0;
        const odyssey::SoundWrapping wrapping = odyssey::soundWrapping(data, start);
        audio::Sound s;
        if (Error err = odyssey::decodeGameSound(data, s)) {
            _failures.push_back(name + ": " + err.message);
            return;
        }
        ++_sounds[size_t(wrapping)];
        _soundSeconds += s.rate ? double(s.frames()) / s.rate : 0;
        if (_hash) {
            hashName(_soundMd5, name);
            _soundMd5.update(s.samples.data(), s.samples.size() * sizeof(int16_t));
        }
    }

    void film(const std::string &name, std::vector<uint8_t> data) {
        bink::Movie movie;
        if (Error err = movie.open(std::move(data))) {
            _failures.push_back(name + ": " + err.message);
            return;
        }
        std::vector<int16_t> sound;
        std::vector<uint8_t> rgba;
        bool more = true;
        uint32_t frames = 0;
        if (_hash)
            hashName(_filmMd5, name);
        while (more) {
            sound.clear();
            if (Error err = movie.nextFrame(more, &sound)) {
                _failures.push_back(name + ": frame " + std::to_string(frames) + ": " + err.message);
                return;
            }
            if (!more)
                break;
            ++frames;
            _filmSamples += sound.size();
            if (_hash) {
                movie.toRgba(rgba);
                _filmMd5.update(rgba.data(), rgba.size());
                _filmMd5.update(sound.data(), sound.size() * sizeof(int16_t));
            }
        }
        if (frames != movie.frameCount()) {
            _failures.push_back(name + ": " + std::to_string(frames) + " of its " + std::to_string(movie.frameCount()) +
                                " frames decoded");
            return;
        }
        ++_films;
        _filmFrames += frames;
        _filmSeconds += movie.rateNumerator() ? double(frames) * movie.rateDenominator() / movie.rateNumerator() : 0;
    }

    void fail(const std::string &why) { _failures.push_back(why); }

    bool report(double seconds) const {
        const auto md5 = [&](const Md5 &m) { return _hash ? "; md5 " + Md5(m).hexDigest() : std::string(); };
        std::printf("sounds: %zu plain WAV, %zu MP3 after an empty header, %zu WAV after MP3 frames; %.1f hours%s\n",
                    _sounds[0], _sounds[1], _sounds[2], _soundSeconds / 3600, md5(_soundMd5).c_str());
        std::printf("films: %zu, %zu frames, %.1f minutes, %zu sound samples%s\n", _films, _filmFrames,
                    _filmSeconds / 60, _filmSamples, md5(_filmMd5).c_str());
        for (const std::string &f : _failures)
            std::printf("failed: %s\n", f.c_str());
        std::printf("media: %zu sounds and %zu films decoded in %.0f s; %zu failures\n",
                    _sounds[0] + _sounds[1] + _sounds[2], _films, seconds, _failures.size());
        return _failures.empty();
    }

private:
    static void hashName(Md5 &md5, const std::string &name) {
        md5.update(name.data(), name.size());
        md5.update("\n", 1);
    }

    bool _hash = false;
    size_t _sounds[3] = {};
    double _soundSeconds = 0;
    size_t _films = 0;
    size_t _filmFrames = 0;
    size_t _filmSamples = 0;
    double _filmSeconds = 0;
    std::vector<std::string> _failures;
    Md5 _soundMd5;
    Md5 _filmMd5;
};

std::string relativeName(const stdfs::path &path, const stdfs::path &root) {
    return path.lexically_relative(root).generic_string();
}

// The WAV resources of an archive.
template<class A>
void archiveSounds(const stdfs::path &root, const stdfs::path &path, MediaCheck &check) {
    A archive;
    if (Error err = archive.open(path)) {
        check.fail(err.message);
        return;
    }
    std::vector<uint8_t> data;
    for (const typename A::Entry &e : archive.entries()) {
        if (e.type != kWAVType)
            continue;
        const std::string name = relativeName(path, root) + "/" + odyssey::resourceName(e.resref, e.type);
        if (Error err = archive.read(e, data))
            check.fail(name + ": " + err.message);
        else
            check.sound(name, data);
    }
}

void keySounds(const stdfs::path &root, const stdfs::path &path, MediaCheck &check) {
    odyssey::KeyArchive key;
    if (Error err = key.open(path)) {
        check.fail(err.message);
        return;
    }
    std::vector<uint8_t> data;
    for (const odyssey::KeyFile::Resource &r : key.key().resources()) {
        if (r.type != kWAVType)
            continue;
        const std::string name =
            relativeName(key.bifPath(r.bif()), root) + "/" + odyssey::resourceName(r.resref, r.type);
        if (Error err = key.read(r, data))
            check.fail(name + ": " + err.message);
        else
            check.sound(name, data);
    }
}

// A folder's files with an extension, all the way down, in the order
// Windows lists them.
std::vector<stdfs::path> filesUnder(const stdfs::path &root, const char *folder, const char *extension) {
    std::vector<stdfs::path> out;
    const auto dir = fs::findDirectory(root, folder);
    if (!dir)
        return out;
    std::error_code ec;
    for (const auto &entry : stdfs::recursive_directory_iterator(*dir, ec)) {
        if (!entry.is_regular_file())
            continue;
        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (ext == extension)
            out.push_back(entry.path());
    }
    std::stable_sort(out.begin(), out.end(), [](const stdfs::path &a, const stdfs::path &b) {
        return fs::windowsNameLess(a.generic_string(), b.generic_string());
    });
    return out;
}

int cmdMedia(int argc, char **argv) {
    bool hash = false;
    bool sounds = true;
    bool films = true;
    for (int i = 3; i < argc; ++i) {
        if (std::strcmp(argv[i], "-hash") == 0)
            hash = true;
        else if (std::strcmp(argv[i], "-sounds") == 0)
            films = false;
        else if (std::strcmp(argv[i], "-films") == 0)
            sounds = false;
        else
            argc = 0;
    }
    if (argc < 3 || (!sounds && !films)) {
        std::fprintf(stderr, "usage: reluva-tool odyssey media <game folder> [-sounds | -films] [-hash]\n");
        return 2;
    }
    const auto started = std::chrono::steady_clock::now();
    const stdfs::path root = argv[2];
    MediaCheck check(hash);
    Bytes data;
    if (sounds) {
        for (const InstallArchive &a : odyssey::tools::installArchives(root)) {
            switch (a.kind) {
            case InstallArchive::Kind::kKey:
                keySounds(root, a.path, check);
                break;
            case InstallArchive::Kind::kERF:
                archiveSounds<odyssey::ERFArchive>(root, a.path, check);
                break;
            case InstallArchive::Kind::kRIM:
                archiveSounds<odyssey::RIMArchive>(root, a.path, check);
                break;
            }
        }
        for (const char *folder : {"streamwaves", "streammusic", "streamsounds", "launcher"})
            for (const stdfs::path &p : filesUnder(root, folder, ".wav")) {
                if (!readFile(p.string().c_str(), data))
                    check.fail(relativeName(p, root) + ": can't be read");
                else
                    check.sound(relativeName(p, root), data);
            }
    }
    if (films)
        for (const stdfs::path &p : filesUnder(root, "movies", ".bik")) {
            if (!readFile(p.string().c_str(), data))
                check.fail(relativeName(p, root) + ": can't be read");
            else
                check.film(relativeName(p, root), data);
        }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return check.report(seconds) ? 0 : 1;
}

const Commands kCommands("odyssey",
                         {
                             {"media", "<game folder> [-sounds | -films] [-hash]",
                              "decode every sound of an install, in the stream folders past their wrapping and in "
                              "the archives, and every frame of every film with its sound; count each kind and list "
                              "every failure (-hash: an MD5 of the samples and pictures)",
                              cmdMedia},
                         });

} // namespace
