// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Particle systems: envelopes moving and ending each way, bursts at their
// frequency, one that stops after its bursts and is turned on again,
// particles rising, falling and bouncing, swirling, their start shapes;
// and on a map, a system turned on by its message and one made by an
// action, gone with its part, and a Collidable one in movers' way.

#include "engines/stawayteam/game/map.h"
#include "engines/stawayteam/game/particles.h"
#include "engines/stawayteam/ui/map_screen.h"

#include "tests/engines/stawayteam/support.h"
#include "tests/support/test.h"

#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::stawayteam;

namespace {

TextObject objectOf(const std::string &text) {
    TextObject o;
    CHECK(!readTextObject(text, o));
    return o;
}

std::string envelope(const std::string &key, float start, float end, float speed, const char *ending = "Stop at end") {
    return key + "=CEnvelope\n{\nStart Value=" + std::to_string(start) + "\nEnd Value=" + std::to_string(end) +
           "\nSpeed=" + std::to_string(speed) + "\nEnding Behavior=" + ending + "\n}\n";
}

// A system, its Particles one kind, of `ai` (its CParticleInfo's AI).
std::string system(const std::string &more, const std::string &ai, int count = 3, float age = 1.0f,
                   float speed = 10.0f) {
    return "CGenericParticleSystemAI\n{\n" + envelope("Outer Cone Angle", 0, 0, 0) +
           envelope("Inner Cone Angle", 0, 0, 0) + envelope("Face Angle", 0, 0, 0) +
           envelope("Cone Trajectory", 90, 0, 0) + envelope("Speed", speed, 0, 0) + envelope("Age", age, 0, 0) +
           "Burst Frequency=2\nEnabled=1\n" + more +
           "Particles=Array\n{\nItem Count=1\nParticles=CParticleInfo\n{\n"
           "Model=Particles/Spark\nAI=" +
           ai + "\nAnimated=1\nNum Particles=" + std::to_string(count) + "\n}\n}\n}\n";
}

// Runs it till its first burst: that comes a random part of the way
// through its first period.
void firstBurst(ParticleSystem &s) {
    for (int i = 0; i < 100000 && s.particles().empty(); ++i)
        s.update(0.0001f);
}

void testEnvelopes() {
    // 20 to 60 at 30 a second: there in 4/3 seconds, and then as each ends.
    TextObject o = objectOf(envelope("E", 20, 60, 30).substr(2));
    Envelope e = Envelope::read(&o);
    CHECK(e.now() == 20.0f);
    e.update(1.0f);
    CHECK(e.now() == 50.0f);
    e.update(1.0f);
    e.update(1.0f);
    CHECK(e.now() == 60.0f);
    o = objectOf(envelope("E", 20, 60, 30, "Reverse Direction").substr(2));
    e = Envelope::read(&o);
    e.update(2.0f); // to 60
    e.update(1.0f); // and back 30
    CHECK(e.now() == 30.0f);
    o = objectOf(envelope("E", 20, 60, 30, "Restart from beginning").substr(2));
    e = Envelope::read(&o);
    e.update(2.0f);
    e.update(0.5f); // from 20 again
    CHECK(e.now() == 35.0f);
    // At a speed of 0 it's its start, whatever its end.
    o = objectOf(envelope("E", 7, 90, 0).substr(2));
    e = Envelope::read(&o);
    e.update(5.0f);
    CHECK(e.now() == 7.0f);
    // Going down.
    o = objectOf(envelope("E", 10, 0, 4).substr(2));
    e = Envelope::read(&o);
    e.update(1.0f);
    CHECK(e.now() == 6.0f);
}

void testBursts() {
    // Two bursts a second of three, rising straight up at 10, gone at 1.
    const TextObject o = objectOf(system("Height=5\n", "CFloatParticleAI\n{\n}"));
    ParticleSystem s(o, 7);
    int bursts = 0;
    for (int i = 0; i < 100; ++i)
        bursts += s.update(0.01f);
    CHECK(bursts == 2 && s.particles().size() == 6);
    for (const ParticleSystem::Particle &p : s.particles())
        CHECK(std::abs(p.u) < 0.01f && std::abs(p.v) < 0.01f && p.z > 5.0f && p.z <= 15.0f && p.age < 1.0f);
    // Each goes at its age: none is older than 1 second.
    for (int i = 0; i < 300; ++i)
        s.update(0.01f);
    for (const ParticleSystem::Particle &p : s.particles())
        CHECK(p.age < 1.0f);
    CHECK(s.particles().size() <= 6);
    // One that stops after one burst; turned on again, it bursts once more.
    const TextObject once = objectOf(system("Num Bursts To Stop After=1\n", "CFloatParticleAI\n{\n}", 2));
    ParticleSystem t(once, 3);
    bursts = 0;
    for (int i = 0; i < 300; ++i)
        bursts += t.update(0.01f);
    CHECK(bursts == 1 && !t.enabled());
    t.turn(true);
    for (int i = 0; i < 300; ++i)
        bursts += t.update(0.01f);
    CHECK(bursts == 2);
    t.turn(false);
    for (int i = 0; i < 300; ++i)
        bursts += t.update(0.01f);
    CHECK(bursts == 2);

    // A burst's sound: by chance, or, Chosen Based On Burst, by how many
    // particles it made of the most it could: all 3 of 3, the last of 4
    // (0x524fd2).
    const std::string sounds = "Sounds=Array\n{\nItem Count=4\nSounds=A.wav\nSounds=B.wav\nSounds=C.wav\n"
                               "Sounds=D.wav\n}\n";
    const TextObject chance = objectOf(system(sounds, "CFloatParticleAI\n{\n}"));
    ParticleSystem c(chance, 3);
    firstBurst(c);
    CHECK(c.burstSound(6) == 2);
    const TextObject sized = objectOf(system(sounds + "Choose Sound Based On Burst=1\n", "CFloatParticleAI\n{\n}"));
    ParticleSystem z(sized, 3);
    firstBurst(z);
    CHECK(z.burstSound(6) == 3);
}

void testMotions() {
    // Falling by its Gravity from 50 up, it lands and bounces up by its
    // model's Bounce Factor.
    const TextObject fall = objectOf(system("Height=50\n", "CGravityParticleAI\n{\nGravity=10\n}", 1, 10.0f, 0.0f));
    ParticleSystem g(fall, 5);
    g.kind(0).bounceFactor = 0.5f;
    firstBurst(g);
    float lowest = 1e9f;
    bool bounced = false;
    for (int i = 0; i < 2000 && !g.particles().empty(); ++i) {
        g.update(0.001f);
        const ParticleSystem::Particle &p = g.particles()[0];
        lowest = std::min(lowest, p.z);
        bounced = bounced || (p.z < 1.0f && p.vz > 0.0f);
    }
    CHECK(lowest >= 0.0f && lowest < 1.0f && bounced);
    // With a Min Bounce over its fall's speed, it stays on the ground.
    ParticleSystem flat(fall, 5);
    flat.kind(0).bounceFactor = 0.5f;
    flat.kind(0).minBounce = 1000.0f;
    firstBurst(flat);
    bool landed = false;
    float after = 0.0f;
    for (int i = 0; i < 2000 && !flat.particles().empty(); ++i) {
        flat.update(0.001f);
        const float z = flat.particles()[0].z;
        if (landed)
            after = std::max(after, z);
        landed = landed || z == 0.0f;
    }
    CHECK(landed && after < 0.01f);
    // In free fall, 207 pixels a second each second for a Gravity of 10.
    const TextObject drop = objectOf(system("Height=1000\n", "CGravityParticleAI\n{\nGravity=10\n}", 1, 10.0f, 0.0f));
    ParticleSystem d(drop, 5);
    firstBurst(d);
    for (int i = 0; i < 100; ++i)
        d.update(0.01f);
    CHECK(std::abs(d.particles()[0].vz + 207.49f) < 1.0f);
    // A swirl keeps its distance from the emitter point as it turns.
    const TextObject swirl =
        objectOf(system("Start Point Type=CDiskParticleStartPositionType\n{\n" + envelope("Inside Radius", 20, 0, 0) +
                            envelope("Outside Radius", 0, 0, 0) + "YX Ratio=1\n}\n",
                        "CSwirlParticleAI\n{\nAngular Velocity=2\n}", 1, 10.0f, 0.0f));
    ParticleSystem w(swirl, 9);
    firstBurst(w);
    const ParticleSystem::Particle first = w.particles()[0];
    for (int i = 0; i < 50; ++i)
        w.update(0.01f);
    const ParticleSystem::Particle &now = w.particles()[0];
    CHECK(std::abs(std::hypot(first.u, first.v) - 20.0f) < 0.01f);
    CHECK(std::abs(std::hypot(now.u, now.v) - 20.0f) < 0.01f);
    CHECK(std::abs(std::atan2(now.v, now.u) - std::atan2(first.v, first.u)) > 0.5f);
    // One that Tries To Collide, met by a wall at u = 5: it stays short of
    // it, its speed turned back; one that doesn't goes on through.
    const auto moving = [](bool collides) {
        std::string text = system("", "CFloatParticleAI\n{\n}", 1, 10.0f, 40.0f);
        // Its Cone Trajectory 0: along the ground, not up.
        const std::string up = envelope("Cone Trajectory", 90, 0, 0);
        text.replace(text.find(up), up.size(), envelope("Cone Trajectory", 0, 0, 0));
        if (collides)
            text.replace(text.find("Animated=1"), 10, "Animated=1\nTries To Collide=1");
        return objectOf(text);
    };
    const ParticleSystem::Blocker wall = [](size_t, float u0, float, float u1, float, float &vu, float &) {
        if ((u0 < 5.0f) == (u1 < 5.0f))
            return true;
        vu = -vu;
        return false;
    };
    for (const bool collides : {true, false}) {
        const TextObject o = moving(collides);
        ParticleSystem m(o, 3);
        CHECK(m.kinds()[0].triesToCollide == collides);
        firstBurst(m);
        float furthest = 0.0f;
        for (int i = 0; i < 100 && !m.particles().empty(); ++i) {
            m.update(0.01f, 0.0f, wall);
            furthest = std::max(furthest, m.particles()[0].u);
        }
        CHECK(collides ? furthest < 5.0f : furthest > 5.0f);
    }
}

void testShapes() {
    // A cylinder up the axis (straight up): each on a ring of 10 to 15
    // about the emitter point, from the ground to 54 up.
    const TextObject o = objectOf(system("Start Point Type=CCylinderParticleStartPositionType\n{\n" +
                                             envelope("Inside Radius", 10, 0, 0) + envelope("Outside Radius", 5, 0, 0) +
                                             envelope("Height of Cylinder", 54, 0, 0) + "YX Ratio=1\n}\n",
                                         "CFloatParticleAI\n{\n}", 50, 1.0f, 0.0f));
    ParticleSystem s(o, 11);
    firstBurst(s);
    CHECK(s.particles().size() == 50);
    for (const ParticleSystem::Particle &p : s.particles()) {
        const float r = std::hypot(p.u, p.v);
        CHECK(r >= 9.99f && r <= 15.01f && p.z >= -0.01f && p.z <= 54.01f);
    }
    // A line, its Center Length either way across the axis.
    const TextObject line = objectOf(
        system("Start Point Type=CLineParticleStartPositionType\n{\n" + envelope("Center Length", 60, 0, 0) + "}\n",
               "CFloatParticleAI\n{\n}", 50, 1.0f, 0.0f));
    ParticleSystem l(line, 13);
    firstBurst(l);
    float widest = 0.0f;
    for (const ParticleSystem::Particle &p : l.particles())
        widest = std::max(widest, std::hypot(p.u, p.v, p.z));
    CHECK(widest <= 60.01f && widest > 30.0f);
    // A disk following the cone starts on the side its particle goes.
    std::string coned =
        system("Start Point Type=CDiskParticleStartPositionType\n{\n" + envelope("Inside Radius", 20, 0, 0) +
                   envelope("Outside Radius", 0, 0, 0) + "YX Ratio=1\nUse Cone Angle For Start Pos=1\n}\n",
               "CFloatParticleAI\n{\n}", 20, 1.0f);
    for (const char *key : {"Outer Cone Angle", "Inner Cone Angle"}) {
        const std::string flat = envelope(key, 0, 0, 0);
        coned.replace(coned.find(flat), flat.size(), envelope(key, 45, 45, 0));
    }
    ParticleSystem c(objectOf(coned), 17);
    firstBurst(c);
    CHECK(c.particles().size() == 20);
    for (const ParticleSystem::Particle &p : c.particles()) {
        const float along = (p.u * p.vu + p.v * p.vv) / (std::hypot(p.u, p.v) * std::hypot(p.vu, p.vv));
        CHECK(along > 0.99f);
    }
}

void testOnMap() {
    // A relay whose particle system starts off; a message turns it on. An
    // action makes an entity with a system of its own, deleted a second on.
    const std::string off = system("Num Bursts To Stop After=1\n", "CFloatParticleAI\n{\n}", 3, 10.0f);
    std::string disabled = off;
    disabled.replace(disabled.find("Enabled=1"), 9, "Enabled=0");
    const std::string zax = "CLayerSaveData\n{\nWidth=1000\nHeight=1000\nView Position=500.000000,500.000000\n"
                            "Tree List=CSortList2D\n{\nLevel Part=CEntityBase\n{\nName=Sparks\nVisible=1\nActive=1\n"
                            "Activity=Array\n{\nItem Count=1\nActivity=" +
                            disabled + "}\nModel=Editor/Relay\nPosition X=300\nPosition Y=300\n}\n}\n}\n";
    MemoryArchive data;
    data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
    GameMap map;
    CHECK(!loadMap(data, "Levels/Test.zax", map));
    TextObject rules = objectOf("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=200,200\n}\n}\n");
    GameOptions options;
    MapScreen screen(data, rules, map, options, 0);
    uint64_t now = 0;
    const auto run = [&](uint64_t ms) {
        for (uint64_t t = 0; t < ms; t += 20)
            screen.update(now += 20);
    };
    run(1000);
    CHECK(screen.emitters().size() == 1 && screen.emitters()[0].system.particles().empty());
    TextObject on = objectOf("CSendMessageAction\n{\nMessage=particle system on\nTarget=Sparks\n}\n");
    screen.runAction(&on);
    run(1000);
    CHECK(screen.emitters()[0].system.particles().size() == 3 && !screen.emitters()[0].system.enabled());
    const TextObject make =
        objectOf("CCreateCustomEntityAction\n{\nNew Location=Sparks\nEntity=CEntityBase\n{\nName=Em Pulse\nVisible=0\n"
                 "Active=1\nActivity=Array\n{\nItem Count=2\nActivity=" +
                 system("", "CFloatParticleAI\n{\n}") +
                 "Activity=CActionAI\n{\nAction=CDelayAction\n{\nDelay=1\nNext Action=CDeleteAction\n{\n"
                 "Target Name=$trigger\n}\n}\n}\n}\n}\n}\n");
    screen.runAction(&make);
    CHECK(screen.emitters().size() == 2);
    const size_t part = screen.emitters()[1].part;
    CHECK(screen.map().parts[part].name == "Em Pulse" && screen.map().parts[part].x == 300.0f);
    run(500);
    CHECK(!screen.emitters()[1].system.particles().empty() && !screen.partState(part).deleted);
    run(1000);
    CHECK(screen.partState(part).deleted);
}

void testMeetsTrigger() {
    // Sparks that Try To Collide flying east at a crate: it's told of each
    // that it stops, as of any mover (0x4efac9), so its collide trigger
    // Triggered By Anything acts; another's, by Players, doesn't.
    const auto zaxWith = [](const std::string &by) {
        std::string sparks = system("", "CFloatParticleAI\n{\n}", 3, 10.0f, 40.0f);
        const std::string up = envelope("Cone Trajectory", 90, 0, 0);
        sparks.replace(sparks.find(up), up.size(), envelope("Cone Trajectory", 0, 0, 0));
        sparks.replace(sparks.find("Animated=1"), 10, "Animated=1\nTries To Collide=1");
        return "CLayerSaveData\n{\nWidth=1000\nHeight=1000\nView Position=500.000000,500.000000\n"
               "Tree List=CSortList2D\n{\nLevel Part=CEntityBase\n{\nName=Sparks\nVisible=1\nActive=1\n"
               "Activity=Array\n{\nItem Count=1\nActivity=" +
               sparks +
               "}\nModel=Editor/Relay\nPosition X=300\nPosition Y=300\n}\n"
               "Level Part=CEntityBase\n{\nName=Crate\nVisible=1\nActive=1\nActivity=Array\n{\nItem Count=1\n"
               "Activity=CollideTriggerAI\n{\n" +
               by +
               "=1\nAction=CActivateAction\n{\nTarget Name=Lamp\n}\n}\n}\nModel=Props/Crate\n"
               "Position X=320\nPosition Y=300\n}\n"
               "Level Part=CEntityBase\n{\nName=Lamp\nActive=0\n}\n}\n}\n";
    };
    for (const std::string by : {"Triggered By Anything", "Triggered By Players"}) {
        const std::string zax = zaxWith(by);
        MemoryArchive data;
        data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
        data.files["Cache/Models/Props/Crate.mdl16"] =
            modelFile("Crate", 1, 1, 100.0f, {{-5, -10}, {5, -10}, {5, 10}, {-5, 10}, {-5, -10}});
        GameMap map;
        CHECK(!loadMap(data, "Levels/Test.zax", map));
        TextObject rules =
            objectOf("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=200,200\n}\n}\n");
        GameOptions options;
        MapScreen screen(data, rules, map, options, 0);
        uint64_t now = 0;
        for (int i = 0; i < 100; ++i)
            screen.update(now += 20);
        CHECK(screen.partState(2).active == (by == "Triggered By Anything"));
    }
}

void testCollidable() {
    // Sparks standing still at the emitter, Collidable: each is Collideable
    // itself (0x524e11), so a thing thrown across it is turned and a shape
    // over it is blocked; without Collidable, neither.
    for (const bool collidable : {true, false}) {
        std::string sparks = system("Num Bursts To Stop After=1\n", "CFloatParticleAI\n{\n}", 1, 10.0f, 0.0f);
        sparks.replace(sparks.find("Animated=1"), 10,
                       std::string("Animated=1\nTries To Collide=1\nCollidable=") + (collidable ? "1" : "0"));
        const std::string zax = "CLayerSaveData\n{\nWidth=1000\nHeight=1000\nView Position=500.000000,500.000000\n"
                                "Tree List=CSortList2D\n{\nLevel Part=CEntityBase\n{\nName=Sparks\nVisible=1\n"
                                "Active=1\nActivity=Array\n{\nItem Count=1\nActivity=" +
                                sparks + "}\nModel=Editor/Relay\nPosition X=300\nPosition Y=300\n}\n}\n}\n";
        MemoryArchive data;
        data.files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
        data.files["Cache/Models/Particles/Spark.mdl16"] =
            modelFile("Spark", 1, 1, 0.0f, {{-5, -5}, {5, -5}, {5, 5}, {-5, 5}, {-5, -5}});
        GameMap map;
        CHECK(!loadMap(data, "Levels/Test.zax", map));
        TextObject rules =
            objectOf("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=200,200\n}\n}\n");
        GameOptions options;
        MapScreen screen(data, rules, map, options, 0);
        uint64_t now = 0;
        for (int i = 0; i < 50; ++i)
            screen.update(now += 20);
        CHECK(screen.emitters()[0].system.particles().size() == 1);
        float vx = 100.0f;
        float vy = 0.0f;
        size_t struck = 0;
        CHECK(screen.throwPasses(280.0f, 300.0f, 320.0f, 300.0f, vx, vy, &struck) != collidable);
        CHECK(!collidable || (struck == SIZE_MAX && vx < 0.0f));
        const std::vector<std::pair<float, float>> box = {{-2, -2}, {2, -2}, {2, 2}, {-2, 2}};
        CHECK(screen.shapeBlockedAt(box, SIZE_MAX, 303.0f, 300.0f) == collidable);
        CHECK(!screen.shapeBlockedAt(box, SIZE_MAX, 330.0f, 300.0f));
    }
}

void testDrawnAmong() {
    // A still red spark where its emitter stands, (100, 100); a blue crate
    // over it, standing in front of it (lifted from y 120) or behind it
    // (sunk from y 80): drawn over it in front, under it behind.
    const auto spark = [](int crateY, int lift) {
        const std::string zax =
            "CLayerSaveData\n{\nWidth=1000\nHeight=1000\nView Position=100.000000,100.000000\n"
            "Tree List=CSortList2D\n{\nLevel Part=CEntityBase\n{\nName=Sparks\nActivity=Array\n{\nItem Count=1\n"
            "Activity=" +
            system("", "CFloatParticleAI\n{\n}", 1, 100.0f, 0.0f) +
            "}\nModel=Editor/Relay\nPosition X=100\nPosition Y=100\n}\n"
            "Level Part=CEntityBase\n{\nName=Crate\nModel=Things/Crate\nPosition X=100\nPosition Y=" +
            std::to_string(crateY) + "\nRendering Height=" + std::to_string(lift) + "\n}\n}\n}\n";
        auto data = std::make_unique<MemoryArchive>();
        data->files["Levels/Test.zax"] = std::vector<uint8_t>(zax.begin(), zax.end());
        ModelLook red;
        red.colour = 0xf800;
        data->files["Cache/Models/Particles/Spark.mdl16"] = modelFile("Spark", 1, 1, 0.0f, {}, 0.0f, false, 0.0f, red);
        ModelLook blue;
        blue.colour = 0x001f;
        blue.size = 40;
        data->files["Cache/Models/Things/Crate.mdl16"] = modelFile("Crate", 1, 1, 0.0f, {}, 0.0f, false, 0.0f, blue);
        GameMap map;
        CHECK(!loadMap(*data, "Levels/Test.zax", map));
        TextObject rules =
            objectOf("CRules\n{\nCustom Rules=CCustomRules\n{\nScreen Pos=0,0\nScreen Size=200,200\n}\n}\n");
        GameOptions options;
        MapScreen screen(*data, rules, map, options, 0);
        uint64_t now = 0;
        while (now < 5000 && (screen.emitters().empty() || screen.emitters()[0].system.particles().empty()))
            screen.update(now += 20);
        Surface view;
        view.create(200, 200, PixelFormat::kRGBA32);
        screen.draw(view, now);
        return std::array<uint8_t, 3>{view.row(100)[100 * 4], view.row(100)[100 * 4 + 1], view.row(100)[100 * 4 + 2]};
    };
    const auto front = spark(120, 20);
    CHECK(front[2] > 200 && front[0] < 50);
    const auto behind = spark(80, -20);
    CHECK(behind[0] > 200 && behind[2] < 50);
}

} // namespace

static const reluva::test::Suite
    kSuite("stawayteam.unit.particles",
           {
               {"envelopes", [](const std::filesystem::path &) { testEnvelopes(); }},
               {"bursts", [](const std::filesystem::path &) { testBursts(); }},
               {"motions", [](const std::filesystem::path &) { testMotions(); }},
               {"shapes", [](const std::filesystem::path &) { testShapes(); }},
               {"on a map", [](const std::filesystem::path &) { testOnMap(); }},
               {"meeting a trigger", [](const std::filesystem::path &) { testMeetsTrigger(); }},
               {"drawn among", [](const std::filesystem::path &) { testDrawnAmong(); }},
               {"collidable", [](const std::filesystem::path &) { testCollidable(); }},
           });
