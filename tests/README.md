# PDI Framework Tests

Every host check, and optionally the device interleave, runs from one command:

```
python3 tests/run_all.py                          # every host check
python3 tests/run_all.py --only unit,tsan         # a selection
python3 tests/run_all.py --skip fuzz,sweeps       # all but these
python3 tests/run_all.py --device telnet:<ip> --device ssh:<user>@<ip> --device serial:<port> --password <pw>
                                                  # host checks, then the 3-lane device interleave
python3 tests/run_all.py --only board --board esp8266=<port>@<ip> --board esp32=<port>@<ip>
                                                  # the on-board test sketches
```

Checks: `unit` (run twice), `tsan`, `memcheck`, `sweeps` (every build profile and C++ standard),
`fuzz`, `features`, `helgrind`, `device`, `board`. Checks that do not disturb each other run side by side
on every core; `features` and `helgrind` run afterwards, one at a time, because their timing tests
need a quiet machine. Each check writes a log and the run a `summary.log` under
`tests/.runall/<time>/`. Run every host check for any change before calling it done. Never build
for a board while the sweeps run: both compile the database tables the board setup regenerates.

Timing tests and load: every check logs the machine's load when it ends. A suite that failed in
`unit`, `tsan`, `helgrind` or `features` is run once more on its own when the 1-minute load is
below 75 — measured: the unit tier alone ran clean up to a load of 124 and first failed a timing
test at 77, while the side-by-side checks themselves add most of the load. A suite that passes then
is reported `load-sensitive` and does not fail the run; one that fails again does.

`board` runs the sketches in `tests/board/` on real boards through `tests/board/run_board.py`:
`threadsafe` (built with contextual execution: preemptive tasks and the loop on files, events, the
task table, a database layout and the shared network client at once; a task ended while it waits
for a lock must not keep it; a preemptive and a cooperative task ended while each holds a lock
must finish that work and free the lock; a lock keeps a cooperative and a preemptive task apart;
cooperative tasks waiting on a condition wake one at a time in order, then all; the station is
dropped and rejoined while tasks churn the task table; then tasks are ended while they run),
`posixself`, `posixthread` and `posixnet` (the PC plays the peer, so the board needs
`@<ip>`). Each sketch is built and uploaded, its verdict read from the serial port (a crash line
fails it), and the stock `PdiStack` firmware goes back on the board at the end. Boards run side by
side; builds take turns because the device setup step rewrites shared headers. `--only` on
`run_board.py` picks sketches.

A single tier or suite runs through `run_tests.py`, which `run_all.py` drives:

```
python3 tests/run_tests.py
```

Exit status is zero only when every selected test passed.

## Common invocations

```
python3 tests/run_tests.py                    # unit and system tiers
python3 tests/run_tests.py --list             # list every test as suite.name
python3 tests/run_tests.py --feature sha256   # one suite
python3 tests/run_tests.py --feature sha256.hashes_abc
python3 tests/run_tests.py --verbose          # per test timing
python3 tests/run_tests.py --no-sanitize      # drop ASan and UBSan

python3 tests/run_tests.py --tier system --features        # feature suites vs the host process
python3 tests/run_tests.py --device ssh:pdiStack@<ip>   --password <pw>
python3 tests/run_tests.py --device telnet:<ip>         --password <pw>
python3 tests/run_tests.py --device serial:/dev/ttyUSB0 --password <pw>

python3 tests/run_tests.py --tier fuzz                     # 60s per harness, needs clang
python3 tests/run_tests.py --tier fuzz --fuzz-seconds 600   # a longer soak
python3 tests/run_tests.py --fuzz-target fuzz_http --verbose

python3 tests/run_tests.py --tier system --features --feature @tests/suite/features/smoke.txt   # the smoke list
python3 tests/run_tests.py --tier memcheck                 # every unit and feature suite under valgrind
python3 tests/run_tests.py --tier memcheck --feature wget.  # one feature suite
python3 tests/run_tests.py --tier memcheck --feature httpclient --memcheck-passes 3
python3 tests/run_tests.py --tier tsan                     # every unit suite under the thread sanitizer
python3 tests/run_tests.py --tier helgrind --feature threads
```

`--feature @<file>` runs exactly the tests a file lists, one `suite.name` per line (`#` starts a
comment). `tests/suite/features/smoke.txt` is the pre-release smoke list: the first five tests of
every feature suite that the boards ran clean, each within two minutes, which takes under 40
minutes on a board; a suite whose every test runs longer is named at the top of the file.

`--tier` is repeatable and defaults to `unit` and `system`; naming a `--device` adds the device
tier, and naming a `--fuzz-target` adds the fuzz tier. `--user`, `--key`, `--timeout` and `--keep-going` do what they sound like. `--reset` power
cycles a serial target before testing, which drops its network for a while, so it is off by
default.

### Every host stage runs in parallel

`--jobs` defaults to the machine's cpu count, and every host stage spreads over it:

| Stage | One process per | Order |
|---|---|---|
| unit | suite (`pdi_host_tests --filter <suite>`), each in a scratch working directory | longest first, from `.build/unit-suite-times.txt` |
| system `--features` | feature suite, each with its own `pdid`, store and port range; `mdns` runs alone at the end | longest first, from `.build/feature-suite-times.txt` |
| fuzz | harness | all at once |
| memcheck | unit suite, then feature suite, each under its own valgrind | as unit and features |
| tsan, helgrind | unit suite, each under the race checker | as unit |

A suite is never split: its tests run in the order they are written, because later tests in a
suite may build on what earlier ones did. Only whole suites run side by side. Each run records how
long every suite took, so the slowest start first next time. Each worker's `pdid` takes its
shadow ports (`--port-base`) from 2000 upwards in steps of 500 — below the kernel's ephemeral
range, and checked free before use — so no other socket on the machine can be holding them.

`scripts/SyntaxSweep.py` takes the same `--jobs` and compiles its files side by side. A suite's
output is printed whole when it ends, and the totals at the bottom are the sum. `--jobs 1` runs
everything in turn — the way to read one failure on its own. Run the stages one after another, not
two at once: the feature suites measure timeouts and slow down under a competing load.

Each suite running in a process of its own also means it starts from nothing: a suite that only
passes after another suite has run is depending on that suite's leftovers, and it fails here.

### Several transports at once

`--device` is repeatable, and `--mode` decides what that means:

```
python3 tests/run_tests.py --tier device --mode interleave \
    --device serial:/dev/ttyUSB1 --device ssh:<ip> --device telnet:<ip> --password <pw>
```

| mode | what it does |
|---|---|
| `sequential` (default) | the whole suite over each transport in turn — every assertion runs once per transport |
| `interleave` | one pass of the suite, every session open at once, each test taking the next transport in rotation |

`interleave` opens all the sessions and keeps them open for the whole run, then hands test 1 to the
first transport, test 2 to the second and so on. Tests still execute **one at a time**: they share
the board's mqtt config, hosts file and user store, so two at once would corrupt each other rather
than test anything. Each line says where it ran:

```
ok   meta.pwd starts at the root [ssh]
ok   meta.cd moves into a directory [telnet]
ok   meta.cd into a missing directory leaves us where we were [serial]
```

It is roughly as many times faster as there are transports, because each assertion runs once rather
than once each. These details make it behave:

- **A test the assigned transport cannot do is offered to the others before it is called a skip**, so
  the session tests still run when the rotation hands them to a serial cable — they move to ssh.
- **The transports a test is not using are kept awake while it runs.** A board reclaims a shell left
  idle (telnet after 3 minutes), and several tests run longer than that, so each waiting transport is
  given a `pwd` once it has been idle 60 seconds — between tests and during them.
- **A transport that dies is dialled again** (`telnet was dropped and has been reconnected`). One that
  cannot be reopened drops out of the rotation (`serial is gone; 2 transport(s) left`) and the
  remaining tests redistribute; it is dialled again at each suite boundary, up to five times, so a
  board that restarted mid-run gets its transports back (`serial is back; 3 transport(s)`).
- **A suite's cleanup runs when the suite ends.** What a test registers with `t.at_exit()` — a
  service config pointed at a test server, a user, a file — is undone after the suite's last test,
  so no suite leaves a service working against a server that is gone for the suites after it.

The trade is redundancy for time: an assertion runs on one transport, so a fault specific to another
can hide. Use it for a fast confidence pass; use `sequential` before a release.

Open a serial target **first** when mixing it with network ones — opening the port can reset the
board, and it is better that happens before the ssh and telnet sessions attach than under them.

Both modes read the target's `uptime` before and after and declare the run **void** if it went
backwards. A board that restarts mid-run leaves failures that read convincingly as framework
defects — a session pool that stops accepting, a client that never reconnects — so this is checked
rather than trusted.

## How the host build works

`src/` contains no Arduino or vendor SDK includes — every SDK dependency lives under `devices/`.
The test build therefore compiles the real framework sources against the mock device adapter in
`devices/mockdevice/`, with `MOCK_DEVICE_TEST` defined on the compiler command line. That one gate is
the only thing that selects the mock device; `devices/DeviceSetup.h`, which records the board you
build firmware for, is never read or written by a test run.

The build is a normal CMake project in `tests/host/`, and it puts its artifacts in `tests/.build/`
(git-ignored). Address and UB sanitizers are on by default, so out-of-bounds accesses, overlapping
copies and undefined shifts fail the run rather than passing quietly.

## Tiers

| Tier | What it is |
|---|---|
| `unit` | Native host binary linking the framework against the mock device |
| `system` | The whole stack running as a host process (`pdid`) you can ssh, sftp and curl |
| `device` | The same feature suites over serial, telnet or ssh against real hardware, one transport at a time or all of them interleaved |
| `fuzz` | libFuzzer harnesses over the parsers a peer reaches before any credential check — see [fuzz/README.md](fuzz/README.md) |
| `memcheck` | Every unit suite and every feature suite under valgrind memcheck — see [Memcheck tier](#memcheck-tier) |
| `tsan`, `helgrind` | Every unit suite under a race checker — see [Race tiers](#race-tiers) |

The unit tier asserts on functions. The next two drive the framework the way a user does — through
a shell, an ssh channel, the web portal, an mqtt broker — and the same feature suites run against
both, so the host process catches most of it in seconds and the board confirms it for real.

### Memcheck tier

`--tier memcheck` runs on every change, beside unit and features. It needs `valgrind` (and its
`vgdb`) on PATH and builds its own tree in `tests/.build-memcheck` without the sanitizers, which
valgrind cannot run beside. Each unit suite runs as `pdi_host_tests --filter <suite>` under
valgrind. Each feature suite runs `--memcheck-passes` times (default 2) against one `pdid` under
valgrind. A suite has a finding, and the tier fails, for any of:

- a memory error: an invalid read or write, a use of an uninitialised value, a mismatched or double free;
- a leak at exit that nothing points at any more (definitely or indirectly lost);
- for a feature suite, heap blocks added over the last pass (`vgdb leak_check full reachable increased`).
  A suite run twice on one process should end where it started, so a block more there is a leak
  even while the memory is still referenced — the kind an exit-time check never reports. A block
  that only grew its capacity, a bounded queue reaching a new depth, is printed as a note. Each snapshot waits `MEMCHECK_SETTLE_S` (10 s) after its pass, so a one-shot timer still pending when the pass ends, such as an SSH channel's close grace, fires first.

Memory still referenced at exit (the command registry, service tables) is not a finding, since a
device never tears it down. Under valgrind the process runs many times slower, so a feature test
that holds the process to a timing can fail there; those results are information only, and the
verdict is valgrind's. Each process writes its report to `tests/.memcheck/<suite>.log` (unit
suites as `unit-<suite>.log`); a finding prints its stack with the path to the report. A test that
replaces the allocator to refuse a request keeps its replacement
(`--soname-synonyms=somalloc=nouserintercepts`).

### Race tiers

The host port gives the framework real threads: a cooperative task is a thread the loop hands the
processor to and waits for, a preemptive one runs beside the loop. A host thread cannot be stopped
from outside, so a stop or an end asked of a task takes effect at its next yield, sleep or mute,
and an end only once the task holds no framework lock; a task ended while it waits is unwound
there, its stack's objects destroyed.

`--tier tsan` builds its own tree in `tests/.build-tsan` with the thread sanitizer (it cannot share
a build with the address sanitizer) and runs each unit suite under `setarch <machine> -R`: on
recent kernels the sanitizer has no room for its shadow memory in a randomised address space.
`--tier helgrind` runs each unit suite under valgrind's thread checker on the memcheck tree, with fair
thread scheduling (`--fair-sched=yes`) so a thread waiting on a lock is not starved by one that keeps
taking it. Helgrind does not model `__atomic` acquire/release ordering, so a value published with a
release store and read with an acquire load reads to it as a race; `tests/helgrind.supp` lists only such
publish sites, each with the `threads` test that the tsan tier checks it by. Either
fails on any data race or lock order inversion its checker reports, whatever the tests said; a
suite that did not run or pass fails it too, so a checker that ran nothing never reads as clean.
Reports land in `tests/.race/<tier>/`. The `threads` suite holds the stress tests: several tasks and the
loop using one resource at once, each resource's test proven against the code before its lock.

### Feature suites

`tests/suite/features/` holds one file per area: terminal, filesystem, users, sessions, processes,
networking, name resolution, the web portal, the ssh server, sftp, mDNS and mqtt. They are written
against a `Target` (`registry.py`) rather than a transport, so one source runs everywhere.

Where a target genuinely cannot do something, the test **skips with the reason**. A capability
difference is found by *attempting* the thing, never by branching on the transport's name — a test
that asks "am I on serial?" stops testing the target and starts testing the harness. `--mode
interleave` keeps that honest: any test can land on any transport, so one that quietly depended on
a particular one fails the moment the rotation moves it.

Tests that need a service to talk to bring their own: `mqtt_broker.py` is a small MQTT 3.1.1 broker
and `mdns.py` a multicast DNS client, both dependency-free and both bound to a port of their own.
Pointing a test at a broker or responder that already runs on the developer's machine tests the
machine, not the board.

State that outlives a run — the hosts file, the mqtt config in the device database — is read first
and written back through `Target.at_exit`, so a run leaves the board as it found it.

## Adding a test

For the unit tier, drop a `.cpp` file in `tests/host/unit/`. CMake globs the directory, so there is
nothing to register.

```cpp
#include <pditest.h>
#include <utility/StringOperations.h>

TEST(stringops, strtrim_removes_surrounding_spaces)
{
    char buf[32];
    strcpy(buf, "   padded   ");
    ASSERT_STREQ(__strtrim(buf), "padded");
}
```

The first argument to `TEST` is the suite, which is what `--feature` filters on. Group tests for one
module under one suite name.

## Assertions

| Macro | Checks |
|---|---|
| `ASSERT_TRUE(c)` / `ASSERT_FALSE(c)` | a condition |
| `ASSERT_EQ` `ASSERT_NE` `ASSERT_LT` `ASSERT_LE` `ASSERT_GT` `ASSERT_GE` | a comparison, printing both values |
| `ASSERT_STREQ` / `ASSERT_STRNE` | C strings, null safe |
| `ASSERT_MEMEQ(a, b, len)` | a byte range, printing both as hex |
| `ASSERT_NEAR(a, b, tol)` | a float within a tolerance |
| `ASSERT_NULL` / `ASSERT_NOT_NULL` | a pointer |
| `FAIL(reason)` | fails outright |

Each one reports file, line, the expression and the two values, then ends that test and moves to the
next. A failing test never stops the rest of the run.

## Writing tests that mean something

Read the implementation before asserting on it. Several suites here started out asserting a
plausible contract rather than the real one — `Uint32ToString`'s pad argument right-pads with spaces
rather than zero-filling, and `regex_match` answers with the index of the match rather than a
boolean, so a match at position zero reads as false. A test that encodes a guess is worse than no
test, because it fails against correct code.

For a feature suite, add a function to a file in `tests/suite/features/` and decorate it:

```python
@test("the shell reports the current directory", needs=("pwd", "cd"))
def pwd_follows_cd(t):
    t.run("cd /etc")
    expect_in("/etc", t.run("pwd"), "pwd after cd")
```

`needs`, `mounts` and `services` are capability requirements — the runner skips the test with a
reason when the target lacks them, rather than failing it.
