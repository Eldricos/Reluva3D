// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Dear ImGui's hooks for a test engine, which its core calls as each
// control is drawn while a context's TestEngineHookItems is set. Built
// into the imgui library itself, so every program linking it has them;
// only the launcher's tests set the flag. Dear ImGui's own Test Engine,
// under a licence of its own, isn't used.

#include "gui/ui_items.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <mutex>
#include <utility>

namespace reluva::ui {

namespace {

// The controls drawn since the last takeItems, behind their lock.
struct Recorded {
    std::mutex mutex;
    std::vector<Item> items;
};

Recorded &recorded() {
    static Recorded r;
    return r;
}

Item *findItem(ImGuiID id) {
    std::vector<Item> &items = recorded().items;
    for (auto it = items.rbegin(); it != items.rend(); ++it)
        if (it->id == id)
            return &*it;
    return nullptr;
}

} // namespace

void recordItems(bool on) {
    if (ImGuiContext *ctx = ImGui::GetCurrentContext())
        ctx->TestEngineHookItems = on;
    std::lock_guard lock(recorded().mutex);
    recorded().items.clear();
}

std::vector<Item> takeItems() {
    std::lock_guard lock(recorded().mutex);
    return std::exchange(recorded().items, {});
}

std::string shownLabel(const std::string &label) {
    return label.substr(0, label.find("##"));
}

uint32_t itemId(const std::vector<std::variant<std::string, int>> &path) {
    // A window's id is its title's hash; each part after, seeded with the
    // last, a number by its bytes as PushID(int) hashes it.
    ImGuiID id = 0;
    for (const auto &part : path) {
        if (const auto *text = std::get_if<std::string>(&part))
            id = ImHashStr(text->c_str(), text->size(), id);
        else
            id = ImHashData(&std::get<int>(part), sizeof(int), id);
    }
    return id;
}

} // namespace reluva::ui

// The hooks' names and signatures are Dear ImGui's (imgui_internal.h).
// NOLINTBEGIN(readability-identifier-naming)
void ImGuiTestEngineHook_ItemAdd(ImGuiContext *, ImGuiID id, const ImRect &bb, const ImGuiLastItemData *data) {
    using namespace reluva::ui;
    std::lock_guard lock(recorded().mutex);
    Item item;
    item.id = id;
    item.x0 = bb.Min.x;
    item.y0 = bb.Min.y;
    item.x1 = bb.Max.x;
    item.y1 = bb.Max.y;
    item.disabled = data && (data->ItemFlags & ImGuiItemFlags_Disabled);
    recorded().items.push_back(std::move(item));
}

void ImGuiTestEngineHook_ItemInfo(ImGuiContext *, ImGuiID id, const char *label, ImGuiItemStatusFlags) {
    using namespace reluva::ui;
    std::lock_guard lock(recorded().mutex);
    if (Item *item = findItem(id); item && label)
        item->label = label;
}

void ImGuiTestEngineHook_Log(ImGuiContext *, const char *, ...) {
}

const char *ImGuiTestEngine_FindItemDebugLabel(ImGuiContext *, ImGuiID) {
    return nullptr;
}
// NOLINTEND(readability-identifier-naming)
