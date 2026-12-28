#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""Plays the playthroughs' moves in Reluva's window, as a player's mouse.

The moves are taken from the play tool's trace, which says for each click
where it was and on what; the window is asked where the player is with the
developer key Shift+F12, which needs a build with developer keys and
debug_level 1 ("Developer: console output"). The mouse and keys go through
XTest, so this runs on X (Xvfb will do). See
docs/engines/phoenixvr/games/shmummy/TESTING.md.

    build/reluva-tool phoenixvr play <game> level1 <trace1> ... <trace5> > trace.log
    build/reluva shmummy > window.log 2>&1 &
    python3 -I tests/engines/phoenixvr/playthroughs/window.py trace.log window.log

where each <traceN> is levelN.txt with "trace" as its first line. With the
game at its logos or main menu it starts a new game; given a third argument,
it goes on from that action instead, the window where the action expects it.
Touching a file named "stop" in the working folder stops it between actions.
"""

import ctypes
import math
import os
import re
import sys
import time

# The main menu's New Game, on the 640 x 480 screen.
NEW_GAME = (262, 118)
# The frame's buttons, the bag and the notebook: their middles and half sizes, as the game has them.
FRAME_BUTTONS = ((65, 425, 31, 34), (155, 429, 22, 24))

_x11 = ctypes.CDLL("libX11.so.6")
_xtest = ctypes.CDLL("libXtst.so.6")
_x11.XOpenDisplay.restype = ctypes.c_void_p
_x11.XOpenDisplay.argtypes = [ctypes.c_char_p]
_display = ctypes.c_void_p(_x11.XOpenDisplay(None))
if not _display.value:
    sys.exit("no X display: set DISPLAY")

_KEYSYMS = {"space": 0x20, "Shift_L": 0xFFE1, "F12": 0xFFC9}


def _flush():
    _x11.XFlush(_display)


def key(name, down=None):
    """Presses and lets go of a key, or only one of them with `down`."""
    code = _x11.XKeysymToKeycode(_display, ctypes.c_ulong(_KEYSYMS[name]))
    for state in (True, False) if down is None else (down,):
        _xtest.XTestFakeKeyEvent(_display, code, state, 0)
        _flush()
        if down is None:
            time.sleep(0.05)


def button(down):
    _xtest.XTestFakeButtonEvent(_display, 1, down, 0)
    _flush()


def click():
    button(True)
    time.sleep(0.08)
    button(False)
    time.sleep(0.05)


def nudge(dx, dy):
    _xtest.XTestFakeRelativeMotionEvent(_display, int(dx), int(dy), 0)
    _flush()


def move(ux, uy, most=10, pause=0.02):
    """Moves the mouse by (ux, uy) of its own units, a few at a time.

    One big jump would be one event, and the window turns a pointer pushed
    past an edge by the frames it stays there, not by how far it went.
    """
    n = max(1, -(-max(abs(ux), abs(uy)) // most))
    done = (0, 0)
    for i in range(1, n + 1):
        to = (round(ux * i / n), round(uy * i / n))
        if to != done:
            nudge(to[0] - done[0], to[1] - done[1])
            time.sleep(pause)
        done = to


def actions(path):
    """The clicks, drags and waits of a trace, in order."""
    found = []
    verb = None
    warp = None
    click_line = re.compile(
        r"  click at (\S+) (\S+), the view at yaw \S+, pitch \S+, the pointer at (\S+) (\S+), "
        r"mode (\d), spot (-?\d+), in (\S+)")
    drag_line = re.compile(r"  drag from (\S+) (\S+) to (\S+) (\S+)")
    # The scripts' texts are in the game's code page.
    for line in open(path, encoding="latin-1"):
        if line.startswith("> "):
            verb = line[2:].split()[0]
            if verb == "wait":
                found.append(("wait", float(line.split()[2])))
            continue
        m = click_line.match(line)
        if m:
            g = m.groups()
            warp = g[6]
            found.append(("click", verb, float(g[0]), float(g[1]), float(g[2]), float(g[3]), int(g[4]),
                          int(g[5]), warp))
            continue
        m = drag_line.match(line)
        if m:
            found.append(("drag", *map(float, m.groups()), warp))
    return found


class Window:
    """The window's console, read as it's written, and what it says."""

    STATE = re.compile(r"phoenixvr: state (\S+) panel (-?\d+) mode (\d) view (\S+) (\S+) "
                       r"pointer (\S+) (\S+) (\S+) (\S+) spot (-?\d+)")

    def __init__(self, log, out):
        self.file = open(log, encoding="latin-1")
        self.file.seek(0, 2)
        self.out = out
        self.movie = False
        # The mouse's units in pixels of the 640 x 480 screen, which go with the window's size.
        self.scale = (0.96, 0.72)

    def say(self, *words):
        print(*words, file=self.out, flush=True)

    def lines(self):
        got = []
        while True:
            line = self.file.readline()
            if not line:
                return got
            line = line.rstrip("\n")
            got.append(line)
            if line.startswith("phoenixvr: movie over"):
                self.movie = False
            elif line.startswith("phoenixvr: movie "):
                self.movie = True
                self.say("  ", line)
            elif line.startswith("phoenixvr:") and " state " not in line:
                self.say("  ", line)

    def skip_movie(self):
        key("space")
        time.sleep(0.5)

    def query(self, timeout=1.2):
        """Where the player is, or None while a movie plays, which it skips."""
        self.lines()
        if self.movie:
            self.skip_movie()
            return None
        key("Shift_L", True)
        time.sleep(0.02)
        key("F12", True)
        time.sleep(0.03)
        key("F12", False)
        key("Shift_L", False)
        end = time.time() + timeout
        while time.time() < end:
            for line in self.lines():
                m = self.STATE.match(line)
                if m:
                    g = m.groups()
                    return dict(warp=g[0], panel=int(g[1]), mode=int(g[2]), vyaw=float(g[3]),
                                vpitch=float(g[4]), px=float(g[5]), py=float(g[6]), pyaw=float(g[7]),
                                ppitch=float(g[8]), spot=int(g[9]))
            if self.movie:
                self.skip_movie()
                return None
            time.sleep(0.02)
        return None

    def wait_warp(self, warp, timeout=30):
        end = time.time() + timeout
        st = None
        while time.time() < end:
            st = self.query()
            if st and st["warp"].lower() == warp.lower():
                return st
            time.sleep(0.2)
        raise RuntimeError("the window isn't in %s: %s" % (warp, st))

    def units(self, dx, dy):
        return round(dx / self.scale[0]), round(dy / self.scale[1])


def _rotate_x(v, a):
    return (v[0], v[1] * math.cos(a) - v[2] * math.sin(a), v[1] * math.sin(a) + v[2] * math.cos(a))


def _rotate_y(v, a):
    return (v[0] * math.cos(a) + v[2] * math.sin(a), v[1], -v[0] * math.sin(a) + v[2] * math.cos(a))


def screen_point(vyaw, vpitch, yaw, pitch):
    """Where a direction is on the screen, as the game's screenPoint finds it, or None if behind.

    The view's roll is taken as 0 and its field of view as the default, as the game's are
    unless a script zooms.
    """
    vyaw, vpitch, yaw, pitch = map(math.radians, (vyaw, vpitch, yaw, pitch))
    d = (math.sin(yaw) * math.sin(pitch), math.cos(yaw) * math.sin(pitch), -math.cos(pitch))
    e = _rotate_x(_rotate_y(_rotate_x(d, -math.pi / 2), vyaw), math.pi / 2 - vpitch)
    if e[2] >= 0:
        return None
    h = math.tan(1.4835299 * 48.12845230102539 * math.pi / 180 / 2)
    w = h * 640 / 480
    return ((e[0] / -e[2] / w + 1) * 320, (1 - e[1] / -e[2] / h) * 240)


def w180(a):
    return (a + 180) % 360 - 180


def aim_screen(win, st, tx, ty, warp):
    # A still's pointer goes where it's sent; the second look only checks.
    for _ in range(8):
        dx, dy = tx - st["px"], ty - st["py"]
        if abs(dx) <= 1.5 and abs(dy) <= 1.5:
            return st
        move(*win.units(dx, dy))
        time.sleep(0.08)
        st = win.wait_warp(warp)
    return st


def turn(win, st, tyaw, tpitch, warp):
    """Turns the view towards a direction: pushed at the edge until what's left is what it will coast.

    Pushed, the view turns faster each frame; let go, it slows by a tenth a frame, so it coasts
    on about half a second's worth of its speed at the window's frame rate.
    """
    dyaw, dp = w180(tyaw - st["vyaw"]), tpitch - st["vpitch"]
    across = abs(dyaw) > 12 or abs(dp) < 5
    s = (1 if dyaw > 0 else -1) if across else (-1 if dp > 0 else 1)
    if across:
        edge = 639 if s > 0 else 1
        move(win.units(edge - st["px"], 0)[0] + 10 * s, 0, most=40, pause=0.01)
    else:
        edge = 479 if s > 0 else 1
        move(0, win.units(0, edge - st["py"])[1] + 10 * s, most=40, pause=0.01)
    last, then, stuck = st, time.time(), 0
    for _ in range(200):
        for _ in range(3):
            nudge(30 * s, 0) if across else nudge(0, 30 * s)
            time.sleep(0.01)
        now = win.query()
        if not now or now["warp"].lower() != warp.lower():
            return win.wait_warp(warp)
        t = time.time()
        if across:
            left = w180(tyaw - now["vyaw"]) * s
            speed = w180(now["vyaw"] - last["vyaw"]) * s / max(0.01, t - then)
        else:
            left = (tpitch - now["vpitch"]) * -s
            speed = (now["vpitch"] - last["vpitch"]) * -s / max(0.01, t - then)
        last, then = now, t
        # At a clip the view stops turning.
        stuck = stuck + 1 if abs(speed) < 0.5 else 0
        if left < 20 + speed * 0.45 or stuck > 6:
            break
    if across:
        move(win.units(320 - edge, 0)[0], 0, most=40, pause=0.01)
    else:
        move(0, win.units(0, 240 - edge)[1], most=40, pause=0.01)
    time.sleep(0.5)
    return win.wait_warp(warp)


def on_frame_button(st, x, y):
    """Whether (x, y) is on one of the frame's buttons, with it shown: a press there is the button's."""
    return st["panel"] == 2 and any(abs(x - bx) <= hw + 4 and abs(y - by) <= hh + 4 for bx, by, hw, hh in FRAME_BUTTONS)


def aim_world(win, st, tyaw, tpitch, spot, warp):
    # The trace's direction, not its screen point: the window's view is turned its own way.
    for _ in range(60):
        if (spot >= 0 and st["spot"] == spot and 15 < st["px"] < 625 and 15 < st["py"] < 465 and
                not on_frame_button(st, st["px"], st["py"])):
            return st
        at = screen_point(st["vyaw"], st["vpitch"], tyaw, tpitch)
        # Kept from the edges, where the pointer would turn the view, and from the frame's buttons.
        if at and 25 < at[0] < 615 and 25 < at[1] < 455 and not on_frame_button(st, *at):
            if spot < 0 and abs(at[0] - st["px"]) <= 1.5 and abs(at[1] - st["py"]) <= 1.5:
                return st
            move(*win.units(at[0] - st["px"], at[1] - st["py"]))
            time.sleep(0.1)
            st = win.wait_warp(warp)
        else:
            st = turn(win, st, tyaw, tpitch, warp)
    raise RuntimeError("can't aim at spot %d in %s: %s" % (spot, warp, st))


def calibrate(win, st, warp):
    # In a still the pointer moves by the mouse alone, so a move there gives the scale.
    move(-60, -60)
    time.sleep(0.15)
    a = win.wait_warp(warp)
    move(120, 120)
    time.sleep(0.15)
    b = win.wait_warp(warp)
    if b["px"] > a["px"] and b["py"] > a["py"]:
        win.scale = ((b["px"] - a["px"]) / 120, (b["py"] - a["py"]) / 120)
    win.say("the mouse's unit:", win.scale)
    move(-60, -60)
    time.sleep(0.15)
    return win.wait_warp(warp)


def new_game(win):
    st = win.wait_warp("Main_Menu.vr", timeout=60)
    st = calibrate(win, st, "Main_Menu.vr")
    aim_screen(win, st, *NEW_GAME, "Main_Menu.vr")
    click()


def play(win, acts, first):
    for i in range(first, len(acts)):
        if os.path.exists("stop"):
            win.say("stopped at", i)
            return False
        a = acts[i]
        win.say(i, a)
        if a[0] == "wait":
            time.sleep(a[1])
            continue
        if a[0] == "drag":
            _, x0, y0, x1, y1, warp = a
            st = aim_screen(win, win.wait_warp(warp), x0, y0, warp)
            button(True)
            time.sleep(0.1)
            # Slowly, so each step of the window sees the cells it passes.
            move(*win.units(x1 - st["px"], y1 - st["py"]), most=4, pause=0.03)
            time.sleep(0.1)
            button(False)
            time.sleep(0.15)
            continue
        _, verb, sx, sy, pyaw, ppitch, mode, spot, warp = a
        st = win.wait_warp(warp)
        if st["mode"] != mode:
            win.say("  ! mode", st["mode"], "not", mode)
        # A panorama's hot spots by their direction; the frame's buttons, the inventory and
        # the stills by their screen points.
        if mode == 2 and verb in ("click", "sprite"):
            st = aim_world(win, st, pyaw, ppitch, spot, warp)
        else:
            st = aim_screen(win, st, sx, sy, warp)
        if st["spot"] != spot:
            win.say("  ! spot", st["spot"], "not", spot)
        click()
        time.sleep(0.25)
    return True


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    acts = actions(sys.argv[1])
    win = Window(sys.argv[2], sys.stdout)
    win.say("actions", len(acts))
    first = int(sys.argv[3]) if len(sys.argv) > 3 else 0
    if first == 0:
        new_game(win)
    if play(win, acts, first):
        win.say("done: the moves played; the game's end plays on")


if __name__ == "__main__":
    main()
