// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The DirectX interfaces' methods in vtable order and their argument
// counts, and their IIDs, as the SDK's ddraw.h, d3d.h and d3d8.h declare
// them.

#include "emulation/x86/directx/internal.h"

namespace reluva::x86::dx {

const char *const kClsidDirectDraw = "{d7b70ee0-4340-11cf-b063-0020afc2cd35}";
const char *const kClsidDirectDraw7 = "{3c305196-50db-11d3-9cfe-00c04fd930c5}";
const char *const kIidDirectDraw = "{6c14db80-a733-11ce-a521-0020af0be560}";
const char *const kIidDirectDraw2 = "{b3a6f3e0-2b43-11cf-a2de-00aa00b93356}";
const char *const kIidDirectDraw4 = "{9c59509a-39bd-11d1-8c4a-00c04fd930c5}";
const char *const kIidDirectDraw7 = "{15e65ec0-3b9c-11d2-b92f-00609797ea5b}";
const char *const kIidSurface = "{6c14db81-a733-11ce-a521-0020af0be560}";
const char *const kIidSurface2 = "{57805885-6eec-11cf-9441-a82303c10e27}";
const char *const kIidSurface3 = "{da044e00-69b2-11d0-a1d5-00aa00b8dfbb}";
const char *const kIidSurface4 = "{0b2b8630-ad35-11d0-8ea6-00609797ea5b}";
const char *const kIidSurface7 = "{06675a80-3b9b-11d2-b92f-00609797ea5b}";
const char *const kIidPalette = "{6c14db84-a733-11ce-a521-0020af0be560}";
const char *const kIidClipper = "{6c14db85-a733-11ce-a521-0020af0be560}";
const char *const kIidGammaControl = "{69c11c3e-b46b-11d1-ad7a-00c04fc29b4e}";
const char *const kIidDirect3D = "{3bba0080-2421-11cf-a31a-00aa00b93356}";
const char *const kIidDirect3D2 = "{6aae1ec1-662a-11d0-889d-00aa00bbb76a}";
const char *const kIidDirect3D3 = "{bb223240-e72b-11d0-a9b4-00aa00c0993e}";
const char *const kIidDevice1 = "{64108800-957d-11d0-89ab-00a0c9054129}";
const char *const kIidExecuteBuffer = "{4417c145-33ad-11cf-816f-0000c020156e}";
const char *const kIidViewport = "{4417c146-33ad-11cf-816f-0000c020156e}";
const char *const kIidViewport2 = "{93281500-8cf8-11d0-89ab-00a0c9054129}";
const char *const kIidViewport3 = "{b0ab3b61-33d7-11d1-a981-00c04fd7b174}";
const char *const kIidMaterial = "{4417c144-33ad-11cf-816f-0000c020156e}";
const char *const kIidMaterial2 = "{93281503-8cf8-11d0-89ab-00a0c9054129}";
const char *const kIidMaterial3 = "{ca9c46f4-d3c5-11d1-b75a-00600852b312}";
const char *const kIidLight = "{4417c142-33ad-11cf-816f-0000c020156e}";
const char *const kIidTexture = "{2cdcd9e0-25a0-11cf-a31a-00aa00b93356}";
const char *const kIidRampDevice = "{f2086b20-259f-11cf-a31a-00aa00b93356}";
const char *const kIidDirect3D7 = "{f5049e77-4861-11d2-a407-00a0c90629a8}";
const char *const kIidDevice2 = "{93281501-8cf8-11d0-89ab-00a0c9054129}";
const char *const kIidDevice3 = "{b0ab3b60-33d7-11d1-a981-00c04fd7b174}";
const char *const kIidDevice7 = "{f5049e79-4861-11d2-a407-00a0c90629a8}";
const char *const kIidVertexBuffer = "{7a503555-4a83-11d1-a5db-00a0c90367f8}";
const char *const kIidVertexBuffer7 = "{f5049e7d-4861-11d2-a407-00a0c90629a8}";
const char *const kIidHalDevice = "{84e63de0-46aa-11cf-816f-0000c020156e}";
const char *const kIidTnLHalDevice = "{f5049e78-4861-11d2-a407-00a0c90629a8}";
const char *const kIidRgbDevice = "{a4665c60-2673-11cf-a31a-00aa00b93356}";
const char *const kIidMmxDevice = "{881949a1-d6f3-11d0-89ab-00a0c9054129}";
const char *const kIidRefDevice = "{50936643-13e9-11d1-89aa-00a0c9054129}";
const char *const kIidTexture2 = "{93281502-8cf8-11d0-89ab-00a0c9054129}";

namespace {

const std::vector<ComInterface::Method> kUnknown = {{"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}};

std::vector<ComInterface::Method> with(std::vector<ComInterface::Method> m) {
    m.insert(m.begin(), kUnknown.begin(), kUnknown.end());
    return m;
}

// IDirectDraw7's, after IUnknown's.
const std::vector<ComInterface::Method> kDirectDraw7 = with({
    {"Compact", 0},
    {"CreateClipper", 3},
    {"CreatePalette", 4},
    {"CreateSurface", 3},
    {"DuplicateSurface", 2},
    {"EnumDisplayModes", 4},
    {"EnumSurfaces", 4},
    {"FlipToGDISurface", 0},
    {"GetCaps", 2},
    {"GetDisplayMode", 1},
    {"GetFourCCCodes", 2},
    {"GetGDISurface", 1},
    {"GetMonitorFrequency", 1},
    {"GetScanLine", 1},
    {"GetVerticalBlankStatus", 1},
    {"Initialize", 1},
    {"RestoreDisplayMode", 0},
    {"SetCooperativeLevel", 2},
    {"SetDisplayMode", 5},
    {"WaitForVerticalBlank", 2},
    {"GetAvailableVidMem", 3}, // IDirectDraw2
    {"GetSurfaceFromDC", 2},
    {"RestoreAllSurfaces", 0},
    {"TestCooperativeLevel", 0},
    {"GetDeviceIdentifier", 2}, // 4
    {"StartModeTest", 3},
    {"EvaluateMode", 2}, // 7
});

const std::vector<ComInterface::Method> kSurface7 = with({
    {"AddAttachedSurface", 1},
    {"AddOverlayDirtyRect", 1},
    {"Blt", 5},
    {"BltBatch", 3},
    {"BltFast", 5},
    {"DeleteAttachedSurface", 2},
    {"EnumAttachedSurfaces", 2},
    {"EnumOverlayZOrders", 3},
    {"Flip", 2},
    {"GetAttachedSurface", 2},
    {"GetBltStatus", 1},
    {"GetCaps", 1},
    {"GetClipper", 1},
    {"GetColorKey", 2},
    {"GetDC", 1},
    {"GetFlipStatus", 1},
    {"GetOverlayPosition", 2},
    {"GetPalette", 1},
    {"GetPixelFormat", 1},
    {"GetSurfaceDesc", 1},
    {"Initialize", 2},
    {"IsLost", 0},
    {"Lock", 4},
    {"ReleaseDC", 1},
    {"Restore", 0},
    {"SetClipper", 1},
    {"SetColorKey", 2},
    {"SetOverlayPosition", 2},
    {"SetPalette", 1},
    {"Unlock", 1},
    {"UpdateOverlay", 5},
    {"UpdateOverlayDisplay", 1},
    {"UpdateOverlayZOrder", 2},
    {"GetDDInterface", 1},
    {"PageLock", 1},
    {"PageUnlock", 1},     // 2
    {"SetSurfaceDesc", 2}, // 3
    {"SetPrivateData", 4},
    {"GetPrivateData", 3},
    {"FreePrivateData", 1},
    {"GetUniquenessValue", 1},
    {"ChangeUniquenessValue", 0}, // 4
    {"SetPriority", 1},
    {"GetPriority", 1},
    {"SetLOD", 1},
    {"GetLOD", 1}, // 7
});

std::vector<ComInterface::Method> first(const std::vector<ComInterface::Method> &m, size_t n) {
    return {m.begin(), m.begin() + long(n)};
}

} // namespace

Interfaces::Interfaces() {
    directDraw7 = {"IDirectDraw7", kIidDirectDraw7, kDirectDraw7};
    directDraw4 = {"IDirectDraw4", kIidDirectDraw4, first(kDirectDraw7, 28)};
    directDraw2 = {"IDirectDraw2", kIidDirectDraw2, first(kDirectDraw7, 24)};
    directDraw = {"IDirectDraw", kIidDirectDraw, first(kDirectDraw7, 23)};
    directDraw.methods[21].args = 3; // the first SetDisplayMode has no refresh rate or flags
    surface7 = {"IDirectDrawSurface7", kIidSurface7, kSurface7};
    surface4 = {"IDirectDrawSurface4", kIidSurface4, first(kSurface7, 45)};
    surface3 = {"IDirectDrawSurface3", kIidSurface3, first(kSurface7, 40)};
    surface2 = {"IDirectDrawSurface2", kIidSurface2, first(kSurface7, 39)};
    surface = {"IDirectDrawSurface", kIidSurface, first(kSurface7, 36)};
    palette = {"IDirectDrawPalette", kIidPalette,
               with({{"GetCaps", 1}, {"GetEntries", 4}, {"Initialize", 3}, {"SetEntries", 4}})};
    gammaControl = {"IDirectDrawGammaControl", kIidGammaControl, with({{"GetGammaRamp", 2}, {"SetGammaRamp", 2}})};
    clipper = {"IDirectDrawClipper", kIidClipper,
               with({{"GetClipList", 3},
                     {"GetHWnd", 1},
                     {"Initialize", 2},
                     {"IsClipListChanged", 1},
                     {"SetClipList", 2},
                     {"SetHWnd", 2}})};
    direct3d = {"IDirect3D", kIidDirect3D,
                with({{"Initialize", 1},
                      {"EnumDevices", 2},
                      {"CreateLight", 2},
                      {"CreateMaterial", 2},
                      {"CreateViewport", 2},
                      {"FindDevice", 2}})};
    direct3d2 = {"IDirect3D2", kIidDirect3D2,
                 with({{"EnumDevices", 2},
                       {"CreateLight", 2},
                       {"CreateMaterial", 2},
                       {"CreateViewport", 2},
                       {"FindDevice", 2},
                       {"CreateDevice", 3}})};
    direct3d3 = {"IDirect3D3", kIidDirect3D3,
                 with({{"EnumDevices", 2},
                       {"CreateLight", 2},
                       {"CreateMaterial", 2},
                       {"CreateViewport", 2},
                       {"FindDevice", 2},
                       {"CreateDevice", 4},
                       {"CreateVertexBuffer", 4},
                       {"EnumZBufferFormats", 3},
                       {"EvictManagedTextures", 0}})};
    device1 = {"IDirect3DDevice", kIidDevice1,
               with({{"Initialize", 3},
                     {"GetCaps", 2},
                     {"SwapTextureHandles", 2},
                     {"CreateExecuteBuffer", 3},
                     {"GetStats", 1},
                     {"Execute", 3},
                     {"AddViewport", 1},
                     {"DeleteViewport", 1},
                     {"NextViewport", 3},
                     {"Pick", 4},
                     {"GetPickRecords", 2},
                     {"EnumTextureFormats", 2},
                     {"CreateMatrix", 1},
                     {"SetMatrix", 2},
                     {"GetMatrix", 2},
                     {"DeleteMatrix", 1},
                     {"BeginScene", 0},
                     {"EndScene", 0},
                     {"GetDirect3D", 1}})};
    executeBuffer = {"IDirect3DExecuteBuffer", kIidExecuteBuffer,
                     with({{"Initialize", 2},
                           {"Lock", 1},
                           {"Unlock", 0},
                           {"SetExecuteData", 1},
                           {"GetExecuteData", 1},
                           {"Validate", 4},
                           {"Optimize", 1}})};
    const std::vector<ComInterface::Method> viewportMethods = with({{"Initialize", 1},
                                                                    {"GetViewport", 1},
                                                                    {"SetViewport", 1},
                                                                    {"TransformVertices", 4},
                                                                    {"LightElements", 2},
                                                                    {"SetBackground", 1},
                                                                    {"GetBackground", 2},
                                                                    {"SetBackgroundDepth", 1},
                                                                    {"GetBackgroundDepth", 2},
                                                                    {"Clear", 3},
                                                                    {"AddLight", 1},
                                                                    {"DeleteLight", 1},
                                                                    {"NextLight", 3},
                                                                    {"GetViewport2", 1}, // IDirect3DViewport2
                                                                    {"SetViewport2", 1},
                                                                    {"SetBackgroundDepth2", 1}, // IDirect3DViewport3
                                                                    {"GetBackgroundDepth2", 2},
                                                                    {"Clear2", 6}});
    viewport = {"IDirect3DViewport", kIidViewport, first(viewportMethods, 16)};
    viewport2 = {"IDirect3DViewport2", kIidViewport2, first(viewportMethods, 18)};
    viewport3 = {"IDirect3DViewport3", kIidViewport3, viewportMethods};
    material = {"IDirect3DMaterial", kIidMaterial,
                with({{"Initialize", 1},
                      {"SetMaterial", 1},
                      {"GetMaterial", 1},
                      {"GetHandle", 2},
                      {"Reserve", 0},
                      {"Unreserve", 0}})};
    material2 = {"IDirect3DMaterial2", kIidMaterial2, with({{"SetMaterial", 1}, {"GetMaterial", 1}, {"GetHandle", 2}})};
    material3 = {"IDirect3DMaterial3", kIidMaterial3, material2.methods};
    light = {"IDirect3DLight", kIidLight, with({{"Initialize", 1}, {"SetLight", 1}, {"GetLight", 1}})};
    texture = {"IDirect3DTexture", kIidTexture,
               with({{"Initialize", 2}, {"GetHandle", 2}, {"PaletteChanged", 2}, {"Load", 1}, {"Unload", 0}})};
    texture2 = {"IDirect3DTexture2", kIidTexture2, with({{"GetHandle", 2}, {"PaletteChanged", 2}, {"Load", 1}})};
    direct3d7 = {"IDirect3D7", kIidDirect3D7,
                 with({{"EnumDevices", 2},
                       {"CreateDevice", 3},
                       {"CreateVertexBuffer", 3},
                       {"EnumZBufferFormats", 3},
                       {"EvictManagedTextures", 0}})};
    device2 = {"IDirect3DDevice2", kIidDevice2,
               with({{"GetCaps", 2},
                     {"SwapTextureHandles", 2},
                     {"GetStats", 1},
                     {"AddViewport", 1},
                     {"DeleteViewport", 1},
                     {"NextViewport", 3},
                     {"EnumTextureFormats", 2},
                     {"BeginScene", 0},
                     {"EndScene", 0},
                     {"GetDirect3D", 1},
                     {"SetCurrentViewport", 1},
                     {"GetCurrentViewport", 1},
                     {"SetRenderTarget", 2},
                     {"GetRenderTarget", 1},
                     {"Begin", 3},
                     {"BeginIndexed", 5},
                     {"Vertex", 1},
                     {"Index", 1},
                     {"End", 1},
                     {"GetRenderState", 2},
                     {"SetRenderState", 2},
                     {"GetLightState", 2},
                     {"SetLightState", 2},
                     {"SetTransform", 2},
                     {"GetTransform", 2},
                     {"MultiplyTransform", 2},
                     {"DrawPrimitive", 5},
                     {"DrawIndexedPrimitive", 7},
                     {"SetClipStatus", 1},
                     {"GetClipStatus", 1}})};
    device3 = {"IDirect3DDevice3", kIidDevice3,
               with({{"GetCaps", 2},
                     {"GetStats", 1},
                     {"AddViewport", 1},
                     {"DeleteViewport", 1},
                     {"NextViewport", 3},
                     {"EnumTextureFormats", 2},
                     {"BeginScene", 0},
                     {"EndScene", 0},
                     {"GetDirect3D", 1},
                     {"SetCurrentViewport", 1},
                     {"GetCurrentViewport", 1},
                     {"SetRenderTarget", 2},
                     {"GetRenderTarget", 1},
                     {"Begin", 3},
                     {"BeginIndexed", 5},
                     {"Vertex", 1},
                     {"Index", 1},
                     {"End", 1},
                     {"GetRenderState", 2},
                     {"SetRenderState", 2},
                     {"GetLightState", 2},
                     {"SetLightState", 2},
                     {"SetTransform", 2},
                     {"GetTransform", 2},
                     {"MultiplyTransform", 2},
                     {"DrawPrimitive", 5},
                     {"DrawIndexedPrimitive", 7},
                     {"SetClipStatus", 1},
                     {"GetClipStatus", 1},
                     {"DrawPrimitiveStrided", 5},
                     {"DrawIndexedPrimitiveStrided", 7},
                     {"DrawPrimitiveVB", 5},
                     {"DrawIndexedPrimitiveVB", 5},
                     {"ComputeSphereVisibility", 5},
                     {"GetTexture", 2},
                     {"SetTexture", 2},
                     {"GetTextureStageState", 3},
                     {"SetTextureStageState", 3},
                     {"ValidateDevice", 1}})};
    device7 = {"IDirect3DDevice7", kIidDevice7,
               with({{"GetCaps", 1},
                     {"EnumTextureFormats", 2},
                     {"BeginScene", 0},
                     {"EndScene", 0},
                     {"GetDirect3D", 1},
                     {"SetRenderTarget", 2},
                     {"GetRenderTarget", 1},
                     {"Clear", 6},
                     {"SetTransform", 2},
                     {"GetTransform", 2},
                     {"SetViewport", 1},
                     {"MultiplyTransform", 2},
                     {"GetViewport", 1},
                     {"SetMaterial", 1},
                     {"GetMaterial", 1},
                     {"SetLight", 2},
                     {"GetLight", 2},
                     {"SetRenderState", 2},
                     {"GetRenderState", 2},
                     {"BeginStateBlock", 0},
                     {"EndStateBlock", 1},
                     {"PreLoad", 1},
                     {"DrawPrimitive", 5},
                     {"DrawIndexedPrimitive", 7},
                     {"SetClipStatus", 1},
                     {"GetClipStatus", 1},
                     {"DrawPrimitiveStrided", 5},
                     {"DrawIndexedPrimitiveStrided", 7},
                     {"DrawPrimitiveVB", 5},
                     {"DrawIndexedPrimitiveVB", 7},
                     {"ComputeSphereVisibility", 5},
                     {"GetTexture", 2},
                     {"SetTexture", 2},
                     {"GetTextureStageState", 3},
                     {"SetTextureStageState", 3},
                     {"ValidateDevice", 1},
                     {"ApplyStateBlock", 1},
                     {"CaptureStateBlock", 1},
                     {"DeleteStateBlock", 1},
                     {"CreateStateBlock", 2},
                     {"Load", 5},
                     {"LightEnable", 2},
                     {"GetLightEnable", 2},
                     {"SetClipPlane", 2},
                     {"GetClipPlane", 2},
                     {"GetInfo", 3}})};
    vertexBuffer = {
        "IDirect3DVertexBuffer", kIidVertexBuffer,
        with({{"Lock", 3}, {"Unlock", 0}, {"ProcessVertices", 7}, {"GetVertexBufferDesc", 1}, {"Optimize", 2}})};
    vertexBuffer7 = {"IDirect3DVertexBuffer7", kIidVertexBuffer7,
                     with({{"Lock", 3},
                           {"Unlock", 0},
                           {"ProcessVertices", 7},
                           {"GetVertexBufferDesc", 1},
                           {"Optimize", 2},
                           {"ProcessVerticesStrided", 7}})};
    // Direct3D 8's, as the DirectX 8 SDK's d3d8.h declares them.
    direct3d8 = {"IDirect3D8", "{1dd9e8da-1c77-4d40-b0cf-98fefdff9512}",
                 with({{"RegisterSoftwareDevice", 1},
                       {"GetAdapterCount", 0},
                       {"GetAdapterIdentifier", 3},
                       {"GetAdapterModeCount", 1},
                       {"EnumAdapterModes", 3},
                       {"GetAdapterDisplayMode", 2},
                       {"CheckDeviceType", 5},
                       {"CheckDeviceFormat", 6},
                       {"CheckDeviceMultiSampleType", 5},
                       {"CheckDepthStencilMatch", 5},
                       {"GetDeviceCaps", 3},
                       {"GetAdapterMonitor", 1},
                       {"CreateDevice", 6}})};
    device8 = {"IDirect3DDevice8", "{7385e5df-8fe8-41d5-86b6-d7b48547b6cf}",
               with({{"TestCooperativeLevel", 0},
                     {"GetAvailableTextureMem", 0},
                     {"ResourceManagerDiscardBytes", 1},
                     {"GetDirect3D", 1},
                     {"GetDeviceCaps", 1},
                     {"GetDisplayMode", 1},
                     {"GetCreationParameters", 1},
                     {"SetCursorProperties", 3},
                     {"SetCursorPosition", 3},
                     {"ShowCursor", 1},
                     {"CreateAdditionalSwapChain", 2},
                     {"Reset", 1},
                     {"Present", 4},
                     {"GetBackBuffer", 3},
                     {"GetRasterStatus", 1},
                     {"SetGammaRamp", 2},
                     {"GetGammaRamp", 1},
                     {"CreateTexture", 7},
                     {"CreateVolumeTexture", 8},
                     {"CreateCubeTexture", 6},
                     {"CreateVertexBuffer", 5},
                     {"CreateIndexBuffer", 5},
                     {"CreateRenderTarget", 6},
                     {"CreateDepthStencilSurface", 5},
                     {"CreateImageSurface", 4},
                     {"CopyRects", 5},
                     {"UpdateTexture", 2},
                     {"GetFrontBuffer", 1},
                     {"SetRenderTarget", 2},
                     {"GetRenderTarget", 1},
                     {"GetDepthStencilSurface", 1},
                     {"BeginScene", 0},
                     {"EndScene", 0},
                     {"Clear", 6},
                     {"SetTransform", 2},
                     {"GetTransform", 2},
                     {"MultiplyTransform", 2},
                     {"SetViewport", 1},
                     {"GetViewport", 1},
                     {"SetMaterial", 1},
                     {"GetMaterial", 1},
                     {"SetLight", 2},
                     {"GetLight", 2},
                     {"LightEnable", 2},
                     {"GetLightEnable", 2},
                     {"SetClipPlane", 2},
                     {"GetClipPlane", 2},
                     {"SetRenderState", 2},
                     {"GetRenderState", 2},
                     {"BeginStateBlock", 0},
                     {"EndStateBlock", 1},
                     {"ApplyStateBlock", 1},
                     {"CaptureStateBlock", 1},
                     {"DeleteStateBlock", 1},
                     {"CreateStateBlock", 2},
                     {"SetClipStatus", 1},
                     {"GetClipStatus", 1},
                     {"GetTexture", 2},
                     {"SetTexture", 2},
                     {"GetTextureStageState", 3},
                     {"SetTextureStageState", 3},
                     {"ValidateDevice", 1},
                     {"GetInfo", 3},
                     {"SetPaletteEntries", 2},
                     {"GetPaletteEntries", 2},
                     {"SetCurrentTexturePalette", 1},
                     {"GetCurrentTexturePalette", 1},
                     {"DrawPrimitive", 3},
                     {"DrawIndexedPrimitive", 5},
                     {"DrawPrimitiveUP", 4},
                     {"DrawIndexedPrimitiveUP", 8},
                     {"ProcessVertices", 5},
                     {"CreateVertexShader", 4},
                     {"SetVertexShader", 1},
                     {"GetVertexShader", 1},
                     {"DeleteVertexShader", 1},
                     {"SetVertexShaderConstant", 3},
                     {"GetVertexShaderConstant", 3},
                     {"GetVertexShaderDeclaration", 3},
                     {"GetVertexShaderFunction", 3},
                     {"SetStreamSource", 3},
                     {"GetStreamSource", 3},
                     {"SetIndices", 2},
                     {"GetIndices", 2},
                     {"CreatePixelShader", 2},
                     {"SetPixelShader", 1},
                     {"GetPixelShader", 1},
                     {"DeletePixelShader", 1},
                     {"SetPixelShaderConstant", 3},
                     {"GetPixelShaderConstant", 3},
                     {"GetPixelShaderFunction", 3},
                     {"DrawRectPatch", 3},
                     {"DrawTriPatch", 3},
                     {"DeletePatch", 1}})};
    surface8 = {"IDirect3DSurface8", "{b96eebca-b326-4ea5-882f-2ff5bae021dd}",
                with({{"GetDevice", 1},
                      {"SetPrivateData", 4},
                      {"GetPrivateData", 3},
                      {"FreePrivateData", 1},
                      {"GetContainer", 2},
                      {"GetDesc", 1},
                      {"LockRect", 3},
                      {"UnlockRect", 0}})};
    texture8 = {"IDirect3DTexture8", "{e4cdd575-2866-4f01-b12e-7eece1ec9358}",
                with({{"GetDevice", 1},
                      {"SetPrivateData", 4},
                      {"GetPrivateData", 3},
                      {"FreePrivateData", 1},
                      {"SetPriority", 1},
                      {"GetPriority", 0},
                      {"PreLoad", 0},
                      {"GetType", 0},
                      {"SetLOD", 1},
                      {"GetLOD", 0},
                      {"GetLevelCount", 0},
                      {"GetLevelDesc", 2},
                      {"GetSurfaceLevel", 2},
                      {"LockRect", 4},
                      {"UnlockRect", 1},
                      {"AddDirtyRect", 1}})};
    cubeTexture8 = {"IDirect3DCubeTexture8", "{3ee5b968-2aca-4c34-8bb5-7e0c3d19b750}",
                    with({{"GetDevice", 1},
                          {"SetPrivateData", 4},
                          {"GetPrivateData", 3},
                          {"FreePrivateData", 1},
                          {"SetPriority", 1},
                          {"GetPriority", 0},
                          {"PreLoad", 0},
                          {"GetType", 0},
                          {"SetLOD", 1},
                          {"GetLOD", 0},
                          {"GetLevelCount", 0},
                          {"GetLevelDesc", 2},
                          {"GetCubeMapSurface", 3},
                          {"LockRect", 5},
                          {"UnlockRect", 2},
                          {"AddDirtyRect", 2}})};
    vertexBuffer8 = {"IDirect3DVertexBuffer8", "{8aeeeac7-05f9-44d4-b591-000b0df1cb95}",
                     with({{"GetDevice", 1},
                           {"SetPrivateData", 4},
                           {"GetPrivateData", 3},
                           {"FreePrivateData", 1},
                           {"SetPriority", 1},
                           {"GetPriority", 0},
                           {"PreLoad", 0},
                           {"GetType", 0},
                           {"Lock", 4},
                           {"Unlock", 0},
                           {"GetDesc", 1}})};
    indexBuffer8 = {"IDirect3DIndexBuffer8", "{0e689c9a-053d-44a0-9d92-db0e3d750f86}",
                    with({{"GetDevice", 1},
                          {"SetPrivateData", 4},
                          {"GetPrivateData", 3},
                          {"FreePrivateData", 1},
                          {"SetPriority", 1},
                          {"GetPriority", 0},
                          {"PreLoad", 0},
                          {"GetType", 0},
                          {"Lock", 4},
                          {"Unlock", 0},
                          {"GetDesc", 1}})};
}

} // namespace reluva::x86::dx
