// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
function t(%a) { $n++; echo($n @ " " @ %a); }
function ScriptObject::m(%this, %a, %b) { echo("m " @ %this.getName() SPC %a SPC %b); }
function slow() {   echo("slow done"); schedule(0, 0, "t", "after slow"); }
function rep(%k) { echo("rep " @ %k); if (%k < 3) schedule(0, 0, "rep", %k + 1); }
function when(%t) { %d = getSimTime() - $t0; echo("when " @ %t @ " late " @ (%d - %t >= 0 ? (%d - %t < 40 ? "ok" : %d - %t) : "early " @ (%d - %t))); }
function done() { echo("done"); quit(); }
$t0 = getSimTime();
schedule(30, 0, "t", "c30"); schedule(10, 0, "t", "a10"); schedule(10, 0, "t", "b10"); schedule(10, 0, "t", "c10"); schedule(0, 0, "t", "z0"); schedule(30, 0, "t", "d30"); schedule(20, 0, t, "x20");
$o = new ScriptObject(O1); $o.schedule(15, "m", 1, 2); $o.schedule(16, m); $p = new ScriptObject(O2); $p.schedule(17, "m", 3); $p.delete(); schedule(18, $o, "t", "with o"); schedule(18, 987654, "t", "bad ref"); schedule(19, O1, "m", 5);
$e = schedule(500, 0, "t", "never"); echo($e > 0, " ", isEventPending($e)); cancel($e); echo(isEventPending($e), isEventPending(0), isEventPending("")); cancel($e); cancel(99999);
$e = schedule(25, 0, "nofunc", 1); schedule(-5, 0, "t", "neg"); schedule(12.7, 0, "t", "frac"); $q = $o.schedule(26, "nomethod", 1);
schedule(40, 0, "slow"); schedule(60, 0, "t", "60"); schedule(50, 0, "t", "50"); schedule(180, 0, "rep", 1); schedule(180, 0, "t", "180b");
schedule(200, 0, "when", 200); schedule(300, 0, "when", 300); schedule(350, 0, "echo", "direct", "two"); schedule(400, 0, "done"); schedule(355, 0, "Space::x"); schedule(356, 0, "eval", "echo(\"ev\");");
echo("end of script " @ $n);
