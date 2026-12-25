// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Test Drive commands for a game's files. Add a command as a
// function and a line in the table at the end (src/devtools/tool.h); add a
// file to reluva_add_engine_tools in the engine's CMakeLists.txt.

#include "devtools/tool.h"
#include "engines/testdrive/game_data.h"
#include "image/image.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::testdrive;

// FNV-1a, 64 bits, over numbers, so the same on every machine.
class Checksum {
public:
    void add(int64_t value) {
        for (int i = 0; i < 8; ++i)
            _hash = (_hash ^ (uint64_t(value) >> (8 * i) & 0xff)) * 0x100000001b3ull;
    }
    void add(std::initializer_list<int> values) {
        for (const int value : values)
            add(int64_t(value));
    }
    void add(Point point) { add({point.x, point.y}); }
    template<class Numbers>
    void addAll(const Numbers &numbers) {
        add(int64_t(numbers.size()));
        for (const auto number : numbers)
            add(int64_t(number));
    }
    unsigned long long value() const { return _hash; }

private:
    uint64_t _hash = 0xcbf29ce484222325ull;
};

bool openGame(const char *dir, GameData &data) {
    const Error err = data.open(dir);
    if (err)
        std::fprintf(stderr, "%s: %s\n", dir, err.message.c_str());
    return !err;
}

// Every file in a game's folder, with its size: where to start.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool testdrive files <game folder>\n");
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

// Reads every file, and says how much is in each. Used by the game-files
// test (tests/engines/testdrive/gamedata.cmake).
int cmdCheck(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool testdrive check <game folder>\n");
        return 2;
    }
    GameData data;
    if (!openGame(argv[2], data))
        return 1;
    size_t total = 0;
    for (const GameData::Pictures &file : data.pictures) {
        Checksum sum;
        for (const Shape &shape : file.shapes) {
            sum.addAll(shape.name);
            sum.add({shape.width, shape.height});
            sum.add(shape.hotSpot);
            sum.add(shape.place);
            sum.addAll(shape.pixels);
        }
        total += file.shapes.size();
        std::printf("%s: %zu shapes, %016llx\n", file.file.c_str(), file.shapes.size(), sum.value());
    }
    std::printf("%zu picture files, %zu shapes\n", data.pictures.size(), total);
    for (const GameData::Car &car : data.cars) {
        const CarFigures &figures = car.figures;
        Checksum sum;
        sum.add({figures.gears, figures.redLine, figures.grip, figures.slide, figures.hasNeedles ? 1 : 0});
        sum.add(figures.steeringMark);
        sum.addAll(figures.ratios);
        for (const Point &at : figures.leverInGear)
            sum.add(at);
        for (const Point &at : figures.leverAt)
            sum.add(at);
        for (const auto &moves : figures.leverMoves)
            sum.addAll(moves);
        sum.addAll(figures.gearAt);
        sum.addAll(figures.torque);
        for (const Needle *needle : {&figures.speedometer, &figures.tachometer}) {
            sum.add(needle->pivot);
            for (const Point &end : needle->end)
                sum.add(end);
        }
        std::printf("%s: %d gears, red line %d, %s, %zu pictures of its window, %016llx\n", car.name.c_str(),
                    figures.gears, figures.redLine, figures.hasNeedles ? "needles" : "digits", car.page.window.size(),
                    sum.value());
    }
    for (size_t stage = 0; stage < data.program.roads.size(); ++stage) {
        Checksum sum;
        sum.addAll(data.program.roads[stage]);
        std::printf("stage %zu: %zu stretches, %016llx\n", stage + 1, data.program.roads[stage].size(), sum.value());
    }
    Checksum kinds;
    for (const RoadKind &kind : data.program.roadKinds)
        kinds.add({kind.special, kind.curve, kind.slope, kind.object});
    std::printf("%zu kinds of stretch, %016llx\n", data.program.roadKinds.size(), kinds.value());
    Checksum letters;
    for (const auto &letter : data.program.letters)
        letters.addAll(letter);
    const auto drawn = std::ranges::count_if(data.program.letters, [](const auto &rows) {
        return std::ranges::any_of(rows, [](int row) { return row != 0; });
    });
    std::printf("%d letters that aren't blank, %016llx\n", int(drawn), letters.value());
    Checksum palette;
    palette.addAll(data.program.palette);
    std::printf("16 colours, %016llx\n", palette.value());
    Checksum notes;
    notes.addAll(data.program.noteDivisors);
    std::printf("%zu notes, %016llx\n", data.program.noteDivisors.size(), notes.value());
    for (const Tune &tune : data.tunes) {
        Checksum sum;
        for (const TuneStep &step : tune.steps)
            sum.add({int(step.kind), step.note, step.ticks, step.shift, step.level, step.times});
        std::printf("%s: %zu steps, %016llx\n", tune.name.c_str(), tune.steps.size(), sum.value());
    }
    // SCORES isn't counted: it's the player's own, and differs between copies.
    return 0;
}

// A shape's name as part of a file's, whatever the game's file has there.
std::string safeName(const std::string &name) {
    std::string out = name;
    for (char &c : out)
        if (!std::isalnum(static_cast<unsigned char>(c)))
            c = '_';
    return out;
}

bool writeFile(const std::filesystem::path &path, const std::string &bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), std::streamsize(bytes.size()));
    out.close();
    if (!out)
        std::fprintf(stderr, "can't write %s\n", path.string().c_str());
    return bool(out);
}

std::string png(const Shape &shape, const GameData &data) {
    image::Image picture{shape.width, shape.height, {}};
    for (const uint8_t pixel : shape.pixels) {
        const Color color = data.color(pixel);
        picture.rgba.insert(picture.rgba.end(), {color.r, color.g, color.b, 255});
    }
    const std::vector<uint8_t> bytes = image::encodePng(picture);
    return {bytes.begin(), bytes.end()};
}

std::string carText(const GameData::Car &car) {
    const CarFigures &figures = car.figures;
    std::ostringstream out;
    const auto list = [&out](const char *title, const auto &numbers) {
        out << title << ":";
        for (const auto number : numbers)
            out << " " << int(number);
        out << "\n";
    };
    out << "gears: " << figures.gears << "\nred line: " << figures.redLine << "\ngrip: " << figures.grip
        << "\nslide: " << figures.slide << "\n";
    list("ratios, neutral first", figures.ratios);
    list("torque, for each 128 revs", figures.torque);
    list("gear at each of the lever's places", figures.gearAt);
    for (const auto &[title, names] : {std::pair{"front wheel", &car.page.frontWheel},
                                       {"rear wheel", &car.page.rearWheel},
                                       {"window", &car.page.window}}) {
        out << title << ":";
        for (const std::string &name : *names)
            out << " " << name;
        out << "\n";
    }
    return out.str();
}

std::string roadText(const Program &program) {
    std::ostringstream out;
    out << "stage,stretch,kind,curve,slope,object,special\n";
    for (size_t stage = 0; stage < program.roads.size(); ++stage)
        for (size_t i = 0; i < program.roads[stage].size(); ++i) {
            const uint8_t number = program.roads[stage][i];
            const RoadKind &kind = program.roadKinds[number];
            out << stage + 1 << "," << i << "," << int(number) << "," << kind.curve << "," << kind.slope << ","
                << kind.object << "," << kind.special << "\n";
        }
    return out.str();
}

std::string tuneText(const std::vector<Tune> &tunes) {
    std::ostringstream out;
    for (const Tune &tune : tunes) {
        out << tune.name << "\n";
        for (const TuneStep &step : tune.steps) {
            switch (step.kind) {
            case TuneStep::Kind::kNote:
                out << "  note " << step.note << " for " << step.ticks;
                break;
            case TuneStep::Kind::kGap:
                out << "  gap " << step.shift;
                break;
            case TuneStep::Kind::kRepeat:
                out << "  repeat " << step.level << ", " << step.times << " more times";
                break;
            case TuneStep::Kind::kRepeatEnd:
                out << "  end of repeat " << step.level;
                break;
            case TuneStep::Kind::kLeave:
                out << "  the last time, on to the end of repeat " << step.level;
                break;
            }
            out << "\n";
        }
    }
    return out.str();
}

std::string scoreText(const std::vector<Score> &scores) {
    std::ostringstream out;
    for (const Score &score : scores)
        out << score.points << "  " << score.driver << "  " << score.car << "\n";
    return out.str();
}

int cmdExport(int argc, char **argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool testdrive export <game folder> <new folder>\n");
        return 2;
    }
    GameData data;
    if (!openGame(argv[2], data))
        return 1;
    const std::filesystem::path root = argv[3];
    std::error_code ec;
    if (std::filesystem::exists(root, ec)) {
        std::fprintf(stderr, "%s is there already\n", argv[3]);
        return 1;
    }
    std::filesystem::create_directories(root, ec);
    size_t pictures = 0;
    for (const GameData::Pictures &file : data.pictures) {
        const std::filesystem::path folder = root / file.file;
        std::filesystem::create_directories(folder, ec);
        for (size_t i = 0; i < file.shapes.size(); ++i) {
            // Numbered, as two may have the same name.
            char number[24];
            std::snprintf(number, sizeof number, "%03zu-", i);
            if (!writeFile(folder / (number + safeName(file.shapes[i].name) + ".png"), png(file.shapes[i], data)))
                return 1;
            ++pictures;
        }
    }
    for (const GameData::Car &car : data.cars)
        if (!writeFile(root / (car.name + ".txt"), carText(car)))
            return 1;
    if (!writeFile(root / "roads.csv", roadText(data.program)) ||
        !writeFile(root / "tunes.txt", tuneText(data.tunes)) || !writeFile(root / "scores.txt", scoreText(data.scores)))
        return 1;
    std::printf("%zu pictures, %zu cars, the roads, the tunes and the scores, in %s\n", pictures, data.cars.size(),
                argv[3]);
    return 0;
}

const Commands kCommands(
    "testdrive",
    {
        {"files", "<game folder>", "list every file in a game's folder, with its size", cmdFiles},
        {"check", "<game folder>", "read every file, and say how much is in each, with a checksum of it", cmdCheck},
        {"export", "<game folder> <new folder>",
         "write every picture as a PNG, and the cars, the roads, the tunes and the scores as text", cmdExport},
    });

} // namespace
