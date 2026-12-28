// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"
#include "emulation/dos/caller.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace reluva::dos {

/**
 * An expanded memory manager, as LIM EMS 4.0's (docs/common/dos/ems.md):
 * 16K pages of memory of its own, given out by handle and mapped into a
 * 64K frame's four pages for the program to reach, on interrupt 67h.
 * The frame is real memory: a page mapped is copied in, and back when it
 * leaves the frame or the manager reads it.
 */
class Ems {
public:
    struct Settings {
        uint32_t pages = 0;      // of 16K
        uint16_t frame = 0xe000; // the frame's segment
        int handles = 255;       // handle 0, the system's, among them *(published)*
    };
    static constexpr uint32_t kPageBytes = 0x4000;
    static constexpr int kPhysicalPages = 4;

    explicit Ems(const Settings &settings);

    /** Sees to interrupt 67h: AH the function, AH the status after. */
    void interrupt(Caller &cpu);
    /** Called with a function's AX that isn't supported: AH 84h, or 8Fh for a subfunction. */
    std::function<void(uint16_t ax)> onUnsupported;

    uint32_t freePages() const;

    /** Its state, saved or loaded: its pages, handles and the frame's map. */
    void sync(SavedState &s);

private:
    struct Handle {
        bool used = false;
        std::vector<uint32_t> pages; // into the store
        std::array<char, 8> name{};
        // 47h's map, saved.
        std::optional<std::array<std::pair<int, int>, kPhysicalPages>> saved;
    };
    using Map = std::array<std::pair<int, int>, kPhysicalPages>; // each page's handle and logical page, -1 none

    uint8_t function(Caller &cpu, uint8_t ah, uint8_t al);
    uint8_t map(Caller &cpu, int physical, uint16_t handle, uint16_t logical);
    void setMap(Caller &cpu, const Map &map);
    void flush(Caller &cpu);
    void reload(Caller &cpu);
    std::span<uint8_t> window(Caller &cpu, int physical) const;
    uint8_t *storeAt(const Handle &h, uint32_t logical);
    int allocate(uint32_t pages, uint8_t &error);
    uint8_t reallocate(uint16_t handle, uint32_t pages);
    uint8_t moveRegion(Caller &cpu, bool exchange);
    Handle *handle(uint16_t h);

    Settings _settings;
    std::vector<uint8_t> _store;
    std::vector<bool> _taken; // each store page's
    std::vector<Handle> _handles;
    Map _map;
};

} // namespace reluva::dos
