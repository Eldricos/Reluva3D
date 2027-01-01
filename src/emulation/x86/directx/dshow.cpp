// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/dshow.h"

#include "emulation/x86/com_values.h"
#include "emulation/x86/directx/dshow_state.h"
#include "emulation/x86/sound_lines.h"

#include <algorithm>
#include <string>
#include <utility>

namespace reluva::x86 {

namespace dshow {

namespace {

using Methods = std::vector<ComInterface::Method>;

const char *const kClsidFilterGraph = "{e436ebb3-524f-11ce-9f53-0020af0ba770}";
const char *const kIidUnknown = "{00000000-0000-0000-c000-000000000046}";
const char *const kIidPersist = "{0000010c-0000-0000-c000-000000000046}";
const char *const kIidDispatch = "{00020400-0000-0000-c000-000000000046}";

// An interface whose methods come after those of the one it extends, given
// whole, or else IUnknown's.
ComInterface make(const char *name, const char *iid, Methods own, Methods base = {}) {
    if (base.empty())
        base = {{"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}};
    base.insert(base.end(), own.begin(), own.end());
    return {name, iid, std::move(base), 0};
}

// One extending IDispatch, by which scripts call methods by name.
ComInterface dispatch(const char *name, const char *iid, Methods own) {
    Methods all = {{"GetTypeInfoCount", 1}, {"GetTypeInfo", 3}, {"GetIDsOfNames", 5}, {"Invoke", 8}};
    all.insert(all.end(), own.begin(), own.end());
    return make(name, iid, std::move(all));
}

struct ErrorText {
    uint32_t code;
    const char *text;
};
const ErrorText kErrors[] = {
    {kEAbort, "It was given up, or took too long."},
    {kEPointer, "A pointer isn't valid."},
    {kEInvalidArg, "An argument isn't valid."},
    {kENotImpl, "That isn't supported."},
    {kENoInterface, "The object doesn't have that interface."},
    {kInvalidDirection, "The pin's direction is the wrong one."},
    {kNotConnected, "It isn't connected."},
    {kNoClock, "There is no clock."},
    {kNotFound, "It couldn't be found."},
    {kCannotConnect, "The pins can't be connected."},
    {kCannotRender, "There is nothing to play the file with."},
    {kNoPalette, "The picture has no palette."},
    {kNotPaused, "It has to be paused first."},
    {kWrongState, "It can't be done in the state the graph is in."},
    {kUnknownFileType, "The file is of a kind that isn't known."},
    {kUnsupportedAudio, "The sound can't be played that way."},
};

std::string errorText(uint32_t code) {
    const auto *const found =
        std::find_if(std::begin(kErrors), std::end(kErrors), [code](const ErrorText &e) { return e.code == code; });
    return found == std::end(kErrors) ? "" : found->text;
}

} // namespace

Interfaces::Interfaces()
    : filterGraph(make("IFilterGraph", "{56a8689f-0ad4-11ce-b03a-0020af0ba770}",
                       {{"AddFilter", 2},
                        {"RemoveFilter", 1},
                        {"EnumFilters", 1},
                        {"FindFilterByName", 2},
                        {"ConnectDirect", 3},
                        {"Reconnect", 1},
                        {"Disconnect", 1},
                        {"SetDefaultSyncSource", 0}})),
      graphBuilder(make("IGraphBuilder", "{56a868a9-0ad4-11ce-b03a-0020af0ba770}",
                        {{"Connect", 2},
                         {"Render", 1},
                         {"RenderFile", 2},
                         {"AddSourceFilter", 3},
                         {"SetLogFile", 1},
                         {"Abort", 0},
                         {"ShouldOperationContinue", 0}},
                        filterGraph.methods)),
      filterGraph2(make("IFilterGraph2", "{36b73882-c2c8-11cf-8b46-00805f6cef60}",
                        {{"AddSourceFilterForMoniker", 4}, {"ReconnectEx", 2}, {"RenderEx", 3}}, graphBuilder.methods)),
      mediaFilter(make("IMediaFilter", "{56a86899-0ad4-11ce-b03a-0020af0ba770}",
                       {{"GetClassID", 1},
                        {"Stop", 0},
                        {"Pause", 0},
                        {"Run", 2}, // a 64-bit time
                        {"GetState", 2},
                        {"SetSyncSource", 1},
                        {"GetSyncSource", 1}})),
      baseFilter(make(
          "IBaseFilter", "{56a86895-0ad4-11ce-b03a-0020af0ba770}",
          {{"EnumPins", 1}, {"FindPin", 2}, {"QueryFilterInfo", 1}, {"JoinFilterGraph", 2}, {"QueryVendorInfo", 1}},
          mediaFilter.methods)),
      enumFilters(make("IEnumFilters", "{56a86893-0ad4-11ce-b03a-0020af0ba770}",
                       {{"Next", 3}, {"Skip", 1}, {"Reset", 0}, {"Clone", 1}})),
      pin(make("IPin", "{56a86891-0ad4-11ce-b03a-0020af0ba770}",
               {{"Connect", 2},
                {"ReceiveConnection", 2},
                {"Disconnect", 0},
                {"ConnectedTo", 1},
                {"ConnectionMediaType", 1},
                {"QueryPinInfo", 1},
                {"QueryDirection", 1},
                {"QueryId", 1},
                {"QueryAccept", 1},
                {"EnumMediaTypes", 1},
                {"QueryInternalConnections", 2},
                {"EndOfStream", 0},
                {"BeginFlush", 0},
                {"EndFlush", 0},
                {"NewSegment", 6}})), // two 64-bit times and a double
      enumPins(make("IEnumPins", "{56a86892-0ad4-11ce-b03a-0020af0ba770}",
                    {{"Next", 3}, {"Skip", 1}, {"Reset", 0}, {"Clone", 1}})),
      seeking(make("IMediaSeeking", "{36b73880-c2c8-11cf-8b46-00805f6cef60}",
                   {{"GetCapabilities", 1},
                    {"CheckCapabilities", 1},
                    {"IsFormatSupported", 1},
                    {"QueryPreferredFormat", 1},
                    {"GetTimeFormat", 1},
                    {"IsUsingTimeFormat", 1},
                    {"SetTimeFormat", 1},
                    {"GetDuration", 1},
                    {"GetStopPosition", 1},
                    {"GetCurrentPosition", 1},
                    {"ConvertTimeFormat", 5}, // its third, a 64-bit time
                    {"SetPositions", 4},
                    {"GetPositions", 2},
                    {"GetAvailable", 2},
                    {"SetRate", 2}, // a double
                    {"GetRate", 1},
                    {"GetPreroll", 1}})),
      control(dispatch("IMediaControl", "{56a868b1-0ad4-11ce-b03a-0020af0ba770}",
                       {{"Run", 0},
                        {"Pause", 0},
                        {"Stop", 0},
                        {"GetState", 2},
                        {"RenderFile", 1},
                        {"AddSourceFilter", 2},
                        {"get_FilterCollection", 1},
                        {"get_RegFilterCollection", 1},
                        {"StopWhenReady", 0}})),
      event(dispatch("IMediaEvent", "{56a868b6-0ad4-11ce-b03a-0020af0ba770}",
                     {{"GetEventHandle", 1},
                      {"GetEvent", 4},
                      {"WaitForCompletion", 2},
                      {"CancelDefaultHandling", 1},
                      {"RestoreDefaultHandling", 1},
                      {"FreeEventParams", 3}})),
      eventEx(make("IMediaEventEx", "{56a868c0-0ad4-11ce-b03a-0020af0ba770}",
                   {{"SetNotifyWindow", 3}, {"SetNotifyFlags", 1}, {"GetNotifyFlags", 1}}, event.methods)),
      position(dispatch("IMediaPosition", "{56a868b2-0ad4-11ce-b03a-0020af0ba770}",
                        {{"get_Duration", 1},
                         {"put_CurrentPosition", 2}, // doubles, here and below
                         {"get_CurrentPosition", 1},
                         {"get_StopTime", 1},
                         {"put_StopTime", 2},
                         {"get_PrerollTime", 1},
                         {"put_PrerollTime", 2},
                         {"put_Rate", 2},
                         {"get_Rate", 1},
                         {"CanSeekForward", 1},
                         {"CanSeekBackward", 1}})),
      audio(dispatch("IBasicAudio", "{56a868b3-0ad4-11ce-b03a-0020af0ba770}",
                     {{"put_Volume", 1}, {"get_Volume", 1}, {"put_Balance", 1}, {"get_Balance", 1}})),
      window(dispatch("IVideoWindow", "{56a868b4-0ad4-11ce-b03a-0020af0ba770}",
                      {{"put_Caption", 1},
                       {"get_Caption", 1},
                       {"put_WindowStyle", 1},
                       {"get_WindowStyle", 1},
                       {"put_WindowStyleEx", 1},
                       {"get_WindowStyleEx", 1},
                       {"put_AutoShow", 1},
                       {"get_AutoShow", 1},
                       {"put_WindowState", 1},
                       {"get_WindowState", 1},
                       {"put_BackgroundPalette", 1},
                       {"get_BackgroundPalette", 1},
                       {"put_Visible", 1},
                       {"get_Visible", 1},
                       {"put_Left", 1},
                       {"get_Left", 1},
                       {"put_Width", 1},
                       {"get_Width", 1},
                       {"put_Top", 1},
                       {"get_Top", 1},
                       {"put_Height", 1},
                       {"get_Height", 1},
                       {"put_Owner", 1},
                       {"get_Owner", 1},
                       {"put_MessageDrain", 1},
                       {"get_MessageDrain", 1},
                       {"get_BorderColor", 1},
                       {"put_BorderColor", 1},
                       {"get_FullScreenMode", 1},
                       {"put_FullScreenMode", 1},
                       {"SetWindowForeground", 1},
                       {"NotifyOwnerMessage", 4},
                       {"SetWindowPosition", 4},
                       {"GetWindowPosition", 4},
                       {"GetMinIdealImageSize", 2},
                       {"GetMaxIdealImageSize", 2},
                       {"GetRestorePosition", 4},
                       {"HideCursor", 1},
                       {"IsCursorHidden", 1}})),
      video(dispatch("IBasicVideo", "{56a868b5-0ad4-11ce-b03a-0020af0ba770}",
                     {{"get_AvgTimePerFrame", 1},
                      {"get_BitRate", 1},
                      {"get_BitErrorRate", 1},
                      {"get_VideoWidth", 1},
                      {"get_VideoHeight", 1},
                      {"put_SourceLeft", 1},
                      {"get_SourceLeft", 1},
                      {"put_SourceWidth", 1},
                      {"get_SourceWidth", 1},
                      {"put_SourceTop", 1},
                      {"get_SourceTop", 1},
                      {"put_SourceHeight", 1},
                      {"get_SourceHeight", 1},
                      {"put_DestinationLeft", 1},
                      {"get_DestinationLeft", 1},
                      {"put_DestinationWidth", 1},
                      {"get_DestinationWidth", 1},
                      {"put_DestinationTop", 1},
                      {"get_DestinationTop", 1},
                      {"put_DestinationHeight", 1},
                      {"get_DestinationHeight", 1},
                      {"SetSourcePosition", 4},
                      {"GetSourcePosition", 4},
                      {"SetDefaultSourcePosition", 0},
                      {"SetDestinationPosition", 4},
                      {"GetDestinationPosition", 4},
                      {"SetDefaultDestinationPosition", 0},
                      {"GetVideoSize", 2},
                      {"GetVideoPaletteEntries", 4},
                      {"GetCurrentImage", 2},
                      {"IsUsingDefaultSource", 0},
                      {"IsUsingDefaultDestination", 0}})),
      video2(make("IBasicVideo2", "{329bb360-f6ea-11d1-9038-00a0c9697298}", {{"GetPreferredAspectRatio", 2}},
                  video.methods)) {
}

const ComInterface *Graph::query(const std::string &iid) {
    const Interfaces &in = _s->in;
    if (iid == kIidUnknown)
        return &in.graphBuilder;
    if (iid == kIidPersist)
        return &in.mediaFilter;
    if (iid == kIidDispatch)
        return &in.control;
    for (const ComInterface *each :
         {&in.graphBuilder, &in.filterGraph, &in.filterGraph2, &in.mediaFilter, &in.seeking, &in.control, &in.event,
          &in.eventEx, &in.position, &in.audio, &in.window, &in.video, &in.video2})
        if (iid == each->iid)
            return each;
    return nullptr;
}

const ComInterface *Source::query(const std::string &iid) {
    if (iid == _s->in.mediaFilter.iid || iid == kIidPersist)
        return &_s->in.mediaFilter;
    return iid == kIidUnknown || iid == _s->in.baseFilter.iid ? &_s->in.baseFilter : nullptr;
}

const ComInterface *Pin::query(const std::string &iid) {
    return iid == kIidUnknown || iid == _s->in.pin.iid ? &_s->in.pin : nullptr;
}

const ComInterface *Enumerator::query(const std::string &iid) {
    return iid == kIidUnknown || iid == _own.iid ? &_own : nullptr;
}

} // namespace dshow

using namespace dshow;

DirectShow::State::State(Win32Process &p, audio::Mixer &m, std::shared_ptr<SoundLines> l)
    : process(p), cpu(p.cpu()), mixer(m), lines(std::move(l)), thread(p, "DirectShow"), com(p) {
    for (ComInterface *each : {&in.filterGraph, &in.graphBuilder, &in.filterGraph2, &in.mediaFilter, &in.baseFilter,
                               &in.enumFilters, &in.pin, &in.enumPins, &in.seeking, &in.control, &in.event, &in.eventEx,
                               &in.position, &in.audio, &in.window, &in.video, &in.video2})
        com.define(*each);
    thread.due = [this] { return std::any_of(graphs.begin(), graphs.end(), [](const Graph *g) { return g->due(); }); };
    thread.work = [this](Cpu &) {
        for (Graph *each : graphs)
            each->update();
    };
}

double DirectShow::State::now() const {
    return process.milliseconds ? double(process.milliseconds()) : 0;
}

uint32_t DirectShow::State::give(uint32_t out, const std::shared_ptr<ComObject> &object, const ComInterface &iface) {
    if (!out || !cpu.valid(out, 4))
        return kEPointer;
    ++object->refs;
    cpu.write32(out, com.pointer(object, iface));
    return kSOk;
}

DirectShow::DirectShow(Win32Process &process, audio::Mixer &mixer, std::shared_ptr<SoundLines> lines)
    : _s(std::make_shared<State>(process, mixer, orOwnLines(std::move(lines)))) {
    const std::weak_ptr<State> weak = _s;
    _s->lines->onChange([weak](SoundLines::Line, bool) {
        if (const auto s = weak.lock())
            for (const Graph *each : s->graphs)
                each->applyVolume();
    });

    process.provideStdcall("quartz.dll", "AMGetErrorTextA", 3, [](Cpu &c) {
        const std::string text = errorText(c.arg(0));
        if (text.empty() || text.size() >= c.arg(2) || !c.valid(c.arg(1), c.arg(2)))
            return 0u;
        c.writeString(c.arg(1), text, c.arg(2));
        return uint32_t(text.size());
    });
    process.provideStdcall("quartz.dll", "AMGetErrorTextW", 3, [](Cpu &c) {
        const std::string text = errorText(c.arg(0));
        const auto needed = uint32_t(text.size() + 1);
        if (text.empty() || needed > c.arg(2) || !writeWide(c, c.arg(1), text, needed))
            return 0u;
        return uint32_t(text.size());
    });
    // The window a film is in.
    const uint32_t defaultProc = process.provided("USER32.dll", "DefWindowProcA");
    process.provideStdcall("quartz.dll", "ReluvaFilmProc", 4, [weak, defaultProc](Cpu &c) {
        const uint32_t window = c.arg(0);
        const uint32_t message = c.arg(1);
        const uint32_t wParam = c.arg(2);
        const uint32_t lParam = c.arg(3);
        const auto s = weak.lock();
        const auto find = [&]() -> Graph * {
            if (!s)
                return nullptr;
            const auto at =
                std::find_if(s->graphs.begin(), s->graphs.end(), [&](const Graph *g) { return g->window() == window; });
            return at == s->graphs.end() ? nullptr : *at;
        };
        if (Graph *graph = find())
            if (const auto answer = graph->message(c, message, wParam, lParam))
                return *answer;
        uint32_t result = 0;
        if (Error error = c.call(defaultProc, {window, message, wParam, lParam}, result))
            c.abort(error.message);
        constexpr uint32_t kPaint = 0xf; // WM_PAINT
        if (message == kPaint)
            if (const Graph *graph = find())
                graph->draw();
        return result;
    });
    process.registerWindowClass(kWindowClass, process.provided("quartz.dll", "ReluvaFilmProc"));

    auto earlier = process.createComObject;
    process.createComObject = [weak, earlier](const std::string &clsid, const std::string &iid, uint32_t out) {
        const auto s = weak.lock();
        if (!s || clsid != kClsidFilterGraph)
            return earlier ? earlier(clsid, iid, out) : kClassNotRegistered;
        const auto graph = std::make_shared<Graph>(s.get());
        const ComInterface *iface = graph->query(iid);
        return iface ? s->give(out, graph, *iface) : kENoInterface;
    };
}

void DirectShow::onFileRead(std::function<void(const std::string &, std::vector<uint8_t> &)> fileRead) {
    _s->fileRead = std::move(fileRead);
}

DirectShow::~DirectShow() {
    _s->isEnding = true;
    for (Graph *each : _s->graphs)
        each->silence();
}

} // namespace reluva::x86
