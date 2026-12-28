// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/retained.h"

#include <utility>

namespace reluva::x86::rm {

const char *const kIidObject = "{eb16cb00-d271-11ce-ac48-0000c03825a1}";
const char *const kIidVisual = "{eb16cb04-d271-11ce-ac48-0000c03825a1}";

namespace {

const std::vector<ComInterface::Method> kUnknown = {{"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}};
// IDirect3DRMObject's, which every Retained Mode interface but IDirect3DRM
// starts with.
const std::vector<ComInterface::Method> kObject = {
    {"Clone", 3},      {"AddDestroyCallback", 2}, {"DeleteDestroyCallback", 2},
    {"SetAppData", 1}, {"GetAppData", 0},         {"SetName", 1},
    {"GetName", 2},    {"GetClassName", 2}};

std::vector<ComInterface::Method> with(std::vector<ComInterface::Method> m) {
    m.insert(m.begin(), kUnknown.begin(), kUnknown.end());
    return m;
}

std::vector<ComInterface::Method> withObject(std::vector<ComInterface::Method> m) {
    m.insert(m.begin(), kObject.begin(), kObject.end());
    return with(std::move(m));
}

// IDirect3DRM and IDirect3DRM2 (which adds CreateProgressiveMesh, and takes
// a resource by module, name and type).
std::vector<ComInterface::Method> rmMethods(bool two) {
    std::vector<ComInterface::Method> m = {{"CreateObject", 4},
                                           {"CreateFrame", 2},
                                           {"CreateMesh", 1},
                                           {"CreateMeshBuilder", 1},
                                           {"CreateFace", 1},
                                           {"CreateAnimation", 1},
                                           {"CreateAnimationSet", 1},
                                           {"CreateTexture", 2},
                                           {"CreateLight", 3},
                                           {"CreateLightRGB", 5},
                                           {"CreateMaterial", 2},
                                           {"CreateDevice", 3},
                                           {"CreateDeviceFromSurface", 4},
                                           {"CreateDeviceFromD3D", 3},
                                           {"CreateDeviceFromClipper", 5},
                                           {"CreateTextureFromSurface", 2},
                                           {"CreateShadow", 9},
                                           {"CreateViewport", 7},
                                           {"CreateWrap", 16},
                                           {"CreateUserVisual", 3},
                                           {"LoadTexture", 2},
                                           {"LoadTextureFromResource", two ? 4 : 2},
                                           {"SetSearchPath", 1},
                                           {"AddSearchPath", 1},
                                           {"GetSearchPath", 2},
                                           {"SetDefaultTextureColors", 1},
                                           {"SetDefaultTextureShades", 1},
                                           {"GetDevices", 1},
                                           {"GetNamedObject", 2},
                                           {"EnumerateObjects", 2},
                                           {"Load", 10},
                                           {"Tick", 1}};
    if (two)
        m.push_back({"CreateProgressiveMesh", 1});
    return with(std::move(m));
}

// IDirect3DRMFrame and IDirect3DRMFrame2, which adds to its end.
std::vector<ComInterface::Method> frameMethods(bool two) {
    std::vector<ComInterface::Method> m = {{"AddChild", 1},
                                           {"AddLight", 1},
                                           {"AddMoveCallback", 2},
                                           {"AddTransform", 2},
                                           {"AddTranslation", 4},
                                           {"AddScale", 4},
                                           {"AddRotation", 5},
                                           {"AddVisual", 1},
                                           {"GetChildren", 1},
                                           {"GetColor", 0},
                                           {"GetLights", 1},
                                           {"GetMaterialMode", 0},
                                           {"GetParent", 1},
                                           {"GetPosition", 2},
                                           {"GetRotation", 3},
                                           {"GetScene", 1},
                                           {"GetSortMode", 0},
                                           {"GetTexture", 1},
                                           {"GetTransform", 1},
                                           {"GetVelocity", 3},
                                           {"GetOrientation", 3},
                                           {"GetVisuals", 1},
                                           {"GetTextureTopology", 2},
                                           {"InverseTransform", 2},
                                           {"Load", 5},
                                           {"LookAt", 3},
                                           {"Move", 1},
                                           {"DeleteChild", 1},
                                           {"DeleteLight", 1},
                                           {"DeleteMoveCallback", 2},
                                           {"DeleteVisual", 1},
                                           {"GetSceneBackground", 0},
                                           {"GetSceneBackgroundDepth", 1},
                                           {"GetSceneFogColor", 0},
                                           {"GetSceneFogEnable", 0},
                                           {"GetSceneFogMode", 0},
                                           {"GetSceneFogParams", 3},
                                           {"SetSceneBackground", 1},
                                           {"SetSceneBackgroundRGB", 3},
                                           {"SetSceneBackgroundDepth", 1},
                                           {"SetSceneBackgroundImage", 1},
                                           {"SetSceneFogEnable", 1},
                                           {"SetSceneFogColor", 1},
                                           {"SetSceneFogMode", 1},
                                           {"SetSceneFogParams", 3},
                                           {"SetColor", 1},
                                           {"SetColorRGB", 3},
                                           {"GetZbufferMode", 0},
                                           {"SetMaterialMode", 1},
                                           {"SetOrientation", 7},
                                           {"SetPosition", 4},
                                           {"SetRotation", 5},
                                           {"SetSortMode", 1},
                                           {"SetTexture", 1},
                                           {"SetTextureTopology", 2},
                                           {"SetVelocity", 5},
                                           {"SetZbufferMode", 1},
                                           {"Transform", 2}};
    if (two) {
        const std::vector<ComInterface::Method> more = {
            {"AddMoveCallback2", 3}, {"GetBox", 1},         {"GetBoxEnable", 0},
            {"GetAxes", 2},          {"GetMaterial", 1},    {"GetInheritAxes", 0},
            {"GetHierarchyBox", 1},  {"SetBox", 1},         {"SetBoxEnable", 1},
            {"SetAxes", 6},          {"SetInheritAxes", 1}, {"SetMaterial", 1},
            {"SetQuaternion", 2},    {"RayPick", 4},        {"Save", 3}};
        m.insert(m.end(), more.begin(), more.end());
    }
    return withObject(std::move(m));
}

// IDirect3DRMDevice and IDirect3DRMDevice2, which adds to its end.
std::vector<ComInterface::Method> deviceMethods(bool two) {
    std::vector<ComInterface::Method> m = {{"Init", 2},
                                           {"InitFromD3D", 2},
                                           {"InitFromClipper", 4},
                                           {"Update", 0},
                                           {"AddUpdateCallback", 2},
                                           {"DeleteUpdateCallback", 2},
                                           {"SetBufferCount", 1},
                                           {"GetBufferCount", 0},
                                           {"SetDither", 1},
                                           {"SetShades", 1},
                                           {"SetQuality", 1},
                                           {"SetTextureQuality", 1},
                                           {"GetViewports", 1},
                                           {"GetDither", 0},
                                           {"GetShades", 0},
                                           {"GetHeight", 0},
                                           {"GetWidth", 0},
                                           {"GetTrianglesDrawn", 0},
                                           {"GetWireframeOptions", 0},
                                           {"GetQuality", 0},
                                           {"GetColorModel", 0},
                                           {"GetTextureQuality", 0},
                                           {"GetDirect3DDevice", 1}};
    if (two) {
        const std::vector<ComInterface::Method> more = {{"InitFromD3D2", 2},
                                                        {"InitFromSurface", 3},
                                                        {"SetRenderMode", 1},
                                                        {"GetRenderMode", 0},
                                                        {"GetDirect3DDevice2", 1}};
        m.insert(m.end(), more.begin(), more.end());
    }
    return withObject(std::move(m));
}

std::vector<ComInterface::Method> viewportMethods() {
    return withObject({{"Init", 7},
                       {"Clear", 0},
                       {"Render", 1},
                       {"SetFront", 1},
                       {"SetBack", 1},
                       {"SetField", 1},
                       {"SetUniformScaling", 1},
                       {"SetCamera", 1},
                       {"SetProjection", 1},
                       {"Transform", 2},
                       {"InverseTransform", 2},
                       {"Configure", 4},
                       {"ForceUpdate", 4},
                       {"SetPlane", 4},
                       {"GetCamera", 1},
                       {"GetDevice", 1},
                       {"GetPlane", 4},
                       {"Pick", 3},
                       {"GetUniformScaling", 0},
                       {"GetX", 0},
                       {"GetY", 0},
                       {"GetWidth", 0},
                       {"GetHeight", 0},
                       {"GetField", 0},
                       {"GetBack", 0},
                       {"GetFront", 0},
                       {"GetProjection", 0},
                       {"GetDirect3DViewport", 1}});
}

std::vector<ComInterface::Method> lightMethods() {
    return withObject({{"SetType", 1},
                       {"SetColor", 1},
                       {"SetColorRGB", 3},
                       {"SetRange", 1},
                       {"SetUmbra", 1},
                       {"SetPenumbra", 1},
                       {"SetConstantAttenuation", 1},
                       {"SetLinearAttenuation", 1},
                       {"SetQuadraticAttenuation", 1},
                       {"GetRange", 0},
                       {"GetUmbra", 0},
                       {"GetPenumbra", 0},
                       {"GetConstantAttenuation", 0},
                       {"GetLinearAttenuation", 0},
                       {"GetQuadraticAttenuation", 0},
                       {"GetColor", 0},
                       {"GetType", 0},
                       {"SetEnableFrame", 1},
                       {"GetEnableFrame", 1}});
}

std::vector<ComInterface::Method> materialMethods() {
    return withObject({{"SetPower", 1},
                       {"SetSpecular", 3},
                       {"SetEmissive", 3},
                       {"GetPower", 0},
                       {"GetSpecular", 3},
                       {"GetEmissive", 3}});
}

// IDirect3DRMTexture and IDirect3DRMTexture2, which adds to its end.
std::vector<ComInterface::Method> textureMethods(bool two) {
    std::vector<ComInterface::Method> m = {{"InitFromFile", 1},
                                           {"InitFromSurface", 1},
                                           {"InitFromResource", 1},
                                           {"Changed", 2},
                                           {"SetColors", 1},
                                           {"SetShades", 1},
                                           {"SetDecalSize", 2},
                                           {"SetDecalOrigin", 2},
                                           {"SetDecalScale", 1},
                                           {"SetDecalTransparency", 1},
                                           {"SetDecalTransparentColor", 1},
                                           {"GetDecalSize", 2},
                                           {"GetDecalOrigin", 2},
                                           {"GetImage", 0},
                                           {"GetShades", 0},
                                           {"GetColors", 0},
                                           {"GetDecalScale", 0},
                                           {"GetDecalTransparency", 0},
                                           {"GetDecalTransparentColor", 0}};
    if (two) {
        const std::vector<ComInterface::Method> more = {
            {"InitFromImage", 1}, {"InitFromResource2", 3}, {"GenerateMIPMap", 1}};
        m.insert(m.end(), more.begin(), more.end());
    }
    return withObject(std::move(m));
}

std::vector<ComInterface::Method> meshMethods() {
    return withObject({{"Scale", 3},
                       {"Translate", 3},
                       {"GetBox", 1},
                       {"AddGroup", 5},
                       {"SetVertices", 4},
                       {"SetGroupColor", 2},
                       {"SetGroupColorRGB", 4},
                       {"SetGroupMapping", 2},
                       {"SetGroupQuality", 2},
                       {"SetGroupMaterial", 2},
                       {"SetGroupTexture", 2},
                       {"GetGroupCount", 0},
                       {"GetGroup", 6},
                       {"GetVertices", 4},
                       {"GetGroupColor", 1},
                       {"GetGroupMapping", 1},
                       {"GetGroupQuality", 1},
                       {"GetGroupMaterial", 2},
                       {"GetGroupTexture", 2}});
}

// IDirect3DRMMeshBuilder and IDirect3DRMMeshBuilder2, which adds to its end.
std::vector<ComInterface::Method> meshBuilderMethods(bool two) {
    std::vector<ComInterface::Method> m = {{"Load", 5},
                                           {"Save", 3},
                                           {"Scale", 3},
                                           {"Translate", 3},
                                           {"SetColorSource", 1},
                                           {"GetBox", 1},
                                           {"GenerateNormals", 0},
                                           {"GetColorSource", 0},
                                           {"AddMesh", 1},
                                           {"AddMeshBuilder", 1},
                                           {"AddFrame", 1},
                                           {"AddFace", 1},
                                           {"AddFaces", 6},
                                           {"ReserveSpace", 3},
                                           {"SetColorRGB", 3},
                                           {"SetColor", 1},
                                           {"SetTexture", 1},
                                           {"SetMaterial", 1},
                                           {"SetTextureTopology", 2},
                                           {"SetQuality", 1},
                                           {"SetPerspective", 1},
                                           {"SetVertex", 4},
                                           {"SetNormal", 4},
                                           {"SetTextureCoordinates", 3},
                                           {"SetVertexColor", 2},
                                           {"SetVertexColorRGB", 4},
                                           {"GetFaces", 1},
                                           {"GetVertices", 6},
                                           {"GetTextureCoordinates", 3},
                                           {"AddVertex", 3},
                                           {"AddNormal", 3},
                                           {"CreateFace", 1},
                                           {"GetQuality", 0},
                                           {"GetPerspective", 0},
                                           {"GetFaceCount", 0},
                                           {"GetVertexCount", 0},
                                           {"GetVertexColor", 1},
                                           {"CreateMesh", 1}};
    if (two) {
        m.push_back({"GenerateNormals2", 2});
        m.push_back({"GetFace", 2});
    }
    return withObject(std::move(m));
}

std::vector<ComInterface::Method> faceMethods() {
    return withObject({{"AddVertex", 3},
                       {"AddVertexAndNormalIndexed", 2},
                       {"SetColorRGB", 3},
                       {"SetColor", 1},
                       {"SetTexture", 1},
                       {"SetTextureCoordinates", 3},
                       {"SetMaterial", 1},
                       {"SetTextureTopology", 2},
                       {"GetVertex", 3},
                       {"GetVertices", 3},
                       {"GetTextureCoordinates", 3},
                       {"GetTextureTopology", 2},
                       {"GetNormal", 1},
                       {"GetTexture", 1},
                       {"GetMaterial", 1},
                       {"GetVertexCount", 0},
                       {"GetVertexIndex", 1},
                       {"GetTextureCoordinateIndex", 1},
                       {"GetColor", 0}});
}

std::vector<ComInterface::Method> wrapMethods() {
    return withObject({{"Init", 15}, {"Apply", 1}, {"ApplyRelative", 2}});
}

std::vector<ComInterface::Method> animationMethods() {
    return withObject({{"SetOptions", 1},
                       {"AddRotateKey", 2},
                       {"AddPositionKey", 4},
                       {"AddScaleKey", 4},
                       {"DeleteKey", 1},
                       {"SetFrame", 1},
                       {"SetTime", 1},
                       {"GetOptions", 0}});
}

std::vector<ComInterface::Method> animationSetMethods() {
    return withObject({{"AddAnimation", 1}, {"Load", 6}, {"DeleteAnimation", 1}, {"SetTime", 1}});
}

std::vector<ComInterface::Method> progressiveMeshMethods() {
    return withObject({{"Load", 5},
                       {"GetLoadStatus", 1},
                       {"SetMinRenderDetail", 1},
                       {"Abort", 1},
                       {"GetFaceDetail", 1},
                       {"GetVertexDetail", 1},
                       {"SetFaceDetail", 1},
                       {"SetVertexDetail", 1},
                       {"GetFaceDetailRange", 2},
                       {"GetVertexDetailRange", 2},
                       {"GetDetail", 1},
                       {"SetDetail", 1},
                       {"RegisterEvents", 3},
                       {"CreateMesh", 1},
                       {"Duplicate", 1},
                       {"GetBox", 1},
                       {"SetQuality", 1},
                       {"GetQuality", 1}});
}

std::vector<ComInterface::Method> interpolatorMethods() {
    return withObject({{"AttachObject", 1},
                       {"GetAttachedObjects", 1},
                       {"DetachObject", 1},
                       {"SetIndex", 1},
                       {"GetIndex", 0},
                       {"Interpolate", 3}});
}

// IDirect3DRMPickedArray and Picked2Array: no IDirect3DRMObject methods.
std::vector<ComInterface::Method> pickedArrayMethods() {
    return with({{"GetSize", 0}, {"GetPick", 4}});
}

// The arrays of one kind of object (IDirect3DRMFrameArray and the rest): no
// IDirect3DRMObject methods either.
std::vector<ComInterface::Method> arrayMethods() {
    return with({{"GetSize", 0}, {"GetElement", 2}});
}

} // namespace

Interfaces::Interfaces()
    : rm{"IDirect3DRM", "{2bc49361-8327-11cf-ac4a-0000c03825a1}", rmMethods(false), 0},
      rm2{"IDirect3DRM2", "{4516ecc8-8f20-11d0-9b6d-0000c0781bc3}", rmMethods(true), 0},
      frame{"IDirect3DRMFrame", "{eb16cb03-d271-11ce-ac48-0000c03825a1}", frameMethods(false), 0},
      frame2{"IDirect3DRMFrame2", "{c3dfbd60-3988-11d0-9ec2-0000c0291ac3}", frameMethods(true), 0},
      device{"IDirect3DRMDevice", "{e9e19280-6e05-11cf-ac4a-0000c03825a1}", deviceMethods(false), 0},
      device2{"IDirect3DRMDevice2", "{4516ec78-8f20-11d0-9b6d-0000c0781bc3}", deviceMethods(true), 0},
      viewport{"IDirect3DRMViewport", "{eb16cb02-d271-11ce-ac48-0000c03825a1}", viewportMethods(), 0},
      light{"IDirect3DRMLight", "{eb16cb08-d271-11ce-ac48-0000c03825a1}", lightMethods(), 0},
      material{"IDirect3DRMMaterial", "{eb16cb0b-d271-11ce-ac48-0000c03825a1}", materialMethods(), 0},
      texture{"IDirect3DRMTexture", "{eb16cb09-d271-11ce-ac48-0000c03825a1}", textureMethods(false), 0},
      texture2{"IDirect3DRMTexture2", "{120f30c0-1629-11d0-941c-0080c80cfa7b}", textureMethods(true), 0},
      mesh{"IDirect3DRMMesh", "{a3a80d01-6e12-11cf-ac4a-0000c03825a1}", meshMethods(), 0},
      meshBuilder{"IDirect3DRMMeshBuilder", "{a3a80d02-6e12-11cf-ac4a-0000c03825a1}", meshBuilderMethods(false), 0},
      meshBuilder2{"IDirect3DRMMeshBuilder2", "{4516ec77-8f20-11d0-9b6d-0000c0781bc3}", meshBuilderMethods(true), 0},
      face{"IDirect3DRMFace", "{eb16cb07-d271-11ce-ac48-0000c03825a1}", faceMethods(), 0},
      wrap{"IDirect3DRMWrap", "{eb16cb0a-d271-11ce-ac48-0000c03825a1}", wrapMethods(), 0},
      animation{"IDirect3DRMAnimation", "{eb16cb0d-d271-11ce-ac48-0000c03825a1}", animationMethods(), 0},
      animationSet{"IDirect3DRMAnimationSet", "{eb16cb0e-d271-11ce-ac48-0000c03825a1}", animationSetMethods(), 0},
      shadow{"IDirect3DRMShadow", "{af359780-6ba3-11cf-ac4a-0000c03825a1}", withObject({{"Init", 8}}), 0},
      userVisual{"IDirect3DRMUserVisual", "{59163de0-6d43-11cf-ac4a-0000c03825a1}", withObject({{"Init", 2}}), 0},
      progressiveMesh{"IDirect3DRMProgressiveMesh", "{4516ec79-8f20-11d0-9b6d-0000c0781bc3}", progressiveMeshMethods(),
                      0},
      interpolator{"IDirect3DRMInterpolator", "{242f6bc1-3849-11d0-9b6d-0000c0781bc3}", interpolatorMethods(), 0},
      pickedArray{"IDirect3DRMPickedArray", "{eb16cb16-d271-11ce-ac48-0000c03825a1}", pickedArrayMethods(), 0},
      picked2Array{"IDirect3DRMPicked2Array", "{4516ec7b-8f20-11d0-9b6d-0000c0781bc3}", pickedArrayMethods(), 0},
      deviceArray{"IDirect3DRMDeviceArray", "{eb16cb10-d271-11ce-ac48-0000c03825a1}", arrayMethods(), 0},
      viewportArray{"IDirect3DRMViewportArray", "{eb16cb11-d271-11ce-ac48-0000c03825a1}", arrayMethods(), 0},
      frameArray{"IDirect3DRMFrameArray", "{eb16cb12-d271-11ce-ac48-0000c03825a1}", arrayMethods(), 0},
      faceArray{"IDirect3DRMFaceArray", "{eb16cb17-d271-11ce-ac48-0000c03825a1}", arrayMethods(), 0},
      lightArray{"IDirect3DRMLightArray", "{eb16cb14-d271-11ce-ac48-0000c03825a1}", arrayMethods(), 0},
      visualArray{"IDirect3DRMVisualArray", "{eb16cb13-d271-11ce-ac48-0000c03825a1}", arrayMethods(), 0},
      objectArray{"IDirect3DRMObjectArray", "{242f6bc2-3849-11d0-9b6d-0000c0781bc3}", arrayMethods(), 0} {
}

std::vector<ComInterface *> Interfaces::all() {
    return {&rm,          &rm2,          &frame,        &frame2,      &device,          &device2,
            &viewport,    &light,        &material,     &texture,     &texture2,        &mesh,
            &meshBuilder, &meshBuilder2, &face,         &wrap,        &animation,       &animationSet,
            &faceArray,   &pickedArray,  &picked2Array, &deviceArray, &viewportArray,   &frameArray,
            &lightArray,  &visualArray,  &shadow,       &userVisual,  &progressiveMesh, &interpolator,
            &objectArray};
}

} // namespace reluva::x86::rm
