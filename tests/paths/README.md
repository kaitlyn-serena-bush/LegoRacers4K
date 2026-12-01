# Menu path tests

Every way a player can move through the menus, written down as a tree (below) and as data
(`paths.py`, one `Path` per walk). `run_paths.py` plays each walk in the real game, headless, and
checks that it ends where it should (a menu screen, a running race, the pause menu, a dialog, or
the game closed) without crashing, hanging or quitting.

## Running

Needs a Linux build, the game data and a display server (Xvfb, xdotool). In a `lr4k-modern-linux`
container with the game data at `/g`, HD art at `/hd`, fonts at `/fonts`:

```bash
python3 tests/paths/run_paths.py --exe /build/lin/LEGORacers --path /g --hd /hd \
    --fonts /fonts/alt/sets --seeds <seeds> --out /tmp/paths -j 8      # all paths, ~5 min
python3 tests/paths/run_paths.py ... build/ multi/single             # only names containing these
python3 tests/paths/run_paths.py ... --gdb single/circuit            # backtrace on a crash
python3 tests/paths/run_paths.py --list                              # the paths and their endings
```

Each path gets its own Xvfb display and a fresh save folder copied from a seed in `--seeds`:
`racers3` (three saved racers: `<home>/isledecomp/racers/Save/...`) or `fresh` (empty, a first
start). Per-path logs land in `--out/<path name>/log.txt`, the summary in `--out/results.txt`.
A failing path says which step it was stuck on and the last state the game reported.

## How a path is driven

The game reports its state through `LEGORacers/src/app/pathprobe.cpp` (menu screen opened, dialogs
open, race running, race paused) as `[path] ...` log lines. `RACERS_PATHSCRIPT` holds the walk:
wait steps (`s:<screen>`, `r`, `p:0|1`, `d:<n>`) hold the script until the game is there, so the
walks do not depend on load times. Key steps are SDL scancodes (`k:81:3` = Down three times),
`t:TEXT` types, `w:MS` waits, `b:P:B` presses button B on virtual pad P (`RACERS_VIRTUAL_PADS`),
`m` waits until the race has logged how far every racer moved 15 s in (`[path] racer N slot S
control C route R moved D`; a `cpus_drive(n)` ending checks that each of the n CPUs drove away from
its grid slot). Screen ids are in `LEGORacers/include/menu/menuscreenid.h`.

## The map

Keys: arrows move the focus (Up/Down wrap), Enter or Space presses, Esc = the screen's BACK.
`0x30` (save) flashes past on most transitions and is not a stop. Paths in **bold** are in
`paths.py`.

```
Boot: legal 0x28 -> load 0x2d -> MAIN MENU 0x02
MAIN MENU 0x02   BUILD | SINGLE PLAYER | MULTIPLAYER | OPTIONS | QUIT   (Esc: nothing)
|  idle 60 s -> demo race, any key -> main menu ......................... main/idle-demo-race
|  QUIT (or Up from BUILD, wraps) -> game closes ......................... main/quit, main/up-wraps-to-quit
|
+- BUILD -> GARAGE 0x03   NEW RACER card + 3x3 racer cards (Left/Right browse)
|  |   focus: NEW RACER, BUILD DRIVER, BUILD CAR, TEST DRIVE, COPY, DELETE, BACK
|  |   no saved racers: only NEW RACER <-> BACK ............................ build/empty/*
|  +- Esc / BACK -> main ................................................. build/esc, build/back-button
|  +- NEW RACER -> BUILD DRIVER 0x0f (new-racer flow)
|  |   +- Esc -> new racer dropped, garage .................................. build/new-racer/driver-esc
|  |   +- tabs Q/E, arrows, M mix, Enter DONE -> BUILD CAR 0x0e ............. build/new-racer/driver-tabs-mix-done
|  |       +- Esc -> back to BUILD DRIVER (car kept) ........................ build/new-racer/car-esc-back-to-driver
|  |       +- F1/H help, Esc closes ......................................... build/new-racer/car-help
|  |       +- C/B/P tabs, arrows pick, WASD move, Q/E turn, Space place, Tab . build/new-racer/car-chassis-and-bricks
|  |       +- NAME & FINISH / TEST DRIVE: mouse or pad START only (see Gaps)
|  +- BUILD DRIVER -> 0x0f; Esc -> garage; DONE -> garage .................. build/driver/*
|  +- BUILD CAR -> 0x0e; Esc -> garage (changes dropped) .................... build/car/*
|  +- TEST DRIVE -> race "test" ............................................. build/test-drive
|  |   +- pause: CONTINUE / RESTART / QUIT -> garage ........................ build/test-drive/pause-*
|  +- COPY -> "NAME 2" added, garage ........................................ build/copy
|  +- DELETE -> dialog DELETE / KEEP (KEEP focused) ......................... build/delete/*, build/copy-then-delete
|
+- SINGLE PLAYER -> CIRCUIT 0x05   title = mode (Left/Right: CIRCUIT 0x05 / SINGLE RACE 0x06 / TIME TRIAL 0x1d)
|  |   rows: title, grid (circuits 4 + 3, races 7 + 6), BACK
|  +- Esc / BACK -> main ................................................... single/esc, single/back-button
|  +- mode Left/Right ....................................................... single/mode-*
|  +- CIRCUIT cell -> PICK RACER 0x13 -> circuit intro 0x1f..0x24 (any key skips) -> race
|  |   +- Esc on PICK RACER -> circuit screen ............................... single/circuit/pick-esc
|  |   +- race: pause QUIT -> main, RESTART ................................ single/circuit/race-*
|  |   +- ROCKET RACER'S RALLY (row 2, last) -> 0x25 intro -> race ......... single/circuit/rocket-racer
|  +- SINGLE RACE cell -> PICK RACER (Left/Right racer, Esc back) -> race ... single/race/*
|  +- TIME TRIAL cell -> PICK RACER -> race (no CPUs) ....................... single/time-trial/*
|  +- no saved racers: the shipped racers are listed ......................... single/race/no-saved-racers
|
+- MULTIPLAYER -> MULTIPLAYER SINGLE 0x06 (Left/Right title: MULTIPLAYER CIRCUIT 0x05, 6 circuits)
|  |   rows: title, grid, 2/3/4 PLAYERS, 1-5 LAPS, BACK
|  +- Esc / BACK -> main ................................................... multi/esc, multi/back-button
|  +- players / laps pickers ................................................ multi/players-and-laps
|  +- cell -> JOIN 0x1e: accelerate joins (P1 keys Up, P2 keypad 8), Left/Right racer,
|      accelerate again = READY, brake = NOT READY / LEAVE, Esc -> back
|      +- all joined players ready -> race (6-car grid) ...................... multi/single/2p-*, multi/circuit/*
|          every CPU drives off the grid: 2 players on all 13 tracks, 3 and 4 (pads) .. */cpus-drive*
|      +- one ready, one not -> waits ...................................... multi/single/one-ready-waits
|
+- OPTIONS -> 0x08   MUSIC, SOUND, LANGUAGE, CONTROLS, CREDITS, BACK
   +- Esc / BACK -> main ................................................... options/esc, options/back-button
   +- volumes Left/Right ................................................... options/volumes
   +- LANGUAGE Left/Right reloads the screen ................................ options/language-cycle
   +- CONTROLS -> 0x0a: title = player (Left/Right), Enter on a row waits for a key (Esc cancels)
   |                                                                          options/controls-*
   +- CREDITS -> 0x27, any key -> options ................................... options/credits-skip
```

## Gaps (not reachable with a keyboard, or not covered)

- Build Car's NAME & FINISH and TEST DRIVE answer only a mouse click or pad START, so a new racer
  cannot be finished with the keyboard alone; the paths stop at the Build Car screen.
- Players 3 and 4 have no keyboard keys by default, so 3- and 4-player joins use virtual pads
  (`b:` steps); only the cpus-drive paths walk them.
- Races are not driven to the finish line (circuit endings, awards and time-trial records).
- Mouse and touch are not covered.
