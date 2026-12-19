// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// UnrealScript: compiled code read and shown as text, and run in the VM; settings written.
//
//   reluva-tests unreal.unit.script

#include "tests/engines/unreal/support.h"
#include "tests/support/native_binding_contract.h"
#include "common/config.h"
#include "common/fs.h"
#include "engines/unreal/game/level_play.h"
#include "engines/unreal/game/native_bindings.h"
#include "engines/unreal/render/level_view.h"
#include "engines/unreal/vm/vm_level.h"
#include <chrono>
#include <memory>

using namespace reluva;
using namespace reluva::unreal;
using namespace reluva::unreal::test_data;

namespace {

void testScript() {
    // An IntProperty "Count" and a function using it:
    //   Count = 5; if (true) { Lamp(0); native 0x9a(0, 1); } return;
    test_data::PackageWriter w;
    const int32_t intProp = w.addImport("Core", "Class", 0, "IntProperty");
    const int32_t function = w.addImport("Core", "Class", 0, "Function");
    Bytes prop;
    endProps(prop, w);
    prop.index(0), prop.index(0);           // super, next
    prop.i32(1), prop.u32(propflag::kEdit); // array size, flags
    prop.index(w.name("Lamp"));             // category
    const int32_t count = w.addExport(intProp, 0, "Count", prop.b);
    Bytes code;
    code.u8(token::kLet), code.u8(token::kLocalVariable), code.index(count), code.u8(token::kIntConst), code.i32(5);
    code.u8(token::kJumpIfNot), code.u16(26), code.u8(token::kTrue);
    code.u8(token::kVirtualFunction), code.index(w.name("Lamp")), code.u8(token::kIntZero),
        code.u8(token::kEndFunctionParms);
    code.u8(0x9a), code.u8(token::kIntZero), code.u8(token::kIntOne), code.u8(token::kEndFunctionParms);
    code.u8(token::kReturn), code.u8(token::kNothing);
    Bytes fn;
    endProps(fn, w);
    fn.index(0), fn.index(0), fn.index(0), fn.index(count); // super, next, script text, children
    fn.index(w.name("Lamp")), fn.i32(10), fn.i32(100);      // friendly name, line, text position
    fn.i32(28);                                             // script size in memory
    fn.b.insert(fn.b.end(), code.b.begin(), code.b.end());
    fn.u16(0), fn.u8(0), fn.u32(funcflag::kDefined | funcflag::kEvent); // native, precedence, flags
    w.addExport(function, 0, "Light", fn.b);
    Package p;
    CHECK(!p.openMemory(w.build(), "Script"));
    ScriptObject o;
    const Error err = readScriptObject(p, 0, o);
    CHECK(!err && o.kind == ScriptObject::Kind::kProperty && o.arrayDim == 1 && o.propertyFlags == propflag::kEdit);
    CHECK(!readScriptObject(p, 1, o) && o.kind == ScriptObject::Kind::kFunction && o.trailing == 0);
    CHECK(o.children == count && o.line == 10 && o.functionFlags == (funcflag::kDefined | funcflag::kEvent));
    const Code &c = o.code;
    CHECK(c.size == 28 && c.statements.size() == 5);
    if (c.statements.size() == 5) {
        const Expr &let = c.exprs[size_t(c.statements[0])];
        CHECK(let.token == token::kLet && let.args.size() == 2 && let.offset == 0);
        CHECK(c.exprs[size_t(let.args[0])].ref == count && c.exprs[size_t(let.args[1])].value == 5);
        const Expr &jump = c.exprs[size_t(c.statements[1])];
        CHECK(jump.offset == 11 && jump.value == 26); // the reference counts 4 bytes, as in memory
        const Expr &call = c.exprs[size_t(c.statements[2])];
        CHECK(call.token == token::kVirtualFunction && p.name(call.ref) == "Lamp" && call.args.size() == 2);
        const Expr &native = c.exprs[size_t(c.statements[3])];
        CHECK(native.native == 0x9a && native.offset == 22 && native.args.size() == 3);
        CHECK(c.exprs[size_t(c.statements[4])].offset == 26);
    }
    // A size that the tokens don't end at is refused.
    Reader r(code.b);
    Code bad;
    CHECK(decodeCode(p, r, 27, bad));
    // As text: the variable a local (it isn't a parameter), the jump by
    // its offset, the unknown native by number.
    PackageSet set;
    set.addMemory("Script", ".u", w.build());
    const Package *sp = set.get("Script");
    CHECK(sp != nullptr);
    if (!sp)
        return;
    const NativeTable natives(set);
    const std::string text = scriptText(*sp, 1, natives);
    CHECK(text.find("event Light()") != std::string::npos);
    CHECK(text.find("local int Count;") != std::string::npos);
    CHECK(text.find("0x0000: Count = 5;") != std::string::npos);
    CHECK(text.find("0x000B: if (!(true)) jump 0x001A") != std::string::npos);
    CHECK(text.find("0x000F: Lamp(0);") != std::string::npos);
    CHECK(text.find("0x0016: native154(0, 1);") != std::string::npos);
    CHECK(text.find("0x001A: return;") != std::string::npos);
}

void testVm() {
    // A class Counter: int Count, int Total (default 10); function
    // SetCount(int N) { Count = N; }; native function Wait(float S); and
    //   state Running { Begin: Count = 1; Wait(1); Count = 2; stop; }
    test_data::PackageWriter w;
    const int32_t classClass = 0;
    (void)classClass;
    const int32_t intProp = w.addImport("Core", "Class", 0, "IntProperty");
    const int32_t floatProp = w.addImport("Core", "Class", 0, "FloatProperty");
    const int32_t function = w.addImport("Core", "Class", 0, "Function");
    const int32_t state = w.addImport("Core", "Class", 0, "State");
    // Export references, in the order they're added below.
    const int32_t counter = 1;
    const int32_t count = 2;
    const int32_t total = 3;
    const int32_t setCount = 4;
    const int32_t n = 5;
    const int32_t wait = 6;
    const int32_t s = 7;
    const int32_t running = 8;
    auto property = [&](int32_t next, uint32_t flags) {
        Bytes b;
        endProps(b, w);
        b.index(0), b.index(next), b.i32(1), b.u32(flags), b.index(0);
        return b.b;
    };
    auto structPart = [&](Bytes &b, int32_t next, int32_t children, const char *name, const Bytes &code, int32_t size) {
        b.index(0), b.index(next), b.index(0), b.index(children), b.index(w.name(name));
        b.i32(0), b.i32(0), b.i32(size);
        b.b.insert(b.b.end(), code.b.begin(), code.b.end());
    };
    Bytes cls;
    {
        Bytes none;
        structPart(cls, 0, count, "Counter", none, 0);
        cls.u64(0), cls.u64(0), cls.u16(0xffff), cls.i32(0), cls.i32(0);
        for (int i = 0; i < 16; ++i)
            cls.u8(0);
        cls.index(0), cls.index(0), cls.index(0), cls.index(w.name("System"));
        tag(cls, w, "Total", PropertyType::kInt, 4);
        cls.i32(10);
        endProps(cls, w);
    }
    CHECK(w.addExport(0, 0, "Counter", cls.b) == counter);
    w.addExport(intProp, counter, "Count", property(total, 0));
    w.addExport(intProp, counter, "Total", property(setCount, 0));
    Bytes setCode; // Count = N; return;
    setCode.u8(token::kLet), setCode.u8(token::kInstanceVariable), setCode.index(count),
        setCode.u8(token::kLocalVariable), setCode.index(n);
    setCode.u8(token::kReturn), setCode.u8(token::kNothing);
    Bytes fn;
    endProps(fn, w);
    structPart(fn, wait, n, "SetCount", setCode, 13);
    fn.u16(0), fn.u8(0), fn.u32(funcflag::kDefined);
    w.addExport(function, counter, "SetCount", fn.b);
    w.addExport(intProp, setCount, "N", property(0, propflag::kParm));
    Bytes waitFn;
    endProps(waitFn, w);
    structPart(waitFn, running, s, "Wait", Bytes{}, 0);
    waitFn.u16(0), waitFn.u8(0), waitFn.u32(funcflag::kNative | funcflag::kLatent);
    w.addExport(function, counter, "Wait", waitFn.b);
    w.addExport(floatProp, wait, "S", property(0, propflag::kParm));
    Bytes stateCode; // Count = 1; Wait(1.0); Count = 2; stop; labels
    stateCode.u8(token::kLet), stateCode.u8(token::kInstanceVariable), stateCode.index(count),
        stateCode.u8(token::kIntOne);
    stateCode.u8(token::kFinalFunction), stateCode.index(wait), stateCode.u8(token::kFloatConst), stateCode.f32(1),
        stateCode.u8(token::kEndFunctionParms);
    stateCode.u8(token::kLet), stateCode.u8(token::kInstanceVariable), stateCode.index(count),
        stateCode.u8(token::kIntConstByte), stateCode.u8(2);
    stateCode.u8(token::kStop);
    stateCode.u8(token::kLabelTable), stateCode.index(w.name("Begin")), stateCode.u32(0),
        stateCode.index(w.name("None")), stateCode.u32(0);
    Bytes st;
    endProps(st, w);
    structPart(st, 0, 0, "Running", stateCode, 7 + 11 + 8 + 1 + 17);
    st.u64(0), st.u64(0), st.u16(27), st.i32(0);
    w.addExport(state, counter, "Running", st.b);

    PackageSet set;
    set.addMemory("Counting", ".u", w.build());
    const Package *p = set.get("Counting");
    CHECK(p != nullptr);
    if (!p)
        return;
    Vm vm(set);
    VmClass *c = vm.classAt(*p, counter - 1);
    CHECK(c && c->slots == 2 && c->functions.size() == 2 && c->states.size() == 1);
    if (!c)
        return;
    VmObject *o = vm.create(c);
    CHECK(o->find(vm, "Total") && o->find(vm, "Total")->asInt() == 10 && o->find(vm, "Count")->asInt() == 0);
    vm.callEvent(o, "SetCount", {Value::intValue(5)});
    CHECK(o->find(vm, "Count")->asInt() == 5);
    // Rotator * Rotator (The Fallen's): the second turned on in the first's
    // frame; none leaves the first as it is.
    if (const NativeFn *times = vm.findNative("Object.Multiply_RotatorRotator")) {
        auto multiply = [&](std::array<int32_t, 3> a, std::array<int32_t, 3> b) {
            NativeCall call{vm,
                            nullptr,
                            nullptr,
                            {vm.rotatorValue(a[0], a[1], a[2]), vm.rotatorValue(b[0], b[1], b[2])},
                            {true, true},
                            {},
                            -1,
                            {},
                            {}};
            (*times)(call);
            return Vm::rotatorOf(call.result);
        };
        auto near = [](std::array<int32_t, 3> a, std::array<int32_t, 3> b) {
            for (size_t k = 0; k < 3; ++k)
                if (std::abs(int(int16_t(uint16_t((a[k] - b[k]) & 0xffff)))) > 2)
                    return false;
            return true;
        };
        CHECK(near(multiply({1000, 16384, 0}, {0, 0, 0}), {1000, 16384, 0}));
        CHECK(near(multiply({0, 16384, 0}, {5000, 0, 0}), {5000, 16384, 0}));
        CHECK(near(multiply({0, 0, 0}, {0, 8000, 0}), {0, 8000, 0}));
    } else {
        CHECK(false);
    }
    vm.registerNative("Counter.Wait", [](NativeCall &call) { call.latentSeconds = call.f(0); });
    vm.gotoState(o, vm.name("Running"));
    CHECK(o->state && o->state->name == "Running" && o->codeAt == 0);
    vm.tick(o, 0.1f);
    CHECK(o->find(vm, "Count")->asInt() == 1 && o->latent);
    vm.tick(o, 0.5f);
    CHECK(o->find(vm, "Count")->asInt() == 1);
    vm.tick(o, 0.6f);
    CHECK(o->find(vm, "Count")->asInt() == 2 && o->codeAt == -1);
    CHECK(vm.stats.errors.empty() && vm.stats.missingNatives.empty());
    // A class with no script (as Viewport is), made up under Counter:
    // found by name, a kind of Counter, its objects with Counter's values
    // and their built-in name.
    VmClass *made = vm.defineIntrinsic("Tally", c);
    CHECK(made && made->isA(c) && vm.intrinsic("tally") == made && made->object && made->object->asClass == made);
    VmObject *t = vm.create(made);
    CHECK(t->find(vm, "Total") && t->find(vm, "Total")->asInt() == 10 && vm.nameText(t->name) == "Tally0");
    (void)total;
    (void)setCount;
}

// Settings written as SaveConfig writes them: in place of a key's line in
// its section, at the section's end, or in a section of their own, the
// rest of the file kept; and read back before the game's own.
void testHeldKeys() {
    NativeButtonOwners buttons;
    CHECK(!buttons.update("fire", "a", false));
    CHECK(buttons.update("fire", "a", true));
    CHECK(buttons.update("fire", "a", true));
    CHECK(buttons.update("fire", "b", true));
    CHECK(buttons.update("jump", "a", true));
    CHECK(buttons.update("fire", "c", false));
    CHECK(buttons.update("fire", "a", false));
    CHECK(!buttons.update("fire", "b", false));
    CHECK(!buttons.update("jump", "a", false));

    HeldKeyOwners owners;
    CHECK(!owners.update(1, false));
    CHECK(!owners.contains(1));
    CHECK(owners.update(1, true));
    CHECK(owners.contains(1));
    CHECK(owners.update(1, true));
    CHECK(owners.update(2, true));
    CHECK(owners.update(3, false));
    CHECK(owners.update(1, false));
    CHECK(!owners.update(2, false));
    CHECK(owners.update(1, true));
    owners.clear();
    CHECK(!owners.contains(1));
    CHECK(!owners.update(2, false));
    CHECK(owners.update(2, true));
    CHECK(!owners.update(2, false));

    // Playing falls back to exactly the launcher's defaults, The Fallen's own.
    const std::map<uint32_t, std::string> defaults{{'w', "forward"},
                                                   {key::kUp, "forward"},
                                                   {'s', "back"},
                                                   {key::kDown, "back"},
                                                   {'a', "left"},
                                                   {',', "left"},
                                                   {'d', "right"},
                                                   {'.', "right"},
                                                   {key::kLeft, "turn_left"},
                                                   {key::kRight, "turn_right"},
                                                   {key::kPageDown, "look_down"},
                                                   {key::kSpace, "jump"},
                                                   {'c', "duck"},
                                                   {key::kKpPeriod, "duck"},
                                                   {key::kLCtrl, "fire"},
                                                   {key::kRCtrl, "fire"}};
    for (const auto &[physical, action] : defaults)
        CHECK(LevelView::defaultGameplayAction(physical) == action);
    for (const uint32_t other : {uint32_t('f'), uint32_t(key::kPageUp), uint32_t('r'), uint32_t(key::kEscape),
                                 uint32_t(key::kF1 + 6), uint32_t(key::kF1 + 11)})
        CHECK(LevelView::defaultGameplayAction(other).empty());
    // The game's other aliases are actions too, each running its alias.
    const std::map<uint32_t, std::string> commands{{'e', "look_around"},
                                                   {'q', "strafe"},
                                                   {'v', "walking"},
                                                   {'o', "show_objectives"},
                                                   {key::kLShift, "sneaking"},
                                                   {key::kRAlt, "alt_fire"},
                                                   {key::kEnd, "center_view"},
                                                   {'/', "next_weapon"},
                                                   {key::kKpPlus, "next_weapon"},
                                                   {key::kKpMinus, "previous_weapon"},
                                                   {key::kReturn, "inventory_activate"},
                                                   {']', "inventory_next"},
                                                   {'[', "inventory_previous"},
                                                   {'=', "increase_phaser_frequency"},
                                                   {'-', "decrease_phaser_frequency"},
                                                   {'0', "holster_weapon"},
                                                   {'2', "weapon_rifle"},
                                                   {'9', "weapon_em_pulse_rifle"},
                                                   {'h', "use_health_item"},
                                                   {key::kF1, "communicator"},
                                                   {key::kF1 + 1, "tricorder"},
                                                   {'t', "tricorder"},
                                                   {key::kF1 + 10, "brightness"},
                                                   {key::kBackspace, "restart_level"},
                                                   {key::kTab, "type"}};
    for (const auto &[physical, action] : commands) {
        CHECK(LevelView::defaultGameplayAction(physical) == action);
        CHECK(!LevelView::actionCommand(action).empty());
    }
    CHECK(LevelView::actionCommand("strafe") == "Strafe");
    CHECK(LevelView::actionCommand("forward").empty());
    CHECK(LevelView::actionCommand("view_team") == "ViewTeam");
    CHECK(LevelView::actionCommand("weapon_rifle") == "Rifle");
    CHECK(LevelView::actionCommand("select_next_weapon") == "SelectNextWeapon");
    // A key's own binding finds the action the launcher can move it to.
    CHECK(LevelView::bindingCommandAction("Rifle") == "weapon_rifle");
    CHECK(LevelView::bindingCommandAction(" strafe ") == "strafe");
    CHECK(LevelView::bindingCommandAction("SShot") == "screenshot");
    CHECK(LevelView::bindingCommandAction("DeleteFile | LookUp").empty());
    CHECK(LevelView::bindingCommandAction("MoveForward").empty());
    CHECK(LevelView::bindingCommandAction("").empty());
    size_t listed = 0;
    std::set<std::string> ids;
    std::set<std::string> tokens;
    for (const auto &action : LevelView::inputActions()) {
        CHECK(ids.insert(action.id).second);
        CHECK(input::validBindingList(action.defaultBindings));
        if (LevelView::actionCommand(action.id).empty())
            listed += std::count_if(action.defaultBindings.begin(), action.defaultBindings.end(),
                                    [](const std::string &token) { return token.starts_with("key:"); });
        for (const auto &token : action.defaultBindings)
            CHECK(tokens.insert(token).second);
    }
    CHECK(listed == defaults.size());
    CHECK(ids.size() == 11 + 19 + 26);
    const auto expressions = LevelView::nativeExpressions();
    CHECK(expressions.size() == ids.size());
    CHECK(expressions.at("binding.gameplay.forward") == "MoveForward");
    CHECK(expressions.at("binding.gameplay.weapon_rifle") == "Rifle");
    std::set<std::string> distinct;
    for (const auto &[key, expression] : expressions)
        CHECK(!expression.empty() && distinct.insert(reluva::fs::toLower(expression)).second);
}

void testConsoleKeyOwners() {
    ConsoleKeyOwners owners;
    std::vector<std::pair<int, bool>> events;
    auto dispatch = [&](int code, bool down) {
        events.emplace_back(code, down);
        return code == 37;
    };
    CHECK(!owners.press(key::kLCtrl, 17, dispatch));
    CHECK(!owners.press(key::kRCtrl, 17, dispatch));
    CHECK(events.size() == 1);
    owners.release(key::kLCtrl, 17, dispatch);
    CHECK(events.size() == 1);
    owners.release(key::kRCtrl, 17, dispatch);
    CHECK(events.size() == 2);
    CHECK(events.back() == std::make_pair(17, false));
    CHECK(owners.press(key::kLeft, 37, dispatch));
    CHECK(owners.press(key::kLeft, 37, dispatch));
    CHECK(events.size() == 3);
    owners.release(key::kLeft, 37, dispatch);
    CHECK(events.size() == 4);
    CHECK(!owners.press(key::kSpace, 32, dispatch));
    CHECK(!owners.press(key::kLCtrl, 17, dispatch));
    owners.clear(dispatch);
    CHECK(events.size() == 8);
    owners.release(key::kSpace, 32, dispatch);
    owners.release(key::kLCtrl, 17, dispatch);
    CHECK(events.size() == 8);
    CHECK(!owners.press(key::kSpace, 32, dispatch));
    CHECK(events.size() == 9);
    owners.clear(dispatch);
}

void testSpecialGameplayEvents() {
    GameplayInput input;
    input.configure(LevelView::inputActions(), {{"binding.gameplay.jump", "key:Space"},
                                                {"binding.gameplay.fire", "key:LeftCtrl;key:RightCtrl"},
                                                {"binding.gameplay.turn_left", "key:LeftArrow"}});
    input.rearm();
    std::vector<std::string> commands;
    auto capture = [&] { input.capture([&](const std::string &id) { commands.push_back(id); }); };
    auto event = [&](uint32_t key, bool down, bool consumed = false, bool repeat = false) {
        Event ev{};
        ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        ev.key = key;
        ev.repeat = repeat;
        input.event(ev, consumed);
        capture();
    };
    CHECK(input.reservesKey(key::kSpace));
    event(key::kSpace, true, true);
    event(key::kSpace, true, false, true);
    CHECK(commands.empty());
    CHECK(!input.digital("jump", true));
    event(key::kSpace, false);
    event(key::kSpace, true);
    event(key::kSpace, false);
    CHECK(commands == std::vector<std::string>{"jump"});
    CHECK(input.digital("jump", false));
    input.beginFrame();
    CHECK(!input.digital("jump", false));
    event(key::kLCtrl, true);
    event(key::kRCtrl, true);
    CHECK(commands.size() == 2);
    event(key::kLCtrl, false);
    CHECK(input.digital("fire", false));
    input.beginFrame();
    event(key::kRCtrl, false);
    CHECK(!input.digital("fire", false));
    event(key::kLeft, true, true);
    CHECK(input.amount("turn_left", true) == 0);
    event(key::kLeft, false);
    event(key::kLeft, true);
    CHECK(input.amount("turn_left", false) == 1);
    input.suspend();
    input.rearm();
    CHECK(input.amount("turn_left", false) == 0);
    event(key::kLeft, true, false, true);
    event(key::kLeft, false);
    input.rearm();
    CHECK(input.amount("turn_left", false) == 0);
    event(key::kLeft, true);
    CHECK(input.amount("turn_left", false) == 1);
    // A pad's button the launcher has moved holds the joystick button it
    // arrives as, so the game's JoyN binding stays out of it.
    GameplayInput pad;
    pad.configure(LevelView::inputActions(), {{"binding.gameplay.jump", "pad:GamepadFaceDown"}});
    CHECK(!pad.reservesButton("joybutton:0"));
    input::BindingAliases aliases;
    input::addNormalizedEventAliases(aliases, 0);
    pad.aliases(aliases);
    CHECK(pad.reservesButton("joybutton:0") && !pad.reservesButton("joybutton:1"));
    CHECK(!pad.reservesButton("mouse:left"));
}

// The Fallen's keys both ways: read by action, and written back to the
// player's own User.ini over the game's shipped ones.
// A key's name by its EInputKey code, as The Fallen's Console gives it.
std::string fallenKeyName(int code) {
    if ((code >= 'A' && code <= 'Z') || (code >= '0' && code <= '9'))
        return std::string(1, char(code));
    if (code >= 0x70 && code < 0x7c)
        return "F" + std::to_string(code - 0x6f);
    static const std::map<int, std::string> kNamed{{32, "Space"},    {8, "Backspace"},      {9, "Tab"},
                                                   {13, "Enter"},    {16, "Shift"},         {17, "Ctrl"},
                                                   {18, "Alt"},      {0x21, "PageUp"},      {0x22, "PageDown"},
                                                   {0x23, "End"},    {0x24, "Home"},        {37, "Left"},
                                                   {38, "Up"},       {39, "Right"},         {40, "Down"},
                                                   {0x2d, "Insert"}, {0x2e, "Delete"},      {0xbb, "Equals"},
                                                   {0xbc, "Comma"},  {0xbd, "Minus"},       {0xbe, "Period"},
                                                   {0xbf, "Slash"},  {0xdb, "LeftBracket"}, {0xdd, "RightBracket"}};
    if (code >= 0x60 && code <= 0x69)
        return "NumPad" + std::to_string(code - 0x60);
    // From 0xe0, codes of these tests' own: only the names are the game's.
    if (code >= 0xe0 && code < 0xf0)
        return "Joy" + std::to_string(code - 0xdf);
    // GreySlash left out, as a name the game might not have.
    static const std::map<int, std::string> kButtons{
        {1, "LeftMouse"},         {2, "RightMouse"},   {4, "MiddleMouse"},     {0x6a, "GreyStar"},
        {0x6b, "GreyPlus"},       {0x6d, "GreyMinus"}, {0x6e, "NumPadPeriod"}, {0xf0, "MouseWheelUp"},
        {0xf1, "MouseWheelDown"}, {0xf2, "JoyPovUp"},  {0xf3, "JoyPovDown"},   {0xf4, "JoyPovLeft"},
        {0xf5, "JoyPovRight"}};
    if (const auto found = kNamed.find(code); found != kNamed.end())
        return found->second;
    const auto found = kButtons.find(code);
    return found == kButtons.end() ? std::string() : found->second;
}

// A Fallen install with every key its tests use in DefUser.ini's input section.
std::filesystem::path fallenInstall(const std::filesystem::path &root) {
    const auto system = root / "System";
    std::filesystem::create_directories(system);
    std::ofstream(system / "DS9.ini") << "[Core.System]\nPaths=../System/*.u\n";
    std::ofstream(system / "Engine.u") << "x"; // listed, never read
    std::ofstream(system / "DefUser.ini") << "[Engine.Input]\nW=MoveForward\nUp=MoveForward\nS=MoveBackward\n"
                                             "Ctrl=Fire\nLeftMouse=Fire\nQ=Strafe\n2=Rifle\nJoy1=\nMouseWheelUp=\n"
                                             "Delete=DeleteFile | LookUp\nE=\nI=\nJ=\n"
                                             "Aliases[0]=(Command=\"Axis aBaseY Speed=+300.0\",Alias=MoveForward)\n"
                                             "Aliases[1]=(Command=\"Axis aBaseY Speed=-300.0\",Alias=MoveBackward)\n"
                                             "Aliases[2]=(Command=\"Button bFire | Fire\",Alias=Fire)\n"
                                             "Aliases[3]=(Command=\"Button bStrafe\",Alias=Strafe)\n";
    return root / "Config";
}

const std::map<std::string, std::string> kFallenExpressions{{"binding.gameplay.forward", "MoveForward"},
                                                            {"binding.gameplay.back", "MoveBackward"},
                                                            {"binding.gameplay.fire", "Fire"},
                                                            {"binding.gameplay.strafe", "Strafe"},
                                                            {"binding.gameplay.weapon_rifle", "Rifle"}};

void testFallenBindings(const std::filesystem::path &tmp) {
    const auto nameOf = fallenKeyName;
    InputKeyCodec codec;
    CHECK(codec.configure(nameOf));
    CHECK((codec.tokens("ctrl") == std::vector<std::string>{"key:LeftCtrl", "key:RightCtrl"}));
    CHECK(codec.name("key:Comma") == "comma");
    CHECK(codec.name("key:Escape").empty());
    CHECK((codec.tokens("leftmouse") == std::vector<std::string>{"mouse:left"}));
    CHECK(codec.name("joybutton:0") == "joy1" && codec.name("joybutton:15") == "joy16");
    CHECK(codec.name("key:KeypadDecimal") == "numpadperiod" && codec.name("hat:up") == "joypovup");
    CHECK(codec.name("key:KeypadDivide").empty()); // GreySlash: the game lacks it
    CHECK(codec.name("joybutton2:0").empty() && codec.name("key:KeypadEnter").empty());
    CHECK(inputButtonName("joybutton:0") == "Joy1" && inputButtonName("hat:left") == "JoyPovLeft");
    CHECK(inputButtonName("key:A").empty());
    InputKeyCodec shared;
    CHECK(!shared.configure([](int) { return std::string("Same"); }));
    CHECK(shared.tokens("same").empty());

    const auto config = fallenInstall(tmp / "fallen-bindings"); // none yet: every key inherited
    PackageSet packages;
    CHECK(!packages.open(tmp / "fallen-bindings", "DS9.ini"));
    const std::string forward = "binding.gameplay.forward";
    const std::string back = "binding.gameplay.back";
    const std::string fire = "binding.gameplay.fire";
    const std::string strafe = "binding.gameplay.strafe";
    const std::string rifle = "binding.gameplay.weapon_rifle";
    const auto &expressions = kFallenExpressions;
    using Keys = std::vector<std::string>;
    Vm vm(packages);
    vm.setConfigFolder(config);
    FallenBindingAdapter adapter(vm, nameOf, expressions);
    auto read = adapter.readBindings();
    CHECK(read.size() == 5);
    CHECK((read.at(forward) == Keys{"key:W", "key:UpArrow"}));
    CHECK((read.at(fire) == Keys{"key:LeftCtrl", "key:RightCtrl", "mouse:left"}));
    CHECK((read.at(strafe) == Keys{"key:Q"}));
    CHECK((read.at(rifle) == Keys{"key:2"}));
    adapter.preferOrder({{forward, {"key:UpArrow", "key:W"}}});
    read = adapter.readBindings();
    CHECK((read.at(forward) == Keys{"key:UpArrow", "key:W"}));
    // Refused: a key taken by another binding, one Ctrl alone, a key the
    // section doesn't have, a key still an unchanged action's.
    CHECK(!adapter.canApplyBindings(read, {{forward, {"key:Delete"}}}));
    CHECK(!adapter.canApplyBindings(read, {{fire, {"key:LeftCtrl"}}}));
    CHECK(!adapter.canApplyBindings(read, {{forward, {"key:K"}}}));
    CHECK(!adapter.canApplyBindings(read, {{forward, {"key:Q"}}}));
    CHECK(!adapter.canApplyBindings({}, {{forward, {"key:I"}}}));
    CHECK(adapter.canApplyBindings(read, {{forward, {"key:I"}}}));
    // The buttons as the keys: Joy1 and the wheel are free, the hat isn't in
    // the section, and a pad's button has no name of the game's.
    CHECK(adapter.canApplyBindings(read, {{forward, {"joybutton:0", "wheel:up"}}}));
    CHECK(!adapter.canApplyBindings(read, {{forward, {"hat:up"}}}));
    CHECK(!adapter.canApplyBindings(read, {{forward, {"pad:GamepadFaceDown"}}}));
    // Strafe moves to E and gives Q up to Fire, with J.
    const std::map<std::string, Keys> changes{{forward, {"key:I"}}, {fire, {"key:Q", "key:J"}}, {strafe, {"key:E"}}};
    CHECK(adapter.applyBindings(read, changes));
    adapter.finishTransaction();
    CHECK(!vm.inputTransactionPending());
    auto after = adapter.readBindings();
    CHECK((after.at(forward) == Keys{"key:I"}));
    CHECK((after.at(fire) == Keys{"key:Q", "key:J"}));
    CHECK((after.at(strafe) == Keys{"key:E"}));
    CHECK((after.at(back) == Keys{"key:S"}));
    std::map<std::string, std::string> local;
    CHECK(vm.localInputSettings(local));
    CHECK(local.at("w").empty() && local.at("up").empty() && local.at("ctrl").empty());
    CHECK(local.at("i") == "MoveForward" && local.at("q") == "Fire" && local.at("e") == "Strafe");
    CHECK(local.at("leftmouse").empty()); // Fire's no more
    CHECK(!local.count("delete") && !local.count("s") && !local.count("joy1"));
    Vm reopened(packages);
    reopened.setConfigFolder(config);
    FallenBindingAdapter again(reopened, nameOf, expressions);
    auto reread = again.readBindings();
    CHECK((reread.at(fire) == Keys{"key:J", "key:Q"})); // the codec's order without a preference
    again.preferOrder(after);
    CHECK(again.readBindings() == after);
    // Undone, it reads as it did before.
    CHECK(again.applyBindings(after, {{rifle, {"key:J"}}}) == false); // J is Fire's
    CHECK(again.applyBindings(after, {{rifle, {"key:3"}}}) == false); // no 3 in the section
    CHECK(again.applyBindings(after, {{back, {}}, {rifle, {"key:S"}}}));
    auto moved = after;
    moved[back] = {};
    moved[rifle] = {"key:S"};
    CHECK(again.readBindings() == moved);
    CHECK(again.rollbackBindings(moved, {{back, after.at(back)}, {rifle, after.at(rifle)}}));
    CHECK(!reopened.inputTransactionPending());
    CHECK(again.readBindings() == after);
}

// The adapter reads through a VM it holds by reference; this one owns it.
struct OwnedVm {
    std::shared_ptr<const PackageSet> packages;
    std::unique_ptr<Vm> vm;
};
class OwnedFallenAdapter : private OwnedVm, public FallenBindingAdapter {
public:
    OwnedFallenAdapter(std::shared_ptr<const PackageSet> set, const std::filesystem::path &config)
        : OwnedVm{std::move(set), nullptr}, FallenBindingAdapter(vmFor(config), fallenKeyName, kFallenExpressions) {}

private:
    Vm &vmFor(const std::filesystem::path &config) {
        vm = std::make_unique<Vm>(*packages);
        vm->setConfigFolder(config);
        return *vm;
    }
};

void testFallenBindingContract(const std::filesystem::path &tmp) {
    const auto root = tmp / "fallen-contract";
    std::filesystem::remove_all(root);
    const auto config = fallenInstall(root);
    auto packages = std::make_shared<PackageSet>();
    CHECK(!packages->open(root, "DS9.ini"));
    reluva::test::NativeBindingFixture f;
    f.name = "unreal";
    f.actions = LevelView::inputActions();
    f.open = [packages, config] { return std::make_unique<OwnedFallenAdapter>(packages, config); };
    f.stored = [config] {
        std::ifstream in(config / "User.ini", std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    };
    f.action = "binding.gameplay.forward";
    f.setBehind = [packages, config, action = f.action](const std::vector<std::string> &keys) {
        OwnedFallenAdapter menu(packages, config);
        CHECK(menu.applyBindings(menu.readBindings(), {{action, keys}}));
        menu.finishTransaction();
    };
    f.freeKeys = {"key:I"};
    f.otherFreeKeys = {"key:J", "key:E"};
    f.takenKeys = {"key:Delete"}; // "DeleteFile | LookUp", no action's
    reluva::test::checkNativeAdapter(f);
    reluva::test::checkNativeSynchronization(tmp, f);
}

// The shipped defaults, not the player's own User.ini beside them.
void testDefaultInputSettings(const std::filesystem::path &tmp) {
    const auto system = tmp / "default-input" / "System";
    std::filesystem::create_directories(system);
    std::ofstream(system / "DS9.ini") << "[Core.System]\nPaths=../System/*.u\n";
    std::ofstream(system / "DefUser.ini") << "[Engine.Input]\nW=Axis aBaseY Speed=+300\nE=\n"
                                             "Aliases[0]=(Command=\"Button bFire | Fire\",Alias=Fire)\n"
                                             "Aliases[1]=(Command=\"\",Alias=None)\n"
                                             "Aliases[2]=(Command=\"\",Alias=None)\n";
    std::ofstream(system / "User.ini") << "[Engine.Input]\nW=Jump\nX=Fire\n";
    std::ofstream(system / "Engine.u") << "x"; // listed, never read
    PackageSet packages;
    CHECK(!packages.open(tmp / "default-input", "DS9.ini"));
    Vm vm(packages);
    std::map<std::string, std::string> defaults;
    CHECK(vm.defaultInputSettings(defaults));
    CHECK(defaults.size() == 5);
    CHECK(defaults.at("w") == "Axis aBaseY Speed=+300");
    CHECK(defaults.at("e").empty());
    // The controls page's writes, refused only where the launcher says.
    CHECK(!vm.inputBindingLocked("w", "Fire"));
    vm.lockInputBindings([](const std::string &, const std::string &binding) { return binding == "Fire"; });
    CHECK(vm.inputBindingLocked("w", "Fire"));
    CHECK(!vm.inputBindingLocked("w", "Jump"));
    CHECK(movementInputAction(defaults.at("w"), {}) == "forward");
    std::map<std::string, std::string> aliases;
    CHECK(parseInputAliases(defaults, aliases));
    CHECK(aliases.at("fire") == "Button bFire | Fire");
    CHECK(buttonInputAction("Button bFire | Fire", aliases).empty());
    CHECK(aliases.size() == 1);
    defaults["aliases[3]"] = "(Command=\"\",Alias=Spare)";
    CHECK(!parseInputAliases(defaults, aliases));
    defaults["aliases[3]"] = "Alias=Broken";
    CHECK(!parseInputAliases(defaults, aliases));
    CHECK(aliases.size() == 1);
}

void testConsoleKeyNames() {
    PackageSet packages;
    Vm vm(packages);
    VmClass console;
    VmFunction event;
    VmProperty param;
    CHECK(consoleInputKeyName(vm, nullptr, 32).empty());
    CHECK(consoleInputKeyName(vm, &console, 32).empty());
    console.functions.emplace(vm.name("KeyEvent"), &event);
    CHECK(consoleInputKeyName(vm, &console, 32).empty());
    event.params.push_back(&param);
    CHECK(consoleInputKeyName(vm, &console, 32).empty());
    std::vector<NameId> names(41, vm.name("None"));
    names[17] = vm.name("IK_TestControl");
    names[32] = vm.name("IK_TestSpace");
    names[37] = vm.name("ik_TestLeft");
    names[38] = vm.name("TestUp");
    names[39] = vm.name("IK_TestRight");
    names[40] = vm.name("IK_TestDown");
    param.enumNames = &names;
    CHECK(consoleInputKeyName(vm, &console, 17) == "TestControl");
    CHECK(consoleInputKeyName(vm, &console, 32) == "TestSpace");
    CHECK(consoleInputKeyName(vm, &console, 37) == "TestLeft");
    CHECK(consoleInputKeyName(vm, &console, 38) == "TestUp");
    CHECK(consoleInputKeyName(vm, &console, 39) == "TestRight");
    CHECK(consoleInputKeyName(vm, &console, 40) == "TestDown");
    CHECK(consoleInputKeyName(vm, &console, 0).empty());
    CHECK(consoleInputKeyName(vm, &console, -1).empty());
    CHECK(consoleInputKeyName(vm, &console, 41).empty());
}

// A key keeps the action it went down with until it comes up.
void testNativeMovementRouting() {
    std::map<uint32_t, std::string> bound{{key::kSpace, "jump"}, {key::kDown, ""}, {key::kLeft, "turn_left"}};
    const auto classify = [&](uint32_t k) -> std::optional<std::string> {
        const auto found = bound.find(k);
        return found == bound.end() ? std::nullopt : std::optional(found->second);
    };
    std::vector<std::string> executed;
    const auto record = [&](const std::string &action) { executed.push_back(action); };
    const auto noOverride = [](const std::string &) { return false; };
    NativeMovementOwners events;
    CHECK(events.routePress(key::kSpace, false, classify, noOverride, record));
    CHECK((executed == std::vector<std::string>{"jump"}));
    CHECK(events.digital("jump"));
    CHECK(events.routePress(key::kSpace, true, classify, noOverride, record));
    CHECK(executed.size() == 1);
    CHECK(events.release(key::kSpace) == "jump");
    CHECK(events.consumePulses());
    CHECK(!events.routePress(key::kUp, false, classify, noOverride, record));
    CHECK(!events.contains(key::kUp));
    // Explicitly unbound: captured, so it can't fall back to another action.
    CHECK(events.routePress(key::kDown, false, classify, noOverride, record));
    CHECK(events.contains(key::kDown));
    CHECK(!events.digital("duck"));
    CHECK(events.release(key::kDown).empty());
    CHECK(!events.routePress(key::kLeft, true, classify, noOverride, record));
    CHECK(!events.contains(key::kLeft));
    // An action the launcher has moved holds the key but does nothing.
    CHECK(events.routePress(
        key::kSpace, false, classify, [](const std::string &action) { return action == "jump"; }, record));
    CHECK(executed.size() == 1);
    CHECK(events.held("jump"));
    CHECK(!events.consumePulses());
    events.clear();
    CHECK(events.routePress(key::kLeft, false, classify, noOverride, record));
    bound[key::kLeft] = "turn_right";
    CHECK(events.held("turn_left"));
    CHECK(events.release(key::kLeft) == "turn_left");
}

void testSettings(const std::filesystem::path &tmp) {
    testHeldKeys();
    testConsoleKeyOwners();
    testSpecialGameplayEvents();
    testDefaultInputSettings(tmp);
    testFallenBindings(tmp);
    testFallenBindingContract(tmp);
    testConsoleKeyNames();
    testNativeMovementRouting();
    GameplayInput movementInput;
    movementInput.configure(LevelView::inputActions(), {});
    CHECK(movementInput.amount("forward", true) == 1.0f);
    movementInput.configure(LevelView::inputActions(), {{"binding.gameplay.forward", ""}});
    movementInput.rearm();
    CHECK(movementInput.overrides("forward"));
    CHECK(movementInput.amount("forward", true) == 0.0f);
    CHECK(movementInput.amount("back", true) == 1.0f);
    NativeMovementOwners movement;
    CHECK(!movement.contains(1));
    CHECK(movement.press(1, "forward") == "forward");
    CHECK(movement.contains(1));
    CHECK(movement.press(1, "back") == "forward");
    CHECK(movement.press(2, "forward") == "forward");
    CHECK(movement.held("forward"));
    CHECK(!movement.held("back"));
    CHECK(movement.release(1) == "forward");
    CHECK(!movement.contains(1));
    CHECK(movement.held("forward"));
    CHECK(movement.release(2) == "forward");
    CHECK(!movement.held("forward"));
    CHECK(movement.release(2).empty());
    CHECK(movement.press(3, "").empty());
    CHECK(movement.press(3, "left").empty());
    CHECK(!movement.held(""));
    movement.clear();
    CHECK(movement.press(3, "left") == "left");
    movement.clear();
    CHECK(!movement.held("left"));
    movement.press(4, "jump");
    movement.pulse("jump");
    movement.release(4);
    CHECK(!movement.held("jump"));
    CHECK(movement.digital("jump"));
    CHECK(movement.digital("jump")); // No simulation tick between reads.
    CHECK(movement.consumePulses());
    CHECK(!movement.digital("jump"));
    CHECK(!movement.consumePulses());
    movement.press(5, "fire");
    movement.press(6, "fire");
    movement.pulse("fire");
    movement.release(5);
    CHECK(movement.consumePulses());
    CHECK(movement.digital("fire"));
    movement.release(6);
    CHECK(!movement.digital("fire"));
    movement.pulse("forward");
    CHECK(!movement.digital("forward"));
    movement.pulse("duck");
    movement.clear();
    CHECK(!movement.digital("duck"));
    CHECK(!movement.consumePulses());
    const std::map<std::string, std::string> aliases{
        {"move", "Button bRun | Axis aBaseY Speed=300"}, {"nested", "MOVE | Jump"}, {"loop", "loop"}};
    const std::vector<std::string> expected{"Button bRun", "Axis aBaseY Speed=300", "Jump", "Unknown"};
    CHECK(expandInputCommands(" nested | | Unknown ", aliases) == expected);
    CHECK(expandInputCommands(" | ", aliases).empty());
    CHECK(expandInputCommands("loop", aliases) == std::vector<std::string>{"loop"});
    // Synthetic approved expressions: matching must preserve order and speed.
    const std::map<std::string, std::string> expressions{
        {"axis abasey speed=300", "forward"}, {"jump|axis aup speed=300", "jump"}, {"move", "forward"}};
    CHECK(exactInputAction(" Axis aBaseY Speed=300 ", aliases, expressions) == "forward");
    CHECK(exactInputAction("Jump | Axis aUp Speed=+300", aliases, expressions) == "jump");
    CHECK(exactInputAction("Axis aBaseY Speed=150", aliases, expressions).empty());
    // Spaces and the spelling of a Speed don't matter, as DefUser.ini writes them.
    CHECK(exactInputAction("Axis aBaseY  Speed=+300.0", aliases, expressions) == "forward");
    CHECK(exactInputAction("Axis aBaseY Speed=300.5", aliases, expressions).empty());
    CHECK(exactInputAction("Axis aBaseY Speed=3e2x", aliases, expressions).empty());
    // A lone alias is read through one level; it may name itself as an exec.
    const std::map<std::string, std::string> retail{{"moveforward", "Axis aBaseY  Speed=+300.0"},
                                                    {"jump", "Button bExtra1 | Jump | Axis aUp Speed=+300.0"},
                                                    {"fire", "Button bFire | Fire"},
                                                    {"wrapped", "MoveForward"}};
    CHECK(movementInputAction("MoveForward", retail) == "forward");
    CHECK(buttonInputAction("Jump", retail) == "jump");
    CHECK(buttonInputAction(" fire ", retail) == "fire");
    CHECK(movementInputAction("Wrapped", retail).empty());
    CHECK(movementInputAction("MoveForward | Jump", retail).empty());
    CHECK(buttonInputAction("Button bFire | Fire", retail).empty());
    CHECK(movementInputAction("Axis aLookUp Speed=-100.0", retail) == "look_down");
    CHECK(exactInputAction("Axis aUp Speed=+300 | Jump", aliases, expressions).empty());
    CHECK(exactInputAction("Jump | Axis aUp Speed=+300 |", aliases, expressions).empty());
    CHECK(exactInputAction("MOVE", aliases, expressions).empty());
    CHECK(exactInputAction("Jump | Unknown", aliases, expressions).empty());
    CHECK(exactInputAction("", aliases, expressions).empty());
    CHECK(movementInputAction("Axis aBaseY Speed=+300", aliases) == "forward");
    CHECK(movementInputAction("Axis aBaseY Speed=-300", aliases) == "back");
    CHECK(movementInputAction("Axis aStrafe Speed=300", aliases) == "right");
    CHECK(movementInputAction("Axis aStrafe Speed=-300", aliases) == "left");
    CHECK(movementInputAction("Axis aBaseX Speed=150", aliases) == "turn_right");
    CHECK(movementInputAction("Axis aBaseX Speed=-150", aliases) == "turn_left");
    CHECK(movementInputAction("Axis aBaseY Speed=150", aliases).empty());
    CHECK(movementInputAction("Axis aLookUp Speed=150", aliases).empty());
    CHECK(movementInputAction("Axis aBaseY Speed=300 | Jump", aliases).empty());
    CHECK(movementInputAction("Move", aliases).empty());
    CHECK(buttonInputAction("Button bFire | Fire", aliases) == "fire");
    CHECK(buttonInputAction("Fire | Button bFire", aliases) == "fire");
    CHECK(buttonInputAction("Fire", aliases).empty());
    CHECK(buttonInputAction("Button bFire", aliases).empty());
    CHECK(buttonInputAction("Button bFire | Fire | Jump", aliases).empty());
    CHECK(buttonInputAction("Jump | Button bExtra1", aliases).empty());
    CHECK(buttonInputAction("Button bDuck", aliases).empty());
    CHECK(buttonInputAction("Button bFire | Fire", {{"fire", "Unknown"}}).empty());
    CHECK(movementInputAction("Axis aLookUp Speed=100", aliases) == "look_up");
    CHECK(movementInputAction("Axis aLookUp Speed=-100", aliases) == "look_down");
    CHECK(movementInputAction("Axis aLookUp Speed=300", aliases).empty());
    CHECK(buttonInputAction("Button bExtra1 | Axis aUp Speed=+300 | Jump", aliases) == "jump");
    CHECK(buttonInputAction("Button bDuck | Axis aUp Speed=-300", aliases) == "duck");
    CHECK(buttonInputAction("Button bDuck | Axis aUp Speed=300", aliases).empty());
    CHECK(buttonInputAction("Button bExtra1 | Axis aUp Speed=150 | Jump", aliases).empty());

    const std::filesystem::path folder = tmp / "Config";
    std::filesystem::create_directories(folder);
    std::ofstream(folder / "User.ini", std::ios::binary) << "[Engine.HUD]\r\nHudMode=1\r\nCrosshair=0\r\n\r\n"
                                                            "[Engine.Input]\r\nF5=QuickLoad\r\n";
    PackageSet set;
    Vm vm(set);
    vm.setConfigFolder(folder);
    vm.saveSetting("User", "Engine.HUD", "Crosshair", "2");
    vm.saveSetting("User", "engine.hud", "bDisplaySubtitles", "True");
    CHECK(vm.saveSetting("User", "Engine.Input", "F6", "QuickSave"));
    vm.saveSetting("User", "Engine.PlayerPawn", "MouseSensitivity", "5.000000");
    std::ifstream in(folder / "User.ini", std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(text == "[Engine.HUD]\r\nHudMode=1\r\nCrosshair=2\r\nbDisplaySubtitles=True\r\n\r\n"
                  "[Engine.Input]\r\nF5=QuickLoad\r\nF6=QuickSave\r\n\r\n"
                  "[Engine.PlayerPawn]\r\nMouseSensitivity=5.000000\r\n");
    Vm next(set);
    next.setConfigFolder(folder);
    const std::string *crosshair = next.configSetting("Engine.HUD", "Crosshair");
    CHECK(crosshair && *crosshair == "2");
    in.close();
    std::ofstream(folder / "User.ini", std::ios::binary | std::ios::app) << "; external edit\r\n";
    CHECK(!next.saveSetting("User", "Engine.HUD", "Crosshair", "3"));
    CHECK(!vm.saveSetting("User", "Engine.HUD", "Crosshair", "4"));
    CHECK(*next.configSetting("Engine.HUD", "Crosshair") == "2");
    std::ifstream changed(folder / "User.ini", std::ios::binary);
    const std::string external((std::istreambuf_iterator<char>(changed)), std::istreambuf_iterator<char>());
    CHECK(external == text + "; external edit\r\n");
    changed.close();
    CHECK(nativeInputSetting(next, "F5") == std::optional<std::string>("QuickLoad"));
    CHECK(!nativeInputSetting(next, "F7").has_value());
    const auto emptyFolder = folder / "empty-binding";
    std::filesystem::create_directories(emptyFolder);
    Vm emptyBinding(set);
    emptyBinding.setConfigFolder(emptyFolder);
    CHECK(!nativeInputSetting(emptyBinding, "W").has_value());
    CHECK(emptyBinding.saveSetting("User", "Engine.Input", "W", ""));
    CHECK(nativeInputSetting(emptyBinding, "w") == std::optional<std::string>(""));
    Vm reopened(set);
    reopened.setConfigFolder(emptyFolder);
    CHECK(nativeInputSetting(reopened, "W") == std::optional<std::string>(""));
    CHECK(!nativeInputSetting(reopened, "A").has_value());
    std::map<std::string, std::string> local;
    CHECK(reopened.localInputSettings(local));
    CHECK(local.size() == 1);
    CHECK(local.count("w") == 1);
    CHECK(local.at("w").empty());
    std::map<std::string, Vm::InputEntry> effective;
    CHECK(reopened.effectiveInputSettings(effective));
    CHECK(effective.count("w") == 1);
    CHECK(effective.at("w").local);
    CHECK(effective.at("w").value.empty());
    CHECK(effective.at("w").source == emptyFolder / "User.ini");
    reopened.setConfig("Engine.Input", "W", "Live");
    CHECK(reopened.effectiveInputSettings(effective));
    CHECK(effective.at("w").value == "Live");
    CHECK(!effective.at("w").local);
    CHECK(effective.at("w").source.empty());
    std::ofstream(emptyFolder / "User.ini", std::ios::binary | std::ios::app) << "w=Other\r\n";
    CHECK(!reopened.localInputSettings(local));
    Vm duplicate(set);
    duplicate.setConfigFolder(emptyFolder);
    CHECK(!duplicate.localInputSettings(local));
    CHECK(local.size() == 1 && local.at("w").empty());
    std::ofstream(emptyFolder / "User.ini", std::ios::binary)
        << "[Engine.Input]\r\nW=\r\n[engine.input]\r\nA=Other\r\n";
    Vm duplicateSection(set);
    duplicateSection.setConfigFolder(emptyFolder);
    CHECK(!duplicateSection.localInputSettings(local));
    const auto safeFolder = folder / "safe-write";
    Vm safe(set);
    safe.setConfigFolder(safeFolder);
    CHECK(safe.saveSetting("User", "Engine.Input", "W", "Jump"));
    CHECK(!safe.saveSetting("User", "Engine.Input", "W", "Fire\nA=Jump"));
    CHECK(!safe.saveSetting("User", "Engine.Input", "W", std::string("Fire\0Jump", 9)));
    CHECK(!safe.saveSetting("User", "Engine.Input", "W=A", "Fire"));
    CHECK(!safe.saveSetting("User", "Engine.Input]", "W", "Fire"));
    CHECK(!safe.saveSetting("User", "Engine.Input", "W", "Fire "));
    CHECK(nativeInputSetting(safe, "W") == std::optional<std::string>("Jump"));
    Vm safeReopened(set);
    safeReopened.setConfigFolder(safeFolder);
    CHECK(nativeInputSetting(safeReopened, "W") == std::optional<std::string>("Jump"));
    CHECK(!nativeInputSetting(safeReopened, "A").has_value());
    const auto binaryFolder = folder / "binary-write";
    std::filesystem::create_directories(binaryFolder);
    std::ofstream(binaryFolder / "User.ini", std::ios::binary).write("x\0y", 3);
    Vm binary(set);
    binary.setConfigFolder(binaryFolder);
    CHECK(!binary.saveSetting("User", "Engine.Input", "W", "Jump"));
    CHECK(std::filesystem::file_size(binaryFolder / "User.ini") == 3);
    const auto transactionFolder = folder / "transaction";
    std::filesystem::create_directories(transactionFolder);
    std::ofstream(transactionFolder / "User.ini")
        << "[Engine.Input]\nW=Jump\nA=\nF=Other\nAliases[0]=(Command=\"Jump\",Alias=Hop)\n";
    Vm transaction(set);
    transaction.setConfigFolder(transactionFolder);
    std::map<std::string, Vm::InputEntry> expectedInput;
    CHECK(transaction.effectiveInputSettings(expectedInput));
    auto stale = expectedInput;
    stale.at("w").value = "Other";
    CHECK(!transaction.compareAndWriteInputSettings(stale, {{"w", ""}}));
    CHECK(!transaction.compareAndWriteInputSettings(expectedInput, {{"w", ""}, {"z", "Jump"}}));
    CHECK(transaction.compareAndWriteInputSettings(expectedInput, {{"w", ""}, {"a", "Jump"}}));
    Vm transactionReopened(set);
    transactionReopened.setConfigFolder(transactionFolder);
    std::map<std::string, std::string> persisted;
    CHECK(transactionReopened.localInputSettings(persisted));
    CHECK(persisted.at("w").empty());
    CHECK(persisted.at("a") == "Jump");
    CHECK(persisted.at("f") == "Other");
    CHECK(!transaction.compareAndWriteInputSettings(expectedInput, {{"w", "Jump"}}));
    std::map<std::string, Vm::InputEntry> acknowledged;
    CHECK(transaction.effectiveInputSettings(acknowledged));
    CHECK(acknowledged.at("w").local && acknowledged.at("w").value.empty());
    CHECK(acknowledged.at("a").local && acknowledged.at("a").value == "Jump");
    CHECK(transaction.compareAndWriteInputSettings(acknowledged, {{"w", "Jump"}, {"a", ""}}));
    CHECK(transaction.effectiveInputSettings(acknowledged));
    CHECK(acknowledged.at("w").local && acknowledged.at("w").value == "Jump");
    // A value the running game set is written over too, and then is the file's.
    transaction.setConfig("Engine.Input", "W", "Jump");
    CHECK(transaction.effectiveInputSettings(acknowledged));
    CHECK(!acknowledged.at("w").local);
    CHECK(!transaction.compareAndWriteInputSettings(acknowledged, {{"aliases[0]", "Hop"}}));
    CHECK(transaction.compareAndWriteInputSettings(acknowledged, {{"w", ""}}));
    CHECK(transaction.effectiveInputSettings(acknowledged));
    CHECK(acknowledged.at("w").local && acknowledged.at("w").value.empty());
    const auto rollbackFolder = folder / "rollback";
    std::filesystem::create_directories(rollbackFolder);
    const std::string originalBytes = "; retained comment\n[Engine.Input]\nW=Jump\nA=\n";
    const auto rollbackFile = rollbackFolder / "User.ini";
    std::ofstream(rollbackFile, std::ios::binary) << originalBytes;
    Vm reversible(set);
    reversible.setConfigFolder(rollbackFolder);
    std::map<std::string, Vm::InputEntry> before;
    CHECK(reversible.effectiveInputSettings(before));
    CHECK(reversible.beginInputTransaction(before, {{"w", ""}, {"a", "Jump"}}));
    CHECK(!reversible.beginInputTransaction(before, {{"w", "Jump"}}));
    CHECK(reversible.rollbackInputTransaction());
    std::ifstream restoredFile(rollbackFile, std::ios::binary);
    const std::string restoredBytes((std::istreambuf_iterator<char>(restoredFile)), {});
    CHECK(restoredBytes == originalBytes);
    restoredFile.close();
    std::map<std::string, Vm::InputEntry> restored;
    CHECK(reversible.effectiveInputSettings(restored));
    CHECK(restored == before);
    CHECK(!reversible.rollbackInputTransaction());
    CHECK(reversible.beginInputTransaction(before, {{"w", ""}}));
    std::ofstream(rollbackFile, std::ios::binary | std::ios::app) << "; external\n";
    CHECK(!reversible.rollbackInputTransaction());
    CHECK(reversible.inputTransactionPending());
    CHECK(!reversible.verifyInputTransaction());
    CHECK(!reversible.commitInputTransaction());
    CHECK(reversible.inputTransactionPending());
    CHECK(!reversible.rollbackInputTransaction());
    const auto commitFolder = folder / "commit-transaction";
    std::filesystem::create_directories(commitFolder);
    std::ofstream(commitFolder / "User.ini", std::ios::binary) << originalBytes;
    Vm committed(set);
    committed.setConfigFolder(commitFolder);
    CHECK(committed.effectiveInputSettings(before));
    CHECK(committed.beginInputTransaction(before, {{"w", ""}}));
    CHECK(committed.inputTransactionPending());
    CHECK(committed.verifyInputTransaction());
    CHECK(committed.commitInputTransaction());
    CHECK(!committed.inputTransactionPending());
    CHECK(!committed.rollbackInputTransaction());
    Vm nowhere(set);
    CHECK(!nowhere.saveSetting("User", "Engine.HUD", "Crosshair", "3")); // no folder: nothing written
    CHECK(!nowhere.configSetting("Engine.HUD", "Crosshair"));
    nowhere.setConfigFolder(folder / "User.ini"); // A file cannot be a config directory.
    CHECK(!nowhere.saveSetting("User", "Engine.Input", "F6", "Other"));
    CHECK(!nowhere.configSetting("Engine.Input", "F6"));
    const auto blocked = folder / "blocked";
    std::filesystem::create_directories(blocked / "User.ini");
    nowhere.setConfigFolder(blocked);
    CHECK(!nowhere.saveSetting("User", "Engine.Input", "F6", "Other"));
    CHECK(std::filesystem::is_directory(blocked / "User.ini"));
    CHECK(!nowhere.configSetting("Engine.Input", "F6"));
}
void testResumeDiscovery(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp);
    auto fixture = [&](const char *name, const char *magic) {
        std::ofstream out(tmp / name, std::ios::binary);
        out.write(magic, 8);
        auto string = [&](const std::string &value) {
            const int32_t size = static_cast<int32_t>(value.size());
            out.write(reinterpret_cast<const char *>(&size), 4);
            out.write(value.data(), size);
        };
        string("FixtureMap");
        string("Fixture save");
        const int64_t time = 1700000000;
        out.write(reinterpret_cast<const char *>(&time), 8);
    };
    fixture("older.dsa", "RLVSAVE2");
    fixture("newer.dss", "RLVSAVE4");
    fixture("future.dsa", "RLVSAVE9");
    fixture("ignored.txt", "RLVSAVE4");
    std::ofstream(tmp / "broken.dsa") << "RLVSAVE4";
    const auto now = std::filesystem::file_time_type::clock::now();
    std::filesystem::last_write_time(tmp / "older.dsa", now - std::chrono::hours(1));
    std::filesystem::last_write_time(tmp / "newer.dss", now);
    const auto saves = ScriptLevel::localResumeSaves(tmp);
    CHECK(saves.size() == 2);
    if (saves.size() == 2) {
        CHECK(saves[0].file.filename() == "newer.dss");
        CHECK(saves[1].file.filename() == "older.dsa");
        CHECK(saves[0].description == "Fixture save");
    }
    CHECK(ScriptLevel::localResumeSaves(tmp / "missing").empty());
}
} // namespace

static const reluva::test::Suite kSuite("unreal.unit.script",
                                        {
                                            {"script", [](const std::filesystem::path &) { testScript(); }},
                                            {"vm", [](const std::filesystem::path &) { testVm(); }},
                                            {"resume discovery", testResumeDiscovery},
                                            {"settings", [](const std::filesystem::path &tmp) { testSettings(tmp); }},
                                        });
