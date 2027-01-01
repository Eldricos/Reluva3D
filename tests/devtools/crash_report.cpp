// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Crashes in the way its argument names, for what reluva-tool writes of a
// crash (src/devtools/crash_report.h) to be checked by ctest.

#include "devtools/crash_report.h"

#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <thread>

namespace {

void fail() {
    throw std::runtime_error("no such luck");
}

} // namespace

int main(int argc, char **argv) {
    reluva::tool::reportCrashes();
    const std::string how = argc > 1 ? argv[1] : "";
    if (how == "throw")
        fail();
    if (how == "thread")
        std::thread(fail).join();
    if (how == "abort")
        std::abort();
    if (how == "access") {
        // The system's own memory. (Not address 0, which Wine can have.)
        *reinterpret_cast<volatile int *>(~uintptr_t(0xfff)) = 1;
    }
    return 0;
}
