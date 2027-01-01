# Quake II Test: testing

## Automated checks

### Unit tests

The engine's suites in `tests/engines/windows/unit/` take the test's
record with the others ([Flight Unlimited's testing](../flightunlimiteddemo/TESTING.md#unit-tests)):

| Suite | What it checks |
|---|---|
| `windows.unit.detection` | Each record as a row of detection's table, the launcher's hooks giving what the record says; "voodoo": the Voodoo a record with `kVoodooOpenGl` gets, by default and as the player's settings choose, and its two Glide options offered with that game alone |

What the test needed that Windows lacked here is tested where it's
stood in for, as a program calls it:

| Suite | What it checks |
|---|---|
| `common.unit.winsock` | "own network": a server's socket bound to every address and a player's at 127.0.0.1 trading datagrams over `net::LocalSockets`, as the test's do; streams to the machine itself; datagrams and binds for other addresses refused; the machine's name at 127.0.0.1 |
| `common.unit.windows` | "performance counter": its frequency; by default the milliseconds' clock in steps of 1,000; with `useFineCounter()`, readings 1.5 ms apart that move by at least that and fall between milliseconds, and the tick count with them |

### The game-files test

Not yet: what a run gives depends on the host's time, as the test keeps
its own, so it has no record to compare yet.

### What the automated checks don't cover

The test itself running. That's checked by hand, below.

## A playthrough by hand

With the test's folder (a copy, or with `-writes`):

```bash
build/reluva-tool windows run <folder> 60 /tmp/q2.ppm -every 5 -writes /tmp/q2-writes -keys 20:Escape,22:Return,24:Return
```

- The recorded demo: the player's view in
  `demo3`, with the status bar.
- At 20 seconds, Escape: the main menu (*Game*, *Video*, *Audio*,
  *Controls*, *Quit*).
- At 22 and 24 seconds, *Game* and its first skill: a map loads, and
  the player stands in it with a weapon.
- `/tmp/q2-writes/baseq2/save/` holds the game's own save.

Left for 150 seconds without keys, the demo plays to its end and stops
with its error, showing the console.

On the MiniGL: in a copy's `baseq2/config.cfg`, `set vid_ref "gl"` and
`set gl_driver "3dfxgl"`, then `-set glideboard=voodoo2,glide_video_filter=on`
for a Voodoo2 with its filter, and `minigl_drawing=glide` among them
for its triangles drawn by the board's pipeline. Its console log then names
"3Dfx Interactive Voodoo(tm)" as its renderer.

For the test's console log, add `set logfile 2` to a copy's
`baseq2/config.cfg`: it's written to `baseq2/qconsole.log`.

## Last checked

December 2026: the steps above, on the test's archive unpacked,
headless with `reluva-tool windows run`.
