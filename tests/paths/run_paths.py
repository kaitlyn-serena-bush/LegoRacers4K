#!/usr/bin/env python3
"""Menu path tests: drive the real game through every user path in tests/paths/paths.py.

Each path starts the game in its own Xvfb display with a fresh save folder (copied from a seed),
runs a RACERS_PATHSCRIPT (state-driven keys, see LEGORacers/src/app/pathprobe.cpp) and checks
that the game ends where the path says (menu screen, race, pause menu, dialog) without crashing,
hanging or quitting. See tests/paths/README.md.

    python3 tests/paths/run_paths.py --exe build/LEGORacers --path <gamedir> [--hd <hddir>] \\
        --seeds tests/paths/seeds --out /tmp/paths -j 6 [name-filter ...]
"""

import argparse
import concurrent.futures
import os
import re
import shutil
import signal
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paths as pathdefs  # noqa: E402

CRASH_RE = re.compile(r"Segmentation fault|SIGSEGV|SIGABRT|Assertion|AddressSanitizer|terminate called|SIGSEGV|"
                      r"\bfatal\b|Unhandled exception|stack smashing", re.I)


# "[path] racer N slot S control C route R moved D progress P" (LEGORacers/src/app/pathprobe.cpp)
RACER_RE = re.compile(r"\[path\] racer (\d+) slot (\d+) control (\d+) route (\d+) moved ([\d.]+) progress ([\d.-]+)")
CPU_CONTROL = 2  # Racer::c_controlAi
MIN_CPU_MOVE = 30.0  # game units a CPU covers in the first seconds after the start


def run_one(args, path, display):
    work = os.path.join(args.out, path.name.replace("/", "__"))
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    home = os.path.join(work, "home")
    seed = os.path.join(args.seeds, path.seed)
    if os.path.isdir(seed):
        shutil.copytree(seed, home)
    else:
        os.makedirs(home)

    for stale in ("/tmp/.X%d-lock" % display, "/tmp/.X11-unix/X%d" % display):
        if os.path.exists(stale):
            os.remove(stale)
    xvfb = subprocess.Popen(["Xvfb", ":%d" % display, "-screen", "0", "1280x720x24"],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for _ in range(50):
        time.sleep(0.2)
        if os.path.exists("/tmp/.X11-unix/X%d" % display):
            break
    time.sleep(0.3)
    # Park the X pointer in a corner: a pointer resting over a menu grid would move the focus.
    subprocess.run(["xdotool", "mousemove", "1279", "719"], env=dict(os.environ, DISPLAY=":%d" % display),
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    env = dict(os.environ)
    env.update({
        "DISPLAY": ":%d" % display,
        "SDL_AUDIODRIVER": "dummy",
        "HOME": home,
        "XDG_DATA_HOME": home,
        "RACERS_CONTROLS": os.path.join(home, "controls.ini"),
        "RACERS_PATHSCRIPT": path.script(),
        "RACERS_VIRTUAL_PADS": str(path.pads),
    })
    env.pop("RACERS_AUTOKEY", None)
    if args.fonts:
        env["RACERS_FONT_SETS"] = args.fonts
    if path.shots:
        os.makedirs(os.path.join(work, "shots"))
        env["RACERS_DUMP_EVERY"] = "1000:" + os.path.join(work, "shots", "f")
    cmd = [args.exe, "--path", args.path, "-window", "-novideo"]
    if args.hd:
        cmd += ["--hd", args.hd]
    if args.gdb:
        cmd = ["gdb", "-q", "-batch", "-ex", "run", "-ex", "bt 40", "--args"] + cmd
    logf = open(os.path.join(work, "log.txt"), "w")
    game = subprocess.Popen(cmd, env=env, stdout=logf, stderr=subprocess.STDOUT)

    start = time.time()
    verdict, detail = None, ""
    done_at = None
    try:
        while True:
            time.sleep(0.25)
            log = open(os.path.join(work, "log.txt"), errors="replace").read()
            if game.poll() is not None:
                if path.end == ("quit",) and done_at is not None:
                    verdict = "pass"
                else:
                    verdict, detail = "fail", "game exited (code %s)" % game.returncode
                break
            if done_at is None and "[path] script done" in log:
                done_at = time.time()
            if done_at is not None and time.time() - done_at >= path.linger:
                verdict, detail = check_end(path, log)
                break
            if time.time() - start > path.timeout:
                steps = re.findall(r"\[path\] step (\d+) ", log)
                nxt = int(steps[-1]) + 1 if steps else 0
                verdict, detail = "fail", "stuck at step %d (%s), last state: %s" % (
                    nxt, path.steps[nxt] if nxt < len(path.steps) else "?", last_state(log))
                break
    finally:
        if game.poll() is None:
            game.send_signal(signal.SIGTERM)
            try:
                game.wait(5)
            except subprocess.TimeoutExpired:
                game.kill()
        xvfb.kill()
        logf.close()
    log = open(os.path.join(work, "log.txt"), errors="replace").read()
    crash = CRASH_RE.search(log)
    if crash and verdict == "pass":
        verdict, detail = "fail", "log says: " + crash.group(0)
    return path.name, verdict, detail, round(time.time() - start, 1)


def last_state(log):
    state = {"screen": None, "race": False, "pause": 0, "dialogs": 0}
    for line in log.splitlines():
        m = re.search(r"\[path\] (screen 0x([0-9a-f]+)|race start|race end|pause (\d)|dialogs (\d+))", line)
        if not m:
            continue
        if m.group(2):
            state["screen"] = int(m.group(2), 16)
        elif m.group(1) == "race start":
            state["race"] = True
        elif m.group(1) == "race end":
            state["race"] = False
        elif m.group(3):
            state["pause"] = int(m.group(3))
        elif m.group(4):
            state["dialogs"] = int(m.group(4))
    return state


def check_end(path, log):
    st = last_state(log)
    kind = path.end[0]
    if kind == "screen":
        want = path.end[1]
        dialogs = path.end[2] if len(path.end) > 2 else 0
        ok = not st["race"] and st["screen"] == want and st["dialogs"] == dialogs
    elif kind == "race":
        ok = st["race"] and st["pause"] == 0
    elif kind == "pause":
        ok = st["race"] and st["pause"] == 1
    elif kind == "cpus_drive":
        if not (st["race"] and st["pause"] == 0):
            return "fail", "expected a running race, ended at %s" % st
        racers = RACER_RE.findall(log)
        if not racers:
            return "fail", "the race never logged its racers (no '[path] racer' lines)"
        cpus = [r for r in racers if int(r[2]) == CPU_CONTROL]
        stuck = ["racer %s (slot %s, route %s) moved %s" % (i, slot, route, moved)
                 for i, slot, control, route, moved, _ in cpus
                 if route != "1" or float(moved) < MIN_CPU_MOVE]
        if len(cpus) != path.end[1]:
            return "fail", "expected %d CPU racers, the race has %d" % (path.end[1], len(cpus))
        if stuck:
            return "fail", "CPU racers did not drive away: " + "; ".join(stuck)
        return "pass", ""
    elif kind == "quit":
        ok = False
    else:
        raise ValueError(kind)
    if ok:
        return "pass", ""
    return "fail", "expected %s, ended at %s" % (pathdefs.describe_end(path.end), st)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--path", required=True)
    ap.add_argument("--hd")
    ap.add_argument("--fonts")
    ap.add_argument("--seeds", default=os.path.join(os.path.dirname(__file__), "seeds"))
    ap.add_argument("--out", default="/tmp/lr-paths")
    ap.add_argument("-j", type=int, default=4)
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--gdb", action="store_true", help="run under gdb and print a backtrace on a crash")
    ap.add_argument("--repeat", type=int, default=1, help="run each path N times (flakiness check)")
    ap.add_argument("filters", nargs="*")
    args = ap.parse_args()

    todo = [p for p in pathdefs.PATHS if not args.filters or any(f in p.name for f in args.filters)]
    if args.repeat > 1:
        import copy
        reps = []
        for p in todo:
            for r in range(args.repeat):
                q = copy.copy(p)
                q.name = "%s#%d" % (p.name, r)
                reps.append(q)
        todo = reps
    if args.list:
        for p in todo:
            print(p.name, "->", pathdefs.describe_end(p.end))
        return 0
    os.makedirs(args.out, exist_ok=True)
    results = []
    with concurrent.futures.ThreadPoolExecutor(args.j) as pool:
        futs = [pool.submit(run_one, args, p, 120 + i) for i, p in enumerate(todo)]
        for f in concurrent.futures.as_completed(futs):
            name, verdict, detail, secs = f.result()
            results.append((name, verdict, detail, secs))
            print("%-4s %-48s %5.1fs %s" % (verdict.upper(), name, secs, detail), flush=True)
    failed = [r for r in results if r[1] != "pass"]
    print("\n%d paths, %d passed, %d failed" % (len(results), len(results) - len(failed), len(failed)))
    with open(os.path.join(args.out, "results.txt"), "w") as f:
        for r in sorted(results):
            f.write("%s\t%s\t%s\t%s\n" % r)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
