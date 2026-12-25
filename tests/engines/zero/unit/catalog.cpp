// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: the catalog of a game's files, on files made here.

#include "engines/zero/formats/catalog.h"

#include "tests/engines/zero/unit/chunks.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>

using namespace reluva;
using namespace reluva::zero;
using namespace reluva::zero::testing;

namespace {

void write(const std::filesystem::path &path, const Data &data) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
}

Data named(uint32_t kind, const std::string &name, uint8_t mark) {
    return chunk(kind, join({chunk(tag("NAME"), text(name)), chunk(tag("BODY"), {mark})}));
}

Data file(const Data &chunks) {
    return chunk(tag("ucfb"), chunks);
}

void testCatalog(const std::filesystem::path &dir) {
    const Data nested = named(tag("tex_"), "Sand", 2);
    write(dir / "NAB/one.lvl",
          file(join(
              {named(tag("tex_"), "sand", 1), chunk(tag("lvl_"), join({u32s({5, uint32_t(nested.size())}), nested})),
               chunk(tag("entc"), join({chunk(tag("BASE"), text("prop")), chunk(tag("TYPE"), text("crate"))})),
               chunk(tag("prim"), join({chunk(tag("INFO"), text("crate")), chunk(tag("NAME"), text("p_side"))}))})));
    write(dir / "NAB/two.lvl", file(named(tag("tex_"), "sky", 3)));
    write(dir / "TAT/three.LVL", file(named(tag("tex_"), "sand", 4)));
    write(dir / "TAT/bad.lvl", {1, 2, 3});
    write(dir / "TAT/other.txt", {1, 2, 3});

    Catalog catalog;
    CHECK(!catalog.open(dir));
    if (catalog.files().empty())
        return;
    CHECK(catalog.files().size() == 4);
    if (!(catalog.files().size() == 4))
        return;
    CHECK(catalog.files()[0] == std::string("NAB/one.lvl"));
    CHECK(catalog.problems().size() == size_t(1));
    CHECK(catalog.entries().size() == size_t(6)); // the nested level's own aside

    const auto markOf = [&](const char *name, size_t from) {
        const CatalogEntry *entry = catalog.find(tag("tex_"), name, from);
        LoadedChunk loaded;
        UcfbChunk body;
        if (!entry || catalog.load(*entry, loaded) || !findChunk(loaded.chunk(), tag("BODY"), body))
            return 0;
        return int(body.data[0]);
    };
    CHECK(markOf("SAND", 0) == 1); // its own file's first
    CHECK(markOf("sand", 1) == 1); // then its folder's
    CHECK(markOf("sand", 3) == 4);
    CHECK(markOf("sky", 3) == 3); // then any
    CHECK(markOf("sea", 0) == 0);
    CHECK(catalog.find(tag("entc"), "crate", 0) != nullptr);
    CHECK(catalog.find(tag("prim"), "crate", 0) != nullptr); // by its model, not its first shape
    CHECK(catalog.find(tag("prim"), "p_side", 0) == nullptr);
    CHECK(bool(catalog.open(dir / "none")));
}

const test::Suite kSuite("zero.unit.catalog", {
                                                  {"catalog", testCatalog},
                                              });

} // namespace
