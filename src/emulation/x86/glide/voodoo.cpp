// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/glide/voodoo.h"

#include "emulation/x86/directx/directx.h"
#include "emulation/x86/win32.h"

#include <fstream>
#include <iterator>

namespace reluva::glide {

Voodoo::Voodoo(x86::Win32Process &process, x86::DirectX &directX, const Board &board)
    : _process(process), _directX(directX), _glide21(process.cpu(), process.memory(), board),
      _glide2(process.cpu(), process.memory(), board), _glide3(process.cpu(), process.memory(), board) {
    for (GlideDll *library : libraries())
        setUp(*library);
}

void Voodoo::setUp(GlideDll &library) {
    library.provideTo(_process);
    library.readFile = [this](const std::string &path, std::vector<uint8_t> &bytes) {
        std::ifstream in(_process.hostPath(path, false), std::ios::binary);
        if (!in)
            return false;
        bytes.assign(std::istreambuf_iterator<char>(in), {});
        return true;
    };
    Glide2 &core = library.core();
    core.log = [this](const std::string &line) {
        if (_process.output)
            _process.output(line + "\n");
    };
    core.windowSize = [this](uint32_t window, int &width, int &height) {
        const auto area = _process.clientArea(window);
        if (!area)
            return false;
        width = (*area)[2];
        height = (*area)[3];
        return true;
    };
    core.onSwap = [this, &library] { show(library); };
    library.onFrontChanged = [this, &library] { show(library); };
}

void Voodoo::show(GlideDll &library) {
    Glide2 &core = library.core();
    if (!core.active())
        return; // the monitor has the other card's picture
    core.pipeline().present(_picture);
    _pixels.resize(size_t(_picture.w) * size_t(_picture.h));
    for (int y = 0; y < _picture.h; ++y) {
        const uint8_t *from = _picture.row(y);
        for (int x = 0; x < _picture.w; ++x, from += 4)
            _pixels[size_t(y) * size_t(_picture.w) + size_t(x)] =
                uint32_t(from[0]) << 16 | uint32_t(from[1]) << 8 | from[2];
    }
    if (core.pipeline().windowed())
        _process.drawIntoWindow(core.window(), 0, 0, _picture.w, _picture.h, _pixels.data());
    else
        _directX.showScreen(_pixels.data(), _picture.w, _picture.h);
}

} // namespace reluva::glide
