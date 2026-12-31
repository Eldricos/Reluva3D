// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/instruction_scan.h"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace reluva::x86 {

/**
 * What a Windows program needs to run hosted, and which of it Reluva has:
 * every function it and its own DLLs import, the COM IDs they hold, the
 * libraries they only name, and a verdict (docs/common/x86/windows-needs.md).
 */
struct WindowsNeeds {
    /** Where something the program needs is found. */
    enum class Source {
        kAlways, // stood in for in every hosted process
        kPart,   // stood in for once a host turns `part` on
        kStub,   // stood in for, doing nothing (`part` names what turns it on, if anything)
        kGame,   // the game's own DLL, `part`, exports it
        kMissing,
    };
    /** A function imported by the program or one of the game's DLLs it loads. */
    struct Import {
        std::string module; // the importing file's name
        std::string dll;    // as imported
        std::string name;   // "#5" by ordinal
        Source source = Source::kMissing;
        std::string part;
    };
    /** A COM class or interface whose ID one of them holds, or a library they only name. */
    struct Named {
        std::string name; // "IDirect3D3", "CLSID_DirectSound"; a DLL's name in lower case
        std::string what; // a library's: "Glide 2"
        Source source = Source::kMissing;
        std::string part;
    };
    /**
     * How far Reluva gets with it, by what can be seen without running it:
     * by its imports, as the IDs and named libraries are only hints (a
     * program holds the IDs of an SDK's whole library, and loads a library
     * it names only if it's there).
     */
    enum class Verdict {
        kNothingMissing, // every import is there, once `parts` are on
        kGaps,           // something is missing: `missingDlls`, `gaps` and the kMissing imports
        kNotHosted,      // not a program Reluva hosts: `refusal` says why
    };

    std::string program;                  // its file name
    std::string refusal;                  // why it isn't hosted: a DOS, 16-bit, 64-bit or .NET program
    std::vector<std::string> modules;     // the game's DLLs it loads, in loadProgram's order
    std::vector<std::string> missingDlls; // imported, neither the game's nor stood in for
    std::vector<Import> imports;
    std::vector<Named> ids;
    std::vector<std::string> devices; // Direct3D's device types whose IDs it holds: "IDirect3DHALDevice"
    std::vector<Named> libraries;     // known graphics, sound and input libraries named only in data
    /**
     * The instruction sets the program and each of the game's DLLs use, as
     * a hint too: a program checks CPUID before taking a path for MMX or
     * SSE, and has another for a processor without.
     */
    struct Instructions {
        std::string module;
        InstructionScan scan;
    };
    std::vector<Instructions> instructions;
    /**
     * A renderer the program offers, as a hint too: from what the program,
     * the game's DLLs it imports and the game's DLLs it names (in its data,
     * or in an .ini file beside it) import, name and hold. A program draws
     * with at most one at a time, chosen by its own settings.
     */
    struct Renderer {
        std::string api;    // as the `renderer` key: "direct3d", "glide", "opengl" or "software"
        std::string what;   // "Direct3D 6", "Glide 2", "3dfx's MiniGL"; for software, what it draws into
        std::string module; // the file that has it
        std::string why;    // "imports d3d8.dll", "names glide2x.dll", "holds IDirect3D3"
    };
    std::vector<Renderer> renderers;
    std::vector<std::string> parts; // what a host turns on for its imports, in the scanner's order
    std::vector<std::string> gaps;  // what isn't a missing function: delay-loaded imports, import loops

    Verdict verdict() const;
};

/**
 * Scans programs, by processes of its own: one as every hosting engine
 * makes it, and one for each part a host can turn on.
 */
class WindowsScanner {
public:
    WindowsScanner();
    ~WindowsScanner();
    WindowsScanner(const WindowsScanner &) = delete;
    WindowsScanner &operator=(const WindowsScanner &) = delete;
    /** The parts a host can turn on, in the order they're tried: "Machine::directX8", "provideXpCalls()". */
    std::vector<std::string> partNames() const;
    /** What `program` needs, its own DLLs read from its folder as loadProgram would. */
    WindowsNeeds scan(const std::filesystem::path &program) const;

private:
    struct State;
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
