// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/pe.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reluva::x86 {

/**
 * What a program needs of the graphics, sound and input libraries and of
 * Visual C++'s runtimes, and which of it Reluva has; and of every DLL it
 * imports from, what nothing stands in for.
 */
struct MediaNeeds {
    /** Whether something a program needs is there for it. */
    enum class Have {
        kNo,
        kStub, // it can be called, and does nothing
        kYes,
    };
    /** A function imported from a library, as MediaLibraries provides it. */
    struct Function {
        std::string name; // "#5" by ordinal
        Have have = Have::kNo;
    };
    /** A library: imported, or only named in the program's data, as one loaded by name is. */
    struct Library {
        std::string dll; // lower case
        std::string what;
        bool imported = false;
        Have have = Have::kNo; // kYes: LoadLibrary would find it (something of it is provided, or it's loaded)
        std::vector<Function> functions;
    };
    std::vector<Library> libraries;
    /** A COM interface or class whose ID the program holds. */
    struct Id {
        std::string name; // "IDirect3D3", "CLSID_DirectSound"
        Have have = Have::kNo;
    };
    std::vector<Id> ids;
    /** A DLL the program imports from, and its imports that the loader would leave unbound. */
    struct Unbound {
        std::string dll; // as the program first names it
        size_t imports = 0;
        std::vector<std::string> functions; // "#5" by ordinal
    };
    std::vector<Unbound> unbound; // every DLL imported from, in the program's order
};

/**
 * Finds programs' MediaNeeds, by a process of its own given every library
 * and every stand-in of Reluva's shared code
 * (docs/common/x86/media-libraries.md).
 */
class MediaScanner {
public:
    MediaScanner();
    ~MediaScanner();
    /** What a program or DLL needs; `pe` is parsePe's of `file`. */
    MediaNeeds scan(const std::vector<uint8_t> &file, const PeImage &pe) const;

private:
    struct State;
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
