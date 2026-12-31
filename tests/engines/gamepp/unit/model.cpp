// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The models and their animations.
//
//   reluva-tests gamepp.unit.model

#include "engines/gamepp/formats/model.h"

#include "tests/engines/gamepp/made_up_data.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <cmath>

using namespace reluva;
using namespace reluva::gamepp;

namespace {

bool alike(const Model::Vec3 &a, const Model::Vec3 &b) {
    return std::abs(a[0] - b[0]) < 1e-4f && std::abs(a[1] - b[1]) < 1e-4f && std::abs(a[2] - b[2]) < 1e-4f;
}

Model modelOf(const test::MadeUpModel &how) {
    Model model;
    CHECK(!readModel(test::makeModel(how), model));
    return model;
}

void testRead(const std::filesystem::path &) {
    for (uint32_t version = 1; version <= 7; ++version)
        for (const bool weights : {false, true}) {
            const Model m = modelOf({version, weights});
            CHECK(m.id == 77 && m.version == version && m.parts.size() == 2 && m.joints.size() == 3);
            CHECK(m.mounts[0].name == "Muzzle" && m.mounts[0].joint == 2 && alike(m.mounts[0].place, {0, 0, 3}));
            CHECK(m.vertexLists[0].vertices[1].uv[0] == 1 && m.primitiveLists[0].triangles.size() == 3);
            CHECK(!m.materials[0].present && m.materials[1].layers[0].texture == "skin.bmp");
            CHECK(m.vertexLists[0].vertices[0].weights.size() == size_t(weights));
            CHECK(m.details.size() == size_t(version >= 3));
        }
}

void testBad(const std::filesystem::path &) {
    Model model;
    CHECK(readModel(test::makeModel({8}), model));
    // A joint before its parent.
    CHECK(readModel(test::makeModel({7, false, 5}), model));
    test::Bytes data = test::makeModel();
    data.push_back(0);
    CHECK(readModel(data, model));
    CHECK(readModel({}, model));
    Animation animation;
    CHECK(readAnimation({}, animation));
    int32_t id = 0;
    CHECK(!readModelId(test::Bytes{0xfe, 0xff, 0xff, 0xff}, id) && id == -2);
    CHECK(readModelId(test::Bytes{1, 2, 3}, id));
}

void testPose(const std::filesystem::path &) {
    Animation animation;
    CHECK(!readAnimation(test::makeAnimation(), animation));
    CHECK(animation.frames.size() == 2 && animation.frames[1].size() == 3);

    const Model m = modelOf({});
    // At rest every part is where its joint is.
    std::vector<JointPose> pose = poseOf(m, {});
    CHECK(alike(placeVertices(m, m.parts[1], pose)[1].place, {1, 2, 0}));
    // The first joint takes all of it up; the second turns the third about
    // itself, the way from y to x.
    pose = poseOf(m, animation.frames[1]);
    CHECK(alike(pose[1].place, {0, 11, 0}) && alike(pose[2].place, {1, 11, 0}));
    CHECK(alike(placeVertices(m, m.parts[1], pose)[1].place, {1, 10, 0}));
    // A script's own turn of a joint: half round about y.
    JointPose half;
    half.axes = {-1, 0, 0, 0, 1, 0, 0, 0, -1};
    const std::map<uint32_t, JointPose> turns{{1, half}};
    CHECK(alike(placeVertices(m, m.parts[1], poseOf(m, {}, turns)).at(1).place, {-1, 2, 0}));
}

void testWeights(const std::filesystem::path &) {
    Animation animation;
    CHECK(!readAnimation(test::makeAnimation(), animation));
    const Model m = modelOf({7, true});
    // At rest its corners are where the file has them, from the part's own joint.
    CHECK(alike(placeVertices(m, m.parts[0], poseOf(m, {}))[1].place, {1, 1, 0}));
    // The joint they follow is a root of its own, which goes where the first does.
    const std::vector<JointPose> pose = poseOf(m, animation.frames[1]);
    CHECK(alike(pose[2].place, {0, 12, 0}));
    CHECK(alike(placeVertices(m, m.parts[0], pose)[1].place, {1, 11, 0}));
}

void testDetail(const std::filesystem::path &) {
    const Model::DetailParts same{0, 1, 0, 1, 1, 1};
    const uint32_t finer[] = {1, 0};
    const uint32_t bothOne[] = {1, 1};
    const uint32_t coarser[] = {1, 2};
    const uint32_t nearer[] = {0, 1};
    CHECK(Model::drawnAt(same, finer) && Model::drawnAt(same, bothOne));
    CHECK(!Model::drawnAt(same, coarser) && !Model::drawnAt(same, nearer));
    const Model::DetailParts seam{0, 1, 0, 1, 1, 2};
    CHECK(Model::drawnAt(seam, coarser) && !Model::drawnAt(seam, bothOne));
}

void testDamaged(const std::filesystem::path &) {
    Animation animation;
    CHECK(!readAnimation(test::makeAnimation(), animation));
    for (const bool weights : {false, true})
        test::eachDamaged(test::makeModel({7, weights}), 3000, [&](const std::vector<uint8_t> &data) {
            Model model;
            if (readModel(data, model))
                return;
            const std::vector<JointPose> pose = poseOf(model, animation.frames[1]);
            for (const Model::Part &part : model.parts)
                placeVertices(model, part, pose);
        });
    test::eachDamaged(test::makeAnimation(), 1000, [](const std::vector<uint8_t> &data) {
        Animation damaged;
        static_cast<void>(readAnimation(data, damaged));
    });
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.model", {{"read", testRead},
                                                              {"bad", testBad},
                                                              {"pose", testPose},
                                                              {"weights", testWeights},
                                                              {"levels of detail", testDetail},
                                                              {"damaged", testDamaged}});
