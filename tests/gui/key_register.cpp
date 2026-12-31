// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The one register of setting keys (docs/expansion-plan.md's shared
// rules): a key a shared row uses (settings.h's) offers the same values
// wherever it's used, and so does a key an engine's games share, so one
// stored value means one thing to every game that reads it. Two engines'
// own rows may share a name for different things: each is stored for its
// own games, and renaming a stored key would lose players' values. And the Graphics
// page (launcher_parts::graphicsSettings) offers its drawing rows to exactly
// the games drawn through gfx::Renderer3D, and its Renderer row to the games
// with more than one renderer.
//
//   reluva-tests gui.unit.key_register

#include "engines/hosted_machine.h"
#include "engines/registry.h"
#include "gui/game_metadata.h"
#include "gui/launcher_parts.h"
#include "common/settings.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace reluva;

namespace {

// What a row lets a key hold: its choices' values, or a slider's steps.
std::set<std::string> values(const GameOption &row) {
    std::set<std::string> out;
    if (row.slider)
        for (int v = row.slider->lowest; v <= row.slider->highest; v += row.slider->step)
            out.insert(std::to_string(v));
    for (const auto &[value, shown] : row.choices)
        out.insert(value);
    return out;
}

void testOneMeaning(const std::filesystem::path &tmp) {
    struct Use {
        std::string who;
        std::string engine; // empty for a shared row
        std::set<std::string> values;
        bool slider = false;
    };
    std::map<std::string, std::vector<Use>> uses;
    const auto add = [&](const std::string &who, const std::string &engine, const std::vector<GameOption> &rows) {
        for (const GameOption &row : rows)
            if (!row.text && (row.slider || !row.choices.empty()))
                uses[row.key].push_back({who, engine, values(row), row.slider.has_value()});
    };
    add("shared", "", launcher_parts::sharedSettings());
    add("display profiles", "", launcher_parts::displayProfileRows());
    add("graphics", "", launcher_parts::graphicsSettings({true, true, true, 1, true}));
    add("machine", "", hostedMachineOptions(TimeStampCount::kByClock));
    for (const auto &[engineId, gameId] : metadata::games())
        if (const MetaEngine *engine = findEngine(engineId)) {
            add(engineId, engineId, engine->engineOptions());
            add(engineId + "/" + gameId, engineId, engine->options(gameId, tmp));
        }
    for (const auto &[key, list] : uses)
        for (const Use &a : list)
            for (const Use &b : list) {
                if (!a.engine.empty() && !b.engine.empty() && a.engine != b.engine)
                    continue;
                // A slider stands for a list's percentages: each of the list's is one of its steps.
                const bool fits = a.slider && !b.slider  ? std::includes(a.values.begin(), a.values.end(),
                                                                         b.values.begin(), b.values.end())
                                  : a.slider == b.slider ? a.values == b.values
                                                         : true;
                if (!fits)
                    test::fail(key + ": " + a.who + "'s values aren't " + b.who + "'s");
            }
}

void testGraphicsPage() {
    const std::set<std::string> drawn = {"age/mm2",  "awe/attwn", "awe/motoe", "idtech3/stvef",
                                         "nfs/nfs3", "sith/jk",   "sith/mots", "unreal/ds9fallen"};
    for (const auto &[engineId, gameId] : metadata::games())
        if (const MetaEngine *engine = findEngine(engineId)) {
            const std::string game = engineId + "/" + gameId;
            const GraphicsCapabilities caps = engine->graphicsCapabilities(gameId);
            const bool expected = drawn.count(game) != 0;
            if (caps.multisampling != expected || caps.textureQuality != expected || caps.renderScale != expected)
                test::fail(game + ": its Graphics page isn't as expected");
            // The texture rows without anisotropy where hosted Direct3D and
            // OpenGL draw on the processor's rasterizer.
            if (caps.textureDetail != (engineId == "windows"))
                test::fail(game + ": its texture rows aren't as expected");
            // Supersampled where hosted Direct3D draws on the GPU's compute rasterizer.
            if (caps.supersampling != (engineId == "legoisland"))
                test::fail(game + ": its supersampling isn't as expected");
            // Edge smoothing without multisampling where it knows what the GPU drew.
            if (caps.edgeSmoothing != (engineId == "legoisland"))
                test::fail(game + ": its edge smoothing isn't as expected");
            // 16-bit dithering where hosted Direct3D draws in 16 bits and the game asks.
            if (caps.dither != (engineId == "legoisland"))
                test::fail(game + ": its dithering isn't as expected");
            // Sharp 2D where the engine marks the game's flat pictures.
            if (caps.sharp2D != (game == "nfs/nfs3"))
                test::fail(game + ": its sharp 2D isn't as expected");
            // Drawn finer by default where the game's own row had it so.
            const bool finer = game == "sith/jk" || game == "sith/mots" || game == "nfs/nfs3";
            if (caps.defaultRenderScale != (finer ? 2 : 1))
                test::fail(game + ": its default render scale isn't as its own row had it");
        }
    CHECK(launcher_parts::graphicsSettings({}).empty());
    CHECK(launcher_parts::graphicsSettings({true, false}).size() == 2);
    CHECK(launcher_parts::graphicsSettings({true, true}).size() == 5);
    CHECK(launcher_parts::graphicsSettings({true, true, true}).size() == 6);
    CHECK(launcher_parts::graphicsSettings({true, true, true, 1, true}).size() == 7);
    // LEGO Island's: supersampling, edge smoothing on its own, and dithering.
    GraphicsCapabilities hosted;
    hosted.supersampling = hosted.edgeSmoothing = hosted.dither = true;
    const auto hostedRows = launcher_parts::graphicsSettings(hosted);
    CHECK(hostedRows.size() == 3 && hostedRows[0].key == settings::kEdgeSmoothing &&
          hostedRows[1].key == settings::kSupersampling && hostedRows[2].key == settings::kDither);
    for (const GameOption &row : hostedRows)
        CHECK(settings::graphics({{row.key, row.choices.front().first}}) == GraphicsOptions{});
    // NFS III's: the GPU's rows, then sharp 2D after edge smoothing.
    GraphicsCapabilities nfs3{true, true, true, 2};
    nfs3.sharp2D = true;
    const auto nfs3Rows = launcher_parts::graphicsSettings(nfs3);
    CHECK(nfs3Rows.size() == 7 && nfs3Rows[3].key == settings::kSharp2D);
    for (const GameOption &row : nfs3Rows)
        CHECK(settings::graphics({{row.key, row.choices.front().first}}) == GraphicsOptions{});
    GraphicsCapabilities detailOnly;
    detailOnly.textureDetail = true;
    const auto detailRows = launcher_parts::graphicsSettings(detailOnly);
    CHECK(detailRows.size() == 2 && detailRows[0].key == settings::kTextureFiltering &&
          detailRows[1].key == settings::kLodBias);
    // Each row's first choice is as the game: what an unset key reads as.
    for (const GameOption &row : launcher_parts::graphicsSettings({true, true, true, 1, true}))
        CHECK(settings::graphics({{row.key, row.choices.front().first}}) == GraphicsOptions{});
    // Jedi Knight's own row is the shared one now, its stored values kept.
    for (const char *v : {"off", "2", "4"}) {
        const auto rows = launcher_parts::graphicsSettings({true, false});
        CHECK(std::any_of(rows[0].choices.begin(), rows[0].choices.end(), [&](const auto &c) { return c.first == v; }));
    }
    // So are Jedi Knight's and NFS III's render scales, which were their Picture Size.
    for (const char *v : {"1", "2", "3", "4"}) {
        const auto rows = launcher_parts::graphicsSettings({false, false, true});
        CHECK(std::any_of(rows[0].choices.begin(), rows[0].choices.end(), [&](const auto &c) { return c.first == v; }));
        CHECK(settings::graphics({{rows[0].key, v}}).renderScale == std::atoi(v));
    }
}

// The Renderer row (GraphicsCapabilities::renderers), whose games offer
// different ones: first on the page, with two choices or more. Under
// settings::kRenderer a shared value is named as the register names it,
// and an engine's own value is that engine's alone, so a stored value
// means one renderer to every game that reads it.
void testRendererRow() {
    std::map<std::string, std::string> ownBy;
    std::set<std::string> offered;
    for (const auto &[engineId, gameId] : metadata::games())
        if (const MetaEngine *engine = findEngine(engineId)) {
            const std::string game = engineId + "/" + gameId;
            const GraphicsCapabilities caps = engine->graphicsCapabilities(gameId);
            const auto rows = launcher_parts::graphicsSettings(caps);
            const bool row = !rows.empty() && rows[0].label == "Renderer";
            if (row != (caps.renderers.size() >= 2))
                test::fail(game + ": its Renderer row isn't offered as its renderers say");
            if (row)
                offered.insert(game + " " + rows[0].key);
            std::set<std::string> seen;
            for (const GraphicsCapabilities::Renderer &r : caps.renderers) {
                if (!seen.insert(r.value).second)
                    test::fail(game + ": renderer " + r.value + " offered twice");
                const bool shared = settings::rendererLabel(r.value) != nullptr;
                if (caps.rendererKey == settings::kRenderer && shared && !r.label.empty())
                    test::fail(game + ": renderer " + r.value + " named its own way");
                if ((caps.rendererKey != settings::kRenderer || !shared) && r.label.empty())
                    test::fail(game + ": renderer " + r.value + " has no name");
                if (caps.rendererKey == settings::kRenderer && !shared &&
                    ownBy.emplace(r.value, engineId).first->second != engineId)
                    test::fail(game + ": renderer " + r.value + " is another engine's");
            }
        }
    // Of the engines built: a build of one engine alone has the others' rows
    // missing.
    const MetaEngine *nfs = findEngine("nfs");
    std::set<std::string> rowsExpected;
    if (findEngine("legoisland"))
        rowsExpected.insert("legoisland/legoisland device");
    if (nfs)
        rowsExpected.insert({"nfs/nfs2se renderer", "nfs/nfs3 renderer"});
    CHECK(offered == rowsExpected);
    CHECK(ownBy ==
          (nfs ? std::map<std::string, std::string>{{"voodoo2", "nfs"}} : std::map<std::string, std::string>{}));
    // NFS's values as stored before, named as the register names the shared ones.
    if (nfs) {
        const auto rows = launcher_parts::graphicsSettings(nfs->graphicsCapabilities("nfs3"));
        CHECK(rows[0].choices == (std::vector<std::pair<std::string, std::string>>{
                                     {"voodoo2", "Voodoo 2"}, {"direct3d", "Direct3D"}, {"glide", "Glide"}}));
        CHECK(rows[0].choiceTooltips.size() == 3);
        CHECK(launcher_parts::graphicsSettings(nfs->graphicsCapabilities("nfs2se"))[0].choices ==
              (std::vector<std::pair<std::string, std::string>>{{"software", "Software"}, {"glide", "Glide"}}));
    }
    // One renderer: no row, and no page for it alone.
    GraphicsCapabilities one;
    one.renderers = {{"direct3d", "", ""}};
    CHECK(launcher_parts::graphicsSettings(one).empty() && !one.any());
}

static const test::Suite kSuite("gui.unit.key_register",
                                {{"one meaning", testOneMeaning},
                                 {"graphics page", [](const std::filesystem::path &) { testGraphicsPage(); }},
                                 {"renderer row", [](const std::filesystem::path &) { testRendererRow(); }}});

} // namespace
