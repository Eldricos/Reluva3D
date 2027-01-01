// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/platformer/formats/tileset.h"
#include "engines/platformer/formats/words.h"
#include "engines/platformer/game/world.h"
#include "engines/platformer/render/effects.h"

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/**
 * A game's art: its own tiles.png and sprites.png where it has them, else
 * the engine's (systems/art.md), and the levels' backdrops as they're asked for.
 */
class Art {
public:
    /** The engine's own art alone. */
    Art();
    /**
     * Reads the game's art from its folder; what's missing or unreadable is
     * the engine's own.
     * @return The problems met, a sentence each, for the log and the editor.
     */
    std::vector<std::string> load(const std::filesystem::path &gameDir);

    /** The tiles, as the game plays them. */
    const TileSet &tiles() const { return _tiles; }
    /** Changes what a tile does, for the editor. */
    TileSet &tiles() { return _tiles; }
    /** A sprite frame and the picture it's in: the game's own, else the engine's; null when neither has it. */
    const SpriteFrame *frame(std::string_view name, const image::Image **image) const;
    /** Whether the game's own sprites.png has the frame. */
    bool ownFrame(std::string_view name) const { return _sprites.find(name) != nullptr; }
    /** The game's own frames, as its sprites.ini names them. */
    const SpriteFrames &ownFrames() const { return _sprites.frames; }
    /** The game's own sprites: its sprites.png and where its frames are, as read. */
    const SpriteSheet &ownSprites() const { return _sprites; }
    /** Gives the game sprites of its own, all it has, for the editor: as drawn, not yet saved. */
    void setOwnSprites(SpriteSheet sprites);
    /**
     * The game's own frames whose names the engine never draws (those its
     * own art hasn't): misspelt, they leave the engine's frame in their place.
     */
    std::vector<std::string> unknownFrames() const;
    /** Each of unknownFrames() as a sentence for Check, with the engine's frame it's nearest, if one is near. */
    std::vector<std::string> frameProblems() const;
    /**
     * The game's own enemy types, whose frames are the game's to name
     * (enemyFrame): not unknown, and those missing a problem for Check.
     */
    void setEnemyTypes(const std::vector<EnemyType> &types) { _enemies = types; }
    /**
     * The frames the game's enemy types want and the game hasn't, as
     * sentences for Check: a type's first, when it names its sprite, and a
     * stunned one's, once it has a first.
     */
    std::vector<std::string> enemyFrameProblems() const;
    /**
     * The farthest any frame, the game's or the engine's, reaches from its
     * handle, in pixels: how far outside the view a thing can be and still
     * show in it.
     */
    int reach() const { return _reach; }
    /** A level's backdrop picture, read the first time; null when there's none. */
    const image::Image *backdrop(const std::string &file) const;
    /** Whether the game has its own tiles. */
    bool ownTiles() const { return _ownTiles; }
    /**
     * What's wrong with the game's tiles.png or tiles.ini, there but not
     * read whole, so that the tiles played aren't all they hold; empty when
     * nothing is.
     */
    const std::string &tilesProblem() const { return _tilesProblem; }
    /**
     * What's wrong with the game's sprites.png or sprites.ini, there but not
     * read, so that none of its frames are the game's own; empty when nothing is.
     */
    const std::string &spritesProblem() const { return _spritesProblem; }

private:
    TileSet _tiles;
    SpriteSheet _sprites; // the game's; the engine's are builtinSprites()
    int _reach = 0;
    bool _ownTiles = false;
    std::string _tilesProblem;
    std::string _spritesProblem;
    std::filesystem::path _dir;
    std::vector<EnemyType> _enemies;
    mutable std::map<std::string, image::Image> _backdrops;
};

/**
 * What of a game's art and sound the engine passes over, as Check says:
 * Art::frameProblems() and enemyFrameProblems(), then its tile groups'
 * tileGroupProblems(), then soundFileProblems() and speakerFileProblems(), then the lines of
 * story.txt and ending.txt the game can't follow and the pictures,
 * sprite frames, sounds and music they name that it can't show or play.
 * @param texts story.txt's and ending.txt's text, by those names, to check
 *        in place of the files: the editor's, saved or not; null for the files.
 * @param project Its episodes' own story and ending files are checked too,
 *        each once, from the files; null for none.
 */
std::vector<std::string> mediaProblems(const std::filesystem::path &gameDir, const Art &art,
                                       const std::map<std::string, std::string> *texts = nullptr,
                                       const Project *project = nullptr);

/**
 * The lines of a story.txt's or an ending.txt's text the game can't
 * follow, and the pictures, sprite frames, sounds and music it names that
 * the game hasn't, as "line 3: ...".
 */
std::vector<std::string> storyProblems(const std::filesystem::path &gameDir, const Art &art, const std::string &text);

/** The tile a tile is shown as at a time, after its animation (TileInfo::animNext). */
uint16_t animatedTile(const TileSet &tiles, uint16_t tile, uint64_t ticks);

/**
 * Draws one tile with its top left at (x, y); `scale` pixels to the
 * tileset's each, or with a scale of 1, `shrink` times smaller.
 */
void drawTile(Surface &s, const TileSet &tiles, uint16_t tile, int x, int y, int scale = 1, int shrink = 1);

/** Draws a sprite frame by its handle at (x, y), scaled or shrunk as drawTile; false when the art hasn't it. */
bool drawSprite(Surface &s, const Art &art, std::string_view frame, int x, int y, bool flip = false, int scale = 1,
                int shrink = 1);

/**
 * The second player's colours where the game has no `player2` frames: the
 * first's frames, each blue-green colour turned to its red-blue (the
 * engine's cyan jacket magenta), the rest as they are.
 */
Color secondPlayerColor(Color c);
/** The second player's own frame for one of the first's: "player.stand" is "player2.stand". */
std::string secondPlayerFrame(std::string_view frame);
/**
 * Draws one of the first player's frames as the second: the game's
 * `player2` frame if it has one, else the first's in secondPlayerColor.
 */
bool drawSecondPlayer(Surface &s, const Art &art, std::string_view frame, int x, int y, bool flip);

/**
 * Where the view of a world is, in pixels; it follows the player as the
 * game's does. With two, on the middle of them while both fit (kApartX,
 * kApartY), else the first (World::leader).
 */
struct Camera {
    int x = 0;
    int y = 0;
    int lead = 0;    // how far ahead of the player it looks across, in pixels, eased towards leadDir's side
    int leadDir = 1; // the side it looks to: the player's facing, once they have kept to it a while
    int turned = 0;  // ticks the player has faced away from leadDir
    int fall = 0;    // how much further below the player it shows, falling fast, in pixels

    /**
     * Moves the view on a tick towards the player.
     * @param snap Straight there, as when a level starts.
     */
    void follow(const World &world, int viewW, int viewH, bool snap);
    /** The same for one player alone, as follow is with one. */
    void followOne(const World &world, const Player &p, int viewW, int viewH, bool snap);
    /** The same for two. */
    void followTwo(const World &world, int viewW, int viewH, bool snap);
    /** Brings the view into the level, as following does: one smaller than the view in its middle. */
    void keepIn(const Level &level, int viewW, int viewH);
};

/**
 * How far a Screen Shake moves the view now, in pixels, each way: drawn so,
 * the world changes nothing (World::shake). 0 and 0 with none.
 */
void shakeOffset(const World &world, int &dx, int &dy);

/** A boost's item's frame, which the status bar shows it by too; empty for kBoostNone. */
std::string_view boostFrame(int boost);
/** An item's frame, by its use: its pickup's, which the status bar shows it by too. */
std::string_view itemFrame(ItemUse use);
/** A game's weapon's frame: its pickup's, or its shot's now, by its look. */
std::string weaponFrame(const Weapon &weapon, bool item, uint64_t ticks);
/**
 * The sprite frame an actor is drawn with now; empty for one that isn't drawn, or a game's enemy (enemyFrame). A
 * game's weapon's shot and pickup are drawn as weaponFrame says.
 */
std::string_view actorFrame(const Actor &a, uint64_t ticks);
/**
 * The frame one of the game's enemies is drawn with now: its sprite's
 * `0` and `1` in turn, and `.stun` stunned, each the `0` where the game
 * hasn't it; where it hasn't even that, the frame of the engine's enemy
 * the type looks like, as that enemy would be drawn doing the same.
 */
std::string enemyFrame(const Actor &a, const EnemyType &type, const Art &art, uint64_t ticks);
/** The frame the editor shows a type with: its sprite's first, else its look's. */
std::string enemyIcon(const EnemyType &type, const Art &art);
/** The sprite frame the player is drawn with now; empty when not drawn. */
std::string playerFrame(const Player &p);

/**
 * Draws the world as the camera sees it into `s`: what's in the view, and
 * near enough to it that its sprite reaches in; then the level's weather
 * and darkness, as much of them as `effects` has shown, which change
 * nothing of the world.
 * @param keySymbols Each key colour's symbol drawn over a game's own key
 *        gems, holders and doors, which the engine's own art has already.
 */
void drawWorld(Surface &s, const World &world, const Art &art, const Camera &camera, bool keySymbols = true,
               Effects effects = Effects::kOn);

/**
 * The lights of a dark level as the world has them in the view, in the
 * view's pixels: each player's still in play, at the middle of their
 * body, unless the level gives them none, then levelLights'.
 */
std::vector<Light> worldLights(const World &world, const TileSet &tiles, const Camera &camera, int viewW, int viewH);

/**
 * Draws a level's backdrop layers, farthest first, over what's in `s`, as
 * the camera sees them on a screen the size of `s`.
 */
void drawBackdrops(Surface &s, const Art &art, const Level &level, const Camera &camera);
/**
 * The same for a screen `screenH` pixels high with its top left at
 * (screenX, screenY) in `s`, each layer drawn on past the screen, as
 * repeated or not, over the whole of `s`: the editor's view, larger or
 * smaller than the game's, showing the layers where play has them on
 * that screen.
 */
void drawBackdrops(Surface &s, const Art &art, const Level &level, const Camera &camera, int screenX, int screenY,
                   int screenH);

/** Draws the score box: the score, lives and shots, at the top left; with two players, under it, who's in, in `words`. */
void drawScoreBox(Surface &s, const World &world, const Art &art, const Words &words = Words::english());
/** Draws the level's time so far (World::ticks, as timeText writes it) at the top right. */
void drawLevelTimer(Surface &s, const World &world);
/** The health of an enemy with a Health Bar, in the view and not yet stunned, as a bar across the top. */
void drawBossBar(Surface &s, const World &world, const Camera &camera);
/**
 * Each Bonus Word in the level as a strip along the bottom: its letters
 * taken lit, those to take dim, red once one is taken out of order, green
 * once spelt; nothing in a level without one.
 */
void drawWordStrip(Surface &s, const World &world);
/**
 * The debug keys' collision boxes (front-end.md#debug-keys): each player's
 * body in white, what hurts in red (enemies, darts, lit zapper beams), the
 * rest of what's in the level in yellow, each actor's box as World uses it.
 */
void drawCollisionBoxes(Surface &s, const World &world, const Camera &camera);

} // namespace reluva::platformer
