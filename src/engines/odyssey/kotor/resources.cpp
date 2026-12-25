// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/kotor/resources.h"

#include "common/fs.h"
#include "engines/odyssey/formats/erf_archive.h"
#include "engines/odyssey/formats/key.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/rim_archive.h"
#include "engines/odyssey/kotor/game_folder.h"
#include "engines/odyssey/kotor/game_ini.h"

#include <algorithm>

namespace reluva::odyssey::kotor {

namespace {

constexpr uint16_t kKeyType = 9999;
constexpr uint16_t kRIMType = 3002;
constexpr uint16_t kRSVType = 3009;
constexpr uint16_t kMODType = 2011;
constexpr uint16_t kTwoDAType = 2017;
constexpr uint16_t kTLKType = 2018;
constexpr uint16_t kBIKType = 2063;

// An ERF-kind archive's files, in the order tried, each with the signature
// it must have (0x40f220, 0x40f5c9 to 0x40f60c).
struct ERFFile {
    uint16_t type;
    const char *signature;
};
constexpr ERFFile kERFFiles[] = {{2062, "MOD "}, {kMODType, "MOD "}, {2057, "MOD "}, {9997, "ERF "}, {2061, "HAK "}};

// A resref as the program makes one: to a NUL, 16 at most (0x406100,
// 0x406060).
std::string_view resrefOf(std::string_view name) {
    return name.substr(0, std::min(name.find('\0'), kResRefSize));
}

// Texture Quality's text as a number. 0x5e2200 hands it to the C runtime,
// in its encrypted pages (0x6f5827); read as C's atoi reads one (inferred),
// a number too big wrapping round (guessed).
int32_t atoiOf(std::string_view text) {
    size_t at = 0;
    while (at < text.size() && (text[at] == ' ' || (text[at] >= '\t' && text[at] <= '\r')))
        ++at;
    const bool negative = at < text.size() && text[at] == '-';
    if (at < text.size() && (text[at] == '-' || text[at] == '+'))
        ++at;
    uint32_t value = 0;
    for (; at < text.size() && text[at] >= '0' && text[at] <= '9'; ++at)
        value = value * 10 + uint32_t(text[at] - '0');
    return int32_t(negative ? 0u - value : value);
}

} // namespace

const char *containerKindName(ContainerKind kind) {
    switch (kind) {
    case ContainerKind::kKey:
        return "key";
    case ContainerKind::kFolder:
        return "folder";
    case ContainerKind::kERF:
        return "erf";
    case ContainerKind::kRIM:
        return "rim";
    }
    return "?";
}

Container::Container(ContainerKind kind, std::string name, int flag)
    : _kind(kind), _name(std::move(name)), _flag(flag) {
}

Container::~Container() = default;

bool Container::has(std::string_view resref, uint16_t type) const {
    const std::string_view r = resrefOf(resref);
    if (_key)
        return _key->find(r, type) != nullptr;
    if (_folder)
        return _folder->find(r, type) != nullptr;
    return _archive && _archive->find(r, type) != nullptr;
}

Error Container::read(std::string_view resref, uint16_t type, std::vector<uint8_t> &out) const {
    const std::string_view r = resrefOf(resref);
    if (_key) {
        if (const KeyFile::Resource *k = _key->find(r, type))
            return _key->read(*k, out);
    } else if (_folder) {
        if (const GameFolder::Entry *e = _folder->find(r, type))
            return _folder->read(*e, out);
    } else if (_archive) {
        if (const ResourceArchive::Entry *e = _archive->find(r, type))
            return _archive->read(*e, out);
    }
    return Error::fail(resourceName(resref, type) + " is not in " + _name);
}

std::filesystem::path Container::fileOf(std::string_view resref, uint16_t type) const {
    const std::string_view r = resrefOf(resref);
    if (!has(r, type))
        return {};
    if (_key)
        return _key->bifPath(_key->find(r, type)->bif());
    if (_folder)
        return _folder->find(r, type)->file;
    return _file;
}

const Archive &Container::archive() const {
    // One read again that failed holds nothing.
    static const GameFolder kNothing;
    if (_key)
        return *_key;
    if (_folder)
        return *_folder;
    if (_archive)
        return *_archive;
    return kNothing;
}

Resources::Resources() = default;

Resources::~Resources() = default;

Error Resources::open(const std::filesystem::path &gameFolder, std::string_view iniText) {
    _gameFolder = gameFolder;
    _problems.clear();
    _keys.clear();
    _folders.clear();
    _erfs.clear();
    _rims.clear();
    _module.clear();
    _moduleAdded.clear();
    _textureRow = 0xff;
    _packs = {};
    _texturePacks.reset();

    const GameIni ini(iniText);
    _aliases = Aliases(ini);
    // The program's order (0x5f4c61 to 0x5f4fd1). The Xbox's folders
    // between the first three and the key add nothing (0x5f4d3c), and the
    // LIVE packs need aliases the PC's ini hasn't (0x5f5070). It goes on
    // whatever an add gives; one that's there but unreadable is kept in
    // problems().
    (void)addFolder("TEMPCLIENT:");
    (void)addFolder("OVERRIDE:");
    (void)addFolder("ERRORTEX:");
    std::string why;
    const Added key = add(ContainerKind::kKey, "HD0:CHITIN", 0, why);
    if (key != Added::kAdded && key != Added::kLoadedAgain)
        return Error::fail("the game's key: " + why);
    (void)addFolder("RIMS:");
    (void)addFolder("SERVERVAULT:");
    (void)addFolder("PORTRAITS:");
    add(ContainerKind::kERF, "OVERRIDE:textures", 1, why);
    (void)addFolder("HD0:MOVIES");
    (void)addFolder("HD0:STREAMWAVES");
    (void)addFolder("HD0:STREAMMUSIC");
    if (has("GLOBAL", kRIMType))
        add(ContainerKind::kRIM, "RIMS:GLOBAL", 0, why);
    // A value of 4 or more, or none, takes row 0; below 4 is a signed test,
    // so a negative one passes (0x5f5151 to 0x5f5165).
    const std::optional<std::string> quality = ini.value("Graphics Options", "Texture Quality");
    const int32_t row = quality ? atoiOf(*quality) : 0;
    setTextureQuality(quality && row < 4 ? row : 0);
    return Error::success();
}

Error Resources::addKey(std::string_view name) {
    std::string why;
    const Added a = add(ContainerKind::kKey, name, 0, why);
    return a == Added::kAdded || a == Added::kLoadedAgain ? Error::success() : Error::fail(why);
}

Error Resources::addFolder(std::string_view name) {
    std::string why;
    const Added a = add(ContainerKind::kFolder, name, 0, why);
    return a == Added::kAdded || a == Added::kLoadedAgain ? Error::success() : Error::fail(why);
}

Error Resources::addERF(std::string_view name, int flag) {
    std::string why;
    const Added a = add(ContainerKind::kERF, name, flag, why);
    return a == Added::kAdded || a == Added::kLoadedAgain ? Error::success() : Error::fail(why);
}

Error Resources::addRIM(std::string_view name) {
    std::string why;
    const Added a = add(ContainerKind::kRIM, name, 0, why);
    return a == Added::kAdded || a == Added::kLoadedAgain ? Error::success() : Error::fail(why);
}

bool Resources::removeKey(std::string_view name) {
    return remove(ContainerKind::kKey, name);
}

bool Resources::removeFolder(std::string_view name) {
    return remove(ContainerKind::kFolder, name);
}

bool Resources::removeERF(std::string_view name) {
    return remove(ContainerKind::kERF, name);
}

bool Resources::removeRIM(std::string_view name) {
    return remove(ContainerKind::kRIM, name);
}

std::vector<std::unique_ptr<Container>> &Resources::listOf(ContainerKind kind) {
    switch (kind) {
    case ContainerKind::kKey:
        return _keys;
    case ContainerKind::kFolder:
        return _folders;
    case ContainerKind::kERF:
        return _erfs;
    case ContainerKind::kRIM:
        break;
    }
    return _rims;
}

Resources::Added Resources::add(ContainerKind kind, std::string_view name, int flag, std::string &why) {
    std::vector<std::unique_ptr<Container>> &list = listOf(kind);
    // Names are compared exactly (0x406d4c).
    const auto there = std::find_if(list.begin(), list.end(), [&](const auto &c) { return c->_name == name; });
    std::unique_ptr<Container> fresh;
    const Added loaded = load(kind, name, there == list.end() ? flag : (*there)->_flag, fresh, why);
    if (loaded == Added::kUnreadable)
        _problems.push_back(why);
    if (there == list.end()) {
        if (loaded != Added::kAdded)
            return loaded;
        list.insert(list.begin(), std::move(fresh));
        return Added::kAdded;
    }
    // One there already is emptied and loaded again in place, whether or
    // not that works, and the add succeeds (0x410144 to 0x41014a, 0x406df8).
    Container &c = **there;
    c._file.clear();
    c._resources.clear();
    c._key.reset();
    c._archive.reset();
    c._folder.reset();
    if (loaded == Added::kAdded) {
        c._file = std::move(fresh->_file);
        c._resources = std::move(fresh->_resources);
        c._key = std::move(fresh->_key);
        c._archive = std::move(fresh->_archive);
        c._folder = std::move(fresh->_folder);
    }
    return Added::kLoadedAgain;
}

Resources::Added Resources::load(ContainerKind kind, std::string_view name, int flag, std::unique_ptr<Container> &out,
                                 std::string &why) const {
    auto c = std::make_unique<Container>(kind, std::string(name), kind == ContainerKind::kERF ? flag : 0);
    switch (kind) {
    case ContainerKind::kFolder: {
        // One that isn't there holds nothing, but is still added: its table
        // is made for the files listed, none too (0x40f0db).
        const std::string resolved = _aliases.resolve(name, kResourceTypeNone);
        c->_file = Aliases::folderIn(_gameFolder, resolved).value_or(std::filesystem::path());
        c->_folder = std::make_unique<GameFolder>();
        c->_folder->open(c->_file);
        for (const GameFolder::Entry &e : c->_folder->entries())
            c->_resources.push_back({e.resref, e.type});
        break;
    }
    case ContainerKind::kKey: {
        const std::string resolved = _aliases.resolve(name, kKeyType);
        const std::optional<std::filesystem::path> file = Aliases::fileIn(_gameFolder, resolved);
        if (!file) {
            why = std::string(name) + ": " + (resolved.empty() ? "no such alias" : resolved + " isn't there");
            return Added::kNotThere;
        }
        c->_file = *file;
        c->_key = std::make_unique<KeyArchive>();
        if (Error err = c->_key->open(*file)) {
            why = std::string(name) + ": " + err.message;
            return Added::kUnreadable;
        }
        // A key needs a BIF or a resource (0x40fb02 to 0x40fb0e).
        if (c->_key->key().bifs().empty() && c->_key->key().resources().empty()) {
            why = std::string(name) + ": " + file->generic_string() + " lists nothing";
            return Added::kEmpty;
        }
        for (const KeyFile::Resource &r : c->_key->key().resources())
            if (c->_key->find(r.resref, r.type) == &r)
                c->_resources.push_back({r.resref, r.type});
        break;
    }
    case ContainerKind::kERF:
    case ContainerKind::kRIM: {
        // The first file there is taken, and has to read (0x40f306 to
        // 0x40f5a9, 0x40e659).
        std::optional<std::filesystem::path> file;
        const char *signature = nullptr;
        std::string tried;
        const auto tryFile = [&](uint16_t type) {
            const std::string resolved = _aliases.resolve(name, type);
            tried += (tried.empty() ? "" : ", ") + resolved;
            if (!file && !resolved.empty())
                file = Aliases::fileIn(_gameFolder, resolved);
            return file.has_value();
        };
        if (kind == ContainerKind::kERF) {
            for (const ERFFile &f : kERFFiles) {
                if (tryFile(f.type)) {
                    signature = f.signature;
                    break;
                }
            }
        } else if (!tryFile(kRSVType)) {
            tryFile(kRIMType);
        }
        if (!file) {
            why = std::string(name) + ": none of " + tried + " is there";
            return Added::kNotThere;
        }
        c->_file = *file;
        if (kind == ContainerKind::kERF) {
            auto erf = std::make_unique<ERFArchive>();
            Error err = erf->open(*file);
            if (!err && erf->signature() != signature)
                err = Error::fail(file->generic_string() + " is " + erf->signature() + ", not " + signature);
            if (err) {
                why = std::string(name) + ": " + err.message;
                return Added::kUnreadable;
            }
            c->_archive = std::move(erf);
        } else {
            auto rim = std::make_unique<RIMArchive>();
            if (Error err = rim->open(*file)) {
                why = std::string(name) + ": " + err.message;
                return Added::kUnreadable;
            }
            c->_archive = std::move(rim);
        }
        // An archive of no resources isn't taken (0x40f621, 0x40f8c6): 14 of
        // the install's lip-sync MODs are such, nine modules' own among them.
        if (c->_archive->entries().empty()) {
            why = std::string(name) + ": " + file->generic_string() + " holds nothing";
            return Added::kEmpty;
        }
        for (const ResourceArchive::Entry &e : c->_archive->entries())
            if (c->_archive->find(e.resref, e.type) == &e)
                c->_resources.push_back({e.resref, e.type});
        break;
    }
    }
    out = std::move(c);
    return Added::kAdded;
}

bool Resources::remove(ContainerKind kind, std::string_view name) {
    std::vector<std::unique_ptr<Container>> &list = listOf(kind);
    const auto there = std::find_if(list.begin(), list.end(), [&](const auto &c) { return c->_name == name; });
    if (there == list.end())
        return false;
    list.erase(there);
    return true;
}

Error Resources::loadModule(std::string_view module) {
    // The loaded module's object is deleted first, the same module's too
    // (0x4b9088, 0x4b8e98), and its destructor takes its archives out
    // (0x4c62e0, 0x4c63f4). The new object's constructor then adds them
    // (0x4c7ee0, 0x4c822e); 0x4c8a90, called next with the same name,
    // does nothing (0x4c8b62).
    unloadModule();
    _module = module;
    const std::string m(module);
    std::string why;
    const auto added = [&](ContainerKind kind, const std::string &name, int flag) {
        const Added a = add(kind, name, flag, why);
        if (a != Added::kAdded && a != Added::kLoadedAgain)
            return false;
        const std::pair<ContainerKind, std::string> entry(kind, name);
        if (std::find(_moduleAdded.begin(), _moduleAdded.end(), entry) == _moduleAdded.end())
            _moduleAdded.push_back(entry);
        return true;
    };
    added(ContainerKind::kERF, "HD0:players", 2);
    added(ContainerKind::kERF, "LIPS:" + m + "_loc", 2);
    added(ContainerKind::kERF, "LIPS:localization", 2);

    // The worker (0x409340). An add that fails skips the rest, and the
    // program then looks for the module as an ERF in currentgame/ (0x4097bc,
    // 0x409933); Reluva fails the load.
    bool worked = true;
    if (has(m + "_a", kRIMType))
        worked = added(ContainerKind::kRIM, "RIMS:" + m + "_a", 0);
    if (worked && has(m + "_adx", kRIMType))
        worked = added(ContainerKind::kRIM, "RIMS:" + m + "_adx", 0);
    bool mod = false;
    if (worked) {
        // MODULES: is a folder only while the MOD or the _s RIM is looked
        // for (0x4095ec, 0x40979f). Without it, the module's files aren't
        // found, which the adds below say.
        (void)addFolder("MODULES:");
        if (has(m, kMODType)) {
            mod = true;
            worked = added(ContainerKind::kERF, "MODULES:" + m, 2);
        } else if (has(m + "_s", kRIMType)) {
            worked = added(ContainerKind::kRIM, "MODULES:" + m + "_s", 0);
        }
        removeFolder("MODULES:");
    }
    // The game copies the module's file into currentgame/ and finds its RIM
    // there as CURRENTGAME:<module> (0x4b0f70, 0x4097b1 to 0x4098ca); a MOD
    // is what it copies when there is one (0x4b9200), and no RIM is then
    // found. Reluva reads modules/ where the copy came from, in its place.
    bool own = mod;
    if (worked && !mod) {
        (void)addFolder("MODULES:"); // the RIM's add says if it's missing
        if (has(m, kRSVType) || has(m, kRIMType))
            own = worked = added(ContainerKind::kRIM, "MODULES:" + m, 0);
        removeFolder("MODULES:");
    }
    if (!worked || !own) {
        unloadModule();
        return Error::fail(worked ? m + " isn't a module: no " + m + ".mod or " + m + ".rim in modules/"
                                  : "module " + m + ": " + why);
    }
    return Error::success();
}

void Resources::unloadModule() {
    // The same names taken out again (0x4c3f40).
    for (const auto &[kind, name] : _moduleAdded)
        remove(kind, name);
    _moduleAdded.clear();
    _module.clear();
}

std::vector<const Container *> Resources::moduleContainers() const {
    std::vector<const Container *> out;
    walk([&](const Container &c) {
        for (const auto &[kind, name] : _moduleAdded)
            if (kind == c.kind() && name == c.name())
                out.push_back(&c);
        return false;
    });
    return out;
}

void Resources::setTextureQuality(int quality) {
    const int row = quality & 0xff;
    if (row == _textureRow)
        return;
    _textureRow = row;
    if (!_texturePacks) {
        std::vector<uint8_t> data;
        TwoDA table;
        if (read("texpacks", kTwoDAType, data) || table.parse(data))
            return;
        _texturePacks = std::move(table);
    }
    if (size_t(row) >= _texturePacks->rows())
        return;
    // The world's pack first, so the interface's is asked before it
    // (0x5edd10, 0x5edd5f).
    setPack(1, "TEXTUREPACKS:" + std::string(_texturePacks->cell(size_t(row), "Texture")));
    setPack(2, "TEXTUREPACKS:" + std::string(_texturePacks->cell(size_t(row), "Gui")));
}

void Resources::setPack(size_t slot, const std::string &name) {
    if (_packs[slot] == name)
        return;
    // The old pack has to come out before the new goes in (0x705840).
    if (!_packs[slot].empty()) {
        if (!removeERF(_packs[slot]))
            return;
        _packs[slot].clear();
    }
    std::string why;
    const Added a = add(ContainerKind::kERF, name, 2, why);
    if (a == Added::kAdded || a == Added::kLoadedAgain)
        _packs[slot] = name;
}

template<class Visit>
void Resources::walk(Visit visit) const {
    // The lookup asks no ERF of any other flag (0x4070d0).
    for (const auto &c : _folders)
        if (visit(*c))
            return;
    for (const auto &c : _erfs)
        if (c->_flag == 1 && visit(*c))
            return;
    for (const auto &c : _rims)
        if (visit(*c))
            return;
    for (const auto &c : _erfs)
        if (c->_flag == 2 && visit(*c))
            return;
    for (const auto &c : _keys)
        if (visit(*c))
            return;
}

const Container *Resources::find(std::string_view resref, uint16_t type) const {
    const std::string_view r = resrefOf(resref);
    const Container *found = nullptr;
    if (r.empty())
        return nullptr;
    walk([&](const Container &c) {
        if (c.has(r, type))
            found = &c;
        return found != nullptr;
    });
    return found;
}

const Container *Resources::find(std::string_view name) const {
    std::string resref;
    uint16_t type = 0;
    return parseResourceName(name, resref, type) ? find(resref, type) : nullptr;
}

Error Resources::read(std::string_view resref, uint16_t type, std::vector<uint8_t> &out) const {
    const Container *c = find(resref, type);
    if (!c)
        return Error::fail(resourceName(resref, type) + " isn't in any of the game's containers");
    return c->read(resrefOf(resref), type, out);
}

Error Resources::read(std::string_view name, std::vector<uint8_t> &out) const {
    std::string resref;
    uint16_t type = 0;
    if (!parseResourceName(name, resref, type))
        return Error::fail(std::string(name) + " isn't a resource's name");
    return read(resref, type, out);
}

std::vector<const Container *> Resources::containersWith(std::string_view resref, uint16_t type) const {
    const std::string_view r = resrefOf(resref);
    std::vector<const Container *> out;
    if (r.empty())
        return out;
    walk([&](const Container &c) {
        if (c.has(r, type))
            out.push_back(&c);
        return false;
    });
    return out;
}

std::vector<const Container *> Resources::containers() const {
    std::vector<const Container *> out;
    walk([&](const Container &c) {
        out.push_back(&c);
        return false;
    });
    return out;
}

std::string Resources::streamPath(Stream stream, std::string_view resref) {
    const std::string r = fs::toLower(resrefOf(resref));
    switch (stream) {
    case Stream::kMusic:
        return "HD0:STREAMMUSIC\\" + r;
    case Stream::kSound:
        return "HD0:STREAMSOUNDS\\" + r;
    case Stream::kVoice:
        break;
    }
    if (r.size() == kResRefSize && r[0] == 'n' && r[1] != '_')
        return "HD0:STREAMWAVES\\" + r.substr(1, 5) + "\\" + r.substr(6, 6) + "\\" + r;
    return "HD0:STREAMWAVES\\" + r;
}

std::optional<std::filesystem::path> Resources::streamFile(Stream stream, std::string_view resref,
                                                           uint16_t type) const {
    return Aliases::fileIn(_gameFolder, _aliases.resolve(streamPath(stream, resref), type));
}

std::optional<std::filesystem::path> Resources::movieFile(std::string_view name) const {
    // A name with a '.' is opened as it is, from the working folder, the
    // game's (0x405409 to 0x40542f).
    if (name.find('.') != std::string_view::npos)
        return Aliases::fileIn(_gameFolder, name);
    const std::string path =
        name.find(':') == std::string_view::npos ? "MOVIES:" + std::string(name) : std::string(name);
    return Aliases::fileIn(_gameFolder, _aliases.resolve(path, kBIKType));
}

std::optional<std::filesystem::path> Resources::talkTableFile() const {
    return Aliases::fileIn(_gameFolder, _aliases.resolve("HD0:DIALOG", kTLKType));
}

} // namespace reluva::odyssey::kotor
