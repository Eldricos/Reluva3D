// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>

/** How bindings are shown to people: the launcher's Game Controls and the engines' own pages and prompts. */
namespace reluva::input {

/**
 * A binding as people are shown it ("Right Trigger", "Player 2 Left
 * Stick Up", "Ctrl+A"); a token it doesn't know is shown as it is.
 * @param driving name the axes a driving game uses by what they drive
 */
std::string bindingName(const std::string &token, bool driving);

/** A standard pad button's token after `pad:` ("GamepadFaceDown"), and its name; by GamepadButton, 0 to kPadButtons - 1. */
///@{
const char *padToken(int button);
const char *padButtonName(int button);
///@}

} // namespace reluva::input
