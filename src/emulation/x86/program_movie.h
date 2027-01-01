// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/sound.h"
#include "common/types.h"

#include <memory>

namespace reluva::x86 {

/** A movie of the program's, whatever its file: its pictures, by number, and its sound. */
class ProgramMovie {
public:
    virtual ~ProgramMovie() = default;

    /** Its size, frames, and milliseconds a frame. */
    ///@{
    virtual int width() const = 0;
    virtual int height() const = 0;
    virtual int frames() const = 0;
    virtual double frameMs() const = 0;
    ///@}
    /** Its soundtrack; null when it has none. */
    virtual std::shared_ptr<const audio::Sound> sound() const = 0;

    /** Makes a frame (the nearest there is) the one drawn; whether that changed it. */
    virtual bool show(int frame) = 0;
    /** The frame shown; -1 before the first. */
    virtual int shown() const = 0;
    /** The frame shown, as RGBA. */
    virtual const Surface &picture() const = 0;
};

} // namespace reluva::x86
