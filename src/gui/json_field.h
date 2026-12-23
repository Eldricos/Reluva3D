// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>
#include <string_view>

namespace reluva::json {

/** What a field found by topLevelField held. */
enum class FieldKind { kString, kNull, kOther };

/**
 * Reads one field of a JSON object: what the update check and Discord's
 * replies need, without a JSON library.
 * @param body One object, whole and valid, and nothing after it.
 * @param value The field's text when it's a string, with any escape
 *        beyond ASCII read as '?'; empty otherwise.
 * @param kind What the field held, if wanted.
 * @return False when `body` isn't such an object, nests deeper than 32,
 *         or names `field` other than once at its top level.
 */
bool topLevelField(std::string_view body, std::string_view field, std::string &value, FieldKind *kind = nullptr);

} // namespace reluva::json
