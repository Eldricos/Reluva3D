// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/nfs/progress.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::nfs::nfs2se {

/** Whether a program, by its file name, is one of NFS II SE's: nfs2sen.exe or nfs2sea.exe. */
bool isProgram(const std::string &program);

/** The player's progress in the retail nfs2sen.exe, or nfs2sea.exe, the 3dfx one. */
class Progress : public nfs::Progress {
public:
    /** @param cpu Must outlive this. */
    Progress(const x86::Cpu &cpu, const std::string &program);

    /** Every fact's name. */
    static const std::vector<std::string> &facts();
    const std::vector<std::string> &names() const override { return facts(); }
    std::optional<int64_t> fact(const std::string &name) const override;

    void stepped() override;
    void raceOver() override { _racing = false; }
    void cupWon(Cup cup, int cars) override;
    bool cheating() const override;

private:
    std::optional<int64_t> raceFact(const std::string &name) const;
    // What nfs2sen.exe has at an address.
    uint32_t read(uint32_t address) const { return _cpu.read32(address + _shift); }
    // The player's car, or 0.
    uint32_t car() const;

    const x86::Cpu &_cpu;
    // How much later than nfs2sen.exe's this program's data is.
    uint32_t _shift = 0;
    bool _racing = false;
    // What the last race won, until the next.
    int _tournamentCars = 0;
    bool _knockoutWon = false;
};

} // namespace reluva::nfs::nfs2se
