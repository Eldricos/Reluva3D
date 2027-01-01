// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/commands/held.h"

#include "engines/gamepp/formats/script_libraries.h"
#include "engines/gamepp/script/members.h"

namespace reluva::gamepp {

void HeldNumbers::collect(uint32_t type, std::set<uint32_t> &out, uint32_t at) {
    const uint32_t each = wordsOf(type);
    for (const ScriptObject *o : _machine.objects()) {
        const auto [it, first] = _slots.try_emplace({o->is, type});
        if (first)
            it->second = o->is->slotsOf(type);
        for (const ScriptSlot &s : it->second) {
            const bool many = s.kind == kArray || s.kind == kStructureArray;
            const uint32_t from = s.offset + (many ? 1 : 0);
            const uint32_t count = many ? o->data[s.offset] : 1;
            for (uint32_t i = from; i - from < size_t(count) * each && i + at < o->data.size(); i += each)
                out.insert(o->data[i + at]);
        }
    }
}

} // namespace reluva::gamepp
