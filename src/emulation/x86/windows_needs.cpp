// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/windows_needs.h"

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/ne.h"
#include "common/pe.h"
#include "common/text.h"
#include "emulation/x86/com.h"
#include "emulation/x86/glide/voodoo.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/media_needs.h"
#include "emulation/x86/msvcp60.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/winsock.h"

#include <algorithm>
#include <fstream>
#include <functional>
#include <iterator>
#include <set>

namespace reluva::x86 {

namespace {

using Source = WindowsNeeds::Source;

/** What a part turns on in a process. */
struct Part {
    const char *name;
    std::function<void(MediaLibraries::Machine &, audio::Mixer &)> machine;
    std::function<void(Win32Process &)> process;
};

const Part kParts[] = {
    {"addDrive()", nullptr,
     [](Win32Process &p) {
         Win32Process::Drive drive;
         drive.root = std::filesystem::temp_directory_path(); // never read: the scan runs nothing
         p.addDrive(drive);
     }},
    {"useHostThreads()", nullptr, [](Win32Process &p) { p.useHostThreads(); }},
    {"useEraGdi()", nullptr, [](Win32Process &p) { p.useEraGdi(); }},
    {"Machine::directX8", [](auto &m, auto &) { m.directX8 = true; }, nullptr},
    {"Machine::a3d", [](auto &m, auto &) { m.a3d = true; }, nullptr},
    {"Machine::voodoo", [](auto &m, auto &) { m.voodoo = glide::voodoo2Board(); }, nullptr},
    {"Machine::voodooOpenGl",
     [](auto &m, auto &) {
         m.voodoo = glide::voodoo2Board();
         m.voodooOpenGl = true;
     },
     nullptr},
    {"Machine::directMusicMixer", [](auto &m, auto &mixer) { m.directMusicMixer = &mixer; }, nullptr},
    {"Machine::directShowMixer", [](auto &m, auto &mixer) { m.directShowMixer = &mixer; }, nullptr},
    {"provideXpCalls()", nullptr, [](Win32Process &p) { p.provideXpCalls(); }},
    {"useUnicodeWindows()", nullptr,
     [](Win32Process &p) {
         p.useUnicodeWindows();
         p.provideXpCalls();
     }},
    {"addMsvcr70()", nullptr, [](Win32Process &p) { addMsvcr70(p); }},
    {"addMsvcr71()", nullptr, [](Win32Process &p) { addMsvcr71(p); }},
    {"addMsvcr80()", nullptr, [](Win32Process &p) { addMsvcr80(p); }},
    {"loadMsvcp60()", nullptr,
     [](Win32Process &p) {
         const Win32Process::Module *m = nullptr;
         (void)loadMsvcp60(p, m);
     }},
    {"Winsock", nullptr, nullptr},
};

bool readAll(const std::filesystem::path &path, std::vector<uint8_t> &out) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    out.assign(std::istreambuf_iterator<char>(in), {});
    return true;
}

std::string lowerText(const std::vector<uint8_t> &file) {
    std::string lower(file.begin(), file.end());
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](char ch) { return ch >= 'A' && ch <= 'Z' ? char(ch - 'A' + 'a') : ch; });
    return lower;
}

std::string importName(const PeImage::Import &f) {
    return f.name.empty() ? "#" + std::to_string(f.ordinal) : f.name;
}

} // namespace

WindowsNeeds::Verdict WindowsNeeds::verdict() const {
    if (!refusal.empty())
        return Verdict::kNotHosted;
    const auto missing = [](const auto &all) {
        return std::any_of(all.begin(), all.end(), [](const auto &x) { return x.source == Source::kMissing; });
    };
    if (!missingDlls.empty() || !gaps.empty() || missing(imports))
        return Verdict::kGaps;
    return Verdict::kNothingMissing;
}

/** A process as a hosting engine makes it, with one part turned on, or none. */
struct Probe {
    std::string part; // empty: every engine's
    Cpu cpu{16u << 20, Cpu::kMostNatives};
    Win32Process process{cpu};
    audio::Mixer mixer{22050};
    std::unique_ptr<MediaLibraries> media;
    std::unique_ptr<Winsock> winsock;
    std::set<std::string> stubs; // Glide's that do nothing, "glide2x.dll!_grSplash@20"

    explicit Probe(const Part *with) : part(with ? with->name : "") {
        addMsvcrt(process);
        MediaLibraries::Machine machine;
        machine.waveMixer = &mixer;
        machine.midiMixer = &mixer;
        if (with && with->machine)
            with->machine(machine, mixer);
        media = std::make_unique<MediaLibraries>(process, machine);
        if (with && with->process)
            with->process(process);
        if (part == "Winsock")
            winsock = std::make_unique<Winsock>(process, nullptr);
        if (auto *voodoo = media->voodoo())
            for (const glide::GlideDll *g : voodoo->libraries())
                for (const std::string &stub : g->stubs())
                    for (const auto &[name, address] : g->exports())
                        if (name == stub || name.rfind("_" + stub + "@", 0) == 0)
                            stubs.insert(text::toLower(g->dllName()) + "!" + name);
    }

    // Whether an import binds here: to a stand-in, or to Reluva's own DLL
    // loaded as a module (msvcp60.dll).
    bool has(const std::string &dll, const std::string &name) const {
        if (process.importable(dll, name))
            return true;
        const Win32Process::Module *m = process.module(dll);
        if (!m)
            return false;
        return std::any_of(m->image.exports.begin(), m->image.exports.end(), [&](const PeImage::Export &e) {
            return name[0] == '#' ? "#" + std::to_string(e.ordinal) == name : e.name == name;
        });
    }
    bool stub(const std::string &dll, const std::string &name) const {
        return stubs.count(text::toLower(dll) + "!" + name) != 0;
    }
    bool hasDll(const std::string &dll) const { return process.providesAny(dll) || process.module(dll); }
    bool hasId(const std::string &name, const std::string &id) const {
        if (name.rfind("CLSID_", 0) == 0) {
            // Any answer but "no such class" is from a class stood in for.
            const uint32_t out = const_cast<Win32Process &>(process).memory().alloc(4);
            return process.createComObject && process.createComObject(id, "{}", out) != kClassNotRegistered;
        }
        return std::any_of(process.comInterfaces.begin(), process.comInterfaces.end(),
                           [&](const auto &have) { return have.second == id; });
    }
};

struct WindowsScanner::State {
    std::vector<std::unique_ptr<Probe>> probes; // every engine's first, then each part's
    struct Id {
        std::string name;
        std::string id;
    };
    std::vector<Id> ids;
    std::vector<std::string> idBytes;

    State() {
        probes.push_back(std::make_unique<Probe>(nullptr));
        for (const Part &p : kParts)
            probes.push_back(std::make_unique<Probe>(&p));
        for (const KnownComId &k : knownComIds())
            ids.push_back({k.name, k.id});
        // The other interfaces stood in for: Retained Mode's, A3D's...
        for (const auto &probe : probes)
            for (const auto &[name, iid] : probe->process.comInterfaces)
                if (!iid.empty() && std::none_of(ids.begin(), ids.end(), [&](const Id &id) { return id.id == iid; }))
                    ids.push_back({name, iid});
        for (const Id &id : ids)
            idBytes.push_back(guidBytes(id.id));
    }

    // The first process an import binds in: every engine's, else a part's.
    std::pair<Source, std::string> find(const std::string &dll, const std::string &name) const {
        for (const auto &probe : probes)
            if (probe->has(dll, name)) {
                if (probe->stub(dll, name))
                    return {Source::kStub, probe->part};
                return {probe->part.empty() ? Source::kAlways : Source::kPart, probe->part};
            }
        return {Source::kMissing, ""};
    }
    std::pair<Source, std::string> findDll(const std::string &dll) const {
        for (const auto &probe : probes)
            if (probe->hasDll(dll))
                return {probe->part.empty() ? Source::kAlways : Source::kPart, probe->part};
        return {Source::kMissing, ""};
    }
    std::pair<Source, std::string> findId(const Id &id) const {
        for (const auto &probe : probes)
            if (probe->hasId(id.name, id.id))
                return {probe->part.empty() ? Source::kAlways : Source::kPart, probe->part};
        return {Source::kMissing, ""};
    }
};

WindowsScanner::WindowsScanner() : _s(std::make_unique<State>()) {
}

WindowsScanner::~WindowsScanner() = default;

std::vector<std::string> WindowsScanner::partNames() const {
    std::vector<std::string> names;
    for (const Part &p : kParts)
        names.emplace_back(p.name);
    return names;
}

WindowsNeeds WindowsScanner::scan(const std::filesystem::path &program) const {
    WindowsNeeds needs;
    needs.program = program.filename().string();
    std::vector<uint8_t> file;
    if (!readAll(program, file)) {
        needs.refusal = "it can't be read";
        return needs;
    }
    PeImage exe;
    if (parsePe(file, exe)) {
        NeImage ne;
        if (file.size() < 2 || file[0] != 'M' || file[1] != 'Z')
            needs.refusal = "it isn't a program";
        else if (!parseNe(file, ne))
            needs.refusal = "a 16-bit Windows program";
        else
            needs.refusal = "a DOS program (reluva-tool dos-classify says how it runs)";
        return needs;
    }
    if (exe.machine != 0x14c || exe.pe32Plus) {
        needs.refusal = "a 64-bit or non-x86 program";
        return needs;
    }
    const auto has = [](const PeImage &pe, const char *directory) {
        return std::find(pe.otherDirectories.begin(), pe.otherDirectories.end(), directory) !=
               pe.otherDirectories.end();
    };
    if (has(exe, "clr")) {
        needs.refusal = "a .NET program";
        return needs;
    }
    if (exe.characteristics & 0x2000) {
        needs.refusal = "a DLL, not a program";
        return needs;
    }

    // The program and the game's DLLs it imports, as loadProgram finds
    // them: each DLL from the program's folder after those it imports from.
    struct Image {
        std::string name;
        std::vector<uint8_t> file;
        PeImage pe;
    };
    std::vector<Image> images;
    std::vector<std::string> placing;
    std::set<std::string> done;
    const std::filesystem::path folder = program.parent_path();
    std::function<void(const PeImage &)> needsOf;
    const auto place = [&](const std::string &dll) {
        const std::string key = text::toLower(dll);
        if (done.count(key))
            return;
        if (std::find(placing.begin(), placing.end(), key) != placing.end()) {
            needs.gaps.push_back("DLLs import from each other in a loop, through " + dll + ": loadProgram refuses it");
            return;
        }
        const auto path = fs::findFile(folder, dll);
        Image image;
        if (!path || !readAll(*path, image.file) || parsePe(image.file, image.pe)) {
            done.insert(key);
            if (_s->findDll(dll).first == Source::kMissing)
                needs.missingDlls.push_back(dll);
            return;
        }
        placing.push_back(key);
        needsOf(image.pe);
        placing.pop_back();
        done.insert(key);
        image.name = path->filename().string();
        needs.modules.push_back(image.name);
        images.push_back(std::move(image));
    };
    // A DLL stood in for is the stand-in, even if the game has a copy, as
    // loadProgram leaves it out.
    needsOf = [&](const PeImage &pe) {
        for (const PeImage::ImportedDll &dll : pe.imports)
            if (_s->findDll(dll.name).first == Source::kMissing)
                place(dll.name);
    };
    needsOf(exe);
    images.push_back({needs.program, file, exe});

    std::set<std::string> parts;
    const auto need = [&](Source source, const std::string &part) {
        if ((source == Source::kPart || source == Source::kStub) && !part.empty())
            parts.insert(part);
    };
    for (const Image &image : images)
        needs.instructions.push_back({image.name, scanInstructions(image.pe, image.file)});
    for (const Image &image : images) {
        for (const PeImage::ImportedDll &dll : image.pe.imports) {
            const auto own = std::find_if(images.begin(), images.end(), [&](const Image &i) {
                return text::toLower(i.name) == text::toLower(dll.name);
            });
            for (const PeImage::Import &f : dll.functions) {
                WindowsNeeds::Import import{image.name, dll.name, importName(f)};
                if (own != images.end() && &*own != &image) {
                    const bool exported =
                        std::any_of(own->pe.exports.begin(), own->pe.exports.end(), [&](const PeImage::Export &e) {
                            return f.name.empty() ? e.ordinal == f.ordinal : e.name == f.name;
                        });
                    import.source = exported ? Source::kGame : Source::kMissing;
                    import.part = own->name;
                } else {
                    std::tie(import.source, import.part) = _s->find(dll.name, import.name);
                    need(import.source, import.part);
                }
                needs.imports.push_back(std::move(import));
            }
        }
        if (has(image.pe, "delay import"))
            needs.gaps.push_back(image.name + " has delay-loaded imports, which aren't bound");
        if (image.pe.tls) {
            parts.insert(image.pe.tls->callbackList.empty() ? "Loader::staticTls" : "Loader::tlsCallbacks");
            if (!image.pe.tls->callbackList.empty())
                parts.insert("Loader::staticTls");
        }
    }

    // What the program and its DLLs hold: COM IDs, and libraries they name
    // without importing (loaded by LoadLibrary).
    std::vector<bool> held(_s->ids.size());
    std::set<std::string> named;
    for (const Image &image : images) {
        const std::vector<bool> found = holdsGuids(image.file, _s->idBytes);
        for (size_t i = 0; i < found.size(); ++i)
            held[i] = held[i] || found[i];
        const std::string lower = lowerText(image.file);
        for (const KnownMediaLibrary &known : knownMediaLibraries())
            if (namesFile(lower, known.dll))
                named.insert(known.dll);
    }
    for (size_t i = 0; i < held.size(); ++i)
        if (held[i] && _s->ids[i].name.rfind("IDirect3D", 0) == 0 && _s->ids[i].name.ends_with("Device") &&
            _s->ids[i].name != "IDirect3DDevice") {
            // A device type, for EnumDevices and CreateDevice, not an interface.
            needs.devices.push_back(_s->ids[i].name);
        } else if (held[i]) {
            WindowsNeeds::Named id{_s->ids[i].name, ""};
            std::tie(id.source, id.part) = _s->findId(_s->ids[i]);
            needs.ids.push_back(std::move(id));
        }
    for (const KnownMediaLibrary &known : knownMediaLibraries()) {
        if (!named.count(known.dll))
            continue;
        const bool imported = std::any_of(images.begin(), images.end(), [&](const Image &image) {
            return text::toLower(image.name) == known.dll ||
                   std::any_of(image.pe.imports.begin(), image.pe.imports.end(),
                               [&](const PeImage::ImportedDll &d) { return text::toLower(d.name) == known.dll; });
        });
        if (imported || fs::findFile(folder, known.dll))
            continue;
        WindowsNeeds::Named library{known.dll, known.what};
        std::tie(library.source, library.part) = _s->findDll(known.dll);
        needs.libraries.push_back(std::move(library));
    }
    // Parts in the scanner's order, the loader's last.
    for (const Part &p : kParts)
        if (parts.count(p.name))
            needs.parts.emplace_back(p.name);
    for (const char *loader : {"Loader::staticTls", "Loader::tlsCallbacks"})
        if (parts.count(loader))
            needs.parts.emplace_back(loader);
    return needs;
}

} // namespace reluva::x86
