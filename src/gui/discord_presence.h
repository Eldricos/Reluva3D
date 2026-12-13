// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>
#include <cstdint>
#include <atomic>
#include <chrono>

namespace reluva::discord {

/** Whether a registered and supported activity transport is available. */
bool available();
/** Build-time application ID, empty in unregistered builds. */
const char *applicationId();
/** Why there's no presence, for the player; empty when available(). */
const char *missing();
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
enum class Status {
    kIdle,
    kConnecting,
    kUnavailable,
    kAwaitingActivity,
    kActive,
    kRejected,
    kEnded,
    kClearUnconfirmed
};
/** Injectable IPC channel for a single connected session. */
class SessionTransport {
public:
    /** What readable() found: nothing yet, a frame to read, or the channel gone. */
    enum class Readiness { kIdle, kReady, kClosed };
    virtual ~SessionTransport() = default;
    /** Send one complete frame. */
    virtual bool sendFrame(uint32_t opcode, const std::string &payload) = 0;
    /** Poll for input, distinguishing idle from closed. */
    virtual Readiness readable() = 0;
    /** Receive one complete frame within bounded transport time. */
    virtual bool receiveFrame(uint32_t &opcode, std::string &payload, std::chrono::milliseconds timeout) = 0;
};
/** Run a connected IPC session, including handshake, activity and clearing.
 * Return the final outcome; the caller owns connection setup and retry.
 */
Status exchange(SessionTransport &channel, const std::string &appId, uint32_t pid, const std::string &game,
                int64_t started, const std::atomic<bool> &stop, std::atomic<Status> &state);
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
