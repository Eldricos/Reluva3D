// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A world's state as text, for a game saved in a level
// (docs/engines/platformer/formats/sav.md#level-state).

#include "common/text.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/game/objects.h"
#include "engines/platformer/game/world.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <limits>
#include <map>
#include <sstream>
#include <utility>

namespace reluva::platformer {

namespace {

// Each field of a thing, by the name the state gives it. The same list writes and reads, so the two can't differ.
template<class A, class V>
void actorFields(A &a, V &&v) {
    v("type", a.type);
    v("object", a.object);
    v("x", a.x);
    v("y", a.y);
    v("vx", a.vx);
    v("vy", a.vy);
    v("half_width", a.halfWidth);
    v("height", a.height);
    v("dir", a.dir);
    v("state", a.state);
    v("timer", a.timer);
    v("health", a.health);
    v("max_health", a.maxHealth);
    v("points", a.points);
    v("boss", a.boss);
    v("kind", a.kind);
    v("value", a.value);
    v("home_x", a.homeX);
    v("home_y", a.homeY);
    v("dx", a.dx);
    v("dy", a.dy);
    v("speed", a.speed);
    v("on", a.on);
    v("alive", a.alive);
    v("ground", a.ground);
    v("stomp", a.stomp);
    v("holds", a.holds);
    v("held_from", a.heldFrom);
    v("id", a.id);
    v("target", a.target);
    v("text", a.text);
    v("area_w", a.areaW);
    v("area_h", a.areaH);
    v("saved", a.saved);
}

template<class P, class V>
void playerFields(P &p, V &&v) {
    v("x", p.x);
    v("y", p.y);
    v("vx", p.vx);
    v("vy", p.vy);
    v("dir", p.dir);
    v("state", p.state);
    v("state_ticks", p.stateTicks);
    v("jump_ticks", p.jumpTicks);
    v("coyote", p.coyote);
    v("stood", p.stood);
    v("jump_buffer", p.jumpBuffer);
    v("shoot_ticks", p.shootTicks);
    v("shoot_dir", p.shootDir);
    v("cooldown", p.cooldown);
    v("walk_ticks", p.walkTicks);
    v("look_ticks", p.lookTicks);
    v("look", p.look);
    v("platform", p.platform);
    v("stomping", p.stomping);
    v("stomp_from", p.stompFrom);
    v("dropped", p.dropped);
    v("no_grab", p.noGrab);
    v("safe_ticks", p.safeTicks);
    v("ledge_x", p.ledgeX);
    v("ledge_y", p.ledgeY);
    v("from_x", p.fromX);
    v("from_y", p.fromY);
    v("fell", p.fell);
    v("water", p.water);
    v("map_dx", p.mapDx);
    v("map_dy", p.mapDy);
    v("warp_x", p.warpX);
    v("warp_y", p.warpY);
    v("teleporter", p.teleporter);
}

// A player's fields only some games use: written only when they aren't as a player just placed has them, so that
// a game without health, boosts, wall jumps or ropes saves as it did before there were any.
template<class P, class V>
void playerExtras(P &p, V &&v) {
    v("health", p.health);
    v("knock", p.knock);
    v("boost", p.boost);
    v("boost_ticks", p.boostTicks);
    v("kick", p.kick);
    v("hold", p.hold);
    v("hold_at", p.holdAt);
}

template<class C, class V>
void controlExtras(C &c, V &&v) {
    v("weapon", c.weapon);
    v("item", c.item);
    v("next_item", c.nextItem);
}

template<class C, class V>
void carriedExtras(C &c, V &&v) {
    v("health_ups", c.healthUps);
    v("weapons", c.weapons);
    v("weapon_ammo", c.weaponAmmo);
    v("weapon", c.weapon);
    v("items", c.items);
    v("item", c.item);
}

template<class C, class V>
void controlFields(C &c, V &&v) {
    v("left", c.left);
    v("right", c.right);
    v("up", c.up);
    v("down", c.down);
    v("jump", c.jump);
    v("pogo", c.pogo);
    v("shoot", c.shoot);
}

template<class C, class V>
void carriedFields(C &c, V &&v) {
    v("score", c.score);
    v("next_life", c.nextLife);
    v("lives", c.lives);
    v("ammo", c.ammo);
    v("drops", c.drops);
    v("goals", c.goals);
    v("abilities", c.abilities);
}

// A field as the state writes it.
struct Writer {
    std::vector<std::pair<std::string, std::string>> fields;

    template<class T>
    void operator()(const char *name, const T &value) {
        fields.emplace_back(name, text(value));
    }
    static std::string text(bool value) { return value ? "1" : "0"; }
    static std::string text(int value) { return std::to_string(value); }
    static std::string text(int64_t value) { return std::to_string(value); }
    static std::string text(ActorType value) { return std::to_string(int(value)); }
    static std::string text(PlayerState value) { return std::to_string(int(value)); }
    static std::string text(const std::string &value) { return value; }
    static std::string text(const std::vector<uint16_t> &value) {
        std::string out;
        for (const uint16_t tile : value)
            out += (out.empty() ? "" : ",") + std::to_string(tile);
        return out;
    }
    template<size_t N>
    static std::string text(const std::array<int, N> &value) {
        std::string out;
        for (const int n : value)
            out += (out.empty() ? "" : ",") + std::to_string(n);
        return out;
    }
};

bool parseInt(const std::string &text, int64_t &out, int64_t min, int64_t max) {
    const char *end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), end, out);
    return ec == std::errc() && ptr == end && !text.empty() && out >= min && out <= max;
}

// A line's `key=value` words, read into the fields they name; those it doesn't name stay as they are.
struct Reader {
    std::map<std::string, std::string> words;
    bool good = true;

    template<class T>
    void operator()(const char *name, T &value) {
        const auto it = words.find(name);
        if (it != words.end())
            good = read(it->second, value) && good;
    }
    // Far enough inside int's range that sums of two of them don't overflow.
    static constexpr int64_t kLimit = int64_t(1) << 28;
    static bool read(const std::string &text, bool &out) {
        out = text == "1";
        return text == "0" || text == "1";
    }
    static bool read(const std::string &text, int &out) {
        int64_t n = 0;
        if (!parseInt(text, n, -kLimit, kLimit))
            return false;
        out = int(n);
        return true;
    }
    static bool read(const std::string &text, int64_t &out) { return parseInt(text, out, 0, int64_t(1) << 50); }
    static bool read(const std::string &text, ActorType &out) {
        int64_t n = 0;
        if (!parseInt(text, n, 0, int(ActorType::kRope)))
            return false;
        out = ActorType(n);
        return true;
    }
    static bool read(const std::string &text, PlayerState &out) {
        int64_t n = 0;
        if (!parseInt(text, n, 0, int(PlayerState::kRope)))
            return false;
        out = PlayerState(n);
        return true;
    }
    static bool read(const std::string &text, std::string &out) {
        out = text;
        return true;
    }
    template<size_t N>
    static bool read(const std::string &text, std::array<int, N> &out) {
        const std::vector<std::string> parts = text::split(text, ',');
        if (parts.size() != N)
            return false;
        for (size_t i = 0; i < N; ++i)
            if (!read(parts[i], out[i]))
                return false;
        return true;
    }
    static bool read(const std::string &text, std::vector<uint16_t> &out) {
        out.clear();
        for (const std::string &part : text::split(text, ',')) {
            int64_t n = 0;
            if (part.empty() && text.empty())
                break;
            if (!parseInt(part, n, 0, kMaxTiles - 1))
                return false;
            out.push_back(uint16_t(n));
        }
        return true;
    }
};

std::string fieldsLine(const std::string &start, const std::vector<std::pair<std::string, std::string>> &fields) {
    std::string line = start;
    for (const auto &[name, value] : fields)
        line += " " + name + "=" + quoteWord(value);
    return line;
}

template<class T, class F>
std::string wholeLine(const std::string &start, const T &value, F fields) {
    Writer w;
    fields(value, w);
    return fieldsLine(start, w.fields);
}

// The fields of `value` that aren't as they are in a T just made, after a space each.
template<class T, class F>
std::string extraFields(const T &value, F fields) {
    Writer now;
    Writer before;
    fields(value, now);
    fields(T{}, before);
    std::string out;
    for (size_t i = 0; i < now.fields.size(); ++i)
        if (now.fields[i] != before.fields[i])
            out += " " + now.fields[i].first + "=" + quoteWord(now.fields[i].second);
    return out;
}

// The fields of `a` that aren't as they are in `was`.
std::vector<std::pair<std::string, std::string>> changed(const Actor &a, const Actor &was) {
    Writer now;
    Writer before;
    actorFields(a, now);
    actorFields(was, before);
    std::vector<std::pair<std::string, std::string>> out;
    for (size_t i = 0; i < now.fields.size(); ++i)
        if (now.fields[i] != before.fields[i])
            out.push_back(now.fields[i]);
    return out;
}

// A line's first word, the rest as `key=value` words; false for one that isn't.
bool splitLine(const std::string &line, std::string &head, std::vector<std::string> &rest,
               std::map<std::string, std::string> &words) {
    std::vector<std::string> all;
    if (!splitWords(line, all) || all.empty())
        return false;
    head = all[0];
    for (size_t i = 1; i < all.size(); ++i) {
        const size_t eq = all[i].find('=');
        if (eq == std::string::npos)
            rest.push_back(all[i]);
        else
            words[all[i].substr(0, eq)] = all[i].substr(eq + 1);
    }
    return true;
}

bool madeInPlay(ActorType type) {
    return type == ActorType::kShot || type == ActorType::kDart || type == ActorType::kZap ||
           type == ActorType::kPopup || type == ActorType::kPiece || type == ActorType::kBomb ||
           type == ActorType::kBlast;
}

} // namespace

uint64_t World::fingerprint() const {
    // FNV-1a, over what the level began with that the state's changes are told from.
    uint64_t h = 1469598103934665603ull;
    const auto add = [&h](uint64_t v) {
        for (int i = 0; i < 8; ++i) {
            h ^= (v >> (8 * i)) & 0xff;
            h *= 1099511628211ull;
        }
    };
    add(uint64_t(_level.width));
    add(uint64_t(_level.height));
    add(uint64_t(_skill));
    for (const auto &plane : _start->planes)
        for (const uint16_t tile : plane)
            add(tile);
    for (const Actor &a : _start->actors) {
        Writer w;
        actorFields(a, w);
        for (const auto &[name, value] : w.fields)
            for (const char c : value)
                add(uint8_t(c));
    }
    // The state has the game's weapons and items by place: with others in game.ini since, it isn't this one's.
    // A game without either has nothing added, and its fingerprints are as before there were any.
    for (const Weapon &w : _project->weapons) {
        for (const char c : w.name)
            add(uint8_t(c));
        add(0);
    }
    for (const ItemType &item : _project->items) {
        for (const char c : item.name)
            add(uint8_t(c));
        add(1);
    }
    return h;
}

std::vector<std::string> World::saveState() const {
    std::vector<std::string> lines;
    lines.push_back(text::format("world fingerprint=%016llx ticks=%llu respawn_x=%d respawn_y=%d items_taken=%d "
                                 "secrets_found=%d bonus_given=%d exit=%d",
                                 static_cast<unsigned long long>(fingerprint()),
                                 static_cast<unsigned long long>(_ticks), _respawnX, _respawnY, _itemsTaken,
                                 _secretsFound, int(_bonusGiven), _exitObject));
    // A two-player game's alone: one player's state has none of them.
    if (_count == 2)
        lines.back() += text::format(" players=2 lost=%d apart=%d", _lost, _apart);
    lines.push_back(wholeLine("carried", _carried, [](const Carried &c, Writer &w) { carriedFields(c, w); }) +
                    extraFields(_carried, [](const Carried &c, Writer &w) { carriedExtras(c, w); }));
    lines.push_back(text::format("keys %d %d %d %d", _keys[0], _keys[1], _keys[2], _keys[3]));
    // This level's goal items alone, by their tiles: the others are the saved game's, and the level may be renamed.
    std::string taken = "taken";
    const std::string prefix = _file + "#";
    for (const std::string &name : _taken)
        if (name.rfind(prefix, 0) == 0)
            taken += " " + name.substr(prefix.size());
    lines.push_back(taken);
    std::ostringstream random;
    random << _random;
    lines.push_back("random " + random.str());
    for (int i = 0; i < _count; ++i) {
        const std::string number = i == 0 ? "" : "2";
        const Player &p = _players[size_t(i)];
        lines.push_back(wholeLine("player" + number, p, [](const Player &q, Writer &w) { playerFields(q, w); }) +
                        extraFields(p, [](const Player &q, Writer &w) { playerExtras(q, w); }));
        if (_count == 2)
            lines.back() += text::format(" out=%d", int(p.out));
        const Controls &c = _was[size_t(i)];
        lines.push_back(wholeLine("controls" + number, c, [](const Controls &d, Writer &w) { controlFields(d, w); }) +
                        extraFields(c, [](const Controls &d, Writer &w) { controlExtras(d, w); }));
    }
    for (int plane = 0; plane < kPlanes; ++plane)
        for (size_t i = 0; i < _level.planes[size_t(plane)].size(); ++i)
            if (_level.planes[size_t(plane)][i] != _start->planes[size_t(plane)][i])
                lines.push_back(text::format("tile %d %d %d %d", plane, int(i % size_t(_level.width)),
                                             int(i / size_t(_level.width)), int(_level.planes[size_t(plane)][i])));
    lines.push_back(text::format("actors %d", int(_actors.size())));
    for (size_t i = 0; i < _actors.size(); ++i) {
        const bool fromLevel = i < _start->actors.size();
        const auto fields = changed(_actors[i], fromLevel ? _start->actors[i] : Actor{});
        // One made in play always says what it is, even where that's the default.
        if (!fromLevel)
            lines.push_back(
                fieldsLine("actor " + std::to_string(i) + " type=" + Writer::text(_actors[i].type), fields));
        else if (!fields.empty())
            lines.push_back(fieldsLine("actor " + std::to_string(i), fields));
    }
    return lines;
}

bool World::loadState(const std::vector<std::string> &lines) {
    World w = *this;
    bool sawWorld = false;
    bool sawActors = false;
    for (const std::string &line : lines) {
        std::string head;
        std::vector<std::string> rest;
        std::map<std::string, std::string> words;
        if (!splitLine(line, head, rest, words))
            return false;
        Reader r;
        r.words = words;
        if (head == "world") {
            int64_t n = 0;
            const auto it = words.find("fingerprint");
            if (it == words.end() ||
                it->second != text::format("%016llx", static_cast<unsigned long long>(fingerprint())))
                return false;
            if (words.count("ticks") && !parseInt(words["ticks"], n, 0, std::numeric_limits<int64_t>::max()))
                return false;
            w._ticks = uint64_t(n);
            r("respawn_x", w._respawnX);
            r("respawn_y", w._respawnY);
            r("items_taken", w._itemsTaken);
            r("secrets_found", w._secretsFound);
            r("bonus_given", w._bonusGiven);
            r("exit", w._exitObject);
            int players = 1;
            r("players", players);
            if (players != _count)
                return false;
            r("lost", w._lost);
            r("apart", w._apart);
            sawWorld = true;
        } else if (head == "carried") {
            carriedFields(w._carried, r);
            carriedExtras(w._carried, r);
            const Carried &c = w._carried;
            const int weapons = int(_project->weapons.size());
            r.good = r.good && c.lives >= 0 && c.lives <= 99 && c.ammo >= 0 && c.ammo <= 99 && c.drops >= 0 &&
                     c.goals >= 0 && c.abilities >= 0 && c.abilities <= kAllAbilities && c.healthUps >= 0 &&
                     c.healthUps <= 99 && c.weapons >= 0 && c.weapons < (1 << weapons);
            for (const int ammo : c.weaponAmmo)
                r.good = r.good && ammo >= 0 && ammo <= 99;
            for (const int held : c.weapon)
                r.good = r.good && held >= -1 && held < weapons;
            for (const int count : c.items)
                r.good = r.good && count >= 0 && count <= 99;
            for (const int chosen : c.item)
                r.good = r.good && chosen >= -1 && chosen < int(_project->items.size());
        } else if (head == "keys") {
            if (rest.size() != w._keys.size())
                return false;
            for (size_t i = 0; i < rest.size(); ++i) {
                int64_t n = 0;
                if (!parseInt(rest[i], n, 0, kMaxObjects))
                    return false;
                w._keys[i] = int(n);
            }
        } else if (head == "taken") {
            for (const std::string &tile : rest) {
                const size_t comma = tile.find(',');
                int x = 0;
                int y = 0;
                if (comma == std::string::npos || !parseNumber(tile.substr(0, comma), x, 0, kMaxLevelSize - 1) ||
                    !parseNumber(tile.substr(comma + 1), y, 0, kMaxLevelSize - 1))
                    return false;
                w._taken.insert(_file + "#" + tile);
            }
        } else if (head == "random") {
            std::string numbers;
            for (const std::string &word : rest)
                numbers += word + " ";
            std::istringstream in(numbers);
            in >> w._random;
            if (in.fail())
                return false;
        } else if (head == "player" || (head == "player2" && _count == 2)) {
            Player &p = w._players[head == "player" ? 0 : 1];
            playerFields(p, r);
            playerExtras(p, r);
            r("out", p.out);
            r.good = r.good && p.health >= 0 && p.health <= 99 && p.knock >= 0 && p.boost >= 0 && p.boost <= kBoosts &&
                     p.boostTicks >= 0 && p.kick >= 0 && p.holdAt >= 0 && p.holdAt <= 32 * kTileUnits;
        } else if (head == "controls" || (head == "controls2" && _count == 2)) {
            controlFields(w._was[head == "controls" ? 0 : 1], r);
            controlExtras(w._was[head == "controls" ? 0 : 1], r);
        } else if (head == "player2" || head == "controls2") {
            return false;
        } else if (head == "tile") {
            int v[4] = {};
            if (rest.size() != 4 || !parseNumber(rest[0], v[0], 0, kPlanes - 1) ||
                !parseNumber(rest[1], v[1], 0, _level.width - 1) || !parseNumber(rest[2], v[2], 0, _level.height - 1) ||
                !parseNumber(rest[3], v[3], 0, _tiles->count() - 1))
                return false;
            w._level.setTile(Plane(v[0]), v[1], v[2], uint16_t(v[3]));
        } else if (head == "actors") {
            int count = 0;
            if (rest.size() != 1 || !parseNumber(rest[0], count, int(_start->actors.size()), 2 * kMaxObjects))
                return false;
            w._actors.resize(size_t(count));
            sawActors = true;
        } else if (head == "actor") {
            int index = 0;
            if (!sawActors || rest.size() != 1 || !parseNumber(rest[0], index, 0, int(w._actors.size()) - 1))
                return false;
            actorFields(w._actors[size_t(index)], r);
        }
        // A line of a kind this version doesn't know is left for a later one.
        if (!r.good)
            return false;
    }
    if (!sawWorld)
        return false;
    // What a damaged file could make harmful: what's indexed by, or loops over, a thing's fields.
    for (size_t i = 0; i < w._actors.size(); ++i) {
        const Actor &a = w._actors[i];
        if (i < _start->actors.size()) {
            const Actor &was = _start->actors[i];
            if (a.type != was.type || a.object != was.object || a.areaW != was.areaW || a.areaH != was.areaH)
                return false;
            if ((a.type == ActorType::kDoor || a.type == ActorType::kHolder) &&
                (a.kind < -1 || a.kind >= kKeyColors || a.value < 0 || a.value > int(_project->items.size()) + 1))
                return false;
            if (a.type == ActorType::kEnemy && a.kind != was.kind)
                return false;
            // A box's pickup is the actor after it, as it was placed.
            if (a.type == ActorType::kBox && a.dx != was.dx)
                return false;
        } else if (a.object != -1 || !(madeInPlay(a.type) || (isEnemyType(a.type) && a.type != ActorType::kShooter)) ||
                   a.areaW != 0 || a.areaH != 0 || (!a.saved.empty() && a.type != ActorType::kShot) ||
                   (a.type == ActorType::kShot && (a.kind < -1 || a.kind >= int(_project->weapons.size()))) ||
                   (a.type == ActorType::kPiece &&
                    (a.kind < 0 || a.kind > 3 || a.value < 0 || a.value >= _tiles->count())) ||
                   (a.type == ActorType::kBomb && (a.kind < 0 || size_t(a.kind) >= _project->items.size())) ||
                   (a.type == ActorType::kBlast && (a.value < 0 || a.value > 8 * kTileUnits)) ||
                   (a.type == ActorType::kEnemy &&
                    (a.kind < 0 || size_t(a.kind) >= _project->enemies.size() || a.state == kAttached))) {
            // Made in play: shots and the like, a game's enemy a pattern summoned, and those a spawner brought.
            return false;
        }
        // A piercing shot's are the enemies it has hit, which are among the actors.
        if (a.type == ActorType::kShot
                ? a.saved.size() > w._actors.size() ||
                      std::any_of(a.saved.begin(), a.saved.end(), [&](uint16_t at) { return at >= w._actors.size(); })
                : a.saved.size() > size_t(kPlanes) * size_t(a.areaW) * size_t(a.areaH))
            return false;
    }
    const int count = int(w._actors.size());
    for (int i = 0; i < _count; ++i) {
        const Player &p = w._players[size_t(i)];
        if (p.platform < -1 || p.platform >= count || p.dropped < -1 || p.dropped >= count || p.teleporter < -1 ||
            p.teleporter >= count || (p.state == PlayerState::kMap) != isMap() ||
            (p.state == PlayerState::kWarp && isMap()))
            return false;
        // On a rope, the one held is a rope.
        if (p.hold < -1 || p.hold >= count ||
            (p.state == PlayerState::kRope && (p.hold < 0 || w._actors[size_t(p.hold)].type != ActorType::kRope)))
            return false;
    }
    if (w._exitObject < -1 || w._exitObject >= int(_level.objects.size()) || w._itemsTaken < 0 || w._secretsFound < 0 ||
        w._lost < 0 || w._apart < 0)
        return false;
    w.placeBlocks();
    // Saved before the game had health, a player in play has it whole.
    for (int i = 0; i < _count && !isMap(); ++i)
        if (Player &p = w._players[size_t(i)]; p.health == 0 && p.state != PlayerState::kDead && !p.out)
            p.health = w.fullHealth();
    *this = std::move(w);
    return true;
}

} // namespace reluva::platformer
