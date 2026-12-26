// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey command that loads every module's area as the
// data viewer's area page does (pages/area.h), with a renderer that only
// counts, so that the gate needs no window: each room, walkmesh, object,
// model and texture it finds, and each object posed once.

#include "devtools/tool.h"
#include "engines/odyssey/formats/talk_table.h"
#include "engines/odyssey/kotor/resources.h"
#include "engines/odyssey/pages/area.h"

#include "common/fs.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::tool;

// Takes what the pages make and counts it; draws nothing.
struct CountingRenderer : gfx::Renderer3D {
    size_t textures = 0;
    size_t meshes = 0;
    size_t vertices = 0;
    gfx::MeshId next = 0;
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
    int width() const override { return 960; }
    int height() const override { return 600; }
    std::string deviceName() const override { return "counting"; }
    void beginFrame(const gfx::Mat4 &, const gfx::Vec3 &, Color) override {}
    void draw(const gfx::DrawCall &) override {}
    void setView(const gfx::Mat4 &, const gfx::Vec3 &) override {}
    void setDynamicLights(const std::vector<gfx::DynamicLight> &) override {}
    void setViewport(int, int, int, int) override {}
    void setDepthRange(float) override {}
    void clearDepth() override {}
    bool hasStencil() const override { return false; }
    void setStencilMode(StencilMode) override {}
    void setMirrored(bool) override {}
    void setGamma(float) override {}
    void endFrame(const Surface *) override {}
    void captureNextFrame() override {}
    bool takeCapture(std::vector<uint8_t> &) override { return false; }
};

int cmdAreas(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool odyssey areas <game folder> [-problems]\n");
        return 2;
    }
    const std::filesystem::path root = argv[2];
    const bool showProblems = argc > 3 && std::strcmp(argv[3], "-problems") == 0;
    std::string ini;
    if (const std::optional<std::filesystem::path> p = fs::findFile(root, "swkotor.ini")) {
        std::ifstream in(*p, std::ios::binary);
        ini.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    odyssey::kotor::Resources resources;
    if (Error err = resources.open(root, ini)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    odyssey::TalkTable talk;
    const std::optional<std::filesystem::path> tlk = fs::findFile(root, "dialog.tlk");
    const bool haveTalk = tlk && !talk.open(*tlk);

    CountingRenderer renderer;
    odyssey::TextureCache textures(resources, renderer);
    const std::vector<std::string> modules = odyssey::modulesIn(root);
    size_t failures = 0;
    size_t rooms = 0;
    size_t placed = 0;
    size_t walkFaces = 0;
    size_t models = 0;
    size_t missingModels = 0;
    size_t problems = 0;
    for (const std::string &module : modules) {
        odyssey::Area area(resources, haveTalk ? &talk : nullptr);
        textures.release();
        area.load(module, renderer, textures);
        if (!area.error().empty()) {
            ++failures;
            std::printf("%s: %s\n", module.c_str(), area.error().c_str());
            resources.unloadModule();
            continue;
        }
        size_t faces = 0;
        for (const auto &w : area.walkmeshes())
            faces += w.faces;
        size_t roomless = 0;
        for (const auto &r : area.rooms())
            roomless += r.model == nullptr;
        // Posed as the page first shows them, to run each animation's keys
        // and each skin.
        for (const auto &p : area.placed()) {
            p.model->pose(p.animation, 0.5f);
            if (p.head)
                p.head->pose(p.head->findAnimation("pause1"), 0.5f);
        }
        std::printf("%s: area %s, %zu rooms (%zu with no model), %zu walkmeshes of %zu faces, %zu objects, "
                    "%zu models (%zu not read), %zu textures not found, %zu problems\n",
                    module.c_str(), area.area().c_str(), area.rooms().size(), roomless, area.walkmeshes().size(), faces,
                    area.placed().size(), area.models().size(), area.modelsMissing(), textures.missing(),
                    area.problems().size());
        if (showProblems) {
            for (const std::string &p : area.problems())
                std::printf("  %s\n", p.c_str());
            for (const std::string &t : textures.missingNames())
                std::printf("  texture %s isn't found\n", t.c_str());
        }
        rooms += area.rooms().size();
        placed += area.placed().size();
        walkFaces += faces;
        models += area.models().size();
        missingModels += area.modelsMissing();
        problems += area.problems().size();
        area.release();
        resources.unloadModule();
    }
    std::printf("areas: %zu modules, %zu rooms, %zu walkmesh faces, %zu objects, %zu models (%zu not read), %zu "
                "problems; %zu failures\n",
                modules.size(), rooms, walkFaces, placed, models, missingModels, problems, failures);
    return failures ? 1 : 0;
}

const Commands kCommands("odyssey",
                         {
                             {"areas", "<game folder> [-problems]",
                              "load every module's area as the data viewer's area page does, with its rooms, "
                              "walkmeshes and objects; -problems lists what each left out",
                              cmdAreas},
                         });

} // namespace
