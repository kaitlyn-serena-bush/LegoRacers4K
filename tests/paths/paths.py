"""The user path map, as data. Each Path is one walk from the main menu; tests/paths/PATHS.md
explains the tree. Screen ids: LEGORacers/include/menu/menuscreenid.h."""

# SDL scancodes
UP, DOWN, LEFT, RIGHT, ENTER, ESC, TAB, SPACE = 82, 81, 80, 79, 40, 41, 43, 44
KEY_W, KEY_S, KEY_A, KEY_D, KEY_Q, KEY_E, KEY_M, KEY_H, F1 = 26, 22, 4, 7, 20, 8, 16, 11, 58
KEY_B, KEY_C, KEY_P = 5, 6, 19
KP_8, KP_5, KP_6, KP_ENTER = 96, 93, 94, 88

# Screens
MAIN, GARAGE, VERSUS_SETUP, CIRCUIT_RACE, SINGLE_RACE, OPTIONS = 0x02, 0x03, 0x04, 0x05, 0x06, 0x08
CONTROL1, CONTROL2, CAR_BUILD, EDIT_DRIVER, DRIVER_LICENSE = 0x0A, 0x0B, 0x0E, 0x0F, 0x10
PICK_RACER, TIME_TRIAL, MULTI_PICK, CREDITS, PICK_LANGUAGE, NEW_RACER = 0x13, 0x1D, 0x1E, 0x27, 0x2C, 0x90
CIRCUIT1 = 0x1F

NAMES = {
    0x02: "main menu", 0x03: "build menu (garage)", 0x04: "versus setup", 0x05: "circuit race",
    0x06: "single race", 0x08: "options", 0x0A: "player controls 1", 0x0B: "player controls 2",
    0x0E: "build car", 0x0F: "build driver", 0x10: "driver license", 0x13: "pick racer",
    0x1D: "time trial", 0x1E: "multiplayer pick", 0x27: "credits", 0x2C: "pick language",
    0x90: "new racer",
}


class Path:
    def __init__(self, name, steps, end, seed="racers3", pads=0, timeout=90, linger=2.5, shots=False):
        self.name = name
        self.steps = steps
        self.end = end
        self.seed = seed
        self.pads = pads
        self.timeout = timeout
        self.linger = linger
        self.shots = shots

    def script(self):
        return ",".join(self.steps)


def s(screen):
    return "s:%x" % screen


def k(key, n=1):
    return "k:%d" % key if n == 1 else "k:%d:%d" % (key, n)


def screen(id, dialogs=0):
    return ("screen", id, dialogs)


def describe_end(end):
    if end[0] == "screen":
        return "%s (0x%02x)%s" % (NAMES.get(end[1], "?"), end[1], " + %d dialog(s)" % end[2] if end[2] else "")
    return end[0]


RACE = ("race",)
PAUSE = ("pause",)
QUIT = ("quit",)


def cpus_drive(cpus):
    """A running race in which each of the `cpus` CPU racers drove away from its grid slot."""
    return ("cpus_drive", cpus)

# Pause menu: CONTINUE, RESTART, QUIT (focus on CONTINUE, Up/Down wrap).
PAUSE_QUIT = [k(ESC), "p:1", k(DOWN, 2), k(ENTER)]
PAUSE_RESTART = [k(ESC), "p:1", k(DOWN), k(ENTER), "r"]
PAUSE_CONTINUE = [k(ESC), "p:1", k(ENTER), "p:0"]

TO_BUILD = [s(MAIN), k(ENTER), s(GARAGE)]
TO_SINGLE = [s(MAIN), k(DOWN), k(ENTER), s(CIRCUIT_RACE)]          # opens on CIRCUIT
TO_MULTI = [s(MAIN), k(DOWN, 2), k(ENTER), s(SINGLE_RACE)]         # opens on MULTIPLAYER SINGLE
TO_OPTIONS = [s(MAIN), k(DOWN, 3), k(ENTER), s(OPTIONS)]
# Garage focus order: NEW RACER, BUILD DRIVER, BUILD CAR, TEST DRIVE, COPY, DELETE, BACK
G_DRIVER, G_CAR, G_TEST, G_COPY, G_DELETE = 1, 2, 3, 4, 5
# Versus pick: keyboard set 1 accelerate (Up) joins / readies, brake (Down) leaves; set 2 = keypad 8 / 5.
TWO_JOIN_READY = [s(MULTI_PICK), k(UP), k(UP), k(KP_8), k(KP_8)]


def track(i, row_length):
    """From a picker's title row to grid cell i (rows of row_length cells)."""
    row, col = divmod(i, row_length)
    return [k(DOWN, row + 1)] + ([k(RIGHT, col)] if col else [])


def PLAYERS(n):
    """On MULTIPLAYER SINGLE / CIRCUIT: set 2/3/4 PLAYERS (row under the two grid rows) to n, then back to
    the first track."""
    # One Right at a time: a quick second Right on the picker is sometimes not taken.
    return [k(DOWN, 3)] + [k(RIGHT), "w:400"] * (n - 2) + [k(UP, 2)]


def join_ready(pads):
    """Versus pick with 2 + `pads` players: keyboard sets 1 and 2 join, then players 3 and 4 (no keys:
    virtual pads, A = button 0) join and ready, then the keyboard players ready, which starts the race."""
    steps = [s(MULTI_PICK), k(UP), k(KP_8)]
    for pad in range(1, pads + 1):
        steps += ["b:%d:0" % pad, "b:%d:0" % pad, "w:500"]
    return steps + [k(UP), k(KP_8)]


def garage(item):
    return TO_BUILD + [k(DOWN, item), k(ENTER)]


PATHS = [
    # ---- Main menu
    Path("main/quit", [s(MAIN), k(DOWN, 4), k(ENTER)], QUIT),
    Path("main/up-wraps-to-quit", [s(MAIN), k(UP), k(ENTER)], QUIT),
    Path("main/esc-does-nothing", [s(MAIN), k(ESC), "w:1500"], screen(MAIN)),
    Path("main/idle-demo-race/any-key-back", [s(MAIN), "r", k(SPACE), s(MAIN)], screen(MAIN), timeout=150),

    # ---- Build menu (garage), 3 saved racers
    Path("build/esc", TO_BUILD + [k(ESC), s(MAIN)], screen(MAIN)),
    Path("build/back-button", TO_BUILD + [k(UP), k(ENTER), s(MAIN)], screen(MAIN)),
    Path("build/browse-racers", TO_BUILD + [k(DOWN), k(RIGHT, 4), k(LEFT, 6), "w:1000"], screen(GARAGE)),
    Path("build/new-racer", TO_BUILD + [k(ENTER), s(EDIT_DRIVER)], screen(EDIT_DRIVER)),
    Path("build/new-racer/driver-esc", TO_BUILD + [k(ENTER), s(EDIT_DRIVER), k(ESC), s(GARAGE)], screen(GARAGE)),
    Path("build/new-racer/driver-tabs-mix-done",
         TO_BUILD + [k(ENTER), s(EDIT_DRIVER), k(KEY_E), k(RIGHT, 2), k(DOWN), k(KEY_E), k(KEY_M), k(KEY_Q, 3),
                     k(LEFT), k(ENTER), s(CAR_BUILD)], screen(CAR_BUILD)),
    Path("build/new-racer/car-esc-back-to-driver",
         TO_BUILD + [k(ENTER), s(EDIT_DRIVER), k(ENTER), s(CAR_BUILD), k(ESC), s(EDIT_DRIVER)], screen(EDIT_DRIVER)),
    Path("build/new-racer/car-help", TO_BUILD + [k(ENTER), s(EDIT_DRIVER), k(ENTER), s(CAR_BUILD), k(F1), "w:800",
                                                 k(ESC), "w:800"], screen(CAR_BUILD)),
    Path("build/new-racer/car-chassis-and-bricks",
         TO_BUILD + [k(ENTER), s(EDIT_DRIVER), k(ENTER), s(CAR_BUILD), k(RIGHT, 2), k(SPACE), "w:800", k(KEY_B),
                     k(RIGHT, 3), k(KEY_W), k(KEY_D, 2), k(KEY_Q), k(SPACE), k(KEY_P), k(RIGHT), k(SPACE),
                     k(TAB), "w:800"], screen(CAR_BUILD)),
    Path("build/driver/esc", garage(G_DRIVER) + [s(EDIT_DRIVER), k(ESC), s(GARAGE)], screen(GARAGE)),
    Path("build/driver/change-done", garage(G_DRIVER) + [s(EDIT_DRIVER), k(RIGHT), k(KEY_E), k(DOWN), k(ENTER),
                                                         s(GARAGE)], screen(GARAGE)),
    Path("build/car/esc", garage(G_CAR) + [s(CAR_BUILD), k(ESC), s(GARAGE)], screen(GARAGE)),
    Path("build/car/edit-esc", garage(G_CAR) + [s(CAR_BUILD), k(KEY_B), k(RIGHT), k(SPACE), k(KEY_A), k(SPACE),
                                                k(F1), "w:600", k(KEY_H), "w:600", k(ESC), s(GARAGE)], screen(GARAGE)),
    Path("build/test-drive", garage(G_TEST) + ["r"], RACE),
    Path("build/test-drive/pause-quit", garage(G_TEST) + ["r"] + PAUSE_QUIT + [s(GARAGE)], screen(GARAGE)),
    Path("build/test-drive/pause-restart", garage(G_TEST) + ["r"] + PAUSE_RESTART, RACE),
    Path("build/test-drive/pause-continue", garage(G_TEST) + ["r"] + PAUSE_CONTINUE, RACE),
    Path("build/copy", garage(G_COPY) + ["w:1500", s(GARAGE)], screen(GARAGE)),
    Path("build/delete/keep", garage(G_DELETE) + ["d:1", k(ENTER), "d:0"], screen(GARAGE)),
    Path("build/delete/delete", garage(G_DELETE) + ["d:1", k(UP), k(ENTER), "d:0", s(GARAGE)], screen(GARAGE)),
    Path("build/copy-then-delete", garage(G_COPY) + ["w:1500", s(GARAGE), k(DOWN, G_DELETE), k(ENTER), "d:1", k(UP),
                                                     k(ENTER), "d:0"], screen(GARAGE)),
    Path("build/empty/esc", TO_BUILD + [k(ESC), s(MAIN)], screen(MAIN), seed="fresh"),
    Path("build/empty/new-racer", TO_BUILD + [k(ENTER), s(EDIT_DRIVER), k(ENTER), s(CAR_BUILD)], screen(CAR_BUILD),
         seed="fresh"),
    Path("build/empty/back-button", TO_BUILD + [k(DOWN), k(ENTER), s(MAIN)], screen(MAIN), seed="fresh"),

    # ---- Single player: CIRCUIT / SINGLE RACE / TIME TRIAL (Left/Right on the title)
    Path("single/esc", TO_SINGLE + [k(ESC), s(MAIN)], screen(MAIN)),
    Path("single/back-button", TO_SINGLE + [k(UP), k(ENTER), s(MAIN)], screen(MAIN)),
    Path("single/mode-right", TO_SINGLE + [k(RIGHT), s(SINGLE_RACE)], screen(SINGLE_RACE)),
    Path("single/mode-right-right", TO_SINGLE + [k(RIGHT), s(SINGLE_RACE), k(RIGHT), s(TIME_TRIAL)],
         screen(TIME_TRIAL)),
    Path("single/mode-left-and-back", TO_SINGLE + [k(RIGHT), s(SINGLE_RACE), k(LEFT), s(CIRCUIT_RACE)],
         screen(CIRCUIT_RACE)),
    Path("single/circuit/pick-esc", TO_SINGLE + [k(DOWN), k(ENTER), s(PICK_RACER), k(ESC), s(CIRCUIT_RACE)],
         screen(CIRCUIT_RACE)),
    Path("single/circuit/race-quit", TO_SINGLE + [k(DOWN), k(ENTER), s(PICK_RACER), k(ENTER), s(CIRCUIT1),
                                                  k(ENTER), "r"] + PAUSE_QUIT + [s(MAIN)], screen(MAIN)),
    Path("single/circuit/race-restart", TO_SINGLE + [k(DOWN), k(ENTER), s(PICK_RACER), k(ENTER), s(CIRCUIT1),
                                                     k(ENTER), "r"] + PAUSE_RESTART, RACE),
    Path("single/circuit/rocket-racer", TO_SINGLE + [k(DOWN, 2), k(RIGHT, 2), k(ENTER), s(PICK_RACER), k(ENTER),
                                                     s(0x25), k(ENTER), "r"], RACE),
    Path("single/circuit/row1-right-end", TO_SINGLE + [k(DOWN), k(RIGHT, 5), k(ENTER), s(PICK_RACER), k(ENTER),
                                                       "r"], RACE),
    Path("single/race/pick-change-racer-esc", TO_SINGLE + [k(RIGHT), s(SINGLE_RACE), k(DOWN), k(ENTER),
                                                           s(PICK_RACER), k(RIGHT), k(LEFT, 2), k(ESC),
                                                           s(SINGLE_RACE)], screen(SINGLE_RACE)),
    Path("single/race/race-quit", TO_SINGLE + [k(RIGHT), s(SINGLE_RACE), k(DOWN), k(ENTER), s(PICK_RACER), k(ENTER),
                                               "r"] + PAUSE_QUIT + [s(MAIN)], screen(MAIN)),
    Path("single/race/second-row-track", TO_SINGLE + [k(RIGHT), s(SINGLE_RACE), k(DOWN, 2), k(RIGHT, 5), k(ENTER),
                                                      s(PICK_RACER), k(ENTER), "r"], RACE),
    Path("single/race/pause-continue", TO_SINGLE + [k(RIGHT), s(SINGLE_RACE), k(DOWN), k(ENTER), s(PICK_RACER),
                                                    k(ENTER), "r"] + PAUSE_CONTINUE, RACE),
    Path("single/time-trial/race-quit", TO_SINGLE + [k(RIGHT), s(SINGLE_RACE), k(RIGHT), s(TIME_TRIAL), k(DOWN),
                                                     k(ENTER), s(PICK_RACER), k(ENTER), "r"] + PAUSE_QUIT +
         [s(MAIN)], screen(MAIN)),
    Path("single/time-trial/race-restart", TO_SINGLE + [k(RIGHT), s(SINGLE_RACE), k(RIGHT), s(TIME_TRIAL), k(DOWN),
                                                        k(ENTER), s(PICK_RACER), k(ENTER), "r"] + PAUSE_RESTART,
         RACE),
    Path("single/race/no-saved-racers", TO_SINGLE + [k(RIGHT), s(SINGLE_RACE), k(DOWN), k(ENTER), s(PICK_RACER),
                                                     k(ENTER), "r"], RACE, seed="fresh"),
    Path("single/race-quit-then-build", TO_SINGLE + [k(RIGHT), s(SINGLE_RACE), k(DOWN), k(ENTER), s(PICK_RACER),
                                                     k(ENTER), "r"] + PAUSE_QUIT + TO_BUILD + [k(ESC), s(MAIN)],
         screen(MAIN)),

    # ---- Multiplayer: MULTIPLAYER SINGLE (0x06) / MULTIPLAYER CIRCUIT (0x05), then the join screen
    Path("multi/esc", TO_MULTI + [k(ESC), s(MAIN)], screen(MAIN)),
    Path("multi/back-button", TO_MULTI + [k(UP), k(ENTER), s(MAIN)], screen(MAIN)),
    Path("multi/players-and-laps", TO_MULTI + [k(DOWN, 3), k(RIGHT, 3), k(LEFT), k(DOWN), k(RIGHT, 6), k(LEFT, 2),
                                               "w:800"], screen(SINGLE_RACE)),
    Path("multi/to-circuit", TO_MULTI + [k(LEFT), s(CIRCUIT_RACE)], screen(CIRCUIT_RACE)),
    Path("multi/single/join-esc", TO_MULTI + [k(DOWN), k(ENTER), s(MULTI_PICK), k(ESC), s(SINGLE_RACE)],
         screen(SINGLE_RACE)),
    Path("multi/single/join-leave", TO_MULTI + [k(DOWN), k(ENTER), s(MULTI_PICK), k(UP), k(RIGHT), k(DOWN),
                                                "w:800"], screen(MULTI_PICK)),
    Path("multi/single/ready-unready", TO_MULTI + [k(DOWN), k(ENTER), s(MULTI_PICK), k(UP), k(UP), k(DOWN),
                                                   "w:800"], screen(MULTI_PICK)),
    Path("multi/single/one-ready-waits", TO_MULTI + [k(DOWN), k(ENTER), s(MULTI_PICK), k(UP), k(UP), k(KP_8),
                                                     "w:2000"], screen(MULTI_PICK)),
    Path("multi/single/2p-race", TO_MULTI + [k(DOWN), k(ENTER)] + TWO_JOIN_READY + ["r"], RACE),
    Path("multi/single/2p-race-quit", TO_MULTI + [k(DOWN), k(ENTER)] + TWO_JOIN_READY + ["r"] + PAUSE_QUIT +
         [s(MAIN)], screen(MAIN)),
    Path("multi/single/2p-race-restart", TO_MULTI + [k(DOWN), k(ENTER)] + TWO_JOIN_READY + ["r"] + PAUSE_RESTART,
         RACE),
    Path("multi/single/2p-change-racers", TO_MULTI + [k(DOWN), k(ENTER), s(MULTI_PICK), k(UP), k(RIGHT, 2), k(UP),
                                                      k(KP_8), k(KP_6), k(KP_8), "r"], RACE),
    Path("multi/circuit/2p-race-quit", TO_MULTI + [k(LEFT), s(CIRCUIT_RACE), k(DOWN), k(ENTER)] + TWO_JOIN_READY +
         ["r"] + PAUSE_QUIT + [s(MAIN)], screen(MAIN)),
    Path("multi/circuit/last-circuit", TO_MULTI + [k(LEFT), s(CIRCUIT_RACE), k(DOWN, 2), k(RIGHT, 2), k(ENTER)] +
         TWO_JOIN_READY + ["r"], RACE),

    # Every CPU drives off its grid slot: a CPU needs a route recorded from the slot it starts on, and
    # most tracks have none from slot 0 (the single player's slot). Every versus track for two players
    # (the CPU on slot 0 bug only showed on 9 of the 13), the first track for three and four players.
    Path("single/race/cpus-drive", TO_SINGLE + [k(RIGHT), s(SINGLE_RACE), k(DOWN), k(ENTER), s(PICK_RACER),
                                                k(ENTER), "r", "m"], cpus_drive(5), timeout=150),
] + [
    Path("multi/single/2p-cpus-drive/track-%02d" % i, TO_MULTI + track(i, 7) + [k(ENTER)] + TWO_JOIN_READY +
         ["r", "m"], cpus_drive(4), timeout=150) for i in range(13)
] + [
    Path("multi/single/3p-cpus-drive", TO_MULTI + PLAYERS(3) + [k(ENTER)] + join_ready(1) + ["r", "m"],
         cpus_drive(3), pads=1, timeout=150),
    Path("multi/single/4p-cpus-drive", TO_MULTI + PLAYERS(4) + [k(ENTER)] + join_ready(2) + ["r", "m"],
         cpus_drive(2), pads=2, timeout=150),
    Path("multi/circuit/2p-cpus-drive", TO_MULTI + [k(LEFT), s(CIRCUIT_RACE)] + track(1, 3) + [k(ENTER)] +
         TWO_JOIN_READY + ["r", "m"], cpus_drive(4), timeout=150),

    # ---- Options
    Path("options/esc", TO_OPTIONS + [k(ESC), s(MAIN)], screen(MAIN)),
    Path("options/back-button", TO_OPTIONS + [k(UP), k(ENTER), s(MAIN)], screen(MAIN)),
    Path("options/volumes", TO_OPTIONS + [k(LEFT, 3), k(RIGHT), k(DOWN), k(LEFT, 2), k(RIGHT, 5), "w:800"],
         screen(OPTIONS)),
    Path("options/language-cycle", TO_OPTIONS + [k(DOWN, 2), k(RIGHT), "w:2500", s(OPTIONS), k(LEFT), "w:2500",
                                                 s(OPTIONS)], screen(OPTIONS)),
    Path("options/controls-esc", TO_OPTIONS + [k(DOWN, 3), k(ENTER), s(CONTROL1), k(ESC), s(OPTIONS)],
         screen(OPTIONS)),
    Path("options/controls-players", TO_OPTIONS + [k(DOWN, 3), k(ENTER), s(CONTROL1), k(RIGHT, 3), k(LEFT), "w:800"],
         screen(CONTROL1)),
    Path("options/controls-bind-key", TO_OPTIONS + [k(DOWN, 3), k(ENTER), s(CONTROL1), k(DOWN, 4), k(ENTER),
                                                    "w:600", k(KEY_H), "w:800"], screen(CONTROL1)),
    Path("options/controls-bind-cancel", TO_OPTIONS + [k(DOWN, 3), k(ENTER), s(CONTROL1), k(DOWN), k(ENTER),
                                                       "w:600", k(ESC), "w:800"], screen(CONTROL1)),
    Path("options/controls-back-button", TO_OPTIONS + [k(DOWN, 3), k(ENTER), s(CONTROL1), k(UP), k(ENTER),
                                                       s(OPTIONS)], screen(OPTIONS)),
    Path("options/credits-skip", TO_OPTIONS + [k(DOWN, 4), k(ENTER), s(CREDITS), "w:1500", k(SPACE), s(OPTIONS)],
         screen(OPTIONS)),
]
