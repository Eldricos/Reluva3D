// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once
#include "engines/boggle/classic/options.h"
#include "engines/boggle/resources.h"
namespace reluva::boggle {
// A bounded external board description: one English letter or Qu per cube.
// Unknown physical die sides and orientations are deliberately not inferred.
Error readClassicReferenceBoard(std::string_view text,size_t side,Board& out);
// Static, zero-score, round-start artwork layer at 800x600; no OS/audio/save I/O.
// Requires an observed board, upright letters, installed artwork and explicit style.
Error renderClassicReferenceFrame(const Resources& resources,const std::filesystem::path& root,
                                 const Board& board,const ClassicOptions& options,image::Image& out);
}
