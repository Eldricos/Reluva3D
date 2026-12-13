// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/render/lighting.h"

#include "engines/awe/games.h"

#include <algorithm>
#include <cmath>

namespace reluva::awe {

namespace {

// A colour through D3DRS_AMBIENT: each channel times 255, truncated, in a
// byte (0x427160).
Rgb throughByte(const Rgb &c) {
    Rgb out;
    for (size_t k = 0; k < 3; k++)
        out[k] = float(int(c[k] * 255.0f) & 0xff) / 255.0f;
    return out;
}

int sceneFlag(const Ac2Scene &scene, const char *tag) {
    for (const Ac2Record &r : scene.records)
        if (r.tag == tag)
            return r.i("value");
    return 0;
}

// A field, or what the object's constructor leaves when the record ends
// before it.
float num(const Ac2Record &r, const char *name, float otherwise) {
    const Ac2Value *v = r.field(name);
    return v ? v->f() : otherwise;
}

Rgb rgb(const Ac2Record &r, const char *red, const char *green, const char *blue, const Rgb &otherwise) {
    return {num(r, red, otherwise[0]), num(r, green, otherwise[1]), num(r, blue, otherwise[2])};
}

} // namespace

bool nightLighting(const Ac2Scene &scene, int timeOfDay, bool lateNight) {
    if (sceneFlag(scene, "NVNT"))
        return false;
    return (lateNight && timeOfDay == 2) || (timeOfDay == 1 && sceneFlag(scene, "OUTD"));
}

bool nightPictureTint(const Ac2Scene &scene, const GameState &state, Rgb &tint) {
    // Time 1 or more outdoors, or 2 in a scene marked FAKE (three
    // close-ups); NVNT isn't asked (ac.exe 0x42e89c).
    const LightingRules rules = state.game ? state.game->lighting : LightingRules{};
    if (rules.nightPictures[0] == 0 && rules.nightPictures[1] == 0 && rules.nightPictures[2] == 0)
        return false;
    const auto t = state.values.find("time");
    const int time = t == state.values.end() ? 0 : t->second;
    if (!((time >= 1 && sceneFlag(scene, "OUTD")) || (time >= 2 && sceneFlag(scene, "FAKE"))))
        return false;
    tint = {rules.nightPictures[0], rules.nightPictures[1], rules.nightPictures[2]};
    return true;
}

bool nightOutdoorTint(const Ac2Scene &scene, const GameState &state, Rgb &tint) {
    const LightingRules rules = state.game ? state.game->lighting : LightingRules{};
    if (rules.nightPictures[0] == 0 && rules.nightPictures[1] == 0 && rules.nightPictures[2] == 0)
        return false;
    const auto t = state.values.find("time");
    if (t == state.values.end() || t->second < 1 || !sceneFlag(scene, "OUTD"))
        return false;
    tint = {rules.nightPictures[0], rules.nightPictures[1], rules.nightPictures[2]};
    return true;
}

void replaceLights(Ac2Scene &scene) {
    // Found by 0x42d2e0, copied by the light's vtable +0x38.
    for (size_t i = 0; i < scene.records.size();) {
        const Ac2Record &r = scene.records[i];
        if (r.tag != "LITE" || r.i("b6c") == 0) {
            i++;
            continue;
        }
        for (size_t j = 0; j < i; j++)
            if (scene.records[j].tag == "LITE" && scene.records[j].i("index") == r.i("index")) {
                scene.records[j].fields = r.fields;
                break;
            }
        scene.records.erase(scene.records.begin() + std::ptrdiff_t(i));
    }
}

std::string nightPictureFile(const std::string &file, const GameState &state,
                             const std::function<bool(const std::string &)> &has) {
    // Time exactly 2; "_night" before the last four characters, kept only
    // if there is such a file (ac.exe 0x4080f9, 0x403c20).
    const auto t = state.values.find("time");
    if (!state.game || !state.game->lighting.nightFiles || t == state.values.end() || t->second != 2 ||
        file.size() <= 4)
        return file;
    const std::string night = file.substr(0, file.size() - 4) + "_night" + file.substr(file.size() - 4);
    return has(night) ? night : file;
}

std::vector<bool> lightConditions(const Ac2Scene &scene, const GameState &state) {
    std::vector<bool> out;
    for (const Ac2Record *o : scene.objects())
        out.push_back(testCondition(o->text("condition"), state));
    return out;
}

SceneLighting sceneLighting(const Ac2Scene &scene, const GameState &state, const std::vector<bool> &conditions,
                            const std::map<const Ac2Record *, bool> &switched) {
    const auto time = state.values.find("time");
    const LightingRules rules = state.game ? state.game->lighting : LightingRules{};
    const bool night = nightLighting(scene, time == state.values.end() ? 0 : time->second, rules.lateNight);
    SceneLighting out;
    // The ambient light: the camera's (its constructor's grey without one);
    // at night a fixed blue, lighter outdoors (0x401100, 0x4010a0).
    // (A scene showing "spotlight.tga" would have white instead indoors,
    // and keep its lights at night; none does.)
    const Rgb fallback{rules.cameraAmbient, rules.cameraAmbient, rules.cameraAmbient};
    if (!night)
        out.ambient =
            throughByte(scene.camera() ? rgb(*scene.camera(), "ambientR", "ambientG", "ambientB", fallback) : fallback);
    else if (sceneFlag(scene, "OUTD"))
        out.ambient = throughByte({0.2734375f, 0.3515625f, 0.546875f});
    else
        out.ambient = throughByte({0.234375f, 0.2734375f, 0.4296875f});
    // The lights (0x420ee0): all off at night (And Then There Were None
    // spares some: 0x41d760); otherwise each that's on, shown (its condition
    // holding) and not just for the shadows. Missing fields keep the LITE
    // constructor's values (0x420cb0).
    if (night && !rules.nightSparesLights && !rules.nightLights)
        return out;
    const bool outdoors = sceneFlag(scene, "OUTD");
    const std::vector<const Ac2Record *> objects = scene.objects();
    for (size_t i = 0; i < objects.size(); i++) {
        const Ac2Record *o = objects[i];
        // On as its "on" says, or as "light <name> on|off" switched it.
        const Ac2Value *on = o->field("on");
        const auto sw = switched.find(o);
        const bool lit = sw != switched.end() ? sw->second : !(on && on->i() == 0);
        if (o->tag != "LITE" || !lit || o->i("shadowOnly") != 0 ||
            !(i < conditions.size() ? conditions[i] : testCondition(o->text("condition"), state)))
            continue;
        if (night && !outdoors && !scene.fromAct(o) && o->i("b6c") == 0 && rules.nightSparesLights)
            continue;
        // Evil Under the Sun's night lights (0x421ce0): on at night alone,
        // the others off then.
        if (rules.nightLights && (o->i("1024") != 0) != night)
            continue;
        const Ac2Value *type = o->field("type");
        const int t = type ? type->i() : 1;
        if (t < 1 || t > 3)
            continue;
        SceneLight l;
        l.type = SceneLight::Type(t);
        l.diffuse =
            rgb(*o, "diffuseR", "diffuseG", "diffuseB", {rules.lightDiffuse, rules.lightDiffuse, rules.lightDiffuse});
        l.ambient = rgb(*o, "ambientR", "ambientG", "ambientB", {});
        l.specular = rgb(*o, "specularR", "specularG", "specularB", {});
        l.position = {num(*o, "x", 0), num(*o, "y", 0), num(*o, "z", 0)};
        l.direction = {num(*o, "dirX", -1), num(*o, "dirY", -1), num(*o, "dirZ", -100)};
        l.range = num(*o, "range", 10000);
        l.attenuation[0] = num(*o, "att0", rules.att0);
        l.attenuation[1] = num(*o, "att1", rules.att1);
        l.attenuation[2] = num(*o, "att2", 0);
        // No attenuation at all would be refused: a little linear instead.
        if (l.type != SceneLight::Type::kDirectional && l.attenuation[0] + l.attenuation[1] + l.attenuation[2] == 0)
            l.attenuation[1] = 0.0001f;
        l.theta = num(*o, "theta", 0.5f), l.phi = num(*o, "phi", 1);
        out.lights.push_back(l);
    }
    return out;
}

Material materialOf(const Ac2Record &object) {
    Material m;
    m.diffuse = rgb(object, "diffuseR", "diffuseG", "diffuseB", m.diffuse);
    m.ambient = rgb(object, "ambientR", "ambientG", "ambientB", m.ambient);
    m.emissive = rgb(object, "emissiveR", "emissiveG", "emissiveB", m.emissive);
    m.specular = rgb(object, "specularR", "specularG", "specularB", m.specular);
    m.power = num(object, "power", m.power);
    m.lit = num(object, "b0c", 1) != 0;
    return m;
}

Rgb lightVertex(const SceneLighting &lighting, const Material &material, const float position[3], const float normal[3],
                Rgb *specular) {
    Rgb shine{};
    if (specular)
        *specular = shine;
    if (!material.lit)
        return {1, 1, 1};
    // The direction to the eye, for the specular's halfway vector.
    float eye[3];
    for (size_t k = 0; k < 3; k++)
        eye[k] = lighting.eye[k] - position[k];
    const float eyeLen = std::sqrt(eye[0] * eye[0] + eye[1] * eye[1] + eye[2] * eye[2]);
    if (eyeLen > 0)
        for (float &v : eye)
            v /= eyeLen;
    Rgb c;
    for (size_t k = 0; k < 3; k++)
        c[k] = material.emissive[k] + lighting.ambient[k] * material.ambient[k];
    for (const SceneLight &l : lighting.lights) {
        // The direction towards the light, and how much of it arrives.
        float to[3];
        float strength = 1;
        if (l.type == SceneLight::Type::kDirectional) {
            for (size_t k = 0; k < 3; k++)
                to[k] = -l.direction[k];
        } else {
            for (size_t k = 0; k < 3; k++)
                to[k] = l.position[k] - position[k];
            const float d = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
            if (d > l.range)
                continue;
            strength = 1.0f / (l.attenuation[0] + l.attenuation[1] * d + l.attenuation[2] * d * d);
        }
        const float len = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
        if (len <= 0)
            continue;
        for (float &v : to)
            v /= len;
        if (l.type == SceneLight::Type::kSpot) {
            // Full inside theta, none outside phi, linear between (falloff 1).
            const float dl = std::sqrt(l.direction[0] * l.direction[0] + l.direction[1] * l.direction[1] +
                                       l.direction[2] * l.direction[2]);
            if (dl <= 0)
                continue;
            const float rho = -(to[0] * l.direction[0] + to[1] * l.direction[1] + to[2] * l.direction[2]) / dl;
            const float inner = std::cos(l.theta / 2);
            const float outer = std::cos(l.phi / 2);
            if (rho <= outer)
                continue;
            if (rho <= inner && inner > outer)
                strength *= (rho - outer) / (inner - outer);
        }
        const float facing = std::max(0.0f, normal[0] * to[0] + normal[1] * to[1] + normal[2] * to[2]);
        for (size_t k = 0; k < 3; k++)
            c[k] += strength * (material.ambient[k] * l.ambient[k] + material.diffuse[k] * l.diffuse[k] * facing);
        // The specular, on the side facing the light: (N.H)^power with H
        // halfway between the light and the eye.
        if (specular && facing > 0 && eyeLen > 0) {
            float h[3] = {to[0] + eye[0], to[1] + eye[1], to[2] + eye[2]};
            const float hl = std::sqrt(h[0] * h[0] + h[1] * h[1] + h[2] * h[2]);
            const float nh = hl > 0 ? (normal[0] * h[0] + normal[1] * h[1] + normal[2] * h[2]) / hl : 0;
            if (nh > 0) {
                const float f = strength * std::pow(nh, material.power);
                for (size_t k = 0; k < 3; k++)
                    shine[k] += f * material.specular[k] * l.specular[k];
            }
        }
    }
    for (float &v : c)
        v = std::clamp(v, 0.0f, 1.0f);
    if (specular)
        for (size_t k = 0; k < 3; k++)
            (*specular)[k] = std::clamp(shine[k], 0.0f, 1.0f);
    return c;
}

} // namespace reluva::awe
