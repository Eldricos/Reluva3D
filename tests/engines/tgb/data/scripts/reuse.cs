// What's used a second time: controls that come back to the screen, and
// pictures and objects of a name that's taken.
$pages = 2;

function say(%what, %answer) { echo("**" SPC %what SPC "[" @ %answer @ "]"); }

function sayActive(%control) {
    %control.setActive(0);
    %off = %control.isActive();
    %control.setVisible(0);
    %control.setVisible(1);
    %shown = %control.isActive();
    Page.add(%control);
    %first = %control.isActive();
    %control.setActive(0);
    %control.setVisible(0);
    %control.setVisible(1);
    %again = %control.isActive();
    Page.remove(%control);
    Page.add(%control);
    say(%control.getClassName(), %off SPC %shown SPC %first SPC %again SPC %control.isActive());
}

function page1() {
    sayActive(new GuiControl() { profile = BackP; });
    sayActive(new GuiBitmapCtrl() { profile = BackP; });
    sayActive(new GuiBitmapButtonCtrl() { profile = BackP; });
    sayActive(new GuiBitmapButtonTextCtrl() { profile = BackP; });
    sayActive(new GuiButtonCtrl() { profile = BackP; });
    sayActive(new GuiCheckBoxCtrl() { profile = BackP; });
    sayActive(new GuiSliderCtrl() { profile = BackP; });
    sayActive(new GuiTextEditCtrl() { profile = BackP; });
    sayActive(new GuiTextCtrl() { profile = BackP; });
    sayActive(new GuiMLTextCtrl() { profile = BackP; });
    sayActive(new GuiListBoxCtrl() { profile = BackP; });
    sayActive(new GuiChunkedBitmapCtrl() { profile = BackP; });
    sayActive(new GuiFadeinBitmapCtrl() { profile = BackP; });
    sayActive(new t2dSceneWindow() { profile = BackP; });
}

function page2() {
    new t2dSceneGraph(Room);
    new t2dImageMapDatablock(Pic) { imageName = "ghost_hunter/one"; imageMode = "FULL"; };
    $one = Pic.getId();
    new t2dStaticSprite(First) { scenegraph = Room; imageMap = Pic; };
    new t2dImageMapDatablock(Pic) { imageName = "ghost_hunter/two"; imageMode = "FULL"; };
    $two = Pic.getId();
    new t2dStaticSprite(Second) { scenegraph = Room; imageMap = Pic; };
    say("two of a name", ($one == $two) SPC Pic.imageName);
    say("their sprites", First.getImageMap() SPC Second.getImageMap());
    $two.delete();
    say("without the second", First.getImageMap() SPC "|" SPC Second.getImageMap() SPC "|" SPC Pic.imageName);
    First.setImageMap(Pic);
    $one.setName("Other");
    say("renamed", First.getImageMap() SPC First.imageMap);
    $one.delete();
    say("without both", First.getImageMap() SPC isObject(Pic));
}
