// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/commands.h"

#include "common/maths.h"
#include "common/text.h"
#include "engines/stlegacy/game_files.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <utility>

namespace reluva::stlegacy {

namespace {

constexpr float kRadians = 3.14159265358979f / 180;

const std::string *attributeOf(const xml::Element *own, const xml::Element *base, std::string_view name) {
    if (own)
        if (const std::string *v = own->attribute(name))
            return v;
    return base ? base->attribute(name) : nullptr;
}

std::optional<float> numberOf(const xml::Element *own, const xml::Element *base, std::string_view name) {
    const std::string *v = attributeOf(own, base, name);
    if (!v)
        return 0.0f;
    const std::string s = text::trim(*v);
    float out = 0;
    const auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), out);
    if (error != std::errc() || end != s.data() + s.size())
        return std::nullopt;
    return out;
}

// One axis of a Region: its start by `where`, its end by `size`.
std::optional<std::pair<float, float>> placeAxis(float lo, float hi, float at, float length, std::string_view where,
                                                 std::string_view size) {
    float start = 0;
    if (where.empty() || text::equalsIgnoreCase(where, "min"))
        start = lo + at;
    else if (text::equalsIgnoreCase(where, "center"))
        start = (lo + hi) / 2 + at;
    else if (text::equalsIgnoreCase(where, "max"))
        start = hi - at;
    else
        return std::nullopt;
    if (size.empty() || text::equalsIgnoreCase(size, "len"))
        return std::pair{start, start + length};
    if (text::equalsIgnoreCase(size, "max"))
        return std::pair{start, hi - length};
    return std::nullopt;
}

const xml::Element *regionOf(const xml::Element &e) {
    const xml::Element *p = e.child("Properties");
    return p ? p->child("Region") : nullptr;
}

// A template's Region: the template's first element's, by the file's Templates.
const xml::Element *templateRegion(const xml::Element &root, const xml::Element &e) {
    const std::string *name = e.attribute("template");
    const xml::Element *templates = root.child("Templates");
    const xml::Element *t = name && templates ? templates->child(*name) : nullptr;
    return t && !t->children.empty() ? regionOf(t->children.front()) : nullptr;
}

// The elements from the root down to the one named, its own last. What
// an element's Properties, Events and Templates hold isn't laid out, and
// the names their messages send to aren't elements'.
bool pathTo(const xml::Element &e, std::string_view name, std::vector<const xml::Element *> &path) {
    path.push_back(&e);
    if (const std::string *n = e.attribute("name"); n && *n == name && path.size() > 1)
        return true;
    for (const xml::Element &c : e.children) {
        if (c.name == "Properties" || c.name == "Events" || c.name == "Templates")
            continue;
        if (pathTo(c, name, path))
            return true;
    }
    path.pop_back();
    return false;
}

using Vec = std::array<float, 3>;

float dot(const Vec &a, const Vec &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

} // namespace

const xml::Element *findElement(const xml::Element &e, std::string_view tag, std::string_view name) {
    if (const std::string *n = e.attribute("name"); e.name == tag && n && *n == name)
        return &e;
    for (const xml::Element &c : e.children)
        if (const xml::Element *found = findElement(c, tag, name))
            return found;
    return nullptr;
}

std::optional<UiBox> placeRegion(const UiBox &parent, const xml::Element *region, const xml::Element *base) {
    const std::optional<float> x = numberOf(region, base, "x");
    const std::optional<float> y = numberOf(region, base, "y");
    const std::optional<float> u = numberOf(region, base, "u");
    const std::optional<float> v = numberOf(region, base, "v");
    if (!x || !y || !u || !v)
        return std::nullopt;
    const auto def = [&](std::string_view name) {
        const std::string *s = attributeOf(region, base, name);
        return s ? std::string_view(*s) : std::string_view();
    };
    const auto across = placeAxis(parent.left, parent.right, *x, *u, def("xDef"), def("uDef"));
    const auto down = placeAxis(parent.top, parent.bottom, *y, *v, def("yDef"), def("vDef"));
    if (!across || !down)
        return std::nullopt;
    return UiBox{across->first, down->first, across->second, down->second};
}

std::optional<UiBox> layoutOf(const xml::Element &root, std::string_view name, const xml::Element *rootRegion) {
    std::vector<const xml::Element *> path;
    if (!pathTo(root, name, path))
        return std::nullopt;
    UiBox box{0, 0, kInterfaceW, kInterfaceH};
    for (size_t i = 0; i < path.size(); ++i) {
        const xml::Element *own = regionOf(*path[i]);
        const xml::Element *base = templateRegion(root, *path[i]);
        if (i == 0 && rootRegion) {
            base = own;
            own = rootRegion;
        }
        if (!own && !base)
            continue;
        const std::optional<UiBox> placed = placeRegion(box, own, base);
        if (!placed)
            return std::nullopt;
        box = *placed;
    }
    return box;
}

bool readInterfaceFile(const GameFiles &files, const std::string &path, xml::Document &doc) {
    const std::optional<std::string> found = files.find(path);
    std::vector<uint8_t> bytes;
    if (!found || files.read(*found, bytes))
        return false;
    xml::ReadOptions options;
    options.defaultEncoding = "windows-1252";
    return !xml::read(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()), doc, options);
}

int displayX(float x) {
    return int(x * float(kDisplayW) / kInterfaceW);
}

int displayY(float y) {
    return int(y * float(kDisplayH) / kInterfaceH);
}

void turnCamera(FreeCamera &camera, int dx, int dy) {
    camera.yaw += float(dx) * kTurnPerPixel;
    // Kept short of straight up or down, where yaw has no meaning: Reluva's own.
    camera.pitch = std::clamp(camera.pitch - float(dy) * kTurnPerPixel, -89.0f, 89.0f);
}

std::array<float, 3> cameraForward(const FreeCamera &camera) {
    const float yaw = camera.yaw * kRadians;
    const float pitch = camera.pitch * kRadians;
    return {maths::sin(yaw) * maths::cos(pitch), maths::sin(pitch), maths::cos(yaw) * maths::cos(pitch)};
}

FreeCamera cameraAlong(const std::array<float, 3> &d) {
    const float flat = std::sqrt(d[0] * d[0] + d[2] * d[2]);
    if (flat == 0 && d[1] == 0)
        return {};
    return {maths::atan2(d[0], d[2]) / kRadians, maths::atan2(d[1], flat) / kRadians};
}

int32_t pickUnderCrosshair(const CrosshairView &view, float reticule, const std::vector<Pickable> &objects) {
    const Vec forward = cameraForward(view.camera);
    const float yaw = view.camera.yaw * kRadians;
    const float pitch = view.camera.pitch * kRadians;
    const Vec right = {maths::cos(yaw), 0, -maths::sin(yaw)};
    const Vec up = {-maths::sin(pitch) * maths::sin(yaw), maths::cos(pitch), -maths::sin(pitch) * maths::cos(yaw)};
    const float focal = float(view.height) / 2 / maths::tan(view.fovY / 2);
    float best = std::numeric_limits<float>::max(); // 0x6aa31c
    int32_t picked = 0;
    for (const Pickable &o : objects) {
        const Vec d = {o.at[0] - view.eye[0], o.at[1] - view.eye[1], o.at[2] - view.eye[2]};
        const float z = dot(d, forward);
        // Behind the eye its seen radius comes out under 0, and it is passed over.
        if (!(z > 0))
            continue;
        const float dx = dot(d, right) / z * focal;
        const float dy = dot(d, up) / z * focal;
        const float seen = o.radius / z * focal;
        const float off = dx * dx + dy * dy;
        if (off <= reticule * reticule + seen * seen && off <= best) {
            best = off;
            picked = o.id;
        }
    }
    return picked;
}

TargetKey::Event TargetKey::press() {
    if (_held)
        return Event::kNone;
    _held = true;
    _timer = 0;
    _menu = false;
    return Event::kNone;
}

TargetKey::Event TargetKey::release() {
    if (!_held)
        return Event::kNone;
    _held = false;
    if (_menu) {
        _menu = false;
        return Event::kMenuShut;
    }
    return Event::kCommand;
}

TargetKey::Event TargetKey::step(float seconds) {
    if (!_held || _menu)
        return Event::kNone;
    _timer += seconds;
    if (_timer < _hold)
        return Event::kNone;
    _menu = true;
    return Event::kMenu;
}

std::array<float, 3> besideTarget(const std::array<float, 3> &player, float playerRadius,
                                  const std::array<float, 3> &target, float targetRadius) {
    Vec n = {player[0] - target[0], player[1] - target[1], player[2] - target[2]};
    // Too short a way to have a direction gives none (0x4083c0, against 0x6ab9a4).
    const float length = std::sqrt(dot(n, n));
    if (!(length >= 1e-6f))
        return target;
    const float reach = targetRadius + playerRadius; // 0x485d00
    return {target[0] + n[0] / length * reach, target[1] + n[1] / length * reach, target[2] + n[2] / length * reach};
}

std::array<float, 3> commandOffset(const std::array<float, 3> &player, float playerRadius,
                                   const std::array<float, 3> &target, float targetRadius) {
    const Vec n = {player[0] - target[0], player[1] - target[1], player[2] - target[2]};
    const float length = std::sqrt(dot(n, n));
    if (!(length >= 1e-6f))
        return {0, 0, 0};
    const float reach = std::max((playerRadius + targetRadius) * 1.25f, 300.0f); // 0x6b0aa0
    return {n[0] / length * reach, n[1] / length * reach, n[2] / length * reach};
}

bool ContextMenu::read(const xml::Element &root) {
    _buttons.clear();
    _rules = {};
    const xml::Element *properties = root.child("Properties");
    if (!properties)
        return false;
    if (const xml::Element *rules = properties->child("ContextRules"))
        _rules = *rules;
    // Open, the menu's box is its opening animation's last.
    const xml::Element *open = nullptr;
    if (const std::string *animation = properties->attribute("animation"))
        if (const xml::Element *a = findElement(root, "UIAnimation", *animation))
            for (const xml::Element &frame : a->children)
                if (const xml::Element *r = frame.child("Region"))
                    open = r;
    const xml::Element *children = root.child("Children");
    if (!children)
        return false;
    for (const xml::Element &c : children->children) {
        // A button whose element's name is off ("StandardButton_") isn't made.
        const std::string *name = c.attribute("name");
        if (c.name != "StandardButton" || !name)
            continue;
        const std::optional<UiBox> box = layoutOf(root, *name, open);
        if (!box)
            return false;
        MenuButton b;
        b.name = *name;
        b.box = *box;
        const xml::Element *events = c.child("Events");
        const xml::Element *command = events ? events->child("Command") : nullptr;
        if (const xml::Element *ai = command ? command->child("AI_COMMAND") : nullptr) {
            b.command = text::trim(ai->text);
            if (const std::string *type = ai->attribute("type"))
                b.type = *type;
        }
        _buttons.push_back(std::move(b));
    }
    return true;
}

bool ContextMenu::offers(std::string_view button, const MenuTarget &target) const {
    const xml::Element *rule = _rules.child(button);
    const xml::Element *object = rule ? rule->child("Object") : nullptr;
    if (!object)
        return true;
    const auto matches = [&](const xml::Element &group) {
        for (const xml::Element &c : group.children) {
            const std::string value = text::trim(c.text);
            bool is = false;
            if (c.name == "Team" && value == "Player")
                is = target.playerTeam;
            else if (c.name == "Team" && value == "Friend")
                is = target.friendly;
            else if (c.name == "Team" && value == "Enemy")
                is = target.enemy;
            else if (c.name == "ClassType" && value == "GameObject")
                is = true;
            else if (c.name == "ClassType" && value == "Craft")
                is = target.craft;
            else if (c.name == "ClassType" && value == "Planet")
                is = target.planet;
            // No object here is a producer.
            else if (c.name == "ClassTypeNot" && value == "Producer")
                is = true;
            else if (c.name == "IsStation")
                is = target.station == (value == "true");
            else if (c.name == "Range") {
                float range = 0;
                const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), range);
                if (error != std::errc() || end != value.data() + value.size())
                    return false;
                is = target.range <= range;
            } else {
                return false;
            }
            if (!is)
                return false;
        }
        return true;
    };
    for (const xml::Element &group : object->children) {
        if (group.name == "Include" && !matches(group))
            return false;
        if (group.name == "Exclude" && matches(group))
            return false;
    }
    return true;
}

const MenuButton *ContextMenu::at(float x, float y, const MenuTarget &target) const {
    for (const MenuButton &b : _buttons)
        if (b.box.contains(x, y) && offers(b.name, target))
            return &b;
    return nullptr;
}

} // namespace reluva::stlegacy
