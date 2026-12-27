// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey {

/** A routine's parameter as declared: `int bLineOfSight=FALSE`. */
struct NWScriptParameter {
    std::string type;
    std::string name;
    std::string defaultValue; ///< As written, "" if it has none.
};

/** A routine of the program's, as `nwscript.nss` declares it. */
struct NWScriptRoutine {
    std::string returnType;
    std::string name;
    std::vector<NWScriptParameter> parameters;

    /** The parameters before the first with a default. */
    size_t required() const;
};

/** A constant, as `int TRUE = 1;` declares it. */
struct NWScriptConstant {
    std::string type;
    std::string name;
    std::string value; ///< As written.
};

/**
 * The routines and constants `nwscript.nss` declares, as
 * docs/engines/odyssey/games/kotor/formats/ncs.md#nwscriptnss describes:
 * a routine's number is its place among the declarations.
 */
class NWScript {
public:
    /**
     * Reads the declarations from the file's text, its comments and
     * `#define` lines passed over.
     * @return An error naming a statement that's neither; the lists are
     *         then left empty.
     */
    Error parse(std::string_view text);

    const std::vector<NWScriptRoutine> &routines() const { return _routines; }
    const std::vector<NWScriptConstant> &constants() const { return _constants; }
    /** The routine numbered `number`, or nullptr past the last. */
    const NWScriptRoutine *routine(size_t number) const;

private:
    std::vector<NWScriptRoutine> _routines;
    std::vector<NWScriptConstant> _constants;
};

} // namespace reluva::odyssey
