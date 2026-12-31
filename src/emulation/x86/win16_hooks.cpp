// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hooks: a program's functions that Windows calls before it does something.

#include "emulation/x86/win16_block.h"

#include <algorithm>
#include <utility>

namespace reluva::x86 {

using namespace win16;

// Its handle, never 0; 0 for a kind that isn't called.
uint32_t Win16User::addHook(int kind, FarPointer procedure, uint16_t instance) {
    if (kind != kHookMessageFilter && kind != kHookGetMessage && kind != kHookCallProcedure && kind != kHookCreation) {
        _cpu.abort("A hook of kind " + std::to_string(kind) + " isn't supported");
        return 0;
    }
    _hooks.push_back({++_lastHook, kind, procedure, instance});
    return _lastHook;
}

bool Win16User::isHooked(int kind) const {
    return std::ranges::any_of(_hooks, [kind](const Hook &h) { return h.kind == kind; });
}

// The last one added of a kind; the program calls the one before it, or doesn't.
uint32_t Win16User::callHooks(int kind, int code, uint16_t word, uint32_t data) {
    const auto last = std::find_if(_hooks.rbegin(), _hooks.rend(), [kind](const Hook &h) { return h.kind == kind; });
    return last == _hooks.rend() ? 0 : callHook(*last, code, word, data);
}

// By a copy: the hook may be taken away in its own call.
uint32_t Win16User::callHook(Hook hook, int code, uint16_t word, uint32_t data) {
    return callProcedure(hook.procedure, hook.instance, {uint16_t(code), word, uint16_t(data >> 16), uint16_t(data)});
}

// Whether a hook has dealt with a message that a dialog is about to.
bool Win16User::isFiltered(const Message &m) {
    constexpr int kForDialog = 0; // MSGF_DIALOGBOX
    if (!isHooked(kHookMessageFilter))
        return false;
    Block block(_process, kMessageSize);
    writeMessage(block.at(), m);
    return callHooks(kHookMessageFilter, kForDialog, 0, block.at());
}

void Win16User::provideHooks() {
    provide(291, "SetWindowsHookEx", {2, 4, 2, 2},
            [this](const Arguments &a) -> uint32_t { return addHook(signedWord(a.word(0)), a.dword(1), a.word(2)); });
    // Windows 3.0's gives the one before, for DefHookProc.
    provide(121, "SetWindowsHook", {2, 4}, [this](const Arguments &a) -> uint32_t {
        const int kind = signedWord(a.word(0));
        const auto last =
            std::find_if(_hooks.rbegin(), _hooks.rend(), [kind](const Hook &h) { return h.kind == kind; });
        const uint32_t before = last == _hooks.rend() ? 0 : last->handle;
        addHook(kind, a.dword(1), _process.program()->instance);
        return before;
    });
    provide(292, "UnhookWindowsHookEx", {4}, [this](const Arguments &a) -> uint32_t {
        return std::erase_if(_hooks, [&](const Hook &h) { return h.handle == a.dword(0); }) != 0;
    });
    provide(234, "UnhookWindowsHook", {2, 4}, [this](const Arguments &a) -> uint32_t {
        return std::erase_if(_hooks, [&](const Hook &h) {
                   return h.kind == signedWord(a.word(0)) && h.procedure == a.dword(1);
               }) != 0;
    });
    provide(293, "CallNextHookEx", {4, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        const auto at = std::ranges::find(_hooks, a.dword(0), &Hook::handle);
        if (at == _hooks.end())
            return 0;
        const auto next = std::find_if(std::make_reverse_iterator(at), _hooks.rend(),
                                       [&](const Hook &h) { return h.kind == at->kind; });
        return next == _hooks.rend() ? 0 : callHook(*next, signedWord(a.word(1)), a.word(2), a.dword(3));
    });
    // By where the program keeps what SetWindowsHook gave it.
    provide(235, "DefHookProc", {2, 2, 4, 4}, [this](const Arguments &a) -> uint32_t {
        const auto at = std::ranges::find(_hooks, _cpu.read32(a.dword(3)), &Hook::handle);
        return at == _hooks.end() ? 0 : callHook(*at, signedWord(a.word(0)), a.word(1), a.dword(2));
    });
}

} // namespace reluva::x86
