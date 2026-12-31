// Plays the whole game: from the logos to the credits, through its 15 days,
// the attic and the last suspects, by the mouse (whole-game.txt loads it).
// It looks at what's on the screen, chooses where to click, and has the tool
// do it (clickAt). Each day gives its rooms by a seed of its own.

$Route::player = "TEST";
$Route::unanswered = 0; // looks in a row that found nothing to do

package Route {
    function load_set() {
        setRandomSeed($set);
        Parent::load_set();
        $Route::rooms = 0;
        $Route::misses = 0;
    }
    function pick4suspects() {
        setRandomSeed(1);
        return Parent::pick4suspects();
    }
};
activatePackage(Route);

function routeTell(%what) { echo("Route: " @ %what); }

function routeNext(%milliseconds) { schedule(%milliseconds, 0, "routeLook"); }

// Where a control's middle is on the screen.
function routeMiddle(%control) {
    %x = getWord(%control.getExtent(), 0) / 2;
    %y = getWord(%control.getExtent(), 1) / 2;
    while (isObject(%control) && %control.getId() != Canvas.getId()) {
        %x += getWord(%control.getPosition(), 0);
        %y += getWord(%control.getPosition(), 1);
        %control = %control.getGroup();
    }
    return %x SPC %y;
}

// Clicks the button in a dialog whose command starts with a text: the one in front.
function routePress(%control, %command) {
    if (!%control.isVisible())
        return false;
    %class = %control.getClassName();
    if ((%class $= "GuiBitmapButtonCtrl" || %class $= "GuiBitmapButtonTextCtrl") && %control.isActive()
        && getSubStr(%control.command, 0, strlen(%command)) $= %command) {
        %at = routeMiddle(%control);
        clickAt(getWord(%at, 0), getWord(%at, 1));
        return true;
    }
    for (%i = %control.getCount() - 1; %i >= 0; %i--)
        if (routePress(%control.getObject(%i), %command))
            return true;
    return false;
}

function routeLeft(%room) {
    if (!isObject(%room))
        return 0;
    %left = %room.ActiveCount - %room.FoundCount;
    return $set_complete == 1 ? %left : %left - 2;
}

// The first thing on the room's list that's still there, or its battery.
function routeThing(%room) {
    for (%i = 1; %i < %room.getSceneObjectCount(); %i++) {
        %object = %room.getSceneObject(%i);
        if (%object.getClassName() $= "t2dStaticSprite" && (%object.active == 1 || %object.batteryOn == 1)
            && !%object.isFound)
            return %object;
    }
    return 0;
}

function routeSearch() {
    // The game passes over a click that comes too soon after another.
    if ($paused == 1 || isEventPending($DoneID) || $click_marker == 1 || $ActiveClick_marker == 1)
        return;
    if ($set == 2 && !$Route::wasLate) {
        $Route::wasLate = true;
        Timer.setFieldValue(time_left, 3);
    }
    if (Timer.getFieldValue(time_left) <= 3)
        return;
    if ($set == 3 && $HintCount > 4 && gs_HintButton.isActive()) {
        routePress(gs_HintButton, "showHint");
        return;
    }
    if ($set == 4 && $Route::misses < 5) {
        $Route::misses++;
        clickAt(600, 5);
        return;
    }
    %room = sceneWindow2D.getSceneGraph();
    %object = routeThing(%room);
    if (!%object)
        return;
    if ($Route::object == %object) {
        // Its middle is outside its outline.
        $Route::byHand++;
        %object.onMouseDown(0, "0 0", 1);
    } else {
        clickAt(getWord(%object.getPosition(), 0) + 601, getWord(%object.getPosition(), 1) + 384);
    }
    $Route::object = %object;
    schedule(120, 0, "routeCheck", %object);
    $Route::unanswered = 0;
}

function routeCheck(%object) {
    if (!isObject(%object) || %object.getUseMouseEvents())
        return;
    %object.isFound = true;
    $Route::found++;
}

function routeMap() {
    if ($set > 15)
        %room = $roomE;
    else if (routeLeft($rooma) > 0)
        %room = $rooma;
    else if (routeLeft($roomb) > 0)
        %room = $roomb;
    else if (routeLeft($roomc) > 0)
        %room = $roomc;
    else if (routeLeft($roomd) > 0)
        %room = $roomd;
    if ($set == 5 && $numberofRooms_complete == 2 && !$Route::hasLeft) {
        $Route::hasLeft = true;
        routeTell("leaves, and comes back");
        routePress(gh_mapscreengui, "unload_set");
        return;
    }
    routePress(gh_mapscreengui, "load_room(" @ %room.getName());
}

function routeLook() {
    %dialog = Canvas.getObject(Canvas.getCount() - 1);
    %name = %dialog.getName();
    if ($Route::unanswered++ > 60) {
        routeTell("stuck at" SPC %name SPC "on day" SPC $set);
        quit();
        return;
    }
    if (%name !$= $Route::at) {
        // It comes up first, and what's behind it stops.
        $Route::at = %name;
        $Route::unanswered = 0;
        routeNext(300);
        return;
    }
    switch$ (%name) {
        case "SplashGui" or "introscreengui" or "IntroLettergui" or "assignmentLettergui":
            clickAt(500, 400);
        case "gh_instruct1gui":
            routePress(%dialog, "close_instructgui");
        case "gh_addplayergui":
            AddPlayer_textbox.setText($Route::player);
            routePress(%dialog, "add_player");
        case "gh_chooseplayergui":
            if ($Route::hasEnded)
                routePress(%dialog, "rollCredits");
            else {
                // The player that's there already is chosen, and gone on with.
                PlayerName_List.setSelected(0);
                CP_Accept_button::onClick(0);
            }
        case "gh_missionscreengui":
            if (mis_EndButton.isVisible())
                routePress(%dialog, "Game_Complete");
            else
                routePress(%dialog, "load_map");
        case "gh_mapscreengui":
            routeMap();
        case "gh_gamescreengui":
            routeSearch();
        case "gh_bonusOptiongui":
            routeTell("day" SPC $set SPC "done with" SPC Timer.getFieldValue(time_left) SPC "seconds left");
            routePress(%dialog, "close_dialog(gh_bonusoptiongui," @ ($set > 2) @ ")");
        case "gh_endofgamegui":
            $Route::hasEnded = true;
            routeTell("the culprit is" SPC $culprit_number);
            routePress(%dialog, "startMenuScreen");
        case "gh_credits":
            routeTell("the credits," SPC $Route::found SPC "things found," SPC $Route::byHand + 0 SPC "not by the mouse");
            schedule(1000, 0, "quit");
            return;
        default:
            if (%name $= "gh_suspectClearedgui" || %name $= "gh_suspectGuiltygui")
                routeTell("round" SPC $set SPC (%name $= "gh_suspectClearedgui" ? "clears one," : "finds the culprit,")
                          SPC $bonuspoints SPC "bonus points");
            routePress(%dialog, "close_dialog");
    }
    routeNext(150);
}

routeNext(500);
