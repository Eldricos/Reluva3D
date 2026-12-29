// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/media_needs.h"

#include "audio/mixer.h"
#include "common/text.h"
#include "emulation/x86/com.h"
#include "emulation/x86/glide/voodoo.h"
#include "emulation/x86/media_libraries.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>
#include <string_view>
#include <unordered_map>

namespace reluva::x86 {

namespace {

const KnownMediaLibrary kLibraries[] = {
    {"ddraw.dll", "DirectDraw and Direct3D"},
    {"d3drm.dll", "Direct3D Retained Mode"},
    {"d3dim.dll", "Direct3D Immediate Mode"},
    {"d3dim700.dll", "Direct3D 7 Immediate Mode"},
    {"d3dxof.dll", "DirectX files"},
    {"d3d8.dll", "Direct3D 8"},
    {"dsound.dll", "DirectSound"},
    {"dinput.dll", "DirectInput"},
    {"dinput8.dll", "DirectInput 8"},
    {"dplay.dll", "DirectPlay"},
    {"dplayx.dll", "DirectPlay"},
    {"dsetup.dll", "DirectX set-up"},
    {"dmusic.dll", "DirectMusic"},
    {"quartz.dll", "DirectShow"},
    {"opengl32.dll", "OpenGL"},
    {"glu32.dll", "OpenGL's utilities"},
    {"3dfxgl.dll", "3dfx's MiniGL"},
    {"3dfxvgl.dll", "3dfx's OpenGL"},
    {"glide.dll", "Glide 2"},
    {"glide2x.dll", "Glide 2"},
    {"glide3x.dll", "Glide 3"},
    {"sst1init.dll", "3dfx's board set-up"},
    {"wing32.dll", "WinG"},
    {"dciman32.dll", "DCI"},
    {"winmm.dll", "Windows multimedia"},
    {"msacm32.dll", "the Audio Compression Manager"},
    {"msvfw32.dll", "Video for Windows"},
    {"avifil32.dll", "Video for Windows' files"},
    {"avicap32.dll", "Video for Windows' capture"},
    {"a3d.dll", "Aureal A3D"},
    {"eax.dll", "Creative EAX"},
    {"s3dtkw.dll", "S3's S3D Toolkit"},
    {"ati3dcif.dll", "ATI 3D C Interface"},
    {"sgl.dll", "PowerVR SGL"},
};

// As the Windows SDK's headers have them (ddraw.h, d3d.h, d3d8.h, dsound.h,
// dinput.h, dmusicc.h, dmusici.h, strmif.h, amstream.h), and the DirectX 5 SDK's
// dplay.h.
const KnownComId kIds[] = {
    {"IDirectDraw", "{6c14db80-a733-11ce-a521-0020af0be560}"},
    {"IDirectDraw2", "{b3a6f3e0-2b43-11cf-a2de-00aa00b93356}"},
    {"IDirectDraw4", "{9c59509a-39bd-11d1-8c4a-00c04fd930c5}"},
    {"IDirectDraw7", "{15e65ec0-3b9c-11d2-b92f-00609797ea5b}"},
    {"IDirectDrawSurface", "{6c14db81-a733-11ce-a521-0020af0be560}"},
    {"IDirectDrawSurface2", "{57805885-6eec-11cf-9441-a82303c10e27}"},
    {"IDirectDrawSurface3", "{da044e00-69b2-11d0-a1d5-00aa00b8dfbb}"},
    {"IDirectDrawSurface4", "{0b2b8630-ad35-11d0-8ea6-00609797ea5b}"},
    {"IDirectDrawSurface7", "{06675a80-3b9b-11d2-b92f-00609797ea5b}"},
    {"IDirectDrawPalette", "{6c14db84-a733-11ce-a521-0020af0be560}"},
    {"IDirectDrawClipper", "{6c14db85-a733-11ce-a521-0020af0be560}"},
    {"IDirectDrawColorControl", "{4b9f0ee0-0d7e-11d0-9b06-00a0c903a3b8}"},
    {"IDirectDrawGammaControl", "{69c11c3e-b46b-11d1-ad7a-00c04fc29b4e}"},
    {"IDirect3D", "{3bba0080-2421-11cf-a31a-00aa00b93356}"},
    {"IDirect3D2", "{6aae1ec1-662a-11d0-889d-00aa00bbb76a}"},
    {"IDirect3D3", "{bb223240-e72b-11d0-a9b4-00aa00c0993e}"},
    {"IDirect3D7", "{f5049e77-4861-11d2-a407-00a0c90629a8}"},
    {"IDirect3DRampDevice", "{f2086b20-259f-11cf-a31a-00aa00b93356}"},
    {"IDirect3DRGBDevice", "{a4665c60-2673-11cf-a31a-00aa00b93356}"},
    {"IDirect3DHALDevice", "{84e63de0-46aa-11cf-816f-0000c020156e}"},
    {"IDirect3DMMXDevice", "{881949a1-d6f3-11d0-89ab-00a0c9054129}"},
    {"IDirect3DRefDevice", "{50936643-13e9-11d1-89aa-00a0c9054129}"},
    {"IDirect3DNullDevice", "{8767df22-bacc-11d1-8969-00a0c90629a8}"},
    {"IDirect3DTnLHalDevice", "{f5049e78-4861-11d2-a407-00a0c90629a8}"},
    {"IDirect3DDevice", "{64108800-957d-11d0-89ab-00a0c9054129}"},
    {"IDirect3DDevice2", "{93281501-8cf8-11d0-89ab-00a0c9054129}"},
    {"IDirect3DDevice3", "{b0ab3b60-33d7-11d1-a981-00c04fd7b174}"},
    {"IDirect3DDevice7", "{f5049e79-4861-11d2-a407-00a0c90629a8}"},
    {"IDirect3DTexture", "{2cdcd9e0-25a0-11cf-a31a-00aa00b93356}"},
    {"IDirect3DTexture2", "{93281502-8cf8-11d0-89ab-00a0c9054129}"},
    {"IDirect3DLight", "{4417c142-33ad-11cf-816f-0000c020156e}"},
    {"IDirect3DMaterial", "{4417c144-33ad-11cf-816f-0000c020156e}"},
    {"IDirect3DMaterial2", "{93281503-8cf8-11d0-89ab-00a0c9054129}"},
    {"IDirect3DMaterial3", "{ca9c46f4-d3c5-11d1-b75a-00600852b312}"},
    {"IDirect3DExecuteBuffer", "{4417c145-33ad-11cf-816f-0000c020156e}"},
    {"IDirect3DViewport", "{4417c146-33ad-11cf-816f-0000c020156e}"},
    {"IDirect3DViewport2", "{93281500-8cf8-11d0-89ab-00a0c9054129}"},
    {"IDirect3DViewport3", "{b0ab3b61-33d7-11d1-a981-00c04fd7b174}"},
    {"IDirect3DVertexBuffer", "{7a503555-4a83-11d1-a5db-00a0c90367f8}"},
    {"IDirect3DVertexBuffer7", "{f5049e7d-4861-11d2-a407-00a0c90629a8}"},
    {"IDirect3D8", "{1dd9e8da-1c77-4d40-b0cf-98fefdff9512}"},
    {"IDirect3DDevice8", "{7385e5df-8fe8-41d5-86b6-d7b48547b6cf}"},
    {"CLSID_DirectPlay", "{d1eb6d20-8923-11d0-9d97-00a0c90a43cb}"},
    {"CLSID_DirectSound", "{47d4d946-62e8-11cf-93bc-444553540000}"},
    {"CLSID_DirectSoundCapture", "{b0210780-89cd-11d0-af08-00a0c925cd16}"},
    {"IDirectSound", "{279afa83-4981-11ce-a521-0020af0be560}"},
    {"IDirectSoundBuffer", "{279afa85-4981-11ce-a521-0020af0be560}"},
    {"IDirectSound3DListener", "{279afa84-4981-11ce-a521-0020af0be560}"},
    {"IDirectSound3DBuffer", "{279afa86-4981-11ce-a521-0020af0be560}"},
    {"IDirectSoundCapture", "{b0210781-89cd-11d0-af08-00a0c925cd16}"},
    {"IDirectSoundCaptureBuffer", "{b0210782-89cd-11d0-af08-00a0c925cd16}"},
    {"IDirectSoundNotify", "{b0210783-89cd-11d0-af08-00a0c925cd16}"},
    {"IKsPropertySet", "{31efac30-515c-11d0-a9aa-00aa0061be93}"},
    {"CLSID_DirectSound8", "{3901cc3f-84b5-4fa4-ba35-aa8172b8a09b}"},
    {"IDirectSound8", "{c50a7e93-f395-4834-9ef6-7fa99de50966}"},
    {"IDirectSoundBuffer8", "{6825a449-7524-4d82-920f-50e36ab3ab1e}"},
    {"IDirectInputA", "{89521360-aa8a-11cf-bfc7-444553540000}"},
    {"IDirectInputW", "{89521361-aa8a-11cf-bfc7-444553540000}"},
    {"IDirectInput2A", "{5944e662-aa8a-11cf-bfc7-444553540000}"},
    {"IDirectInput2W", "{5944e663-aa8a-11cf-bfc7-444553540000}"},
    {"IDirectInput7A", "{9a4cb684-236d-11d3-8e9d-00c04f6844ae}"},
    {"IDirectInput7W", "{9a4cb685-236d-11d3-8e9d-00c04f6844ae}"},
    {"IDirectInputDeviceA", "{5944e680-c92e-11cf-bfc7-444553540000}"},
    {"IDirectInputDeviceW", "{5944e681-c92e-11cf-bfc7-444553540000}"},
    {"IDirectInputDevice2A", "{5944e682-c92e-11cf-bfc7-444553540000}"},
    {"IDirectInputDevice2W", "{5944e683-c92e-11cf-bfc7-444553540000}"},
    {"IDirectInputDevice7A", "{57d7c6bc-2356-11d3-8e9d-00c04f6844ae}"},
    {"IDirectInputDevice7W", "{57d7c6bd-2356-11d3-8e9d-00c04f6844ae}"},
    {"IDirectInputEffect", "{e7e1f7c0-88d2-11d0-9ad0-00a0c9a06e35}"},
    {"CLSID_DirectInput8", "{25e609e4-b259-11cf-bfc7-444553540000}"},
    {"IDirectInput8A", "{bf798030-483a-4da2-aa99-5d64ed369700}"},
    {"IDirectInput8W", "{bf798031-483a-4da2-aa99-5d64ed369700}"},
    {"IDirectInputDevice8A", "{54d41080-dc15-4833-a41b-748f73a38179}"},
    {"IDirectInputDevice8W", "{54d41081-dc15-4833-a41b-748f73a38179}"},
    {"CLSID_DirectMusic", "{636b9f10-0c7d-11d1-95b2-0020afdc7421}"},
    {"CLSID_DirectMusicCollection", "{480ff4b0-28b2-11d1-bef7-00c04fbf8fef}"},
    {"CLSID_DirectMusicSynth", "{58c2b4d0-46e7-11d1-89ac-00a0c9054129}"},
    {"CLSID_DirectMusicPerformance", "{d2ac2881-b39b-11d1-8704-00600893b1bd}"},
    {"CLSID_DirectMusicSegment", "{d2ac2882-b39b-11d1-8704-00600893b1bd}"},
    {"CLSID_DirectMusicSegmentState", "{d2ac2883-b39b-11d1-8704-00600893b1bd}"},
    {"CLSID_DirectMusicGraph", "{d2ac2884-b39b-11d1-8704-00600893b1bd}"},
    {"CLSID_DirectMusicStyle", "{d2ac288a-b39b-11d1-8704-00600893b1bd}"},
    {"CLSID_DirectMusicChordMap", "{d2ac288f-b39b-11d1-8704-00600893b1bd}"},
    {"CLSID_DirectMusicComposer", "{d2ac2890-b39b-11d1-8704-00600893b1bd}"},
    {"CLSID_DirectMusicLoader", "{d2ac2892-b39b-11d1-8704-00600893b1bd}"},
    {"CLSID_DirectMusicBand", "{79ba9e00-b6ee-11d1-86be-00c04fbf8fef}"},
    {"IDirectMusic", "{6536115a-7b2d-11d2-ba18-0000f875ac12}"},
    {"IDirectMusicBuffer", "{d2ac2878-b39b-11d1-8704-00600893b1bd}"},
    {"IDirectMusicPort", "{08f2d8c9-37c2-11d2-b9f9-0000f875ac12}"},
    {"IDirectMusicThru", "{ced153e7-3606-11d2-b9f9-0000f875ac12}"},
    {"IDirectMusicPortDownload", "{d2ac287a-b39b-11d1-8704-00600893b1bd}"},
    {"IDirectMusicDownload", "{d2ac287b-b39b-11d1-8704-00600893b1bd}"},
    {"IDirectMusicCollection", "{d2ac287c-b39b-11d1-8704-00600893b1bd}"},
    {"IDirectMusicInstrument", "{d2ac287d-b39b-11d1-8704-00600893b1bd}"},
    {"IDirectMusicDownloadedInstrument", "{d2ac287e-b39b-11d1-8704-00600893b1bd}"},
    {"IDirectMusic2", "{6fc2cae1-bc78-11d2-afa6-00aa0024d8b6}"},
    {"CLSID_FilterGraph", "{e436ebb3-524f-11ce-9f53-0020af0ba770}"},
    {"IMediaControl", "{56a868b1-0ad4-11ce-b03a-0020af0ba770}"},
    {"IMediaEvent", "{56a868b6-0ad4-11ce-b03a-0020af0ba770}"},
    {"IMediaEventEx", "{56a868c0-0ad4-11ce-b03a-0020af0ba770}"},
    {"IMediaPosition", "{56a868b2-0ad4-11ce-b03a-0020af0ba770}"},
    {"IBasicAudio", "{56a868b3-0ad4-11ce-b03a-0020af0ba770}"},
    {"IVideoWindow", "{56a868b4-0ad4-11ce-b03a-0020af0ba770}"},
    {"IBasicVideo", "{56a868b5-0ad4-11ce-b03a-0020af0ba770}"},
    {"IGraphBuilder", "{56a868a9-0ad4-11ce-b03a-0020af0ba770}"},
    {"IMediaSeeking", "{36b73880-c2c8-11cf-8b46-00805f6cef60}"},
    {"IAMMultiMediaStream", "{bebe595c-9a6f-11d0-8fde-00c04fd9189d}"},
};

} // namespace

std::span<const KnownMediaLibrary> knownMediaLibraries() {
    return kLibraries;
}

std::span<const KnownComId> knownComIds() {
    return kIds;
}

std::string guidBytes(const std::string &guid) {
    std::string hex;
    for (const char ch : guid)
        if (std::isxdigit(uint8_t(ch)))
            hex += ch;
    if (hex.size() != 32)
        return {};
    std::string out;
    for (const int at : {3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15})
        out += char(std::strtoul(hex.substr(size_t(at) * 2, 2).c_str(), nullptr, 16));
    return out;
}

std::vector<bool> holdsGuids(const std::vector<uint8_t> &file, const std::vector<std::string> &guids) {
    auto firstWord = [](std::string_view bytes) {
        return uint32_t(uint8_t(bytes[0])) | uint32_t(uint8_t(bytes[1])) << 8 | uint32_t(uint8_t(bytes[2])) << 16 |
               uint32_t(uint8_t(bytes[3])) << 24;
    };
    std::unordered_multimap<uint32_t, size_t> byFirstWord;
    for (size_t i = 0; i < guids.size(); ++i)
        if (guids[i].size() == 16)
            byFirstWord.emplace(firstWord(guids[i]), i);
    std::vector<bool> found(guids.size());
    for (size_t at = 0; at + 16 <= file.size(); ++at) {
        const std::string_view bytes(reinterpret_cast<const char *>(file.data()) + at, 16);
        const auto [first, last] = byFirstWord.equal_range(firstWord(bytes));
        for (auto it = first; it != last; ++it)
            if (bytes == guids[it->second])
                found[it->second] = true;
    }
    return found;
}

bool namesFile(std::string_view data, const std::string &dll) {
    auto part = [&](size_t at) { return at < data.size() && (std::isalnum(uint8_t(data[at])) || data[at] == '_'); };
    for (size_t at = data.find(dll); at != std::string_view::npos; at = data.find(dll, at + 1))
        if ((at == 0 || !part(at - 1)) && !part(at + dll.size()))
            return true;
    std::string wide;
    for (const char ch : dll)
        wide += {ch, char(0)};
    for (size_t at = data.find(wide); at != std::string_view::npos; at = data.find(wide, at + 1))
        if ((at < 2 || !part(at - 2)) && !part(at + wide.size()))
            return true;
    return false;
}

struct MediaScanner::State {
    Cpu cpu{16u << 20, Cpu::kMostNatives}; // every library, more than any one PC would have
    Win32Process process{cpu};
    audio::Mixer mixer{22050};
    MediaLibraries media{process, [this] {
                             MediaLibraries::Machine every;
                             every.a3d = true;
                             every.directX8 = true;
                             every.voodooOpenGl = true;
                             every.voodoo = glide::voodoo2Board();
                             every.directMusicMixer = &mixer;
                             every.directShowMixer = &mixer;
                             return every;
                         }()};
    std::set<std::string> stubs; // Glide's, "glide2x.dll!_grSplash@20"
    struct Id {
        std::string name;
        std::string id;
        std::string bytes;
        MediaNeeds::Have have = MediaNeeds::Have::kNo;
    };
    std::vector<Id> ids;
    std::vector<std::string> idBytes; // each of ids' guidBytes, for holdsGuids

    State() {
        for (const glide::GlideDll *g : media.voodoo()->libraries()) {
            for (const std::string &stub : g->stubs())
                for (const auto &[name, address] : g->exports())
                    if (name == stub || name.rfind("_" + stub + "@", 0) == 0)
                        stubs.insert(g->dllName() + "!" + name);
        }
        for (const KnownComId &k : kIds)
            ids.push_back({k.name, k.id, guidBytes(k.id)});
        const uint32_t out = process.memory().alloc(4);
        for (Id &id : ids)
            if (id.name.rfind("CLSID_", 0) == 0) {
                // Any answer but "no such class" is from one stood in for.
                if (process.createComObject && process.createComObject(id.id, "{}", out) != kClassNotRegistered)
                    id.have = MediaNeeds::Have::kYes;
            } else if (std::any_of(process.comInterfaces.begin(), process.comInterfaces.end(),
                                   [&](const auto &have) { return have.second == id.id; })) {
                id.have = MediaNeeds::Have::kYes;
            }
        // The other interfaces stood in for: Retained Mode's, A3D's...
        for (const auto &[name, iid] : process.comInterfaces)
            if (!iid.empty() && std::none_of(ids.begin(), ids.end(), [&](const Id &id) { return id.id == iid; }))
                ids.push_back({name, iid, guidBytes(iid), MediaNeeds::Have::kYes});
        for (const Id &id : ids)
            idBytes.push_back(id.bytes);
    }

    MediaNeeds::Have have(const std::string &dll, const std::string &function) const {
        if (!process.provides(dll, function))
            return MediaNeeds::Have::kNo;
        return stubs.count(dll + "!" + function) ? MediaNeeds::Have::kStub : MediaNeeds::Have::kYes;
    }
};

MediaScanner::MediaScanner() : _s(std::make_unique<State>()) {
}

MediaScanner::~MediaScanner() = default;

MediaNeeds MediaScanner::scan(const std::vector<uint8_t> &file, const PeImage &pe) const {
    MediaNeeds needs;
    std::string lower(file.begin(), file.end());
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](char ch) { return ch >= 'A' && ch <= 'Z' ? char(ch - 'A' + 'a') : ch; });
    for (const KnownMediaLibrary &known : kLibraries) {
        MediaNeeds::Library library;
        library.dll = known.dll;
        library.what = known.what;
        for (const PeImage::ImportedDll &dll : pe.imports) {
            if (text::toLower(dll.name) != library.dll)
                continue;
            library.imported = true;
            for (const PeImage::Import &f : dll.functions) {
                const std::string name = f.name.empty() ? "#" + std::to_string(f.ordinal) : f.name;
                library.functions.push_back({name, _s->have(library.dll, name)});
            }
        }
        if (!library.imported && !namesFile(lower, library.dll))
            continue;
        if (_s->process.providesAny(library.dll))
            library.have = MediaNeeds::Have::kYes;
        needs.libraries.push_back(std::move(library));
    }
    const std::vector<bool> found = holdsGuids(file, _s->idBytes);
    for (size_t i = 0; i < _s->ids.size(); ++i)
        if (found[i])
            needs.ids.push_back({_s->ids[i].name, _s->ids[i].have});
    return needs;
}

} // namespace reluva::x86
