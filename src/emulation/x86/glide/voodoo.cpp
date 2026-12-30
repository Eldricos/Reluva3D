// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/glide/voodoo.h"

#include "emulation/x86/directx/directx.h"
#include "emulation/x86/win32.h"
#include "graphics/glide/gpu_renderer.h"
#include "common/settings.h"

#include <array>
#include <fstream>
#include <iterator>
#include <utility>

namespace reluva::glide {

Voodoo::Voodoo(x86::Win32Process &process, x86::DirectX &directX, const Board &board, Drawing drawing)
    : _process(process), _directX(directX), _glide21(process.cpu(), process.memory(), board),
      _glide2(process.cpu(), process.memory(), board), _glide3(process.cpu(), process.memory(), board) {
    for (GlideDll *library : libraries()) {
        setUp(*library);
        // Said in the program's output, as DirectX says where it draws.
        drawAs(
            library->core().pipeline(), drawing,
            [this](const std::string &drawnBy) {
                if (_process.output)
                    _process.output("Reluva: Glide drawn by " + drawnBy + "\n");
            },
            [this](const FrameComparison &f) {
                if (onComparison)
                    onComparison(f);
            });
    }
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

std::string playerOptions(const std::map<std::string, std::string> &settings) {
    // As boardOptions names them, each set one in turn.
    static constexpr std::array<std::pair<const char *, const char *>, 8> kOptions = {{
        {settings::kGlideVideoFilter, "filter"},
        {settings::kGlideTextureFilter, "texfilter"},
        {settings::kGlideLodBias, "lodbias"},
        {settings::kGlideDither, "dither"},
        {settings::kGlideGamma, "gamma"},
        {settings::kGlideResolution, "scale"},
        {settings::kGlideSupersampling, "samples"},
        {settings::kGlideRotatedGrid, "rotated"},
    }};
    std::string options;
    for (const auto &[key, option] : kOptions) {
        const auto it = settings.find(key);
        if (it == settings.end() || it->second.empty())
            continue;
        options += (options.empty() ? "" : ",") + std::string(option) + "=" + it->second;
    }
    return options;
}

} // namespace reluva::glide
