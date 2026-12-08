// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"

#include <map>

namespace reluva {

/**
 * Read-only loose mod resources. Rejects symlinks and ambiguous names;
 * rechecks paths on reads. Not a sandbox against concurrent file changes.
 */
class ModDirectoryArchive : public Archive {
public:
    /** Indexes a directory, excluding its root Reluva manifest. */
    Error open(const std::filesystem::path &root, uint64_t maxResourceBytes = 256ull * 1024 * 1024);

    std::vector<std::string> list() const override;
    bool has(std::string_view name) const override;
    Error read(std::string_view name, std::vector<uint8_t> &out) const override;
    Error readRange(std::string_view name, uint64_t offset, uint64_t length, uint64_t limit,
                    std::vector<uint8_t> &out) const override;
    Error openReader(std::string_view name, ContentReadBudget budget,
                     std::unique_ptr<ContentReader> &out) const override;
    std::string describe() const override { return _root.string(); }

private:
    std::filesystem::path _root;
    uint64_t _maxResourceBytes = 0;
    std::map<std::string, std::filesystem::path> _files;
};

} // namespace reluva
