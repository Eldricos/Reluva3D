// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace reluva::awe {

/**
 * Named values kept as the games keep their tags, text tags, positions
 * and talks: a list in the order the names were added, each spelt as it
 * was first given and found in any case (euts.exe 0x480c7b, motoe.exe
 * 0x47fa1b, ac.exe 0x4716a0 compare so). The saves write them in this
 * order and the developers' lists show them in it.
 */
template<typename T>
class NameList {
public:
    using value_type = std::pair<std::string, T>;
    using iterator = typename std::vector<value_type>::iterator;
    using const_iterator = typename std::vector<value_type>::const_iterator;

    NameList() = default;
    NameList(std::initializer_list<value_type> items) {
        for (const value_type &i : items)
            tryEmplace(i.first, i.second);
    }

    iterator begin() { return _items.begin(); }
    iterator end() { return _items.end(); }
    const_iterator begin() const { return _items.begin(); }
    const_iterator end() const { return _items.end(); }
    size_t size() const { return _items.size(); }
    bool empty() const { return _items.empty(); }

    void clear() {
        _items.clear();
        _index.clear();
    }

    iterator find(std::string_view name) {
        const auto it = _index.find(key(name));
        return it == _index.end() ? end() : begin() + std::ptrdiff_t(it->second);
    }

    const_iterator find(std::string_view name) const {
        const auto it = _index.find(key(name));
        return it == _index.end() ? end() : begin() + std::ptrdiff_t(it->second);
    }

    size_t count(std::string_view name) const { return _index.count(key(name)); }

    /** Its value, added at the end, as `name` spells it, if it isn't there (motoe.exe 0x410940). */
    T &operator[](std::string_view name) { return tryEmplace(name).first->second; }

    /** As operator[], with `value` for one added; whether it was. */
    std::pair<iterator, bool> tryEmplace(std::string_view name, T value = T()) {
        if (const iterator it = find(name); it != end())
            return {it, false};
        _index.emplace(key(name), _items.size());
        _items.emplace_back(std::string(name), std::move(value));
        return {end() - 1, true};
    }

    /**
     * Set as the games set most of them: the old one taken out and the
     * name, as given now, added at the end (euts.exe 0x413740, 0x413910).
     */
    T &renew(std::string_view name, T value) {
        erase(name);
        return tryEmplace(name, std::move(value)).first->second;
    }

    size_t erase(std::string_view name) {
        const auto it = _index.find(key(name));
        if (it == _index.end())
            return 0;
        const size_t at = it->second;
        _index.erase(it);
        _items.erase(_items.begin() + std::ptrdiff_t(at));
        for (auto &[k, i] : _index)
            if (i > at)
                i--;
        return 1;
    }

private:
    static std::string key(std::string_view name) {
        std::string k(name);
        for (char &c : k)
            if (c >= 'A' && c <= 'Z')
                c = char(c - 'A' + 'a');
        return k;
    }

    std::vector<value_type> _items;
    std::unordered_map<std::string, size_t> _index; // by the name in lower case
};

} // namespace reluva::awe
