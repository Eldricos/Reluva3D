// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: the classes' property names.

#include "engines/zero/formats/property_names.h"
#include "engines/zero/formats/ucfb.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::zero;

namespace {

// No name is there twice, and each is found by its hash.
void testTable() {
    const std::vector<PropertyName> &names = propertyNames();
    CHECK(!names.empty());
    for (size_t i = 0; i < names.size(); ++i) {
        if (i && names[i - 1].hash >= names[i].hash)
            test::fail(std::string(names[i].name) + ": is there twice, or shares its hash");
        if (names[i].hash != hashName(names[i].name) || findPropertyName(names[i].hash) != &names[i])
            test::fail(std::string(names[i].name) + ": isn't found by its hash");
    }
    CHECK(!findPropertyName(hashName("no such property")));
}

void testSources() {
    const auto source = [](const char *name) {
        const PropertyName *found = findPropertyName(hashName(name));
        CHECK(found);
        return found ? found->source : NameSource::kDocumented;
    };
    CHECK(source("geometryname") == NameSource::kDocumented);
    CHECK(source("RoundsPerClip") == NameSource::kFitted);
    CHECK(source("AimerYawLimts") == NameSource::kMisspelt);
    CHECK(source("\\\\ChunkPhysics") == NameSource::kMarkedOut);
}

} // namespace

static const reluva::test::Suite kSuite("zero.unit.names",
                                        {
                                            {"table", [](const std::filesystem::path &) { testTable(); }},
                                            {"sources", [](const std::filesystem::path &) { testSources(); }},
                                        });
