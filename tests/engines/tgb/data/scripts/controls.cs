// What controls tell the scripts, as someone uses them. $do is what's done, a
// step at a time: the words are xdotool's, which did it to the original.
$pages = 41;
$keep = 1;

$do[2] = "mousemove 60 25";
$do[3] = "mousedown 1";
$do[4] = "mousemove 400 700";
$do[5] = "mousemove 60 25";
$do[6] = "mouseup 1";
$do[7] = "mousedown 1";
$do[8] = "mousemove 400 700";
$do[9] = "mouseup 1";
$do[10] = "mousemove 60 65";
$do[11] = "click 1";
$do[12] = "mousemove 60 105";
$do[13] = "click 1";
$do[14] = "click 1";
$do[15] = "mousemove 60 185";
$do[16] = "click 1";
$do[17] = "type ACA";
$do[18] = "key Left";
$do[19] = "key BackSpace";
$do[20] = "key Home";
$do[21] = "key Delete";
$do[22] = "type C";
$do[23] = "key End";
$do[24] = "key Return";
$do[25] = "key Tab";
$do[26] = "type A";
$do[27] = "key shift+Tab";
$do[28] = "type C";
$do[29] = "key Escape";
$do[30] = "mousemove 60 256";
$do[31] = "click 1";
$do[32] = "mousemove 60 272";
$do[33] = "click 1";
$do[34] = "click --repeat 2 --delay 50 1";
$do[35] = "mousemove 310 25";
$do[36] = "click 1";
$do[37] = "mousemove 400 25";
$do[38] = "mousedown 1";
$do[39] = "mousemove 450 90";
$do[40] = "mouseup 1";

function say(%what)
{
    echo("** " @ %what);
}

package Watched
{
    function GuiControl::onMouseEnter(%this) { say("enter " @ %this.getName()); }
    function GuiControl::onMouseLeave(%this) { say("leave " @ %this.getName()); }
    function GuiControl::onWake(%this) { if (%this.getName() !$= "") say("wake " @ %this.getName()); }
    function GuiControl::onSleep(%this) { if (%this.getName() !$= "") say("sleep " @ %this.getName()); }
};
activatePackage(Watched);

new GuiControlProfile(PlainP) { fontType = "Test"; fontSize = 12; opaque = 1; border = 1; fillColor = "200 200 200"; };
new GuiControlProfile(KeysP : PlainP) { tab = 1; canKeyFocus = 1; };

function page1()
{
    new GuiButtonCtrl(Press) { profile = PlainP; position = "10 10"; extent = "100 30"; text = "A";
        command = "say(\"Press command\");"; altCommand = "say(\"Press altCommand\");"; };
    new GuiButtonCtrl(Turn) { profile = PlainP; position = "10 50"; extent = "100 30"; text = "C";
        buttonType = "ToggleButton"; variable = "$toggled"; command = "say(\"Turn\" SPC $toggled);"; };
    new GuiCheckBoxCtrl(Check) { profile = PlainP; position = "10 90"; extent = "100 30"; text = "A";
        variable = "$checked"; command = "say(\"Check\" SPC $checked SPC Check.getValue());"; };
    new GuiTextEditCtrl(First) { profile = KeysP; position = "10 170"; extent = "100 30"; variable = "$first";
        command = "say(\"First\" SPC First.getText() SPC $first);"; altCommand = "say(\"First done\");";
        escapeCommand = "say(\"First escape\");"; validate = "say(\"First validate\");"; };
    new GuiTextEditCtrl(Second) { profile = KeysP; position = "10 210"; extent = "100 30";
        command = "say(\"Second\" SPC Second.getText());"; altCommand = "say(\"Second done\");"; };
    new GuiListBoxCtrl(List) { profile = PlainP; position = "10 250"; extent = "100 100"; allowMultipleSelections = 0; };
    new GuiSliderCtrl(Slide) { profile = PlainP; position = "300 10"; extent = "209 27"; range = "0 1"; value = 0.5;
        command = "say(\"Slide\" SPC Slide.getValue());"; altCommand = "say(\"Slide done\" SPC Slide.getValue());"; };
    %all = "Press Turn Check First Second List Slide";
    for (%n = 0; %n < getWordCount(%all); %n++)
        Page.add(getWord(%all, %n));
    List.addItem("A");
    List.addItem("C");
    List.addItem("AC");
}

function Press::onClick(%this) { say("Press onClick"); }
function List::onSelect(%this, %index, %text) { say("List onSelect" SPC %index SPC %text); }
function List::onUnSelect(%this, %index, %text) { say("List onUnSelect" SPC %index SPC %text); }
function List::onDoubleClick(%this) { say("List onDoubleClick" SPC List.getSelectedItem()); }

// Then dialogs: one that shows another as it wakes, one behind, and what
// takes everyone's place.
function dialog(%name)
{
    if (!isObject(%name))
    {
        %made = new GuiControl(%name) { profile = PlainP; position = "0 0"; extent = "50 50"; };
        %in = new GuiControl(%name @ "In") { profile = PlainP; position = "0 0"; extent = "10 10"; };
        %made.add(%in);
    }
    return %name;
}
function One::onWake(%this) { say("One onWake"); if (!$shown) { $shown = 1; Canvas.pushDialog(dialog(Two)); } }
function One::onDialogPush(%this) { say("One onDialogPush"); }
function One::onDialogPop(%this) { say("One onDialogPop"); }
function One::onSleep(%this) { say("One onSleep"); }
function Two::onDialogPush(%this) { say("Two onDialogPush"); }
function order()
{
    %all = "";
    for (%n = 0; %n < Canvas.getCount(); %n++)
        %all = %all SPC Canvas.getObject(%n).getName();
    say("order" @ %all);
}

function page41()
{
    Canvas.pushDialog(dialog(One));
    order();
    Canvas.pushDialog(dialog(Three), 5);
    Canvas.pushDialog(dialog(Four), 2);
    order();
    Canvas.pushDialog(One, 1);
    order();
    Canvas.popDialog(One);
    Canvas.popDialog(One);
    order();
    Canvas.popLayer(2);
    order();
    Canvas.setContent(dialog(Five));
    order();
    say("size" SPC Five.extent SPC Two.extent);
    Two.delete();
}
