// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Each side's named selection sets, from STNW.exe's level setups (read
// with `reluva-tool exe-dump`): the names in the level's order.

#include "engines/newworlds/game/selection_sets.h"

#include <cctype>

namespace reluva::newworlds {

namespace {

struct SideSets {
    const char *mission;
    int slot;
    std::vector<std::string> names;
};

const std::vector<SideSets> kSets = {
    {"C1",
     0,
     {"~Tabula Rasa", "Colony Hub", "Storage Facility", "Accommodation Block", "Vehicle Yard", "Ground Scout"}},
    {"C1", 2, {"Romulan Hub", "Rom_artillery", "Rom_artillery_b", "~Rom BOP", "~Rom Shuttle"}},
    {"C1", 3, {"Taubat Temple"}},
    {"C10", 1, {"Colony_Hub", "Mine1", "Mine2", "Mine3"}},
    {"C10", 2, {"Rom_Buildings", "~Rom_BOP"}},
    {"C10", 3, {"Tau_Buildings"}},
    {"C11", 1, {"Fed_Pod", "Kli_Pod"}},
    {"C11", 2, {"Colony Hub", "Material Storage"}},
    {"C11", 3, {"Tau_Temple", "Tau_Buildings"}},
    {"C11", 4, {"Hbr_Buildings"}},
    {"C4", 0, {"Colony Hub", "Material Storage"}},
    {"C5", 0, {"Colony Hub", "Material Storage", "Resource Proc", "Con Yard", "Scout"}},
    {"C6", 0, {"Colony Hub", "Material Storage", "Resource Proc", "Con Yard"}},
    {"C8", 1, {"Kli Colony Hub", "Kli Material Storage", "Perimeter security"}},
    {"C9", 0, {"Colony Hub", "Mine1", "Mine2", "Mine3"}},
    {"C9", 2, {"Rom_Colony_Hub"}},
    {"CD1",
     0,
     {"Colony Hub", "Material Storage", "Fast Scouts", "Power Station", "Vehicle Yard", "Phaser Vehicle",
      "Phaser Group", "Photon Artillery", "~Tabula Rasa"}},
    {"CD1", 1, {"Enemy Vehicle", "~Kli BOP", "~Kli_science"}},
    {"CD2",
     0,
     {"~Tabula Rasa", "~Landing Pad", "Target Mine", "Klingon Colony Scout", "Colony Hub", "Material Storage",
      "Ground Scouts", "Mining Facilities", "Defence Facilities", "Task Force"}},
    {"CD2", 1, {"Klingon_hub"}},
    {"CD2", 5, {"Metar"}},
    {"D1", 0, {"Fed_Colony_Hub"}},
    {"D1", 1, {"Kli_Colony_Hub"}},
    {"F1",
     0,
     {"Colony Hub", "Material Storage", "Capture Team", "Defense Team", "Science Vehicle", "~Brief Shuttle",
      "~Geology Scout", "~Tabula Rasa", "~Karazin System"}},
    {"F1", 3, {"~Taubat_Mine", "~Taubat_Colony", "~Taubat_Colony_1", "~Taubat_Colony_2", "~Taubat_Colony_Patrol"}},
    {"F1", 5, {"~Taubat_Temple"}},
    {"F12", 5, {"Metar_Hub"}},
    {"F14", 0, {"~Tabula Rasa", "~Tybalt Major", "Colony Hub", "The Preachers", "~CFD"}},
    {"F2",
     0,
     {"Colony Hub", "Material Storage", "Science Vehicle", "Defense Force", "~Tabula Rasa", "~Jeddart System",
      "~Brief Shuttle", "Geology Scout"}},
    {"F2", 5, {"Crashed Starship", "Orion Pirate"}},
    {"F3",
     0,
     {"Colony Hub", "Material Storage", "Mining Station", "Phaser Group", "Ground Scout", "Brief Shuttle",
      "Fortress Scout", "~Tabula Rasa", "~Fico System"}},
    {"F3", 1, {"Kli_Buildings", "Vehicles"}},
    {"F3", 2, {"Romulan Hub", "Buildings", "Vehicles"}},
    {"F3", 3, {"Taubat Mine", "Taubat Scout", "Taubat Colony"}},
    {"F8", 0, {"Colony Hub", "Bunker", "Nova Squadron", "~Escort_Tractor", "~Tabula Rasa", "~Durac System"}},
    {"J1",
     0,
     {"~Tabula Rasa", "~Mazikaan", "Colony Hub", "The Preachers", "~Colony_Hub", "~Colony_Building", "~Brief_Shuttle",
      "~Area_Scout"}},
    {"J1",
     1,
     {"~Kln Colony Hub", "~Kln Brief Shuttle", "~Kln Brief Scout", "~Kln Brief Tanks", "Colony Hub",
      "Perimeter security", "Marauders"}},
    {"J1", 2, {"~Rom Brief Shuttle", "~Rom Colony Hub", "Colony Hub", "Surveillance Squad", "Imperial Raiders"}},
    {"J1", 3, {"Dummy", "Vehicles", "Taubat Colony", "Taubat Patrol"}},
    {"J2",
     0,
     {"Colony Hub", "Material Storage", "Material Processing", "Mines", "Science Vehicle", "APC", "~Colony Hub",
      "~Brief Shuttle", "~Tabula Rasa", "~Jotunheim System"}},
    {"J2", 1, {"Colony Hub", "Material Storage", "APC", "Science Vehicle", "~Kli Colony Hub", "~Kli Brief Shuttle"}},
    {"J2",
     2,
     {"Colony Hub", "Material Storage", "APC", "Science Vehicle", "~Rom Colony Hub", "~Rom Brief Shuttle",
      "~Rom_Sci_Blck", "~Rom BOP"}},
    {"J2", 3, {"Taubat_Hangar", "Vehicles"}},
    {"J2", 4, {"Hbr_Fort", "Buildings", "Vehicles"}},
    {"J3",
     0,
     {"Fed Colony Hub", "Material Storage", "Science Vehicle", "Phaser Group", "~Tabula Rasa", "~AP173 System",
      "~Fed Colony Hub"}},
    {"J3", 1, {"Kli Colony Hub", "Material Storage", "Defence Group", "Science Vehicle", "~Kli BOP"}},
    {"J3", 2, {"Rom Colony Hub", "Material Storage", "Defence Group", "Science Vehicle", "APC"}},
    {"J3",
     3,
     {"Buildings", "Vehicles", "Taubat_House", "Raid_Building_One", "Raid_Building_Two", "Raid_Building_Three",
      "Raid_Building_Four", "Raid_Building_Five", "Raid_Building_Six", "Raid_Building_Seven", "Raid_Building_Eight",
      "Taubat_Tank", "Taubat_Artillery"}},
    {"J3", 5, {"Metar_Scan_Building", "Metar_Portal_One", "Metar_Portal_Two"}},
    {"J4",
     0,
     {"~Tabula Rasa", "~Alfadir System", "~Fed_Colony_Hub", "Colony Hub", "Patrol", "Science Block", "Wrecked Colony",
      "Fed Refugee Group"}},
    {"J4",
     1,
     {"Colony Hub", "~Kli_Colony_Hub", "Mining Station", "Attack Group 1", "Attack Group 2", "Attack Group 3",
      "Capture Group", "Defence Group", "Ground Scout", "Captured Colony", "Science Block", "Security Center"}},
    {"J4",
     2,
     {"~Rom_Colony_Hub", "Colony Hub", "Romulan Patrol", "Wrecked Colony", "Rom Refugee Group", "~Rom APC",
      "~Rom Brief Shuttle"}},
    {"J4", 3, {"Buildings", "Vehicles", "Taubat Temple", "Taubat Colony"}},
    {"J4",
     5,
     {"Buildings", "Vehicles", "Metar Colony Core", "~Metar Portal", "~Metar Portal 2", "Metar Patrol", "~Fed Sci Blk",
      "~Kli Sci Blk", "~Kli Sec Cen", "~Kli Con Yard", "~Kli Acm Blk", "~Met Tau Leader", "~Met Tau Patrol"}},
    {"J6",
     0,
     {"~Tabula Rasa", "~Pellion Blue", "~Anomaly_Dev", "~Fed Colony Hub", "~Fed Shield Gen", "Colony Hub",
      "The Preachers"}},
    {"J6", 1, {"~Tabula Rasa", "~Kli Colony Hub", "~Kli Shield Gen", "Colony Hub", "Marauders"}},
    {"J6",
     2,
     {"~Tabula Rasa", "~Rom Colony Hub", "~Rom Shield Gen", "Colony Hub", "Imperial Raiders", "Surveillance Squad"}},
    {"J6", 5, {"~Metar_Colony_Hub", "~Metar_Ras"}},
    {"J7", 0, {"~Tabula Rasa", "~Lupercal", "Colony Hub", "~Fed Storage", "The Pilgrims", "DIE"}},
    {"J7", 1, {"~Tabula Rasa", "Colony Hub", "~Kli Storage", "The Maniacs"}},
    {"J7", 2, {"~Tabula Rasa", "Colony Hub", "~Rom Storage", "The 3rd Cohort"}},
    {"J7", 4, {"Fed Hubrin", "Kli Hubrin", "Rom Hubrin"}},
    {"J7", 5, {"Met_Core", "Met_JII"}},
    {"J8",
     0,
     {"~Tabula Rasa", "~Cadimus II", "~Anomaly_device", "Colony Hub", "Material Storage", "Fed Vehicle Yard", "APC",
      "Science Vehicle", "Defence Group"}},
    {"J8", 1, {"Kli Colony Hub", "Material Storage", "Defence Group", "Science Vehicle", "Kli Vehicle Yard", "APC"}},
    {"J8", 2, {"Colony Hub", "Material Storage", "Defence Group", "Science Vehicle", "Rom Vehicle Yard", "APC"}},
    {"J8", 5, {"Colony Hub", "Met_Nak", "~Met Starship"}},
    {"J9",
     0,
     {"~Tabula Rasa", "~Cadimus II", "Colony Hub", "Material Storage", "APC", "Science Vehicle", "Defence Group"}},
    {"J9", 1, {"Kli Colony Hub", "Material Storage", "Defence Group", "Science Vehicle", "APC"}},
    {"J9", 2, {"Colony Hub", "Material Storage", "Defence Group", "Science Vehicle", "APC"}},
    {"J9",
     5,
     {"~Metar SAD", "Metar_Starship_One", "Metar_Starship_Two", "Metar_Starship_Three", "Anomaly_Device",
      "Metar_Portal"}},
    {"K1",
     1,
     {"Colony Hub", "Material Storage", "Defence group", "Science vehicle", "APC", "Brief Shuttle",
      "Briefing Disruptor Tanks", "Fortress Scout", "~Tabula Rasa", "~Taal System"}},
    {"K1", 3, {"Buildings", "Vehicles", "Taubat Hangar", "Taubat Temple"}},
    {"K1", 4, {"~Hubrin_Fortress"}},
    {"K14", 1, {"~Tabula Rasa", "~Fthorca System", "Colony Hub", "~CFD", "The Maulers"}},
    {"K14", 5, {"Metar_Hub", "Metar_Dea"}},
    {"K2",
     1,
     {"~Tabula Rasa", "~Ixion System", "Colony Hub", "Material Storage", "Mining Station", "Defence group",
      "~Defensive Weapon"}},
    {"K2", 3, {"Taubat Hangar", "Allied Taubat", "~Allied APC", "~Allied Temple"}},
    {"K2",
     4,
     {"Romulan Tanks", "Buildings", "Vehicles", "~Enemy Taubat Force", "Enemy Taubat Colony", "Enemy Taubat Temple",
      "Enemy Taubat Hangar One", "Enemy Taubat Hangar Two"}},
    {"K7",
     1,
     {"~Escape_Pod_1", "~Escape_Pod_2", "Mining Station", "Vehicle Yard", "Material Storage", "Search party",
      "Defence force", "~Kli Brief Shuttle", "~Tabula Rasa", "~Bursai System"}},
    {"K7", 5, {"~Hostage_Hangar", "Buildings", "Vehicles"}},
    {"K8",
     1,
     {"~Tabula Rasa", "~Tancred System", "~Kli BOP", "Colony Hub", "Material Storage", "Vehicle Yard",
      "Construction Yard", "Defence group", "Scout"}},
    {"MarkL1",
     3,
     {"~Taubat_Mine", "~Taubat_Colony", "~Taubat_Colony_1", "~Taubat_Colony_2", "~Taubat_Temple",
      "~Taubat_Colony_Patrol"}},
    {"R1",
     2,
     {"~Tabula Rasa", "~Sakuntula", "Colony Hub", "Material Storage", "Mining Station", "Defense force",
      "Brief Shuttle", "ScienceBlck"}},
    {"R1", 3, {"Buildings", "Vehicles", "Taubat Temple", "Portal"}},
    {"R1", 4, {"Buildings", "Vehicles", "Rival Colony Hub"}},
    {"R14", 2, {"~Tabula Rasa", "~Bezouk 2", "Colony Hub", "~CFD", "Imperial Raiders"}},
    {"R2",
     2,
     {"~Tabula Rasa", "~Taphet", "Colony Hub", "Material Storage", "Mining Station", "Defense force", "Science party",
      "~Brief Shuttle", "Resource Scout", "~Rom BOP"}},
    {"R2", 3, {"Orion tank", "Taubat Temple", "Taubat Hangar One", "Taubat Hangar Two"}},
    {"R8",
     2,
     {"~Tabula Rasa", "~Hrimfraxi", "Primary colony hub", "Primary colony building", "Secondary colony hub",
      "Cloaked tanks", "Photon artillery", "~Supply vehicle 1", "~Supply vehicle 2", "~Supply vehicle 3"}},
    {"R8", 5, {"~Metar leader", "~Metar colony core"}},
    {"R9", 0, {"~Fed Colony Hub", "~Fed Science Block", "Fed Colony Hub"}},
    {"R9", 1, {"~Kln Colony Hub", "~Kln Building", "Bird of Prey"}},
    {"R9", 2, {"~Tabula Rasa", "~Tarikon 8", "Colony Hub", "Cloaked Tanks"}},
};

} // namespace

const std::vector<std::string> *selectionSets(std::string_view mission, int slot) {
    for (const SideSets &s : kSets)
        if (mission == s.mission && s.slot == slot)
            return &s.names;
    return nullptr;
}

std::string selectionSetLabel(std::string_view name) {
    std::string out;
    bool gap = false;
    for (const char c : name) {
        if (c == '~' && out.empty())
            continue;
        if (std::isalnum(static_cast<unsigned char>(c))) {
            if (gap && !out.empty())
                out += '-';
            gap = false;
            out += char(std::tolower(static_cast<unsigned char>(c)));
        } else {
            gap = true;
        }
    }
    return out;
}

} // namespace reluva::newworlds
