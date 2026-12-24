// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/nfs/progress.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::nfs::nfs3 {

/** The player's progress in the retail nfs3.exe. */
class Progress : public nfs::Progress {
public:
    /** @param cpu Must outlive this. */
    explicit Progress(const x86::Cpu &cpu) : _cpu(cpu) {}

    /** Every fact's name. */
    static const std::vector<std::string> &facts();
    const std::vector<std::string> &names() const override { return facts(); }
    std::optional<int64_t> fact(const std::string &name) const override;

    void stepped() override;
    void raceOver() override { _racing = false; }
    void cupWon(Cup cup, int cars = 0) override;
    bool cheating() const override;

private:
    std::optional<int64_t> raceFact(const std::string &name) const;
    // The player's car, or 0.
    uint32_t car() const;

    const x86::Cpu &_cpu;
    bool _racing = false;
    // By Cup: 0, or the level it was won at since the last race, 1 or 2.
    int _cups[2] = {};
};

} // namespace reluva::nfs::nfs3
