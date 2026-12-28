// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/formats/scene.h"

#include "common/bytes.h"

#include <algorithm>
#include <bit>

namespace reluva::ishell {

namespace {

/** An atom of one of QuickTime's atom containers: its number among its kind, and its data or the atoms in it. */
struct Atom {
    uint32_t type = 0;
    int id = 0;
    const uint8_t *data = nullptr;
    size_t size = 0;
    std::vector<Atom> children;

    const Atom *child(uint32_t kind) const {
        for (const Atom &atom : children)
            if (atom.type == kind)
                return &atom;
        return nullptr;
    }
    /** Fields of its data, 0 past its end. */
    ///@{
    uint16_t u16(size_t at) const { return at + 2 <= size ? readBE16(data + at) : uint16_t(0); }
    uint32_t u32(size_t at) const { return at + 4 <= size ? readBE32(data + at) : 0; }
    float real(size_t at) const { return std::bit_cast<float>(u32(at)); }
    ///@}
};

constexpr size_t kAtomHeader = 20; // size, type, id, 0, children, 0
constexpr int kDeepest = 8;

bool readAtom(const uint8_t *data, size_t size, Atom &out, int depth) {
    if (size < kAtomHeader || depth > kDeepest)
        return false;
    const size_t length = readBE32(data);
    if (length < kAtomHeader || length > size)
        return false;
    out.type = readBE32(data + 4);
    out.id = int(readBE32(data + 8));
    out.data = data + kAtomHeader;
    out.size = length - kAtomHeader;
    const int count = readBE16(data + 14);
    size_t at = kAtomHeader;
    for (int n = 0; n < count; n++) {
        Atom child;
        if (!readAtom(data + at, length - at, child, depth + 1))
            return false;
        at += readBE32(data + at);
        out.children.push_back(std::move(child));
    }
    return true;
}

// A container's root atom comes after 12 bytes QuickTime uses in memory.
bool readContainer(const std::vector<uint8_t> &data, size_t at, Atom &out) {
    constexpr size_t kReserved = 12;
    return at + kReserved < data.size() &&
           readAtom(data.data() + at + kReserved, data.size() - at - kReserved, out, 0) &&
           out.type == tagBE('s', 'e', 'a', 'n');
}

uint32_t trackReference(const quicktime::Track &track, uint32_t kind, uint32_t index) {
    const auto it = track.references.find(kind);
    return it != track.references.end() && index >= 1 && index <= it->second.size() ? it->second[index - 1] : 0;
}

constexpr uint32_t kPictures = tagBE('i', 'm', 'g', 't');
constexpr uint32_t kHotSpots = tagBE('h', 'o', 't', 't');

} // namespace

const SceneNode *Scene::node(int id) const {
    const auto it = std::find_if(_nodes.begin(), _nodes.end(), [&](const SceneNode &n) { return n.id == id; });
    return it == _nodes.end() ? nullptr : &*it;
}

Error Scene::open(const std::filesystem::path &file) {
    if (Error err = _movie.open(file))
        return err;
    const quicktime::Track *nodes = _movie.first(tagBE('q', 't', 'v', 'r'));
    if (!nodes || nodes->descriptions.empty())
        return Error::fail("The movie isn't a scene");
    _width = nodes->width;
    _height = nodes->height;

    // The whole scene's atoms follow the track's description.
    constexpr size_t kDescription = 16;
    Atom world;
    if (!readContainer(nodes->descriptions[0], kDescription, world))
        return Error::fail("The scene's description is damaged");
    if (const Atom *header = world.child(tagBE('v', 'r', 's', 'c')))
        _defaultNode = int(header->u32(8));

    const quicktime::Track *around = _movie.first(tagBE('p', 'a', 'n', 'o'));
    const quicktime::Track *still = _movie.first(tagBE('o', 'b', 'j', 'e'));
    std::vector<uint8_t> data;
    for (const quicktime::Sample &sample : nodes->samples) {
        if (Error err = _movie.read(sample, data))
            return err;
        Atom atom;
        const Atom *header = nullptr;
        if (readContainer(data, 0, atom))
            header = atom.child(tagBE('n', 'd', 'h', 'd'));
        if (!header)
            return Error::fail("A node of the scene is damaged");
        SceneNode node;
        node.id = int(header->u32(8));
        node.around = header->u32(4) == tagBE('p', 'a', 'n', 'o');
        node.time = sample.time * _movie.timeScale() / std::max<int64_t>(nodes->timeScale, 1);
        if (const Atom *all = atom.child(tagBE('h', 's', 'p', 'a')))
            for (const Atom &spot : all->children) {
                SceneHotSpot hotSpot;
                hotSpot.id = spot.id;
                if (const Atom *name = spot.child(tagBE('v', 'r', 's', 'g')))
                    if (const size_t length = name->u16(2); length + 4 <= name->size)
                        hotSpot.name.assign(reinterpret_cast<const char *>(name->data) + 4, length);
                if (const Atom *link = spot.child(tagBE('l', 'i', 'n', 'k'))) {
                    hotSpot.toNode = int(link->u32(4));
                    const uint32_t set = link->u32(32);
                    if (set & 1)
                        hotSpot.toPan = link->real(36);
                    if (set & 2)
                        hotSpot.toTilt = link->real(40);
                    if (set & 4)
                        hotSpot.toFov = link->real(44);
                }
                node.hotSpots.push_back(std::move(hotSpot));
            }

        const quicktime::Track *track = node.around ? around : still;
        const int64_t at = track ? _movie.trackTime(*track, uint64_t(node.time)) : -1;
        const int index = at < 0 ? -1 : track->sampleAt(at);
        Atom view;
        if (index < 0 || _movie.read(track->samples[size_t(index)], data) || !readContainer(data, 0, view))
            return Error::fail("Node " + std::to_string(node.id) + " has no picture");
        if (node.around) {
            const Atom *limits = view.child(tagBE('p', 'd', 'a', 't'));
            if (!limits)
                return Error::fail("Node " + std::to_string(node.id) + " has no view");
            node.pictureTrack = trackReference(*track, kPictures, limits->u32(4));
            node.hotSpotTrack = trackReference(*track, kHotSpots, limits->u32(8));
            node.minTilt = limits->real(20);
            node.maxTilt = limits->real(24);
            node.minFov = limits->real(28);
            node.maxFov = limits->real(32);
            node.pan = limits->real(36);
            node.tilt = limits->real(40);
            node.fov = limits->real(44);
        } else {
            const auto reference = [&](uint32_t name, uint32_t kind) {
                const Atom *its = view.child(name);
                return its ? trackReference(*track, kind, its->u32(6)) : 0;
            };
            node.pictureTrack = reference(tagBE('i', 'm', 't', 'r'), kPictures);
            node.hotSpotTrack = reference(tagBE('h', 's', 't', 'r'), kHotSpots);
        }
        _nodes.push_back(std::move(node));
    }
    return _nodes.empty() ? Error::fail("The scene has no nodes") : Error::success();
}

Error Scene::readPicture(uint32_t id, int64_t time, Surface &out, bool indices) {
    const quicktime::Track *track = _movie.track(id);
    const int64_t at = track ? _movie.trackTime(*track, uint64_t(time)) : -1;
    const int index = at < 0 ? -1 : track->sampleAt(at);
    if (index < 0)
        return Error::fail("The scene's picture is missing");
    const quicktime::Sample &sample = track->samples[size_t(index)];
    quicktime::ImageDescription description;
    std::vector<uint8_t> data;
    if (size_t(sample.description) >= track->descriptions.size() ||
        !description.parse(track->descriptions[size_t(sample.description)].data(),
                           track->descriptions[size_t(sample.description)].size()))
        return Error::fail("The scene's picture is damaged");
    if (Error err = _movie.read(sample, data))
        return err;
    const auto decoder = quicktime::PictureDecoder::create(description);
    if (!decoder || !decoder->decode(data.data(), uint32_t(data.size())))
        return Error::fail("The scene's picture is damaged");
    if (indices && !decoder->indices())
        return Error::fail("The scene's hot spots aren't in a picture of numbers");
    out = indices ? *decoder->indices() : decoder->surface();
    return Error::success();
}

Error Scene::readPictures(const SceneNode &node, Surface &picture, Surface &hotSpots) {
    hotSpots = Surface();
    if (Error err = readPicture(node.pictureTrack, node.time, picture, false))
        return err;
    return node.hotSpotTrack ? readPicture(node.hotSpotTrack, node.time, hotSpots, true) : Error::success();
}

} // namespace reluva::ishell
