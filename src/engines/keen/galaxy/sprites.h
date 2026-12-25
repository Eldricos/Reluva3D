// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What is shown over a level's tiles. See
// docs/engines/keen/systems/galaxy-steps.md#the-picture.

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::keen::galaxy {

/** What's shown over what. Front tiles that hide things are drawn before kTop. */
enum class Layer : uint8_t { kBack, kMiddle, kFront, kTop };
constexpr int kLayers = 4;

/** A place in Sprites for one thing; it shows nothing until something is put there. */
struct SpriteHandle {
    int id = -1;
};

/** What's shown, each until it's moved or taken away. */
class Sprites {
public:
    /** Something shown. */
    struct Shown {
        // Of the picture's top left corner in the level, in pixels.
        int x = 0;
        int y = 0;
        int picture = 0; ///< In Graphics::sprites.
        bool white = false;
    };

    /** Shows a picture, or moves the one shown. New ones come under the others of their layer. */
    void put(SpriteHandle &handle, const Shown &shown, Layer layer);
    /** Takes one away, if it is shown. */
    void erase(SpriteHandle &handle);
    /** Takes them all away. */
    void clear();

    /** What's shown in a layer, in the order it's drawn. */
    std::vector<const Shown *> in(Layer layer) const;

private:
    struct Entry {
        Shown shown;
        Layer layer = Layer::kBack;
    };
    void leave(int id);

    std::vector<Entry> _entries;
    std::vector<int> _free;
    std::array<std::vector<int>, kLayers> _order;
};

} // namespace reluva::keen::galaxy
