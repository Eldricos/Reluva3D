// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Artech commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "common/fs.h"
#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/artech/detection.h"
#include "engines/artech/formats/dat.h"
#include "engines/artech/formats/puzzles.h"
#include "engines/artech/formats/uap.h"
#include "image/image.h"
#include "video/avi.h"
#include "video/indeo5.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace {

using namespace reluva::tool;

// Every file in a game's folder, with its size: where to start.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool artech files <game folder>\n");
        return 2;
    }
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

// A data archive's table: each entry's number, type and sizes.
int cmdDatList(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool artech dat-list <archive.dat>\n");
        return 2;
    }
    reluva::artech::DatArchive archive;
    if (reluva::Error err = archive.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    std::printf("%zu entries; header word at 0x18: 0x%08x\n", archive.entries().size(), archive.unknown());
    for (size_t i = 0; i < archive.entries().size(); ++i) {
        const auto &entry = archive.entries()[i];
        std::printf("%6zu  %-13s %10u  packed %10u  at 0x%08x\n", i, reluva::artech::dataTypeName(entry.type),
                    entry.size, entry.packedSize, entry.offset);
    }
    return 0;
}

bool writeBytes(const std::filesystem::path &path, const std::vector<uint8_t> &bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    return bool(out);
}

// Every entry of an archive, or one, to files: BMPs and WAVs as they are,
// UAP sprites as PNGs, the rest as .bin.
int cmdDatExtract(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool artech dat-extract <archive.dat> <output folder> [entry]\n");
        return 2;
    }
    reluva::artech::DatArchive archive;
    if (reluva::Error err = archive.open(argv[2])) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    const std::filesystem::path folder = argv[3];
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    size_t first = 0;
    size_t last = archive.entries().size();
    if (argc > 4) {
        first = std::strtoul(argv[4], nullptr, 10);
        last = first + 1;
        if (first >= archive.entries().size()) {
            std::fprintf(stderr, "%s: no entry %zu\n", argv[2], first);
            return 1;
        }
    }
    int failed = 0;
    for (size_t i = first; i < last; ++i) {
        std::vector<uint8_t> bytes;
        const uint32_t type = archive.entries()[i].type;
        reluva::Error err = archive.read(i, bytes);
        const char *extension = type == reluva::artech::kTypeBmp    ? ".bmp"
                                : type == reluva::artech::kTypeWave ? ".wav"
                                : type == reluva::artech::kTypeUap  ? ".png"
                                                                    : ".bin";
        if (!err && type == reluva::artech::kTypeUap) {
            reluva::artech::Sprite sprite;
            err = reluva::artech::decodeUap(bytes, sprite);
            bytes = reluva::image::encodePng(sprite.image);
        }
        const auto file = folder / (std::to_string(i) + extension);
        if (!err && !writeBytes(file, bytes))
            err = reluva::Error::fail(file.string() + ": couldn't write it");
        if (err) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            ++failed;
        }
    }
    return failed ? 1 : 0;
}

// A puzzle file's puzzles: category, solution and the Bonus Question's choices.
int cmdPuzzles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool artech puzzles <Regular.bin or Bonus.bin>\n");
        return 2;
    }
    std::vector<uint8_t> bytes;
    std::vector<reluva::artech::Puzzle> puzzles;
    if (!reluva::readFile(argv[2], bytes)) {
        std::fprintf(stderr, "%s: couldn't read it\n", argv[2]);
        return 1;
    }
    if (reluva::Error err = reluva::artech::parsePuzzles(bytes, puzzles)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    for (size_t i = 0; i < puzzles.size(); ++i) {
        const auto &puzzle = puzzles[i];
        std::printf("%5zu  %-20s %s", i, reluva::artech::puzzleCategoryName(puzzle.category),
                    puzzle.solution().c_str());
        for (size_t c = 0; c < puzzle.choices.size(); ++c)
            std::printf("%s%s%s", c ? " / " : "   [", int(c) == puzzle.answer ? "*" : "", puzzle.choices[c].c_str());
        std::printf("%s\n", puzzle.choices.empty() ? "" : "]");
    }
    return 0;
}

// Every frame of every movie in a folder through the shared AVI reader and
// Indeo 5 decoder: what the viewer and the game will show them with. With an
// output folder, each movie's pictures are written to <name>.yuv as YUV
// 4:1:0 planes, frame after frame, the layout of FFmpeg's yuv410p, to be
// compared with another decoder's; a frame left empty repeats the last.
int cmdMovies(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool artech movies <Video folder> [output folder]\n");
        return 2;
    }
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(argv[2], ec))
        if (entry.is_regular_file() && reluva::fs::toLower(entry.path().extension().string()) == ".avi")
            files.push_back(entry.path());
    if (ec) {
        std::fprintf(stderr, "%s: %s\n", argv[2], ec.message().c_str());
        return 1;
    }
    std::sort(files.begin(), files.end());
    const std::filesystem::path output = argc > 3 ? argv[3] : "";
    if (!output.empty())
        std::filesystem::create_directories(output, ec);
    int failed = 0;
    for (const auto &file : files) {
        std::vector<uint8_t> data;
        reluva::avi::Decoder avi;
        if (!reluva::readFile(file, data) || !avi.load(std::make_unique<reluva::MemoryReadStream>(std::move(data)))) {
            std::printf("%-24s not an AVI with video\n", file.filename().string().c_str());
            ++failed;
            continue;
        }
        reluva::video::Indeo5Decoder decoder;
        std::vector<uint8_t> frame;
        std::ofstream yuv;
        if (!output.empty())
            yuv.open(output / file.filename().replace_extension(".yuv"), std::ios::binary);
        std::vector<uint8_t> y;
        std::vector<uint8_t> cb;
        std::vector<uint8_t> cr;
        int decoded = 0;
        int empty = 0;
        std::string error;
        for (int i = 0; i < avi.frameCount(); ++i) {
            if (!avi.readFrame(i, frame) || frame.empty()) {
                ++empty;
            } else if (reluva::Error err = decoder.decode(frame.data(), frame.size())) {
                if (error.empty())
                    error = "frame " + std::to_string(i) + ": " + err.message;
            } else {
                ++decoded;
            }
            if (yuv.is_open() && decoder.width() > 0) {
                decoder.yuv(y, cb, cr);
                for (const auto *plane : {&y, &cb, &cr})
                    yuv.write(reinterpret_cast<const char *>(plane->data()), std::streamsize(plane->size()));
            }
        }
        const bool sized = decoder.width() == avi.width() && decoder.height() == avi.height();
        std::printf("%-24s %4dx%-4d %5d frames, %5d decoded, %4d empty  %s\n", file.filename().string().c_str(),
                    avi.width(), avi.height(), avi.frameCount(), decoded, empty,
                    !error.empty() ? error.c_str()
                    : sized        ? "ok"
                                   : "the decoder's size isn't the AVI's");
        if (!error.empty() || !sized)
            ++failed;
    }
    std::printf("%zu movies, %d with problems\n", files.size(), failed);
    return failed ? 1 : 0;
}

// Verify Game Files, as the launcher runs it, and what it says is missing.
int cmdVerify(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool artech verify <game folder>\n");
        return 2;
    }
    const std::filesystem::path dir = argv[2];
    const std::vector<reluva::FileCheck> checks = reluva::artech::gameFileChecks(dir);
    const std::string missing = reluva::artech::missingParts(dir);
    std::printf("discs needed: %s\n", missing.empty() ? "no" : missing.c_str());
    if (reluva::Error e = reluva::verifyFiles(dir, checks)) {
        std::printf("%s\n", e.message.c_str());
        return 1;
    }
    std::printf("%zu files checked, all there and whole\n", checks.size());
    return 0;
}

const Commands kCommands("artech",
                         {
                             {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
                             {"dat-list", "<archive.dat>", "list a data archive's entries: type and sizes", cmdDatList},
                             {"dat-extract", "<archive.dat> <output folder> [entry]",
                              "write a data archive's entries to files (UAP sprites as PNG)", cmdDatExtract},
                             {"movies", "<Video folder> [output folder]",
                              "decode every frame of every movie in a folder", cmdMovies},
                             {"puzzles", "<puzzle file>", "list Regular.bin's or Bonus.bin's puzzles", cmdPuzzles},
                             {"verify", "<game folder>",
                              "Verify Game Files: each file the game needs, and whether it's whole; and whether "
                              "its CD is needed",
                              cmdVerify},
                         });

} // namespace
