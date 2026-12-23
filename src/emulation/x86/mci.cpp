// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MCI's core: devices by number and name, waiting and telling, as
// Microsoft's multimedia documentation has them.

#include "emulation/x86/mci.h"

#include "emulation/x86/cdaudio.h"
#include "emulation/x86/mci_device.h"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <utility>

namespace reluva::x86 {

using namespace mci;

namespace {

constexpr uint32_t kAllDevices = 0xffffffff;
constexpr uint32_t kMmMciNotify = 0x3b9;
// How a command a window waited for ended.
constexpr uint32_t kSuccessful = 1;
constexpr uint32_t kSuperseded = 2;
constexpr uint32_t kAborted = 4;

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char ch) { return char(std::tolower(ch)); });
    return s;
}

struct Kind {
    const char *name;
    const char *extension;
    uint32_t type;
};
constexpr Kind kKinds[] = {{"cdaudio", "cda", kCdAudio},       {"waveaudio", "wav", kWaveAudio},
                           {"sequencer", "mid", kSequencer},   {"sequencer", "rmi", kSequencer},
                           {"avivideo", "avi", kDigitalVideo}, {"digitalvideo", "avi", kDigitalVideo}};

uint32_t typeNamed(const std::string &name) {
    for (const Kind &k : kKinds)
        if (name == k.name)
            return k.type;
    return 0;
}

// A CdAudio's one device. It keeps the disc's state itself.
class CdDevice : public Device {
public:
    explicit CdDevice(CdAudio &cd) : _cd(cd) {}
    ~CdDevice() override { _cd.close(); }
    uint32_t type() const override { return kCdAudio; }
    uint32_t mode() override { return _cd.mode(); }
    uint32_t command(Cpu &c, uint32_t message, uint32_t flags, uint32_t parameters) override {
        if (message != kGetDevCaps)
            return _cd.command(c, message, flags, parameters);
        if (!(flags & kItem) || !c.valid(parameters, 12))
            return kErrMissingParameter;
        const uint32_t item = c.read32(parameters + 8);
        if (item < 1 || item > 9)
            return kErrUnsupported;
        // It has audio, is a CD's, ejects and plays.
        c.write32(parameters + 4, item == 4 ? kCdAudio : item == 2 || item == 7 || item == 8 ? 1 : 0);
        return 0;
    }

private:
    CdAudio &_cd;
};

} // namespace

const char *mci::errorText(uint32_t error) {
    static const std::map<uint32_t, const char *> kTexts = {
        {0, "The command was carried out."},
        {kErrDeviceId, "There is no open device with that number."},
        {kErrKeyword, "A word in the command isn't known."},
        {kErrCommand, "The device doesn't know the command."},
        {kErrDeviceName, "The name isn't that of an open device or a kind of device."},
        {kErrMemory, "There isn't enough memory for the command."},
        {kErrDeviceOpen, "The name is in use by a device that's already open."},
        {kErrMissingCommand, "No command was given."},
        {kErrOverflow, "The answer is longer than the space for it."},
        {kErrMissingString, "The command needs a text that wasn't given."},
        {kErrInteger, "The command needs a number that wasn't given."},
        {kErrMissingParameter, "The command needs a parameter that wasn't given."},
        {kErrUnsupported, "The device can't do that."},
        {kErrFileNotFound, "The file wasn't found."},
        {kErrNotReady, "The device isn't ready."},
        {kErrNoAll, "The command can't be given to all devices at once."},
        {kErrExtension, "No device plays files with that extension."},
        {kErrRange, "A place given is outside the media."},
        {kErrFlags, "Parameters given don't go together."},
        {kErrDuplicateAlias, "The alias is in use by another device."},
        {kErrConstant, "A value given isn't one of those allowed."},
        {kErrShareable, "The device is in use, and not opened to be shared."},
        {kErrMissingDevice, "The command needs a device's name."},
        {kErrTimeFormat, "The device doesn't have that time format."},
        {kErrQuote, "A quotation mark isn't closed."},
        {kErrInvalidFile, "The device can't play the file."},
        {kErrNullParameters, "The command's parameters weren't given."},
        {kErrNotifyAutoOpen, "A device opened by the command itself can't notify."},
        {kErrFileRequired, "The device needs a file's name."},
        {kErrNoWindow, "The device has no window."},
    };
    const auto found = kTexts.find(error);
    return found == kTexts.end() ? nullptr : found->second;
}

Mci::State::State(Win32Process &owner, Options with) : process(owner), options(std::move(with)) {
}

uint32_t Mci::State::find(const std::string &name) const {
    for (const auto &[id, entry] : entries)
        if (entry.name == name)
            return id;
    return 0;
}

// MCI_OPEN_PARMS: a window to tell, the device's number out, its kind's
// name or number, the file, an alias; a style and parent for a movie's.
uint32_t Mci::State::open(Cpu &c, uint32_t flags, uint32_t parameters) {
    if (!c.valid(parameters, 20))
        return kErrNullParameters;
    const auto text = [&](uint32_t offset) {
        const uint32_t at = c.read32(parameters + offset);
        return at ? c.string(at) : std::string();
    };
    std::string file = flags & kOpenElement && !(flags & kOpenElementId) ? text(12) : std::string();
    uint32_t type = 0;
    std::string kind;
    if (flags & kOpenTypeId) {
        type = c.read32(parameters + 8) & 0xffff;
        for (const Kind &k : kKinds)
            if (k.type == type && kind.empty())
                kind = k.name;
    } else if (flags & kOpenType) {
        kind = lower(text(8));
        // "waveaudio!file" names both.
        if (const size_t mark = kind.find('!'); mark != std::string::npos && file.empty()) {
            file = text(8).substr(mark + 1);
            kind.resize(mark);
        }
        type = typeNamed(kind);
        if (!type && file.empty()) { // a file's name in the kind's place
            file = text(8);
            kind.clear();
        }
    }
    if (!type && kind.empty() && !file.empty()) {
        const size_t dot = file.rfind('.');
        const std::string extension = dot == std::string::npos ? std::string() : lower(file.substr(dot + 1));
        if (extension.empty())
            return kErrDeviceName;
        const auto *const k = std::find_if(std::begin(kKinds), std::end(kKinds),
                                           [&](const Kind &each) { return extension == each.extension; });
        if (k == std::end(kKinds))
            return kErrExtension;
        type = k->type;
        kind = k->name;
    }
    if (std::none_of(std::begin(kKinds), std::end(kKinds), [&](const Kind &k) { return k.type == type; }))
        return kErrDeviceName;

    const bool cd = type == kCdAudio;
    std::string name = lower(flags & kOpenAlias ? text(16) : cd || file.empty() ? kind : file);
    if (find(name)) {
        if (flags & kOpenAlias)
            return kErrDuplicateAlias;
        if (!cd)
            return kErrDeviceOpen;
    }
    Entry entry;
    entry.name = std::move(name);
    entry.shareable = flags & kOpenShareable;
    if (cd) {
        if (!options.cdAudio)
            return kErrDeviceName;
        for (const auto &[id, other] : entries)
            if (other.device->type() == kCdAudio) {
                if (!entry.shareable || !other.shareable)
                    return kErrShareable;
                entry.device = other.device;
            }
        if (!entry.device) {
            options.cdAudio->open();
            entry.device = std::make_shared<CdDevice>(*options.cdAudio);
        }
    } else {
        if (file.empty())
            return kErrFileRequired;
        const auto path = process.mapPath ? process.mapPath(process.fullPath(file), false) : std::nullopt;
        std::error_code ec;
        if (!path || !std::filesystem::is_regular_file(*path, ec))
            return kErrFileNotFound;
        OpenRequest request{file, *path, std::nullopt, 0};
        if (type == kDigitalVideo && c.valid(parameters, 28)) {
            if (flags & kOpenStyle)
                request.style = c.read32(parameters + 20);
            if (flags & kOpenParent)
                request.parent = c.read32(parameters + 24);
        }
        if (const uint32_t error = openMedia(process, c, options, type, request, entry.device))
            return error;
    }
    // The lowest number free, as numbers are 16 bits to older programs.
    uint32_t id = 1;
    while (entries.contains(id))
        ++id;
    entries.emplace(id, std::move(entry));
    c.write32(parameters + 4, id);
    startWorker();
    return 0;
}

void Mci::State::tell(uint32_t id, Entry &entry, uint32_t how) {
    if (const uint32_t window = std::exchange(entry.notify, 0))
        process.postMessage(window, kMmMciNotify, how, id);
}

void Mci::State::close(uint32_t id) {
    const auto found = entries.find(id);
    if (found == entries.end())
        return;
    tell(id, found->second, kAborted);
    entries.erase(found);
}

// MCI_SYSINFO_PARMS: a window, where the answer goes and its size, which
// device, and its kind. A quantity is a number, the names are text.
uint32_t Mci::State::systemInfo(Cpu &c, uint32_t id, uint32_t flags, uint32_t parameters) const {
    constexpr uint32_t kQuantity = 0x100;
    constexpr uint32_t kOpenOnes = 0x200;
    constexpr uint32_t kName = 0x400;
    constexpr uint32_t kInstallName = 0x800;
    if (!c.valid(parameters, 20))
        return kErrNullParameters;
    const uint32_t out = c.read32(parameters + 4);
    const uint32_t size = c.read32(parameters + 8);
    const uint32_t number = c.read32(parameters + 12);
    const uint32_t type = c.read32(parameters + 16) & 0xffff;
    std::vector<std::string> names;
    if (flags & kInstallName) {
        const auto found = entries.find(id);
        if (found == entries.end())
            return kErrDeviceId;
        for (const Kind &k : kKinds)
            if (k.type == found->second.device->type() && names.empty())
                names.emplace_back(k.name);
    } else if (flags & kOpenOnes) {
        for (const auto &[each, entry] : entries)
            if (id == kAllDevices || !type || entry.device->type() == type)
                names.push_back(entry.name);
    } else {
        uint32_t last = 0;
        for (const Kind &k : kKinds)
            if ((id == kAllDevices || !type || k.type == type) && std::exchange(last, k.type) != k.type &&
                (k.type != kCdAudio || options.cdAudio))
                names.emplace_back(k.name);
    }
    if (flags & kQuantity) {
        if (size < 4 || !c.valid(out, 4))
            return kErrOverflow;
        c.write32(out, uint32_t(names.size()));
        return 0;
    }
    if (!(flags & (kName | kInstallName)))
        return kErrMissingParameter;
    const uint32_t which = flags & kInstallName ? 1 : number;
    if (which < 1 || which > names.size())
        return kErrRange;
    return names[which - 1].size() < size && c.writeString(out, names[which - 1], size) ? 0 : kErrOverflow;
}

uint32_t Mci::State::command(Cpu &c, uint32_t id, uint32_t message, uint32_t flags, uint32_t parameters) {
    const uint32_t window = flags & kNotify && c.valid(parameters, 4) ? c.read32(parameters) : 0;
    if (message == kOpen) {
        const uint32_t error = open(c, flags, parameters);
        if (!error && window)
            process.postMessage(window, kMmMciNotify, kSuccessful, c.read32(parameters + 4));
        return error;
    }
    if (message == kSysInfo)
        return systemInfo(c, id, flags, parameters);
    if (id == kAllDevices) {
        if (message != kClose && message != kStop && message != kPause && message != kResume && message != kPlay)
            return kErrNoAll;
        std::vector<uint32_t> ids;
        for (const auto &[each, entry] : entries)
            ids.push_back(each);
        uint32_t error = 0;
        for (const uint32_t each : ids)
            if (const uint32_t e = command(c, each, message, flags, parameters))
                error = e;
        return error;
    }
    const auto found = entries.find(id);
    if (found == entries.end())
        return kErrDeviceId;
    if (message == kClose) {
        close(id);
        if (window)
            process.postMessage(window, kMmMciNotify, kSuccessful, id);
        return 0;
    }
    // What has already ended is told before a command changes it.
    if (found->second.notify && found->second.device->mode() == kStopped)
        tell(id, found->second, kSuccessful);

    const std::shared_ptr<Device> device = found->second.device;
    if (const uint32_t error = device->command(c, message, flags, parameters))
        return error;
    // The command may have run the program, which may have closed it.
    const auto still = entries.find(id);
    if (still == entries.end())
        return 0;
    Entry &entry = still->second;
    if (message == kPlay || message == kStop || message == kSeek)
        tell(id, entry, message == kPlay && window ? kSuperseded : kAborted);
    if (window) {
        if (message == kPlay || (message == kResume && device->mode() == kPlaying)) {
            tell(id, entry, kSuperseded);
            entry.notify = window;
        } else {
            process.postMessage(window, kMmMciNotify, kSuccessful, id);
        }
    }
    if (flags & kWait && (message == kPlay || message == kResume))
        process.wait([device] { return device->mode() != kPlaying; }, 0xffffffff);
    return 0;
}

bool Mci::State::due() const {
    return std::any_of(entries.begin(), entries.end(), [](const auto &each) {
        const Entry &entry = each.second;
        return entry.device->pictureDue() || ((entry.notify || entry.closeAtEnd) && entry.device->mode() == kStopped);
    });
}

void Mci::State::update() {
    std::vector<uint32_t> ids;
    for (const auto &[id, entry] : entries)
        ids.push_back(id);
    for (const uint32_t id : ids) {
        const auto found = entries.find(id);
        if (found == entries.end())
            continue;
        // Kept while it draws: that may run the program, which may close it.
        const std::shared_ptr<Device> device = found->second.device;
        if (device->pictureDue())
            device->showPicture();
        const auto still = entries.find(id);
        if (still == entries.end() || device->mode() != kStopped)
            continue;
        tell(id, still->second, kSuccessful);
        if (still->second.closeAtEnd)
            close(id);
    }
}

void Mci::State::startWorker() {
    if (working || !process.hostThreads() || !process.currentThread())
        return;
    working = true;
    process.createThread(
        [this] {
            while (process.wait([this] { return due(); }, 0xffffffff) && !process.ending())
                update();
            return 0u;
        },
        false, "MCI");
}

Mci::Mci(Win32Process &process, Options options) : _s(std::make_unique<State>(process, std::move(options))) {
    State *s = _s.get();
    const auto add = [&process](const char *name, int arguments, std::function<uint32_t(Cpu &)> function) {
        process.provideStdcall("WINMM.dll", name, arguments, std::move(function));
    };
    add("mciSendCommandA", 4, [s](Cpu &c) { return s->command(c, c.arg(0), c.arg(1), c.arg(2), c.arg(3)); });
    // mciSendStringA(command, answer, its size, the window to notify)
    add("mciSendStringA", 4, [s](Cpu &c) {
        const uint32_t size = c.arg(1) && c.valid(c.arg(1), c.arg(2)) ? c.arg(2) : 0;
        if (size)
            c.write8(c.arg(1), 0);
        return s->string(c, c.arg(0) ? c.string(c.arg(0)) : std::string(), c.arg(1), size, c.arg(3));
    });
    add("mciExecute", 1, [s](Cpu &c) { return s->string(c, c.string(c.arg(0)), 0, 0, 0) == 0 ? 1u : 0u; });
    add("mciGetErrorStringA", 3, [](Cpu &c) {
        const char *text = errorText(c.arg(0) & 0xffff);
        return text && c.arg(2) && c.writeString(c.arg(1), text, c.arg(2)) ? 1u : 0u;
    });
    add("mciGetDeviceIDA", 1, [s](Cpu &c) {
        const std::string name = lower(c.string(c.arg(0)));
        return name == "all" ? kAllDevices : s->find(name);
    });
}

Mci::~Mci() = default;

void Mci::update() {
    _s->update();
}

} // namespace reluva::x86
