// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
function mk(%n, %t) { %o = new FileObject(); %o.openForWrite(%n); %o.writeLine(%t); %o.close(); %o.delete(); }
echo("== 0");
mk("ghost_hunter/t/e1.cs", "// only"); echo("[" @ exec("ghost_hunter/t/e1.cs") @ "]");
echo("== 1");
mk("ghost_hunter/t/e2.cs", ""); echo("[" @ exec("ghost_hunter/t/e2.cs") @ "]");
echo("== 2");
%o = new FileObject(); %o.openForWrite("ghost_hunter/t/e4.cs"); %o.close(); %o.delete(); echo("[" @ exec("ghost_hunter/t/e4.cs") @ "]");
echo("== 3");
echo("[" @ exec("ghost_hunter/t/sub") @ "]", "[" @ exec("a.b/c") @ "]"); mk("ghost_hunter/t/e5.gui", "echo(5);"); echo(exec("ghost_hunter/t/e5.gui")); mk("ghost_hunter/t/e6.txt", "echo(6);"); echo(exec("ghost_hunter/t/e6.txt"));
echo("== 4");
mk("ghost_hunter/t/e7.cs", "return 9;"); echo(exec("ghost_hunter/t/e7.cs")); mk("ghost_hunter/t/new/dir/e8.cs", "echo(8);"); echo(exec("ghost_hunter/t/new/dir/e8.cs"));
echo("== 5");
$w0 = "a"; mk("ghost_hunter/t/w.cs", "%q = 5; $w0 = %p; function wf() { return %q; }"); function cx() { %p = "pp"; exec("ghost_hunter/t/w.cs"); return %q; } echo(cx(), $w0, "[" @ wf() @ "]");
echo("== 6");
eval("%evq = 4;"); echo(%evq); function ev2() { eval("%z = 3;"); return %z; } echo(ev2());
echo("== 7");
new ScriptObject(AA) { class = BB; superClass = CC; }; new ScriptObject(AB) { class = BB; superClass = CC; }; new ScriptObject(BB) { class = AA; }; function CC::t(%this) { echo("cc"); } AA.t(); AB.t(); BB.t(); AA.delete(); AB.t(); BB.delete(); AB.delete();
echo("== 8");
$s = new SimSet(LS); LS.add(LS); echo(LS.getCount()); LS.add(new SimSet(LT)); LT.add(LS); echo(LT.getCount()); LS.delete(); echo(isObject(LT)); LT.delete(); $g = new SimGroup(GA); $h = new SimGroup(GB); GA.add(GB); GB.add(GA); echo(GA.getCount(), GB.getCount());
echo("== 9");
RootGroup.add(LS); $q = new ScriptObject(RG); RootGroup.remove(RG); echo(RG.getGroup()); RG.delete(); new ScriptObject(DUP); new ScriptObject(DUP); $d = DUP.getId(); DUP.setName(""); echo(DUP.getId() < $d, "[" @ $d.getName() @ "]"); DUP.delete(); $d.delete(); echo(isObject(DUP));
echo("== 10");
echo(getWord("a b", 0) + 1, getWord("5 6", 1) + 1, strlen("abc") * 1.5, mFloor("2.5") / 2); $t = getWord("5 6", 1); $u = $t; $u++; echo($u, $t);
echo("== 11");
%o = new ScriptObject(); %o.v = "1 2 3"; %o.w[1, 2] = 4; echo(%o.w1_2, getWord(%o.v, 2)); %o.v["a"]++; %o.v["a"] += 2; echo(%o.va); %o.delete(); echo(%o.v);
