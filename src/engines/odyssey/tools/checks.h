// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the Odyssey engine's reluva-tool commands share: the install's
// archives as the archives command walks them, and the counts each
// format's check makes. Each format's text is formats/text.h's.

#include "engines/odyssey/formats/gff.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/formats/two_da.h"

#include "common/md5.h"
#include "graphics/gfx3d.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::odyssey::tools {

/** An archive file of an install, by its kind. */
struct InstallArchive {
    /** Which reader opens it. */
    enum class Kind { kKey, kERF, kRIM };
    Kind kind;
    std::filesystem::path path;
};

/**
 * The files of a folder of the install with an extension (".erf"), both
 * found with case ignored, in the order Windows lists them.
 */
std::vector<std::filesystem::path> filesIn(const std::filesystem::path &root, const char *folder,
                                           const char *extension);

/**
 * An install's archives, in the order the archives command reads them. The
 * key, `chitin.key`, comes first, left out if it isn't there; then
 * `TexturePacks/`' ERFs, `lips/`' MODs, `modules/`' and `rims/`' RIMs.
 */
std::vector<InstallArchive> installArchives(const std::filesystem::path &root);

/** What a tree holds, summed over the files checked, to compare with gff.md. */
struct GFFTotals {
    size_t structs = 0;
    size_t fields = 0;
    size_t byType[kGFFLastType + 1] = {};
    int deepest = 0; // below the root
    size_t longestList = 0;

    /** Adds a struct and what it holds, `depth` below the root. */
    void add(const GFFStruct &s, int depth);
};

/**
 * GFF files read, written back and read again, as `gff-check` does: each
 * counted by its kind, with those written byte for byte as they were, and
 * every failure.
 */
class GFFCheck {
public:
    /** A kind's files, and what they hold. */
    struct Count {
        size_t files = 0;
        size_t same = 0; // written byte for byte as they were
        size_t structs = 0;
        size_t fields = 0;
    };

    /**
     * Checks a file's bytes.
     * @return false if it didn't read; tree() then holds nothing of it.
     */
    bool check(const std::string &name, const std::vector<uint8_t> &data);

    /** The tree the last check() read. */
    const GFF &tree() const { return _tree; }
    /** The section the last file checked first differed in once written; nullptr if it didn't. */
    const char *differing() const { return _differing; }

    /** By kind ("UTC "), and over every file. */
    ///@{
    const std::map<std::string, Count> &byKind() const { return _byKind; }
    const GFFTotals &totals() const { return _totals; }
    ///@}
    /** How many written files first differ in each section. */
    const std::map<std::string, size_t> &differFirstIn() const { return _differFirstIn; }
    /** Each failure, naming the file. */
    const std::vector<std::string> &failures() const { return _failures; }
    /** Counts a file that couldn't be checked, with why. */
    void fail(const std::string &failure) { _failures.push_back(failure); }

private:
    GFF _tree;
    const char *_differing = nullptr;
    std::map<std::string, Count> _byKind;
    GFFTotals _totals;
    std::map<std::string, size_t> _differFirstIn;
    std::vector<std::string> _failures;
};

/** What 2DA tables hold, summed, to compare with 2da.md. */
struct TableCounts {
    int tables = 0;
    int binary = 0;
    int partedByNuls = 0;
    int numberedRows = 0;    // labelled 0 to one less than their count
    int stringsMismatch = 0; // the strings' field isn't the bytes after it
    int withDefault = 0;
    int failed = 0;
    uint64_t rows = 0;
    uint64_t columns = 0;
    uint64_t cells = 0;
    uint64_t emptyCells = 0;
    std::set<std::string> names;
    std::set<std::string> numberedNames;
    size_t mostRows = 0;
    size_t mostColumns = 0;
    size_t mostStrings = 0;
    std::string mostRowsName;
    std::string mostColumnsName;
    std::string mostStringsName;

    /** Adds a table read, by its name without its extension. */
    void add(const TwoDA &table, const std::string &name);
    /** Prints the counts, as `tables-check` does. */
    void print() const;
};

/** What a talk table holds, to compare with tlk.md. */
struct TalkTableCounts {
    /** Strings of one value of the flags. */
    struct Flags {
        int strings = 0;
        int withText = 0;
        int withSound = 0;
    };

    uint32_t strings = 0;
    int withText = 0;
    int withSound = 0;
    int soundLengths = 0; // not 0
    int variances = 0;    // not 0
    int found = 0;        // as the program's fetch finds them
    uint64_t textBytes = 0;
    uint64_t lineFeeds = 0;
    uint64_t high = 0; // bytes above 0x7f
    std::set<std::string> sounds;
    std::map<uint32_t, Flags> byFlags;

    /** Counts a table's every entry. */
    explicit TalkTableCounts(const TalkTable &tlk);
    /** Prints the counts, as `tables-check` does, under the table's name. */
    void print(const std::string &name, uint32_t language) const;
};

/**
 * A renderer that draws nothing: it counts what it's given to make and
 * draw, and its frames' overlays as a checksum, for the commands that run
 * the data viewer's 3D code or the game without a window.
 */
struct CountingRenderer : gfx::Renderer3D {
    size_t textures = 0;
    size_t meshes = 0;
    size_t vertices = 0;
    gfx::MeshId next = 0;
    size_t frames = 0;
    size_t draws = 0;
    Md5 overlays; ///< Every frame's overlay's pixels
    int frameW = 960;
    int frameH = 600;
    Error createTexture(int, int, const uint8_t *, const gfx::TextureParams &, gfx::TextureId &out) override {
        ++textures;
        out = gfx::TextureId(textures);
        return Error::success();
    }
    void destroyTexture(gfx::TextureId) override {}
    Error createMesh(const std::vector<gfx::Vertex> &v, const std::vector<uint32_t> &, gfx::MeshId &out) override {
        ++meshes;
        vertices += v.size();
        out = ++next;
        return Error::success();
    }
    Error createIndexedMesh(gfx::MeshId, const std::vector<uint32_t> &, gfx::MeshId &out) override {
        out = ++next;
        return Error::success();
    }
    Error setMeshIndices(gfx::MeshId, const std::vector<uint32_t> &) override { return Error::success(); }
    Error setMeshVertices(gfx::MeshId, const std::vector<gfx::Vertex> &) override { return Error::success(); }
    void destroyMesh(gfx::MeshId) override {}
    int width() const override { return frameW; }
    int height() const override { return frameH; }
    std::string deviceName() const override { return "counting"; }
    void beginFrame(const gfx::Mat4 &, const gfx::Vec3 &, Color) override {}
    void draw(const gfx::DrawCall &) override { ++draws; }
    void setView(const gfx::Mat4 &, const gfx::Vec3 &) override {}
    void setDynamicLights(const std::vector<gfx::DynamicLight> &) override {}
    void setViewport(int, int, int, int) override {}
    void setDepthRange(float) override {}
    void clearDepth() override {}
    bool hasStencil() const override { return false; }
    void setStencilMode(StencilMode) override {}
    void setMirrored(bool) override {}
    void setGamma(float) override {}
    void endFrame(const Surface *overlay) override {
        ++frames;
        if (overlay)
            overlays.update(overlay->pixels.data(), overlay->pixels.size());
    }
    void captureNextFrame() override {}
    bool takeCapture(std::vector<uint8_t> &) override { return false; }
};

} // namespace reluva::odyssey::tools
