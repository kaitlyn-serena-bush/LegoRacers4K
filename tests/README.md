# Tests

## Unit tests (ctest)

`racers_controls_tests` checks the controls.ini layer (`LEGORacers/src/app/coopcontrols.cpp`):
key and pad names (RT and LT are separate axis buttons), saving bindings per keyboard set and
per pad, giving a pad to one player (`CoopControls_AssignPad`), and which device each player
races with for every combination of plugged-in pads (`CoopControls_ResolveDevice`), including
hand-edited `[players]` sections. No pad may ever drive two players.

```bash
cmake --build build --target racers_controls_tests
ctest --test-dir build -R controls --output-on-failure
```

## In-game binding tests

`controls/binding_e2e.py` runs the game with scripted keys and SDL virtual gamepads and checks
the Player Controls screen through the game log and the controls.ini it writes: a trigger that
was let go is not held, RT/LT bind as RT/LT, two pads bind separately and each goes to one
player, a held button or the release of a press never binds, keys bind and Esc cancels. It needs
a game installation and a display (Xvfb works), about two minutes in all:

```bash
DISPLAY=:99 python3 tests/controls/binding_e2e.py --exe build/LEGORacers --path <gamedir> -- --renderer opengl3
```

## Menu path tests

`paths/run_paths.py` walks every menu path a player can take (build, single player, multiplayer,
options, pause menu, back/Esc at each step) in the real game, headless, and checks where each walk
ends. The map of paths and how to run them: `paths/README.md`.
