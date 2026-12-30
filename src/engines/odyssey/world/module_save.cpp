// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/world/module_save.h"

#include "common/fs.h"

#include <charconv>

namespace reluva::odyssey {

namespace {

std::optional<int> number(const TwoDA &table, size_t row, std::string_view column) {
    if (table.columnIndex(column) < 0)
        return std::nullopt;
    const std::string_view text = table.cell(row, column);
    int value = 0;
    const auto [end, err] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || err != std::errc() || end != text.data() + text.size())
        return std::nullopt;
    return value;
}

} // namespace

ModuleSaveRow moduleSaveRow(const TwoDA &table, std::string_view module) {
    ModuleSaveRow row;
    const int at = table.rowIndex(module);
    if (at < 0)
        return row;
    if (const std::optional<int> include = number(table, size_t(at), "IncludeInSave"))
        row.include = *include != 0;
    row.group = number(table, size_t(at), "SaveGroup");
    row.dropsGroup = number(table, size_t(at), "DeleteSaveGroupOnEnter");
    return row;
}

void dropSaveGroup(const TwoDA &table, int group, std::map<std::string, World::ModuleState> &modules) {
    if (table.columnIndex("ModuleName") < 0)
        return;
    for (size_t row = 0; row < table.rows(); ++row)
        if (number(table, row, "SaveGroup") == group)
            modules.erase(fs::toLower(std::string(table.cell(row, "ModuleName"))));
}

} // namespace reluva::odyssey
