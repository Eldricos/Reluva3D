// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Family Feud commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/familyfeud/formats/player_files.h"
#include "engines/familyfeud/game_data.h"
#include "image/image.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva::tool;
using namespace reluva::familyfeud;

int usage(const char *rest) {
    std::fprintf(stderr, "usage: reluva-tool familyfeud %s\n", rest);
    return 2;
}

int failed(const reluva::Error &err) {
    std::fprintf(stderr, "%s\n", err.message.c_str());
    return 1;
}

// Every file in a game's folder, with its size: where to start.
int cmdFiles(int argc, char **argv) {
    if (argc < 3)
        return usage("files <game folder>");
    std::error_code ec;
    const std::filesystem::path root = argv[2];
    for (const auto &entry : std::filesystem::recursive_directory_iterator(root, ec))
        if (entry.is_regular_file())
            std::printf("%12llu  %s\n", static_cast<unsigned long long>(entry.file_size()),
                        entry.path().lexically_relative(root).generic_string().c_str());
    if (ec) {
        std::fprintf(stderr, "%s: %s\n", argv[2], ec.message().c_str());
        return 1;
    }
    return 0;
}

// How many bytes of each picture file no picture takes.
void checkPictures(const std::filesystem::path &folder, const GameData &data) {
    std::map<std::string, std::vector<bool>> used;
    const std::vector<NamedPicture> all = data.allPictures();
    for (const NamedPicture &p : all) {
        std::vector<bool> &bytes = used[p.file];
        if (bytes.empty()) {
            std::error_code ec;
            const auto path = reluva::fs::findFile(folder, p.file);
            bytes.resize(path ? size_t(std::filesystem::file_size(*path, ec)) : 0);
        }
        for (size_t i = p.spec.offset; i < std::min(bytes.size(), p.spec.offset + p.spec.size()); ++i)
            bytes[i] = true;
    }
    std::printf("%zu pictures in %zu files\n", all.size(), used.size());
    for (const auto &[name, bytes] : used)
        if (const auto unused = std::count(bytes.begin(), bytes.end(), false))
            std::printf("  %s: %td bytes that no picture takes\n", name.c_str(), unused);
}

// What play has written in the game's folder, if it has.
void checkRecords(const std::filesystem::path &folder) {
    std::vector<uint8_t> bytes;
    if (const auto path = reluva::fs::findFile(folder, "champs.lst"); path && reluva::readFile(*path, bytes))
        std::printf("champs.lst: %zu champions\n", readChampions(bytes).size());
    if (const auto path = reluva::fs::findFile(folder, "flags.ff"); path && reluva::readFile(*path, bytes)) {
        const QuestionFlags flags = readQuestionFlags(bytes);
        const auto asked = [](const auto &files) {
            int n = 0;
            for (const auto &sets : files)
                n += int(sets[0] != 0) + int(sets[1] != 0);
            return n;
        };
        std::printf("flags.ff: %d sets asked in rounds, %d in Fast Money\n", asked(flags.rounds),
                    asked(flags.fastMoney));
    }
}

// Reads every file to its end.
int cmdCheck(int argc, char **argv) {
    const bool withRecords = argc != 4 || std::string(argv[3]) != "--without-records";
    if (argc != 3 && withRecords)
        return usage("check <game folder> [--without-records]");
    const std::filesystem::path folder = argv[2];
    GameData data;
    if (const reluva::Error err = data.open(folder))
        return failed(err);
    const Program &program = data.program();
    size_t notes = 0;
    for (size_t i = 0; i < size_t(TuneId::kCount); ++i)
        notes += program.tune(TuneId(i)).notes.size();
    std::printf("menu.exe: %zu tunes of %zu notes, %zu letters and %zu pairs tried as others\n", size_t(TuneId::kCount),
                notes, program.letterSwaps().size(), program.pairSwaps().size());
    std::printf("fonts: %d and %d characters\n", data.smallFont().count(), data.largeFont().count());
    checkPictures(folder, data);

    int wrong = 0;
    for (const bool fastMoney : {false, true}) {
        const int files = fastMoney ? kFastMoneyFiles : kRoundFiles;
        size_t answers = 0;
        for (int i = 1; i <= files; ++i) {
            QuestionFile questions;
            if (const reluva::Error err = data.questions(fastMoney, i, questions)) {
                std::printf("  %s\n", err.message.c_str());
                ++wrong;
                continue;
            }
            for (const QuestionSet &set : questions.sets)
                for (const Question &question : set)
                    answers += question.answers.size();
            if (questions.unread)
                std::printf("  %s: %zu bytes after its last question\n", questionFileName(fastMoney, i).c_str(),
                            questions.unread);
        }
        std::printf("%s: %d files, %zu answers\n", fastMoney ? "Fast Money" : "rounds", files, answers);
    }

    if (withRecords)
        checkRecords(folder);
    std::printf("%s\n", wrong ? "Some files can't be read." : "Every file is read.");
    return wrong ? 1 : 0;
}

// A question file's questions, with each answer's points and pattern.
int cmdQuestions(int argc, char **argv) {
    const std::string kind = argc == 5 ? argv[3] : "";
    if (kind != "qs" && kind != "fq")
        return usage("questions <game folder> qs|fq <number>");
    GameData data;
    if (const reluva::Error err = data.open(argv[2]))
        return failed(err);
    QuestionFile file;
    if (const reluva::Error err = data.questions(kind == "fq", std::atoi(argv[4]), file))
        return failed(err);
    for (size_t set = 0; set < file.sets.size(); ++set)
        for (const Question &question : file.sets[set]) {
            std::printf("%zu: %s%s\n", set + 1, data.program().openers()[size_t(question.opener)].c_str(),
                        question.text.c_str());
            for (const Answer &answer : question.answers)
                std::printf("%6d  %s\n", answer.points, answer.pattern.c_str());
        }
    return 0;
}

// Every picture: where it is, its size, and where it goes; as PNG files too, given a folder.
int cmdPictures(int argc, char **argv) {
    if (argc != 3 && argc != 4)
        return usage("pictures <game folder> [output folder]");
    GameData data;
    if (const reluva::Error err = data.open(argv[2]))
        return failed(err);
    int number = 0;
    for (const NamedPicture &p : data.allPictures()) {
        std::printf("%3d  %-10s 0x%04zx  %3d x %3d at %3d,%3d  %s\n", ++number, p.file.c_str(), p.spec.offset,
                    p.picture.w, p.picture.h, p.spec.x, p.spec.y, p.name.c_str());
        if (argc < 4)
            continue;
        std::vector<uint8_t> rgba;
        for (const uint8_t index : p.picture.pixels) {
            const reluva::Color c = kPalette[index];
            rgba.insert(rgba.end(), {c.r, c.g, c.b, 255});
        }
        char name[16];
        std::snprintf(name, sizeof name, "%03d.png", number);
        const std::filesystem::path out = std::filesystem::path(argv[3]) / name;
        if (!reluva::writeFile(out, reluva::image::encodePng({p.picture.w, p.picture.h, rgba})))
            return failed(reluva::Error::fail(out.string() + " can't be written"));
    }
    return 0;
}

// Every tune's notes: the PC timer's divisor (0 a rest) and how many ticks it lasts.
int cmdTunes(int argc, char **argv) {
    if (argc != 3)
        return usage("tunes <game folder>");
    GameData data;
    if (const reluva::Error err = data.open(argv[2]))
        return failed(err);
    for (size_t i = 0; i < size_t(TuneId::kCount); ++i) {
        const Tune &tune = data.program().tune(TuneId(i));
        std::printf("%s%s:", Program::tuneName(TuneId(i)), tune.loops ? " (loops)" : "");
        for (const Tune::Note &note : tune.notes)
            std::printf(" %d/%d", note.divisor, note.ticks);
        std::printf("\n");
    }
    return 0;
}

// The champions a champs.lst holds, and the sets a flags.ff marks as asked.
int cmdRecord(int argc, char **argv) {
    std::vector<uint8_t> bytes;
    if (argc != 3)
        return usage("record <champs.lst or flags.ff>");
    if (!reluva::readFile(argv[2], bytes))
        return failed(reluva::Error::fail(std::string(argv[2]) + " can't be read"));
    if (extensionOf(argv[2]) != ".ff") {
        for (const Champion &champion : readChampions(bytes))
            std::printf("%10d  %s\n", champion.winnings, champion.name.c_str());
        return 0;
    }
    const QuestionFlags flags = readQuestionFlags(bytes);
    for (size_t i = 0; i < flags.rounds.size(); ++i)
        for (size_t set = 0; set < size_t(kSetsPerFile); ++set) {
            const std::string number = std::to_string(i + 1) + ".ff, set " + std::to_string(set + 1);
            if (flags.rounds[i][set])
                std::printf("qs%s\n", number.c_str());
            if (flags.fastMoney[i][set])
                std::printf("fq%s\n", number.c_str());
        }
    return 0;
}

const Commands kCommands(
    "familyfeud",
    {
        {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
        {"check", "<game folder> [--without-records]",
         "read every file to its end, and say what's in it or wrong with it; or only those that play doesn't change",
         cmdCheck},
        {"questions", "<game folder> qs|fq <number>",
         "print a file of questions, for the rounds (qs) or Fast Money (fq), with answers and points", cmdQuestions},
        {"pictures", "<game folder> [output folder]",
         "list every picture and where it goes; write them to the folder as PNG files", cmdPictures},
        {"tunes", "<game folder>", "print the tunes: each note's timer divisor and length in 64ths of a second",
         cmdTunes},
        {"record", "<champs.lst or flags.ff>", "print the champions, or the sets of questions asked", cmdRecord},
    });

} // namespace
