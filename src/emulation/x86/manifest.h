// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace reluva::x86 {

/** An assembly a side-by-side manifest depends on, by its identity's attributes. */
struct ManifestDependency {
    std::string name; // e.g. Microsoft.VC80.CRT
    std::string version;
};

/**
 * The assemblies an application's manifest (an RT_MANIFEST resource, or a
 * .manifest file) names in its <dependentAssembly> elements, in order.
 * Returns false if it isn't a manifest: no <assembly> element.
 */
bool manifestDependencies(std::string_view xml, std::vector<ManifestDependency> &out);

} // namespace reluva::x86
