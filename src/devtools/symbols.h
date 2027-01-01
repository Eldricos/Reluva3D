// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#ifdef _WIN32

namespace reluva::tool {

/** What the code at an address is, as far as it's known. No folder's name is in it, which may have the user's. */
struct Place {
    char module[100] = "";         // the file; "" for code written as it ran
    unsigned long long offset = 0; // in the module
    char function[400] = "";
    unsigned long long past = 0; // from the function's start
    char file[100] = "";         // the source, with its line
    unsigned long line = 0;
};

/**
 * Finds an address, by the .pdb beside the program. `returned` for where a
 * call returns to, which may already be the next line's or function's.
 * From one thread at a time.
 */
Place placeOf(const void *address, bool returned);

} // namespace reluva::tool

#endif
