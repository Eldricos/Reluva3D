// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
function none() { }
function one(%a) { echo("one " @ %a); return %a; }
function two(%a, %b) { echo("two " @ %a @ "," @ %b); return %b; }
function locals() { %x = 5; inner(); echo("x " @ %x); }
function inner() { echo("inner [" @ %x @ "]"); %x = 6; }
function fact(%n) { if (%n < 2) return 1; return %n * fact(%n - 1); }
function noReturn(%a) { %b = %a + 1; }
function one(%a) { echo("one", %a); return %a; }
function r1() { one(3); } function r2() { one(3); %x = 5; } function r3() { one(3); %x = "t"; } function r4() { %x = "t" @ "u"; } function r5() { if (one(4)) %y = 1; } function r6() { one(3); echo("z"); } function r7() { strlen("abc"); } function r8() { %x = strlen("abc") + 1; } function r9() { } function ra() { %x.y = 5; } function rb() { one(3); r9(); } function rc() { one(3); one(""); } function rd() { return; } function re() { one(5); return; }
function a() {
 f1();
}
missing1();

missing2();
function b() {
 f2();
 f3();
}
missing3(); function c() { return 1; }
missing4(); a(); b();
echo("== 0");
echo(ret1() + ret2());
echo("== 1");
function ret1() { return 1.5; } function ret2() { return 2 > 1; } echo(ret1() + ret2(), ret1() @ ret2());
echo("== 2");
echo(ret1()); echo(ret2()); echo(ret1() + 1);
echo("== 3");
echo(ret1() @ ret2());
echo("== 4");
switch (3) { case 1: echo("1"); case 3: echo("3"); default: echo("d"); }
echo("== 5");
switch$ ("Ab") { case "ab": echo("ab"); default: echo("d"); }
echo("== 6");
for (%i = 0; %i < 5; %i++) { if (%i == 1) continue; if (%i == 3) break; echo("i" @ %i); } echo(%i);
echo("== 7");
%n = 3; while (%n) { echo(%n); %n--; }
echo("== 8");
echo("n is " @ %n @ "."); %n = 5;
echo("== 9");
$a = 1; $a = $a - $a; echo(-$a); $n = 0 / 0; echo(!$n, $n <= 1, $n >= 1, $n && 1, $n + 1, " ", -$n, " ", $n $= $n); if ($n) echo("yes"); else echo("no");
echo("== 10");
echo(call("strlen", "abc")); echo(call("echo", "x")); echo(call("one")); echo("[" @ call("strlen") @ "]");
echo("== 11");
echo(strlen(1.50), strlen(1/3)); one(); two(1, 2, 3, 4);
echo("== 12");
echo(eval("1 + 1;")); echo("[" @ eval("%x = 5; %y = 6;") @ "]"); echo("[" @ eval("one(3);") @ "]"); echo("[" @ eval("function evf() { return 1; }") @ "]"); echo(evf());
echo("== 13");
echo("[" @ exec("ghost_hunter/t/nosuch.cs") @ "]"); echo("[" @ exec("ghost_hunter/t/pre.cs") @ "]");
echo("== 14");
function pk() { echo("base"); return "b"; } package PA { function pk() { echo("PA"); return "a" @ Parent::pk(); } }; package PB { function pk() { echo("PB"); return "c" @ Parent::pk(); } function onlyB() { echo("onlyB"); } };
echo("== 15");
echo(pk()); activatePackage(PA); echo(pk()); activatePackage(PB); echo(pk()); onlyB(); deactivatePackage(PA); echo(pk()); onlyB(); deactivatePackage(PB); echo(pk());
echo("== 16");
activatePackage(PB); echo(pk()); activatePackage(PB); echo(pk()); activatePackage(Nosuch); deactivatePackage(Nosuch); deactivatePackage(PB); echo(isPackage(PA), isPackage(Nosuch)); echo(pk());
echo("== 17");
function pk() { echo("base2"); return "b2"; } echo(pk()); activatePackage(PA); function pk() { echo("base3"); } echo(pk()); deactivatePackage(PA); echo(pk());
echo("== 18");
package PC { function strlen(%a) { return "len" @ Parent::strlen(%a); } function neu() { Parent::neu(); return 1; } }; activatePackage(PC); echo(strlen("abc")); echo(neu()); deactivatePackage(PC); echo(strlen("abc")); echo(neu());
echo("== 19");
package PD { function emp() { } }; function emp() { return "e"; } echo(emp()); activatePackage(PD); echo("[" @ emp() @ "]"); deactivatePackage(PD); function emp() { } echo("[" @ emp() @ "]");
echo("== 20");
Parent::one(1); function pp() { return Parent::pp(); } echo("[" @ pp() @ "]");
echo("== 21");
error("e", 1); warn("w", 2); echo("a", 1.5, "b"); echo(1 / 3, " ", 2 > 1);
echo("== 22");
echo(getSubStr(12345, 1, 2)); echo(getWord(1 SPC 2, 1) + 1); echo("abc" < "abd", "abc" < 1);
echo("== 23");
$A::b = 5; echo($a::B); echo($A::b $= "5"); $v = "A::b"; echo($v);
echo("== 24");
deleteVariables("$A::*"); echo("[" @ $A::b @ "]"); $ab1 = 1; $ab2 = 2; $b = 3; export("$ab*"); deleteVariables("$ab*"); echo($ab1, $b);
echo("== 25");
echo("[" @ r1() @ "][" @ r2() @ "][" @ r3() @ "][" @ r4() @ "][" @ r5() @ "][" @ r6() @ "][" @ r7() @ "][" @ r8() @ "][" @ r9() @ "][" @ ra() @ "][" @ rb() @ "][" @ rc() @ "][" @ rd() @ "][" @ re() @ "]");
echo("== 26");
echo(call("r1"), "|", call("r4"), "|", eval("$z = \"ab\";"), "|", eval("$z = \"ab\" @ 1;"), "|", eval("r1(); return 7;"), "|", eval("return;"));
echo("== 27");
$a = 0xFFFFFFFF; echo($a >> 1, " ", $a >> 31, " ", $a % 10, " ", $a / 2, " ", $a > 0, " ", $a << 1, " ", 0xFFFFFFFF >> 1, " ", 0xFFFFFFFF % 10); echo(-7 % 3, " ", 7 % -3); $o = new ScriptObject(); $o.a = 0xFFFFFFFF; echo($o.a, " ", $o.a >> 1); $o.a |= 0; echo($o.a); $o.delete();
echo("== 28");
echo(5 % 0); echo("alive");
echo("== 29");
echo(5 / 0, " ", -5 / 0, " ", (5 / 0) | 0, " ", 5 % 0.5);
echo("== 30");
new SimSet(ZA) { class = K; }; ZA.go(1); echo(ZA.class); ZA.delete(); new SimGroup(ZB) { internalName = "in"; canSave = 1; }; echo(ZB.internalName, ZB.canSave, ZB.getInternalName()); ZB.setInternalName("x"); echo(ZB.internalName, ZB.getInternalName()); ZB.delete();
echo("== 31");
echo(expandEscape("\x01\x02\x03\x08\x0e\x0f\x10\x11\x12\x1b\x1f\x7f\x80\xe9 ")); $q = expandEscape("\xe9\xff"); echo(strlen($q)); echo(collapseEscape("a\\c1\\xe9\\q\\"));
echo("== 32");
$i = 3; $t1 = "3"; $t2 = 1.5; $t3 = "1.5"; $t4 = 1e10; $t5 = -1; $t6 = "a" @ 1; export("$t?"); $t7 = strlen("abc"); $t8 = mSqrt(4); $t9 = mSqrt(4) + 1; export("$t?"); 
echo("== 33");
while (%zz++ < 3) one(%zz); $w = "5 apples"; echo($w + 1, " ", $w * 2, " ", -$w, " ", !$w); echo("10" == 10.0, "abc" == 0, "" == 0, "1e1" == 10);
echo("== 34");
setRandomSeed(7); echo(getRandom("a"), " ", getRandom(1, "5"), " ", getRandom(2147483647), " ", getRandom(10, 1), " ", getRandom(-1, 1), " ", getRandom(0, 1)); echo(getWord("a b c", "x"), getWord("a b c", 1.7), getWord("a b c", "1 2"));
echo("== 35");
echo(1);
