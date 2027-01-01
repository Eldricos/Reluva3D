// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/formats/movie.h"

#include "common/fs.h"
#include "common/text.h"
#include "engines/director/formats/chunk_reader.h"

#include <optional>
#include <span>

namespace reluva::director {

namespace {

/** A file's name without its folder and extension. */
std::string stemOf(const std::string &path) {
    const std::string name = path.substr(path.find_last_of("\\/:") + 1);
    return name.substr(0, name.find_last_of('.'));
}

/** A linked cast's file: beside the movie, protected or not, whatever its folder was when the movie was made. */
std::optional<std::filesystem::path> findCast(const std::filesystem::path &folder, const std::string &made) {
    const std::string stem = stemOf(made);
    for (const char *extension : {".cxt", ".cst"})
        if (std::optional<std::filesystem::path> found = fs::findFile(folder, stem + extension))
            return found;
    return std::nullopt;
}

} // namespace

Error Movie::open(const std::filesystem::path &file) {
    _casts.clear();
    _linked.clear();
    _labels.clear();
    auto own = std::make_unique<Cast>();
    if (Error err = own->open(file))
        return err;
    const MovieFile &chunks = own->file();
    if (chunks.isCast())
        return Error::fail("is a cast, not a movie");
    ChunkReader settings(chunks.data(chunks.find("DRCF")));
    settings.seek(4);
    const int top = settings.s16();
    const int left = settings.s16();
    _stage.height = settings.s16() - top;
    _stage.width = settings.s16() - left;
    settings.seek(27);
    _stage.color = settings.byte();
    if (settings.failed())
        return Error::fail("has no settings");
    if (Error err = _score.read(chunks.data(chunks.find("VWSC"))))
        return err;
    if (const uint32_t labels = chunks.find("VWLB"))
        if (Error err = readLabels(chunks.data(labels), _labels))
            return err;
    _casts.push_back({"Internal", file, std::move(own)});
    if (Error err = openLinked(file))
        return err;
    linkCasts();
    return Error::success();
}

Error Movie::openLinked(const std::filesystem::path &file) {
    const MovieFile &chunks = _casts[0].cast->file();
    const std::span<const uint8_t> list = chunks.data(chunks.find("MCsL"));
    if (list.empty())
        return Error::success();
    ChunkReader reader(list);
    const uint32_t headerSize = reader.u32();
    const size_t count = reader.u32();
    const size_t each = reader.u16();
    std::vector<std::span<const uint8_t>> pieces;
    if (reader.failed() || !readPieces(list, headerSize, pieces) || each < 2 || pieces.size() < 1 + count * each)
        return Error::fail("has a damaged list of casts");
    for (size_t i = 1; i < count; ++i) {
        const std::string name = pieceText(pieces[1 + i * each]);
        const std::string made = pieceText(pieces[2 + i * each]);
        const std::optional<std::filesystem::path> found = findCast(file.parent_path(), made);
        if (!found)
            return Error::fail("needs the cast " + name + ", which isn't there");
        auto cast = std::make_unique<Cast>();
        if (Error err = cast->open(*found))
            return Error::fail("needs the cast " + name + ", which " + err.message);
        _casts.push_back({name, *found, std::move(cast)});
    }
    return Error::success();
}

void Movie::linkCasts() {
    for (const LinkedCast &from : _casts)
        for (const std::string &path : from.cast->linked()) {
            const Cast *found = nullptr;
            for (const LinkedCast &to : _casts)
                if (text::toLower(to.file.stem().string()) == text::toLower(stemOf(path)))
                    found = to.cast.get();
            _linked[from.cast.get()].push_back(found);
        }
}

Movie::Found Movie::find(MemberRef what, const Cast *own) const {
    const Cast *cast = nullptr;
    if (what.cast == -1) {
        cast = own;
    } else if (own) {
        const auto linked = _linked.find(own);
        if (what.cast >= 0 && linked != _linked.end() && size_t(what.cast) < linked->second.size())
            cast = linked->second[size_t(what.cast)];
    } else if (what.cast > 0 && size_t(what.cast) <= _casts.size()) {
        cast = _casts[size_t(what.cast) - 1].cast.get();
    }
    const Member *member = cast ? cast->find(what.member) : nullptr;
    return member ? Found{cast, member} : Found{};
}

} // namespace reluva::director
