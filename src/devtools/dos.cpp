// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's shared commands for DOS programs: reading 32-bit ones, and
// counting a library's by what they are.

#include "devtools/tool.h"

#include "backends/networking/sockets/socket_net.h"

#include "audio/sound.h"
#include "audio/wav.h"
#include "common/dos_program.h"
#include "common/le.h"
#include "common/text.h"
#include "emulation/dos/machine.h"
#include "emulation/x86/glide/glide2_x86.h"
#include "emulation/dos/real_machine.h"
#include "emulation/pc/sound_blaster.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace reluva::tool;

std::string objectFlags(const reluva::LeImage::Object &o) {
    std::string s;
    s += o.isReadable() ? 'r' : '-';
    s += o.isWritable() ? 'w' : '-';
    s += o.isCode() ? 'x' : '-';
    s += o.is32Bit() ? " 32-bit" : " 16-bit";
    if (o.flags & 0x100)
        s += " zero-filled";
    return s;
}

const char *sourceName(uint8_t source) {
    switch (source) {
    case reluva::LeFixup::kByte:
        return "byte";
    case reluva::LeFixup::kSelector:
        return "16-bit selector";
    case reluva::LeFixup::kPointer16:
        return "16:16 pointer";
    case reluva::LeFixup::kOffset16:
        return "16-bit offset";
    case reluva::LeFixup::kPointer32:
        return "16:32 pointer";
    case reluva::LeFixup::kOffset32:
        return "32-bit offset";
    case reluva::LeFixup::kRelative32:
        return "32-bit self-relative";
    default:
        return "unknown";
    }
}

// An LE or LX program's header, objects, start and fixups, as reluva::parseLe reads them.
int cmdLeInfo(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool le-info <file>\n");
        return 2;
    }
    Bytes d;
    if (!readFile(argv[2], d))
        return 1;
    reluva::LeImage le;
    if (reluva::Error err = reluva::parseLe(d, le)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    std::printf("%s \"%s\", MZ stub at 0x%x, header at 0x%x; CPU %u (1 286, 2 386, 3 486), system %u (1 OS/2, 2 "
                "Windows, 3 DOS 4, 4 Windows 386)\n",
                le.lx ? "LX" : "LE", le.name.c_str(), le.stub, le.header, le.cpu, le.system);
    std::printf("module flags 0x%08x, version %u; %zu pages of 0x%x bytes, %s %u; data pages at 0x%x\n", le.moduleFlags,
                le.moduleVersion, le.pages.size(), le.pageSize, le.lx ? "shift" : "the last", le.lastPageOrShift,
                le.dataPages);
    if (!le.description.empty())
        std::printf("description \"%s\"\n", le.description.c_str());
    std::printf("starts at %u:0x%x (0x%08x), stack at %u:0x%x (0x%08x)\n", le.eipObject, le.eip,
                le.address(le.eipObject, le.eip), le.espObject, le.esp, le.address(le.espObject, le.esp));

    std::printf("\nobjects:\n");
    for (size_t i = 0; i < le.objects.size(); ++i) {
        const auto &o = le.objects[i];
        std::printf("  %2zu at 0x%08x, 0x%08x bytes, flags 0x%04x (%s), pages %u+%u\n", i + 1, o.base, o.size, o.flags,
                    objectFlags(o).c_str(), o.firstPage, o.pageCount);
    }
    std::map<uint16_t, size_t> pageKinds;
    for (const auto &p : le.pages)
        pageKinds[p.kind]++;
    std::printf("pages by kind (0 stored, 1 iterated, 2 invalid, 3 zero-filled, 4 range, 5 compressed):");
    for (const auto &[kind, n] : pageKinds)
        std::printf(" %u: %zu", kind, n);

    std::printf("\n\n%zu entries, %zu resident and %zu non-resident names, %zu modules imported\n", le.entries.size(),
                le.residentNames.size(), le.nonResidentNames.size(), le.importNames.size());
    std::vector<reluva::LeFixup> fixups;
    if (reluva::Error err = reluva::readLeFixups(d, le, fixups)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    static const char *const kTargets[] = {"internal", "import by ordinal", "import by name", "entry"};
    std::map<std::pair<int, int>, size_t> counts;
    for (const reluva::LeFixup &f : fixups)
        counts[{f.target(), f.source()}]++;
    std::printf("%zu fixups:\n", fixups.size());
    for (const auto &[kind, n] : counts)
        std::printf("  %-18s %-21s %zu\n", kTargets[kind.first], sourceName(uint8_t(kind.second)), n);
    return 0;
}

// Each program's class, counted, for a player's library: files given, and
// in folders given the .EXE, .COM and .EXP files at any depth.
int cmdDosClassify(int argc, char **argv) {
    std::vector<std::filesystem::path> files;
    bool list = false;
    for (int i = 2; i < argc; ++i) {
        if (std::strcmp(argv[i], "-list") == 0) {
            list = true;
            continue;
        }
        const std::filesystem::path path = argv[i];
        std::error_code ec;
        if (!std::filesystem::is_directory(path, ec)) {
            files.push_back(path);
            continue;
        }
        const auto options = std::filesystem::directory_options::skip_permission_denied;
        for (auto it = std::filesystem::recursive_directory_iterator(path, options, ec);
             !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
            const std::string ext = reluva::text::toUpper(it->path().extension().string());
            if ((ext == ".EXE" || ext == ".COM" || ext == ".EXP") && it->is_regular_file(ec))
                files.push_back(it->path());
        }
    }
    if (files.empty()) {
        std::fprintf(stderr, "usage: reluva-tool dos-classify <file or folder>... [-list]\n");
        return 2;
    }
    // Folders' files in the same order on every system.
    std::stable_sort(files.begin(), files.end(), [](const auto &a, const auto &b) { return a < b; });

    std::map<std::string, size_t> counts;
    size_t read = 0;
    for (const std::filesystem::path &path : files) {
        Bytes d;
        if (!readFile(path.string().c_str(), d))
            continue;
        ++read;
        const std::string what = reluva::classifyDosProgram(d, path.filename().string()).describe();
        counts[what]++;
        if (list)
            std::printf("%-40s %s\n", what.c_str(), path.generic_string().c_str());
    }
    std::vector<std::pair<std::string, size_t>> sorted(counts.begin(), counts.end());
    std::stable_sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    if (list)
        std::printf("\n");
    for (const auto &[what, n] : sorted)
        std::printf("%6zu  %s\n", n, what.c_str());
    std::printf("%6zu  files\n", read);
    return 0;
}

// Runs a 32-bit DOS program headless, its folder as drive C:, and says
// what it asked for that isn't there, where it ended, and what it showed.
// -gus, and -patches: the player's own UltraSound folder, its patches
// in MIDI below it, as drive U:, which ULTRADIR names.
template<typename Settings>
void addUltraSound(Settings &settings, int argc, char **argv) {
    for (int i = 4; i < argc; ++i)
        if (std::strcmp(argv[i], "-gus") == 0)
            settings.ultrasound.emplace();
        else if (std::strcmp(argv[i], "-patches") == 0 && i + 1 < argc) {
            settings.drives['U'] = argv[i + 1];
            settings.ultradir = "U:\\";
        }
}

// The value after `name` among the options, or null.
struct Key {
    double at; // seconds in
    uint32_t scan;
};

// -keys' seconds:scan,...: set 1's make code in hex, E0h-prefixed ones as e048.
std::vector<Key> keysFrom(const std::string &list) {
    std::vector<Key> keys;
    for (size_t at = 0; at < list.size();) {
        const size_t comma = std::min(list.find(',', at), list.size());
        const std::string one = list.substr(at, comma - at);
        const size_t colon = one.find(':');
        if (colon != std::string::npos)
            keys.push_back({std::atof(one.substr(0, colon).c_str()),
                            uint32_t(std::strtoul(one.substr(colon + 1).c_str(), nullptr, 16))});
        at = comma + 1;
    }
    return keys;
}

// The keys pressed between now and next, each held a tenth of a second.
void pressKeys(reluva::pc::Board &board, const std::vector<Key> &keys, double now, double next) {
    const auto send = [&](uint32_t scan, bool down) {
        std::vector<uint8_t> bytes;
        if (scan > 0xff)
            bytes.push_back(0xe0);
        bytes.push_back(uint8_t((scan & 0x7f) | (down ? 0 : 0x80)));
        board.keyboard.fromKeyboard(bytes);
    };
    for (const Key &k : keys) {
        if (k.at >= now && k.at < next)
            send(k.scan, true);
        if (k.at + 0.1 >= now && k.at + 0.1 < next)
            send(k.scan, false);
    }
}

struct Click {
    double at; // seconds in
    int x;     // the picture's pixels
    int y;
    uint8_t buttons; // the mouse driver's: bit 0 left, 1 right, 2 middle
};

// -clicks' seconds:x:y[:r|m],...: the left button unless r or m is given.
std::vector<Click> clicksFrom(const std::string &list) {
    std::vector<Click> clicks;
    for (size_t at = 0; at < list.size();) {
        const size_t comma = std::min(list.find(',', at), list.size());
        const std::string one = list.substr(at, comma - at);
        std::vector<std::string> parts;
        for (size_t p = 0; p <= one.size();) {
            const size_t colon = std::min(one.find(':', p), one.size());
            parts.push_back(one.substr(p, colon - p));
            p = colon + 1;
        }
        if (parts.size() >= 3) {
            uint8_t buttons = 1;
            if (parts.size() > 3 && parts[3] == "r")
                buttons = 2;
            else if (parts.size() > 3 && parts[3] == "m")
                buttons = 4;
            clicks.push_back(
                {std::atof(parts[0].c_str()), std::atoi(parts[1].c_str()), std::atoi(parts[2].c_str()), buttons});
        }
        at = comma + 1;
    }
    return clicks;
}

// The clicks between now and next: the pointer put there at its time, the
// button pressed a tenth of a second later and let go a tenth after that,
// so a program polling the driver sees each in its own step.
void clickMouse(reluva::dos::Mouse &mouse, const reluva::pc::Vga::Frame &frame, const std::vector<Click> &clicks,
                double now, double next) {
    const auto in = [&](double t) { return t >= now && t < next; };
    for (const Click &c : clicks) {
        if (in(c.at) && !frame.empty()) {
            // A driver's coordinates are 640 across in the 320-pixel modes, as the engine sets them.
            mouse.setScreen(frame.width == 320 ? 640 : frame.width, frame.height);
            mouse.move((c.x + 0.5) / frame.width, (c.y + 0.5) / frame.height);
        }
        if (in(c.at + 0.1))
            mouse.setButtons(c.buttons);
        if (in(c.at + 0.2))
            mouse.setButtons(0);
    }
}

const char *option(int argc, char **argv, const char *name) {
    for (int i = 4; i + 1 < argc; ++i)
        if (std::strcmp(argv[i], name) == 0)
            return argv[i + 1];
    return nullptr;
}

// -restore: a machine -save kept, put back once it's loaded.
template<typename Machine>
bool restoreFrom(Machine &m, const char *path, const char *tool) {
    std::ifstream in(path, std::ios::binary);
    const std::vector<uint8_t> file((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (!in.eof() && !in) {
        std::fprintf(stderr, "%s: can't read %s\n", tool, path);
        return false;
    }
    if (const reluva::Error e = m.restore(file)) {
        std::fprintf(stderr, "%s: %s\n", tool, e.message.c_str());
        return false;
    }
    return true;
}

// -save: the machine as the run left it, for -restore.
template<typename Machine>
void saveTo(Machine &m, const char *path) {
    std::vector<uint8_t> file;
    if (const reluva::Error e = m.save(file)) {
        std::printf("not saved: %s\n", e.message.c_str());
        return;
    }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    std::printf(out ? "saved: %zu bytes\n" : "not saved: can't write it\n", file.size());
}

int cmdDosRun(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(
            stderr,
            "usage: reluva-tool dos-run <folder> <program> [seconds] [picture.ppm] [-writes folder] [-cd folder] [-disc image.cue] [-label volume] [-every seconds] [-memory file] [-sb 16|pro2|pro|2] [-mpu base] [-gus] [-patches folder] [-wav file] [-args text] [-glide voodoo1|voodoo2|...] [-keys seconds:scan,...] [-env NAME=value] [-clicks seconds:x:y[:r|m],...] [-save file] [-restore file] [-ipx] [-serial listen:port | host:port] [-serial2 ...] [-netaddr a.b.c.d] [-broadcast a.b.c.d,...]\n");
        return 2;
    }
    namespace stdfs = std::filesystem;
    reluva::dos::Machine::Settings settings;
    settings.drives['C'] = argv[2];
    settings.program = std::string("C:\\") + argv[3];
    settings.instructionsPerSecond = 50000000;
    settings.environment = {"PATH=C:\\", "COMSPEC=C:\\COMMAND.COM"};
    double seconds = argc > 4 ? std::atof(argv[4]) : 5;
    double every = 0;                 // seconds between pictures, each its own file
    const char *memoryFile = nullptr; // the memory at the end, whole
    const char *wavFile = nullptr;    // the sound card's output, whole
    const char *picture = argc > 5 && argv[5][0] != '-' ? argv[5] : nullptr;
    std::vector<Key> keys; // pressed for a tenth of a second each
    std::vector<Click> clicks;
    for (int i = 4; i + 1 < argc; ++i)
        if (std::strcmp(argv[i], "-writes") == 0)
            settings.writes = argv[i + 1];
        else if (std::strcmp(argv[i], "-cd") == 0) {
            settings.drives['D'] = argv[i + 1];
            settings.cdDrives = "D";
        } else if (std::strcmp(argv[i], "-memory") == 0)
            memoryFile = argv[i + 1];
        else if (std::strcmp(argv[i], "-label") == 0)
            settings.labels['D'] = argv[i + 1];
        else if (std::strcmp(argv[i], "-every") == 0)
            every = std::atof(argv[i + 1]);
        else if (std::strcmp(argv[i], "-disc") == 0)
            settings.discs['D'] = argv[i + 1];
        else if (std::strcmp(argv[i], "-wav") == 0)
            wavFile = argv[i + 1];
        else if (std::strcmp(argv[i], "-args") == 0)
            settings.arguments = argv[i + 1];
        else if (std::strcmp(argv[i], "-keys") == 0)
            keys = keysFrom(argv[i + 1]);
        else if (std::strcmp(argv[i], "-env") == 0)
            settings.environment.emplace_back(argv[i + 1]);
        else if (std::strcmp(argv[i], "-clicks") == 0)
            clicks = clicksFrom(argv[i + 1]);
        else if (std::strcmp(argv[i], "-glide") == 0) {
            reluva::glide::Board board;
            if (!reluva::glide::boardByName(argv[i + 1], board)) {
                std::fprintf(stderr, "dos-run: no such Voodoo: %s\n", argv[i + 1]);
                return 1;
            }
            settings.glide = board;
        } else if (std::strcmp(argv[i], "-serial") == 0)
            settings.serial[0] = argv[i + 1];
        else if (std::strcmp(argv[i], "-serial2") == 0)
            settings.serial[1] = argv[i + 1];
        else if (std::strcmp(argv[i], "-netaddr") == 0 || std::strcmp(argv[i], "-broadcast") == 0) {
            const bool own = std::strcmp(argv[i], "-netaddr") == 0;
            std::string list = argv[i + 1];
            for (size_t at = 0; at <= list.size();) {
                const size_t comma = std::min(list.find(',', at), list.size());
                reluva::net::Address parsed;
                if (reluva::net::parseAddress(list.substr(at, comma - at), 0, parsed)) {
                    if (own)
                        settings.netAddress = parsed.ip;
                    else
                        settings.broadcastTo.push_back(parsed.ip);
                }
                at = comma + 1;
            }
        } else if (std::strcmp(argv[i], "-mpu") == 0)
            settings.mpu401 = reluva::pc::Mpu401::Settings{uint16_t(std::strtoul(argv[i + 1], nullptr, 16))};
        else if (std::strcmp(argv[i], "-sb") == 0) {
            using Model = reluva::pc::SoundBlaster::Model;
            const std::string model = argv[i + 1];
            settings.soundBlaster.emplace();
            settings.soundBlaster->model = model == "2"      ? Model::kSb20
                                           : model == "pro"  ? Model::kSbPro
                                           : model == "pro2" ? Model::kSbPro2
                                                             : Model::kSb16;
        }
    for (int i = 4; i < argc; ++i)
        if (std::strcmp(argv[i], "-ipx") == 0)
            settings.ipx = true;
    addUltraSound(settings, argc, argv);
    if (settings.ipx || !settings.serial[0].empty() || !settings.serial[1].empty())
        settings.sockets = reluva::net::systemSockets();
    reluva::dos::Machine m(settings);
    if (const reluva::Error e = m.load()) {
        std::fprintf(stderr, "dos-run: %s\n", e.message.c_str());
        return 1;
    }
    if (const char *from = option(argc, argv, "-restore"); from && !restoreFrom(m, from, "dos-run"))
        return 1;
    std::map<std::string, int> asked;
    if (reluva::pc::UltraSound *card = m.ultrasound())
        card->onUnsupported = [&](const std::string &what) { ++asked["UltraSound " + what]; };
    m.dos().onUnsupported = [&](uint8_t f, uint8_t al) {
        char t[64];
        std::snprintf(t, sizeof t, "int 21h AH=%02Xh AL=%02Xh", f, al);
        ++asked[t];
    };
    m.dpmi().onUnsupported = [&](uint16_t ax) {
        char t[64];
        std::snprintf(t, sizeof t, "int 31h AX=%04Xh", ax);
        ++asked[t];
    };
    m.bios().onUnsupported = [&](uint8_t v, uint16_t ax) {
        char t[64];
        std::snprintf(t, sizeof t, "int %02Xh AX=%04Xh", v, ax);
        ++asked[t];
    };
    m.dpmi().onRealCode = [&](uint16_t segment, uint16_t offset) {
        char t[64];
        std::snprintf(t, sizeof t, "real-mode code at %04X:%04X", segment, offset);
        ++asked[t];
    };
    const bool trace = std::getenv("RELUVA_DOS_TRACE") != nullptr;
    m.observe = [&](reluva::x86::Cpu &c, uint8_t v, bool real) {
        if (trace) {
            std::string text;
            const uint8_t ah = uint8_t(c.reg[0] >> 8);
            if (v == 0x21 && (ah == 0x3d || ah == 0x3c || ah == 0x4e || ah == 0x43 || ah == 0x3b || ah == 0x41))
                for (uint32_t at = c.segmentBase(reluva::x86::Cpu::kDs) + (c.reg[2] & (real ? 0xffffu : ~0u));
                     at < c.memory().size() && c.memory()[at] && text.size() < 80; ++at)
                    text += char(c.memory()[at]);
            if (v == 0x2f && (c.reg[0] & 0xffff) == 0x1510) {
                const uint32_t at = c.segmentBase(reluva::x86::Cpu::kEs) + (c.reg[3] & 0xffff);
                char t[16];
                for (uint32_t i = 0; i < 26; ++i) {
                    std::snprintf(t, sizeof t, " %02X", c.memory()[at + i]);
                    text += t;
                }
                const uint32_t far = uint32_t(c.memory()[at + 0x0e]) | uint32_t(c.memory()[at + 0x0f]) << 8;
                const uint32_t seg = uint32_t(c.memory()[at + 0x10]) | uint32_t(c.memory()[at + 0x11]) << 8;
                std::snprintf(t, sizeof t, " | %02X", c.memory()[seg * 16 + far]);
                text += t;
            }
            std::fprintf(stderr, "int %02Xh AX=%04X BX=%04X CX=%04X DX=%04X EDX=%08X ES=%04X%s %s\n", v,
                         unsigned(c.reg[0] & 0xffff), unsigned(c.reg[3] & 0xffff), unsigned(c.reg[1] & 0xffff),
                         unsigned(c.reg[2] & 0xffff), unsigned(c.reg[2]), unsigned(c.sreg[0]), real ? " real" : "",
                         text.c_str());
        }
    };
    m.resident = [&](reluva::x86::Cpu &c, uint8_t v, bool real) {
        if (v == 0x2f || v == 0x33 || v == 0x67) {
            char t[64];
            std::snprintf(t, sizeof t, "int %02Xh AX=%04Xh%s", v, unsigned(c.reg[0] & 0xffff), real ? " (real)" : "");
            ++asked[t];
        }
        return false;
    };
    if (reluva::pc::SoundBlaster *card = m.soundBlaster())
        card->onUnsupported = [&](uint8_t command) {
            char t[64];
            std::snprintf(t, sizeof t, "Sound Blaster DSP command %02Xh", command);
            ++asked[t];
        };
    if (reluva::dos::Ipx *ipx = m.ipx())
        ipx->onUnsupported = [&](uint16_t function) {
            char t[64];
            std::snprintf(t, sizeof t, "IPX function %04Xh", function);
            ++asked[t];
        };
    if (reluva::pc::Mpu401 *mpu = m.mpu401())
        mpu->onUnsupported = [&](uint8_t command) {
            char t[64];
            std::snprintf(t, sizeof t, "MPU-401 command %02Xh", command);
            ++asked[t];
        };
    m.dos().output = [](std::string_view t) { std::fwrite(t.data(), 1, t.size(), stdout); };
    m.bios().output = m.dos().output;
    m.log = [](const std::string &line) { std::printf("%s\n", line.c_str()); };
    const auto save = [&](const std::string &name) {
        const reluva::pc::Vga::Frame f = m.frame();
        if (f.empty())
            return false;
        if (FILE *out = std::fopen(name.c_str(), "wb")) {
            std::fprintf(out, "P6\n%d %d\n255\n", f.width, f.height);
            const std::vector<uint8_t> rgb = f.rgb();
            std::fwrite(rgb.data(), 1, rgb.size(), out);
            std::fclose(out);
        }
        return true;
    };
    reluva::Error e;
    reluva::audio::Sound sound;
    sound.rate = reluva::dos::Machine::kSoundRate;
    sound.channels = 2;
    // A tenth of a second at a time, so the sound kept between takes stays short.
    // A tenth of a second at a time while there are clicks, each press its own step.
    const double step = every > 0 && picture && clicks.empty() ? every : 0.1;
    // In whole cycles, so a run cut in two at a step meets the same steps after it.
    const auto total = uint64_t(seconds * double(reluva::pc::kClockRate));
    const auto stride = uint64_t(step * double(reluva::pc::kClockRate));
    const auto pictureStride = std::max<uint64_t>(1, uint64_t(every * double(reluva::pc::kClockRate)));
    for (uint64_t done = 0; done < total && !e && !m.ended(); done += stride) {
        const double now = double(done) / double(reluva::pc::kClockRate);
        const double next = double(done + stride) / double(reluva::pc::kClockRate);
        pressKeys(m.board(), keys, now, next);
        clickMouse(m.mouse(), m.frame(), clicks, now, next);
        e = m.run(std::min(stride, total - done));
        m.takeSound(sound.samples);
        // A picture each `every` seconds, numbered by them, however long the steps.
        if (every > 0 && picture && (done + stride) / pictureStride != done / pictureStride)
            save(std::string(picture) + "-" + std::to_string(done / pictureStride) + ".ppm");
    }
    if (wavFile)
        if (FILE *out = std::fopen(wavFile, "wb")) {
            const std::vector<uint8_t> wav = reluva::audio::encodePcmWav(sound);
            std::fwrite(wav.data(), 1, wav.size(), out);
            std::fclose(out);
        }
    if (m.soundBlaster() || m.mpu401()) {
        size_t loud = 0;
        for (const int16_t s : sound.samples)
            loud += s > 64 || s < -64;
        std::printf("sound: %zu frames, %zu samples not silent\n", sound.frames(), loud);
    }
    for (const auto &[what, n] : asked)
        std::printf("unsupported: %s (%d)\n", what.c_str(), n);
    if (const reluva::glide::Glide2Dll *g = m.glide()) {
        std::printf("glide:");
        for (const auto &[name, n] : g->calls())
            std::printf(" %s %llu", name.c_str(), static_cast<unsigned long long>(n));
        std::printf("\n");
    }
    if (e)
        std::printf("failed: %s\n", e.message.c_str());
    if (const std::optional<uint8_t> code = m.dos().exitCode())
        std::printf("ended with %u\n", unsigned(*code));
    if (const std::optional<uint8_t> by = m.dpmi().terminatedBy())
        std::printf("ended by exception %02Xh\n", unsigned(*by));
    if (!m.crashReport().empty())
        std::printf("crash report:\n%s", m.crashReport().c_str());
    const reluva::x86::Cpu &cpu = m.cpu();
    std::printf("eip %08X cs %04X esp %08X, %llu frames, objects at", cpu.eip, cpu.sreg[reluva::x86::Cpu::kCs],
                cpu.reg[reluva::x86::Cpu::ESP], static_cast<unsigned long long>(m.vga().frames()));
    for (const uint32_t at : m.objects())
        std::printf(" %08X", at);
    std::printf("\n");
    if (memoryFile)
        if (FILE *out = std::fopen(memoryFile, "wb")) {
            std::fwrite(m.cpu().memory().data(), 1, m.cpu().memory().size(), out);
            std::fclose(out);
        }
    if (const char *to = option(argc, argv, "-save"))
        saveTo(m, to);
    if (picture && every <= 0 && !save(picture))
        std::printf("nothing on the screen\n");
    return e ? 1 : 0;
}

// dos-real-run: a real-mode program on the real-mode machine, headless, as
// dos-run runs a 32-bit one.
int cmdDosRealRun(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(
            stderr,
            "usage: reluva-tool dos-real-run <folder> <program> [seconds] [picture.ppm] [-writes "
            "folder] [-every seconds] [-sb 16|pro2|pro|2] [-gus] [-patches folder] [-wav file] [-args text] [-xms KiB] [-ems KiB] [-video vga|tandy|pcjr] [-dpmi] [-keys seconds:scan,...] [-env NAME=value] [-clicks seconds:x:y[:r|m],...] [-save file] [-restore file]\n");
        return 2;
    }
    reluva::dos::RealMachine::Settings settings;
    settings.drives['C'] = argv[2];
    settings.program = std::string("C:\\") + argv[3];
    settings.instructionsPerSecond = 10000000;
    settings.environment = {"PATH=C:\\", "COMSPEC=C:\\COMMAND.COM"};
    const double seconds = argc > 4 ? std::atof(argv[4]) : 5;
    double every = 0;
    const char *wavFile = nullptr;
    const char *picture = argc > 5 && argv[5][0] != '-' ? argv[5] : nullptr;
    std::vector<Key> keys;
    std::vector<Click> clicks;
    for (int i = 4; i + 1 < argc; ++i)
        if (std::strcmp(argv[i], "-writes") == 0)
            settings.writes = argv[i + 1];
        else if (std::strcmp(argv[i], "-every") == 0)
            every = std::atof(argv[i + 1]);
        else if (std::strcmp(argv[i], "-wav") == 0)
            wavFile = argv[i + 1];
        else if (std::strcmp(argv[i], "-args") == 0)
            settings.arguments = argv[i + 1];
        else if (std::strcmp(argv[i], "-keys") == 0)
            keys = keysFrom(argv[i + 1]);
        else if (std::strcmp(argv[i], "-env") == 0)
            settings.environment.emplace_back(argv[i + 1]);
        else if (std::strcmp(argv[i], "-clicks") == 0)
            clicks = clicksFrom(argv[i + 1]);
        else if (std::strcmp(argv[i], "-xms") == 0)
            settings.xmsKiB = uint32_t(std::strtoul(argv[i + 1], nullptr, 10));
        else if (std::strcmp(argv[i], "-ems") == 0)
            settings.emsKiB = uint32_t(std::strtoul(argv[i + 1], nullptr, 10));
        else if (std::strcmp(argv[i], "-video") == 0)
            settings.video = std::strcmp(argv[i + 1], "tandy") == 0  ? reluva::dos::RealMachine::Video::kTandy
                             : std::strcmp(argv[i + 1], "pcjr") == 0 ? reluva::dos::RealMachine::Video::kPcjr
                                                                     : reluva::dos::RealMachine::Video::kVga;
        else if (std::strcmp(argv[i], "-sb") == 0) {
            using Model = reluva::pc::SoundBlaster::Model;
            const std::string model = argv[i + 1];
            settings.soundBlaster.emplace();
            settings.soundBlaster->model = model == "2"      ? Model::kSb20
                                           : model == "pro"  ? Model::kSbPro
                                           : model == "pro2" ? Model::kSbPro2
                                                             : Model::kSb16;
        }
    for (int i = 4; i < argc; ++i)
        if (std::strcmp(argv[i], "-dpmi") == 0)
            settings.dpmi = true;
    addUltraSound(settings, argc, argv);
    reluva::dos::RealMachine m(settings);
    std::map<std::string, int> asked;
    const auto ask = [&](const char *format, unsigned a, unsigned b) {
        char t[64];
        std::snprintf(t, sizeof t, format, a, b);
        ++asked[t];
    };
    m.dos().onUnsupported = [&](uint8_t f, uint8_t al) { ask("int 21h AH=%02Xh AL=%02Xh", f, al); };
    m.bios().onUnsupported = [&](uint8_t v, uint16_t ax) { ask("int %02Xh AX=%04Xh", v, ax); };
    m.onUnsupported = [&](uint8_t v, uint16_t ax) { ask("int %02Xh AX=%04Xh", v, ax); };
    m.dos().output = [](std::string_view t) { std::fwrite(t.data(), 1, t.size(), stdout); };
    m.bios().output = m.dos().output;
    if (const reluva::Error e = m.load()) {
        std::fprintf(stderr, "dos-real-run: %s\n", e.message.c_str());
        return 1;
    }
    if (const char *from = option(argc, argv, "-restore"); from && !restoreFrom(m, from, "dos-real-run"))
        return 1;
    if (reluva::pc::SoundBlaster *card = m.soundBlaster())
        card->onUnsupported = [&](uint8_t command) { ask("Sound Blaster DSP command %02Xh%.0u", command, 0); };
    if (reluva::pc::UltraSound *card = m.ultrasound())
        card->onUnsupported = [&](const std::string &what) { ++asked["UltraSound " + what]; };
    if (reluva::dos::Xms *xms = m.xms())
        xms->onUnsupported = [&](uint8_t f) { ask("XMS function %02Xh%.0u", f, 0); };
    if (reluva::dos::Ems *ems = m.ems())
        ems->onUnsupported = [&](uint16_t ax) { ask("int 67h AX=%04Xh%.0u", ax, 0); };
    const auto save = [&](const std::string &name) {
        const reluva::pc::Vga::Frame f = m.frame();
        if (f.empty())
            return false;
        if (FILE *out = std::fopen(name.c_str(), "wb")) {
            std::fprintf(out, "P6\n%d %d\n255\n", f.width, f.height);
            const std::vector<uint8_t> rgb = f.rgb();
            std::fwrite(rgb.data(), 1, rgb.size(), out);
            std::fclose(out);
        }
        return true;
    };
    reluva::Error e;
    reluva::audio::Sound sound;
    sound.rate = reluva::dos::RealMachine::kSoundRate;
    sound.channels = 2;
    // A tenth of a second at a time while there are clicks, each press its own step.
    const double step = every > 0 && picture && clicks.empty() ? every : 0.1;
    // In whole cycles, so a run cut in two at a step meets the same steps after it.
    const auto total = uint64_t(seconds * double(reluva::pc::kClockRate));
    const auto stride = uint64_t(step * double(reluva::pc::kClockRate));
    const auto pictureStride = std::max<uint64_t>(1, uint64_t(every * double(reluva::pc::kClockRate)));
    for (uint64_t done = 0; done < total && !e && !m.ended(); done += stride) {
        const double now = double(done) / double(reluva::pc::kClockRate);
        const double next = double(done + stride) / double(reluva::pc::kClockRate);
        pressKeys(m.board(), keys, now, next);
        clickMouse(m.mouse(), m.frame(), clicks, now, next);
        e = m.run(std::min(stride, total - done));
        m.takeSound(sound.samples);
        // A picture each `every` seconds, numbered by them, however long the steps.
        if (every > 0 && picture && (done + stride) / pictureStride != done / pictureStride)
            save(std::string(picture) + "-" + std::to_string(done / pictureStride) + ".ppm");
    }
    if (wavFile)
        if (FILE *out = std::fopen(wavFile, "wb")) {
            const std::vector<uint8_t> wav = reluva::audio::encodePcmWav(sound);
            std::fwrite(wav.data(), 1, wav.size(), out);
            std::fclose(out);
        }
    size_t loud = 0;
    for (const int16_t s : sound.samples)
        loud += s > 64 || s < -64;
    std::printf("sound: %zu frames, %zu samples not silent\n", sound.frames(), loud);
    for (const auto &[what, n] : asked)
        std::printf("unsupported: %s (%d)\n", what.c_str(), n);
    if (e)
        std::printf("failed: %s\n", e.message.c_str());
    if (const std::optional<uint8_t> code = m.kernel().exitCode())
        std::printf("ended with %u%s\n", unsigned(*code), m.kernel().resident() ? ", resident" : "");
    const reluva::x86::Cpu16 &cpu = m.cpu();
    std::printf("cs:ip %04X:%04X ss:sp %04X:%04X, %llu instructions, %llu frames\n",
                cpu.segment(reluva::x86::Cpu16::CS), cpu.ip, cpu.segment(reluva::x86::Cpu16::SS),
                cpu.get16(reluva::x86::Cpu16::SP), static_cast<unsigned long long>(cpu.executed()),
                static_cast<unsigned long long>(m.frames()));
    if (picture && every <= 0 && !save(picture))
        std::printf("nothing on the screen\n");
    if (const char *to = option(argc, argv, "-save"))
        saveTo(m, to);
    return e ? 1 : 0;
}

const Commands kCommands(
    "",
    {
        {"le-info", "<file>",
         "a 32-bit LE or LX program's header, objects, start and the fixups of each kind "
         "(DOS/4GW's and other DOS extenders' programs, bound to the extender or not)",
         cmdLeInfo},
        {"dos-classify", "<file or folder>... [-list]",
         "count DOS programs by class: real mode or which format, the DOS extender and the "
         "packer, as their marks tell; folders' .EXE, .COM and .EXP files at any depth; "
         "-list gives each file's class too",
         cmdDosClassify},
        {"dos-run",
         "<folder> <program> [seconds] [picture.ppm] [-writes folder] [-cd folder] [-disc image.cue] [-label volume] [-every seconds] [-memory file] [-sb 16|pro2|pro|2] [-mpu base] [-gus] [-patches folder] [-wav file] [-glide voodoo1|voodoo2|...] [-keys seconds:scan,...] [-env NAME=value] [-clicks seconds:x:y[:r|m],...] [-save file] [-restore file]",
         "run a 32-bit DOS program headless, the folder as drive C:, for so many seconds of "
         "its time (5): what it asked for that isn't supported, where it ended, and the "
         "screen as a PPM; -save keeps the machine at the end in a file, -restore puts one back at the start",
         cmdDosRun},
        {"dos-real-run",
         "<folder> <program> [seconds] [picture.ppm] [-writes folder] [-every seconds] [-sb 16|pro2|pro|2] [-gus] [-patches "
         "folder] [-wav file] [-args text] [-xms KiB] [-ems KiB] [-video vga|tandy|pcjr] [-dpmi] [-keys seconds:scan,...] [-env NAME=value] [-clicks seconds:x:y[:r|m],...] [-save file] [-restore file]",
         "run a real-mode DOS program headless on the real-mode machine, the folder as drive C:, "
         "for so many seconds of its time (5) at 10 million instructions a second: what it asked "
         "for that isn't supported, where it ended, and the screen as a PPM; -save and -restore as dos-run's",
         cmdDosRealRun},
    });

} // namespace
