// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Chess's unit tests: the player's input held back until the program
// has looked at what came before it.

#include "engines/legochess/host/input_queue.h"

#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <vector>

using namespace reluva;
using namespace reluva::legochess;

namespace {

Event mouse(EventType type, int x, int y) {
    Event ev;
    ev.type = type;
    ev.button = MouseButton::kLeft;
    ev.mouseX = x;
    ev.mouseY = y;
    return ev;
}

Event keyEvent(EventType type, uint32_t key, bool repeat = false) {
    Event ev;
    ev.type = type;
    ev.key = key;
    ev.repeat = repeat;
    return ev;
}

// What the program is given once it has looked `looks` times without a frame.
std::vector<Event> afterLooks(InputQueue &queue, int looks, uint32_t ms) {
    std::vector<Event> out;
    for (int i = 0; i < looks && out.empty(); ++i)
        out = queue.takeWhenIdle(ms);
    return out;
}

// A click and a move given together take a frame each.
void testClick() {
    InputQueue queue;
    queue.push(mouse(EventType::kMouseMove, 1, 1));
    queue.push(mouse(EventType::kMouseDown, 1, 1));
    queue.push(mouse(EventType::kMouseUp, 1, 1));
    queue.push(mouse(EventType::kMouseMove, 9, 9));
    const std::vector<Event> press = queue.takeAtFrame(0);
    CHECK(press.size() == 2 && press[1].type == EventType::kMouseDown);
    const std::vector<Event> release = queue.takeAtFrame(1);
    CHECK(release.size() == 1 && release[0].type == EventType::kMouseUp);
    const std::vector<Event> move = queue.takeAtFrame(2);
    CHECK(move.size() == 1 && move[0].mouseX == 9);
    CHECK(queue.takeAtFrame(3).empty());
}

void testKeys() {
    InputQueue queue;
    queue.push(keyEvent(EventType::kKeyDown, 'a'));
    queue.push(keyEvent(EventType::kKeyDown, 'a', true));
    queue.push(keyEvent(EventType::kKeyDown, 'b'));
    queue.push(keyEvent(EventType::kKeyUp, 'a'));
    CHECK(queue.takeAtFrame(0).size() == 3);
    const std::vector<Event> release = queue.takeAtFrame(1);
    CHECK(release.size() == 1 && release[0].type == EventType::kKeyUp);
}

// The program waiting for a button to be let go shows no frames; a slow
// frame, in the middle of which it looks a few times, isn't that.
void testWaiting() {
    InputQueue queue;
    queue.push(mouse(EventType::kMouseDown, 1, 1));
    queue.push(mouse(EventType::kMouseUp, 1, 1));
    CHECK(queue.takeAtFrame(1000).size() == 1);
    CHECK(afterLooks(queue, 12, 1000 + 4 * InputQueue::kWaitMs).empty());
    CHECK(afterLooks(queue, 10 * InputQueue::kWaitLooks, 1000 + InputQueue::kWaitMs - 1).empty());
    const std::vector<Event> release = queue.takeWhenIdle(1000 + InputQueue::kWaitMs);
    CHECK(release.size() == 1 && release[0].type == EventType::kMouseUp);
}

// Let go of what's held once the queued events are given, not of the rest.
void testReleaseAll() {
    InputQueue queue;
    queue.push(keyEvent(EventType::kKeyDown, 'a'));
    queue.push(keyEvent(EventType::kKeyDown, 'b'));
    queue.takeAtFrame(0);
    queue.push(keyEvent(EventType::kKeyUp, 'a'));
    queue.push(mouse(EventType::kMouseDown, 5, 6));
    queue.releaseAll();
    CHECK(queue.takeAtFrame(1).size() == 2);
    const std::vector<Event> up = queue.takeAtFrame(2);
    CHECK(up.size() == 1 && up[0].type == EventType::kMouseUp && up[0].mouseX == 5 && up[0].mouseY == 6);
    const std::vector<Event> last = queue.takeAtFrame(3);
    CHECK(last.size() == 1 && last[0].type == EventType::kKeyUp && last[0].key == 'b');
    CHECK(queue.takeAtFrame(4).empty());
}

} // namespace

static const reluva::test::Suite kSuite("legochess.unit.input_queue",
                                        {
                                            {"click", [](const std::filesystem::path &) { testClick(); }},
                                            {"keys", [](const std::filesystem::path &) { testKeys(); }},
                                            {"waiting", [](const std::filesystem::path &) { testWaiting(); }},
                                            {"release all", [](const std::filesystem::path &) { testReleaseAll(); }},
                                        });
