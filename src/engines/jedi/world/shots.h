// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/blasts.h"
#include "engines/jedi/world/collision.h"
#include "engines/jedi/world/stage.h"

#include <cstdint>
#include <list>
#include <vector>

namespace reluva::jedi {

/** All that's fired, thrown or laid, by the original's numbers for them (0x48794). */
struct Shot {
    enum Kind : int {
        kFist,
        kPistol,
        kRifle,
        kDetonator,
        kRepeater,
        kPlasma, // of the fusion cutter
        kMortar,
        kLitMine,
        kMine,
        kLandMine,
        kConcussion,
        kCannon,
        kMissile,
        kTurret,
        kRemote,
        kExploding,
        kSeeker,
        kProbeFire,
        kFireball,
    };
};

/**
 * What flies, bounces or lies in wait till it goes off
 * (docs/engines/jedi/games/darkforces/systems/fighting.md).
 */
class Shots {
public:
    /** One of them; a reference lasts as long as it does. */
    struct Flying {
        int kind = Shot::kFist;
        int object = -1;
        Fixed harm = 0;
        uint32_t nextLoss = 0;
        /** In this frame, and a second. */
        ///@{
        Vector3 move;
        Vector3 velocity;
        ///@}
        Fixed speed = 0;
        Fixed slope = 0; // down, for each 1 of the way seen from above
        /** Which way it goes, seen from above. */
        ///@{
        Fixed directionX = 0;
        Fixed directionZ = 0;
        ///@}
        int ignored = -1; // an object it flies through
        int by = -1;      // whom its blast doesn't hurt
        int from = -1;    // the enemy that shot it, even once it has bounced
        uint32_t until = 0;
        int turn = 0; // of a seeker, in angle units a second
        int bounces = 0;
        int sound = 0;
        bool mayFlyBy = true; // and be heard as it does
        int endBlast = Blast::kNone;
    };

    Shots(Stage &stage, Animations &animations, Blasts &blasts)
        : _stage(stage), _animations(animations), _blasts(blasts) {}

    /** Makes one, still at rest. */
    Flying &make(int kind, int sector, const Vector3 &place);
    /** Sends it the way of its object's angles, or of others (0x4a7c4). */
    ///@{
    void aim(Flying &shot);
    void aim(Flying &shot, int pitch, int yaw);
    ///@}
    /** Sends it to a place (0x4a9e4). */
    void aimAt(Flying &shot, const Vector3 &place);
    /** The same, to where the player will be by then if they go on as they do (0x4aa64). */
    void aimAhead(Flying &shot);
    /** Throws it up so that it comes down on a place (0x25520). */
    void lob(Flying &shot, const Vector3 &place);
    /** Sends it along a direction (0x4a824). @param sinPitch Up. */
    void send(Flying &shot, Fixed sinPitch, Fixed cosPitch, Fixed directionX, Fixed directionZ);
    /**
     * Moves one now, before its first turn: from who fires to the muzzle.
     * @return Whether it's still there.
     */
    bool advance(Flying &shot, const Vector3 &by);
    /** The shots' turn in a frame (0x4ad84). @param ears Where the player hears them from. */
    void run(const Vector3 &ears);
    /** Has a mine go off in so many ticks (0x4ad54). */
    void light(int object, int ticks);
    /** To be called before an object goes. */
    void forget(int object);

    /** How hard one pushes what it hits (0x4ab38). */
    static Vector3 pushOf(const Flying &shot);

private:
    /** What became of a move. */
    enum class End { kNone, kGone, kStruck, kTimeOut, kInWater };

    /** The way of one move, as far as it's known. */
    struct Path {
        std::vector<int> sectors;
        Vector3 aim;
        WallPlace wall;
        bool water = false;
        bool stopped = false;
        int sector() const { return sectors.back(); }
    };
    struct Strike {
        int object = -1;
        Vector3 place;
    };

    End turnOf(Flying &shot);
    End moveIt(Flying &shot);
    End seek(Flying &shot);
    /** 0x495b0 */
    End follow(Flying &shot);
    Path trace(Flying &shot);
    void hitWall(Flying &shot, Path &path, const WallPlace &wall, Fixed y);
    void hitFlat(Flying &shot, Path &path, Fixed height, bool isFloor);
    /** Who's first in the way (0x4a668). */
    Strike findStruck(Flying &shot, const Path &path);
    void scatter(Flying &shot);
    void bounce(Flying &shot);
    void finishBounce(Flying &shot, Path &path);
    /** 0x4abac @return Whether it's still there. */
    bool settle(Flying &shot, End end);
    void remove(Flying &shot) const;
    void hear(Flying &shot, const Vector3 &ears);

    Stage &_stage;
    Animations &_animations;
    Blasts &_blasts;
    std::list<Flying> _flying;
};

} // namespace reluva::jedi
