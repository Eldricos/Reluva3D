// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>
#include <cstdint>

namespace reluva::discord {

/** Whether a registered and supported activity transport is available. */
bool available();
/** Build-time application ID, empty in unregistered builds. */
const char *applicationId();
/** Decode and validate an eight-byte IPC header; leave outputs unchanged on failure. */
bool decodeHeader(const std::string &header, uint32_t &opcode, uint32_t &length);
/** Read a READY or ERROR event from the top-level IPC envelope. */
std::string eventField(const std::string &body);
/** Encode a bounded Discord IPC frame with a little-endian header. */
std::string encodeFrame(uint32_t opcode, const std::string &payload);
/** Validate a READY dispatch envelope. */
bool readyReply(const std::string &body);
/** Outcome of matching a Discord response to a request. */
enum class Reply { kUnrelated, kAccepted, kRejected };
/** Match only replies with the requested nonce. */
Reply activityReply(const std::string &body, const std::string &nonce);
/** Latest activity worker state, safe to query on the launcher thread. */
enum class Status { kIdle, kConnecting, kUnavailable, kAwaitingActivity, kActive, kRejected, kEnded, kClearUnconfirmed };
/** Read the latest activity state. */
Status status();
/** Human-readable activity state. */
const char *statusText();
/** Construct an activity or clear request; zero start time omits elapsed time. */
std::string activityPayload(uint32_t pid, const std::string &game, int64_t started, bool clear,
                            const std::string &nonce = {});
/** Start an opted-in game activity on a background worker. */
void begin(const std::string &game, bool elapsedTime);
/** Clear the current game activity. */
void end();

} // namespace reluva::discord
