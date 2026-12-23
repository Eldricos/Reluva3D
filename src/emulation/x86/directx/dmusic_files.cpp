// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DirectMusic's objects that come from files, and the loader that finds
// them.

#include "audio/directmusic.h"
#include "common/riff.h"
#include "common/text.h"
#include "emulation/x86/directx/dmusic_state.h"

#include <algorithm>
#include <cstring>
#include <filesystem>

namespace reluva::x86::dmusic {

namespace {

// DMUS_OBJECTDESC's fields.
constexpr uint32_t kAtGuid = 8;
constexpr uint32_t kAtClass = 24;
constexpr uint32_t kAtVersion = 48;
constexpr uint32_t kAtName = 56;
constexpr uint32_t kAtCategory = 184;
constexpr uint32_t kAtFile = 312;
constexpr uint32_t kAtMemorySize = 832;
constexpr uint32_t kAtMemory = 840;
constexpr uint32_t kAtStream = 844;
constexpr uint32_t kDescriptionSize = 848;
constexpr uint32_t kLongestName = 64;
constexpr uint32_t kLongestFile = 260;

constexpr int kDeepest = 16; // files that refer to files, before it must be a circle

std::string guidText(const uint8_t *g) {
    static const char kDigits[] = "0123456789abcdef";
    std::string out = "{";
    for (const int at : {3, 2, 1, 0, -1, 5, 4, -1, 7, 6, -1, 8, 9, -1, 10, 11, 12, 13, 14, 15}) {
        if (at < 0) {
            out += '-';
            continue;
        }
        out += kDigits[g[at] >> 4];
        out += kDigits[g[at] & 15];
    }
    return out + "}";
}

std::string baseName(const std::string &path) {
    return path.substr(path.find_last_of("\\/:") + 1); // all of it if there's none
}

// Reads the collections a band's instruments name.
void findCollections(audio::DmBand &band, const Finder &find) {
    for (audio::DmInstrument &i : band.instruments) {
        const bool named = !i.dls.file.empty() || !i.dls.name.empty() || i.dls.guid;
        if (!named || !find)
            continue;
        if (const auto collection = std::dynamic_pointer_cast<Collection>(find(i.dls, kClsidCollection)))
            i.collection = collection->data;
    }
}

uint32_t downloadBand(DirectMusic::State &s, uint32_t performance) {
    // Every instrument is always at hand, so there's nothing to do.
    return s.com.as<Performance>(performance) ? kSOk : kEPointer;
}

} // namespace

// --- descriptions ---

Description Description::read(Cpu &c, uint32_t at) {
    Description d;
    if (!at || !c.valid(at, kDescriptionSize))
        return d;
    d.valid = c.read32(at + 4);
    if (d.valid & kObject)
        d.guid = ComHost::guid(c, at + kAtGuid);
    if (d.valid & kClass)
        d.clsid = ComHost::guid(c, at + kAtClass);
    if (d.valid & kVersion)
        d.version = {c.read32(at + kAtVersion), c.read32(at + kAtVersion + 4)};
    if (d.valid & kName)
        d.name = readWide(c, at + kAtName, kLongestName);
    if (d.valid & kCategory)
        d.category = readWide(c, at + kAtCategory, kLongestName);
    if (d.valid & (kFileName | kFullPath))
        d.file = readWide(c, at + kAtFile, kLongestFile);
    if (d.valid & kMemory) {
        d.memory = c.read32(at + kAtMemory);
        d.memorySize = c.read32(at + kAtMemorySize);
        if (!d.memory || !c.valid(d.memory, d.memorySize))
            d.valid &= ~uint32_t(kMemory);
    }
    if (d.valid & kStream)
        d.stream = c.read32(at + kAtStream);
    return d;
}

void Description::write(Cpu &c, uint32_t at) const {
    c.write32(at + 4, valid);
    if (valid & kObject)
        ComHost::writeGuid(c, at + kAtGuid, guid);
    if (valid & kClass)
        ComHost::writeGuid(c, at + kAtClass, clsid);
    if (valid & kVersion) {
        c.write32(at + kAtVersion, version[0]);
        c.write32(at + kAtVersion + 4, version[1]);
    }
    if (valid & kName)
        writeWide(c, at + kAtName, name, kLongestName);
    if (valid & kCategory)
        writeWide(c, at + kAtCategory, category, kLongestName);
    if (valid & kFileName)
        writeWide(c, at + kAtFile, file, kLongestFile);
}

Description Description::parse(const std::vector<uint8_t> &data, const std::string &clsid) {
    Description d;
    const auto found = [&] {
        d.clsid = clsid;
        d.valid |= kClass;
    };
    if (clsid == kClsidSegment && data.size() > 4 && !std::memcmp(data.data(), "MThd", 4)) {
        found();
        return d;
    }
    RiffChunk top;
    if (readRiff(data, top))
        return d;
    static const std::map<std::string, std::vector<std::string>> kForms = {{kClsidSegment, {"DMSG", "RMID"}},
                                                                           {kClsidStyle, {"DMST"}},
                                                                           {kClsidBand, {"DMBD"}},
                                                                           {kClsidChordMap, {"DMPR"}},
                                                                           {kClsidCollection, {"DLS "}}};
    const auto forms = kForms.find(clsid);
    if (forms == kForms.end() || std::find(forms->second.begin(), forms->second.end(), top.type) == forms->second.end())
        return d;
    found();
    for (const char *id : {"guid", "dlid"})
        if (const RiffChunk *guid = top.find(id); guid && guid->size >= 16) {
            d.guid = guidText(guid->data);
            d.valid |= kObject;
        }
    if (const RiffChunk *vers = top.find("vers"); vers && vers->size >= 8) {
        d.version = {vers->u32(0), vers->u32(4)};
        d.valid |= kVersion;
    }
    if (const RiffChunk *info = top.findList("UNFO"))
        if (const RiffChunk *name = info->find("UNAM"))
            d.name = name->text16();
    if (const RiffChunk *info = top.findList("INFO"))
        if (const RiffChunk *name = info->find("INAM"))
            d.name.assign(name->data, std::find(name->data, name->data + name->size, 0));
    if (!d.name.empty())
        d.valid |= kName;
    return d;
}

void Description::merge(const Description &other) {
    const uint32_t from = other.valid;
    if (from & kObject)
        guid = other.guid;
    if (from & kClass)
        clsid = other.clsid;
    if (from & kName)
        name = other.name;
    if (from & kCategory)
        category = other.category;
    if (from & (kFileName | kFullPath))
        file = other.file;
    if (from & kVersion)
        version = other.version;
    if (from & kMemory) {
        memory = other.memory;
        memorySize = other.memorySize;
    }
    if (from & kStream)
        stream = other.stream;
    valid |= from;
}

// --- the objects ---

std::optional<uint32_t> Loadable::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (&iface == &own())
        return method(m, c);
    // IDirectMusicObject.
    if (m == "GetDescriptor") {
        if (!c.valid(c.arg(1), kDescriptionSize))
            return kEPointer;
        Description d = description;
        d.valid &= ~uint32_t(Description::kMemory | Description::kStream);
        d.write(c, c.arg(1));
        return kSOk;
    }
    if (m == "SetDescriptor") {
        if (!c.valid(c.arg(1), kDescriptionSize))
            return kEPointer;
        constexpr uint32_t kSettable = Description::kObject | Description::kName | Description::kCategory |
                                       Description::kFileName | Description::kFullPath | Description::kVersion;
        Description d = Description::read(c, c.arg(1));
        const uint32_t asked = d.valid & ~uint32_t(Description::kClass);
        d.valid &= kSettable;
        description.merge(d);
        if (asked == d.valid)
            return kSOk;
        c.write32(c.arg(1) + 4, d.valid);
        return kSFalse;
    }
    if (m == "ParseDescriptor") {
        if (!c.valid(c.arg(2), kDescriptionSize))
            return kEPointer;
        const Description d = Description::parse(_s->readStream(c.arg(1)), description.clsid);
        if (!(d.valid & Description::kClass))
            return kChunkNotFound;
        d.write(c, c.arg(2));
        return kSOk;
    }
    // IPersistStream.
    if (m == "GetClassID") {
        ComHost::writeGuid(c, c.arg(1), description.clsid);
        return kSOk;
    }
    if (m == "IsDirty")
        return kSFalse;
    if (m == "Load") {
        const uint32_t stream = c.arg(1);
        if (!stream)
            return kEPointer;
        const std::vector<uint8_t> data = _s->readStream(stream);
        // The stream knows the loader that finds what the file refers to.
        uint32_t loader = 0;
        if (const uint32_t get = _s->queryInterface(stream, _s->in.getLoader.iid)) {
            const uint32_t out = _s->process.memory().alloc(4);
            put32(c, out, 0);
            if (_s->callMethod(get, 3, {out}) == kSOk)
                loader = c.read32(out);
            _s->process.memory().free(out);
            _s->callMethod(get, 2, {});
        }
        const uint32_t result = load(data, [&](const audio::DmReference &r, const char *clsid) {
            std::shared_ptr<Loadable> found;
            if (Loader *own = _s->com.as<Loader>(loader)) {
                found = own->find(r, clsid);
            } else if (loader) {
                // One of the program's own: asked as DirectMusic asks.
                const uint32_t memory = _s->process.memory().alloc(kDescriptionSize + 20);
                std::memset(c.memory().data() + memory, 0, kDescriptionSize + 20);
                Description d;
                d.valid = Description::kClass;
                d.clsid = clsid;
                d.name = r.name;
                d.file = r.file;
                if (!r.name.empty())
                    d.valid |= Description::kName;
                if (!r.file.empty())
                    d.valid |= Description::kFileName;
                if (r.guid) {
                    d.valid |= Description::kObject;
                    d.guid = guidText(r.guid->data());
                }
                c.write32(memory, kDescriptionSize);
                d.write(c, memory);
                ComHost::writeGuid(c, memory + kDescriptionSize, _s->in.object.iid);
                const uint32_t out = memory + kDescriptionSize + 16;
                if (_s->callMethod(loader, 3, {memory, memory + kDescriptionSize, out}) < 0x80000000u) {
                    found = _s->com.shared<Loadable>(c.read32(out));
                    if (c.read32(out))
                        _s->callMethod(c.read32(out), 2, {});
                }
                _s->process.memory().free(memory);
            }
            return found;
        });
        if (loader)
            _s->callMethod(loader, 2, {});
        return result;
    }
    if (m == "Save" || m == "GetSizeMax")
        return kENotImpl;
    return std::nullopt;
}

uint32_t Collection::load(const std::vector<uint8_t> &bytes, const Finder &) {
    auto read = std::make_shared<audio::DlsCollection>();
    if (audio::readDls(bytes, *read))
        return kFormatNotSupported;
    data = std::move(read);
    description.merge(Description::parse(bytes, kClsidCollection));
    return kSOk;
}

std::optional<uint32_t> Collection::method(std::string_view m, Cpu &c) {
    constexpr uint32_t kDrumPatch = 0x80000000;
    constexpr uint32_t kGeneralPatches = 129; // General MIDI's programs, and its drums
    const auto patchOf = [](const audio::DlsInstrument &i) {
        return (i.bank & audio::DlsInstrument::kDrums) | (i.bank >> 8 & 0x7f) << 16 | (i.bank & 0x7f) << 8 | i.program;
    };
    if (m == "GetInstrument") {
        const uint32_t patch = c.arg(1);
        auto made = std::make_shared<Instrument>(_s);
        made->patch = patch;
        made->collection = data;
        if (data) {
            for (const audio::DlsInstrument &i : data->instruments)
                if (patchOf(i) == patch)
                    made->data = &i;
            if (!made->data)
                return kInvalidPatch;
        } else if (!general || (patch & 0x7fffff80)) {
            return kInvalidPatch;
        }
        return _s->give(c.arg(2), made, _s->in.instrument);
    }
    if (m == "EnumInstrument") {
        const uint32_t index = c.arg(1);
        const size_t count = data ? data->instruments.size() : general ? kGeneralPatches : 0;
        if (index >= count)
            return kSFalse;
        const bool drums = !data && index == kGeneralPatches - 1;
        put32(c, c.arg(2), data ? patchOf(data->instruments[index]) : drums ? kDrumPatch : index);
        if (!c.arg(3) || !c.arg(4))
            return kSOk;
        const std::string name = data    ? data->instruments[index].name
                                 : drums ? "Drums"
                                         : "Program " + std::to_string(index + 1);
        return writeWide(c, c.arg(3), name, c.arg(4)) ? kSOk : kStringTruncated;
    }
    return std::nullopt;
}

std::optional<uint32_t> Instrument::invoke(const ComInterface &iface, int index, Cpu &c) {
    if (iface.methods[size_t(index)].name == std::string_view("SetPatch")) {
        patch = c.arg(1);
        return kSOk;
    }
    if (!c.valid(c.arg(1), 4))
        return kEPointer;
    c.write32(c.arg(1), patch);
    return kSOk;
}

uint32_t ChordMap::load(const std::vector<uint8_t> &bytes, const Finder &) {
    RiffChunk top;
    if (readRiff(bytes, top) || top.type != "DMPR")
        return kFormatNotSupported;
    if (const RiffChunk *perh = top.find("perh"))
        scale = perh->u32(40); // after 20 characters of a name
    description.merge(Description::parse(bytes, kClsidChordMap));
    return kSOk;
}

std::optional<uint32_t> ChordMap::method(std::string_view m, Cpu &c) {
    if (m != "GetScale")
        return std::nullopt;
    if (!c.valid(c.arg(1), 4))
        return kEPointer;
    c.write32(c.arg(1), scale);
    return kSOk;
}

uint32_t Band::load(const std::vector<uint8_t> &bytes, const Finder &find) {
    audio::DmBand read;
    if (audio::readDmBand(bytes, read))
        return kFormatNotSupported;
    findCollections(read, find);
    data = std::move(read);
    description.merge(Description::parse(bytes, kClsidBand));
    return kSOk;
}

std::optional<uint32_t> Band::method(std::string_view m, Cpu &c) {
    if (m == "CreateSegment") {
        audio::DmSegment made;
        made.bands.push_back(data);
        made.bands.front().time = 0;
        auto segment = std::make_shared<Segment>(_s);
        segment->set(std::move(made));
        return _s->give(c.arg(1), segment, _s->in.segment);
    }
    if (m == "Download" || m == "Unload")
        return downloadBand(*_s, c.arg(1));
    return std::nullopt;
}

uint32_t Style::load(const std::vector<uint8_t> &bytes, const Finder &find) {
    auto read = std::make_shared<audio::DmStyle>();
    if (audio::readDmStyle(bytes, *read))
        return kFormatNotSupported;
    for (audio::DmBand &band : read->bands)
        findCollections(band, find);
    for (const audio::DmReference &r : read->chordMaps)
        if (auto map = find ? std::dynamic_pointer_cast<ChordMap>(find(r, kClsidChordMap)) : nullptr)
            chordMaps.push_back(std::move(map));
    data = std::move(read);
    description.merge(Description::parse(bytes, kClsidStyle));
    return kSOk;
}

uint32_t Style::giveBand(uint32_t out, const audio::DmBand &band) {
    auto made = std::make_shared<Band>(_s);
    made->data = band;
    made->description.name = band.name;
    made->description.valid |= Description::kName;
    return _s->give(out, made, _s->in.band);
}

std::optional<uint32_t> Style::method(std::string_view m, Cpu &c) {
    if (m.substr(0, 4) == "Enum") {
        std::vector<std::string> names;
        if (m == "EnumBand")
            for (const audio::DmBand &band : data->bands)
                names.push_back(band.name);
        else if (m == "EnumMotif")
            for (const audio::DmPattern &p : data->patterns) {
                if (p.embellishment & audio::kDmMotif)
                    names.push_back(p.name);
            }
        else
            for (const auto &map : chordMaps)
                names.push_back(map->description.name);
        if (c.arg(1) >= names.size())
            return kSFalse;
        if (!c.valid(c.arg(2), 2 * kLongestName))
            return kEPointer;
        return writeWide(c, c.arg(2), names[c.arg(1)], kLongestName) ? kSOk : kStringTruncated;
    }
    const bool isDefault = m == "GetDefaultBand" || m == "GetDefaultChordMap";
    const uint32_t out = c.arg(isDefault ? 1 : 2);
    if (m == "GetBand" || m == "GetDefaultBand") {
        if (!c.valid(out, 4))
            return kEPointer;
        c.write32(out, 0);
        const std::string name = isDefault ? "" : readWide(c, c.arg(1), kLongestName);
        for (const audio::DmBand &band : data->bands)
            if (isDefault || band.name == name)
                return giveBand(out, band);
        return kSFalse;
    }
    if (m == "GetChordMap" || m == "GetDefaultChordMap") {
        if (!c.valid(out, 4))
            return kEPointer;
        c.write32(out, 0);
        const std::string name = isDefault ? "" : readWide(c, c.arg(1), kLongestName);
        for (const auto &map : chordMaps)
            if (isDefault || map->description.name == name)
                return _s->give(out, map, _s->in.chordMap);
        return kSFalse;
    }
    if (m == "GetMotif") {
        if (!c.valid(out, 4))
            return kEPointer;
        c.write32(out, 0);
        const std::string name = readWide(c, c.arg(1), kLongestName);
        if (!data->motif(name))
            return kSFalse;
        auto segment = std::make_shared<Segment>(_s);
        segment->set(audio::dmMotifSegment(data, name));
        segment->style = self<Style>();
        segment->description.name = name;
        segment->description.valid |= Description::kName;
        return _s->give(out, segment, _s->in.segment);
    }
    if (m == "GetTimeSignature") {
        const uint32_t to = c.arg(1);
        if (!c.valid(to, 8))
            return kEPointer;
        c.write32(to, 0);
        c.write8(to + 4, uint8_t(data->timeSig.beatsPerMeasure));
        c.write8(to + 5, uint8_t(data->timeSig.beat));
        c.write16(to + 6, uint16_t(data->timeSig.gridsPerBeat));
        return kSOk;
    }
    if (m == "GetEmbellishmentLength") {
        // DMUS_COMMANDT_TYPES as patterns' bits: groove, fill, intro,
        // break, end, end and intro.
        static constexpr std::array<int, 6> kBits = {
            0, audio::kDmFill, audio::kDmIntro, audio::kDmBreak, audio::kDmEnd, audio::kDmEnd | audio::kDmIntro};
        const uint32_t type = c.arg(1);
        if (type >= kBits.size())
            return kEInvalidArg;
        const int level = int(c.arg(2));
        int least = 0;
        int most = 0;
        for (const audio::DmPattern &p : data->patterns) {
            const bool fits = type ? (p.embellishment & kBits[type]) != 0
                                   : !p.embellishment && level >= p.grooveBottom && level <= p.grooveTop;
            if (!fits)
                continue;
            least = least ? std::min(least, p.measures) : p.measures;
            most = std::max(most, p.measures);
        }
        put32(c, c.arg(3), uint32_t(least));
        put32(c, c.arg(4), uint32_t(most));
        return most ? kSOk : kSFalse;
    }
    if (m == "GetTempo") {
        if (!c.valid(c.arg(1), 8))
            return kEPointer;
        putDouble(c, c.arg(1), data->tempo);
        return kSOk;
    }
    return std::nullopt;
}

uint32_t Segment::load(const std::vector<uint8_t> &bytes, const Finder &find) {
    audio::DmSegment read;
    RiffChunk top;
    const bool riff = !readRiff(bytes, top);
    if (riff && top.type == "DMSG") {
        if (audio::readDmSegment(bytes, read))
            return kFormatNotSupported;
        for (audio::DmBand &band : read.bands)
            findCollections(band, find);
        const auto named = [](const audio::DmReference &r) { return !r.file.empty() || !r.name.empty() || r.guid; };
        if (named(read.style) && find)
            style = std::dynamic_pointer_cast<Style>(find(read.style, kClsidStyle));
        if (named(read.chordMap) && find)
            chordMap = std::dynamic_pointer_cast<ChordMap>(find(read.chordMap, kClsidChordMap));
        if (style)
            read.loadedStyle = style->data;
        // One whose style is missing would play as silence for its length.
        else if (named(read.style))
            return kObjectNotFound;
    } else {
        std::vector<uint8_t> file = bytes;
        if (riff && top.type == "RMID")
            if (const RiffChunk *data = top.find("data"))
                file.assign(data->data, data->data + data->size);
        audio::MidiSequence midi;
        if (audio::readMidiFile(file, midi))
            return kFormatNotSupported;
        read = audio::dmSegmentOf(midi);
    }
    set(std::move(read));
    description.merge(Description::parse(bytes, kClsidSegment));
    return kSOk;
}

// --- the loader ---

// The one that's the object described: by the first of these that both
// have, in the order the manual gives.
Loader::Known *Loader::known(const Description &wanted) {
    using D = Description;
    const auto first = [&](uint32_t valid, const auto &same) -> Known * {
        if ((wanted.valid & valid) != valid)
            return nullptr;
        for (Known &k : _known)
            if ((k.description.valid & valid) == valid && k.description.clsid == wanted.clsid && same(k.description))
                return &k;
        return nullptr;
    };
    if (Known *k = first(D::kObject, [&](const D &d) { return d.guid == wanted.guid; }))
        return k;
    if (Known *k = first(D::kMemory,
                         [&](const D &d) { return d.memory == wanted.memory && d.memorySize == wanted.memorySize; }))
        return k;
    const std::string path = text::toLower(pathOf(wanted));
    if (Known *k = first(D::kFileName, [&](const D &d) { return text::toLower(pathOf(d)) == path; }))
        return k;
    if (Known *k = first(D::kName | D::kCategory,
                         [&](const D &d) { return d.name == wanted.name && d.category == wanted.category; }))
        return k;
    if (Known *k = first(D::kName, [&](const D &d) { return d.name == wanted.name; }))
        return k;
    // A file it's been told of in another folder.
    const std::string base = text::toLower(baseName(wanted.file));
    return first(D::kFileName,
                 [&](const D &d) { return !(wanted.valid & D::kFullPath) && text::toLower(baseName(d.file)) == base; });
}

std::string Loader::pathOf(const Description &d) const {
    const bool isWhole = (d.valid & Description::kFullPath) || d.file.find(':') != std::string::npos ||
                         (!d.file.empty() && d.file.front() == '\\');
    if (isWhole)
        return d.file;
    for (const std::string &clsid : {d.clsid, std::string(kAllTypes)})
        if (const auto folder = _folders.find(clsid); folder != _folders.end())
            return folder->second + d.file;
    return _s->process.fullPath(d.file);
}

std::filesystem::path Loader::hostFolder(const std::string &windowsPath) const {
    const auto found = _s->process.mapPath ? _s->process.mapPath(windowsPath, false) : std::nullopt;
    return found.value_or(std::filesystem::path());
}

bool Loader::caches(const std::string &clsid) const {
    return !_uncached.count(clsid);
}

void Loader::clearCache(const std::string &clsid) {
    for (Known &k : _known)
        if (clsid == kAllTypes || k.description.clsid == clsid)
            k.object.reset();
}

std::optional<std::vector<uint8_t>> Loader::bytesOf(const Description &d) const {
    if (d.valid & Description::kMemory) {
        const uint8_t *from = _s->cpu.memory().data() + d.memory;
        return std::vector<uint8_t>(from, from + d.memorySize);
    }
    if (d.valid & Description::kStream)
        return _s->readStream(d.stream);
    if (d.valid & Description::kFileName)
        return _s->readFile(pathOf(d));
    return std::nullopt;
}

std::shared_ptr<Loadable> Loader::get(const Description &wanted, uint32_t &error) {
    error = kSOk;
    if (!(wanted.valid & Description::kClass)) {
        error = kNoClassId;
        return nullptr;
    }
    if (wanted.valid & Description::kUrl) {
        error = kFormatNotSupported;
        return nullptr;
    }
    Known *k = known(wanted);
    if (k && k->object)
        return k->object;
    const auto made = std::dynamic_pointer_cast<Loadable>(_s->make(wanted.clsid));
    if (!made) {
        error = kFailedCreate;
        return nullptr;
    }
    Description from = wanted;
    if (k) {
        from = k->description;
        if (!(from.valid & (Description::kMemory | Description::kStream | Description::kFileName)))
            from.merge(wanted);
    }
    // General MIDI's, which Windows keeps in a gm.dls the player may not have.
    const bool isDefault = wanted.clsid == kClsidCollection &&
                           ((wanted.valid & Description::kObject && wanted.guid == kDefaultCollection) ||
                            text::toLower(baseName(from.file)) == "gm.dls");
    const std::optional<std::vector<uint8_t>> bytes = bytesOf(from);
    if (!bytes && isDefault) {
        auto collection = std::static_pointer_cast<Collection>(made);
        collection->general = true;
        made->description.guid = kDefaultCollection;
        made->description.valid |= Description::kObject;
    } else if (!bytes) {
        const bool isNamed = from.valid & Description::kFileName;
        error = isNamed ? kFailedOpen : k ? kFailedOpen : kObjectNotFound;
        return nullptr;
    } else {
        if (_depth >= kDeepest) {
            error = kFailedCreate;
            return nullptr;
        }
        ++_depth;
        error = made->load(*bytes, [this](const audio::DmReference &r, const char *clsid) { return find(r, clsid); });
        --_depth;
        if (error >= 0x80000000u)
            return nullptr;
    }
    const uint32_t kept = Description::kFileName | Description::kFullPath | Description::kCategory;
    Description place = from;
    place.valid &= kept;
    made->description.merge(place);
    // What loading it found may have moved what's known.
    k = known(wanted);
    if (!k) {
        _known.push_back({from, nullptr});
        k = &_known.back();
        k->description.valid &= ~uint32_t(Description::kStream); // read once
    }
    k->description.merge(made->description);
    if (caches(wanted.clsid))
        k->object = made;
    return made;
}

std::shared_ptr<Loadable> Loader::find(const audio::DmReference &reference, const char *clsid) {
    Description d;
    d.valid = Description::kClass;
    d.clsid = clsid;
    if (reference.guid) {
        d.valid |= Description::kObject;
        d.guid = guidText(reference.guid->data());
    }
    if (!reference.name.empty()) {
        d.valid |= Description::kName;
        d.name = reference.name;
    }
    if (!reference.file.empty()) {
        d.valid |= Description::kFileName;
        // As its author had it, whose folders the player hasn't.
        d.file = baseName(reference.file);
    }
    uint32_t error = 0;
    return get(d, error);
}

uint32_t Loader::scan(const std::string &clsid, const std::string &extension) {
    std::string folder;
    for (const std::string &each : {std::string(kAllTypes), clsid})
        if (const auto found = _folders.find(each); found != _folders.end())
            folder = found->second;
    if (folder.empty())
        folder = _s->process.currentFolder();
    const std::filesystem::path host = hostFolder(folder);
    std::vector<std::string> names;
    std::error_code ignored;
    for (std::filesystem::directory_iterator it(host, ignored), end; !ignored && it != end; it.increment(ignored)) {
        std::string ending = it->path().extension().string();
        if (!ending.empty())
            ending.erase(0, 1);
        if (extension == "*" || text::toLower(ending) == text::toLower(extension))
            names.push_back(it->path().filename().string());
    }
    std::sort(names.begin(), names.end());
    bool any = false;
    for (const std::string &name : names) {
        const auto bytes = _s->readFile(folder + name);
        if (!bytes)
            continue;
        Description d = Description::parse(*bytes, clsid);
        if (!(d.valid & Description::kClass))
            continue;
        any = true;
        d.file = folder + name;
        d.valid |= Description::kFileName | Description::kFullPath;
        if (!known(d))
            _known.push_back({d, nullptr});
    }
    return any ? kSOk : kSFalse;
}

std::optional<uint32_t> Loader::invoke(const ComInterface &iface, int index, Cpu &c) {
    const std::string_view m = iface.methods[size_t(index)].name;
    if (m == "GetLoader")
        return _s->give(c.arg(1), self<Loader>(), _s->in.loader);
    if (m == "GetObject") {
        const uint32_t out = c.arg(3);
        if (!c.valid(c.arg(1), kDescriptionSize) || !c.valid(out, 4))
            return kEPointer;
        c.write32(out, 0);
        uint32_t error = 0;
        const std::shared_ptr<Loadable> found = get(Description::read(c, c.arg(1)), error);
        if (!found)
            return error;
        const ComInterface *wanted = found->query(ComHost::guid(c, c.arg(2)));
        return wanted ? _s->give(out, found, *wanted) : kENoInterface;
    }
    if (m == "SetObject") {
        if (!c.valid(c.arg(1), kDescriptionSize))
            return kEPointer;
        Description d = Description::read(c, c.arg(1));
        if (!(d.valid & Description::kClass))
            return kNoClassId;
        const auto bytes = bytesOf(d);
        if (!bytes)
            return kFailedOpen;
        const Description own = Description::parse(*bytes, d.clsid);
        if (!(own.valid & Description::kClass))
            return kFormatNotSupported;
        // What the program says of it counts for more than what it does.
        Description whole = own;
        whole.merge(d);
        _known.erase(std::remove_if(_known.begin(), _known.end(),
                                    [&](const Known &k) {
                                        return !k.object && k.description.clsid == whole.clsid && !whole.guid.empty() &&
                                               k.description.guid == whole.guid;
                                    }),
                     _known.end());
        _known.push_back({whole, nullptr});
        return kSOk;
    }
    if (m == "CacheObject" || m == "ReleaseObject") {
        const std::shared_ptr<Loadable> object = _s->com.shared<Loadable>(c.arg(1));
        if (!object)
            return kEPointer;
        const bool keep = m == "CacheObject";
        for (Known &k : _known)
            if (k.object == object) {
                if (keep)
                    return kSFalse;
                k.object.reset();
                return kSOk;
            }
        Known *k = keep ? known(object->description) : nullptr;
        if (!k)
            return kObjectNotFound;
        k->object = object;
        return kSOk;
    }
    // The rest are of a class.
    const std::string clsid = ComHost::guid(c, c.arg(1));
    if (m == "SetSearchDirectory") {
        std::string folder = readWide(c, c.arg(2), kLongestFile);
        if (folder.empty())
            return kBadPath;
        folder = _s->process.fullPath(folder);
        if (folder.back() != '\\')
            folder += '\\';
        std::error_code ignored;
        if (!std::filesystem::is_directory(hostFolder(folder), ignored))
            return kBadPath;
        if (c.arg(3))
            _known.erase(std::remove_if(_known.begin(), _known.end(),
                                        [&](const Known &k) {
                                            return !k.object && (clsid == kAllTypes || k.description.clsid == clsid);
                                        }),
                         _known.end());
        return std::exchange(_folders[clsid], folder) == folder ? kSFalse : kSOk;
    }
    if (m == "ScanDirectory")
        return scan(clsid, readWide(c, c.arg(2), kLongestFile));
    if (m == "ClearCache") {
        clearCache(clsid);
        return kSOk;
    }
    if (m == "EnableCache") {
        const bool enable = c.arg(2) != 0;
        bool changed = false;
        for (const char *each : {kClsidSegment, kClsidStyle, kClsidBand, kClsidCollection, kClsidChordMap})
            if ((clsid == kAllTypes || clsid == each) && caches(each) != enable) {
                changed = true;
                if (enable)
                    _uncached.erase(each);
                else
                    _uncached.insert(each);
            }
        if (!enable)
            clearCache(clsid);
        return changed ? kSOk : kSFalse;
    }
    if (m == "EnumObject") {
        uint32_t left = c.arg(2);
        for (const Known &k : _known)
            if ((clsid == kAllTypes || k.description.clsid == clsid) && !left--) {
                if (!c.valid(c.arg(3), kDescriptionSize))
                    return kEPointer;
                Description d = k.description;
                d.valid &= ~uint32_t(Description::kMemory | Description::kStream);
                if (k.object)
                    d.valid |= Description::kLoaded;
                d.write(c, c.arg(3));
                return kSOk;
            }
        return kSFalse;
    }
    return std::nullopt;
}

} // namespace reluva::x86::dmusic
