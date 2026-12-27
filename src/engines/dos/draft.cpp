// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A first draft of a DOS game's record, for a developer to finish
// (docs/engines/dos/drafting.md).

#include "engines/dos/draft.h"

#include "common/detection.h"
#include "common/fs.h"
#include "common/iso9660.h"
#include "common/stream.h"
#include "common/text.h"
#include "emulation/dos/machine.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <system_error>
#include <tuple>

namespace reluva::dos {

namespace {

namespace stdfs = std::filesystem;

// Files a game's record is told by, past its program: the largest, which
// are its data, and so least likely to be shared with another release.
constexpr size_t kDataSignatures = 4;
// A program that's more likely a setup or a driver test than the game.
constexpr std::string_view kNotTheGame[] = {"SETUP",  "INSTALL", "CONFIG", "SETSOUND", "SOUND", "UNINST",
                                            "DOS4GW", "DOS4G",   "DOS32A", "PMODEW",   "DETECT"};

std::string dosPath(const stdfs::path &relative) {
    std::string s = text::toUpper(relative.generic_string());
    std::replace(s.begin(), s.end(), '/', '\\');
    return s;
}

bool notTheGame(const std::string &path) {
    const std::string stem = text::toUpper(stdfs::path(path).stem().string());
    return std::any_of(std::begin(kNotTheGame), std::end(kNotTheGame),
                       [&](std::string_view n) { return stem.starts_with(n); });
}

size_t depth(const std::string &path) {
    return size_t(std::count(path.begin(), path.end(), '\\'));
}

// The game's program: one the machine runs, at the top before in a
// folder, not a setup's or extender's name, then the largest.
std::string chooseProgram(const std::vector<Draft::Program> &programs, const std::map<std::string, uint64_t> &sizes) {
    const Draft::Program *best = nullptr;
    const auto rank = [&](const Draft::Program &p) {
        return std::tuple(!notTheGame(p.path), -int64_t(depth(p.path)), sizes.at(p.path));
    };
    for (const Draft::Program &p : programs)
        if (p.runs && (!best || rank(p) > rank(*best)))
            best = &p;
    return best ? best->path : std::string();
}

std::string idFrom(const std::string &program) {
    std::string id;
    for (const char c : text::toLower(stdfs::path(program).stem().string()))
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            id += c;
    return id.empty() ? "game" : id;
}

std::string titleFrom(const std::string &id) {
    std::string t = id;
    if (!t.empty() && t[0] >= 'a' && t[0] <= 'z')
        t[0] = char(t[0] - 'a' + 'A');
    return t;
}

void runProgram(const stdfs::path &folder, const DraftOptions &options, Draft &draft) {
    Draft::Run &run = draft.run;
    Machine::Settings settings;
    settings.drives['C'] = folder;
    settings.writes = options.writes;
    settings.program = "C:\\" + draft.program;
    // A fixed pace, so the same game gives the same draft.
    settings.instructionsPerSecond = 50000000;
    settings.environment = {"PATH=C:\\", "COMSPEC=C:\\COMMAND.COM"};
    settings.soundBlaster.emplace();
    settings.mpu401.emplace();
    if (const auto cd = fs::findDirectory(folder, "CD")) {
        settings.drives['D'] = *cd;
        settings.cdDrives = "D";
        if (!options.label.empty())
            settings.labels['D'] = options.label;
    } else if (!draft.discImages.empty()) {
        settings.discs['D'] = draft.discImages.front();
        settings.cdDrives = "D";
    }
    Machine m(settings);
    if (const Error e = m.load()) {
        run.error = e.message;
        return;
    }
    const auto ask = [&](const char *format, unsigned a, unsigned b) {
        char t[64];
        std::snprintf(t, sizeof t, format, a, b);
        ++run.asked[t];
    };
    m.dos().onUnsupported = [&](uint8_t f, uint8_t al) { ask("int 21h AH=%02Xh AL=%02Xh", f, al); };
    m.dpmi().onUnsupported = [&](uint16_t ax) { ask("int 31h AX=%04Xh%.0u", ax, 0); };
    m.bios().onUnsupported = [&](uint8_t v, uint16_t ax) { ask("int %02Xh AX=%04Xh", v, ax); };
    if (pc::SoundBlaster *card = m.soundBlaster())
        card->onUnsupported = [&](uint8_t c) { ask("Sound Blaster DSP command %02Xh%.0u", c, 0); };
    if (pc::Mpu401 *mpu = m.mpu401())
        mpu->onUnsupported = [&](uint8_t c) { ask("MPU-401 command %02Xh%.0u", c, 0); };
    m.dos().output = [&](std::string_view t) {
        if (run.said.size() < 4096)
            run.said.append(t.substr(0, 4096 - run.said.size()));
    };
    m.bios().output = m.dos().output;
    run.ran = true;
    std::vector<int16_t> sound;
    Error e;
    // A tenth of a second at a time, so the sound kept between takes stays short.
    constexpr double kStep = 0.1;
    for (int n = 0; double(n) * kStep < options.seconds && !e && !m.ended(); ++n) {
        e = m.run(uint64_t(std::min(kStep, options.seconds - double(n) * kStep) * double(pc::kClockRate)));
        m.takeSound(sound);
        for (const int16_t s : sound)
            run.soundFrames += s > 64 || s < -64;
        sound.clear();
        run.seconds = std::min(options.seconds, double(n + 1) * kStep);
    }
    if (e)
        run.error = e.message;
    run.code = m.dos().exitCode();
    run.crashReport = m.crashReport();
    run.frames = m.vga().frames();
    run.screen = m.vga().frame();
}

void appendf(std::string &out, const char *format, auto... values) {
    char t[512];
    std::snprintf(t, sizeof t, format, values...);
    out += t;
}

} // namespace

Error draftGame(const stdfs::path &folder, const DraftOptions &options, Draft &draft) {
    std::error_code ec;
    if (!stdfs::is_directory(folder, ec))
        return Error::fail("no folder at " + folder.string());
    draft = {};
    draft.cdFolder = fs::findDirectory(folder, "CD").has_value();
    if (draft.cdFolder)
        draft.label = options.label;
    std::map<std::string, uint64_t> sizes;
    std::vector<std::pair<uint64_t, std::string>> data;
    std::vector<stdfs::path> files;
    const auto how = stdfs::directory_options::skip_permission_denied;
    for (auto it = stdfs::recursive_directory_iterator(folder, how, ec);
         !ec && it != stdfs::recursive_directory_iterator(); it.increment(ec))
        if (it->is_regular_file(ec))
            files.push_back(it->path());
    // The same draft on every system, whatever order its folder lists in.
    std::stable_sort(files.begin(), files.end(), [](const auto &a, const auto &b) { return a < b; });
    for (const stdfs::path &file : files) {
        const std::string path = dosPath(file.lexically_relative(folder));
        const uint64_t size = stdfs::file_size(file, ec);
        sizes[path] = ec ? 0 : size;
        const std::string ext = text::toUpper(file.extension().string());
        if (ext == ".CUE" || ext == ".ISO")
            draft.discImages.push_back(file);
        else if (ext == ".EXE" || ext == ".COM" || ext == ".EXP") {
            std::vector<uint8_t> bytes;
            if (!readFile(file, bytes))
                continue;
            Draft::Program p{path, classifyDosProgram(bytes, file.filename().string())};
            p.runs = p.kind.format == DosProgram::Format::kLe || p.kind.format == DosProgram::Format::kLx;
            draft.programs.push_back(std::move(p));
        } else if (!path.starts_with("CD\\"))
            // The disc's files tell the disc, not the install.
            data.emplace_back(sizes[path], path);
    }
    draft.program = options.program.empty() ? chooseProgram(draft.programs, sizes) : dosPath(options.program);
    if (!draft.program.empty() && !sizes.contains(draft.program))
        return Error::fail("no program " + draft.program + " in " + folder.string());
    draft.id = idFrom(draft.program);
    draft.title = titleFrom(draft.id);

    // Largest first; by name among the same size.
    std::stable_sort(data.begin(), data.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    std::vector<std::string> toSign;
    if (!draft.program.empty())
        toSign.push_back(draft.program);
    for (size_t i = 0; i < data.size() && i < kDataSignatures; ++i)
        toSign.push_back(data[i].second);
    for (const std::string &path : toSign) {
        std::string name = path;
        std::replace(name.begin(), name.end(), '\\', '/');
        const std::optional<std::string> md5 = fs::md5File(folder / stdfs::path(name), kDetectionHashBytes);
        draft.signatures.push_back({name, md5.value_or(""), sizes[path]});
    }

    if (!draft.program.empty() && options.seconds > 0 && !options.writes.empty())
        runProgram(folder, options, draft);
    return {};
}

std::string draftRecord(const Draft &d) {
    std::string out;
    appendf(out, "// %s: drafted by reluva-tool dos draft; every line still to check.\n", d.title.c_str());
    appendf(out, "constexpr const char *kGameId = \"%s\";\n\n", d.id.c_str());
    out += "const std::vector<GameVariant> kVariants = {\n";
    appendf(out, "    {kGameId,\n     \"%s (release to name)\",\n     \"en\",\n     \"dos\",\n     {", d.title.c_str());
    for (size_t i = 0; i < d.signatures.size(); ++i) {
        const Draft::Signature &s = d.signatures[i];
        appendf(out, "%s{\"%s\", \"%s\", %llu}", i ? ",\n      " : "", s.name.c_str(), s.md5.c_str(),
                static_cast<unsigned long long>(s.size));
    }
    out += "}},\n};\n\n";
    out += "// hostOptions: the drives and program the draft's run had.\n";
    out += "options.drives['C'] = game;\n";
    if (d.cdFolder) {
        out += "options.drives['D'] = game / kCdFolder;\noptions.cdDrives = \"D\";\n";
        if (!d.label.empty())
            appendf(out, "options.labels['D'] = \"%s\";\n", d.label.c_str());
    } else if (!d.discImages.empty())
        out += "options.cdDrives = \"D\";\noptions.discs['D'] = /* the disc's image, as the import keeps it */;\n";
    appendf(out, "options.program = \"C:\\\\%s\";\n", d.program.c_str());
    return out;
}

std::string draftMetadata(const Draft &d) {
    std::string out;
    out += "# Original computer release; factual metadata only.\n";
    out += "# Sources: each fact's, still to find (docs/launcher-integration.md#game-details).\n";
    out += "[game]\n";
    appendf(out, "title=%s\n", d.title.c_str());
    out += "developer=\npublisher=\nrelease_year=\ngenre=\ntheme=\nesrb=\ngame_modes=\nmax_players=\n"
           "input_devices=\nlanguages=\n";
    out += "original_platforms=DOS\nseries=\ndescription=\n";
    out += "compatibility=\ncompatibility_notes=\n";
    appendf(out, "known_issues=docs/engines/dos/games/%s/KNOWN_DIFFERENCES.md\n", d.id.c_str());
    return out;
}

std::string draftReport(const Draft &d) {
    std::string out;
    appendf(out, "# %s: a draft\n\n", d.title.c_str());
    out += "Drafted by `reluva-tool dos draft`, for a developer to finish into a\n"
           "supported game: not a record, and not offered to players.\n\n";
    out += "## Programs\n\n| Program | What it is | Runs here |\n|---|---|---|\n";
    for (const Draft::Program &p : d.programs)
        appendf(out, "| `%s`%s | %s | %s |\n", p.path.c_str(), p.path == d.program ? " (the game?)" : "",
                p.kind.describe().c_str(), p.runs ? "yes" : "no");
    if (d.program.empty())
        out += "\nNo program here is one the DOS machine runs (an LE or LX program, as\n"
               "DOS/4GW's are): the game waits for real mode, or another extender.\n";
    if (d.cdFolder && d.label.empty())
        out += "\nThe `CD` folder was drive D: with no volume label: a game that checks\n"
               "its disc's may say it's missing. Run again with `--label`, the label\n"
               "the disc has.\n";
    if (!d.discImages.empty()) {
        out += "\n## Disc images\n\n";
        for (const stdfs::path &p : d.discImages)
            appendf(out, "- `%s`\n", p.filename().string().c_str());
    }
    const Draft::Run &r = d.run;
    if (r.ran) {
        appendf(out,
                "\n## The run\n\n%.1f seconds of the machine's time, at 50 million instructions a\n"
                "second, with a Sound Blaster 16 and an MPU-401.\n\n",
                r.seconds);
        if (r.code)
            appendf(out, "- **Ended** with code %u.\n", unsigned(*r.code));
        if (!r.error.empty())
            appendf(out, "- **Failed**: %s\n", r.error.c_str());
        appendf(out, "- **Screen**: %llu frames; at the end %s.\n", static_cast<unsigned long long>(r.frames),
                r.screen.empty() ? "nothing drawn"
                                 : (std::to_string(r.screen.width) + " by " + std::to_string(r.screen.height)).c_str());
        appendf(out, "- **Sound**: %zu samples not silent.\n", r.soundFrames);
        if (r.asked.empty())
            out += "- **Asked for** nothing unsupported.\n";
        else {
            out += "- **Asked for**, unsupported:\n";
            for (const auto &[what, n] : r.asked)
                appendf(out, "  - %s (%d)\n", what.c_str(), n);
        }
        if (!r.said.empty())
            out += "\nIt wrote:\n\n```\n" + r.said + (r.said.back() == '\n' ? "" : "\n") + "```\n";
        if (!r.crashReport.empty())
            out += "\nCrash report:\n\n```\n" + r.crashReport + "```\n";
    } else if (!r.error.empty())
        appendf(out, "\n## The run\n\nIt didn't load: %s\n", r.error.c_str());
    out += "\n## Left to do\n\n"
           "The launcher checklist (docs/launcher-integration.md), each\n"
           "item for this game: the record's release named, its files checked\n"
           "against a second copy, its metadata sourced, its controls, its saves,\n"
           "its disc, its tests and its docs pages.\n";
    return out;
}

} // namespace reluva::dos
