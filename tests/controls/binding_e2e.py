#!/usr/bin/env python3
"""In-game tests for the Player Controls screen (key and controller binding).

Runs the real game with scripted keys (RACERS_AUTOKEY) and SDL virtual gamepads
(RACERS_VIRTUAL_PADS / RACERS_AUTOPAD), then checks the game's log and the controls.ini it
wrote. Needs a game installation and a display (Xvfb works):

    DISPLAY=:99 python3 tests/controls/binding_e2e.py --exe build/LEGORacers --path <gamedir>

Each case starts from a fresh controls.ini and takes about 20 seconds.
"""

import argparse
import configparser
import os
import re
import subprocess
import sys
import tempfile

# SDL scancodes
DOWN, UP, RETURN, ESC = 81, 82, 40, 41
KEY_G = 10
# SDL gamepad buttons / axes for RACERS_AUTOPAD (100 + axis = push axis fully positive)
PAD_A, PAD_B, PAD_X, PAD_Y, PAD_LB, PAD_RB = 0, 1, 2, 3, 9, 10
AXIS_LEFTX, AXIS_RIGHTX, AXIS_LT, AXIS_RT = 0, 2, 4, 5

# Main menu -> Options -> Player Controls (the screen is open at about 10.5 s).
# (Options: Music, Sound, Language, Player Controls, Credits since CPU OPPONENTS went away.)
TO_CONTROLS = [(6000, DOWN), (6200, DOWN), (6400, DOWN), (6600, RETURN),
               (9000, DOWN), (9200, DOWN), (9400, DOWN), (9800, RETURN)]
OPEN_AT = 11000


def row_keys(t, row):
    """Keys that move from the player title down to row `row` (0 = turn left) and open it."""
    keys = []
    for i in range(row + 1):
        keys.append((t, DOWN))
        t += 200
    keys.append((t, RETURN))
    return keys, t + 300


class Run:
    def __init__(self, log, ini_path):
        self.log = log
        self.ini_text = open(ini_path).read() if os.path.exists(ini_path) else ""
        self.ini = configparser.ConfigParser(inline_comment_prefixes=(";",), strict=False)
        self.ini.optionxform = str.lower
        if self.ini_text:
            self.ini.read_string(self.ini_text)

    def get(self, section, key):
        return self.ini.get(section, key, fallback=None)

    def lines(self, pattern):
        return re.findall(pattern, self.log)


def run_game(args, name, keys, pad=(), pads=2, ms=20000, ini=None):
    work = tempfile.mkdtemp(prefix="lr-bind-%s-" % name)
    ini_path = os.path.join(work, "controls.ini")
    if ini is not None:
        with open(ini_path, "w") as f:
            f.write(ini)
    env = dict(os.environ)
    env.update({
        "SDL_AUDIODRIVER": "dummy",
        "RACERS_CONTROLS": ini_path,
        "RACERS_VIRTUAL_PADS": str(pads),
        "RACERS_INPUT_LOG": "1",
        "RACERS_AUTOKEY": ",".join("%d:%d" % k for k in sorted(keys)),
        "RACERS_AUTOPAD": ",".join(":".join(str(v) for v in p) for p in sorted(pad)),
    })
    cmd = [args.exe, "--path", args.path, "-window", "-novideo"] + args.extra
    try:
        out = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=ms / 1000.0)
        log = out.stdout + out.stderr
    except subprocess.TimeoutExpired as e:
        log = (e.stdout or b"").decode(errors="replace") + (e.stderr or b"").decode(errors="replace")
    with open(os.path.join(work, "log.txt"), "w") as f:
        f.write(log)
    return Run(log, ini_path), work


# --- cases ------------------------------------------------------------------------------------
# Each returns a list of (ok, description).

def case_trigger_released_is_not_held(args):
    """Bind LT on one row, then open the next row and touch nothing: it must keep waiting.
    (The old bug: the game never saw a trigger or right stick let go, so LT stayed "held" and
    its repeats bound LT to every row opened afterwards.) The right stick, pulled and let go
    in the main menu, must not bind either."""
    k1, t = row_keys(OPEN_AT, 3)  # brake
    keys = TO_CONTROLS + k1 + [(t + 1400, DOWN), (t + 1600, RETURN)]  # then slide
    pad = [(4500, 1, 100 + AXIS_RIGHTX, 300), (t + 400, 1, 100 + AXIS_LT, 400)]
    run, work = run_game(args, "lt-stuck", keys, pad=pad, ms=t + 6000)
    bound = run.lines(r"Controls: player \d (\w+) = (.*)")
    return [
        (run.get("gamepad1", "brake") == "LT", "brake = LT (got %r)" % run.get("gamepad1", "brake")),
        (bool(run.lines(r"Controls: waiting for player 1 slide")), "row 'slide' opened"),
        (bound == [("brake", "Ctrl 1 - LT")], "only brake was bound (got %s)" % bound),
        (run.get("gamepad1", "slide") is None, "slide untouched (got %r)" % run.get("gamepad1", "slide")),
        (bool(run.lines(r"Controls: released Ctrl 1 - LT")), "the game saw LT let go"),
    ], work


def case_triggers_bind_as_triggers(args):
    """Pulling RT binds RT (not A); LT binds LT."""
    k1, t = row_keys(OPEN_AT, 2)
    keys = TO_CONTROLS + k1
    # accelerate: RT on pad 1, then brake (one row down): LT on pad 1
    keys += [(t + 1200, DOWN), (t + 1400, RETURN)]
    pad = [(t + 400, 1, 100 + AXIS_RT, 400), (t + 2000, 1, 100 + AXIS_LT, 400)]
    run, work = run_game(args, "triggers", keys, pad=pad, ms=t + 5000)
    return [
        (run.get("gamepad1", "accelerate") == "RT", "accelerate = RT (got %r)" % run.get("gamepad1", "accelerate")),
        (run.get("gamepad1", "brake") == "LT", "brake = LT (got %r)" % run.get("gamepad1", "brake")),
        (run.get("players", "player1") == "gamepad1", "player1 = gamepad1"),
        (bool(run.lines(r"Controls: player 1 accelerate = Ctrl 1 - RT")), "log: player 1 accelerate = Ctrl 1 - RT"),
    ], work


def case_each_pad_is_its_own(args):
    """Two pads: a press on pad 2 binds for pad 2 only and gives pad 2 to that player; player 2
    then binds on pad 1. No pad ends up with two players."""
    k1, t = row_keys(OPEN_AT, 5)  # powerup, player 1
    keys = TO_CONTROLS + k1
    pad = [(t + 400, 2, PAD_Y, 200)]
    # Player 2: title arrows (Up to the title, Right), then row 5 again.
    t2 = t + 1500
    keys += [(t2, UP), (t2 + 200, UP), (t2 + 400, UP), (t2 + 600, UP), (t2 + 800, UP), (t2 + 1000, UP),
             (t2 + 1200, 79)]
    k2, t3 = row_keys(t2 + 1600, 5)
    keys += k2
    pad += [(t3 + 400, 1, PAD_X, 200)]
    run, work = run_game(args, "two-pads", keys, pad=pad, ms=t3 + 4000)
    p1, p2 = run.get("players", "player1"), run.get("players", "player2")
    return [
        (run.get("gamepad2", "powerup") == "Y", "[gamepad2] powerup = Y (got %r)" % run.get("gamepad2", "powerup")),
        (run.get("gamepad1", "powerup") == "X", "[gamepad1] powerup = X (got %r)" % run.get("gamepad1", "powerup")),
        (p1 == "gamepad2", "player1 = gamepad2 (got %r)" % p1),
        (p2 == "gamepad1", "player2 = gamepad1 (got %r)" % p2),
        (bool(run.lines(r"Controls: player 1 powerup = Ctrl 2 - Y")), "log: player 1 powerup = Ctrl 2 - Y"),
        (bool(run.lines(r"Controls: player 2 powerup = Ctrl 1 - X")), "log: player 2 powerup = Ctrl 1 - X"),
    ], work


def case_held_button_does_not_bind(args):
    """A pad button held down while the row opens (and long after) never binds by itself:
    only a fresh press counts."""
    keys, t = row_keys(OPEN_AT, 4)  # slide
    pad = [(t - 1500, 1, PAD_LB, 4000)]  # held from before the row opens until well after
    run, work = run_game(args, "held", TO_CONTROLS + keys, pad=pad, ms=t + 4000)
    return [
        (run.get("gamepad1", "slide") is None, "slide not bound by a held LB (got %r)" % run.get("gamepad1", "slide")),
        (not run.lines(r"Controls: player 1 slide = "), "no binding logged"),
    ], work


def case_one_press_one_binding(args):
    """One press binds once: the release of that press must not open the row again."""
    keys, t = row_keys(OPEN_AT, 7)  # camera
    pad = [(t + 400, 1, PAD_RB, 300)]
    run, work = run_game(args, "once", TO_CONTROLS + keys, pad=pad, ms=t + 4000)
    waits = run.lines(r"Controls: waiting for player 1 camera")
    return [
        (run.get("gamepad1", "camera") == "RB", "camera = RB (got %r)" % run.get("gamepad1", "camera")),
        (len(waits) == 1, "row opened once (opened %d times)" % len(waits)),
    ], work


def case_keyboard_and_escape(args):
    """A key binds to the player's keyboard set; Esc cancels and keeps the old key."""
    k1, t = row_keys(OPEN_AT, 8)  # hud (the last row)
    keys = TO_CONTROLS + k1 + [(t + 400, KEY_G)]
    # The row above (camera): open it and press Esc.
    keys += [(t + 1200, UP), (t + 1400, RETURN), (t + 1900, ESC)]
    run, work = run_game(args, "keys", keys, ms=t + 4500)
    return [
        (run.get("keyboard1", "hud") == "G", "keyboard1 hud = G (got %r)" % run.get("keyboard1", "hud")),
        (bool(run.lines(r"Controls: player 1 hud = key G")), "log: player 1 hud = key G"),
        (bool(run.lines(r"Controls: waiting for player 1 camera")), "row 'camera' opened"),
        (run.get("keyboard1", "camera") == "Tab", "Esc kept camera = Tab (got %r)" % run.get("keyboard1", "camera")),
        (not run.lines(r"Controls: player 1 camera = "), "Esc bound nothing"),
    ], work


CASES = [
    case_trigger_released_is_not_held,
    case_triggers_bind_as_triggers,
    case_each_pad_is_its_own,
    case_held_button_does_not_bind,
    case_one_press_one_binding,
    case_keyboard_and_escape,
]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--exe", required=True)
    parser.add_argument("--path", required=True, help="game installation (LEGO.JAM)")
    parser.add_argument("-k", help="run only cases whose name contains this")
    parser.add_argument("extra", nargs="*", help="extra game arguments")
    args = parser.parse_args()
    failed = 0
    for case in CASES:
        if args.k and args.k not in case.__name__:
            continue
        results, work = case(args)
        bad = [d for ok, d in results if not ok]
        failed += bool(bad)
        print("%s %s  (%s)" % ("FAIL" if bad else "ok  ", case.__name__[5:], work))
        for ok, d in results:
            print("    %s %s" % ("+" if ok else "-", d))
    print("%d failed" % failed)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
