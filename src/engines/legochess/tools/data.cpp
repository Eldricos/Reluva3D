// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's LEGO Chess commands for what the game's files hold: the
// archives, the models and scenes, and the chess (docs/engines/legochess/
// formats/).

#include "audio/decode.h"
#include "audio/midi.h"
#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/legochess/formats/animation.h"
#include "engines/legochess/formats/chess.h"
#include "engines/legochess/formats/game_data.h"
#include "engines/legochess/formats/res_archive.h"
#include "engines/legochess/formats/scene.h"
#include "image/image.h"
#include "video/avi.h"
#include "video/frame_decoder.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::legochess;
using namespace reluva::tool;

int fail(const std::string &what, const Error &e) {
    std::fprintf(stderr, "%s: %s\n", what.c_str(), e.message.c_str());
    return 1;
}

int usage(const char *text) {
    std::fprintf(stderr, "usage: reluva-tool legochess %s\n", text);
    return 2;
}

int cmdArchive(int argc, char **argv) {
    if (argc < 3)
        return usage("archive <file.res> [<output folder>]");
    ResArchive archive;
    if (Error e = archive.open(argv[2]))
        return fail(argv[2], e);
    if (argc < 4) {
        for (const ResArchive::Entry &entry : archive.entries())
            std::printf("%10u  %s\n", unsigned(entry.size), entry.name.c_str());
        std::printf("%zu files\n", archive.entries().size());
        return 0;
    }
    const std::filesystem::path out = argv[3];
    std::vector<uint8_t> data;
    for (const ResArchive::Entry &entry : archive.entries()) {
        if (Error e = archive.read(entry.name, data))
            return fail(argv[2], e);
        const std::filesystem::path path = out / entry.name;
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (!writeFile(path, data))
            return fail(entry.name, Error::fail("cannot be written"));
    }
    std::printf("%zu files written to %s\n", archive.entries().size(), argv[3]);
    return 0;
}

// The checks of `check`, by a file's ending: each reads one file whole.
class Checker {
public:
    explicit Checker(const GameData &data) : _data(data) {}

    // Reads every file it has a reader for; the number that couldn't be.
    size_t run() {
        const std::map<std::string, std::function<Error(const std::string &)>> readers = {
            {".msh", [this](const std::string &n) { return model(n); }},
            {".ani", [this](const std::string &n) { return animation(n); }},
            {".mod", [this](const std::string &n) { return changes(n); }},
            {".loc", [this](const std::string &n) { return textures(n); }},
            {".cam", [this](const std::string &n) { return camera(n); }},
            {".sfx", [this](const std::string &) { return _cues.parse(_bytes); }},
            {".fmp", [this](const std::string &n) { return faceMap(n); }},
            {".pal", [this](const std::string &n) { return sounds(n); }},
            {".obj", [this](const std::string &n) { return objects(n); }},
            {".cdf", [this](const std::string &) { return parsePuzzles(_bytes, _puzzles); }},
            {".bok", [this](const std::string &) { return _book.parse(_bytes); }},
            {".lcs", [this](const std::string &) { return parseSavedGames(_bytes, _games); }},
            {".bmp", [this](const std::string &) { return picture(); }},
            {".tga", [this](const std::string &) { return picture(); }},
            {".wav", [this](const std::string &) { return audio::decodeSound(_bytes, _sound); }},
            {".mid", [this](const std::string &) { return music(); }},
            {".avi", [this](const std::string &) { return film(); }},
        };
        std::map<std::string, size_t> read;
        std::map<std::string, size_t> others;
        size_t faults = 0;
        for (const std::string &name : _data.names()) {
            const std::string ending = endingOf(name);
            const auto reader = readers.find(ending);
            if (reader == readers.end()) {
                others[ending]++;
                continue;
            }
            Error e = _data.read(name, _bytes);
            if (!e)
                e = reader->second(name);
            if (e) {
                std::printf("%s: %s\n", name.c_str(), e.message.c_str());
                faults++;
            } else {
                read[ending]++;
            }
        }
        for (const auto &[ending, count] : read)
            std::printf("%s: %zu read\n", ending.c_str(), count);
        for (const auto &[ending, count] : others)
            std::printf("%s: %zu, not looked into\n", ending.empty() ? "no ending" : ending.c_str(), count);
        return faults;
    }

private:
    // Read with its model.
    Error faceMap(const std::string &name) {
        return _data.has(stemOf(name) + ".msh") ? Error{} : Error::fail("no .msh to go with it");
    }

    // With its .fmp, and every texture it names found.
    Error model(const std::string &name) {
        if (Error e = _data.readModel(stemOf(name), _model))
            return e;
        std::set<uint32_t> met;
        for (const FaceSurface &face : _model.map.faces) {
            size_t page = 0;
            if (face.texture != FaceSurface::kNoTexture && met.insert(face.texture).second &&
                !_data.findTexture(folderOf(name), face.texture, page))
                return Error::fail("texture " + std::to_string(face.texture) + " is in none of the folder's lists");
        }
        return {};
    }

    Error animation(const std::string &name) {
        if (Error e = _data.readModel(_data.modelOf(name), _model))
            return e;
        return _animation.parse(_bytes, _model.mesh.parts.size());
    }

    Error changes(const std::string &name) {
        if (Error e = _data.readModel(_data.modelOf(name), _model))
            return e;
        return _changes.parse(_bytes, _model.mesh);
    }

    // With each page's picture, and its alpha one.
    Error textures(const std::string &name) {
        if (Error e = _list.parse(_bytes))
            return e;
        image::Image page;
        for (size_t i = 0; i < _list.pages.size(); i++)
            if (Error e =
                    _data.readPage(folderOf(name), _list, i, FaceSurface::kBlended | FaceSurface::kColorKey, page))
                return e;
        return {};
    }

    // With the sounds that go with it, if it has any.
    Error camera(const std::string &name) {
        if (Error e = _camera.parse(_bytes))
            return e;
        std::vector<uint8_t> bytes;
        if (_data.read(stemOf(name) + ".sfx", bytes))
            return {};
        if (Error e = _cues.parse(bytes))
            return e;
        return _cues.frames.size() == _camera.frames.size() ? Error{}
                                                            : Error::fail("its .sfx is of another number of frames");
    }

    Error sounds(const std::string &) {
        if (Error e = _names.parse(_bytes))
            return e;
        for (const SoundNames::Sound &sound : _names.sounds)
            if (_data.soundPath(sound).empty())
                return Error::fail("no sound " + sound.name);
        return {};
    }

    // The other lists than the captures' are left from making the game.
    Error objects(const std::string &name) const {
        if (!fs::toLower(name).ends_with("/cut.obj"))
            return {};
        for (const std::string &object : parseObjectList(_bytes))
            if (!_data.has(folderOf(name) + object + ".msh") && !_data.has(folderOf(name) + object + ".ani"))
                return Error::fail("no model " + object);
        return {};
    }

    Error picture() const {
        image::Image picture;
        return image::decode(_bytes, picture);
    }

    Error music() const {
        audio::MidiSequence file;
        return audio::readMidiFile(_bytes, file);
    }

    Error film() const {
        avi::Decoder film;
        if (!film.load(std::make_unique<MemoryReadStream>(_bytes)))
            return Error::fail("not a film");
        const std::unique_ptr<video::FrameDecoder> decoder = video::makeWindowsDecoder(film.frameFormat());
        std::vector<uint8_t> frame;
        return decoder && film.readFrame(0, frame) && decoder->decode(frame.data(), uint32_t(frame.size()))
                   ? Error{}
                   : Error::fail("its first frame can't be read");
    }

    const GameData &_data;
    std::vector<uint8_t> _bytes; // the file being read
    Model _model;
    Animation _animation;
    SurfaceChanges _changes;
    TextureList _list;
    CameraPath _camera;
    SoundCues _cues;
    SoundNames _names;
    std::vector<Puzzle> _puzzles;
    OpeningBook _book;
    std::vector<SavedGame> _games;
    audio::Sound _sound;
};

int cmdCheck(int argc, char **argv) {
    if (argc < 3)
        return usage("check <game folder>");
    GameData data;
    if (Error e = data.open(argv[2]))
        return fail(argv[2], e);
    const size_t faults = Checker(data).run();
    std::printf("%zu files, %zu not read\n", data.names().size(), faults);
    return 0;
}

int cmdModel(int argc, char **argv) {
    if (argc < 4)
        return usage("model <game folder> <model, as western/red/king>");
    GameData data;
    if (Error e = data.open(argv[2]))
        return fail(argv[2], e);
    const std::string path = argv[3];
    Model model;
    if (Error e = data.readModel(path, model))
        return fail(path, e);
    const Mesh &mesh = model.mesh;
    std::printf("%s: %zu parts, %zu vertices, %zu faces, %zu materials, radius %g\n", path.c_str(), mesh.parts.size(),
                mesh.vertices.size(), mesh.faces.size(), model.map.materials.size(), double(mesh.bounds.radius));
    std::map<std::pair<uint32_t, uint32_t>, size_t> looks;
    for (const FaceSurface &face : model.map.faces)
        looks[{face.texture, face.flags}]++;
    for (const auto &[look, faces] : looks) {
        size_t page = 0;
        const TextureList *list = data.findTexture(folderOf(path), look.first, page);
        std::printf("  %-14s flags 0x%04x  %zu faces\n",
                    list ? list->pictureName(uint32_t(page)).c_str() : "no texture", unsigned(look.second), faces);
    }
    std::vector<uint8_t> bytes;
    if (!data.read(path + ".ani", bytes)) {
        Animation animation;
        if (Error e = animation.parse(bytes, mesh.parts.size()))
            return fail(path + ".ani", e);
        std::printf("  animated for %zu frames\n", animation.frames());
    }
    if (!data.read(path + ".mod", bytes)) {
        SurfaceChanges changes;
        if (Error e = changes.parse(bytes, mesh))
            return fail(path + ".mod", e);
        size_t count = 0;
        for (const auto &frame : changes.frames)
            count += frame.size();
        std::printf("  its faces changed %zu times in %zu frames\n", count, changes.frames.size());
    }
    return 0;
}

int cmdPuzzles(int argc, char **argv) {
    if (argc < 3)
        return usage("puzzles <file.cdf> [<puzzle, from 0>]");
    std::vector<uint8_t> data;
    std::vector<Puzzle> puzzles;
    if (!readFile(argv[2], data))
        return fail(argv[2], Error::fail("cannot be read"));
    if (Error e = parsePuzzles(data, puzzles))
        return fail(argv[2], e);
    if (argc < 4) {
        size_t used = 0;
        for (size_t i = 0; i < puzzles.size(); i++) {
            const Puzzle &puzzle = puzzles[i];
            if (puzzle.kind == Puzzle::Kind::kUnused)
                continue;
            used++;
            size_t right = 0;
            for (const Puzzle::Answers &answers : puzzle.answers)
                right += answers.right();
            const std::string from = puzzle.kind == Puzzle::Kind::kOnePiece
                                         ? "the piece on " + squareName(size_t(puzzle.y) * 8 + puzzle.x)
                                         : "any of " + std::to_string(puzzle.answers.size()) + " pieces";
            std::printf("%3zu  %s, %zu right\n", i, from.c_str(), right);
        }
        std::printf("%zu puzzles of %zu\n", used, puzzles.size());
        return 0;
    }
    const size_t index = size_t(std::strtoul(argv[3], nullptr, 10));
    if (index >= puzzles.size())
        return fail(argv[3], Error::fail("there's no such puzzle"));
    const Puzzle &puzzle = puzzles[index];
    for (size_t square = 0; square < 64; square++)
        std::printf("%c%s", Puzzle::pieceLetter(puzzle.board[square]), square % 8 == 7 ? "\n" : " ");
    for (const Puzzle::Answers &answers : puzzle.answers) {
        std::printf("%s:", squareName(size_t(answers.y) * 8 + answers.x).c_str());
        std::map<uint8_t, std::string> said;
        for (size_t square = 0; square < 64; square++)
            said[answers.squares[square]] += " " + squareName(square);
        for (const auto &[number, squares] : said) {
            const char *hint = puzzleHint(number);
            std::printf(" %s%s;", hint ? hint : "nothing said", squares.size() > 60 ? " elsewhere" : squares.c_str());
        }
        std::printf("\n");
    }
    return 0;
}

int cmdBook(int argc, char **argv) {
    if (argc < 3)
        return usage("book <RCBOOK.BOK> [<moves, as e2e4 e7e5>]");
    std::vector<uint8_t> data;
    OpeningBook book;
    if (!readFile(argv[2], data))
        return fail(argv[2], Error::fail("cannot be read"));
    if (Error e = book.parse(data))
        return fail(argv[2], e);
    uint16_t at = book.moves.empty() ? OpeningBook::kNone : 0;
    for (int i = 3; i < argc; i++) {
        while (at != OpeningBook::kNone && book.moves[at].name() != argv[i])
            at = book.moves[at].next;
        if (at == OpeningBook::kNone)
            return fail(argv[i], Error::fail("the book doesn't have that move there"));
        at = book.moves[at].reply;
    }
    for (; at != OpeningBook::kNone; at = book.moves[at].next)
        std::printf("%s  score %6d  %5u moves after it\n", book.moves[at].name().c_str(), int(book.moves[at].score),
                    unsigned(book.moves[at].replies));
    std::printf("%zu moves in the book\n", book.moves.size());
    return 0;
}

int cmdSaves(int argc, char **argv) {
    if (argc < 3)
        return usage("saves <file.lcs>");
    std::vector<uint8_t> data;
    std::vector<SavedGame> games;
    if (!readFile(argv[2], data))
        return fail(argv[2], Error::fail("cannot be read"));
    if (Error e = parseSavedGames(data, games))
        return fail(argv[2], e);
    for (size_t i = 0; i < games.size(); i++) {
        if (!games[i].used)
            continue;
        std::printf("%zu  \"%s\"  %zu moves:", i + 1, games[i].name.c_str(), games[i].moves.size());
        for (const SavedGame::Move &move : games[i].moves)
            std::printf(" %s%s", squareName(move.from).c_str(), squareName(move.to).c_str());
        std::printf("\n");
    }
    return 0;
}

const Commands kCommands(
    "legochess",
    {
        {"archive", "<file.res> [<output folder>]", "list a .res archive's files, or write them out", cmdArchive},
        {"check", "<game folder>", "read every file whose format is known, archives too, and say which can't be",
         cmdCheck},
        {"model", "<game folder> <model>", "a model's parts, faces, textures and animation (western/red/king)",
         cmdModel},
        {"puzzles", "<file.cdf> [<puzzle>]", "the tutorial's puzzles, or one's board and answers", cmdPuzzles},
        {"book", "<RCBOOK.BOK> [<moves>...]", "the opening moves the computer knows, after others (e2e4 e7e5)",
         cmdBook},
        {"saves", "<file.lcs>", "the games a player has saved, and their moves", cmdSaves},
    });

} // namespace
