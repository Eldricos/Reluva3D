// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/formats/scripts.h"

#include "common/bytes.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <set>

namespace reluva::stacademy {

namespace {

constexpr size_t kStartCode = 42; // the same in every script: it calls the procedures that start it
constexpr size_t kProcedureSize = 24;
constexpr uint32_t kNone = 0xffffffff; // an empty table's length, and what ends one that isn't

struct OpName {
    uint16_t code;
    const char *name;
};

// In order of code. Up to 0x804b by the published descriptions of the same
// language in Interplay's Fallout, which the handlers here agree with; from
// there by the names the program's messages give them.
constexpr OpName kOpNames[] = {
    {0x8002, "critical_start"},
    {0x8003, "critical_done"},
    {0x8004, "jmp"},
    {0x8005, "call"},
    {0x8006, "call_at"},
    {0x8007, "call_condition"},
    {0x8009, "exec"},
    {0x800a, "spawn"},
    {0x800b, "fork"},
    {0x800c, "a_to_d"},
    {0x800d, "d_to_a"},
    {0x800e, "exit"},
    {0x800f, "detach"},
    {0x8011, "stop"},
    {0x8012, "fetch_global"},
    {0x8013, "store_global"},
    {0x8014, "fetch_external"},
    {0x8015, "store_external"},
    {0x8016, "export_variable"},
    {0x8017, "export_procedure"},
    {0x8019, "swap_a"},
    {0x801a, "pop"},
    {0x801b, "dup"},
    {0x801c, "pop_return"},
    {0x8027, "check_arg_count"},
    {0x8028, "lookup_string_proc"},
    {0x8029, "pop_base"},
    {0x802a, "pop_to_base"},
    {0x802b, "push_base"},
    {0x802c, "set_global"},
    {0x802f, "if"},
    {0x8030, "while"},
    {0x8031, "store"},
    {0x8032, "fetch"},
    {0x8033, "equal"},
    {0x8034, "not_equal"},
    {0x8035, "less_equal"},
    {0x8036, "greater_equal"},
    {0x8037, "less"},
    {0x8038, "greater"},
    {0x8039, "add"},
    {0x803a, "sub"},
    {0x803b, "mul"},
    {0x803c, "div"},
    {0x803e, "and"},
    {0x803f, "or"},
    {0x8040, "bit_and"},
    {0x8041, "bit_or"},
    {0x8045, "not"},
    {0x8046, "negate"},
    {0x8047, "wait"},
    {0x8048, "cancel"},
    {0x8049, "cancel_all"},
    {0x804a, "start_critical"},
    {0x804b, "end_critical"},
    {0x8061, "sayMsgTimeout"},
    {0x8064, "select"},
    {0x8068, "fillwin"},
    {0x806a, "fillwin3x3"},
    {0x806b, "display"},
    {0x806d, "displayraw"},
    {0x806e, "loadpalettetable"},
    {0x806f, "fadein"},
    {0x8072, "selectfilelist"},
    {0x8073, "format"},
    {0x8075, "setfont"},
    {0x807f, "addregion"},
    {0x8081, "addregionproc"},
    {0x8083, "deleteregion"},
    {0x8086, "addbutton"},
    {0x8089, "addbuttongfx"},
    {0x808a, "addbuttonproc"},
    {0x808f, "mouseshape"},
    {0x8096, "addkey"},
    {0x8097, "deletekey"},
    {0x8098, "soundplay"},
    {0x809d, "sounddelete"},
    {0x80a0, "tokenize"},
    {0x80a1, "createlib"},
    {0x80a2, "deletelib"},
    {0x80a6, "loadship"},
    {0x80a7, "shipaction"},
    {0x80a8, "loadobject"},
    {0x80a9, "moveobject"},
    {0x80aa, "deleteobject"},
    {0x80ab, "objectrange"},
    {0x80ac, "shipname"},
    {0x80ad, "shipsetplayer"},
    {0x80c1, "incrementScore"},
    {0x80c3, "setscore"},
    {0x80c6, "getshipstat"},
    {0x80c8, "getshipspeed"},
    {0x80c9, "setusehandler"},
    {0x80ca, "setactivatehandler"},
    {0x80cd, "shipdeathhandler"},
    {0x80ce, "shipdamagehandler"},
    {0x80cf, "findobj"},
    {0x80d0, "warp"},
    {0x80d3, "shipsetrelv"},
    {0x80d4, "shipsetabsv"},
    {0x80d5, "shipsetaim"},
    {0x80d6, "shipsetcourse"},
    {0x80d7, "addhail"},
    {0x80d8, "removehail"},
    {0x80d9, "InRangeOf"},
    {0x80da, "IterateOver"},
    {0x80db, "validShipHandle"},
    {0x80dc, "mmSayMessage"},
    {0x80df, "mmsayOptScored"},
    {0x80e0, "shipGetName"},
    {0x80e1, "getShipRate"},
    {0x80e2, "setShipRate"},
    {0x80e3, "blowShipUp"},
    {0x80e4, "debug"},
    {0x80e5, "moveToOffset"},
    {0x80e6, "moveBetween"},
    {0x80ef, "addstarfleethail"},
    {0x80ed, "isTractoring"},
    {0x80ee, "isTractored"},
    {0x80f1, "netDisconnectHandler"},
    {0x80f4, "netEnumShips"},
    {0x80f5, "netaddship"},
    {0x80f8, "iogetfilelistship"},
    {0x80fa, "iogetint"},
    {0x80fb, "shipdisablehandler"},
    {0x80fc, "srand"},
    {0x80fd, "random"},
    {0x80fe, "history"},
    {0x8100, "setshipspeed"},
    {0x8103, "filewrite"},
    {0x8104, "getWarpTargetName"},
    {0x8106, "setWarpName"},
    {0x8109, "getPrimaryName"},
    {0x810a, "getSecondaryName"},
    {0x810b, "SetExitMissionCallback"},
    {0x810d, "getObjRadius"},
    {0x810e, "moveto"},
    {0x8113, "setstatusbar"},
    {0x8114, "updatestatusbar"},
    {0x8115, "deletestatusbar"},
    {0x8116, "modifyResource"},
    {0x8117, "shipresourcefail"},
    {0x8118, "getShipResEff"},
    {0x8119, "getShipSysDamage"},
    {0x811a, "shipGetAlertStatus"},
    {0x811b, "shipSetAlertStatus"},
    {0x811c, "shipSetIdentified"},
    {0x811d, "shipalerthandler"},
    {0x811e, "shipsetfriendly"},
    {0x811f, "getWarpTargetPlanet"},
    {0x8120, "shipaddobjective"},
    {0x8121, "shipdeleteobjective"},
    {0x8122, "setobjectivestate"},
    {0x8123, "setobjectivevisible"},
    {0x8124, "shipdeleteobjectives"},
    {0x8125, "shipsethidden"},
    {0x8126, "shipsetscan"},
    {0x8127, "fadefromcolor"},
    {0x8128, "fadetocolor"},
    {0x8129, "shipgetwarpname"},
    {0x812c, "getplanet"},
    {0x812d, "setwarpsuccess"},
    {0x812e, "setWarpPositionOffset"},
    {0x8131, "mainmenu"},
    {0x8132, "pausegame"},
    {0x8134, "shipGetWarpPos"},
    {0x8135, "getPos"},
    {0x8136, "shipGetRelativePos"},
    {0x8137, "shipDisableResource"},
    {0x8138, "shipEnableResource"},
    {0x8139, "setwarpcomplete"},
    {0x813a, "getSystemName"},
    {0x813b, "registerNetJoinCallback"},
    {0x813d, "shipgetresefeff"},
    {0x813e, "shipsetunscannable"},
    {0x813f, "prewarp"},
    {0x8143, "objsettarget"},
    {0x8144, "shipsetdeathmsg"},
    {0x8145, "shipsetdisabledmsg"},
    {0x8146, "shipgetsubtargetstr"},
    {0x8147, "saveexports"},
    {0x8148, "loadexports"},
    {0x814a, "doediexports"},
    {0x814b, "netTossInfoHandler"},
    {0x814c, "netTossInfo"},
    {0x814d, "readlnfile"},
    {0x814e, "shipsettarget"},
    {0x814f, "atoi"},
    {0x8150, "shipgettarget"},
    {0x8152, "netRegisterBall"},
    {0x8154, "docaptainslog"},
    {0x8155, "shipsetnumphotons"},
    {0x8156, "shipgetnumphotons"},
    {0x8157, "shipcheckresource"},
    {0x8158, "billboardInsert"},
    {0x8159, "billboardUpdate"},
    {0x815a, "billboardColor"},
    {0x815b, "billboardDelete"},
    {0x815c, "musicsetsong"},
    {0x815d, "musictransong"},
    {0x815e, "netMasterName"},
    {0x815f, "netMasterHandler"},
};

bool hasValue(uint16_t code) {
    return code == ScriptOp::kInteger || code == ScriptOp::kFloat || code == ScriptOp::kString ||
           code == ScriptOp::kBuiltString;
}

// The four on variables and procedures of other scripts, whose string is one of the names.
bool takesName(uint16_t code) {
    return code >= 0x8014 && code <= 0x8017;
}

// A table of texts, each found by its place from the table's start.
bool readTable(const uint8_t *data, size_t size, size_t &at, std::map<uint32_t, std::string> &out) {
    if (size - at < 4)
        return false;
    const size_t start = at;
    const uint32_t length = readBE32(data + at);
    at += 4;
    if (length == kNone)
        return true;
    if (length > size - at || size - at - length < 4)
        return false;
    const size_t end = at + length;
    while (at + 2 <= end) {
        const size_t textSize = readBE16(data + at);
        at += 2;
        if (textSize > end - at)
            return false;
        const std::string text(reinterpret_cast<const char *>(data) + at, textSize);
        out[uint32_t(at - start)] = text.substr(0, text.find('\0'));
        at += textSize;
    }
    at = end + 4;
    return readBE32(data + end) == kNone;
}

std::string quoted(const std::string &text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '\n')
            out += "\\n";
        else if (c == '"' || c == '\\')
            out += {'\\', c};
        else
            out += c;
    }
    return out + '"';
}

} // namespace

bool isScript(const uint8_t *data, size_t size) {
    return size >= kStartCode + 4 && readBE16(data) == 0x8002;
}

Error readScript(const uint8_t *data, size_t size, Script &out) {
    out = {};
    if (!isScript(data, size))
        return Error::fail("not a script");
    const Error cutShort = Error::fail("a script cut short");
    const uint32_t count = readBE32(data + kStartCode);
    size_t at = kStartCode + 4;
    if (count > (size - at) / kProcedureSize)
        return cutShort;
    const uint8_t *procedures = data + at;
    at += size_t(count) * kProcedureSize;
    if (!readTable(data, size, at, out.names) || !readTable(data, size, at, out.strings))
        return cutShort;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *p = procedures + size_t(i) * kProcedureSize;
        ScriptProcedure procedure;
        const auto name = out.names.find(readBE32(p));
        if (name == out.names.end())
            return Error::fail("a script with a procedure of no name");
        procedure.name = name->second;
        procedure.flags = readBE32(p + 4);
        // Then the time it's called at, filled in when the script runs.
        procedure.condition = readBE32(p + 12);
        procedure.body = readBE32(p + 16);
        procedure.arguments = readBE32(p + 20);
        out.procedures.push_back(std::move(procedure));
    }
    while (at + 2 <= size) {
        ScriptOp op;
        op.at = uint32_t(at);
        op.code = readBE16(data + at);
        at += 2;
        if (!(op.code & 0x8000))
            return Error::fail("a script with something that isn't an instruction");
        if (hasValue(op.code)) {
            if (size - at < 4)
                return cutShort;
            op.value = readBE32(data + at);
            at += 4;
        }
        out.ops.push_back(op);
    }
    return Error::success();
}

std::string scriptOpName(uint16_t code) {
    const auto *found = std::find_if(std::begin(kOpNames), std::end(kOpNames),
                                     [code](const OpName &name) { return name.code == code; });
    if (found != std::end(kOpNames))
        return found->name;
    char text[16];
    std::snprintf(text, sizeof text, "op_%04x", code);
    return text;
}

std::vector<std::string> disassemble(const Script &script) {
    // Jumps' targets, to mark; and procedures by where they start.
    std::set<uint32_t> targets;
    for (size_t i = 0; i + 1 < script.ops.size(); ++i)
        if (script.ops[i].code == ScriptOp::kInteger && script.ops[i + 1].code == 0x8004)
            targets.insert(script.ops[i].value);
    std::multimap<uint32_t, const ScriptProcedure *> starts;
    std::vector<std::string> lines;
    for (const ScriptProcedure &p : script.procedures) {
        if (p.flags & ScriptProcedure::kImported)
            lines.push_back("imported " + p.name);
        else
            starts.emplace(p.body, &p);
    }
    char head[32];
    for (size_t i = 0; i < script.ops.size(); ++i) {
        const ScriptOp &op = script.ops[i];
        for (auto [it, end] = starts.equal_range(op.at); it != end; ++it) {
            const ScriptProcedure &p = *it->second;
            std::string line = "procedure " + p.name;
            for (const auto &[flag, word] : {std::pair{ScriptProcedure::kTimed, ", timed"},
                                             std::pair{ScriptProcedure::kConditional, ", conditional"},
                                             std::pair{ScriptProcedure::kExported, ", exported"},
                                             std::pair{ScriptProcedure::kCritical, ", critical"}})
                if (p.flags & flag)
                    line += word;
            lines.emplace_back();
            lines.push_back(line);
        }
        std::snprintf(head, sizeof head, "%06x%c ", unsigned(op.at), targets.count(op.at) ? ':' : ' ');
        std::string line = head;
        if (op.code == ScriptOp::kInteger) {
            line += "push " + std::to_string(int32_t(op.value));
            // Jumps count from the file's start, which the lines give in hexadecimal.
            if (i + 1 < script.ops.size() && script.ops[i + 1].code == 0x8004) {
                std::snprintf(head, sizeof head, " (%06x)", unsigned(op.value));
                line += head;
            }
        } else if (op.code == ScriptOp::kFloat) {
            float value;
            std::memcpy(&value, &op.value, sizeof value);
            std::snprintf(head, sizeof head, "push %g", double(value));
            line += head;
        } else if (hasValue(op.code)) {
            const bool name = i + 1 < script.ops.size() && takesName(script.ops[i + 1].code);
            const std::map<uint32_t, std::string> &table = name ? script.names : script.strings;
            const auto text = table.find(op.value);
            if (text == table.end())
                line += "push ?";
            else
                line += "push " + (name ? text->second : quoted(text->second));
        } else {
            line += scriptOpName(op.code);
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

} // namespace reluva::stacademy
