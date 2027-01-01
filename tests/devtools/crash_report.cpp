// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Crashes in the way its argument names, for what reluva-tool writes of a
// crash (src/devtools/crash_report.h) to be checked by ctest; or is
// sampled (src/devtools/sampler.h).

#include "devtools/crash_report.h"
#include "devtools/sampler.h"

#include <chrono>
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

// Not in the namespace above: a build without line information names only
// what other files can call.
#ifdef _MSC_VER
__declspec(noinline)
#else
[[gnu::noinline]]
#endif
void spinForSampler() {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(300);
    while (std::chrono::steady_clock::now() < end) {}
}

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
    if (how == "sample") {
        reluva::tool::Sampler sampler;
        sampler.start();
        spinForSampler();
        sampler.stop();
        sampler.print();
    }
    return 0;
}
