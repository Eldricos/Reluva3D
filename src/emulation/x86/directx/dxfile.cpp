// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/dxfile.h"

#include "common/log.h"
#include "common/x_file.h"
#include "emulation/x86/avi_movie.h"
#include "emulation/x86/com.h"
#include "emulation/x86/com_values.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

// DXFILEERR_
constexpr uint32_t error(uint32_t code) {
    return 0x88760000u | code;
}
constexpr uint32_t kBadValue = error(851);
constexpr uint32_t kNotFound = error(855);
constexpr uint32_t kFileNotFound = error(857);
constexpr uint32_t kResourceNotFound = error(858);
constexpr uint32_t kBadFileType = error(861);
constexpr uint32_t kParseError = error(866);
constexpr uint32_t kNoTemplate = error(867);
constexpr uint32_t kBadArraySize = error(868);
constexpr uint32_t kNoMoreObjects = error(871);

// DXFILELOAD_
constexpr uint32_t kFromFile = 0;
constexpr uint32_t kFromMemory = 2;

using Methods = std::vector<ComInterface::Method>;

Methods with(Methods first, const Methods &more) {
    first.insert(first.end(), more.begin(), more.end());
    return first;
}

const Methods kUnknown = {{"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}};
const Methods kObject = with(kUnknown, {{"GetName", 2}, {"GetId", 1}});

} // namespace

struct DirectXFiles::State {
    Win32Process &process;
    ComHost com;
    std::map<std::string, uint32_t> types; // templates' identifiers, in the program's memory

    ComInterface file{"IDirectXFile", "{3d82ab40-62da-11cf-ab39-0020af71e433}",
                      with(kUnknown, {{"CreateEnumObject", 3}, {"CreateSaveObject", 3}, {"RegisterTemplates", 2}})};
    ComInterface objects{
        "IDirectXFileEnumObject", "{3d82ab41-62da-11cf-ab39-0020af71e433}",
        with(kUnknown, {{"GetNextDataObject", 1}, {"GetDataObjectById", 2}, {"GetDataObjectByName", 2}})};
    ComInterface object{"IDirectXFileObject", "{3d82ab43-62da-11cf-ab39-0020af71e433}", kObject};
    ComInterface data{"IDirectXFileData", "{3d82ab44-62da-11cf-ab39-0020af71e433}",
                      with(kObject, {{"GetData", 3},
                                     {"GetType", 1},
                                     {"GetNextObject", 1},
                                     {"AddDataObject", 1},
                                     {"AddDataReference", 2},
                                     {"AddBinaryObject", 5}})};
    ComInterface reference{"IDirectXFileDataReference", "{3d82ab45-62da-11cf-ab39-0020af71e433}",
                           with(kObject, {{"Resolve", 1}})};

    explicit State(Win32Process &p) : process(p), com(p) {
        for (ComInterface *each : {&file, &objects, &object, &data, &reference})
            com.define(*each);
    }
};

namespace {

using State = DirectXFiles::State;
using xfile::Object;
using xfile::Template;

// A file read: what its objects are laid out by.
struct Contents {
    std::vector<std::shared_ptr<Object>> objects;
    std::vector<Template> templates;
};

uint32_t name(Cpu &c, const std::string &text) {
    const uint32_t buffer = c.arg(1);
    const uint32_t size = c.arg(2);
    if (!c.valid(size, 4))
        return kBadValue;
    const auto needed = text.empty() ? 0 : uint32_t(text.size()) + 1;
    const uint32_t room = c.read32(size);
    c.write32(size, needed);
    if (!buffer)
        return kSOk;
    if (room < needed || !c.valid(buffer, room))
        return kBadValue;
    if (room)
        c.writeString(buffer, text, room);
    return kSOk;
}

uint32_t id(Cpu &c, const std::string &id) {
    if (!c.valid(c.arg(1), 16))
        return kBadValue;
    ComHost::writeGuid(c, c.arg(1), id.empty() ? "{00000000-0000-0000-0000-000000000000}" : id);
    return kSOk;
}

// A data object, its members in the program's memory once they're asked for.
class Data : public ComObject {
public:
    Data(std::shared_ptr<State> s, std::shared_ptr<const Contents> in, std::shared_ptr<const Object> from)
        : _s(std::move(s)), _in(std::move(in)), _from(std::move(from)) {}
    ~Data() override {
        if (_members)
            _s->process.memory().free(_members);
    }

    const ComInterface *query(const std::string &iid) override {
        return iid == _s->data.iid ? &_s->data : iid == _s->object.iid || iid == kUnknownId ? &_s->object : nullptr;
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string method = iface.methods[size_t(index)].name;
        if (method == "GetName")
            return name(c, _from->name);
        if (method == "GetId")
            return id(c, _from->id);
        if (method == "GetData")
            return getData(c);
        if (method == "GetType")
            return getType(c);
        if (method == "GetNextObject")
            return nextObject(c);
        return std::nullopt;
    }

    static constexpr const char *kUnknownId = "{00000000-0000-0000-c000-000000000046}";

private:
    std::shared_ptr<State> _s;
    std::shared_ptr<const Contents> _in;
    std::shared_ptr<const Object> _from;
    size_t _next = 0; // of its parts
    xfile::Layout _layout;
    uint32_t _members = 0;

    const Template *type() const {
        const auto it = std::find_if(_in->templates.begin(), _in->templates.end(),
                                     [this](const Template &each) { return each.name == _from->type; });
        return it == _in->templates.end() ? nullptr : &*it;
    }

    uint32_t getType(Cpu &c) {
        const Template *of = type();
        if (!of)
            return kNoTemplate;
        if (!c.valid(c.arg(1), 4))
            return kBadValue;
        uint32_t &at = _s->types[of->id];
        if (!at) {
            at = _s->process.memory().alloc(16);
            ComHost::writeGuid(c, at, of->id);
        }
        c.write32(c.arg(1), at);
        return kSOk;
    }

    // GetData(member, its size, where it is): all of them for a null name.
    uint32_t getData(Cpu &c) {
        if (!c.valid(c.arg(2), 4) || !c.valid(c.arg(3), 4))
            return kBadValue;
        const Template *of = type();
        if (!of)
            return kNoTemplate;
        if (!_members) {
            if (const Error e = xfile::layOut(*_from, *of, _in->templates, _layout)) {
                log::warning("d3dxof: %s", e.message.c_str());
                return kBadArraySize;
            }
            place(c);
        }
        std::pair<size_t, size_t> part{0, _layout.bytes.size()};
        if (c.arg(1)) {
            const auto member = _layout.members.find(c.string(c.arg(1)));
            if (member == _layout.members.end())
                return kBadValue;
            part = member->second;
        }
        c.write32(c.arg(2), uint32_t(part.second));
        c.write32(c.arg(3), _members + uint32_t(part.first));
        return kSOk;
    }

    // The members go first, then the strings they point to.
    void place(Cpu &c) {
        std::vector<uint8_t> all = _layout.bytes;
        for (const auto &[at, text] : _layout.strings) {
            all.insert(all.end(), text.begin(), text.end());
            all.push_back(0);
        }
        _members = _s->process.memory().alloc(std::max<uint32_t>(4, uint32_t(all.size())));
        std::copy(all.begin(), all.end(), c.memory().begin() + _members);
        auto to = uint32_t(_members + _layout.bytes.size());
        for (const auto &[at, text] : _layout.strings) {
            c.write32(_members + uint32_t(at), to);
            to += uint32_t(text.size()) + 1;
        }
    }

    uint32_t nextObject(Cpu &c);
};

// { a name }: an object elsewhere in the file.
class Reference : public ComObject {
public:
    Reference(std::shared_ptr<State> s, std::shared_ptr<const Contents> in, Object::Part to)
        : _s(std::move(s)), _in(std::move(in)), _to(std::move(to)) {}

    const ComInterface *query(const std::string &iid) override {
        return iid == _s->reference.iid                           ? &_s->reference
               : iid == _s->object.iid || iid == Data::kUnknownId ? &_s->object
                                                                  : nullptr;
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string method = iface.methods[size_t(index)].name;
        if (method == "GetName")
            return name(c, _to.name);
        if (method == "GetId")
            return id(c, _to.object ? _to.object->id : "");
        if (!c.valid(c.arg(1), 4))
            return kBadValue;
        c.write32(c.arg(1), 0);
        if (!_to.object)
            return kNotFound;
        c.write32(c.arg(1), _s->com.pointer(std::make_shared<Data>(_s, _in, _to.object), _s->data));
        return kSOk;
    }

private:
    std::shared_ptr<State> _s;
    std::shared_ptr<const Contents> _in;
    Object::Part _to;
};

uint32_t Data::nextObject(Cpu &c) {
    if (!c.valid(c.arg(1), 4))
        return kBadValue;
    c.write32(c.arg(1), 0);
    if (_next >= _from->parts.size())
        return kNoMoreObjects;
    const Object::Part &part = _from->parts[_next++];
    std::shared_ptr<ComObject> out;
    if (part.reference)
        out = std::make_shared<Reference>(_s, _in, part);
    else
        out = std::make_shared<Data>(_s, _in, part.object);
    c.write32(c.arg(1), _s->com.pointer(out, _s->object));
    return kSOk;
}

// A file's objects, those not in another.
class Objects : public ComObject {
public:
    Objects(std::shared_ptr<State> s, std::shared_ptr<const Contents> in) : _s(std::move(s)), _in(std::move(in)) {}

    const ComInterface *query(const std::string &iid) override {
        return iid == _s->objects.iid || iid == Data::kUnknownId ? &_s->objects : nullptr;
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string method = iface.methods[size_t(index)].name;
        const bool isNext = method == "GetNextDataObject";
        const uint32_t out = c.arg(isNext ? 1 : 2);
        if (!c.valid(out, 4))
            return kBadValue;
        c.write32(out, 0);
        std::shared_ptr<const Object> found;
        if (isNext) {
            if (_next >= _in->objects.size())
                return kNoMoreObjects;
            found = _in->objects[_next++];
        } else {
            const bool isById = method == "GetDataObjectById";
            const std::string wanted = isById ? ComHost::guid(c, c.arg(1)) : c.string(c.arg(1));
            found = find(_in->objects, [&](const Object &o) { return (isById ? o.id : o.name) == wanted; });
            if (!found)
                return kNotFound;
        }
        c.write32(out, _s->com.pointer(std::make_shared<Data>(_s, _in, found), _s->data));
        return kSOk;
    }

private:
    std::shared_ptr<State> _s;
    std::shared_ptr<const Contents> _in;
    size_t _next = 0;

    template<typename Is>
    static std::shared_ptr<const Object> find(const std::vector<std::shared_ptr<Object>> &in, const Is &is) {
        for (const std::shared_ptr<Object> &each : in) {
            if (is(*each))
                return each;
            std::vector<std::shared_ptr<Object>> parts;
            for (const Object::Part &part : each->parts)
                if (!part.reference)
                    parts.push_back(part.object);
            if (auto found = find(parts, is))
                return found;
        }
        return nullptr;
    }
};

class File : public ComObject {
public:
    explicit File(std::shared_ptr<State> s) : _s(std::move(s)) {}

    const ComInterface *query(const std::string &iid) override {
        return iid == _s->file.iid || iid == Data::kUnknownId ? &_s->file : nullptr;
    }

    std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) override {
        const std::string method = iface.methods[size_t(index)].name;
        if (method == "RegisterTemplates")
            return registerTemplates(c);
        if (method == "CreateEnumObject")
            return open(c);
        return std::nullopt;
    }

private:
    std::shared_ptr<State> _s;
    std::vector<Template> _templates;

    // One known already stays as it is.
    static void add(std::vector<Template> &to, std::vector<Template> more) {
        for (Template &each : more)
            if (std::none_of(to.begin(), to.end(), [&](const Template &t) { return t.name == each.name; }))
                to.push_back(std::move(each));
    }

    uint32_t registerTemplates(Cpu &c) {
        const uint32_t size = c.arg(2);
        if (!c.valid(c.arg(1), size))
            return kBadValue;
        std::vector<Template> more;
        std::vector<std::shared_ptr<Object>> objects;
        if (const Error e = xfile::read(c.memory().data() + c.arg(1), size, objects, &more)) {
            log::warning("d3dxof: the program's templates: %s", e.message.c_str());
            return kParseError;
        }
        add(_templates, std::move(more));
        return kSOk;
    }

    uint32_t open(Cpu &c) {
        const uint32_t source = c.arg(1);
        const uint32_t out = c.arg(3);
        if (!c.valid(out, 4))
            return kBadValue;
        c.write32(out, 0);
        std::vector<uint8_t> file;
        if (c.arg(2) == kFromMemory) { // DXFILELOADMEMORY: where it is, and its size
            if (!c.valid(source, 8) || !c.valid(c.read32(source), c.read32(source + 4)))
                return kBadValue;
            const uint8_t *from = c.memory().data() + c.read32(source);
            file.assign(from, from + c.read32(source + 4));
        } else if (c.arg(2) == kFromFile) {
            if (!readProgramFile(_s->process, c.string(source), file))
                return kFileNotFound;
        } else {
            log::warning("d3dxof: a .x file from a resource, stream or URL isn't read");
            return kResourceNotFound;
        }
        if (file.size() < 16 || std::memcmp(file.data(), "xof ", 4) != 0)
            return kBadFileType;
        auto in = std::make_shared<Contents>();
        in->templates = _templates;
        std::vector<Template> more;
        if (const Error e = xfile::read(file.data(), file.size(), in->objects, &more)) {
            log::warning("d3dxof: %s", e.message.c_str());
            return kParseError;
        }
        add(in->templates, std::move(more));
        c.write32(out, _s->com.pointer(std::make_shared<Objects>(_s, in), _s->objects));
        return kSOk;
    }
};

} // namespace

DirectXFiles::DirectXFiles(Win32Process &process) : _s(std::make_shared<State>(process)) {
    process.provideStdcall("d3dxof.dll", "DirectXFileCreate", 1, [s = _s](Cpu &c) {
        if (!c.valid(c.arg(0), 4))
            return kBadValue;
        c.write32(c.arg(0), s->com.pointer(std::make_shared<File>(s), s->file));
        return kSOk;
    });
}

DirectXFiles::~DirectXFiles() = default;

} // namespace reluva::x86
