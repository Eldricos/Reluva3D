// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
function lst(%s) { %r = ""; for (%i = 0; %i < %s.getCount(); %i++) %r = %r SPC %s.getObject(%i).getName(); echo(%s.getCount() @ ":" @ %r); }
function ScriptObject::onAdd(%this) { echo("SO add " @ %this.getName() SPC %this.x); }
function ScriptObject::onRemove(%this) { echo("SO remove " @ %this.getName()); }
function Cls::onAdd(%this) { echo("Cls add " @ %this.x); }
function Cls::hello(%this, %a) { echo("Cls hello " @ %a @ " " @ %this.getName()); return 1; }
function Sup::hello(%this, %a) { echo("Sup hello " @ %a); return 2; }
function Sup::sup(%this) { echo("sup"); }
function Nam::hello(%this, %a) { echo("Nam hello"); Parent::hello(%this, %a); }
function ScriptObject::onAdd(%this) { echo("add " @ (%this $= %this.getId()) SPC %this.getName() SPC isObject(%this) SPC %this.getGroup().getName()); }
function ScriptObject::onRemove(%this) { echo("remove " @ (%this $= %this.getId()) SPC %this.getName() SPC isObject(%this) SPC %this.v); }
function T::who(%this) { echo("who " @ (%this $= %this.getId()) SPC (%this $= "Bob")); return %this; }
function SimSet::onAdd(%this) { echo("set add"); }
function SimGroup::onAdd(%this) { echo("group add"); }
function SimObject::onAdd(%this) { echo("obj add"); }
function SimSet::extra(%this, %a) { echo("extra " @ %a SPC %this.getCount()); return 5; }
function errl() { missing1(); if (1) missing2(); for (%i = 0; %i < 1; %i++) { missing3(); } return missing4(); }

function Ns::m(%this) { missing5(); %this.nomethod(1); nosuchobj.go(); }
echo("== 0");
echo(One.getId() == $a, One.getName(), " ", One.getClassName(), " ", $a.nothing, "|", isObject(One), isObject("one"), isObject($a), isObject(0), isObject(""), isObject("nope"), isObject(-1));
echo("== 1");
echo(One @ "", " ", One.name, " ", One.className, " ", One.class, " ", One.internalName, " ", One.canSaveDynamicFields);
echo("== 2");
Nope.x = 5; echo(Nope.x, "|"); Nope.f(1); "".x = 1; 12345.f(); 12345.x = 1; echo(12345.x);
echo("== 3");
One.x++; echo(One.x); One.x += 2.5; echo(One.x); One.x = 1 / 3; echo(One.x, " ", One.x * 3 == 1); One.X = 9; echo(One.x); One.n = 16777217; echo(One.n + 0, " ", One.n | 0);
echo("== 4");
One.f(1); One.nomethod(); ScriptObject::hello(One, 1); Cls::hello(One, 5);
echo("== 5");
echo(Nam.isMethod("hello"), Nam.isMethod("sup"), Nam.isMethod("zip"), Nam.isMethod("getName"), Nam.isMemberOfClass("SimObject"), Nam.isMemberOfClass("Cls"), Nam.isMemberOfClass("ScriptObject"));
echo("== 6");
new ScriptObject(One) { x = "second"; }; echo(One.x, " ", $a.x, " ", One.getId() == $a); One.delete(); echo(isObject(One), " ", One.x); One.delete(); echo(isObject(One));
echo("== 7");
$s = new SimSet(S1); $g = new SimGroup(G1) { new ScriptObject(A1); new ScriptObject(A2) { x = 2; }; new SimSet(A3); }; lst(G1); lst(S1); echo(A1.getGroup() == $g, G1.isMember(A1), G1.getClassName());
echo("== 8");
S1.add(A1); S1.add(A2, A3); lst(S1); S1.add(A1); lst(S1); S1.remove(A1); lst(S1); S1.bringToFront(A3); lst(S1); S1.pushToBack(A3); lst(S1); S1.add(A1); S1.reorderChild(A1, A2); lst(S1); S1.reorderChild(A2, A3); lst(S1);
echo("== 9");
echo(S1.getObject(9), " ", S1.getObject(-1)); S1.add(nope); S1.remove(nope); S1.clear(); lst(S1); lst(G1); G1.remove(A1); lst(G1); echo(isObject(A1), A1.getGroup(), " ", A1.getGroup().getName()); G1.add(A1); lst(G1);
echo("== 10");
S1.add(A1); S1.add(A2); A1.delete(); lst(S1); lst(G1); $g.delete(); echo(isObject(A2), isObject(A3), isObject(G1)); lst(S1); S1.delete();
echo("== 11");
$instantGroup = 0; $g = new SimGroup(IG); $instantGroup = IG; $o = new ScriptObject(M2); echo($o.getGroup().getName()); $instantGroup = 0; $o2 = new ScriptObject(M3); echo($o2.getGroup().getName()); IG.delete(); M3.delete(); echo($instantGroup);
echo("== 12");
$o = new Nonsense(X); echo("[" @ $o @ "]", isObject(X)); $o = new ScriptObject("a b"); echo($o.getName(), isObject("a b")); $o.delete(); $o = new ScriptObject("5"); echo($o.getName() @ "|" @ isObject(5)); $o.delete();
echo("== 13");
echo(new ScriptObject(In) { a = new ScriptObject(In2); }.getName()); echo(In.a == In2.getId(), " ", In2.getGroup() == In.getGroup()); In.delete(); In2.delete();
echo("== 14");
Nam.delete(); $x = new SimObject(SO); echo(SO.getClassName()); SO.delete(); $x = new SimDataBlock(DB); echo($x == 0, isObject(DB)); datablock SimDataBlock(DB2) { x = 1; }; echo(DB2.x, " ", DB2.getClassName(), " ", DB2.getName()); datablock SimDataBlock(DB2) { x = 2; }; echo(DB2.x);
echo("== 15");
%o = new ScriptObject(ZZ) { v = 1; }; %o.a.b = 1; %o.a = ZZ; %o.a.a.a.v = 7; echo(%o.v, ZZ.a.a.v); eval("ZZ.v = 8;"); echo(ZZ.v); call("lst", new SimSet()); %o.call("x"); %o.delete();
echo("== 16");
new ScriptObject(Bob) { class = T; v = 1; }; echo(Bob.who() $= "Bob"); Bob.getId().who(); "bob".who(); T::who(Bob); $x = "Bob"; $x.who(); (Bob.getId() @ " x").who(); (Bob.getId() @ ".5").who();
echo("== 17");
echo((Bob.getId() @ " x").v, "|", ("0" @ Bob.getId()).v, "|", (" " @ Bob.getId()).v, "|", (Bob.getId() @ "").v, "|", isObject(Bob.getId() @ " x"), isObject("0" @ Bob.getId()));
echo("== 18");
new SimGroup(GG) { new ScriptObject(c1) { v = 1; }; new ScriptObject(c2) { v = 2; }; new SimGroup(GH) { new ScriptObject(c3) { v = 3; }; }; }; GG.extra(1); GG.delete();
echo("== 19");
$s = new SimSet(); $s.extra(2); $o = new ScriptObject(so) { v = 1; }; $s.add($o); $s.x = 5; echo($s.x); $s.delete(); echo(isObject($o)); $o.delete(); $o = new SimObject(); $o.delete();
echo("== 20");
function Bob::onlyBob(%this) { echo("onlyBob"); } Bob.onlyBob(); echo(Bob.isMethod("onlyBob")); function T::late(%this) { echo("late"); } Bob.late(); T::late(); Bob.delete();
echo("== 21");
$s = new SimSet(); for (%i = 0; %i < 5; %i++) $s.add(new ScriptObject("n" @ %i)); $s.remove(n1); %r = ""; for (%i = 0; %i < $s.getCount(); %i++) %r = %r SPC $s.getObject(%i).getName(); echo(%r); $s.remove(n0, n4); %r = ""; for (%i = 0; %i < $s.getCount(); %i++) %r = %r SPC $s.getObject(%i).getName(); echo(%r); while ($s.getCount()) { echo($s.getCount()); $s.getObject(0).delete(); } n1.delete(); n0.delete(); n4.delete();
echo("== 22");
$s = new SimSet(); $s.add(); $s.remove(); $s.getObject(); $s.getCount(1); $s.delete(1); echo(isObject($s)); $s.delete();
echo("== 23");
new ScriptObject(Bob) { v = 5; v = 6; w = Bob.v; }; echo(Bob.v, Bob.w); $f = "v"; echo(Bob.getFieldValue($f)); Bob.setFieldValue("k", "z"); echo(Bob.k); Bob.v[3] = "arr"; echo(Bob.v3, Bob.v[3], Bob.getFieldValue("v3")); Bob.delete();
echo("== 24");
echo($o.x = 5); $o = new ScriptObject(); echo($o.x = 5, $o.x); echo($o.y++, $o.y); $o.z = "a" @ ($o.w = 3); echo($o.z, $o.w); $o.x = ""; echo("[" @ $o.x @ "]"); $o.b |= 6; echo($o.b); $o.delete();
echo("== 25");
%a[0] = "zero"; %a[1] = "one"; for (%i = 0; %i < 3; %i++) echo(%a[%i] @ "."); $arr[%i] = 5; echo($arr3, $arr[3], $arr[2 + 1], $arr["3"]); $m[1, "b"] = 2; echo($m1_b);
echo("== 26");
function defl(%a, %b) { if (%b $= "") %b = "def"; echo(%a, %b); } defl(1); defl(1, 2); defl(1, ""); defl(1, 0);
echo("== 27");
function recu(%n) { %l = %n; if (%n > 0) recu(%n - 1); echo(%l); } recu(3); function early(%a) { while (true) { if (%a++ > 3) return %a; } } echo(early(0)); echo(early(10));
echo("== 28");
function nest() { for (%i = 0; %i < 3; %i++) { switch (%i) { case 1: continue; } for (%j = 0; %j < 3; %j++) { if (%j == 1) break; echo(%i @ %j); } } } nest();
echo("== 29");
echo((1 ? "a" : "b") @ (0 ? "a" : "b"), 1 ? 2 : 3, "" ? 1 : 2, "0.0" ? 1 : 2, "a" ? 1 : 2); echo(1 == 1 && 2 == 2 || 0, 0 && nofn(), 1 || nofn());
echo("== 30");
echo(getWord("x y z", 1.9), getWord("x y z", "1"), getSubStr("abcdef", "1.5", 2.7)); echo(strlen(12), strlen(-1.50)); echo("a" @ 1/3 @ "b"); echo(10 / 4, 10 % 4, 10.7 % 4, -10 % 4, 10 / 5);
echo("== 31");
setRandomSeed(-5); for (%i = 0; %i < 4; %i++) echo(getRandomSeed(), " ", getRandom(1000)); setRandomSeed(2147483646); for (%i = 0; %i < 4; %i++) echo(getRandomSeed(), " ", getRandom(1000)); setRandomSeed(2147483647); for (%i = 0; %i < 3; %i++) echo(getRandomSeed(), " ", getRandom(1000), " ", getRandom());
echo("== 32");
setRandomSeed(123456789); for (%i = 0; %i < 6; %i++) echo(getRandomSeed(), " ", getRandom(1, 6), " ", getRandom()); echo(getRandom(0, 0), getRandom(5, 5), " ", getRandom(-10, -5), " ", getRandom(3000000000), " ", getRandom(1, 2, 3)); setRandomSeed(); echo(getRandomSeed() > 0);
echo("== 33");
$tb::a = 1; $tb::sub::b = 2; export("$tb::*"); deleteVariables("$tb::a"); echo($tb::a, "|", $tb::sub::b); deleteVariables("$tb*"); echo($tb::sub::b, "|"); $ea[1] = "x"; $eb = "y"; export("$e?"); export("$ea*"); export("$EA*");
echo("== 34");
$ex = "a"; eval("$ex = $ex @ \"b\"; function evg(%x) { return %x @ $ex; }"); echo(evg(1)); eval("if ("); eval(""); eval("$ex = 'tag';"); echo("[" @ $ex @ "]"); eval("new ScriptObject(ev1) { v = 1; };"); echo(ev1.v); ev1.delete(); eval("missingfn();"); eval("function badline() {\n\n missingfn(); }"); badline();
echo("== 35");
echo(strlen()); setModPaths(getModPaths()); echo(isFile(expandFilename("./pre.cs"))); echo(fileBase("~/x/y.cs"), expandFilename("ghost_hunter/../a"), expandFilename("/a"), expandFilename("./"));
echo("== 36");
errl(); new ScriptObject(Q) { class = Ns; }; Q.m(); Q.delete();
echo("== 37");
new ScriptObject(XX) { class = XX; }; XX.zz(); XX.delete(); echo("a"); new ScriptObject(XY) { class = XZ; superClass = XZ; }; XY.zz(); XY.delete();
echo("== 38");
new ScriptObject(ZQ) { class = SimSet; }; ZQ.zz(); echo(ZQ.getCount()); ZQ.delete();
echo("== 39");
new ScriptObject(ScriptObject); ScriptObject.zz(); ScriptObject.delete();
echo("== 40");
new ScriptObject(A1) { class = B1; }; new ScriptObject(A2) { class = B1; superClass = C1; }; A2.zz(); A1.delete(); A2.delete(); new ScriptObject(A3) { class = B1; superClass = C1; }; A3.zz(); A3.delete();
