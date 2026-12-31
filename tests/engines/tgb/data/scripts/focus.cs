// Who the keys go to as dialogs come and go. $do is what's done after each
// step, as xdotool did it to the original.
$pages = 16;
$keep = 1;
$do[1] = "type a";
$do[2] = "type b";
$do[3] = "type c";
$do[4] = "type d";
$do[5] = "type e";
$do[6] = "type f";
$do[7] = "type g";
$do[8] = "type h";
$do[9] = "type i";
$do[10] = "type j";
$do[11] = "type k";
$do[12] = "mousemove 200 310";
$do[13] = "click 1";
$do[14] = "type l";

new GuiControlProfile(PlainP) { fontType = "Test"; fontSize = 12; };
new GuiControlProfile(StopP : PlainP) { tab = 1; canKeyFocus = 1; };
new GuiControlProfile(KeysP : PlainP) { tab = 0; canKeyFocus = 1; };

function box(%name, %x) {
    eval("$made = new GuiTextEditCtrl(" @ %name @ ") { profile = StopP; position = \"" @ %x @ " 500\"; extent = \"100 20\"; validate = \"told(" @ %name @ ");\"; };");
    return $made;
}
function dialog(%name) {
    eval("$made = new GuiControl(" @ %name @ ") { profile = PlainP; extent = \"100 100\"; };");
    return $made;
}
function told(%name) { echo("** told:" SPC %name); }
function say(%what) {
    echo("**" SPC %what SPC "A[" @ A.getText() @ "] B[" @ B.getText() @ "] C[" @ C.getText() @ "] D[" @ D.getText() @ "] E[" @ E.getText() @ "]");
}

function page1() { Page.add(box(A, 20)); Page.add(box(B, 140)); B.makeFirstResponder(1); }
function page2() {
    say("the second box");
    dialog(Boxes).add(box(C, 0));
    Boxes.add(box(D, 50));
    Canvas.pushDialog(Boxes);
}
function page3() { say("a dialog's first"); D.makeFirstResponder(1); }
function page4() { say("its second"); Canvas.popDialog(Boxes); }
function page5() { say("back in the page"); Canvas.pushDialog(Boxes); }
function page6() { say("the dialog again"); Canvas.pushDialog(dialog(Empty)); }
function page7() { say("under one with nothing in it"); Canvas.popDialog(Boxes); }
function page8() { say("gone from under it"); Canvas.popDialog(Empty); }
function page9() {
    say("the page alone");
    Empty.add(new GuiButtonCtrl() { profile = KeysP; });
    Canvas.pushDialog(Empty);
}
function page10() {
    say("a button that Tab passes over");
    Canvas.popDialog(Empty);
    Empty.add(new GuiButtonCtrl() { profile = StopP; });
    Canvas.pushDialog(Empty);
}
function page11() { say("one that it stops at"); Canvas.popDialog(Empty); }
function page12() {
    say("without it");
    new GuiWindowCtrl(Window) { profile = PlainP; position = "100 300"; extent = "300 200"; };
    Window.add(box(E, 0));
    E.position = "20 80";
    Page.add(Window);
}
function page15() { say("a window's bar clicked"); }

// Which of the ways to lose the keys a box is told of.
function step(%what) { echo("**" SPC %what); }
function pageWith(%name, %box) {
    dialog(%name).add(box(%box, 0));
    Canvas.setContent(%name);
    %box.makeFirstResponder(1);
}
function page16() {
    step("its page goes");
    pageWith(P1, A1);
    Canvas.setContent(dialog(Other));
    step("a plain dialog comes and goes");
    pageWith(P2, A2);
    Canvas.pushDialog(dialog(Plain));
    Canvas.popDialog(Plain);
    step("a dialog with a box comes");
    dialog(D2).add(box(B2, 0));
    Canvas.pushDialog(D2);
    step("and goes");
    Canvas.popDialog(D2);
    step("hidden");
    A2.setVisible(0);
    step("deleted");
    pageWith(P3, A3);
    A3.delete();
    step("another has them");
    pageWith(P4, A4);
    P4.add(box(B4, 0));
    B4.makeFirstResponder(1);
    step("none has them");
    B4.makeFirstResponder(0);
    step("done");
}
