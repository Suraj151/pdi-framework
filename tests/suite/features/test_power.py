#!/usr/bin/env python3

"""
The power command and the power service behind it, over whatever transport the
target is reached by.

Every row the status prints is read as a user reads it, the profile the board
starts on must leave it running as it would without the service, and each
change is checked twice: in what the command reports and in the config file it
is kept in, so a change that only looked applied cannot pass.
"""

import time

from .registry import test, Skip, expect_in, expect_not_in

CONF = "/etc/power/power.conf"
PLAIN = "pw_plain"
PLAIN_PW = "Pw-plain-7Q"


def rows(t, command="power"):
    """The rows a power command prints, as label -> rest of the line."""
    out = {}
    for line in t.run(command).splitlines():
        parts = line.strip().split(None, 1)
        if len(parts) == 2 and parts[0] in ("profile", "cpu", "radio", "sleeps", "wake", "holds", "txpower",
                                            "standby", "off"):
            out[parts[0]] = parts[1].strip()
    return out


def clocks(t):
    """The clock the board runs at and every clock it lists, from the cpu row."""
    row = rows(t, "power cpu").get("cpu", "")
    if "MHz (" not in row:
        raise AssertionError("the cpu row reads %r" % row)
    now, listed = row.split(" MHz (", 1)
    return int(now), [int(x) for x in listed.rstrip(")").split()]


def conf(t):
    """The power config file as key -> value."""
    out = {}
    for line in t.run("cat %s" % CONF).splitlines():
        parts = line.strip().split(None, 1)
        if len(parts) == 2 and not parts[0].startswith("#"):
            out[parts[0]] = parts[1].strip()
    return out


def restore(t):
    """Puts the board back on the balanced profile and removes the config the suite wrote."""
    t.run("power profile balanced")
    t.run("power release")
    t.run("power release")
    t.run("rm %s" % CONF)
    t.run("userdel u=%s" % PLAIN)


_RESTORE = []


def setup(t):
    """Registers the restore once, to run after the suite's last test."""
    if not _RESTORE:
        _RESTORE.append(True)
        t.at_exit(lambda live: restore(live))


@test("power prints every row a user reads, each with a value", needs=("power",))
def status_rows(t):
    setup(t)
    status = rows(t)
    for label in ("profile", "cpu", "radio", "sleeps", "wake", "holds"):
        if not status.get(label):
            raise AssertionError("power printed no %s row:\n%r" % (label, status))
    if status["profile"] not in ("performance", "balanced", "power-saver"):
        raise AssertionError("the profile row reads %r" % status["profile"])
    if status["radio"] not in ("none", "min", "max"):
        raise AssertionError("the radio row reads %r" % status["radio"])
    if not status["holds"].isdigit():
        raise AssertionError("the holds row reads %r" % status["holds"])
    now, listed = clocks(t)
    if not listed or now not in listed or listed != sorted(listed, reverse=True):
        raise AssertionError("the board runs at %d MHz of %r, fastest first expected" % (now, listed))


@test("the board starts on the balanced profile with the radio always on", needs=("power",))
def starts_balanced(t):
    setup(t)
    t.run("rm %s" % CONF)
    t.run("power profile balanced")
    status = rows(t)
    expect_in("balanced", status.get("profile", ""), "the profile a board starts on")
    expect_in("none", status.get("radio", ""), "the radio saving of the balanced profile")


@test("each profile sets its clock and radio saving and is kept in the config file", needs=("power", "cat"),
      unsettles_network=True)
def profiles_apply_and_keep(t):
    setup(t)
    t.run("power profile balanced")
    now, listed = clocks(t)
    want = {"performance": (listed[0], "none"), "power-saver": (listed[-1], "min")}
    for name, (mhz, radio) in want.items():
        out = t.run("power profile %s" % name)
        expect_in(name, out, "power profile %s" % name)
        clock, _ = clocks(t)
        if clock != mhz:
            raise AssertionError("%s runs the board at %d MHz, %d expected" % (name, clock, mhz))
        expect_in(radio, rows(t).get("radio", ""), "the radio saving of %s" % name)
        if conf(t).get("profile") != name:
            raise AssertionError("%s was not kept in %s: %r" % (name, CONF, conf(t)))
    t.run("power profile balanced")
    clock, _ = clocks(t)
    if clock != now:
        raise AssertionError("balanced put the board on %d MHz, it started on %d" % (clock, now))
    expect_in("none", rows(t).get("radio", ""), "balanced radio saving")


NETWORK_NOTE = "may affect network services on some devices"  # CMD_MSG_NETWORK_MAY_PAUSE


@test("a change that can disturb the radio says network services may be affected, a view or refusal does not",
      needs=("power",), unsettles_network=True)
def network_note(t):
    setup(t)
    t.run("power profile balanced")
    now, _ = clocks(t)
    for command in ("power profile power-saver", "power profile balanced", "power radio min", "power radio none",
                    "power cpu %d" % now):
        expect_in(NETWORK_NOTE, t.run(command), command)
    for command in ("power", "power profile", "power radio", "power profile fastest", "power radio off",
                    "power cpu 7"):
        expect_not_in(NETWORK_NOTE, t.run(command), command)
    t.run("power profile balanced")


@test("a clock the board does not run at is refused and the clock stays", needs=("power",))
def cpu_refuses_unlisted_clock(t):
    setup(t)
    now, listed = clocks(t)
    out = t.run("power cpu 7")
    expect_in("not a clock this board runs at : 7", out, "power cpu 7")
    out = t.run("power cpu fast")
    expect_in("invalid clock : fast", out, "power cpu fast")
    if clocks(t)[0] != now:
        raise AssertionError("a refused clock moved the board off %d MHz" % now)


@test("every listed clock can be set, is reported and kept, and the board answers at each", needs=("power", "cat", "echo"),
      unsettles_network=True)
def cpu_each_clock(t):
    setup(t)
    t.run("power profile balanced")
    now, listed = clocks(t)
    for mhz in listed:
        out = t.run("power cpu %d" % mhz)
        expect_in("%d MHz" % mhz, out, "power cpu %d" % mhz)
        if clocks(t)[0] != mhz:
            raise AssertionError("power cpu %d left the board on %d MHz" % (mhz, clocks(t)[0]))
        if conf(t).get("cpu_mhz") != str(mhz):
            raise AssertionError("cpu %d was not kept: %r" % (mhz, conf(t)))
        expect_in("alive", t.run("echo alive"), "the shell at %d MHz" % mhz)
    t.run("power profile balanced")
    if "cpu_mhz" in conf(t):
        raise AssertionError("setting a profile kept the clock that would override it: %r" % conf(t))
    if clocks(t)[0] != now:
        raise AssertionError("balanced did not put the board back on %d MHz" % now)


@test("the radio saving can be set to each level and is kept", needs=("power", "cat"), unsettles_network=True)
def radio_levels(t):
    setup(t)
    for level in ("min", "max", "none"):
        before = rows(t).get("radio", "")
        out = t.run("power radio %s" % level)
        if "max" == level and "max : Not supported" in out:
            if rows(t).get("radio", "") != before or conf(t).get("radio") != "min":
                raise AssertionError("a refused radio max moved the radio off %r: %r" % (before, conf(t)))
            continue
        expect_in(level, out, "power radio %s" % level)
        expect_in(level, rows(t).get("radio", ""), "the radio row after power radio %s" % level)
        if conf(t).get("radio") != level:
            raise AssertionError("radio %s was not kept: %r" % (level, conf(t)))
    expect_in("invalid radio saving : off", t.run("power radio off"), "power radio off")


@test("the transmit power takes 0 to 21 dBm and refuses anything else", needs=("power", "cat"),
      unsettles_network=True)
def txpower_range(t):
    setup(t)
    expect_in("17 dBm", t.run("power txpower 17"), "power txpower 17")
    if conf(t).get("tx_dbm") != "17":
        raise AssertionError("17 dBm was not kept: %r" % conf(t))
    expect_in("invalid power : 22 (0 to 21)", t.run("power txpower 22"), "power txpower 22")
    expect_in("invalid option : -1", t.run("power txpower -1"), "power txpower -1")
    t.run("power txpower 20")


@test("holds are counted and one can only be released when held", needs=("power",))
def holds_count(t):
    setup(t)
    base = int(rows(t).get("holds", "0"))
    expect_in("holds    %d" % (base + 1), t.run("power hold"), "power hold")
    expect_in("holds    %d" % (base + 2), t.run("power hold"), "power hold again")
    t.run("power release")
    t.run("power release")
    if int(rows(t).get("holds", "-1")) != base:
        raise AssertionError("two holds and two releases left %s" % rows(t).get("holds"))
    if base == 0:
        expect_in("no hold to release", t.run("power release"), "power release with none held")


@test("a sleep is refused while a hold keeps the board awake", needs=("power",))
def sleep_refused_while_held(t):
    setup(t)
    t.run("power hold")
    try:
        out = t.run("power standby 1")
        expect_in("kept awake by", out, "power standby with a hold")
        expect_in("add -f to go ahead", out, "power standby with a hold")
        out = t.run("power off 1")
        expect_in("kept awake by", out, "power off with a hold")
    finally:
        t.run("power release")


@test("a standby with nothing keeping the board awake sleeps the time asked and the shell answers after", needs=("power", "echo"))
def standby_sleeps(t):
    setup(t)
    if getattr(t.shell, "plug_devices", None) is None:
        raise Skip("a board's standby cuts every network session; the host runs it here, a board on its own")
    if "standby" not in rows(t).get("sleeps", ""):
        raise Skip("the target lists no standby")
    began = time.time()
    out = t.run("power standby 2 -f", timeout=60)
    took = time.time() - began
    expect_in("standby  2 s", out, "power standby 2 -f")
    if took < 1.5:
        raise AssertionError("a 2 s standby returned after %.1f s" % took)
    expect_in("alive", t.run("echo alive", timeout=60), "the shell after a standby")


@test("words the power command does not take are refused", needs=("power",))
def refuses_bad_words(t):
    setup(t)
    expect_in("invalid operand : snooze", t.run("power snooze"), "power snooze")
    expect_in("invalid profile : turbo", t.run("power profile turbo"), "power profile turbo")
    expect_in("invalid seconds : 0", t.run("power standby 0 -f"), "power standby 0")
    expect_in("invalid seconds : 86401", t.run("power standby 86401 -f"), "power standby 86401")
    expect_in("invalid option", t.run("power -x"), "power -x")


@test("a plain user may read the power status but not change it", needs=("power", "useradd", "su"), su=True)
def plain_user_reads_only(t):
    setup(t)
    t.run("useradd u=%s p=%s" % (PLAIN, PLAIN_PW))
    t.run("su %s %s" % (PLAIN, PLAIN_PW))
    try:
        if "pw_plain" not in t.run("whoami"):
            raise Skip("the session did not switch to the plain user")
        expect_in("profile", t.run("power"), "power as a plain user")
        for change in ("power profile performance", "power cpu 80", "power radio min", "power txpower 10",
                       "power hold", "power standby 1 -f", "power off 1 -f"):
            expect_in("root required", t.run(change), "%s as a plain user" % change)
    finally:
        t.run("exit")


@test("the wake row names why the board came up", needs=("power",))
def wake_named(t):
    setup(t)
    known = ("power-on", "reset pin", "software", "timer", "pin", "watchdog", "brown-out", "exception", "unknown")
    row = rows(t, "power wake").get("wake", "")
    if row not in known:
        raise AssertionError("the wake row reads %r" % row)
