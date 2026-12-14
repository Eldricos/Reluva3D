// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>
#include <string_view>

namespace reluva::labels {

/**
 * `label` as the launcher writes its labels: every word capitalised but
 * the small ones ("and", "of", "to"...), which stay lowercase unless they
 * come first or last, or start a phrase after a colon or bracket. Words
 * that start with a digit or hold other marks (file names, "%d") are left
 * as they are, as are names written in lowercase (ctest).
 * tools/check-labels.py applies the same rule to the
 * launcher's own source; keep the two alike.
 */
std::string titleCase(std::string_view label);

} // namespace reluva::labels
