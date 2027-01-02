// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace reluva::x86 {

/**
 * A method's name, as a number: a stand-in's methods compare it with each
 * name they know on every call, some with a hundred. (FNV-1a's 64 bits:
 * no two of COM's names have the same.)
 */
class MethodName {
public:
    explicit constexpr MethodName(const char *name) {
        for (; *name; ++name)
            _hash = (_hash ^ uint8_t(*name)) * 0x100000001b3u;
    }
    /** A name in the code, its number worked out by the compiler. */
    struct Known {
        uint64_t hash;
        consteval Known(const char *name)
            : hash(MethodName(name)._hash) {} // NOLINT(google-explicit-constructor): for ==
    };
    friend constexpr bool operator==(MethodName a, Known b) { return a._hash == b.hash; }
    friend constexpr bool operator==(MethodName a, MethodName b) { return a._hash == b._hash; }

private:
    uint64_t _hash = 0xcbf29ce484222325u;
};

/**
 * A COM interface as a program sees it: its methods in vtable order, each
 * with the number of 32-bit argument words it takes after `this` (what the
 * stdcall method pops). The first three are always IUnknown's.
 */
struct ComInterface {
    std::string name; // "IDirectDraw7"
    std::string iid;  // "{15e65ec0-3b9c-11d2-b92f-00609797ea5b}", lower-case
    /** A method's name, and its argument words after `this`. */
    struct Method {
        const char *name;
        int args;
        MethodName key;
        Method(const char *n, int a) : name(n), args(a), key(n) {}
    };
    std::vector<Method> methods;
    uint32_t vtable = 0; // in the process's memory, once ComHost has made it
};

/** An object behind one or more interface pointers. IUnknown's three methods are ComHost's. */
class ComObject : public std::enable_shared_from_this<ComObject> {
public:
    virtual ~ComObject() = default;
    /**
     * Runs method `index` of `iface` (`this` is c.arg(0), its arguments
     * c.arg(1) on).
     * @return The method's result; nothing if it isn't stood in for, which
     *         ends the run naming it.
     */
    virtual std::optional<uint32_t> invoke(const ComInterface &iface, int index, Cpu &c) = 0;
    /**
     * invoke() for a method programs call all the time that lets go of
     * nothing (this object may be gone after one that does).
     * @return Whether it's one of those, and has given `result`.
     */
    virtual bool invokeQuick(MethodName method, Cpu &c, uint32_t &result) {
        (void)method, (void)c, (void)result;
        return false;
    }
    /** The interface QueryInterface finds for `iid` (as guid() writes it), or null if the object hasn't it. */
    virtual const ComInterface *query(const std::string &iid) = 0;
    /**
     * Another object QueryInterface hands out for `iid` when this one hasn't
     * the interface (COM's aggregation: Direct3D's device asked of a
     * DirectDraw surface), with its interface; null if there's none.
     */
    virtual std::shared_ptr<ComObject> aggregate(const std::string &iid, const ComInterface *&iface) {
        (void)iid;
        iface = nullptr;
        return nullptr;
    }
    uint32_t refs = 1; // the reference count AddRef and Release keep
};

/**
 * Makes the interface pointers programs call through: each a block of
 * memory holding a vtable pointer, whose entries are native functions that
 * find the object and call it. An object's pointers are freed when the
 * program releases it for the last time.
 */
class ComHost {
public:
    /** A host whose pointers and vtables are made in `process`'s memory. */
    explicit ComHost(Win32Process &process) : _process(process) {}

    /** Builds `iface`'s vtable (once; it must outlive the host). */
    void define(ComInterface &iface);
    /** `object`'s pointer as `iface` (defined), made the first time. */
    uint32_t pointer(const std::shared_ptr<ComObject> &object, const ComInterface &iface);
    /**
     * `object`'s pointer for the program to hold, a reference with it: its
     * first, if the program has none (an object kept by another, once the
     * program has released it, is handed out anew).
     */
    uint32_t hand(const std::shared_ptr<ComObject> &object, const ComInterface &iface);
    /** The object behind an interface pointer; nullptr if it isn't one. */
    ComObject *object(uint32_t pointer) const;
    /** The object behind a pointer as a T; nullptr if it isn't one. */
    template<class T>
    T *as(uint32_t pointer) const {
        return dynamic_cast<T *>(object(pointer));
    }
    /** Lets go of an object: the last Release of it, or one made to be shown and dropped. */
    void release(ComObject *object);
    /** Release, by another object that held a reference (a ++refs) to `object`. */
    void unreference(ComObject &object);
    /** The object behind a pointer, shared; nullptr if it isn't a T. */
    template<class T>
    std::shared_ptr<T> shared(uint32_t pointer) const {
        ComObject *o = object(pointer);
        return o ? std::dynamic_pointer_cast<T>(o->shared_from_this()) : nullptr;
    }
    /**
     * A GUID in memory as "{xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx}", in
     * lower case; "{}" if the 16 bytes aren't all there.
     */
    static std::string guid(Cpu &c, uint32_t address);
    /** Writes a GUID given that way; nothing if it isn't 38 characters or the memory isn't there. */
    static void writeGuid(Cpu &c, uint32_t address, const std::string &guid);

    /** Called once the program has released its last pointer to an object, and what it held has gone with it. */
    std::function<void()> released;

    /** The process the host makes its pointers in. */
    Win32Process &process() { return _process; }

private:
    struct Entry {
        std::shared_ptr<ComObject> object;
        const ComInterface *iface;
    };
    Win32Process &_process;
    std::map<uint32_t, Entry> _pointers; // interface pointer -> object
    // The one called last: most calls in a row are one device's.
    uint32_t _lastPointer = 0;
    const Entry *_last = nullptr;
    // The same, by object: its pointers (each interface's), to find them
    // without walking every one made.
    std::unordered_map<const ComObject *, std::vector<std::pair<const ComInterface *, uint32_t>>> _byObject;
    const Entry *entry(uint32_t pointer);
    uint32_t dispatch(const ComInterface &iface, int index, Cpu &c);
};

/** COM's HRESULTs that the stand-ins return. */
///@{
constexpr uint32_t kSOk = 0;
constexpr uint32_t kSFalse = 1;
constexpr uint32_t kENoInterface = 0x80004002u;
constexpr uint32_t kEPointer = 0x80004003u;
constexpr uint32_t kEInvalidArg = 0x80070057u;
constexpr uint32_t kEOutOfMemory = 0x8007000eu;
constexpr uint32_t kENotImpl = 0x80004001u;
constexpr uint32_t kEFail = 0x80004005u;
constexpr uint32_t kClassNotRegistered = 0x80040154u; // REGDB_E_CLASSNOTREG
///@}

} // namespace reluva::x86
