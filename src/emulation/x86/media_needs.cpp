// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/media_needs.h"

#include "audio/mixer.h"
#include "emulation/x86/bink.h"
#include "emulation/x86/com.h"
#include "emulation/x86/directx/d3d9.h"
#include "emulation/x86/directx/d3dx9.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/glide/voodoo.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/msvcp60.h"
#include "emulation/x86/msvcp71.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/winsock.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iterator>
#include <set>
#include <string_view>
#include <unordered_map>

namespace reluva::x86 {

namespace {

struct KnownLibrary {
    std::string dll;
    std::string what;
};
// The libraries worth naming, in the order they're listed.
std::vector<KnownLibrary> knownLibraries() {
    std::vector<KnownLibrary> all = {
        {"ddraw.dll", "DirectDraw and Direct3D"},
        {"d3drm.dll", "Direct3D Retained Mode"},
        {"d3dim.dll", "Direct3D Immediate Mode"},
        {"d3dim700.dll", "Direct3D 7 Immediate Mode"},
        {"d3dxof.dll", "DirectX files"},
        {"d3d8.dll", "Direct3D 8"},
        {"d3d9.dll", "Direct3D 9"},
    };
    // D3DX for Direct3D 9 as a DLL of its own, numbered by the SDK it came with.
    for (int number = 24; number <= 43; ++number)
        all.push_back({"d3dx9_" + std::to_string(number) + ".dll", "Direct3D 9's utilities (D3DX)"});
    const KnownLibrary more[] = {
        {"dsound.dll", "DirectSound"},
        {"dinput.dll", "DirectInput"},
        {"dinput8.dll", "DirectInput 8"},
        {"xinput1_1.dll", "XInput"},
        {"xinput1_2.dll", "XInput"},
        {"xinput1_3.dll", "XInput"},
        {"xinput1_4.dll", "XInput"},
        {"xinput9_1_0.dll", "XInput"},
        {"dplay.dll", "DirectPlay"},
        {"dplayx.dll", "DirectPlay"},
        {"dpnet.dll", "DirectPlay 8"},
        {"dpvoice.dll", "DirectPlay Voice"},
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
        {"binkw32.dll", "RAD's Bink video"},
        {"mss32.dll", "the Miles Sound System"},
        {"a3d.dll", "Aureal A3D"},
        {"eax.dll", "Creative EAX"},
        {"s3dtkw.dll", "S3's S3D Toolkit"},
        {"ati3dcif.dll", "ATI 3D C Interface"},
        {"sgl.dll", "PowerVR SGL"},
        // The runtimes Visual C++ programs came with.
        {"msvcp60.dll", "Visual C++ 6's C++ library"},
        {"msvcp70.dll", "Visual C++ .NET 2002's C++ library"},
        {"msvcp71.dll", "Visual C++ .NET 2003's C++ library"},
        {"msvcr70.dll", "Visual C++ .NET 2002's C runtime"},
        {"msvcr71.dll", "Visual C++ .NET 2003's C runtime"},
    };
    all.insert(all.end(), std::begin(more), std::end(more));
    return all;
}

struct KnownId {
    const char *name;
    const char *id;
};
// As the Windows SDK's headers have them (ddraw.h, d3d.h, dsound.h,
// dinput.h, dmusicc.h, dmusici.h, strmif.h, amstream.h), and the DirectX 5 SDK's
// dplay.h. Direct3D 9's, DirectX 8's classes and DirectPlay 8's (d3d9.h,
// dsound.h, dinput.h, dplay8.h, dpaddr.h) as mingw-w64's headers have them,
// checked against Wine's; DirectPlay Voice's as Wine's dvoice.h has them.
const KnownId kIds[] = {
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
    {"IDirect3D9", "{81bdcbca-64d4-426d-ae8d-ad0147f4275c}"},
    {"IDirect3DDevice9", "{d0223b96-bf7a-43fd-92bd-a43b0d82b9eb}"},
    {"IDirect3DResource9", "{05eec05d-8f7d-4362-b999-d1baf357c704}"},
    {"IDirect3DBaseTexture9", "{580ca87e-1d3c-4d54-991d-b7d3e3c298ce}"},
    {"IDirect3DTexture9", "{85c31227-3de5-4f00-9b3a-f11ac38c18b5}"},
    {"IDirect3DCubeTexture9", "{fff32f81-d953-473a-9223-93d652aba93f}"},
    {"IDirect3DVolumeTexture9", "{2518526c-e789-4111-a7b9-47ef328d13e6}"},
    {"IDirect3DVertexBuffer9", "{b64bb1b5-fd70-4df6-bf91-19d0a12455e3}"},
    {"IDirect3DIndexBuffer9", "{7c9dd65e-d3f7-4529-acee-785830acde35}"},
    {"IDirect3DSurface9", "{0cfbaf3a-9ff6-429a-99b3-a2796af8b89b}"},
    {"IDirect3DVolume9", "{24f416e6-1f67-4aa7-b88e-d33f6f3128a1}"},
    {"IDirect3DSwapChain9", "{794950f2-adfc-458a-905e-10a10b0b503b}"},
    {"IDirect3DVertexDeclaration9", "{dd13c59c-36fa-4098-a8fb-c7ed39dc8546}"},
    {"IDirect3DVertexShader9", "{efc5557e-6265-4613-8a94-43857889eb36}"},
    {"IDirect3DPixelShader9", "{6d3bdbdc-5b02-4415-b852-ce5e8bccb289}"},
    {"IDirect3DStateBlock9", "{b07c4fe5-310d-4ba8-a23c-4f0f206f218b}"},
    {"IDirect3DQuery9", "{d9771460-a695-4f26-bbd3-27b840b541cc}"},
    {"CLSID_DirectPlay", "{d1eb6d20-8923-11d0-9d97-00a0c90a43cb}"},
    {"CLSID_DirectPlay8Client", "{743f1dc6-5aba-429f-8bdf-c54d03253dc2}"},
    {"CLSID_DirectPlay8Server", "{da825e1b-6830-43d7-835d-0b5ad82956a2}"},
    {"CLSID_DirectPlay8Peer", "{286f484d-375e-4458-a272-b138e2f80a6a}"},
    {"CLSID_DirectPlay8Address", "{934a9523-a3ca-4bc5-ada0-d6d95d979421}"},
    {"CLSID_DP8SP_TCPIP", "{ebfe7ba0-628d-11d2-ae0f-006097b01411}"},
    {"CLSID_DP8SP_IPX", "{53934290-628d-11d2-ae0f-006097b01411}"},
    {"CLSID_DP8SP_MODEM", "{6d4a3650-628d-11d2-ae0f-006097b01411}"},
    {"CLSID_DP8SP_SERIAL", "{743b5d60-628d-11d2-ae0f-006097b01411}"},
    {"IDirectPlay8Client", "{5102dacd-241b-11d3-aea7-006097b01411}"},
    {"IDirectPlay8Server", "{5102dace-241b-11d3-aea7-006097b01411}"},
    {"IDirectPlay8Peer", "{5102dacf-241b-11d3-aea7-006097b01411}"},
    {"IDirectPlay8Address", "{83783300-4063-4c8a-9db3-82830a7feb31}"},
    {"IDirectPlay8AddressIP", "{e5a0e990-2bad-430b-87da-a142cf75de58}"},
    {"CLSID_DirectPlayVoiceClient", "{b9f3eb85-b781-4ac1-8d90-93a05ee37d7d}"},
    {"CLSID_DirectPlayVoiceServer", "{d3f5b8e6-9b78-4a4c-94ea-ca2397b663d3}"},
    {"IDirectPlayVoiceClient", "{1dfdc8ea-bcf7-41d6-b295-ab64b3b23306}"},
    {"IDirectPlayVoiceServer", "{faa1c173-0468-43b6-8a2a-ea8a4f2076c9}"},
    {"CLSID_DirectSound", "{47d4d946-62e8-11cf-93bc-444553540000}"},
    {"CLSID_DirectSoundCapture", "{b0210780-89cd-11d0-af08-00a0c925cd16}"},
    {"CLSID_DirectSound8", "{3901cc3f-84b5-4fa4-ba35-aa8172b8a09b}"},
    {"CLSID_DirectSoundCapture8", "{e4bcac13-7f99-4908-9a8e-74e3bf24b6e1}"},
    {"IDirectSound", "{279afa83-4981-11ce-a521-0020af0be560}"},
    {"IDirectSoundBuffer", "{279afa85-4981-11ce-a521-0020af0be560}"},
    {"IDirectSound3DListener", "{279afa84-4981-11ce-a521-0020af0be560}"},
    {"IDirectSound3DBuffer", "{279afa86-4981-11ce-a521-0020af0be560}"},
    {"IDirectSoundCapture", "{b0210781-89cd-11d0-af08-00a0c925cd16}"},
    {"IDirectSoundCaptureBuffer", "{b0210782-89cd-11d0-af08-00a0c925cd16}"},
    {"IDirectSoundNotify", "{b0210783-89cd-11d0-af08-00a0c925cd16}"},
    {"IKsPropertySet", "{31efac30-515c-11d0-a9aa-00aa0061be93}"},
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

// A GUID as it lies in memory: its first three fields little-endian.
std::string bytesOf(const std::string &guid) {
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

uint32_t firstWord(std::string_view bytes) {
    return uint32_t(uint8_t(bytes[0])) | uint32_t(uint8_t(bytes[1])) << 8 | uint32_t(uint8_t(bytes[2])) << 16 |
           uint32_t(uint8_t(bytes[3])) << 24;
}

// Whether `data` (lower case) has a file's name as a program would write
// it, in 8-bit or 16-bit characters: with nothing that could be more of a
// name before it, or after it.
bool named(std::string_view data, const std::string &dll) {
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

} // namespace

struct MediaScanner::State {
    // Room for every stand-in at once, more than any one PC or host has.
    Cpu cpu{16u << 20, 4 * Cpu::kUsualNatives};
    Win32Process process{cpu};
    audio::Mixer mixer{22050};
    std::unique_ptr<MediaLibraries> media;
    std::unique_ptr<Winsock> winsock;
    std::unique_ptr<Direct3d9> d3d9;
    std::unique_ptr<D3dx9> d3dx9;
    std::unique_ptr<Bink> bink;
    std::set<std::string> stubs; // Glide's, "glide2x.dll!_grSplash@20"
    struct Id {
        std::string name;
        std::string id;
        std::string bytes;
        MediaNeeds::Have have = MediaNeeds::Have::kNo;
    };
    std::vector<Id> ids;
    std::unordered_multimap<uint32_t, const Id *> byFirstWord;

    State() {
        // Every stand-in a host can ask for, in the order each asks to come
        // (docs/common/x86/windows.md). No program is run here, so the
        // drive's folder is never read: only its stand-ins are wanted.
        process.addDrive({});
        process.useHostThreads();
        process.useEraGdi();
        MediaLibraries::Machine every;
        every.waveMixer = &mixer;
        every.midiMixer = &mixer;
        every.directMusicMixer = &mixer;
        every.directShowMixer = &mixer;
        every.a3d = true;
        every.voodooOpenGl = true;
        every.voodoo = glide::voodoo2Board();
        media = std::make_unique<MediaLibraries>(process, every);
        media->directX().provideDirect3D8();
        media->directInput().provideVersion8();
        media->directSound()->provideVersion8();
        winsock = std::make_unique<Winsock>(process, nullptr); // no network
        d3d9 = std::make_unique<Direct3d9>(process);
        d3dx9 = std::make_unique<D3dx9>(process, 27, d3d9.get());
        bink = std::make_unique<Bink>(process, &mixer);
        process.provideXpCalls();
        addMsvcrt(process);
        addMsvcr70(process);
        addMsvcr71(process);
        // Reluva's own images, which fit; were they not loaded, their
        // functions would read as missing.
        const Win32Process::Module *msvcp60 = nullptr;
        loadMsvcp60(process, msvcp60);
        const Win32Process::Module *msvcp71 = nullptr;
        loadMsvcp71(process, msvcp71);

        for (const glide::GlideDll *g : media->voodoo()->libraries()) {
            for (const std::string &stub : g->stubs())
                for (const auto &[name, address] : g->exports())
                    if (name == stub || name.rfind("_" + stub + "@", 0) == 0)
                        stubs.insert(g->dllName() + "!" + name);
        }
        for (const KnownId &k : kIds)
            ids.push_back({k.name, k.id, bytesOf(k.id)});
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
                ids.push_back({name, iid, bytesOf(iid), MediaNeeds::Have::kYes});
        for (const Id &id : ids)
            if (id.bytes.size() == 16)
                byFirstWord.emplace(firstWord(id.bytes), &id);
    }

    bool unbound(const std::string &dll, const PeImage::Import &f) const {
        return process.binding(dll, f.name, f.ordinal) == Win32Process::Binding::kNothing;
    }
    MediaNeeds::Have have(const std::string &dll, const PeImage::Import &f, const std::string &name) const {
        if (unbound(dll, f))
            return MediaNeeds::Have::kNo;
        return stubs.count(dll + "!" + name) ? MediaNeeds::Have::kStub : MediaNeeds::Have::kYes;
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
    // A DLL holds its own name, which isn't one it loads.
    const std::string self = pe.exportName.empty() ? std::string() : Win32Process::dllKey(pe.exportName);
    static const std::vector<KnownLibrary> kLibraries = knownLibraries();
    for (const KnownLibrary &known : kLibraries) {
        MediaNeeds::Library library;
        library.dll = known.dll;
        library.what = known.what;
        for (const PeImage::ImportedDll &dll : pe.imports) {
            if (Win32Process::dllKey(dll.name) != library.dll)
                continue;
            library.imported = true;
            for (const PeImage::Import &f : dll.functions) {
                const std::string name = f.name.empty() ? "#" + std::to_string(f.ordinal) : f.name;
                library.functions.push_back({name, _s->have(library.dll, f, name)});
            }
        }
        if (!library.imported && (library.dll == self || !named(lower, library.dll)))
            continue;
        if (_s->process.providesAny(library.dll) || _s->process.module(library.dll))
            library.have = MediaNeeds::Have::kYes;
        needs.libraries.push_back(std::move(library));
    }
    std::set<const State::Id *> found;
    for (size_t at = 0; at + 16 <= file.size(); ++at) {
        const std::string_view bytes(reinterpret_cast<const char *>(file.data()) + at, 16);
        const auto [first, last] = _s->byFirstWord.equal_range(firstWord(bytes));
        for (auto it = first; it != last; ++it)
            if (bytes == it->second->bytes)
                found.insert(it->second);
    }
    for (const State::Id &id : _s->ids)
        if (found.count(&id))
            needs.ids.push_back({id.name, id.have});
    // Every DLL, the system's too, as the loader names it: what a host
    // would have to add before the program could be loaded with nothing
    // missing. Delay-loaded imports are bound by the program's own code,
    // through LoadLibrary and GetProcAddress, so they aren't here.
    for (const PeImage::ImportedDll &dll : pe.imports) {
        const auto same = std::find_if(needs.unbound.begin(), needs.unbound.end(), [&](const MediaNeeds::Unbound &u) {
            return Win32Process::dllKey(u.dll) == Win32Process::dllKey(dll.name);
        });
        MediaNeeds::Unbound &each = same != needs.unbound.end() ? *same : needs.unbound.emplace_back();
        if (each.dll.empty())
            each.dll = dll.name;
        each.imports += dll.functions.size();
        for (const PeImage::Import &f : dll.functions)
            if (_s->unbound(dll.name, f))
                each.functions.push_back(f.name.empty() ? "#" + std::to_string(f.ordinal) : f.name);
    }
    return needs;
}

} // namespace reluva::x86
