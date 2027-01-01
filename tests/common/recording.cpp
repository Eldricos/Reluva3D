// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recordings of a game's picture and sound: the JPEG encoder read back by
// stb_image's decoder, AVI files read back by Reluva's own AVI reader,
// and the recorder's timing, files and sound as a system hands it frames.
//
//   reluva-tests common.unit.recording

#include "common/settings.h"
#include "common/shortcuts.h"
#include "common/stream.h"
#include "image/image.h"
#include "tests/support/test.h"
#include "video/avi.h"
#include "video/avi_writer.h"
#include "video/recorder.h"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>

using namespace reluva;
namespace fs = std::filesystem;

namespace {

image::Image gradient(int w, int h, int shift = 0) {
    image::Image img;
    img.w = w;
    img.h = h;
    img.rgba.resize(size_t(w) * size_t(h) * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            uint8_t *p = img.pixel(x, y);
            p[0] = uint8_t(x * 255 / std::max(1, w - 1));
            p[1] = uint8_t(y * 255 / std::max(1, h - 1));
            p[2] = uint8_t(128 + shift);
            p[3] = 255;
        }
    return img;
}

// The mean difference per channel, RGB.
double difference(const image::Image &a, const image::Image &b) {
    double sum = 0;
    for (int y = 0; y < a.h; ++y)
        for (int x = 0; x < a.w; ++x)
            for (int c = 0; c < 3; ++c)
                sum += std::abs(int(a.pixel(x, y)[c]) - int(b.pixel(x, y)[c]));
    return sum / (double(a.w) * a.h * 3);
}

std::vector<uint8_t> readAll(const fs::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

bool load(avi::Decoder &decoder, const fs::path &file) {
    return decoder.load(std::make_unique<MemoryReadStream>(readAll(file)));
}

// A picture of a size that isn't a whole number of blocks, near what it
// was, and nearer at a finer quality.
void testJpeg() {
    const image::Image picture = gradient(37, 23);
    image::Image fine;
    image::Image coarse;
    CHECK(!image::decode(image::encodeJpeg(picture, 95), fine) && fine.w == 37 && fine.h == 23);
    CHECK(!image::decode(image::encodeJpeg(picture, 10), coarse) && coarse.w == 37);
    CHECK(difference(picture, fine) < 3);
    CHECK(difference(picture, coarse) < 12 && difference(picture, coarse) > difference(picture, fine));
    CHECK(image::encodeJpeg(picture, 10).size() < image::encodeJpeg(picture, 95).size());
    // A flat colour with 0xff bytes in its data, which are stuffed.
    image::Image white = gradient(16, 16);
    for (size_t i = 0; i < white.rgba.size(); ++i)
        white.rgba[i] = 255;
    image::Image back;
    CHECK(!image::decode(image::encodeJpeg(white, 100), back) && difference(white, back) < 1);
    CHECK(image::encodeJpeg(image::Image{}).empty());
}

// Both codecs' files, as Reluva's AVI reader reads them: the size, rate,
// frames, a repeated frame's empty chunk, and the sound.
void testWriter(const fs::path &tmp) {
    const fs::path file = tmp / "dib.avi";
    avi::Writer writer;
    avi::Writer::Format format;
    format.width = 5; // a row that needs padding to 4 bytes
    format.height = 3;
    format.fps = 25;
    format.codec = avi::Writer::Codec::kUncompressed;
    format.audioRate = 22050;
    format.audioChannels = 2;
    CHECK(!writer.open(file, format));
    const image::Image first = gradient(5, 3);
    CHECK(!writer.video(avi::Writer::frameData(first, format.codec)));
    const std::vector<int16_t> sound{100, -100, 200, -200, 300, -300};
    CHECK(!writer.audio(sound.data(), 3));
    CHECK(!writer.video({}));
    CHECK(!writer.video(avi::Writer::frameData(gradient(5, 3, 50), format.codec)));
    CHECK(!writer.close());
    avi::Decoder decoder;
    CHECK(load(decoder, file));
    CHECK(decoder.width() == 5 && decoder.height() == 3 && decoder.frameCount() == 3);
    CHECK(decoder.frameMicros() == 40000);
    CHECK(decoder.audioRate() == 22050 && decoder.audioChannels() == 2 && decoder.audioBits() == 16);
    CHECK(decoder.audio().size() == 12 && decoder.audio()[0] == 100 && decoder.audio()[2] == 0x9c);
    std::vector<uint8_t> bytes;
    CHECK(decoder.readFrame(0, bytes) && bytes.size() == 16 * 3);
    CHECK(bytes == avi::Writer::frameData(first, format.codec));
    CHECK(decoder.readFrame(1, bytes) && bytes.empty());
    if (decoder.canDecode()) {
        CHECK(decoder.decodeNextFrame());
        const Surface &s = decoder.surface();
        CHECK(s.w == 5 && s.row(0)[0] == first.pixel(0, 0)[0] && s.row(0)[1] == first.pixel(0, 0)[1] &&
              s.row(2)[4 * 4 + 2] == first.pixel(4, 2)[2] && s.row(2)[4 * 4] == first.pixel(4, 2)[0]);
    }

    const fs::path mjpeg = tmp / "mjpeg.avi";
    format.codec = avi::Writer::Codec::kMjpeg;
    format.width = 40;
    format.height = 30;
    format.audioChannels = 0;
    CHECK(!writer.open(mjpeg, format));
    const image::Image picture = gradient(40, 30);
    CHECK(!writer.video(avi::Writer::frameData(picture, format.codec)));
    CHECK(!writer.close());
    CHECK(load(decoder, mjpeg));
    CHECK(decoder.videoCodec() == avi::fourcc("MJPG") && decoder.frameCount() == 1 && !decoder.hasAudio());
    image::Image back;
    CHECK(decoder.readFrame(0, bytes) && !image::decode(bytes, back) && difference(picture, back) < 4);
}

avi::Recorder::Options options(const fs::path &dir) {
    avi::Recorder::Options o;
    o.directory = dir;
    o.stem = "take";
    o.fps = 10;
    o.audioRate = 1000;
    o.audioChannels = 2;
    o.codec = avi::Writer::Codec::kUncompressed;
    return o;
}

// Frames by their time: repeats in the gaps, one picture a frame's time,
// a new file at a new size; sound from before the first picture, mono
// heard in both, and silence where there was none.
void testRecorder(const fs::path &tmp) {
    const fs::path dir = tmp / "recordings";
    avi::Recorder recorder;
    CHECK(!recorder.start(options(dir)) && recorder.recording());
    const std::vector<int16_t> mono(50, 7);
    recorder.sound(mono.data(), 50, 1); // before the first picture
    CHECK(recorder.wants(0));
    recorder.frame(gradient(8, 4), 0);
    CHECK(!recorder.wants(50000)); // the same frame's time
    recorder.frame(gradient(8, 4), 50000);
    recorder.frame(gradient(8, 4, 20), 350000); // frame 3: 1 and 2 repeat the first
    recorder.frame(gradient(6, 4), 1400000);    // frame 14, a new size: the next file
    const avi::Recorder::Result result = recorder.stop();
    CHECK(!recorder.recording());
    CHECK(result.error.empty() && result.files.size() == 2 && result.dropped == 0);
    CHECK(result.frames == 5);
    CHECK(result.files.size() == 2 && result.files[0] == dir / "take.avi" && result.files[1] == dir / "take-2.avi");
    CHECK(!fs::exists(dir / "take.avi.part"));
    avi::Decoder first;
    CHECK(load(first, dir / "take.avi"));
    CHECK(first.width() == 8 && first.frameCount() == 4 && first.audioChannels() == 2);
    // 50 sound frames, then silence to frame 3's time, 0.3 s, less the
    // quarter second it may lag: none added.
    CHECK(first.audio().size() == 50 * 4 && first.audio()[0] == 7 && first.audio()[2] == 7);
    std::vector<uint8_t> bytes;
    CHECK(first.readFrame(1, bytes) && bytes.empty() && first.readFrame(3, bytes) && !bytes.empty());
    avi::Decoder second;
    CHECK(load(second, dir / "take-2.avi"));
    CHECK(second.width() == 6 && second.frameCount() == 1);
    // The sound's made up to frame 14's time, 1.4 s: 1400 frames in all.
    CHECK(second.audio().size() == (1400 - 50) * 4);

    // Nothing shown, nothing made.
    avi::Recorder empty;
    auto o = options(dir);
    o.stem = "empty";
    CHECK(!empty.start(o));
    const avi::Recorder::Result none = empty.stop();
    CHECK(none.files.empty() && none.error.empty() && !fs::exists(dir / "empty.avi"));

    // More pictures waiting than it keeps: the rest left out and counted.
    avi::Recorder busy;
    o.stem = "busy";
    o.queuedFrames = 0;
    CHECK(!busy.start(o));
    busy.frame(gradient(8, 4), 0);
    busy.frame(gradient(8, 4), 10000); // the same frame's time: not another
    busy.frame(gradient(8, 4), 100000);
    CHECK(busy.stop().dropped == 2);
}

// The settings and the shortcut, unbound until the player binds it.
void testSettings() {
    CHECK(!settings::display({}).recordUncompressed && settings::display({}).recordingFps == 30);
    CHECK(settings::display({{settings::kRecordingFormat, "uncompressed"}}).recordUncompressed);
    CHECK(settings::display({{settings::kRecordingFps, "60"}}).recordingFps == 60);
    CHECK(settings::display({{settings::kRecordingFps, "45"}}).recordingFps == 30);
    CHECK(shortcuts::Table::fromSettings({}).chord(shortcuts::Action::kRecord).empty());
    CHECK(shortcuts::Table::fromSettings({{settings::kShortcutRecord, "Ctrl+F8"}}).chord(shortcuts::Action::kRecord) ==
          shortcuts::parse("Ctrl+F8"));
}

const test::Suite kSuite("common.unit.recording", {
                                                      {"jpeg", [](const fs::path &) { testJpeg(); }},
                                                      {"writer", [](const fs::path &tmp) { testWriter(tmp); }},
                                                      {"recorder", [](const fs::path &tmp) { testRecorder(tmp); }},
                                                      {"settings", [](const fs::path &) { testSettings(); }},
                                                  });

} // namespace
