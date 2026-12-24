// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A check that a file's tree is one.

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>
#include <vector>

namespace reluva {

/**
 * If nodes 0 to `count` - 1, as a file has them, can be walked down from any
 * of them without ending up at the same one again, or deeper than recursion
 * has room for. A damaged file's can't, and would hang or crash its reader.
 * @param children For a node's number, a container of its children's
 *        numbers; those that aren't nodes' are passed over.
 */
template<typename Children>
bool isTree(size_t count, Children &&children) {
    constexpr int32_t kDeepest = 16384;
    constexpr int32_t kOpen = -1;                // the walk is below it
    std::vector<int32_t> depth(count, 0);        // of what's below, itself counted; 0 before it's been to
    std::vector<std::pair<size_t, size_t>> path; // the nodes down to here, and each one's next child
    for (size_t root = 0; root < count; ++root) {
        if (depth[root])
            continue;
        depth[root] = kOpen;
        path.emplace_back(root, 0);
        while (!path.empty()) {
            auto &[node, next] = path.back();
            const auto below = children(node);
            if (next < std::size(below)) {
                const int64_t child = below[next++];
                if (child < 0 || uint64_t(child) >= count || depth[size_t(child)] > 0)
                    continue;
                if (depth[size_t(child)] == kOpen)
                    return false;
                depth[size_t(child)] = kOpen;
                path.emplace_back(size_t(child), 0);
                continue;
            }
            int32_t deepest = 0;
            for (const int64_t child : below)
                if (child >= 0 && uint64_t(child) < count)
                    deepest = std::max(deepest, depth[size_t(child)]);
            if (deepest >= kDeepest)
                return false;
            depth[node] = deepest + 1;
            path.pop_back();
        }
    }
    return true;
}

} // namespace reluva
