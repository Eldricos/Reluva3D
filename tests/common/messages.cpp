// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/message_queue.h"
#include "graphics/font.h"
#include "graphics/message_box.h"
#include "tests/support/test.h"

#include <string>
#include <thread>
#include <vector>

namespace {
using namespace reluva;

constexpr uint64_t kShown = MessageQueue::kShownMillis;

void testQueue() {
    MessageQueue queue;
    CHECK(!queue.current(0));
    queue.add({"First", "1"});
    queue.add({"Second", "2"});
    const auto first = queue.current(50000); // long after it was added
    CHECK(first && first->id && first->message.title == "First" && first->message.text == "1");
    CHECK(queue.current(50000 + kShown - 1)->id == first->id);
    const auto second = queue.current(50000 + kShown);
    CHECK(second && second->id != first->id && second->message.title == "Second");
    CHECK(queue.current(50000 + 2 * kShown - 1));
    CHECK(!queue.current(50000 + 2 * kShown));
    queue.add({"Third", ""});
    CHECK(queue.current(90000)->id != second->id);
    queue.clear();
    CHECK(!queue.current(90001));
    queue.add({"Fourth", ""});
    CHECK(queue.current(90000 + kShown)->message.title == "Fourth"); // a time of its own, not the dropped one's
}

void testThreads() {
    MessageQueue queue;
    constexpr int kEach = 200;
    std::vector<std::thread> threads;
    for (int i = 0; i < 4; ++i)
        threads.emplace_back([&] {
            for (int n = 0; n < kEach; ++n)
                queue.add({"t", ""});
        });
    uint64_t now = 0;
    int shown = 0;
    while (queue.current(now) && shown < 100) // while the others add
        ++shown, now += kShown;
    for (auto &thread : threads)
        thread.join();
    while (queue.current(now))
        ++shown, now += kShown;
    CHECK(shown == 4 * kEach);
}

void testWrap() {
    const int width = font::measureProportionalText("one two");
    CHECK((wrapMessage("one two three", width) == std::vector<std::string>{"one two", "three"}));
    CHECK((wrapMessage("one\n\ntwo", width) == std::vector<std::string>{"one", "", "two"}));
    CHECK((wrapMessage("a extraordinarily b", width) == std::vector<std::string>{"a", "extraordinarily", "b"}));
    CHECK(wrapMessage("", width).empty());
}

void testBox() {
    const std::string text = "A description that is long enough to need several lines of the box it is drawn in";
    for (const auto &[w, h] :
         std::vector<std::pair<int, int>>{{320, 200}, {640, 480}, {3840, 2160}, {40, 400}, {1, 1}}) {
        const Surface box = drawMessageBox("Achievement Unlocked", text, w, h);
        CHECK(box.format == PixelFormat::kRGBA32 && box.w > 0 && box.h > 0);
        CHECK(box.w <= w || w < 40);
    }
    // Twice the picture, twice the text.
    const Surface small = drawMessageBox("Title", "Text", 640, 360);
    const Surface large = drawMessageBox("Title", "Text", 1280, 720);
    CHECK(large.w == 2 * small.w && large.h == 2 * small.h);
    int drawn = 0;
    for (int x = 0; x < small.w; ++x)
        drawn += small.row(small.h / 3)[x * 4] == 255;
    CHECK(drawn > 2); // more than the box's two sides
}

const test::Suite kSuite("common.unit.messages", {{"the queue", [](const std::filesystem::path &) { testQueue(); }},
                                                  {"threads", [](const std::filesystem::path &) { testThreads(); }},
                                                  {"wrapping", [](const std::filesystem::path &) { testWrap(); }},
                                                  {"the box", [](const std::filesystem::path &) { testBox(); }}});
} // namespace
