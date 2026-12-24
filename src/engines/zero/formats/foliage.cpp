// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/foliage.h"

#include "common/random.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace reluva::zero {

namespace {

// Settings whose names aren't known, by their hashes.
constexpr uint32_t kLayer = 0x07a640f6;
constexpr uint32_t kGrassPatch = 0x156b70a1;
constexpr uint32_t kLeafPatch = 0x6a6fb399;
constexpr uint32_t kWeight = 0x2fb31c01;
constexpr uint32_t kScale = 0x82971c71;

constexpr int kMostPlants = 100;  // in a cell
constexpr size_t kMostLayers = 4; // a bit each in a cell
constexpr float kCell = 2048.0f / kFoliageAcross;

FoliageKind readKind(const ConfigItem &mesh) {
    FoliageKind out;
    for (const ConfigItem &item : mesh.items) {
        if (item.values.empty())
            continue;
        if (item.name == hashName("File")) {
            out.model = item.values[0];
            if (!out.patch)
                out.distance = item.number(1);
        } else if (item.name == kGrassPatch || item.name == kLeafPatch) {
            out.patch = item.values[0];
            out.distance = item.number(1);
        } else if (item.name == kWeight) {
            out.weight = item.number(0);
        } else if (item.name == kScale) {
            out.scale = item.number(0);
        } else if (item.name == hashName("ColorVariation")) {
            out.variation = item.number(0);
        } else if (item.name == hashName("Stiffness")) {
            out.upright = std::clamp(item.number(0), 0.0f, 1.0f);
        }
    }
    return out;
}

size_t pickKind(const std::vector<FoliageKind> &kinds, float at) {
    float all = 0;
    for (const FoliageKind &kind : kinds)
        all += kind.weight;
    at *= all;
    size_t i = 0;
    while (i + 1 < kinds.size() && at >= kinds[i].weight)
        at -= kinds[i++].weight;
    return i;
}

} // namespace

std::vector<FoliageLayer> readFoliageLayers(const ConfigItem &config) {
    std::vector<FoliageLayer> out;
    for (const ConfigItem &item : config.items) {
        if (item.name != kLayer || item.values.empty() || !(item.number(0) >= 0 && item.number(0) < kMostLayers))
            continue;
        const size_t number = size_t(item.number(0));
        if (out.size() <= number)
            out.resize(number + 1);
        if (const ConfigItem *spread = item.find("SpreadFactor"); spread && spread->number(0) > 0) {
            // (0x560aaa)
            const float factor = std::min(spread->number(0), float(kFoliageAcross));
            out[number].every = std::max(1, int(factor));
            out[number].count = factor < 1 ? int(std::min(1 / factor, float(kMostPlants))) : 1;
        }
        for (const ConfigItem &mesh : item.items)
            if (mesh.name == hashName("Mesh"))
                out[number].kinds.push_back(readKind(mesh));
    }
    return out;
}

std::vector<Plant> placePlants(const std::vector<uint8_t> &cells, const std::vector<FoliageLayer> &layers) {
    std::vector<Plant> out;
    if (cells.size() < size_t(kFoliageAcross) * kFoliageAcross)
        return out;
    for (size_t l = 0; l < layers.size() && l < kMostLayers; ++l) {
        const FoliageLayer &layer = layers[l];
        if (layer.kinds.empty())
            continue;
        for (int z = 0; z < kFoliageAcross; z += layer.every)
            for (int x = 0; x < kFoliageAcross; x += layer.every) {
                const int cell = z * kFoliageAcross + x;
                if (!(cells[size_t(cell)] >> l & 1))
                    continue;
                std::minstd_rand generator(uint32_t(cell * 4) + uint32_t(l) + 1);
                generator(); // the first is much alike from one seed to the next
                for (int i = 0; i < layer.count; ++i) {
                    Plant plant;
                    plant.layer = l;
                    plant.kind = pickKind(layer.kinds, random::unit(generator));
                    // (0x560c70)
                    const float spread = 0.9f * float(layer.every);
                    const float aside = random::unit(generator) - 0.5f;
                    const float along = random::unit(generator) - 0.5f;
                    const float offset = 0.5f - float(kFoliageAcross) / 2;
                    plant.x = (float(x) + offset + aside * spread) * kCell;
                    plant.z = (float(z) + offset + along * spread) * kCell;
                    constexpr float kTurn = 6.1415f; // the program's own number (0x698cf8)
                    plant.turn = random::unit(generator) * kTurn;
                    for (float &part : plant.color)
                        part = 1 - random::unit(generator) * layer.kinds[plant.kind].variation;
                    out.push_back(plant);
                }
            }
    }
    return out;
}

} // namespace reluva::zero
