// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <memory>

namespace reluva::x86 {

class Win32Process;

/**
 * DirectX's reader of model files (.x), d3dxof.dll: a file's objects, one
 * at a time, each laid out as the structure its template says. See
 * docs/common/x86/dxfile.md.
 */
class DirectXFiles {
public:
    /** Provides it to `process`; has to outlive the program's use of it. */
    explicit DirectXFiles(Win32Process &process);
    ~DirectXFiles();

    struct State;

private:
    std::shared_ptr<State> _s;
};

} // namespace reluva::x86
