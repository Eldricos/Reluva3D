// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// lexicon.dic in stbof.res (docs/engines/botf/formats/lexicon.md): the words and
// phrases the interface shows (option values, race and star names, labels),
// by number. Which number is which comes from the screens; see lexicon.md.

namespace reluva::botf {

/** lexicon.dic's entries, by number. */
class Lexicon {
public:
    /** Reads lexicon.dic, replacing the entries; fails if the table or an entry is past the end. */
    Error load(const std::vector<uint8_t> &data);
    /** How many entries there are. */
    size_t size() const { return _entries.size(); }
    /** The entry as UTF-8, or empty past the end. */
    const std::string &operator[](size_t i) const;

private:
    std::vector<std::string> _entries;
};

/**
 * Entries the screens use, numbered as in the English lexicon.dic. Found by
 * the modding community by changing an entry and seeing which screen
 * changed (Ultimate Editor, ue/edit/res/stbof/files/dic/idx/LexDataIdx.java).
 */
namespace lex {
constexpr int kAdvanced = 4;
constexpr int kAutomatic = 52;
constexpr int kBeginning = 88;
constexpr int kDeveloped = 234;
constexpr int kDomination = 248;
constexpr int kEarly = 252;
constexpr int kEasy = 256;
constexpr int kElliptical = 264;
constexpr int kExpanded = 312;
constexpr int kFew = 358;
constexpr int kHard = 433;
constexpr int kImpossible = 482;
constexpr int kIrregular = 555;
constexpr int kLarge = 596;
constexpr int kManual = 621;
constexpr int kMany = 622;
constexpr int kMedium = 627;
constexpr int kNone = 872;
constexpr int kNormal = 873;
constexpr int kOff = 880;
constexpr int kOn = 882;
constexpr int kRing = 1056;
constexpr int kSimple = 1150;
constexpr int kSmall = 1158;
constexpr int kSome = 1161;
constexpr int kSpiral = 1172;
constexpr int kTeamPlay = 1253;
constexpr int kVendetta = 1407;
// The options screen's words, found by their text in the English
// lexicon.dic; which text box shows each is inferred
// (docs/engines/botf/systems/screens.md, Options).
constexpr int kMusic = 797;
constexpr int kNo = 828;
constexpr int kSoundEffects = 1113; // "SFX"
constexpr int kStrategicTimer = 1182;
constexpr int kTacticalTimer = 1247;
constexpr int kVideo = 1411;
constexpr int kVoice = 1413;
constexpr int kVolumeControl = 1416;
constexpr int kYes = 1453;
// A new save's description: "Ferengi 0 Medium Ring Galaxy". Found by their
// text; where two entries have it, which one the game uses isn't known.
constexpr int kCardassians = 125;
constexpr int kFederation = 320;
constexpr int kFerengi = 324;
constexpr int kGalaxy = 406;
constexpr int kKlingons = 563;
constexpr int kRomulans = 1061;
// The galaxy screen's words, found by their text.
constexpr int kAvoid = 652;
constexpr int kCreditsPerTurn = 194;
constexpr int kDilithium = 239;
constexpr int kEngage = 658;
constexpr int kEta = 293;
constexpr int kOperational = 58;
constexpr int kOutpost = 894;
constexpr int kTurns = 1372;
constexpr int kEvent = 297;
constexpr int kEvents = 310;
constexpr int kNoEvents = 833;
constexpr int kTotalCredits = 1361;
constexpr int kTurn = 1370;
// A selected task force's strip.
constexpr int kGalRange = 404;
constexpr int kGalSpeed = 405;
constexpr int kScannerRange = 1097;
constexpr int kLong = 611;
constexpr int kShort = 1147;
// The selected sector's strip under the map; a stellar object's description
// is the entry after its name's.
constexpr int kBlackHole = 94;
// The empires' adjectives, for a sector one claims: "Romulan Sector d1".
constexpr int kCardassian = 122;
constexpr int kFederationAdjective = 319;
constexpr int kFerengiAdjective = 323;
constexpr int kKlingon = 560;
constexpr int kRomulan = 1058;
constexpr int kContestedSector = 187; // "Contested Sector %s"
constexpr int kScanStrength = 1096;   // "Scan Strength %d"
constexpr int kSector = 1107;         // "Sector %s"
constexpr int kUnclaimedSector = 1382;
constexpr int kUnexploredSector = 1385;
constexpr int kDescription = 228;
constexpr int kGrowthRate = 425;
constexpr int kHumans = 445;
constexpr int kMaxPop = 626;
constexpr int kNeutronStar = 810;
constexpr int kOrbitals = 891;
constexpr int kPopulation = 919;
constexpr int kRadioPulsar = 968;
constexpr int kSystem = 1214;
constexpr int kTerraform = 1256;
constexpr int kUninhabited = 1388;
constexpr int kWormHole = 1447;
constexpr int kXRayPulsar = 1450;
// The system screen's words, found by their text.
constexpr int kBuildQueue = 112;
constexpr int kCredits = 193;
constexpr int kEmpty = 276;
constexpr int kEnergy = 279;
constexpr int kFood = 365;
constexpr int kGeneratedCredits = 412;
constexpr int kIndustry = 528;
constexpr int kIntelligence = 548;
constexpr int kLaborPool = 595;
constexpr int kMorale = 668;
constexpr int kNoStructures = 853; // "No %s structures"
constexpr int kOutput = 897;
constexpr int kProductionSummary = 928;
constexpr int kResearch = 996;
constexpr int kSystemInfo = 1215;
constexpr int kTradeGoods = 1364;
// Its Energy and Structures tabs'.
constexpr int kCurrentStructures = 209;
constexpr int kDefense = 218;
constexpr int kEnergyManagement = 283;
constexpr int kSpecial = 1170;
// Its Build List and Shipbuilding tabs'.
constexpr int kBuildList = 110;
constexpr int kHitPointsShields = 435;
constexpr int kIndustryBuildCost = 529;
constexpr int kMaintenanceCost = 615;
constexpr int kNoBeamWeapons = 87;
constexpr int kNoTorpedoes = 953;
constexpr int kPopulationMaintenanceCost = 921;
constexpr int kShipClass = 1122; // "%s1 Class %2": "Edward Class Colony Ship"
constexpr int kShipList = 1125;
constexpr int kShips = 1139;
constexpr int kStructures = 1185;
constexpr int kTotalIncrease = 1362;
constexpr int kUnitIncrease = 1391;
constexpr int kUpgradeTo = 1400;    // "Upgrade to %s"
constexpr int kUpgradeCount = 1402; // "Upgrade %d1 %2 to %3"
// What each role of ship is for, from the colony ship's on Sol's
// screenshot; the others by their wording (guessed).
constexpr int kForAssault = 42;
constexpr int kForColonizing = 165;
constexpr int kForCommand = 172;
constexpr int kForRaiding = 971;
constexpr int kForExploring = 1102;
constexpr int kForInvading = 1367;
constexpr int kForEscorting = 1436;
// The morale levels, from worst to best; the lexicon has them in
// alphabetical order.
constexpr int kRebellious = 768;
constexpr int kDefiant = 763;
constexpr int kDisgruntled = 764;
constexpr int kApathetic = 761;
constexpr int kContent = 762;
constexpr int kPleased = 767;
constexpr int kLoyal = 766;
constexpr int kFanatic = 765;
} // namespace lex

} // namespace reluva::botf
