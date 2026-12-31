// What a scene and its sprites tell the scripts, and what they answer. $do is
// what's done, a step at a time: the words are xdotool's, which did it to the
// original. The picture is one of the game's; the test makes up another.
$pages = 27;
$keep = 1;

$do[2] = "mousemove 301 84";
$do[3] = "click 1";
$do[4] = "mousemove 346 84";
$do[5] = "mousemove 401 84";
$do[6] = "click 1";
$do[7] = "mousemove 341 284";
$do[8] = "mousemove 581 364";
$do[9] = "mousemove 632 414";
$do[10] = "mousemove 802 384";
$do[11] = "mousemove 832 414";
$do[12] = "mousemove 822 564";
$do[13] = "mousemove 782 564";
$do[14] = "mousemove 501 584";
$do[15] = "mousemove 602 584";
$do[16] = "mousemove 301 84";
$do[17] = "mousedown 1";
$do[18] = "mousemove 401 84";
$do[19] = "mouseup 1";
$do[20] = "click --repeat 2 --delay 50 1";
$do[21] = "mousemove 100 100";
$do[22] = "mousemove 301 84";
$do[23] = "mousemove 311 84";
$do[24] = "mousemove 321 84";
$do[25] = "mousemove 700 334";
$do[26] = "mousemove 581 434";

function say(%what)
{
    echo("** " @ %what);
}

package Watched
{
    function t2dSceneObject::onMouseEnter(%this, %keys, %at, %clicks) { say("enter " @ %this.getName() SPC %at); }
    function t2dSceneObject::onMouseLeave(%this, %keys, %at, %clicks) { say("leave " @ %this.getName() SPC %at); }
    function t2dSceneObject::onMouseMove(%this, %keys, %at, %clicks) { say("move " @ %this.getName() SPC %at); }
    function t2dSceneObject::onMouseDragged(%this, %keys, %at, %clicks) { say("drag " @ %this.getName() SPC %at); }
    function t2dSceneObject::onMouseDown(%this, %keys, %at, %clicks) { say("down " @ %this.getName() SPC %keys SPC %at SPC %clicks); }
    function t2dSceneObject::onMouseUp(%this, %keys, %at, %clicks) { say("up " @ %this.getName() SPC %keys SPC %at SPC %clicks); }
    function t2dSceneWindow::onMouseEnter(%this, %keys, %at, %clicks) { say("enter window " @ %at); }
    function t2dSceneWindow::onMouseLeave(%this, %keys, %at, %clicks) { say("leave window " @ %at); }
    function t2dSceneWindow::onMouseMove(%this, %keys, %at, %clicks) { say("move window " @ %at); }
    function t2dSceneWindow::onMouseDragged(%this, %keys, %at, %clicks) { say("drag window " @ %at); }
    function t2dSceneWindow::onMouseDown(%this, %keys, %at, %clicks) { say("down window " @ %at SPC %clicks); }
    function t2dSceneWindow::onMouseUp(%this, %keys, %at, %clicks) { say("up window " @ %at SPC %clicks); }
    function t2dSceneGraph::onAdd(%this) { say("add " @ %this.getName()); }
    function t2dSceneGraph::onRemove(%this) { say("remove " @ %this.getName()); }
    function t2dStaticSprite::onAdd(%this) { say("add sprite " @ %this.getName()); }
    function t2dStaticSprite::onRemove(%this) { say("remove sprite " @ %this.getName()); }
    function t2dSceneGraph::onUpdateScene(%this) { $updates[%this.getName()]++; }
};
activatePackage(Watched);

new t2dImageMapDatablock(CellsImageMap)
{
    imageName = "ghost_hunter/data/images/particles5";
    imageMode = "CELL";
    cellWidth = "64";
    cellHeight = "64";
};

function sprite(%name, %position, %size, %layer)
{
    %sprite = new t2dStaticSprite()
    {
        imageMap = "CellsImageMap";
        position = %position;
        size = %size;
        layer = %layer;
        useMouseEvents = 1;
    };
    %sprite.setName(%name);
    G.addToScene(%sprite);
    return %sprite;
}

function place(%sprite)
{
    say(%sprite.getName() SPC "at" SPC %sprite.getPosition() SPC "size" SPC %sprite.getSize() SPC "area" SPC %sprite.getArea());
}

function look(%sprite)
{
    say(%sprite.getName() SPC "layer" SPC %sprite.getLayer() SPC "shown" SPC %sprite.getVisible() SPC "flipped" SPC %sprite.getFlip()
        SPC "turned" SPC %sprite.getRotation() SPC "blend" SPC %sprite.getBlendColor() SPC %sprite.getBlendAlpha()
        SPC "mouse" SPC %sprite.getUseMouseEvents() SPC "frame" SPC %sprite.getImageMap() SPC %sprite.getFrame());
}

function list()
{
    %all = "";
    for (%n = 1; %n < G.getSceneObjectCount(); %n++)
        %all = %all SPC G.getSceneObject(%n).getName();
    say("list" @ %all);
}

function answers()
{
    new t2dSceneGraph(Answers)
    {
        new t2dStaticSprite(S);
    };
    place(S);
    look(S);
    S.setFrame(1);
    S.setImageMap("NoSuchImageMap");
    S.setImageMap("CellsImageMap");
    S.setFrame(2);
    S.setFrame(9);
    look(S);
    say("scene" SPC (S.getSceneGraph() == Answers.getId()));
    S.setPosition(5);
    S.setPosition("1.25 -2.5");
    S.setSize(10);
    place(S);
    S.setSize(12, 13);
    S.setRotation(-90);
    place(S);
    S.setSize("-1 0");
    place(S);
    S.setPositionX(7);
    say(S.getPosition());
    S.setSizeY(4);
    say(S.getSize());
    S.setLayer(32);
    S.setLayer(31);
    S.setFlip(1, 0);
    S.setBlendAlpha(1.5);
    look(S);
    S.setBlendColor("0.5 0.25 1");
    S.setRotation(730);
    S.setUseMouseEvents(1);
    S.setVisible(0);
    look(S);
    say(S.position @ "/" @ S.size @ "/" @ S.layer @ "/" @ S.visible @ "/" @ S.flipX @ "/" @ S.frame @ "/" @ S.blendColor);
    S.collisionPolyList = "-1 -1 1 -1 0.5 0.25";
    say(S.collisionPolyList);
    Answers.delete();
}

function page1()
{
    new t2dSceneWindow(W)
    {
        profile = GuiDefaultProfile;
        position = "179 0";
        extent = "845 768";
        useWindowMouseEvents = 1;
        useObjectMouseEvents = 1;
    };
    Page.add(W);
    say("camera" SPC W.getCurrentCameraPosition() SPC W.getCurrentCameraArea());
    new t2dSceneGraph(G);
    new t2dSceneGraph(Aside);
    say("shown" SPC W.getSceneGraph());
    W.setSceneGraph(G);
    W.setCurrentCameraPosition("0 0", "844 768");
    say("camera" SPC W.getCurrentCameraPosition() SPC W.getCurrentCameraArea());
    answers();
    sprite(Behind, "-300 -300", "100 100", 5);
    sprite(First, "-260 -300", "100 100", 3);
    sprite(Second, "-220 -300", "100 100", 3);
    sprite(Hidden, "-300 -100", "100 100", 1).setVisible(0);
    sprite(Shown, "-260 -100", "100 100", 4);
    sprite(Deaf, "0 -300", "100 100", 1).setUseMouseEvents(0);
    sprite(Corner, "0 0", "100 100", 2).collisionPolyList = "-1 -1 1 -1 -1 1";
    sprite(Whole, "0 0", "100 100", 3);
    sprite(Turned, "200 0", "100 20", 2).setRotation(45);
    sprite(Flipped, "200 200", "100 100", 2).collisionPolyList = "-1 -1 1 -1 -1 1";
    Flipped.setFlipX(1);
    sprite(Glass, "-100 200", "100 100", 2).setBlendAlpha(0);
    sprite(Off, "0 200", "100 100", 2).setEnabled(0);
    list();
    G.removeFromScene(Glass);
    say("in" SPC Glass.getSceneGraph());
    list();
    G.addToScene(Glass);
    Glass.setPosition("-100 200");
    list();
    G.bringToFront(Glass);
    list();
    G.getSceneObject(-1);
}

function page2()
{
    say("updated" SPC ($updates[G] > 1) SPC ($updates[Aside] > 1));
    Deaf.mount(Shown, "0", "0", "0", "0", "1", "0", "0");
    say("mounted" SPC Deaf.getPosition() SPC Deaf.getIsMounted());
    Shown.setPosition("-240 -100");
}

function page3()
{
    say("mounted" SPC Deaf.getPosition() SPC Deaf.getLayer());
}

function page22() { W.setUseObjectMouseEvents(0); }
function page23() { W.setUseObjectMouseEvents(1); W.setUseWindowMouseEvents(0); }
function page24()
{
    W.setUseWindowMouseEvents(1);
    Shown.delete();
}

function page27()
{
    say("mounted" SPC Deaf.getPosition() SPC Deaf.getIsMounted());
    W.resetSceneGraph();
    say("shown" SPC W.getSceneGraph());
    Aside.delete();
    G.clearScene(0);
    list();
    say("left" SPC isObject(First));
}
