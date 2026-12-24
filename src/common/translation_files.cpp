// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/translation_files.h"

#include "common/archive.h"
#include "common/content_session.h"
#include "common/mod_directory_archive.h"

#include <mutex>
#include <set>
#include <utility>

namespace reluva {

namespace {

class TranslatedFiles : public Archive {
public:
    TranslatedFiles(std::unique_ptr<Archive> files, std::shared_ptr<const TranslationAdapter> adapter,
                    std::map<TranslationKey, std::string> applied, std::shared_ptr<const Archive> pack)
        : _files(std::move(files)), _adapter(std::move(adapter)), _applied(std::move(applied)), _pack(std::move(pack)) {
        for (const auto &[key, text] : _applied)
            _filledFiles.insert(key.file);
        if (_pack)
            for (std::string &file : _adapter->packFiles(*_pack, *_files))
                _packFiles.insert(std::move(file));
    }

    std::vector<std::string> list() const override { return _files->list(); }
    bool has(std::string_view name) const override { return _files->has(name); }
    Error read(std::string_view name, std::vector<uint8_t> &out) const override {
        const std::string file = normalizeArchiveName(name);
        if (_packFiles.count(file))
            return _pack->read(file, out);
        if (!_filledFiles.count(file))
            return _files->read(name, out);
        std::lock_guard lock(_mutex);
        const auto kept = _filled.find(file);
        if (kept != _filled.end()) {
            out = kept->second;
            return Error::success();
        }
        std::vector<uint8_t> bytes;
        if (Error e = _files->read(name, bytes))
            return e;
        std::vector<uint8_t> filled;
        if (Error e = _adapter->fill(file, bytes, _applied, filled))
            return e;
        out = _filled.emplace(file, std::move(filled)).first->second;
        return Error::success();
    }
    std::string describe() const override { return _files->describe() + ", translated"; }
    const Archive &underlying() const override { return _files->underlying(); }

private:
    std::unique_ptr<Archive> _files;
    std::shared_ptr<const TranslationAdapter> _adapter;
    std::map<TranslationKey, std::string> _applied;
    std::set<std::string> _filledFiles;
    std::shared_ptr<const Archive> _pack;
    std::set<std::string> _packFiles;
    // Filled once each: a game may read a file again (AWE's tables at each act).
    mutable std::mutex _mutex;
    mutable std::map<std::string, std::vector<uint8_t>> _filled;
};

} // namespace

std::unique_ptr<Archive> translatedFiles(std::unique_ptr<Archive> files,
                                         std::shared_ptr<const TranslationAdapter> adapter,
                                         std::map<TranslationKey, std::string> applied,
                                         std::shared_ptr<const Archive> pack) {
    return std::make_unique<TranslatedFiles>(std::move(files), std::move(adapter), std::move(applied), std::move(pack));
}

std::vector<TranslationLine> exportTranslation(const TranslationAdapter &adapter,
                                               const std::vector<TranslatableText> &game,
                                               const std::vector<TranslationLine> &pack) {
    std::vector<TranslationLine> out = pack;
    std::set<TranslationKey> have;
    for (const auto &line : pack)
        have.insert(line.key);
    for (const auto &text : game)
        if (have.insert(text.key).second)
            out.push_back({text.key, text.english, {}, adapter.table(text.key.file), 0});
    return out;
}

Error readTranslationFolder(const std::filesystem::path &folder, TranslationPack &out) {
    auto files = std::make_shared<ModDirectoryArchive>();
    if (Error e = files->open(folder))
        return e;
    TranslationPack pack;
    if (Error e = readTranslationPack(*files, pack.lines))
        return e;
    pack.files = std::move(files);
    out = std::move(pack);
    return Error::success();
}

Error applyTranslationFolder(std::shared_ptr<const TranslationAdapter> adapter, const std::filesystem::path &folder,
                             const std::string &name, std::unique_ptr<Archive> &files, std::vector<std::string> *log) {
    TranslationPack pack;
    if (Error e = readTranslationFolder(folder, pack))
        return Error::fail("The translation " + name + " can't be read: " + e.message);
    const auto game = adapter->text(*files);
    TranslationCheck check = checkTranslation(pack.lines, game);
    const auto replaced = adapter->packFiles(*pack.files, *files);
    if (log) {
        log->push_back("Translation: " + name + ", " + std::to_string(check.applied.size()) + " of the game's " +
                       std::to_string(game.size()) + " lines shown");
        if (!check.outOfDate.empty())
            log->push_back("Translation: " + std::to_string(check.outOfDate.size()) +
                           " lines out of date, shown in English (the game's text changed since)");
        if (!check.unknown.empty())
            log->push_back("Translation: " + std::to_string(check.unknown.size()) +
                           " lines for text the game doesn't have, left out");
        for (const std::string &file : replaced)
            log->push_back("Translation: its " + file + " in place of the game's");
    }
    files = translatedFiles(std::move(files), std::move(adapter), std::move(check.applied), pack.files);
    return Error::success();
}

Error applyTranslation(std::shared_ptr<const TranslationAdapter> adapter, const ContentSession &session,
                       std::unique_ptr<Archive> &files, std::vector<std::string> *log) {
    const ContentTranslation *translation = session.translation();
    if (!translation)
        return Error::success();
    const std::string name = translation->info.name.empty() ? translation->info.id : translation->info.name;
    return applyTranslationFolder(std::move(adapter), translation->folder,
                                  name + " (" + translation->info.translationLanguage + ")", files, log);
}

Error translationProgress(const std::shared_ptr<const TranslationAdapter> &adapter, std::unique_ptr<Archive> files,
                          const std::filesystem::path &packFolder, TranslationProgress &out) {
    TranslationPack pack;
    if (Error e = readTranslationFolder(packFolder, pack))
        return e;
    files = translatedFiles(std::move(files), adapter, {}, pack.files);
    // Fonts that can't be read leave the letters unchecked.
    TranslationFonts fonts;
    (void)adapter->letters(*files, true, fonts);
    const auto text = adapter->text(*files);
    out = translationProgress(checkTranslation(pack.lines, text, fonts), text.size());
    return Error::success();
}

} // namespace reluva
