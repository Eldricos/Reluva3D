// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/models.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::zero {

/** A path of a map's, by name: where soldiers come from, a map's edge. */
struct MapPath {
    struct Node {
        gfx::Vec3 place{};
        float yaw = 0; ///< Which way it faces: 0 along +z, a quarter turn along +x.
    };
    std::string name;
    std::vector<Node> nodes;
};

/** Reads a "PATH" chunk, adding its paths to `out`. */
Error readPaths(const UcfbChunk &chunk, std::vector<MapPath> &out);

/** How big what goes along a route is, as plans and barriers tell them apart; each a bit of their flags. */
enum class MoverSize : uint8_t { kSoldier, kHover, kSmall, kMedium, kHuge };
constexpr size_t kMoverSizes = 5;

/**
 * A "plan" chunk: open places on a map, the ways between them, and which
 * way to go from each to each other
 * (docs/engines/zero/games/swbf/formats/routes.md).
 */
class RoutePlan {
public:
    struct Hub {
        std::string name;
        gfx::Vec3 place{};
        float radius = 0;
        std::vector<int> ways; ///< The connections that meet here.
    };
    struct Connection {
        std::string name;
        int from = 0;
        int to = 0;
        uint32_t flags = 0; ///< A bit for each size that can use it.

        /** The hub at its other end. */
        int other(int hub) const { return hub == from ? to : from; }
        bool isFor(MoverSize size) const { return (flags >> int(size) & 1) != 0; }
    };
    /** One of the ways to go on by, and how often it's taken: of 31. */
    struct Choice {
        int connection = 0;
        int share = 0;
    };

    /** Reads the chunk, in place of what it had. */
    Error read(const UcfbChunk &chunk);

    const std::vector<Hub> &hubs() const { return _hubs; }
    const std::vector<Connection> &connections() const { return _connections; }
    /** The ways on from a hub towards another; none if there's no way there. */
    std::vector<Choice> choices(int from, int to, MoverSize size) const;

private:
    std::vector<Hub> _hubs;
    std::vector<Connection> _connections;
    std::vector<uint32_t> _next; // by hub, size, and the hub to go to
    size_t _sizes = 0;
};

} // namespace reluva::zero
