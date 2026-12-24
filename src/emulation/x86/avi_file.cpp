// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The structures, numbers and interfaces are vfw.h's (Windows SDK); what
// each function does is from Microsoft's documentation.

#include "emulation/x86/avi_file.h"

#include "emulation/x86/avi_movie.h"
#include "emulation/x86/avi_streams.h"
#include "emulation/x86/com.h"
#include "emulation/x86/com_values.h"
#include "emulation/x86/dib.h"
#include "emulation/x86/win32.h"
#include "video/avi.h"
#include "video/frame_decoder.h"

#include <algorithm>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

using avi::fourcc;
using Bytes = std::vector<uint8_t>;

constexpr const char *kDll = "AVIFIL32.dll";

// AVIERR_*
constexpr uint32_t kUnsupported = 0x80044065u;
constexpr uint32_t kBadFormat = 0x80044066u;
constexpr uint32_t kFileOpen = 0x8004406fu;
constexpr uint32_t kReadOnly = 0x80044072u;
constexpr uint32_t kNoData = 0x80044073u;
constexpr uint32_t kBufferTooSmall = 0x80044074u;

constexpr uint32_t kCanRead = 1;         // AVIFILECAPS_CANREAD
constexpr uint32_t kOpenWrite = 1;       // OF_WRITE
constexpr uint32_t kOpenCreate = 0x1000; // OF_CREATE
constexpr uint32_t kBestDisplay = 1;     // AVIGETFRAMEF_BESTDISPLAYFMT

// FIND_*
constexpr uint32_t kFindNext = 0x1;
constexpr uint32_t kFindPrevious = 0x4;
constexpr uint32_t kFindFromStart = 0x8;
constexpr uint32_t kFindKey = 0x10;
constexpr uint32_t kFindAny = 0x20;
constexpr uint32_t kFindFormat = 0x40;
constexpr uint32_t kFindReturns = 0xf000; // what else than the position is asked for

struct Structure {
    Bytes bytes;
    bool wide;

    void put32(uint32_t v) {
        for (int i = 0; i < 4; ++i)
            bytes.push_back(uint8_t(v >> (8 * i)));
    }
    void putText(const std::string &text) { // 64 characters, the last one zero
        for (size_t i = 0; i < 64; ++i) {
            bytes.push_back(uint8_t(i < text.size() && i < 63 ? text[i] : 0));
            if (wide)
                bytes.push_back(0);
        }
    }
    uint32_t write(Cpu &c, uint32_t at, uint32_t size) const {
        const uint32_t n = std::min(size, uint32_t(bytes.size()));
        if (!at || !c.valid(at, n))
            return kEPointer;
        std::copy_n(bytes.begin(), n, c.memory().data() + at);
        return kSOk;
    }
};

// Bytes to a buffer whose size is at `sizeAt`, where how many there are is written.
uint32_t giveBytes(Cpu &c, const Bytes &data, uint32_t at, uint32_t sizeAt) {
    if (!sizeAt || !c.valid(sizeAt, 4))
        return kEPointer;
    const uint32_t room = c.read32(sizeAt);
    c.write32(sizeAt, uint32_t(data.size()));
    if (!at)
        return kSOk;
    const uint32_t n = std::min(room, uint32_t(data.size()));
    if (!c.valid(at, n))
        return kEPointer;
    std::copy_n(data.begin(), n, c.memory().data() + at);
    return n < data.size() ? kBufferTooSmall : kSOk;
}

uint32_t giveChunk(Cpu &c, const std::map<uint32_t, Bytes> &chunks) { // (code, buffer, its size)
    const auto it = chunks.find(c.arg(1));
    return it == chunks.end() ? kNoData : giveBytes(c, it->second, c.arg(2), c.arg(3));
}

} // namespace

struct AviFile::State {
    Win32Process &process;
    ComHost host;

    ComInterface file{"IAVIFile",
                      "{00020020-0000-0000-c000-000000000046}",
                      {{"QueryInterface", 2},
                       {"AddRef", 0},
                       {"Release", 0},
                       {"Info", 2},
                       {"GetStream", 3},
                       {"CreateStream", 2},
                       {"WriteData", 3},
                       {"ReadData", 3},
                       {"EndRecord", 0},
                       {"DeleteStream", 2}}};
    ComInterface stream{"IAVIStream",
                        "{00020021-0000-0000-c000-000000000046}",
                        {{"QueryInterface", 2},
                         {"AddRef", 0},
                         {"Release", 0},
                         {"Create", 2},
                         {"Info", 2},
                         {"FindSample", 2},
                         {"ReadFormat", 3},
                         {"SetFormat", 3},
                         {"Read", 6},
                         {"Write", 7},
                         {"Delete", 2},
                         {"ReadData", 3},
                         {"WriteData", 3},
                         {"SetInfo", 2}}};
    ComInterface streaming{"IAVIStreaming",
                           "{00020022-0000-0000-c000-000000000046}",
                           {{"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}, {"Begin", 3}, {"End", 0}}};
    ComInterface getFrame{"IGetFrame",
                          "{00020023-0000-0000-c000-000000000046}",
                          {{"QueryInterface", 2},
                           {"AddRef", 0},
                           {"Release", 0},
                           {"GetFrame", 1},
                           {"Begin", 3},
                           {"End", 0},
                           {"SetFormat", 6}}};

    explicit State(Win32Process &p) : process(p), host(p) {
        for (ComInterface *each : {&file, &stream, &streaming, &getFrame})
            host.define(*each);
    }

    struct StreamObject : ComObject {
        State &s;
        std::shared_ptr<const AviStream> data;
        StreamObject(State &state, std::shared_ptr<const AviStream> stream) : s(state), data(std::move(stream)) {}
        const ComInterface *query(const std::string &iid) override {
            if (iid == s.streaming.iid)
                return &s.streaming;
            return iid == s.stream.iid ? &s.stream : nullptr;
        }
        std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
            if (&iface == &s.streaming) // Begin, End: it's all in memory
                return kSOk;
            switch (index) {
            case 3: // Create: for handlers, of streams of their own
                return kUnsupported;
            case 4:
                return info(c, c.arg(1), c.arg(2), true);
            case 5:
                return uint32_t(find(int32_t(c.arg(1)), c.arg(2)));
            case 6: // ReadFormat(position, buffer, its size)
                return giveBytes(c, data->format, c.arg(2), c.arg(3));
            case 8:
                return read(c);
            case 11:
                return giveChunk(c, data->extra);
            case 7:
            case 9:
            case 10:
            case 12:
            case 13:
                return kReadOnly;
            default:
                return std::nullopt;
            }
        }
        uint32_t info(Cpu &c, uint32_t at, uint32_t size, bool wide) const {
            const AviStream &d = *data;
            uint32_t largest = d.suggestedBuffer;
            for (const AviStream::Chunk &chunk : d.chunks)
                largest = std::max(largest, chunk.size);
            Structure out{{}, wide};
            for (const uint32_t each :
                 {d.type, d.handler, d.flags, kCanRead, uint32_t(d.priority) | uint32_t(d.language) << 16, d.scale,
                  d.rate, uint32_t(d.start), uint32_t(d.length()), d.initialFrames, largest, d.quality, d.sampleSize,
                  uint32_t(d.frame[0]), uint32_t(d.frame[1]), uint32_t(d.frame[2]), uint32_t(d.frame[3]),
                  0u /* edits */, 0u /* changes of format */})
                out.put32(each);
            out.putText(d.name);
            return out.write(c, at, size);
        }
        int32_t find(int32_t position, uint32_t flags) const {
            const AviStream &d = *data;
            const int32_t length = d.length();
            if (flags & kFindReturns)
                return -1;
            const bool from = flags & kFindFromStart;
            const int step = (flags & kFindPrevious) && !from ? -1 : 1;
            int64_t at = from ? 0 : int64_t(position) - d.start;
            if (step < 0)
                at = std::min<int64_t>(at, length - 1);
            else if (!(flags & (kFindNext | kFindFromStart)))
                return -1;
            else
                at = std::max<int64_t>(at, 0);
            for (; at >= 0 && at < length; at += step)
                if (matches(size_t(at), flags))
                    return int32_t(at) + d.start;
            return -1;
        }
        bool matches(size_t sample, uint32_t flags) const {
            if (flags & kFindFormat)
                return sample == 0; // the only change is to the one it has
            if (data->sampleSize)
                return true;
            const AviStream::Chunk &chunk = data->chunks[sample];
            return flags & kFindKey ? chunk.key : (flags & kFindAny) && chunk.size;
        }
        // Read(first, count, buffer, its size, bytes*, samples*)
        uint32_t read(Cpu &c) const {
            int32_t samples = int32_t(c.arg(2));
            const uint32_t buffer = c.arg(3);
            const uint32_t room = c.arg(4);
            uint32_t result = kSOk;
            if (buffer && data->sampleSize) {
                const int32_t fit = int32_t(std::min<uint32_t>(room / data->sampleSize, 0x7fffffff));
                if (!fit && samples)
                    result = kBufferTooSmall;
                else if (samples > fit)
                    samples = fit;
            }
            int32_t took = 0;
            Bytes bytes;
            if (result == kSOk)
                bytes = data->read(int32_t(c.arg(1)), samples, took);
            if (buffer && bytes.size() > room) {
                // As much as was convenient may be more than there's room for.
                took = data->sampleSize ? int32_t(room / data->sampleSize) : 0;
                bytes.resize(size_t(took) * data->sampleSize);
                if (!took)
                    result = kBufferTooSmall;
            }
            if (buffer && !c.valid(buffer, uint32_t(bytes.size())))
                return kEPointer;
            if (buffer)
                std::copy(bytes.begin(), bytes.end(), c.memory().data() + buffer);
            put32(c, c.arg(5), uint32_t(bytes.size()));
            put32(c, c.arg(6), uint32_t(took));
            return result;
        }
    };

    struct FileObject : ComObject {
        State &s;
        AviContents contents;
        FileObject(State &state, AviContents file) : s(state), contents(std::move(file)) {}
        const ComInterface *query(const std::string &iid) override { return iid == s.file.iid ? &s.file : nullptr; }
        std::optional<uint32_t> invoke(const ComInterface &, int index, Cpu &c) override {
            switch (index) {
            case 3:
                return info(c, c.arg(1), c.arg(2), true);
            case 4: // GetStream(stream**, type, which)
                return s.openStream(c, contents, c.arg(1), c.arg(2), c.arg(3));
            case 5: // CreateStream(stream**, info)
                put32(c, c.arg(1), 0);
                return kReadOnly;
            case 7:
                return giveChunk(c, contents.extra);
            case 6:
            case 8:
            case 9:
                return kReadOnly;
            default:
                return std::nullopt;
            }
        }
        uint32_t info(Cpu &c, uint32_t at, uint32_t size, bool wide) const {
            const auto &streams = contents.streams;
            const auto film = std::find_if(streams.begin(), streams.end(),
                                           [](const auto &each) { return each->type == fourcc("vids"); });
            const AviStream *timed = film != streams.end() ? film->get() : streams.front().get();
            Structure out{{}, wide};
            for (const uint32_t each : {contents.maxBytesPerSecond, contents.flags, kCanRead, uint32_t(streams.size()),
                                        contents.suggestedBuffer, contents.width, contents.height, timed->scale,
                                        timed->rate, uint32_t(timed->length()), 0u /* edits */})
                out.put32(each);
            out.putText("AVI");
            return out.write(c, at, size);
        }
    };

    struct FrameObject : ComObject {
        State &s;
        std::shared_ptr<const AviStream> data;
        Dib in;
        Dib out;
        std::unique_ptr<video::FrameDecoder> decoder;
        int32_t shown = -1;
        bool drawn = false;  // the frame shown is in the buffer
        uint32_t buffer = 0; // a packed DIB
        FrameObject(State &state, std::shared_ptr<const AviStream> stream, const Dib &format)
            : s(state), data(std::move(stream)), in(format) {}
        FrameObject(const FrameObject &) = delete;
        FrameObject &operator=(const FrameObject &) = delete;
        ~FrameObject() override {
            if (buffer)
                s.process.memory().free(buffer);
        }
        const ComInterface *query(const std::string &iid) override {
            return iid == s.getFrame.iid ? &s.getFrame : nullptr;
        }
        std::optional<uint32_t> invoke(const ComInterface &, int index, Cpu &c) override {
            switch (index) {
            case 3:
                return frame(c, int32_t(c.arg(1)));
            case 4: // Begin, End
            case 5:
                return kSOk;
            case 6: // SetFormat(format, pixels, x, y, width, height): not into the caller's own pixels
                return !c.arg(2) && setFormat(c, c.arg(1)) ? kSOk : kUnsupported;
            default:
                return std::nullopt;
            }
        }
        // The format wanted: 0 for the usual one, 1 for the screen's, or a BITMAPINFO's address.
        bool setFormat(Cpu &c, uint32_t wanted) {
            Dib format = in.decoded(wanted == kBestDisplay ? s.process.screenBits : 0);
            if (wanted > kBestDisplay) {
                const std::optional<Dib> given = Dib::read(c, wanted);
                if (!given || !given->writable())
                    return false;
                format = *given;
                format.sizeImage = format.imageSize();
            }
            if (!format.writable())
                return false;
            const uint32_t made = s.process.memory().alloc(format.headerSize() + format.imageSize());
            if (!made)
                return false;
            if (buffer)
                s.process.memory().free(buffer);
            buffer = made;
            out = format;
            out.write(c, buffer);
            drawn = false;
            return true;
        }
        uint32_t frame(Cpu &c, int32_t position) {
            const int64_t wanted = int64_t(position) - data->start;
            if (wanted < 0 || wanted >= int64_t(data->chunks.size()))
                return 0;
            const auto index = int32_t(wanted);
            if (index != shown) {
                int32_t key = index;
                while (key > 0 && !data->chunks[size_t(key)].key)
                    --key;
                // On from the last one shown, unless that's past, or a key frame comes between.
                int32_t next = shown + 1;
                if (index < shown || key > shown) {
                    next = key;
                    decoder = video::makeWindowsDecoder(in.frameFormat(data->handler));
                }
                for (; next <= index; ++next) {
                    const AviStream::Chunk &chunk = data->chunks[size_t(next)];
                    decoder->decode(data->file->data() + chunk.at,
                                    uint32_t(chunk.size)); // a damaged one shows as far as it goes
                }
                shown = index;
                drawn = false;
            }
            const Surface &picture = decoder->surface();
            if (!drawn && !out.writePixels(c, buffer + out.headerSize(), picture, {0, 0, picture.w, picture.h},
                                           {0, 0, out.width, out.height}))
                return 0;
            drawn = true;
            return buffer;
        }
    };

    // Opening.

    uint32_t openContents(const std::string &name, uint32_t mode, AviContents &out) const {
        if (mode & (kOpenWrite | kOpenCreate))
            return kUnsupported;
        Bytes bytes;
        if (!readProgramFile(process, name, bytes))
            return kFileOpen;
        return out.read(std::move(bytes)) ? kSOk : kBadFormat;
    }
    // (file**, name, mode, class)
    uint32_t openFile(Cpu &c, const std::string &name) {
        put32(c, c.arg(0), 0);
        AviContents contents;
        const uint32_t result = openContents(name, c.arg(2), contents);
        if (result == kSOk)
            put32(c, c.arg(0), host.pointer(std::make_shared<FileObject>(*this, std::move(contents)), file));
        return result;
    }
    uint32_t openStream(Cpu &c, const AviContents &contents, uint32_t out, uint32_t type, uint32_t which) {
        put32(c, out, 0);
        for (const auto &each : contents.streams)
            if ((!type || each->type == type) && which-- == 0) {
                put32(c, out, host.pointer(std::make_shared<StreamObject>(*this, each), stream));
                return kSOk;
            }
        return kNoData;
    }
    // (stream**, name, type, which, mode, class)
    uint32_t openStreamOfFile(Cpu &c, const std::string &name) {
        put32(c, c.arg(0), 0);
        AviContents contents;
        const uint32_t result = openContents(name, c.arg(4), contents);
        return result == kSOk ? openStream(c, contents, c.arg(0), c.arg(2), c.arg(3)) : result;
    }
    // (file**, count, streams)
    uint32_t fileOf(Cpu &c) {
        put32(c, c.arg(0), 0);
        AviContents contents;
        for (uint32_t i = 0; i < c.arg(1); ++i) {
            const auto *each =
                c.valid(c.arg(2) + 4 * i, 4) ? host.as<StreamObject>(c.read32(c.arg(2) + 4 * i)) : nullptr;
            if (!each)
                return kUnsupported;
            contents.streams.push_back(each->data);
            if (each->data->type == fourcc("vids")) {
                contents.width = uint32_t(each->data->frame[2] - each->data->frame[0]);
                contents.height = uint32_t(each->data->frame[3] - each->data->frame[1]);
            }
        }
        if (contents.streams.empty())
            return kUnsupported;
        put32(c, c.arg(0), host.pointer(std::make_shared<FileObject>(*this, std::move(contents)), file));
        return kSOk;
    }
    uint32_t openFrames(Cpu &c) { // (stream, the format wanted)
        const auto *from = host.as<StreamObject>(c.arg(0));
        if (!from || from->data->type != fourcc("vids"))
            return 0;
        const std::optional<Dib> in = Dib::read(from->data->format.data(), from->data->format.size());
        if (!in || !video::makeWindowsDecoder(in->frameFormat(from->data->handler)))
            return 0;
        const auto made = std::make_shared<FrameObject>(*this, from->data, *in);
        return made->setFormat(c, c.arg(1)) ? host.pointer(made, getFrame) : 0;
    }

    // Functions.

    void provide(const char *name, int args, std::function<uint32_t(Cpu &)> fn) {
        process.provideStdcall(kDll, name, args, std::move(fn));
    }
    // A function that is an interface's method, whoever made the object.
    void provideMethod(const char *name, int args, uint32_t index, uint32_t failure) {
        provide(name, args, [args, index, failure](Cpu &c) {
            const uint32_t object = c.arg(0);
            if (!object || !c.valid(object, 4) || !c.valid(c.read32(object) + 4 * index, 4))
                return failure;
            std::vector<uint32_t> passed;
            for (int i = 0; i < args; ++i)
                passed.push_back(c.arg(i));
            uint32_t result = failure;
            if (Error error = c.call(c.read32(c.read32(object) + 4 * index), passed, result))
                c.abort(error.message);
            return result;
        });
    }
    // A function of one of our streams, -1 for anything else.
    void provideCount(const char *name, int args, std::function<int32_t(const AviStream &, Cpu &)> fn) {
        provide(name, args, [this, fn = std::move(fn)](Cpu &c) {
            const auto *of = host.as<StreamObject>(c.arg(0));
            return uint32_t(of ? fn(*of->data, c) : -1);
        });
    }
    void provideFiles() {
        const auto nameA = [](Cpu &c) { return c.string(c.arg(1)); };
        const auto nameW = [](Cpu &c) { return readWide(c, c.arg(1), 260); };
        provide("AVIFileInit", 0, [](Cpu &) { return 0u; });
        provide("AVIFileExit", 0, [](Cpu &) { return 0u; });
        provide("AVIFileOpenA", 4, [this, nameA](Cpu &c) { return openFile(c, nameA(c)); });
        provide("AVIFileOpenW", 4, [this, nameW](Cpu &c) { return openFile(c, nameW(c)); });
        provide("AVIStreamOpenFromFileA", 6, [this, nameA](Cpu &c) { return openStreamOfFile(c, nameA(c)); });
        provide("AVIStreamOpenFromFileW", 6, [this, nameW](Cpu &c) { return openStreamOfFile(c, nameW(c)); });
        provide("AVIMakeFileFromStreams", 3, [this](Cpu &c) { return fileOf(c); });
        provide("AVIFileInfoA", 3, [this](Cpu &c) {
            const auto *of = host.as<FileObject>(c.arg(0));
            return of ? of->info(c, c.arg(1), c.arg(2), false) : kEInvalidArg;
        });
        provide("AVIStreamInfoA", 3, [this](Cpu &c) {
            const auto *of = host.as<StreamObject>(c.arg(0));
            return of ? of->info(c, c.arg(1), c.arg(2), false) : kEInvalidArg;
        });
        provideMethod("AVIFileAddRef", 1, 1, 0);
        provideMethod("AVIFileRelease", 1, 2, 0);
        provideMethod("AVIFileInfoW", 3, 3, kEInvalidArg);
        provideMethod("AVIFileGetStream", 4, 4, kEInvalidArg);
        provideMethod("AVIFileReadData", 4, 7, kEInvalidArg);
        provideMethod("AVIStreamAddRef", 1, 1, 0);
        provideMethod("AVIStreamRelease", 1, 2, 0);
        provideMethod("AVIStreamInfoW", 3, 4, kEInvalidArg);
        provideMethod("AVIStreamFindSample", 3, 5, uint32_t(-1));
        provideMethod("AVIStreamReadFormat", 4, 6, kEInvalidArg);
        provideMethod("AVIStreamRead", 7, 8, kEInvalidArg);
        provideMethod("AVIStreamReadData", 4, 11, kEInvalidArg);
        provideCount("AVIStreamStart", 1, [](const AviStream &s, Cpu &) { return s.start; });
        provideCount("AVIStreamLength", 1, [](const AviStream &s, Cpu &) { return s.length(); });
        provideCount("AVIStreamTimeToSample", 2,
                     [](const AviStream &s, Cpu &c) { return s.sampleAt(int32_t(c.arg(1))); });
        provideCount("AVIStreamSampleToTime", 2,
                     [](const AviStream &s, Cpu &c) { return s.timeOf(int32_t(c.arg(1))); });
        provide("AVIStreamBeginStreaming", 4, [](Cpu &) { return kSOk; });
        provide("AVIStreamEndStreaming", 1, [](Cpu &) { return kSOk; });
        provide("AVIStreamGetFrameOpen", 2, [this](Cpu &c) { return openFrames(c); });
        provideMethod("AVIStreamGetFrame", 2, 3, 0);
        provideMethod("AVIStreamGetFrameClose", 1, 2, 0);
    }
    // What makes, changes or writes films, or needs a clipboard with one.
    void provideNone() {
        struct None {
            const char *name;
            int args;
        };
        for (const None &each : {None{"AVIFileCreateStreamA", 3},
                                 {"AVIFileCreateStreamW", 3},
                                 {"AVIFileWriteData", 4},
                                 {"AVIFileEndRecord", 1},
                                 {"AVIStreamSetFormat", 4},
                                 {"AVIStreamWriteData", 4},
                                 {"AVIStreamWrite", 8},
                                 {"EditStreamSetNameA", 2},
                                 {"EditStreamSetNameW", 2},
                                 {"EditStreamSetInfoA", 3},
                                 {"EditStreamSetInfoW", 3}})
            provide(each.name, each.args, [](Cpu &) { return kReadOnly; });
        for (const None &each : {None{"AVIStreamCreate", 4},
                                 {"AVIMakeCompressedStream", 4},
                                 {"AVISaveVA", 6},
                                 {"AVISaveVW", 6},
                                 {"AVIBuildFilterA", 3},
                                 {"AVIBuildFilterW", 3},
                                 {"AVIMakeStreamFromClipboard", 3},
                                 {"AVIPutFileOnClipboard", 1},
                                 {"AVIGetFromClipboard", 1},
                                 {"AVIClearClipboard", 0},
                                 {"CreateEditableStream", 2},
                                 {"EditStreamCut", 4},
                                 {"EditStreamCopy", 4},
                                 {"EditStreamPaste", 6},
                                 {"EditStreamClone", 2}})
            provide(each.name, each.args, [](Cpu &) { return kUnsupported; });
        provide("AVISaveOptions", 5, [](Cpu &) { return 0u; }); // as if cancelled
        provide("AVISaveOptionsFree", 2, [](Cpu &) { return kSOk; });
        for (const char *name : {"AVISaveA", "AVISaveW"})
            process.provideCdecl(kDll, name, [](Cpu &) { return kUnsupported; });
    }
};

AviFile::~AviFile() = default;

AviFile::AviFile(Win32Process &process) : _s(std::make_unique<State>(process)) {
    _s->provideFiles();
    _s->provideNone();
}

} // namespace reluva::x86
