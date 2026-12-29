# Flight Unlimited Demo: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **Its exit list.** The list's last entry empties the window's messages
  and finds its own WM_QUIT. Its message loop then calls exit again.
  Read from the program; on the original, not seen
  ([the guard](../../records.md#the-exit-lists-guard)).

## Seen running, not traced in the code

- **The 8-bit modes.** Offered only 16- and 32-bit modes, the demo draws
  its 8-bit pixels into one at half the width, in the wrong colours. So
  it is offered the 8-bit modes first. Which mode it would choose with
  others offered, and why, isn't traced.
- **Its screens.** What it shows (the notice, the office at two sizes,
  its tour, the screens of the full game when quitting) is as Reluva
  ran it. It hasn't been compared with the demo on Windows 95.

## Inferred

- **Quitting on Windows 95.** The second run of the exit list would
  call address 0 there too, which faults. Settled by running the demo
  on Windows 95 and quitting.

## Guessed

None yet.

## Settled

None yet.
