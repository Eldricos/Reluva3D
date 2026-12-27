// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// InstallShield 11 launchers' files (common/installshield_launcher.h), on
// launchers built by the test (tests/support/installshield_launcher_writer.h).

#include "common/installshield_launcher.h"

#include "tests/support/damage.h"
#include "tests/support/installshield_launcher_writer.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

std::vector<uint8_t> text(size_t n, int seed) {
    std::string out;
    for (int i = 0; out.size() < n; ++i)
        out += "[Section " + std::to_string((i * seed) % 23) + "]\r\nKey=Value\r\n";
    out.resize(n);
    return {out.begin(), out.end()};
}

// Three files: one past the key's 1,024-byte runs, an empty one, a name
// whose length doesn't divide 1,024.
std::vector<test::LauncherFile> sample() {
    return {{"Made Up Setup.msi", text(5000, 3)}, {"empty.txt", {}}, {"Setup.ini", text(1500, 5)}};
}

void testRead(const std::filesystem::path &tmp) {
    const std::vector<uint8_t> exe = test::makeInstallShieldLauncher(sample());
    test::writeFile(tmp / "setup.exe", exe);
    // Obscured: the file's bytes aren't there as they are.
    const std::vector<uint8_t> plain = sample()[0].data;
    CHECK(std::search(exe.begin(), exe.end(), plain.begin(), plain.begin() + 40) == exe.end());

    InstallShieldLauncher launcher;
    CHECK(!readInstallShieldLauncher(tmp / "setup.exe", launcher));
    CHECK(launcher.files.size() == 3 && launcher.files[0].offset == 0x1000 + 0x2e + 0x138 &&
          launcher.files[2].name == "Setup.ini" && launcher.files[1].size == 0 && launcher.files[0].flags == 6);
    CHECK(launcher.find("setup.INI") == 2 && launcher.find("Setup") == -1);
    for (size_t i = 0; i < sample().size(); ++i) {
        std::vector<uint8_t> out;
        CHECK(!extractInstallShieldLauncherFile(launcher, i, out) && out == sample()[i].data);
    }
    std::vector<uint8_t> out;
    CHECK(extractInstallShieldLauncherFile(launcher, 3, out));
    // A program of another size: its files are found where its sections end.
    test::writeFile(tmp / "big.exe", test::makeInstallShieldLauncher(sample(), 0x3e000));
    CHECK(!readInstallShieldLauncher(tmp / "big.exe", launcher) && launcher.files[0].offset == 0x3e000 + 0x2e + 0x138);
    CHECK(!extractInstallShieldLauncherFile(launcher, 2, out) && out == sample()[2].data);
}

void testRefused(const std::filesystem::path &tmp) {
    InstallShieldLauncher launcher;
    // A kind of entry not read.
    std::vector<test::LauncherFile> files = sample();
    files[1].flags = 2;
    test::writeFile(tmp / "flags.exe", test::makeInstallShieldLauncher(files));
    std::vector<uint8_t> out;
    CHECK(!readInstallShieldLauncher(tmp / "flags.exe", launcher) &&
          extractInstallShieldLauncherFile(launcher, 1, out) && !extractInstallShieldLauncherFile(launcher, 2, out));
    // No files after the program; not a program; not there.
    const std::vector<uint8_t> good = test::makeInstallShieldLauncher(sample());
    test::writeFile(tmp / "bare.exe", std::vector<uint8_t>(good.begin(), good.begin() + 0x1000));
    CHECK(readInstallShieldLauncher(tmp / "bare.exe", launcher));
    std::vector<uint8_t> bad = good;
    bad[0x1000] = 'X';
    test::writeFile(tmp / "magic.exe", bad);
    CHECK(readInstallShieldLauncher(tmp / "magic.exe", launcher));
    bad = good;
    bad[0] = 'X';
    test::writeFile(tmp / "mz.exe", bad);
    CHECK(readInstallShieldLauncher(tmp / "mz.exe", launcher));
    CHECK(readInstallShieldLauncher(tmp / "none.exe", launcher));
    // Its list cut short, a file's bytes cut short, more files than there are.
    test::writeFile(tmp / "list.exe", std::vector<uint8_t>(good.begin(), good.begin() + 0x1000 + 0x2e + 0x100));
    CHECK(readInstallShieldLauncher(tmp / "list.exe", launcher));
    test::writeFile(tmp / "data.exe", std::vector<uint8_t>(good.begin(), good.end() - 1));
    CHECK(readInstallShieldLauncher(tmp / "data.exe", launcher));
    bad = good;
    bad[0x100e] = 9;
    test::writeFile(tmp / "count.exe", bad);
    CHECK(readInstallShieldLauncher(tmp / "count.exe", launcher));

    test::eachDamaged(good, 200, [&](const std::vector<uint8_t> &copy) {
        test::writeFile(tmp / "damaged.exe", copy);
        InstallShieldLauncher l;
        if (readInstallShieldLauncher(tmp / "damaged.exe", l))
            return;
        for (size_t i = 0; i < l.files.size(); ++i) {
            std::vector<uint8_t> o;
            static_cast<void>(extractInstallShieldLauncherFile(l, i, o));
        }
    });
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.installshield_launcher",
                                        {
                                            {"files read", testRead},
                                            {"damaged launchers refused", testRefused},
                                        });
