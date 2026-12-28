// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The interfaces' identifiers and methods, in the order of the A3D 3.0 SDK's
// header (ia3dapi.h), which has the earlier versions' too.

#include "emulation/x86/a3d_interfaces.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

using Methods = std::vector<ComInterface::Method>;

const Methods kUnknown = {{"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}};

const Methods kRoot = {{"SetOutputMode", 3},
                       {"GetOutputMode", 3},
                       {"SetResourceManagerMode", 1},
                       {"GetResourceManagerMode", 1},
                       {"SetHFAbsorbFactor", 1},
                       {"GetHFAbsorbFactor", 1},
                       {"RegisterVersion", 1},
                       {"GetSoftwareCaps", 1},
                       {"GetHardwareCaps", 1},
                       {"Clear", 0},
                       {"Flush", 0},
                       {"Compat", 2},
                       {"Init", 3},
                       {"IsFeatureAvailable", 1},
                       {"NewSource", 2},
                       {"DuplicateSource", 2},
                       {"SetCooperativeLevel", 2},
                       {"GetCooperativeLevel", 1},
                       {"SetMaxReflectionDelayTime", 1},
                       {"GetMaxReflectionDelayTime", 1},
                       {"SetCoordinateSystem", 1},
                       {"GetCoordinateSystem", 1},
                       {"SetOutputGain", 1},
                       {"GetOutputGain", 1},
                       {"SetNumFallbackSources", 1},
                       {"GetNumFallbackSources", 1},
                       {"SetRMPriorityBias", 1},
                       {"GetRMPriorityBias", 1},
                       {"DisableViewer", 0},
                       {"SetUnitsPerMeter", 1},
                       {"GetUnitsPerMeter", 1},
                       {"SetDopplerScale", 1},
                       {"GetDopplerScale", 1},
                       {"SetDistanceModelScale", 1},
                       {"GetDistanceModelScale", 1},
                       {"SetEq", 1},
                       {"GetEq", 1},
                       {"Shutdown", 0},
                       {"RegisterApp", 1},
                       {"InitEx", 5},
                       {"NewReverb", 1},
                       {"BindReverb", 1},
                       {"GetStreamingProperties", 2},
                       {"SetStreamingProperties", 2},
                       {"A3dEnumerate", 2},
                       {"UnlockFallbackAC3Decoder", 2},
                       {"SetMaxHardwareSources", 1},
                       {"GetMaxHardwareSources", 1}};

const Methods kListener = {
    {"SetPosition3f", 3},           {"GetPosition3f", 3},           {"SetPosition3fv", 1},
    {"GetPosition3fv", 1},          {"SetOrientationAngles3f", 3},  {"GetOrientationAngles3f", 3},
    {"SetOrientationAngles3fv", 1}, {"GetOrientationAngles3fv", 1}, {"SetOrientation6f", 6},
    {"GetOrientation6f", 6},        {"SetOrientation6fv", 1},       {"GetOrientation6fv", 1},
    {"SetVelocity3f", 3},           {"GetVelocity3f", 3},           {"SetVelocity3fv", 1},
    {"GetVelocity3fv", 1}};

const Methods kGeometry = {{"Enable", 1},
                           {"Disable", 1},
                           {"IsEnabled", 1},
                           {"SetOcclusionMode", 1},
                           {"GetOcclusionMode", 1},
                           {"SetReflectionMode", 1},
                           {"GetReflectionMode", 1},
                           {"SetReflectionGainScale", 1},
                           {"GetReflectionGainScale", 1},
                           {"SetReflectionDelayScale", 1},
                           {"GetReflectionDelayScale", 1},
                           {"PushMatrix", 0},
                           {"PopMatrix", 0},
                           {"LoadIdentity", 0},
                           {"LoadMatrix", 1},
                           {"GetMatrix", 1},
                           {"MultMatrix", 1},
                           {"Translate3f", 3},
                           {"Translate3fv", 1},
                           {"Rotate3f", 4},
                           {"Rotate3fv", 2},
                           {"Scale3f", 3},
                           {"Scale3fv", 1},
                           {"Begin", 1},
                           {"End", 0},
                           {"Vertex3f", 3},
                           {"Vertex3fv", 1},
                           {"Normal3f", 3},
                           {"Normal3fv", 1},
                           {"Tag", 1},
                           {"SetOpeningFactorf", 1},
                           {"SetOpeningFactorfv", 1},
                           {"NewMaterial", 1},
                           {"BindMaterial", 1},
                           {"NewList", 1},
                           {"BindListener", 0},
                           {"BindSource", 1},
                           {"NewEnvironment", 1},
                           {"BindEnvironment", 1},
                           {"SetRenderMode", 1},
                           {"GetRenderMode", 1},
                           {"SetPolygonBloatFactor", 1},
                           {"GetPolygonBloatFactor", 1},
                           {"SetReflectionUpdateInterval", 1},
                           {"GetReflectionUpdateInterval", 1},
                           {"SetOcclusionUpdateInterval", 1},
                           {"GetOcclusionUpdateInterval", 1},
                           {"SetGeomReverbParam", 1},
                           {"GetGeomReverbParam", 1}};

const Methods kSource = {{"LoadWaveFile", 1},
                         {"LoadWaveData", 2},
                         {"AllocateAudioData", 1},
                         {"FreeAudioData", 0},
                         {"SetAudioFormat", 1},
                         {"GetAudioFormat", 1},
                         {"GetAudioSize", 0},
                         {"GetType", 1},
                         {"Lock", 7},
                         {"Unlock", 4},
                         {"Play", 1},
                         {"Stop", 0},
                         {"Rewind", 0},
                         {"SetPlayTime", 1},
                         {"GetPlayTime", 1},
                         {"SetPlayPosition", 1},
                         {"GetPlayPosition", 1},
                         {"SetPosition3f", 3},
                         {"GetPosition3f", 3},
                         {"SetPosition3fv", 1},
                         {"GetPosition3fv", 1},
                         {"SetOrientationAngles3f", 3},
                         {"GetOrientationAngles3f", 3},
                         {"SetOrientationAngles3fv", 1},
                         {"GetOrientationAngles3fv", 1},
                         {"SetOrientation6f", 6},
                         {"GetOrientation6f", 6},
                         {"SetOrientation6fv", 1},
                         {"GetOrientation6fv", 1},
                         {"SetVelocity3f", 3},
                         {"GetVelocity3f", 3},
                         {"SetVelocity3fv", 1},
                         {"GetVelocity3fv", 1},
                         {"SetCone", 3},
                         {"GetCone", 3},
                         {"SetMinMaxDistance", 3},
                         {"GetMinMaxDistance", 3},
                         {"SetGain", 1},
                         {"GetGain", 1},
                         {"SetPitch", 1},
                         {"GetPitch", 1},
                         {"SetDopplerScale", 1},
                         {"GetDopplerScale", 1},
                         {"SetDistanceModelScale", 1},
                         {"GetDistanceModelScale", 1},
                         {"SetEq", 1},
                         {"GetEq", 1},
                         {"SetPriority", 1},
                         {"GetPriority", 1},
                         {"SetRenderMode", 1},
                         {"GetRenderMode", 1},
                         {"GetAudibility", 1},
                         {"GetOcclusionFactor", 1},
                         {"GetStatus", 1},
                         {"SetPanValues", 2},
                         {"GetPanValues", 2},
                         {"SetPlayEvent", 2},
                         {"ClearPlayEvents", 0},
                         {"SetTransformMode", 1},
                         {"GetTransformMode", 1},
                         {"SetReflectionDelayScale", 1},
                         {"GetReflectionDelayScale", 1},
                         {"SetReflectionGainScale", 1},
                         {"GetReflectionGainScale", 1},
                         {"SetVolumetricBounds", 3},
                         {"GetVolumetricBounds", 3},
                         {"SetVolumetricDamping", 1},
                         {"GetVolumetricDamping", 1},
                         {"SetReverbMix", 2},
                         {"GetReverbMix", 2},
                         {"NewManualReflection", 1},
                         {"FreeManualReflections", 0},
                         {"GetNumManualReflections", 1},
                         {"LoadFile", 2},
                         {"GetCaps", 1}};

// What A3D 3 calls the methods it renamed, and their names before.
constexpr std::array<std::pair<std::string_view, const char *>, 11> kRenamed{{{"AllocateAudioData", "AllocateWaveData"},
                                                                              {"FreeAudioData", "FreeWaveData"},
                                                                              {"SetAudioFormat", "SetWaveFormat"},
                                                                              {"GetAudioFormat", "GetWaveFormat"},
                                                                              {"GetAudioSize", "GetWaveSize"},
                                                                              {"SetPlayTime", "SetWaveTime"},
                                                                              {"GetPlayTime", "GetWaveTime"},
                                                                              {"SetPlayPosition", "SetWavePosition"},
                                                                              {"GetPlayPosition", "GetWavePosition"},
                                                                              {"SetPlayEvent", "SetWaveEvent"},
                                                                              {"ClearPlayEvents", "ClearWaveEvents"}}};

const Methods kList = {{"Begin", 0}, {"End", 0}, {"Call", 0}, {"EnableBoundingVol", 0}};

const Methods kMaterial = {{"Load", 1},
                           {"Save", 1},
                           {"UnSerialize", 2},
                           {"Serialize", 2},
                           {"Duplicate", 1},
                           {"SetNameID", 1},
                           {"GetNameID", 2},
                           {"SelectPreset", 1},
                           {"GetClosestPreset", 1},
                           {"SetReflectance", 2},
                           {"GetReflectance", 2},
                           {"SetTransmittance", 2},
                           {"GetTransmittance", 2}};

// The first `count` of a table's methods, after IUnknown's.
Methods first(const Methods &table, size_t count) {
    Methods out = kUnknown;
    out.insert(out.end(), table.begin(), table.begin() + std::ptrdiff_t(count));
    return out;
}

} // namespace

ComInterface a3dRoot(A3dVersion version) {
    struct Version {
        const char *name;
        const char *iid;
        size_t methods;
    };
    static const std::array<Version, 5> kVersions{{
        {"IA3d", "{d8f1eee1-f634-11cf-8700-00a0245d918b}", 6},
        {"IA3d2", "{fb80d1e0-98d3-11d1-90fb-006008a1f441}", 9},
        {"IA3d3", "{c398e560-d90b-11d1-90fb-006008a1f441}", 26},
        {"IA3d4", "{e4c40280-ccba-11d2-9dcf-00500411582f}", 39},
        {"IA3d5", "{9ae07221-8ac4-11d3-b6aa-00600879f3ee}", kRoot.size()},
    }};
    const Version &v = kVersions[size_t(version)];
    return {v.name, v.iid, first(kRoot, v.methods), 0};
}

ComInterface a3dListener() {
    return {"IA3dListener", "{c398e563-d90b-11d1-90fb-006008a1f441}", first(kListener, kListener.size()), 0};
}

ComInterface a3dList() {
    return {"IA3dList", "{c398e564-d90b-11d1-90fb-006008a1f441}", first(kList, kList.size()), 0};
}

ComInterface a3dMaterial() {
    return {"IA3dMaterial", "{c398e565-d90b-11d1-90fb-006008a1f441}", first(kMaterial, kMaterial.size()), 0};
}

ComInterface a3dGeometry(bool version3) {
    if (version3)
        return {"IA3dGeom2", "{4730c6c2-b797-11d3-a33d-00104b67d10e}", first(kGeometry, kGeometry.size()), 0};
    return {"IA3dGeom", "{c398e561-d90b-11d1-90fb-006008a1f441}", first(kGeometry, 47), 0};
}

ComInterface a3dSource(bool version3) {
    if (version3)
        return {"IA3dSource2", "{3d54c5c1-2a5c-11d3-a87f-00600879f3ee}", first(kSource, kSource.size()), 0};
    ComInterface out{"IA3dSource", "{c398e562-d90b-11d1-90fb-006008a1f441}", first(kSource, 64), 0};
    for (ComInterface::Method &m : out.methods)
        m.name = a3dSourceMethod(m.name);
    return out;
}

const char *a3dSourceMethod(const char *name) {
    const auto it = std::find_if(kRenamed.begin(), kRenamed.end(), [&](const auto &r) { return r.first == name; });
    return it == kRenamed.end() ? name : it->second;
}

} // namespace reluva::x86
