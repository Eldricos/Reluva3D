// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The loader's thread-local storage and its notifications
// (docs/common/x86/windows.md#the-threads-block-and-static-tls): a
// module's TLS directory, each thread's TLS array and blocks, the TLS
// callbacks and DllMain's thread notifications. From the PE/COFF
// specification's ".tls Section" and Microsoft's pages for DllMain, the
// TEB and the TLS functions. Each part is under a Loader switch; with
// none, nothing here runs.

#include "emulation/x86/win32.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace reluva::x86 {

namespace {

constexpr uint32_t kTlsArray = 0x2c;      // TEB: the TLS array (the PE/COFF specification)
constexpr uint32_t kTlsSlots = 0xe10;     // TEB: TlsSlots[64] (winternl.h)
constexpr uint32_t kTlsExpansion = 0xf94; // TEB: TlsExpansionSlots (winternl.h)
constexpr uint32_t kMinimumIndexes = 64;  // TLS_MINIMUM_AVAILABLE
constexpr uint32_t kMostIndexes = 1088;   // the most a process has (Microsoft's "Thread Local Storage")
// Reluva's own limits: the modules with TLS one process holds, and the
// callbacks a module's list is read to.
constexpr uint32_t kTlsModules = 64;
constexpr uint32_t kCallbacks = 64;

std::string hex(uint32_t v) {
    char s[16];
    std::snprintf(s, sizeof s, "0x%08x", v);
    return s;
}

} // namespace

Win32Process::Loader Win32Process::ntLoader() {
    Loader l;
    l.staticTls = true;
    l.dynamicTls = true;
    l.tlsCallbacks = true;
    l.threadNotifications = true;
    l.staticLoadReserved = true;
    l.tlsSlots = true;
    l.perThreadLastError = true;
    l.fullLookup = true;
    l.tlsIndexes = kMostIndexes;
    return l;
}

Win32Process::Loader Win32Process::windows9xLoader() {
    // Only what's documented of 95 to Me: the specification's "before
    // Windows Vista, statically declared TLS data objects can be used only
    // in statically loaded image files".
    Loader l;
    l.staticTls = true;
    l.fullLookup = true;
    return l;
}

bool Win32Process::setLoader(const Loader &loader) {
    if (!_modules.empty())
        return false;
    _loader = loader;
    _loader.tlsIndexes = std::clamp(loader.tlsIndexes, kMinimumIndexes, kMostIndexes);
    _tlsUsed.resize(_loader.tlsIndexes);
    // Blocks made before (the main thread's, host threads') point at what
    // this loader has them point at; nothing is written that's the same.
    for (uint32_t tib : threadBlocks())
        if (_cpu.read32(tib + kTlsArray) != tlsPointer(tib))
            _cpu.write32(tib + kTlsArray, tlsPointer(tib));
    return true;
}

uint32_t Win32Process::tlsPointer(uint32_t tib) const {
    if (_loader.staticTls) {
        const auto it = _threadTls.find(tib);
        return it == _threadTls.end() ? 0 : it->second.array;
    }
    // Reluva's own layout: the TlsAlloc slots, for host threads' blocks.
    if (!_hostThreads)
        return 0;
    for (const TurnThread &t : _turnThreads)
        if (t.context.fsBase == tib)
            return 0;
    return tib + kTlsSlots;
}

std::vector<uint32_t> Win32Process::threadBlocks() const {
    std::vector<uint32_t> tibs{_tib};
    for (const auto &t : _threads)
        if (!t->finished && t->tib != _tib)
            tibs.push_back(t->tib);
    for (const TurnThread &t : _turnThreads)
        if (!t.finished)
            tibs.push_back(t.context.fsBase);
    return tibs;
}

Error Win32Process::setUpTls(const Module &m, bool dynamic) {
    if (!_loader.staticTls || !m.image.tls || (dynamic && !_loader.dynamicTls))
        return Error::success();
    // The directory as relocated in memory: its VAs are this load's.
    const uint32_t d = m.base + m.image.tls->directoryRva;
    if (uint64_t(m.image.tls->directoryRva) + 24 > m.size || !_cpu.valid(d, 24))
        return Error::fail(m.name + "'s TLS directory isn't in its image");
    TlsModule t;
    t.module = &m;
    t.start = _cpu.read32(d);
    const uint32_t end = _cpu.read32(d + 4);
    const uint32_t index = _cpu.read32(d + 8);
    t.zeroFill = _cpu.read32(d + 16);
    t.alignment = std::max(m.image.tls->alignment(), 16u);
    // The template is Start to End, End being one past its last byte as
    // linkers write it (windows.md says why), its zeros after.
    if (end < t.start || !_cpu.valid(t.start, end - t.start) || !_cpu.valid(index, 4) ||
        uint64_t(end - t.start) + t.zeroFill > (64u << 20))
        return Error::fail(m.name + "'s TLS directory isn't valid");
    t.size = end - t.start;
    if (_tlsModules.size() >= kTlsModules)
        return Error::fail(m.name + " has TLS, and " + std::to_string(kTlsModules) + " modules have already");
    _tlsModules.push_back(t);
    // Every thread has one, those running already too when it's a DLL
    // LoadLibraryA loads (Vista's loader).
    for (uint32_t tib : threadBlocks())
        if (!giveTlsBlocks(tib)) {
            const size_t gone = _tlsModules.size() - 1;
            for (auto &entry : _threadTls)
                if (ThreadTls &thread = entry.second; thread.blocks.size() > gone) {
                    _arena->free(thread.blocks.back());
                    thread.blocks.pop_back();
                }
            _tlsModules.pop_back();
            return Error::fail("No room for " + m.name + "'s TLS");
        }
    _cpu.write32(index, uint32_t(_tlsModules.size() - 1));
    return Error::success();
}

bool Win32Process::giveTlsBlocks(uint32_t tib) {
    if (_tlsModules.empty())
        return true;
    ThreadTls &t = _threadTls[tib];
    if (!t.array) {
        t.array = _arena->alloc(4 * kTlsModules);
        if (!t.array)
            return false;
        _cpu.write32(tib + kTlsArray, t.array);
    }
    // Each from its template as it is now, as the specification says the
    // system copies it each time a thread is made; then its zeros.
    while (t.blocks.size() < _tlsModules.size()) {
        const TlsModule &m = _tlsModules[t.blocks.size()];
        const uint32_t block = _arena->alloc(m.size + m.zeroFill, m.alignment);
        if (!block)
            return false;
        std::memcpy(_cpu.memory().data() + block, _cpu.memory().data() + m.start, m.size);
        _cpu.noteWrite(block, m.size);
        _cpu.write32(t.array + 4 * uint32_t(t.blocks.size()), block);
        t.blocks.push_back(block);
    }
    return true;
}

void Win32Process::freeTls(uint32_t tib) {
    const auto it = _threadTls.find(tib);
    if (it == _threadTls.end())
        return;
    for (uint32_t block : it->second.blocks)
        _arena->free(block);
    _arena->free(it->second.array);
    _arena->free(it->second.expansion);
    _threadTls.erase(it);
}

uint32_t Win32Process::tlsSlot(uint32_t tib, uint32_t index, bool make) {
    if (index < kMinimumIndexes)
        return tib + kTlsSlots + 4 * index;
    if (index >= _tlsUsed.size())
        return 0;
    // TlsExpansionSlots: an array of its own, made at the first value set.
    uint32_t expansion = 0;
    if (const auto it = _threadTls.find(tib); it != _threadTls.end())
        expansion = it->second.expansion;
    if (!expansion) {
        if (!make)
            return 0;
        expansion = _arena->alloc(4 * (kMostIndexes - kMinimumIndexes));
        if (!expansion)
            return 0;
        _threadTls[tib].expansion = expansion;
        _cpu.write32(tib + kTlsExpansion, expansion);
    }
    return expansion + 4 * (index - kMinimumIndexes);
}

Error Win32Process::tlsCallbacks(const Module &m, uint32_t reason) {
    if (!_loader.tlsCallbacks || !m.image.tls)
        return Error::success();
    const uint32_t d = m.base + m.image.tls->directoryRva;
    if (uint64_t(m.image.tls->directoryRva) + 24 > m.size || !_cpu.valid(d, 24))
        return Error::success();
    // The list as it is at each call, so one a callback adds is called too.
    const uint32_t list = _cpu.read32(d + 12);
    for (uint32_t i = 0; i < kCallbacks && _cpu.valid(list + 4 * i, 4); ++i) {
        const uint32_t callback = _cpu.read32(list + 4 * i);
        if (!callback)
            break;
        uint32_t ignored = 0;
        if (Error e = _cpu.call(callback, {m.base, reason, 0}, ignored))
            return Error::fail(m.name + "'s TLS callback at " + hex(callback) + " failed: " + e.message);
    }
    return Error::success();
}

void Win32Process::noteAttached(const Module &m, bool dllMain) {
    if (!_loader.tlsCallbacks && !_loader.threadNotifications)
        return;
    for (const Attached &a : _attached)
        if (a.module == &m)
            return;
    _attached.push_back({&m, dllMain});
}

Error Win32Process::notifyThread(uint32_t reason) {
    if ((!_loader.tlsCallbacks && !_loader.threadNotifications) || _attached.empty())
        return Error::success();
    if (!enterLoader())
        return Error::fail("the process is ending");
    const LoaderHeld held(*this);
    // A DllMain may load another module: the list as it was.
    std::vector<Attached> modules = _attached;
    const bool starts = reason == 2; // DLL_THREAD_ATTACH; else DLL_THREAD_DETACH
    if (!starts)
        std::reverse(modules.begin(), modules.end());
    Error failed = Error::success();
    for (const Attached &a : modules) {
        const Module &m = *a.module;
        const bool told = _loader.threadNotifications && a.dllMain && m.entry && !_threadCallsOff.count(m.base);
        auto dllMain = [&]() -> Error {
            uint32_t ignored = 0;
            if (!told)
                return Error::success();
            if (Error e = _cpu.call(m.entry, {m.base, reason, 0}, ignored))
                return Error::fail(m.name + "'s DllMain failed: " + e.message);
            return Error::success();
        };
        // A thread's start: the callbacks, then DllMain, as at the process's;
        // its end the other way round.
        if (starts) {
            failed = tlsCallbacks(m, reason);
            if (!failed)
                failed = dllMain();
        } else {
            failed = dllMain();
            if (!failed)
                failed = tlsCallbacks(m, reason);
        }
        if (failed)
            break;
    }
    return failed;
}

Error Win32Process::notifyTurnThread(uint32_t reason) {
    ++_turnNotifying;
    const struct Done {
        int &notifying;
        ~Done() { --notifying; }
    } done{_turnNotifying};
    return notifyThread(reason);
}

bool Win32Process::enterLoader() {
    // Without host threads no other thread runs meanwhile; without
    // notifications the loader is Loader{}'s, unlocked.
    if (!_running || (!_loader.tlsCallbacks && !_loader.threadNotifications))
        return true;
    const uint32_t self = _running->id;
    if (_loaderOwner != self && !wait([this] { return _loaderOwner == 0; }, 0xffffffffu))
        return false;
    _loaderOwner = self;
    ++_loaderDepth;
    return true;
}

void Win32Process::leaveLoader() {
    if (!_running || _loaderOwner != _running->id)
        return;
    if (--_loaderDepth == 0)
        _loaderOwner = 0;
}

} // namespace reluva::x86
