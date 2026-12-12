#!/usr/bin/env python3
"""
run_all.py - every host check in one command, independent checks side by side.

    python3 tests/run_all.py                      # every host check
    python3 tests/run_all.py --only unit,tsan     # a selection
    python3 tests/run_all.py --skip fuzz,sweeps   # all but these
    python3 tests/run_all.py --device telnet:10.0.0.5 --device ssh:user@10.0.0.5 --password <pw>
                                                  # host checks, then the 3-lane device interleave
    python3 tests/run_all.py --only board --board esp8266=/dev/serial/by-path/...@10.0.0.5
                                                  # the on-board test sketches (tests/board/)

Checks: unit (twice), tsan, memcheck, sweeps, fuzz, features, helgrind, device, board.
unit, tsan, memcheck, sweeps and fuzz run at once; memcheck builds its tree once, runs its
suites side by side with a log folder each, and runs `threads` (timing heavy) alone after
them. features and helgrind run after everything else, one at a time, because their timing
tests need a quiet machine. A board build must never run beside the sweeps: both compile
the database tables that the board setup regenerates. board runs last: it uploads each test
sketch in tests/board/ to the boards given with --board, then puts the stock firmware back.
Results land in --out (default tests/.runall/<time>/), one log per check plus summary.log.
Timing: every check logs the load it ended at. A suite that failed in unit, tsan, helgrind or features is run
once more alone when the 1-minute load is below LOAD_LIMIT (75, measured: the unit tier alone ran clean up to a
load of 124 and first failed a timing test at 77); a suite that passes then is reported load-sensitive and does
not fail the gate, one that fails again does.
"""
import argparse
import concurrent.futures
import os
import re
import subprocess
import sys
import time

TESTS = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(TESTS)
CHECKS = ("unit", "tsan", "memcheck", "sweeps", "fuzz", "features", "helgrind", "device", "board")
MEMCHECK_SUITES = ("posix_errno", "posix_file", "posix_dir", "posix_process", "posix_stdio", "posix_socket",
                   "posix_thread", "vfs", "scheduler", "identity", "sessionlife")
COLOUR = re.compile(r"\x1b\[[0-9;]*m")
KEEP = re.compile(r"FAIL|passed, [0-9]+ failed|clean|finding|did not|of [0-9]+ clean|error")


def run(cmd, env=None):
    """Runs one command from the repository root and returns its output without colour."""
    full = dict(os.environ)
    full.update(env or {})
    done = subprocess.run(cmd, cwd=REPO, env=full, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    return COLOUR.sub("", done.stdout), done.returncode


def tier(name, *extra, env=None):
    """One run_tests.py tier, reduced to its verdict lines."""
    out, rc = run([sys.executable, os.path.join(TESTS, "run_tests.py"), "--tier", name] + list(extra), env)
    every = out.splitlines()
    lines = []
    for i, l in enumerate(every):
        if KEEP.search(l):
            lines.append(l)
            if re.search(r"^\s+FAIL ", l):
                lines.extend("    " + d.strip() for d in every[i + 1:i + 4] if d.strip() and not re.search(r"^\s+(ok|FAIL|skip) ", d))
    return lines, rc


def check_unit(args):
    lines, bad = [], 0
    for i in (1, 2):
        got, rc = tier("unit", "--jobs", str(args.jobs))
        lines += ["[unit %d] %s" % (i, l) for l in got]
        bad |= rc
    return lines, bad


def check_tsan(args):
    got, rc = tier("tsan", "--jobs", str(args.jobs), "--keep-going")
    return ["[tsan] " + l for l in got], rc


def check_memcheck(args):
    lines, bad = [], 0
    first, rest = MEMCHECK_SUITES[0], MEMCHECK_SUITES[1:]
    got, rc = tier("memcheck", "--jobs", "2", "--feature", first,
                   env={"PDI_MEMCHECK_DIR": os.path.join(TESTS, ".memcheck-" + first)})
    lines += ["[memcheck %s] %s" % (first, got[-1] if got else "no result")]
    bad |= rc

    def one(suite):
        got, rc = tier("memcheck", "--jobs", "2", "--feature", suite,
                       env={"PDI_MEMCHECK_DIR": os.path.join(TESTS, ".memcheck-" + suite)})
        return "[memcheck %s] %s" % (suite, got[-1] if got else "no result"), rc

    with concurrent.futures.ThreadPoolExecutor(max_workers=len(rest)) as pool:
        for line, rc in pool.map(one, rest):
            lines.append(line)
            bad |= rc
    got, rc = tier("memcheck", "--jobs", "2", "--feature", "threads")
    lines.append("[memcheck threads] %s" % (got[-1] if got else "no result"))
    return lines, bad | rc


def check_sweeps(args):
    sys.path.insert(0, os.path.join(REPO, "scripts"))
    import SyntaxSweep
    runs = [(std, prof) for std in ("gnu++11", "gnu++17", "gnu++2a") for prof in ("full", "posix-api")]
    runs += [("gnu++17", p) for p in SyntaxSweep.PROFILES if p != "full"]

    def one(item):
        std, prof = item
        out, rc = run([sys.executable, os.path.join(REPO, "scripts", "SyntaxSweep.py"), "--std", std,
                       "--profile", prof, "--port", "mock", "--port", "host"])
        verdict = " ".join(l.strip() for l in out.splitlines() if re.search(r"of [0-9]+ clean|FAIL|error", l))
        return "[sweep %s %s] %s" % (std, prof, verdict), rc

    lines, bad = [], 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
        for line, rc in pool.map(one, runs):
            lines.append(line)
            bad |= rc
    return lines, bad


def check_fuzz(args):
    got, rc = tier("fuzz", "--fuzz-seconds", str(args.fuzz_seconds), "--jobs", "12")
    return ["[fuzz] " + (got[-1] if got else "no result")], rc


def check_features(args):
    got, rc = tier("system", "--features", "--jobs", str(args.jobs))
    kept = [l for l in got if "FAIL" in l] + [l for l in got if "passed," in l][-1:]
    return ["[features] " + l for l in kept], rc


def check_helgrind(args):
    got, rc = tier("helgrind", "--jobs", str(args.jobs), "--keep-going")
    return ["[helgrind] " + l for l in got], rc


def check_device(args):
    if not args.device:
        return ["[device] skipped: no --device given"], 0
    cmd = ["device", "--mode", "interleave"]
    for d in args.device:
        cmd += ["--device", d]
    if args.password:
        cmd += ["--password", args.password]
    got, rc = tier(*cmd)
    return ["[device] " + l for l in got[-6:]], rc


def check_board(args):
    if not args.board:
        return ["[board] skipped: no --board given"], 0
    cmd = [sys.executable, os.path.join(TESTS, "board", "run_board.py")]
    for b in args.board:
        cmd += ["--board", b]
    out, rc = run(cmd)
    return [l for l in out.splitlines() if l.startswith("[board") or l.startswith("== board")], rc


SIDE_BY_SIDE = {"unit": check_unit, "tsan": check_tsan, "memcheck": check_memcheck,
                "sweeps": check_sweeps, "fuzz": check_fuzz}
ALONE = (("features", check_features), ("helgrind", check_helgrind), ("device", check_device), ("board", check_board))
LOAD_LIMIT = 75
RERUN_TIERS = {"unit": ["unit"], "tsan": ["tsan"], "helgrind": ["helgrind"], "features": ["system", "--features"]}


def quiet(limit, wait_s=1800):
    """Waits until the 1-minute load is below the limit, at most wait_s; returns the load then."""
    end = time.time() + wait_s
    while os.getloadavg()[0] >= limit and time.time() < end:
        time.sleep(15)
    return os.getloadavg()[0]


def rerun_failed(name, lines, args):
    """Runs each suite that failed in a timing-sensitive check once more, alone, below LOAD_LIMIT.
    Returns the report lines and whether every rerun passed."""
    suites = sorted(set(m.group(1) for m in (re.search(r"^\s+FAIL (\w+)\.", l.split("] ", 1)[-1]) for l in lines) if m))
    if not suites:
        return [], False
    report, all_passed = [], True
    for suite in suites:
        load = quiet(LOAD_LIMIT)
        tier = RERUN_TIERS[name]
        extra = ["--jobs", str(args.jobs), "--feature", suite]
        out, rc = run([sys.executable, os.path.join(TESTS, "run_tests.py"), "--tier"] + tier + extra)
        verdict = [l for l in out.splitlines() if re.search(r"passed, [0-9]+ failed|FAIL", l)]
        all_passed &= (0 == rc)
        report.append("[rerun %s %s at load %.0f] %s" % (name, suite, load, "passed, load-sensitive" if 0 == rc else "FAILED again: " + " | ".join(v.strip() for v in verdict[:3])))
    return report, all_passed


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--only", help="comma-separated checks to run: " + ",".join(CHECKS))
    parser.add_argument("--skip", help="comma-separated checks to leave out")
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    parser.add_argument("--fuzz-seconds", type=int, default=60)
    parser.add_argument("--device", action="append", help="device lane for the interleave, repeatable")
    parser.add_argument("--password", help="login password for the device lanes")
    parser.add_argument("--board", action="append", help="board for the test sketches, kind=serial-port[@ip], repeatable")
    parser.add_argument("--out", help="folder for the logs")
    args = parser.parse_args()

    chosen = set(args.only.split(",")) if args.only else set(CHECKS)
    chosen -= set(args.skip.split(",")) if args.skip else set()
    unknown = chosen - set(CHECKS)
    if unknown:
        parser.error("unknown checks: " + ",".join(sorted(unknown)))
    out = args.out or os.path.join(TESTS, ".runall", time.strftime("%Y%m%d-%H%M%S"))
    os.makedirs(out, exist_ok=True)
    began = time.time()
    summary, bad = [], 0

    def record(name, lines, rc):
        lines = lines + ["[%s] load %.0f at the end of the check" % (name, os.getloadavg()[0])]
        if rc and name in RERUN_TIERS:
            report, passed = rerun_failed(name, lines, args)
            lines += report
            if report and passed:
                rc = 0
        with open(os.path.join(out, name + ".log"), "w") as f:
            f.write("\n".join(lines) + "\n")
        summary.extend(lines)
        print("\n".join(lines), flush=True)
        return rc

    with concurrent.futures.ThreadPoolExecutor(max_workers=len(SIDE_BY_SIDE)) as pool:
        futures = {pool.submit(fn, args): name for name, fn in SIDE_BY_SIDE.items() if name in chosen}
        for fut in concurrent.futures.as_completed(futures):
            lines, rc = fut.result()
            bad |= record(futures[fut], lines, rc)
    for name, fn in ALONE:
        if name in chosen:
            lines, rc = fn(args)
            bad |= record(name, lines, rc)

    tail = "== %s in %d s, logs in %s" % ("FAILED" if bad else "all green", time.time() - began, out)
    summary.append(tail)
    with open(os.path.join(out, "summary.log"), "w") as f:
        f.write("\n".join(summary) + "\n")
    print(tail)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
