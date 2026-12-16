// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Scooby-Doo commands for MMFW resource files and the
// scripts in one (docs/engines/scoobydoo/games/jinx/formats/mmfw.md).

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/scoobydoo/formats/mmfw.h"
#include "engines/scoobydoo/formats/scripts.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::scoobydoo;
using namespace reluva::tool;

bool openFile(const char *path, ResourceFile &file) {
    if (Error e = file.open(path)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return false;
    }
    return true;
}

std::string macTimeText(uint32_t mac) {
    if (mac == 0)
        return "-";
    const std::time_t t = std::time_t(macToUnixTime(mac));
    char text[32];
    std::strftime(text, sizeof text, "%Y-%m-%d %H:%M:%S", std::gmtime(&t));
    return text;
}

// The header, and every entry: its offset, size, time and name.
int cmdList(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mmfw-list <file>\n");
        return 2;
    }
    ResourceFile file;
    if (!openFile(argv[2], file))
        return 1;
    std::printf("%s, %s, version %u, checksum %08x, fields %u %08x %08x, %zu entries, its table at 0x%x\n",
                resourceTag(file.kind()), file.bigEndian() ? "big-endian" : "little-endian", file.version(),
                file.storedChecksum(), file.field18(), file.field1a(), file.field1e(), file.entries().size(),
                file.tableOffset());
    for (size_t i = 0; i < file.entries().size(); i++) {
        const ResourceEntry &e = file.entries()[i];
        std::printf("%5zu  %10u %9u  %s  %s\n", i, e.offset, e.size, macTimeText(e.modified).c_str(), e.name.c_str());
    }
    return 0;
}

// Each entry's bytes, as a file named after it (or its number).
int cmdExtract(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mmfw-extract <file> <output folder> [entry...]\n");
        return 2;
    }
    ResourceFile file;
    if (!openFile(argv[2], file))
        return 1;
    const std::filesystem::path out = argv[3];
    std::error_code ec;
    std::filesystem::create_directories(out, ec);
    std::vector<size_t> which;
    for (int a = 4; a < argc; a++) {
        const int byName = file.find(argv[a]);
        which.push_back(byName >= 0 ? size_t(byName) : size_t(std::strtoul(argv[a], nullptr, 10)));
    }
    if (which.empty())
        for (size_t i = 0; i < file.entries().size(); i++)
            which.push_back(i);
    for (size_t i : which) {
        std::vector<uint8_t> data;
        if (Error e = file.read(i, data)) {
            std::fprintf(stderr, "%s\n", e.message.c_str());
            return 1;
        }
        const std::string &name = file.entries()[i].name;
        const std::filesystem::path path = out / (name.empty() ? std::to_string(i) + ".bin" : name);
        if (!writeFile(path, data)) {
            std::fprintf(stderr, "can't write %s\n", path.string().c_str());
            return 1;
        }
    }
    std::printf("%zu entries to %s\n", which.size(), out.string().c_str());
    return 0;
}

// Whether the file's checksum is what its header says, as the program checks it.
int cmdCheck(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mmfw-check <file>...\n");
        return 2;
    }
    int bad = 0;
    for (int a = 2; a < argc; a++) {
        ResourceFile file;
        if (!openFile(argv[a], file)) {
            bad++;
            continue;
        }
        uint32_t crc = 0;
        if (Error e = file.checksum(crc)) {
            std::fprintf(stderr, "%s\n", e.message.c_str());
            bad++;
            continue;
        }
        const bool ok = crc == file.storedChecksum();
        bad += ok ? 0 : 1;
        std::printf("%s: %s (%08x, header %08x)\n", argv[a], ok ? "ok" : "bad checksum", crc, file.storedChecksum());
    }
    return bad ? 1 : 0;
}

bool openScripts(const char *path, ScriptFile &file) {
    if (Error e = file.open(path)) {
        std::fprintf(stderr, "%s\n", e.message.c_str());
        return false;
    }
    return true;
}

// The classes: each one's record size, and how many entries are of it.
int cmdScriptClasses(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mms-classes <file>\n");
        return 2;
    }
    ScriptFile file;
    if (!openScripts(argv[2], file))
        return 1;
    std::vector<size_t> used(file.classes().size());
    for (const ScriptEntry &e : file.entries())
        used[e.classIndex]++;
    for (size_t i = 0; i < file.classes().size(); i++)
        std::printf("%3zu  %-36s %4u bytes  %4zu entries\n", i, file.classes()[i].name.c_str(),
                    file.classes()[i].recordSize, used[i]);
    return 0;
}

// An entry's records as 16-bit numbers, with references written as the
// entries they name: a 32-bit one where it fits, else a 16-bit one. The
// fields' sizes aren't known, so a number in 0xf000 to 0xfffe could be
// taken for a reference; none in Mummy.mms seems to be.
void printRecords(const ScriptFile &file, size_t index, const std::vector<uint8_t> &data) {
    const size_t words = file.classOf(index).recordSize / 2;
    for (uint32_t r = 0; r < file.entries()[index].records; r++) {
        const uint8_t *p = data.data() + size_t(r) * words * 2;
        auto word = [p](size_t w) { return uint16_t(p[2 * w] | p[2 * w + 1] << 8); };
        std::string line = "   ";
        for (size_t w = 0; w < words; w++) {
            const int ref = w + 1 < words ? file.reference(uint32_t(word(w + 1)) << 16 | word(w)) : -1;
            const int ref16 = file.reference16(word(w));
            if (ref >= 0) {
                line += " @" + file.entries()[size_t(ref)].name;
                w++;
            } else if (ref16 >= 0) {
                line += " @" + file.entries()[size_t(ref16)].name;
            } else {
                line += " " + std::to_string(word(w));
            }
        }
        std::printf("%s\n", line.c_str());
    }
}

// The bytes after an entry's records, as the names they hold.
void printExtra(const ScriptFile &file, size_t index) {
    std::vector<uint8_t> extra;
    if (file.readExtra(index, extra))
        return;
    std::string line = "    then:";
    size_t from = 0;
    for (size_t at = 0; at < extra.size(); at++)
        if (extra[at] == 0) {
            line +=
                " \"" + std::string(extra.begin() + std::ptrdiff_t(from), extra.begin() + std::ptrdiff_t(at)) + "\"";
            from = at + 1;
        }
    std::printf("%s\n", line.c_str());
}

// Entries, all or those named (or numbered): name, class and records.
int cmdScriptDump(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mms-dump <file> [entry...]\n");
        return 2;
    }
    ScriptFile file;
    if (!openScripts(argv[2], file))
        return 1;
    std::vector<size_t> which;
    for (int a = 3; a < argc; a++) {
        const int byName = file.find(argv[a]);
        const size_t i = byName >= 0 ? size_t(byName) : size_t(std::strtoul(argv[a], nullptr, 10));
        if (i >= file.entries().size()) {
            std::fprintf(stderr, "no entry %s\n", argv[a]);
            return 1;
        }
        which.push_back(i);
    }
    if (which.empty())
        for (size_t i = 0; i < file.entries().size(); i++)
            which.push_back(i);
    for (size_t i : which) {
        const ScriptEntry &e = file.entries()[i];
        std::printf("#%zu %s [%s] x%u\n", i, e.name.c_str(), file.classOf(i).name.c_str(), e.records);
        std::vector<uint8_t> data;
        if (Error err = file.read(i, data)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        printRecords(file, i, data);
        if (!file.wholeRecords(i))
            printExtra(file, i);
    }
    return 0;
}

// Animations, named or numbered, as frames: what each layer shows, and
// the sounds and other events.
int cmdScriptAnimation(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool scoobydoo mms-animation <file> <entry>...\n");
        return 2;
    }
    ScriptFile file;
    if (!openScripts(argv[2], file))
        return 1;
    for (int a = 3; a < argc; a++) {
        const int byName = file.find(argv[a]);
        const size_t index = byName >= 0 ? size_t(byName) : size_t(std::strtoul(argv[a], nullptr, 10));
        ScriptAnimation anim;
        if (Error err = file.readAnimation(index, anim)) {
            std::fprintf(stderr, "%s\n", err.message.c_str());
            return 1;
        }
        uint64_t total = 0;
        for (const AnimationFrame &f : anim.frames)
            total += f.duration == kAnimationHold ? 0 : f.duration;
        std::printf("#%zu %s: %u layers, field 2 %u, %zu frames, %.2f s\n", index, anim.name.c_str(), anim.layers,
                    anim.field2, anim.frames.size(), double(total) / 1000);
        for (size_t f = 0; f < anim.frames.size(); f++) {
            const AnimationFrame &frame = anim.frames[f];
            std::string head = "  frame " + std::to_string(f);
            if (frame.mark == kAnimationEnd)
                head += ", the end";
            else if (frame.mark != 0)
                head += ", mark " + std::to_string(frame.mark);
            head += frame.duration == kAnimationHold ? ", held" : ", " + std::to_string(frame.duration) + " ms";
            std::printf("%s\n", head.c_str());
            for (const AnimationLayerChange &l : frame.layers) {
                if (!l.shown)
                    std::printf("    layer %u emptied\n", l.layer);
                else if (l.newPicture)
                    std::printf("    layer %u at %d,%d: picture %u in file %u\n", l.layer, l.x, l.y, l.picture.index,
                                l.picture.file);
                else
                    std::printf("    layer %u at %d,%d\n", l.layer, l.x, l.y);
            }
            for (const AnimationEvent &e : frame.events) {
                if (e.kind == 9)
                    std::printf("    sound %u in file %u\n", e.value, e.extra);
                else
                    std::printf("    event %u: %u %u\n", e.kind, e.value, e.extra);
            }
        }
    }
    return 0;
}

const Commands
    kCommands("scoobydoo",
              {
                  {"mmfw-list", "<file>", "an MMFW resource file's header and entries", cmdList},
                  {"mmfw-extract", "<file> <output folder> [entry...]",
                   "an MMFW resource file's entries as files, all or those named (or numbered)", cmdExtract},
                  {"mmfw-check", "<file>...", "whether MMFW resource files' checksums are right", cmdCheck},
                  {"mms-classes", "<file>", "the script file's classes and their record sizes", cmdScriptClasses},
                  {"mms-dump", "<file> [entry...]",
                   "the script file's entries and their records, all or those named (or numbered)", cmdScriptDump},
                  {"mms-animation", "<file> <entry>...", "the script file's animations, named or numbered, as frames",
                   cmdScriptAnimation},
              });

} // namespace
