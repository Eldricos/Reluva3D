// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/translation.h"

#include "common/content_folders.h"
#include "common/subtitles.h"
#include "engines/scoobydoo/formats/sounds.h"

#include <charconv>
#include <map>
#include <utility>

namespace reluva::scoobydoo {

namespace stdfs = std::filesystem;

namespace {

// Each sounds file's list: its number, then a line for each sound with
// lips, its entry, length and name, by tabs.
class SpeechLists : public Archive {
public:
    explicit SpeechLists(std::map<std::string, std::string> lists) : _lists(std::move(lists)) {}

    std::vector<std::string> list() const override {
        std::vector<std::string> out;
        for (const auto &[name, text] : _lists)
            out.push_back(name);
        return out;
    }
    bool has(std::string_view name) const override { return _lists.count(normalizeArchiveName(name)) != 0; }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const auto found = _lists.find(normalizeArchiveName(name));
        if (found == _lists.end())
            return Error::fail("No " + std::string(name) + " among the game's sounds files");
        out.assign(found->second.begin(), found->second.end());
        return Error::success();
    }
    std::string describe() const override { return "the game's sounds' tables"; }

private:
    std::map<std::string, std::string> _lists; // by the file's normalized path
};

bool number(std::string_view text, uint32_t &out) {
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), out);
    return ec == std::errc() && end == text.data() + text.size();
}

class Adapter : public TranslationAdapter {
public:
    // Nothing the game shows is text on file: its words are in its pictures.
    std::vector<TranslatableText> text(const Archive & /*files*/) const override { return {}; }
    std::string table(std::string_view /*file*/) const override { return {}; }
    Error fill(std::string_view file, const std::vector<uint8_t> & /*bytes*/,
               const std::map<TranslationKey, std::string> & /*applied*/, std::vector<uint8_t> & /*out*/,
               size_t * /*filled*/) const override {
        return Error::fail("Jinx at the Sphinx has no text to write into " + std::string(file));
    }
    // The Sign In's name is the only text drawn in the game's own letters:
    // its font and letter map have 37 (systems/menus.md), and its letter
    // buttons are a picture of them.
    std::vector<std::string> typing() const override {
        return {"a player's name, on the Sign In screen: a to z, 0 to 9 and spaces only, as its font has no other "
                "letters"};
    }
    // Every line is said with a sound with lips, and no words of them are
    // on file; who says one isn't kept with it.
    std::vector<SubtitleLine> subtitles(const Archive &files) const override {
        std::vector<SpokenSound> sounds;
        if (spokenSounds(files, sounds))
            return {};
        std::vector<SubtitleLine> out;
        for (SpokenSound &s : sounds) {
            SubtitleLine line;
            line.sound = std::move(s.sound);
            line.length = s.length;
            out.push_back(std::move(line));
        }
        return out;
    }

protected:
    std::shared_ptr<TranslationAdapter> copy() const override { return std::make_shared<Adapter>(*this); }
};

} // namespace

Error speechFiles(const stdfs::path &release, const std::vector<ContentFolderLayer> &layers,
                  std::unique_ptr<Archive> &out) {
    std::map<std::string, std::string> lists;
    for (std::string_view name : kSpeechFiles) {
        const std::optional<stdfs::path> path = findLayeredPath(release, layers, name);
        if (!path)
            return Error::fail("The game has no " + std::string(name));
        SoundFile file;
        if (Error e = file.open(*path))
            return e;
        std::string text = std::to_string(file.fileNumber()) + "\n";
        const auto &entries = file.resources().entries();
        for (size_t i = 0; i < file.sounds().size(); ++i)
            // A name with a tab or a line's end, which none of the release's has, couldn't be listed.
            if ((file.sounds()[i].kind & kSoundLips) && entries[i].name.find_first_of("\t\n") == std::string::npos)
                text += std::to_string(i) + "\t" + std::to_string(file.sounds()[i].milliseconds()) + "\t" +
                        entries[i].name + "\n";
        lists[normalizeArchiveName(name)] = std::move(text);
    }
    out = std::make_unique<SpeechLists>(std::move(lists));
    return Error::success();
}

Error releaseFiles(const stdfs::path &release, const std::vector<stdfs::path> &over, std::unique_ptr<Archive> &out) {
    std::vector<ContentFolderLayer> layers;
    for (const stdfs::path &folder : over) {
        std::error_code ec;
        if (!stdfs::is_directory(folder, ec))
            return Error::fail("No folder " + folder.string());
        layers.push_back({folder, {}});
    }
    return speechFiles(release, layers, out);
}

Error spokenSounds(const Archive &files, std::vector<SpokenSound> &out) {
    out.clear();
    for (std::string_view name : kSpeechFiles) {
        std::vector<uint8_t> bytes;
        if (Error e = files.read(name, bytes))
            return e;
        const std::string_view text(reinterpret_cast<const char *>(bytes.data()), bytes.size());
        const std::string file = normalizeArchiveName(name);
        uint32_t fileNumber = 0;
        bool first = true;
        for (size_t at = 0; at < text.size();) {
            size_t end = text.find('\n', at);
            if (end == std::string_view::npos)
                end = text.size();
            const std::string_view line = text.substr(at, end - at);
            at = end + 1;
            if (first) {
                first = false;
                if (!number(line, fileNumber) || fileNumber > 0xffff)
                    return Error::fail(file + "'s list has no file number");
                continue;
            }
            const size_t tab1 = line.find('\t');
            const size_t tab2 = tab1 == std::string_view::npos ? tab1 : line.find('\t', tab1 + 1);
            uint32_t index = 0;
            uint32_t length = 0;
            if (tab2 == std::string_view::npos || !number(line.substr(0, tab1), index) || index > 0xffff ||
                !number(line.substr(tab1 + 1, tab2 - tab1 - 1), length))
                return Error::fail(file + "'s list has a line that isn't a sound: " + std::string(line));
            out.push_back({uint16_t(fileNumber), uint16_t(index),
                           subtitleSoundName(file + "/" + std::string(line.substr(tab2 + 1))), length});
        }
    }
    return Error::success();
}

std::shared_ptr<const TranslationAdapter> translationAdapter() {
    static const auto kAdapter = std::make_shared<Adapter>();
    return kAdapter;
}

} // namespace reluva::scoobydoo
