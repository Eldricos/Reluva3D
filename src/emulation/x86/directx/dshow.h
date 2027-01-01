// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reluva::audio {
class Mixer;
} // namespace reluva::audio

namespace reluva::x86 {

class SoundLines;
class Win32Process;

/**
 * DirectShow's filter graph, by which a program plays a film or a sound
 * file: the FilterGraph class through CoCreateInstance, and quartz.dll,
 * written from Microsoft's documentation and SDK headers
 * (docs/common/x86/directshow.md). The files are read by Reluva's own
 * decoders; there are no filters to build a graph of.
 */
class DirectShow {
public:
    /**
     * Stands in for the class in `process`, wrapping its createComObject:
     * others still go to the one set before. It has to outlive the
     * program's use of them. The sound goes to `mixer`, at the volume of
     * `lines`'s wave line (or its own without).
     */
    DirectShow(Win32Process &process, audio::Mixer &mixer, std::shared_ptr<SoundLines> lines = nullptr);
    ~DirectShow();

    /**
     * Has `fileRead` called with each file a program plays, by the name it
     * gave, before it's known what it is: for a host to put right one its
     * game keeps in another form.
     */
    void onFileRead(std::function<void(const std::string &name, std::vector<uint8_t> &file)> fileRead);

    struct State;

private:
    std::shared_ptr<State> _s;
};

} // namespace reluva::x86
