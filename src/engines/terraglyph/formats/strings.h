// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <map>
#include <string>

namespace reluva::terraglyph {

/**
 * A language file, `SCOOBY.ENG` and the like: numbered messages, as the
 * file's own comments describe them (docs/engines/terraglyph/formats/strings.md).
 * `^` starts a comment to the line's end; `[n]` starts message n; a
 * message's lines, and the message, are trimmed.
 * @return Each message by its number; lines joined by "\n".
 */
std::map<int, std::string> parseLanguageFile(const std::string &text);

} // namespace reluva::terraglyph
