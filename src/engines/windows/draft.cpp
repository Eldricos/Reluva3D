// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A first draft of a Windows game's record, for a developer to finish
// (docs/engines/windows/drafting.md).

#include "engines/windows/draft.h"

#include "common/detection.h"
#include "common/fs.h"
#include "common/text.h"
#include "engines/windows/host.h"
#include "engines/windows/records.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iterator>
#include <map>
#include <system_error>
#include <thread>
#include <tuple>

namespace reluva::windows {

namespace {

namespace stdfs = std::filesystem;
using Verdict = x86::WindowsNeeds::Verdict;

// Files a game's record is told by, past its program: the largest, which
// are its data, and so least likely to be shared with another release.
constexpr size_t kDataSignatures = 3;
// A program that's more likely an installer, a launcher's helper or a
// runtime's than the game.
constexpr std::string_view kNotTheGame[] = {
    "SETUP",    "INSTALL", "UNINST",  "UNWISE", "ISUNINST", "_ISDEL", "DXSETUP", "DXDIAG",  "AUTORUN",  "REGISTER",
    "VCREDIST", "CONFIG",  "DIRECTX", "UPDATE", "PATCH",    "README", "SUPPORT", "ISSETUP", "DOTNETFX", "DETECT"};

std::string windowsPath(const stdfs::path &relative) {
    std::string s = relative.generic_string();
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

// The game's program: one Reluva hosts, not an installer's name, nothing
// missing before gaps, at the top before in a folder, then the largest.
std::string chooseProgram(const std::vector<Draft::Program> &programs, const std::map<std::string, uint64_t> &sizes) {
    const Draft::Program *best = nullptr;
    const auto rank = [&](const Draft::Program &p) {
        return std::tuple(!notTheGame(p.path), p.verdict == Verdict::kNothingMissing, -int64_t(depth(p.path)),
                          sizes.at(p.path));
    };
    for (const Draft::Program &p : programs)
        if (p.refusal.empty() && (!best || rank(p) > rank(*best)))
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

// The least processor whose instructions the code reaches from where it's
// entered: a program checks CPUID before the others, so what's only swept
// isn't counted.
std::string cpuFor(const x86::WindowsNeeds &needs) {
    using x86::InstructionSet;
    InstructionSet most = InstructionSet::k386;
    for (const auto &module : needs.instructions)
        for (const auto &use : module.scan.uses)
            if (use.reached)
                most = std::max(most, use.set);
    switch (most) {
    case InstructionSet::kSse3:
        return "pentium-4-prescott";
    case InstructionSet::kSse2:
        return "pentium-4";
    case InstructionSet::kSse:
    case InstructionSet::kFxsr:
    case InstructionSet::kMmxExt:
        return "pentium-iii";
    case InstructionSet::k3dNowExt:
        return "athlon";
    case InstructionSet::k3dNow:
        return "k6-2";
    case InstructionSet::kMmx:
        return "pentium-mmx";
    default:
        return "";
    }
}

const char *verdictName(Verdict v) {
    switch (v) {
    case Verdict::kNothingMissing:
        return "nothing missing";
    case Verdict::kGaps:
        return "gaps";
    case Verdict::kNotHosted:
        break;
    }
    return "not hosted";
}

void runProgram(const stdfs::path &folder, const DraftOptions &options, Draft &draft) {
    Draft::Run &run = draft.run;
    HostSetup setup;
    setup.game = folder;
    setup.saves = options.writes;
    setup.program = draft.program;
    setup.parts = draft.parts;
    setup.cpu = draft.cpu;
    if (!draft.discImages.empty())
        setup.disc = draft.discImages.front();
    x86::HostedProgram runner(runnerOptions());
    runner.options().closeWait = std::chrono::milliseconds(0);
    runner.start([&runner, &setup] { return runHosted(runner, setup); });
    run.ran = true;
    const auto start = std::chrono::steady_clock::now();
    x86::HostedProgram::Frame last;
    bool finished = false;
    while (!finished && run.seconds < options.seconds) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        run.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        if (x86::HostedProgram::Frame f; runner.frame(f))
            last = std::move(f);
        if (const std::string out = runner.takeOutput(); !out.empty() && run.said.size() < 4096)
            run.said.append(out.substr(0, 4096 - run.said.size()));
        finished = runner.finished(run.ended, run.error);
    }
    run.seconds = std::min(run.seconds, options.seconds);
    run.frames = runner.framesShown();
    run.width = last.width;
    run.height = last.height;
    run.pixels = std::move(last.pixels);
}

void appendf(std::string &out, const char *format, auto... values) {
    char t[512];
    std::snprintf(t, sizeof t, format, values...);
    out += t;
}

const char *sourceName(x86::WindowsNeeds::Source s) {
    using Source = x86::WindowsNeeds::Source;
    switch (s) {
    case Source::kAlways:
        return "always";
    case Source::kPart:
        return "with a part";
    case Source::kStub:
        return "a stub";
    case Source::kGame:
        return "the game's";
    case Source::kMissing:
        break;
    }
    return "missing";
}

} // namespace

Error draftGame(const stdfs::path &folder, const DraftOptions &options, Draft &draft) {
    std::error_code ec;
    if (!stdfs::is_directory(folder, ec))
        return Error::fail("no folder at " + folder.string());
    draft = {};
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
    const x86::WindowsScanner scanner;
    std::map<std::string, x86::WindowsNeeds> scans;
    for (const stdfs::path &file : files) {
        const std::string path = windowsPath(file.lexically_relative(folder));
        const uint64_t size = stdfs::file_size(file, ec);
        sizes[path] = ec ? 0 : size;
        const std::string ext = text::toUpper(file.extension().string());
        if (ext == ".CUE" || ext == ".ISO") {
            draft.discImages.push_back(file);
        } else if (ext == ".EXE") {
            x86::WindowsNeeds needs = scanner.scan(file);
            draft.programs.push_back({path, needs.refusal, needs.verdict()});
            scans[path] = std::move(needs);
        } else {
            data.emplace_back(sizes[path], path);
        }
    }
    draft.program = options.program.empty() ? chooseProgram(draft.programs, sizes) : windowsPath(options.program);
    if (!draft.program.empty() && !sizes.contains(draft.program))
        return Error::fail("no program " + draft.program + " in " + folder.string());
    draft.id = idFrom(draft.program);
    draft.title = titleFrom(draft.id);
    if (const auto it = scans.find(draft.program); it != scans.end()) {
        draft.needs = it->second;
        for (const std::string &part : draft.needs.parts) {
            const uint32_t bit = partNamed(part);
            if (bit)
                draft.parts |= bit;
            else
                draft.extra.push_back(part);
        }
        draft.cpu = cpuFor(draft.needs);
    }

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

    if (!draft.program.empty() && draft.needs.refusal.empty() && options.seconds > 0 && !options.writes.empty())
        runProgram(folder, options, draft);
    return {};
}

std::string draftRecord(const Draft &d) {
    std::string out;
    appendf(out, "// %s: drafted by reluva-tool windows draft; every line still to check.\n", d.title.c_str());
    appendf(out, "GameRecord %s() {\n    GameRecord r;\n", d.id.c_str());
    appendf(out, "    r.gameId = \"%s\";\n    r.name = \"%s\";\n", d.id.c_str(), d.title.c_str());
    out += "    r.release = \"(release to name)\";\n    r.language = \"en\";\n";
    out += "    r.files = {";
    for (size_t i = 0; i < d.signatures.size(); ++i) {
        const Draft::Signature &s = d.signatures[i];
        appendf(out, "%s{\"%s\", \"%s\", %llu}", i ? ",\n               " : "", s.name.c_str(), s.md5.c_str(),
                static_cast<unsigned long long>(s.size));
    }
    out += "};\n";
    std::string program = d.program;
    for (size_t at = 0; (at = program.find('\\', at)) != std::string::npos; at += 2)
        program.insert(at, "\\");
    appendf(out, "    r.program = \"%s\";\n", program.c_str());
    appendf(out, "    r.driveLabel = \"%s\";\n", text::toUpper(d.id).substr(0, 11).c_str());
    out += "    // As windows-needs finds.\n    r.parts = ";
    bool first = true;
    for (const PartName &p : partNames())
        if (d.parts & p.part) {
            appendf(out, "%s%s", first ? "" : " | ", p.constant);
            first = false;
        }
    out += first ? "0;\n" : ";\n";
    for (const std::string &e : d.extra)
        appendf(out, "    // The scan also names %s, which no Part turns on.\n", e.c_str());
    if (!d.cpu.empty())
        appendf(out,
                "    // Its code reaches %s's instructions: without a processor's setting, told it's one.\n"
                "    r.cpu = \"%s\";\n",
                d.cpu.c_str(), d.cpu.c_str());
    out += "    r.windowsVersion = \"\"; // the release it was made for: 95, 98, xp\n";
    appendf(out, "    r.icons = {\"%s\"};\n", program.c_str());
    out += "    r.nativeControls = NativeControls::kUnreviewed;\n    return r;\n}\n";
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
    out += "original_platforms=Windows\nseries=\ndescription=\n";
    out += "compatibility=\ncompatibility_notes=\n";
    appendf(out, "known_issues=docs/engines/windows/games/%s/KNOWN_DIFFERENCES.md\n", d.id.c_str());
    return out;
}

std::string draftReport(const Draft &d) {
    std::string out;
    appendf(out, "# %s: a draft\n\n", d.title.c_str());
    out += "Drafted by `reluva-tool windows draft`, for a developer to finish into a\n"
           "supported game: not a record, and not offered to players.\n\n";
    out += "## Programs\n\n| Program | Hosted | Verdict |\n|---|---|---|\n";
    for (const Draft::Program &p : d.programs)
        appendf(out, "| `%s`%s | %s | %s |\n", p.path.c_str(), p.path == d.program ? " (the game?)" : "",
                p.refusal.empty() ? "yes" : p.refusal.c_str(), verdictName(p.verdict));
    if (d.program.empty())
        out += "\nNo program here is one Reluva hosts: a 32-bit Windows program.\n";
    if (!d.discImages.empty()) {
        out += "\n## Disc images\n\n";
        for (const stdfs::path &p : d.discImages)
            appendf(out, "- `%s`\n", p.filename().string().c_str());
    }
    const x86::WindowsNeeds &n = d.needs;
    if (!d.program.empty()) {
        appendf(out, "\n## What it needs\n\nThe windows-needs scan's verdict: **%s**.\n\n", verdictName(n.verdict()));
        if (!n.modules.empty()) {
            out += "- **The game's DLLs** it loads:";
            for (const std::string &m : n.modules)
                appendf(out, " `%s`", m.c_str());
            out += "\n";
        }
        if (!n.parts.empty()) {
            out += "- **Parts** a host turns on:";
            for (const std::string &p : n.parts)
                appendf(out, " `%s`", p.c_str());
            out += "\n";
        }
        if (!d.cpu.empty())
            appendf(out, "- **Processor**: its code reaches %s's instructions.\n", d.cpu.c_str());
        for (const auto &r : n.renderers)
            appendf(out, "- **Renderer**: %s, in `%s` (%s).\n", r.what.c_str(), r.module.c_str(), r.why.c_str());
        for (const std::string &dll : n.missingDlls)
            appendf(out, "- **Missing DLL**: `%s`.\n", dll.c_str());
        for (const auto &i : n.imports)
            if (i.source == x86::WindowsNeeds::Source::kMissing || i.source == x86::WindowsNeeds::Source::kStub)
                appendf(out, "- **%s**: `%s!%s`, from `%s`.\n", sourceName(i.source), i.dll.c_str(), i.name.c_str(),
                        i.module.c_str());
        for (const std::string &g : n.gaps)
            appendf(out, "- **Gap**: %s.\n", g.c_str());
    }
    const Draft::Run &r = d.run;
    if (r.ran) {
        appendf(out, "\n## The run\n\n%.1f seconds of real time, with the parts above.\n\n", r.seconds);
        if (r.ended)
            out += "- **Ended** by itself.\n";
        else if (!r.error.empty())
            appendf(out, "- **Stopped**: %s\n", r.error.c_str());
        else
            out += "- **Still running** when the time was up.\n";
        appendf(out, "- **Screen**: %llu frames shown; the last %s.\n", static_cast<unsigned long long>(r.frames),
                r.width ? (std::to_string(r.width) + " by " + std::to_string(r.height)).c_str() : "none");
        if (!r.said.empty())
            out += "\nIt wrote:\n\n```\n" + r.said + (r.said.back() == '\n' ? "" : "\n") + "```\n";
    }
    out += "\n## Left to do\n\n"
           "The launcher checklist (docs/launcher-integration.md), each\n"
           "item for this game: the record's release named, its files checked\n"
           "against a second copy, the parts and Windows release tried, its\n"
           "metadata sourced, its controls, its saves, its disc, its tests and\n"
           "its docs pages.\n";
    return out;
}

} // namespace reluva::windows
