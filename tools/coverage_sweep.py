#!/usr/bin/env python3
"""Play every part of the game headless and check that it all ran as native code.

Usage: python3 tools/coverage_sweep.py <folder with BattleTechRecomp> <rom> [output folder]

Input scripts, each run at turbo speed in its own copy of the game folder:
  chain     win all five missions in a row, through to the ending
  fail1/2/3/5  end mission 1 with each failure code (destroyed on the last life,
            Star Captain destroyed, timer, bomb)
  dual      a two-player game, won
  password  enter STJNNN on the password screen and start mission 2
  target    destroy radar dish 48 in mission 1 (objective-building handlers, Table E)

A run passes when the log reports 0 interpreted 68000 and Z80 instructions and
0 floor runs. Screenshots and logs go to the output folder (default ./coverage-out).
Without a display on Linux it uses xvfb-run. Missions are ended by writing the
end-of-mission variables (docs/DISASSEMBLY.md), so this checks code paths, not difficulty.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

EXE = "BattleTechRecomp.exe" if os.name == "nt" else "BattleTechRecomp"


def press(button, frames=6, player=None):
    out = f"PLAYER {player}\n" if player else ""
    return out + f"PRESS {button} {frames}\n"


def to_mission(two_players=False):
    """Power-on to the first mission: logos, title, briefing, armory, drop."""
    s = "WAIT 1300\n" + press("START") + "WAIT 200\n"
    if two_players:
        s += press("DOWN") + "WAIT 30\n"
    s += press("START")
    for b in ["START", "START", "A", "START", "START", "B", "C", "START", "START"]:
        s += "WAIT 150\n" + press(b, player=1)
        if two_players:
            s += press(b, player=2) + "PLAYER 1\n"
    return s + "WAIT 300\n"


def fight():
    """Walk and fire for about ten seconds."""
    s = ""
    for d, w in (("RIGHT", "A"), ("DOWN", "B"), ("LEFT", "C"), ("UP", "A")):
        s += f"HOLD {d}\nHOLD {w}\nWAIT 120\nRELEASE {w}\nRELEASE {d}\nWAIT 30\n"
    return s


def end_mission(code):
    s = "WRITE_RAM8 FFF772 FF\n" if code == 0 else ""
    return s + f"WRITE_RAM16 FFCA6A {code}\nWRITE_RAM16 FFCA68 1\n"


def shots(out, tag, count, wait=150, button="START"):
    s = ""
    for k in range(count):
        s += f"WAIT {wait}\nSCREENSHOT {os.path.join(out, f'{tag}_{k:02d}.png')}\n" + press(button)
    return s


def scripts(out):
    sc = {}
    s = to_mission()
    for m in range(5):
        s += fight() + end_mission(0) + shots(out, f"chain_m{m + 1}", 14, 200)
    sc["chain"] = s + shots(out, "chain_ending", 10, 300) + "EXIT\n"
    for code in (1, 2, 3, 5):
        sc[f"fail{code}"] = (to_mission() + fight() + "WRITE_RAM16 FFCAC6 1\n" + end_mission(code)
                             + shots(out, f"fail{code}", 14) + "EXIT\n")
    sc["dual"] = to_mission(True) + fight() + end_mission(0) + shots(out, "dual", 12) + "EXIT\n"
    # Password screen: the grid has no vowels; the cursor jumps to ENTER after six letters.
    s = "WAIT 1300\n" + press("START") + "WAIT 200\n" + press("DOWN") + "WAIT 30\n"
    s += press("DOWN") + "WAIT 30\n" + press("START") + "WAIT 150\n" + press("A") + "WAIT 60\n"
    for moves in (["DOWN", "DOWN"] + ["RIGHT"] * 4, ["RIGHT"], ["UP", "RIGHT"],
                  ["DOWN"] + ["LEFT"] * 6, [], []):                        # S T J N N N
        for b in moves:
            s += press(b, 4) + "WAIT 12\n"
        s += press("A", 4) + "WAIT 30\n"
    s += f"WAIT 20\nSCREENSHOT {os.path.join(out, 'password_entered.png')}\n" + press("A", 4)
    sc["password"] = s + shots(out, "password", 10) + "EXIT\n"
    # Objective building: leave radar dish 48 one hit from destroyed, with the radar
    # counter at 1, put the mech below it and fire. Its handler sets objective flag $FF4EC0.
    s = to_mission() + "WAIT 200\nWRITE_RAM16 FFCAC4 1\nWRITE_RAM16 FF40F6 1\n"
    for y in ("610", "5F0"):
        s += f"WRITE_RAM16 FF4C30 1\nWRITE_RAM16 FFD368 BF0\nWRITE_RAM16 FFD36C {y}\nWAIT 150\n"
        s += "HOLD DOWN\nWAIT 20\nRELEASE DOWN\nHOLD A\nWAIT 300\nRELEASE A\nWAIT 30\n"
    s += f"SCREENSHOT {os.path.join(out, 'target.png')}\nASSERT_RAM8 FF4EC0 FF\n"
    sc["target"] = s + "EXIT\n"
    return sc


def run_one(name, script, game_dir, rom, out):
    work = tempfile.mkdtemp(prefix=f"btcov-{name}-")
    try:
        copy = os.path.join(work, "game")
        shutil.copytree(game_dir, copy, ignore=shutil.ignore_patterns("logs", "saves", "states", "cheats.ini"))
        path = os.path.join(work, "script.txt")
        with open(path, "w") as f:
            f.write(script)
        cmd = [os.path.join(copy, EXE), "--rom", rom, "--no-launcher", "--turbo", "--input-script", path]
        if sys.platform.startswith("linux") and not os.environ.get("DISPLAY") and shutil.which("xvfb-run"):
            cmd = ["xvfb-run", "-a"] + cmd
        env = dict(os.environ, SDL_AUDIODRIVER="dummy")
        try:
            r = subprocess.run(cmd, cwd=copy, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               timeout=1800)
        except subprocess.TimeoutExpired:
            return name, False, "timed out after 30 minutes"
        log = r.stdout.decode("utf-8", "replace")
        with open(os.path.join(out, f"{name}.log"), "w") as f:
            f.write(log)
        interp = [int(x) for x in re.findall(r"\[NATIVE-SHARE\] processor=\S+ .*?interpreted=(\d+)", log)]
        floor = [int(x) for x in re.findall(r"\[PATH-AUDIT\] code .*?floor_runs=(\d+)", log)]
        ok = r.returncode == 0 and len(interp) >= 2 and not any(interp) and bool(floor) and not any(floor)
        return name, ok, f"exit {r.returncode}, interpreted {interp}, floor runs {floor}"
    finally:
        shutil.rmtree(work, ignore_errors=True)


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__.strip())
    game_dir, rom = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    out = os.path.abspath(sys.argv[3] if len(sys.argv) == 4 else "coverage-out")
    if not os.path.isfile(os.path.join(game_dir, EXE)):
        sys.exit(f"{EXE} not found in {game_dir}")
    os.makedirs(out, exist_ok=True)
    jobs = scripts(out)
    with ThreadPoolExecutor(max_workers=max(1, min(4, os.cpu_count() or 1))) as pool:
        results = list(pool.map(lambda kv: run_one(kv[0], kv[1], game_dir, rom, out), jobs.items()))
    failed = 0
    for name, ok, detail in results:
        print(f"{'PASS' if ok else 'FAIL'}  {name:9s} {detail}")
        failed += not ok
    print(f"Screenshots and logs: {out}")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
