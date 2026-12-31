// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
%a = 1.5e3;
%a = 1E3;
%a = 0X1f;
%a = 5000000000;
%a = 4294967295;
%a = true;
%a = -2;
%a = 1.5;
%a = %b++;
%a = %b += 1;
if (%a) f(); else if (%b) g(); else h();
function f() {}
switch (%a) { case 1: f(); case 2: g(); h(); default: i(); }
switch (%a) { case 1: case 2: f(); }
switch (%a) { case "x": f(); }
switch (%a) { case f(): f(); }
if ("x") f();
if (1.5) f();
if (%a + 1) f();
if (f()) g();
if (!%a) g();
if (%a != 1) g();
if (%a > 1) g(); else h();
if (%a++) g();
if (%a ? 1 : 2) g();
while (%a--) f();
for (%i=0;;) f();
for (;;%i++) f();
while (1) { }
continue;
return 1;
return -1;
return %a;
return f();
return new SimSet();
a::f(%x);
f().g();
(%a).f();
5.f();
(5).f();
$a[1].b = 2;
$a:b = 1;
%a = "a\r";
%a = "a\c0\c9\cr\cp\co";
%a = 1 SPC 2 TAB 3 NL 4;
%a = %b $= %c $= %d;
%a = -%b $= %c;
%a = %b -1;
f(%b -1);
%a = !%b && !%c;
%a = - -%b;
%a = ~1.5;
%a = -"x";
%a = "5" + 1;
%a = "x" & 1;
%a = (1 + 2) & 3;
%a = f() + g();
%a = f() ? 1 : 2;
%a = (%b & 1) @ "x";
%a = (%b == 1) @ 1;
%a = !(%b + 1);
%a = ~(%b + 1);
$x = %a + 1;
%a = (%b = 1) + 1;
%a = (%b @ "x") + 1;
%a = %b.c & 1;
%a = (%b.c = 1) + 1;
%a = %b[1] & 1;
%b.c = %a & 1;
%b.c = f();
%b.c[%i] = %d.e[%j];
%b.c = true;
%b.c += 1;
%b.c[%i] = %a + 1;
%a[1] = %b + 1;
%a[1] = -1;
%a["x"] = 1;
%a[%b + 1] = 1;
%a[1.5] = 1;
%a[1] += %b;
%a = new ScriptObject(x);
new ScriptObject(x) { };
new ScriptObject(x, 1, 2);
new ScriptObject("x y");
new ScriptObject(1);
new (f())(x);
new ScriptObject(x) { class = foo; };
datablock A(b : c) { a = 1; };
function f() { return new A() { b = 1; }; }
function f(%a, %A) { %a = 1; }
function A::f(%a) { }
function f() { return 1; }
function f() { if (%a) return; g(); }
function f(%a) { g(); } function h() { }
package P { function f() { } function A::g() { } }; f();
%a = %b ? "5" : 1;
%a = %b ? %c : %d;
%a = %b ? %c + 1 : %d & 1;
%a = (%b ? %c : 2) + 1;
%a = %b ? %c : %d ? 1 : 2;
%a = 1 ? 2 : 3;
%a = %b + %c << %d;
%a = %b & %c == %d;
%a = %b ^ %c & %d;
%a = %b && %c || %d;
%a = %b @ %c + %d;
%a = %b @ %c * %d;
%a = %b == %c @ %d;
%a = %b $= %c && %d;
%a = %b == %c $= %d;
%a = %b $= %c < %d;
%a = %b << %c @ %d;
%a = %b SPC %c @ %d;
%a = %b $= %c ? 1 : 2;
%a = -%b + %c;
%a = !%b.c;
%a = !%b + %c;
%a = !%b @ %c;
%a = %b - %c - %d;
%a = %b%%c;
%a =%b% 2;
%default = 1;
//only a comment
/* a // */ f();
%a1 = 2;
_a();
%a. b = 2;
%a [1] = 2;
f ();
%x .f();
$a::1 = 2;
function f(%this){%this.a();%this.b=%this.c;}
%a = %b.f[1,2];
%a = 1.5 @ 2;
%a = 100000000 @ "";
%a = true @ "";
%a = 0x10 @ "";
f(1.50);
f(123456789);
f(5000000000);
%a = "1.5" + 0;
if ("0.5") f();
if (0) f();
%a = "3.9" & 7;
%a = -3.9 | 0;
%a = -1 | 0;
%o.parent = 1;
%o.class();
%a[1].f();
%a.f(1).g(2);
%a = (%b).c;
%a = "b".c;
%a = 1.c;
%a = f().c;
%a = new A().c();
(new A()).c();
new A() { x = 1; }.c = 1;
%a = %b && %c = 1;
%a = !%c = 1;
%a = %b + %c++;
%a = %b++ @ 1;
%a = %b--;
%a = %b---1;
%a = %b ? %c : %d = 1;
%a = %b ? 1 : 2 + 3;
%a = %b || %c ? 1 : 2;
%a = %b != %c == %d;
%a = %b <= %c;
%a = %b >> %c << %d;
%a = %b / %c * %d;
%a = %b * %c % %d;
%a = %b | %c ^ %d;
%a = %b && %c | %d;
%a = %b && (%c && %d);
%a = (%b && %c) + 1;
%a = (%b + 1) && %c;
%a = f() || g();
%a = %b @ %c TAB %d;
%a = %b @ -%c;
%a = %b @ ~%c;
%a = %b $= -%c;
%a = %b - !%c;
%a = !f();
%a = ~f();
%a = -%b[1];
%a = !0.5;
%a = !(%b);
%a = !(%b = 1.5);
%a = !(%b @ 1);
%a = !(%b ? 1 : 2);
%a = !(%b && 1);
%a = !(%b &= 1);
%a = !-%b;
%a = !(!%b);
%a = -(%b & 1);
if (%b = "x") f();
if (%b += 1) f();
if (%b ? %c : 1) f();
if (-%b) f();
if (!f()) g();
if (a) g();
if (%b.c = 1) g();
if (%b[1] = 1) g();
%a = x + 1;
%a = %b[1] = %c;
%a = %b[1] = "x";
%a = %b.c[1] = %d;
%a.b = %c = "x";
%a = (%b.c++);
%a = (%b.c += 2) @ 1;
%a -= %b;
%a += %b & 1;
%a &= "5";
%a += f();
%a.b |= %c;
%a.b[%c,1] -= 1;
%a += %b += 1;
%a[%b++] = 1;
%a[-1] = 1;
%a[%b @ 2, 3] = 1;
%x = $a["b","c"];
%a.b[%c + 1] = 1;
f(%a[1,2] @ "x", %a.b[1]);
f(%a ? 1.5 : 2);
f((%a = 1) + 1);
f(%a = %b);
f(%a++);
f(%a.b++);
f(%a[1] = "x");
return %a ? 1 : 2;
return (%a);
return %a.b;
return true;
return %a @ 1;
return %a = "x";
function f::class() { }
function f($a) { }
%a = "\"";
%a = "\n\r\t";
%a = "\cr\cp\co";
%a = "\\x41";
%a = "	";
%a = "/*x*/";
%a = 1.5e+3;
%a = 1e-3;
%a = 1.5E-3;
%a = 0.0;
%a = 0x80000000;
%a = 0xFFFFFFFFF;
f(0xFFFFFFFF);
%a = 0xFFFFFFFF * 1.0;
%a = 0.1 + 0.2;
%a = 123456789 + 0;
%a = "123456789" + 0;
%a = "-5" + 0;
%a = "5 6" + 0;
%a = "0x10" | 0;
%a = "true" + 0;
%a = "5000000000" | 0;
%a = "" + 1;
if ("") f();
%a = 1.0;
%a = 1000000.0;
f(1234567.0);
f(0.00001);
f(-0.5);
switch (%a) { case 1: f(); break; case 2: }
switch (%a) { case 1 or 2 or 3: f(); case 4: default: g(); }
switch (%a) { case 1: f(); default: }
switch (%a) { case %b or %c: f(); }
switch (%a.b) { case 1: f(); case 2: g(); }
switch (%a + 1) { case 1: f(); }
switch ("x") { case 1: f(); }
switch$ (%a) { case "x": }
switch$(%a) { case "x": f(); }
while (%a) if (%b) break; else continue;
while (%a) { while (%b) f(); if (%c) continue; g(); }
while (%a & 1) f();
while (!%a) f();
while ("x") f();
while (%a) return;
while (0) f();
while (%a && %b) { f(); }
for (%i = 0; %i < 3; %i++) { break; }
for (%i = 0; %i < 3; %i++) for (%j = 0; %j < 3; %j++) { if (%j) continue; if (%i) break; f(); }
for (; ; ) { }
for (1; 1; 1) f();
if (%a) if (%b) f(); else g();
if (%a) f(); else { }
if (%a) { } else { }
if (%a) { %b = 1; %c = 2; } else %d = 3;
new A(b) { c = 1; d = 2; new E(f) { g = 1; new H(); }; new I(); };
%x = new A(b) { new B(); };
new A(b) { c = new B(); };
new A(b) { c = %d ? 1 : 2; e = %f = 3; g = %h++; };
new A(b) { class = "x"; superClass = y; };
new A(b : c, 1);
new A(%b : c);
new A(%b[1]) { };
new A(%b ? 1 : 2) { };
new A(true);
new (%a @ "x")(b);
new ("A" @ "B")();
new (%a)(%b, %c);
datablock A(b : c) { d[1] = 1; };
%a = 1 /* x */ + 2;
%a=%b%%c;
%a = %b@"x";
%a = 1@2;
%a = %b SPC"x";
%a::b = 1;
$a.b.c.d = 1;
$Game::x[1] = 2;
%a-- ; %b ++;
%a.b --;
schedule(100, 0, "f", 1);
Parent::f(%this, %a);
%x = Parent::f() + 1;
Canvas.a.b = Canvas.c;
%longName_1::x = 1;
eval("f();");
%a = f("x") @ f("x", "x\n");
%a = 1.5; %b = 1.5; %c = 2.5; f(1.5 + 2.5);
%a = 1 & (%b = %c);
%a = ~"5";
%a = ~%b.c;
%a = ~-1;
%a = ~(%b.c = 1);
%a = !%b ? 1 : 2;
%a = %b ? (%c = %d) : 1;
%a = %b ? %c[1] : 1;
%a = (%b ? %c = 1 : %d) @ 1;
%a.b = (%c = %d);
for (%a.b; %a.b; %a.b) f();
for (!%a; 1; -%a) f();
for (%a = 1; 1; %a = 1.5) f();
for (%a $= 1; 1; (%a)) f();
%a = %b ? c:d;
A :: f();
function A :: f() { }
%a = "a\c0";
%a = "false" + 0;
%a = true @ false;
%a = "5." + 0;
%a = "inf" + 0;
%a = "1d3" + 0;
%a = "3000000000" | 0;
%a = 1e40;
f(3.99e9);
f(16777217);
f(0.123456789);
%a = (1) @ "";
if ("true") f();
%a[1].b++;
Name.b++;
new A(b) { c = 1; }.d++;
function f(%this, %b) { %x = new A() { c = %b; }; %x.d = %this; return %x; }
function f(%a) { switch (%a) { case 1: %b = 1; break; case 2: %b = 2; } }
new A(){b=1;c=2;new D(){e=1;};};
return f(%a) + 1;
return %a $= "";
%a = "%s"; f("%d%n");
%a = 1 + 2 $= 3;
%a = ((%b));
%a = %b > 1 ? "a" : "b" @ "c";
%a = %b @ %c ? 1 : 2;
%a = %b == 1 || %b == 2 || %b == 3 && %c;
%a = %b & 1 == 0;
%a = %b + 1 % 2;
%a = 1-1;
f(1-1);
%a = %b & -%c;
%a = !%b $= 1;
%a = !(%b.c) || (%b.d);
%a = f(%b).c + g(%d);
if (!isObject(%b)) return;
$a[$b[%c]] = $d[$e[1], %f];
%a[!%b] = 3;
%a[1.50] = 1;
/* a 
 b */ f();
%a = 1; /* a */ /* b */
/***/ f();
/// x
/// y
function f() { g(); }
%a = %b; /// x
f();
function f ( %a , %b ) { }
for(%i=0;%i<1;%i++)f();
return"x";
elsef();
switch$(%a){case"x":f();case"y"or"z":g();default:h();}
%a = "a" $= "A" @ "b";
%x = "a" NL "b";
$a = $b = $c;
exec("~/a/b.cs"); $x = expandFilename("~/x");
function f()
{
if (
%a
)
f(
)
;
else
g();
}
function f()
{
while (
%a
)
f();
}
function f()
{
for (
%i = 0
;
%i
;
%i++
)
f();
}
function f()
{
switch (
%a
)
{
case 1
:
f();
case 2:
g();
default
:
h();
}
}
function f()
{
switch$ (
%a
)
{
case 1
or
2:
f();
case 2:
g();
}
}
function f()
{
%a
=
1
;
%a.b
=
2
;
%a
++
;
%a
+=
1;
}
function f()
{
f
(
1
,
2
)
;
%a
.
b
(
1
)
;
A
::
c
(
)
;
}
function f()
{
return
;
return
1
;
return %a
+
1
;
}
function f()
{
new
A
(
b
)
{
c
=
1
;
new B
()
;
}
;
}
function f()
{
%a = new
A
(
b
)
{
c
=
f(
)
;
}
;
}
function f()
{
datablock
A
(
b
)
{
c
=
1
;
}
;
}
function f()
{
while (%a)
{
break
;
continue
;
f();
}
}
function f()
{
if (%a)
{
f();
}
else if (
%b
)
{
g();
}
else
{
h();
}
}
function f()
{
%a
[
1
]
=
2
;
%a = %b
?
1
:
2;
}
package P
{
function g()
{
%b = 1;
}
};
function f(
%a
,
%b
)
{
f(%a, new B() { c =
1; }, g(
1));
}
function f()
{
if (%a)
return;
else
return 1;
while (%a) if (%b)
break; else
g();
}
// a
/* b
 c
 */
function f() { f(); }
/// d
function g()
{ // e
g(); }
function f()
{
f(1
@
2
);
%x = f(1
)
+
1
;
}
function f()
{
for (;;
) {
}
for (%i=0;
;
) f();
for (;
%i;
%i++) f();
}
function f()
{
if (%a) {
}
f();
if (%a)
{
}
else
{
}
f();
}
%a = %b ? new A() : 0;
switch (%a) { case 1 or %b ? 1 : 2: f(); }
%a = %b && %c ? %d || %e : %f;
%a = %b @ %c = %d @ 1;
%a = 1.5.b;
%a.b.c(1).d.e(2);
a.b.c.d(e.f);
new ScriptObject(%this.x @ "y" : base) { a = %this; };
%a = !%b ? %c : !%d;
%a = %b @ %c > %d;
function A::Bar(%i, %b) { }
%i++
;
function e(%a, %this)
{ %b &= $g
== $n::m
; while ((%a.f1 = $g) ) { } }
package P { function f1($n::m, $n::m, $n::m) { Parent::foo(0 SPC %this, "true"
== %i) ; if ((%b) !$= %i
|| %i) {
if
(echo(%i, 1e3, %b) ? "False" / $g : 2
>> $g)
{ } else $g[1.5].f1() ; }
} };
function Bar(%i, $g) { return ;
%this[%i
<= %i]--
; }
return Parent::foo("true", %this) ? $n::m ? %i : %this : %i - $g ;
function e() { while (%i < "1.5"
% "-2.5" | "true" )
break ; }
function A::f1(%b)
{ if (- 0xFFFFFFFF @ %this ? $n::m : false)
$g /= - $n::m ;
else { %b[$n::m -= "0","1.5" & %i,$g]-- ; switch$ (true.foo) {
case %b: %this <<= - %i
; 
case "\c0q" / %i:
%b["\c3q".f1["1.5"]] = 0xFFFFFFFF == %a ;
$g++ ; } }
for
(echo() ;
;
echo("1.5")) {
} }
function A::name(%this)
{ while ($g + 10
<= %this @ false
)
{
%b[~ %b, 0x1F] %= %b ; }
%i = "5" TAB %this ;
}
function A::e($n::m, $g, %b)
{
%i[($g.f1 = %b), %b ? %i : false] &= %b
/ name
; $g[%i TAB %i, 1.5 ? "q" : $g] = 10
% %i
;
$g[$g
TAB $n::m,$n::m ? 3000000000 : $n::m] = %i
== $n::m
; }
switch$ ((%a = %i)) { case
%i <= %this:
 case %a $= %this: 
case
$g + %i or ~ $n::m: return ;
Parent::foo(1.foo) ; }
function A::e(%this, $g, $n::m) {
}
for
(echo("0", $n::m) ; ;
%b = %b)
Parent::foo()
;
datablock A(b : p) { Bar = "true"
<= $g != $n::m; } ;
if (- $n::m) { for (%b-- ; ; "true".Bar())
{
if ($g) %a-- ;
$n::m = 0.25 ? "\c0q" : %a ; } new ScriptObject(: par) { Bar = %this > %this; e = %a < %i; new A(b, 1) { class = %b; parent = %i; }; } ;
}
else
%this = "0" ;
function name(%b) {
%a = false < $n::m
;
for ( ;
; ) for
(%this = %i ;(new ScriptObject(b)) < %b && %this ; $n::m.Bar($g, %this)) A::foo(%i ? $g : 10, - "\c3q") ;
%b = "true"
<= %a ; }
function foo(%this, $n::m) { }
new (%a)("n") { } ;
if (0xFFFFFFFF.f1++) { }
else { $n::m <<= $n::m
; }
datablock A(b : p) { e = (1.5) ? %a : name
& false; } ;
function e(%b, %b, $n::m) {
}
function A::foo($g, $g, %a) { }
function A::Bar(%a, $g)
{ for (%i.foo("False") ;- %b ? $g + $g : $g <= %i ; $g.Bar(%b, %a, $n::m)) for (echo(0xFFFFFFFF) ; ;
%i &= false) if ((%a || %b))
{
} }
A::foo() ;
function Bar() { new (%a)(: par) ; }
%b = 1.5 ? "False" : $n::m ;
function A::f1($g, %a)
{ for
($n::m.f1(%this) ;
;
foo($g)) {
switch (%this ? $g : "true")
{ case
(%b): %a = "true"
< "1.5" ; $g[1.5.e[%a],%this,0.25 ? %a : $n::m]-- ;  case 1e3
SPC %i or %i SPC %a: %a[$n::m
| %b] >>= (%i = "False") ; } } switch$ ($n::m << %i)
{ case
"False" != $n::m: if
((%b = %this)) { %i = $g % $n::m ; } else { $g = "-2.5" $= "true" ;
%this[(%i)]++ ; }
} }
function A::e(%this, %a) {
for (A::foo(%b, %i, $g) ; ; A::foo(%a, $g, %b)) { } switch (%i | %a) {
case foo("0", %this, %this) or %i
$= $g or "w": 
case $n::m or %this * 0.25: switch$ (%i NL %b) { case (%b) or (%a.f1 = "x") or %this TAB %this: "\c0q".Bar = 0x1F ? "5" : 0 ; 
case %this
!= $g or echo($g, 2) or "x"
* %b:
%i = $n::m ? %b : 0xFFFFFFFF ; $n::m += - 10 ;

case %b <= %a:
default: $n::m[%a * %this,($n::m -= %a)]-- ;} foo(2 ? %i : %b, %a TAB name, $g * $n::m) ; }
}
package P { function A::foo($n::m) { new (%a)("n").e = (0x1F.foo[%i]--) ;
if
(new (%a)(b, 1).foo(new ScriptObject(: par))) {
foo() ; } else
{ switch (%this)
{ case "0" @ 1e3: $n::m = %this
&& %b ; (%this).f1 = %this == 0.25
; default: $n::m <<= ($n::m = $g) ;}
if
($n::m) { (0x1F).e = 3000000000 <= %this ; return ; switch$ ($n::m < %this)
{ case
! %b or %i ^ %this or %i NL $g:
%a = %this
;
%i-- ;
 case $n::m: %a = A::foo(%this) ;
%i = %i ? $n::m : %b
; } } } return $n::m.Bar[%i] ? %b[$n::m] : (%b.foo <<= %i)
;
} function A::e($g, %b, %this) {
} };
package P { function foo(%b, %b, %this) { if
(- "1.5" ? 0.25 : %b SPC $g) bar(%i * $n::m) ; else
{
} } };
new A("n") { e["true" @ 3000000000] = - "\c0q"; new ScriptObject(: par); } ;
function A::f1($g, %i, %this) { $n::m++
; %i-- ; }
function Bar(%b, %b, %a)
{ if
(%b) {
A::foo(! "w", $g ? $n::m : $g) ;
bar($g ? $g : $g)
; while (%b ? "1.5" : %i
SPC %b < %a )
{ $g[$n::m && "true", $g.name[$n::m] = %b] >>= "" && %b ;
$n::m++
; }
}
else %a[$g
<< 10, 1.5 ? %this : 0xFFFFFFFF]-- ;
}
function name(%i, %a, %b) {
new ("x" @ 1)(b, 1).e($g) ;
switch (%i.Bar())
{ case "w" && %i or (%a.name[%i] = 1e3): while ($n::m !$= 1e3
== $n::m >= %i ) %a = 0xFFFFFFFF
| %this ; foo()
; } if (((1.Bar = "true"))) { switch ($g * 2) { case ~ $n::m:
%i.name <<= (%i = $g)
;  case
%this ^ %this:
%b.f1 = "\c0q" + "\c3q" ;

case %i: default: (new ("x" @ 1)(%a)).f1--
;} foo()
; } }
function name(%a, %a, %a) { }
