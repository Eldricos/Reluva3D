// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "engines/odyssey/formats/two_da.h"
#include "engines/odyssey/kotor/aliases.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::odyssey {
class KeyArchive;
class ResourceArchive;
} // namespace reluva::odyssey

namespace reluva::odyssey::kotor {

class GameFolder;

/** A container's kind, numbered as the program numbers them (0x406cc0). */
enum class ContainerKind {
    kKey = 1,    // a key with its BIFs
    kFolder = 2, // loose files
    kERF = 3,    // an ERF, MOD, SAV, NWM or HAK
    kRIM = 4,
};

/** A kind's name for messages: "key", "folder", "erf", "rim". */
const char *containerKindName(ContainerKind kind);

/**
 * A container the game searches for resources: a key, a folder, an
 * ERF-kind archive or a RIM, added by its name in the program's form
 * (`MODULES:end_m01aa`). Its resources are matched by resref and type,
 * case ignored; of two of one resref and type in it, the first stays.
 */
class Container {
public:
    /** A resource it holds. */
    struct Resource {
        std::string resref; // as stored, in its case
        uint16_t type = 0;
    };

    /** An empty one; Resources fills it. @param flag An ERF's, 1 or 2; 0 for the others. */
    Container(ContainerKind kind, std::string name, int flag);
    ~Container();
    Container(const Container &) = delete;
    Container &operator=(const Container &) = delete;

    /** Its kind. */
    ContainerKind kind() const { return _kind; }
    /** The name it was added by, as the program spells it. */
    const std::string &name() const { return _name; }
    /** An ERF's flag, 1 or 2, as it was first added; 0 for the others. */
    int flag() const { return _flag; }
    /**
     * The file or folder it was read from; empty for a folder that isn't
     * there, which holds nothing.
     */
    const std::filesystem::path &file() const { return _file; }

    /** Every resource it holds, once each, in its own order. */
    const std::vector<Resource> &resources() const { return _resources; }
    /**
     * Whether it holds that resref and type, the resref cut to a NUL and
     * to 16 and its case ignored, as Resources::find() matches it.
     */
    bool has(std::string_view resref, uint16_t type) const;
    /** A resource's bytes, matched as has() does; fails if it hasn't it, or it doesn't read. */
    Error read(std::string_view resref, uint16_t type, std::vector<uint8_t> &out) const;
    /**
     * The file a resource of it is read from, matched as has() does: a
     * key's BIF, else file(); empty if it hasn't it.
     */
    std::filesystem::path fileOf(std::string_view resref, uint16_t type) const;
    /** Its resources as an archive, by resourceName()'s names. */
    const Archive &archive() const;

private:
    friend class Resources;

    ContainerKind _kind;
    std::string _name;
    int _flag = 0;
    std::filesystem::path _file;
    std::vector<Resource> _resources;
    std::unique_ptr<KeyArchive> _key;
    std::unique_ptr<ResourceArchive> _archive;
    std::unique_ptr<GameFolder> _folder;
};

/**
 * The game's resources, found as its program finds them: in containers
 * asked by kind (folders, ERFs of flag 1, RIMs, ERFs of flag 2, keys),
 * the last added of each kind first, the first that has a resref and type
 * giving it (0x4070d0). Opened from a game's folder as the program starts
 * (0x5f4b58 to 0x5f5170), with the world's and the interface's texture
 * packs that Texture Quality picks; then a module's archives added and
 * taken out again. See
 * `docs/engines/odyssey/games/kotor/formats/resources.md#behaviour`.
 *
 * Its containers' tables are read when they're added; resources are read
 * from their files when asked for. Const methods may be called from
 * several threads at once.
 */
class Resources {
public:
    Resources();
    ~Resources();
    Resources(const Resources &) = delete;
    Resources &operator=(const Resources &) = delete;

    /**
     * Opens a game's folder as the program starts up (0x5f4b58 to
     * 0x5f5170). That's the aliases from the ini's `[Alias]`, the folders,
     * `chitin.key`, `rims/global.rim` and the texture packs that
     * `[Graphics Options]` `Texture Quality` picks.
     * @param iniText `swkotor.ini`'s text, wherever it's kept; "" for none,
     *        which takes every default.
     * @return An error if the key isn't there, doesn't read or lists
     *         nothing; what's in problems() doesn't fail it.
     */
    Error open(const std::filesystem::path &gameFolder, std::string_view iniText);

    /** The folder it was opened on. */
    const std::filesystem::path &gameFolder() const { return _gameFolder; }
    /** The aliases the ini and the defaults gave. */
    const Aliases &aliases() const { return _aliases; }
    /**
     * Each container that was found but didn't read, with why: the game
     * leaves a new one out, and leaves one added again in its place
     * holding nothing, as Reluva does.
     */
    const std::vector<std::string> &problems() const { return _problems; }

    /**
     * Adds a container by its name in the program's form, at the head of
     * its kind (0x408680, 0x4086a0, 0x408640, 0x408660). A name already in
     * its kind's list is read again where it is, keeping its place and its
     * flag (0x4100c0). A folder that isn't there is added, holding nothing.
     * A key is `<name>.key`; an ERF the first of `<name>` with `.nwm`,
     * `.mod`, `.sav`, `.erf` and `.hak` there, with its signature; a RIM
     * `<name>.rsv`, else `<name>.rim`. An archive of no resources, or a
     * key of no BIF and no resource, isn't taken. An ERF's flag of 1 asks
     * it before the RIMs, 2 after.
     * @return An error, adding nothing, if the file isn't there, doesn't
     *         read or holds nothing. One read again always succeeds, as the
     *         program's does, holding nothing if its file didn't read.
     */
    ///@{
    Error addKey(std::string_view name);
    Error addFolder(std::string_view name);
    Error addERF(std::string_view name, int flag);
    Error addRIM(std::string_view name);
    ///@}
    /**
     * Takes the container of that name, exactly, out of its kind's list.
     * @return false if the list hasn't it.
     */
    ///@{
    bool removeKey(std::string_view name);
    bool removeFolder(std::string_view name);
    bool removeERF(std::string_view name);
    bool removeRIM(std::string_view name);
    ///@}

    /**
     * Adds a module's archives, as loading it does (0x4c3bc0, 0x409340),
     * after taking out the loaded module's, even when it's the same one:
     * the game deletes the loaded module's object, whose destructor takes
     * its archives out, before it makes the new one, whose constructor adds
     * them (0x4b9088, 0x4c63f4, 0x4c822e). So a module loaded again has its
     * archives at the heads of their kinds again.
     *
     * They are `HD0:players`, `LIPS:<module>_loc` and `LIPS:localization`;
     * `RIMS:<module>_a` and `RIMS:<module>_adx` if there are such RIMs;
     * `MODULES:<module>` if there's such a MOD, else `MODULES:<module>_s`;
     * then the module's own RIM. The game copies that one into
     * `currentgame/` and reads it from there; Reluva reads
     * `modules/<module>.rim` where it lies, at the place in the order the
     * copy has. Saved games aren't read yet.
     * @return An error, with no module loaded, if it has no MOD and no
     *         RIM of its own, or one of its RIMs or its MOD doesn't read or
     *         holds nothing. Its `players` and lip-sync archives needn't be
     *         there (0x4c3c69, 0x4c3e05, 0x4c3e2a).
     */
    Error loadModule(std::string_view module);
    /** Takes the module's archives out again (0x4c3f40); nothing if none is loaded. */
    void unloadModule();
    /** The module loaded, as it was asked for; "" for none. */
    const std::string &module() const { return _module; }
    /** The containers the module added, in the order they're asked. */
    std::vector<const Container *> moduleContainers() const;

    /**
     * Picks the texture packs of a row of the packs' table, as the graphics
     * options do (0x5ea1a0, 0x5edaf0). The table is `texpacks.2da`; the
     * value's low byte is the row, and a row past the table's adds no
     * pack. A changed world pack goes to the head of the ERFs of flag 2;
     * one that's the same is left where it is (0x706100).
     */
    void setTextureQuality(int quality);
    /**
     * The packs in use, as the program names them (`TEXTUREPACKS:swpc_tex_tpa`):
     * the world's and the interface's; "" for none.
     */
    ///@{
    const std::string &worldPack() const { return _packs[1]; }
    const std::string &interfacePack() const { return _packs[2]; }
    ///@}

    /**
     * The container a resource is read from: the first in the order asked
     * that has it, the resref cut to 16 and its case ignored; nullptr if
     * none has it, or the resref is empty. By name, `<resref>.<extension>`
     * as resourceName() writes it.
     */
    ///@{
    const Container *find(std::string_view resref, uint16_t type) const;
    const Container *find(std::string_view name) const;
    ///@}
    /** Whether any container has it. */
    ///@{
    bool has(std::string_view resref, uint16_t type) const { return find(resref, type) != nullptr; }
    bool has(std::string_view name) const { return find(name) != nullptr; }
    ///@}
    /** A resource's bytes, from the container find() gives; fails if none has it. */
    ///@{
    Error read(std::string_view resref, uint16_t type, std::vector<uint8_t> &out) const;
    Error read(std::string_view name, std::vector<uint8_t> &out) const;
    ///@}
    /** Every container that has it, in the order they're asked: find()'s first. */
    std::vector<const Container *> containersWith(std::string_view resref, uint16_t type) const;
    /** Every container, in the order they're asked. */
    std::vector<const Container *> containers() const;

    /** What a sound stream is: where the program looks for it. */
    enum class Stream { kMusic, kVoice, kSound };
    /**
     * Where the program opens a stream, by its path rather than through the
     * containers (0x5d95e0): `HD0:STREAMMUSIC\<resref>`,
     * `HD0:STREAMSOUNDS\<resref>`, and `HD0:STREAMWAVES\<resref>` for a
     * voice, or for one of 16 characters starting `n` whose second isn't
     * `_`, `HD0:STREAMWAVES\<2 to 6>\<7 to 12>\<resref>` (characters
     * counted from 1). The resref is cut to 16 and in lower case.
     */
    static std::string streamPath(Stream stream, std::string_view resref);
    /**
     * A stream's file in the game's folder, its path resolved through the
     * aliases with the type's extension.
     * @return nullopt if there's none.
     */
    std::optional<std::filesystem::path> streamFile(Stream stream, std::string_view resref,
                                                    uint16_t type = kWAVType) const;
    /**
     * A film's file; nullopt if there's none. A name with a `.` is a path
     * from the game's folder, taken as it is, with no alias and no
     * extension (0x405409 to 0x40542f). Any other is `MOVIES:<name>.bik`,
     * or `<name>.bik` resolved if it has a `:` (0x405436 to 0x40547e).
     */
    std::optional<std::filesystem::path> movieFile(std::string_view name) const;
    /** The string table's file (0x5f502f), `HD0:DIALOG` as a TLK; nullopt if there's none. */
    std::optional<std::filesystem::path> talkTableFile() const;

    /** The type a stream is opened with unless another is given: WAV. */
    static constexpr uint16_t kWAVType = 4;

private:
    // kEmpty: it reads, but holds nothing, which the game takes as a failure.
    enum class Added { kAdded, kLoadedAgain, kNotThere, kUnreadable, kEmpty };

    Added add(ContainerKind kind, std::string_view name, int flag, std::string &why);
    Added load(ContainerKind kind, std::string_view name, int flag, std::unique_ptr<Container> &out,
               std::string &why) const;
    bool remove(ContainerKind kind, std::string_view name);
    std::vector<std::unique_ptr<Container>> &listOf(ContainerKind kind);
    // Calls `visit` on each container in the order asked until it returns true.
    template<class Visit>
    void walk(Visit visit) const;
    void setPack(size_t slot, const std::string &name);

    std::filesystem::path _gameFolder;
    Aliases _aliases;
    std::vector<std::string> _problems;
    // Each kind's list, the head first: the program's +0x10 to +0x1c.
    std::vector<std::unique_ptr<Container>> _keys;
    std::vector<std::unique_ptr<Container>> _folders;
    std::vector<std::unique_ptr<Container>> _erfs;
    std::vector<std::unique_ptr<Container>> _rims;
    std::string _module;
    std::vector<std::pair<ContainerKind, std::string>> _moduleAdded;
    // Texture Quality's row, 0xff before the first (0x5f8668), and the
    // names in the program's four slots, of which 1 and 2 are used
    // (0x82ade8).
    int _textureRow = 0xff;
    std::array<std::string, 4> _packs;
    // texpacks.2da, kept once read: the program asks the copy its table of
    // 2DAs loads (0x5c1ca1), else reads it again (0x5edb72 to 0x5edbc5).
    std::optional<TwoDA> _texturePacks;
};

} // namespace reluva::odyssey::kotor
