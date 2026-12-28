// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MCI's core: devices by number and name, waiting and telling, as
// Microsoft's multimedia documentation has them.

#include "emulation/x86/mci_device.h"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <utility>

namespace reluva::x86::mci {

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

uint32_t typeOfFile(const std::string &file) {
    const size_t dot = file.rfind('.');
    const std::string extension = dot == std::string::npos ? std::string() : lower(file.substr(dot + 1));
    for (const Kind &k : kKinds)
        if (extension == k.extension)
            return k.type;
    return 0;
}

} // namespace

uint32_t typeOf(const std::string &name) {
    const uint32_t type = typeNamed(lower(name.substr(0, name.find('!'))));
    return type ? type : typeOfFile(name);
}

const char *errorText(uint32_t error) {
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
        {kErrIllegalAutoOpen, "The device has to be opened before that command."},
        {kErrFileRequired, "The device needs a file's name."},
        {kErrNoWindow, "The device has no window."},
    };
    const auto found = kTexts.find(error);
    return found == kTexts.end() ? nullptr : found->second;
}

uint32_t State::numberOf(const std::string &name) const {
    return lower(name) == "all" ? kAllDevices : find(name);
}

uint32_t State::find(const std::string &name) const {
    const std::string key = lower(name);
    for (const auto &[id, entry] : _entries)
        if (lower(entry.name) == key)
            return id;
    return 0;
}

// MCI_OPEN_PARMS: a window to tell, the device's number out, its kind's
// name or number, the file, an alias; a style and parent for a movie's.
uint32_t State::open(uint32_t flags, uint32_t parameters) {
    if (!_host.valid(parameters, 20))
        return kErrNullParameters;
    const auto text = [&](uint32_t offset) {
        const uint32_t at = _host.read32(parameters + offset);
        return at ? _host.string(at) : std::string();
    };
    std::string file = flags & kOpenElement && !(flags & kOpenElementId) ? text(12) : std::string();
    uint32_t type = 0;
    std::string kind;
    if (flags & kOpenTypeId) {
        type = _host.read32(parameters + 8) & 0xffff;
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
        if (dot == std::string::npos || dot + 1 == file.size())
            return kErrDeviceName;
        type = typeOfFile(file);
        if (!type)
            return kErrExtension;
        for (const Kind &k : kKinds)
            if (k.type == type && kind.empty())
                kind = k.name;
    }
    if (!_host.offers(type))
        return kErrDeviceName;

    const bool cd = type == kCdAudio;
    std::string name = flags & kOpenAlias ? text(16) : cd || file.empty() ? kind : file;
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
        for (const auto &[id, other] : _entries)
            if (other.device->type() == kCdAudio) {
                if (!entry.shareable || !other.shareable)
                    return kErrShareable;
                entry.device = other.device;
            }
        if (!entry.device)
            entry.device = _host.openCd();
    } else {
        if (file.empty())
            return kErrFileRequired;
        const auto path = _host.find(file);
        std::error_code ec;
        if (!path || !std::filesystem::is_regular_file(*path, ec))
            return kErrFileNotFound;
        OpenRequest request{file, *path, std::nullopt, 0};
        if (type == kDigitalVideo && _host.valid(parameters, 28)) {
            if (flags & kOpenStyle)
                request.style = _host.read32(parameters + 20);
            if (flags & kOpenParent)
                request.parent = _host.read32(parameters + 24);
        }
        if (const uint32_t error = openMedia(_host, _sound, type, request, entry.device))
            return error;
    }
    // The lowest number free, as numbers are 16 bits to older programs.
    uint32_t id = 1;
    while (_entries.contains(id))
        ++id;
    _entries.emplace(id, std::move(entry));
    _host.write32(parameters + 4, id);
    _host.deviceOpened();
    return 0;
}

void State::tell(uint32_t id, Entry &entry, uint32_t how) {
    if (const uint32_t window = std::exchange(entry.notify, 0))
        _host.post(window, kMmMciNotify, how, id);
}

void State::close(uint32_t id) {
    const auto found = _entries.find(id);
    if (found == _entries.end())
        return;
    tell(id, found->second, kAborted);
    _entries.erase(found);
}

// MCI_SYSINFO_PARMS: a window, where the answer goes and its size, which
// device, and its kind. A quantity is a number, the names are text.
uint32_t State::systemInfo(uint32_t id, uint32_t flags, uint32_t parameters) const {
    constexpr uint32_t kQuantity = 0x100;
    constexpr uint32_t kOpenOnes = 0x200;
    constexpr uint32_t kName = 0x400;
    constexpr uint32_t kInstallName = 0x800;
    if (!_host.valid(parameters, 20))
        return kErrNullParameters;
    const uint32_t out = _host.read32(parameters + 4);
    const uint32_t size = _host.read32(parameters + 8);
    const uint32_t number = _host.read32(parameters + 12);
    const uint32_t type = _host.read32(parameters + 16) & 0xffff;
    std::vector<std::string> names;
    if (flags & kInstallName) {
        const auto found = _entries.find(id);
        if (found == _entries.end())
            return kErrDeviceId;
        for (const Kind &k : kKinds)
            if (k.type == found->second.device->type() && names.empty())
                names.emplace_back(k.name);
    } else if (flags & kOpenOnes) {
        for (const auto &[each, entry] : _entries)
            if (id == kAllDevices || !type || entry.device->type() == type)
                names.push_back(entry.name);
    } else {
        uint32_t last = 0;
        for (const Kind &k : kKinds)
            if ((id == kAllDevices || !type || k.type == type) && std::exchange(last, k.type) != k.type &&
                _host.offers(k.type))
                names.emplace_back(k.name);
    }
    if (flags & kQuantity) {
        if (size < 4 || !_host.valid(out, 4))
            return kErrOverflow;
        _host.write32(out, uint32_t(names.size()));
        return 0;
    }
    if (!(flags & (kName | kInstallName)))
        return kErrMissingParameter;
    const uint32_t which = flags & kInstallName ? 1 : number;
    if (which < 1 || which > names.size())
        return kErrRange;
    return names[which - 1].size() < size && _host.writeString(out, names[which - 1], size) ? 0 : kErrOverflow;
}

uint32_t State::command(uint32_t id, uint32_t message, uint32_t flags, uint32_t parameters) {
    const uint32_t window = flags & kNotify && _host.valid(parameters, 4) ? _host.read32(parameters) : 0;
    if (message == kOpen) {
        const uint32_t error = open(flags, parameters);
        if (!error && window)
            _host.post(window, kMmMciNotify, kSuccessful, _host.read32(parameters + 4));
        return error;
    }
    if (message == kSysInfo)
        return systemInfo(id, flags, parameters);
    if (id == kAllDevices) {
        if (message != kClose && message != kStop && message != kPause && message != kResume && message != kPlay)
            return kErrNoAll;
        std::vector<uint32_t> ids;
        for (const auto &[each, entry] : _entries)
            ids.push_back(each);
        uint32_t error = 0;
        for (const uint32_t each : ids)
            if (const uint32_t e = command(each, message, flags, parameters))
                error = e;
        return error;
    }
    const auto found = _entries.find(id);
    if (found == _entries.end())
        return kErrDeviceId;
    if (message == kClose) {
        close(id);
        if (window)
            _host.post(window, kMmMciNotify, kSuccessful, id);
        return 0;
    }
    // What has already ended is told before a command changes it.
    if (found->second.notify && found->second.device->mode() == kStopped)
        tell(id, found->second, kSuccessful);

    const std::shared_ptr<Device> device = found->second.device;
    const bool wasPlaying = device->mode() == kPlaying;
    const double end = device->end();
    if (const uint32_t error = device->command(message, flags, parameters))
        return error;
    // The command may have run the program, which may have closed it.
    const auto still = _entries.find(id);
    if (still == _entries.end())
        return 0;
    Entry &entry = still->second;
    // What was waited for still comes when it plays on to the same end.
    const bool sameEnd = message == kPlay && wasPlaying && device->mode() == kPlaying && device->end() == end;
    if (!sameEnd && (message == kPlay || message == kStop || message == kSeek))
        tell(id, entry, kAborted);
    if (window) {
        if (message == kPlay || (message == kResume && device->mode() == kPlaying)) {
            tell(id, entry, kSuperseded);
            entry.notify = window;
        } else {
            _host.post(window, kMmMciNotify, kSuccessful, id);
        }
    }
    if (flags & kWait && (message == kPlay || message == kResume))
        _host.wait([device] { return device->mode() != kPlaying; });
    return 0;
}

bool State::due() const {
    return std::any_of(_entries.begin(), _entries.end(), [](const auto &each) {
        const Entry &entry = each.second;
        return entry.device->pictureDue() || ((entry.notify || entry.closeAtEnd) && entry.device->mode() == kStopped);
    });
}

bool State::isExpecting() const {
    return std::ranges::any_of(_entries, [](const auto &each) { return each.second.notify || each.second.closeAtEnd; });
}

void State::uncovered(uint32_t window) {
    for (const auto &[id, entry] : _entries)
        entry.device->uncovered(window);
}

void State::volumeChanged() {
    for (const auto &[id, entry] : _entries)
        entry.device->volumeChanged();
}

void State::update() {
    std::vector<uint32_t> ids;
    for (const auto &[id, entry] : _entries)
        ids.push_back(id);
    for (const uint32_t id : ids) {
        const auto found = _entries.find(id);
        if (found == _entries.end())
            continue;
        // Kept while it draws: that may run the program, which may close it.
        const std::shared_ptr<Device> device = found->second.device;
        if (device->pictureDue())
            device->showPicture();
        const auto still = _entries.find(id);
        if (still == _entries.end() || device->mode() != kStopped)
            continue;
        tell(id, still->second, kSuccessful);
        if (still->second.closeAtEnd)
            close(id);
    }
}

} // namespace reluva::x86::mci
