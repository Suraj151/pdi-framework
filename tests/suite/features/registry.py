#!/usr/bin/env python3

"""
Registration and running for the transport-agnostic feature suites.

A test here is written against a shell and nothing else, so the same assertion
runs against the host process, a board on a serial cable and a board over ssh.
What the target cannot do it is skipped for, by name and with the reason, so a
build that compiled a service out reports that rather than a wall of failures.

Tests share one session: a board cannot be restarted between them the way a
host process can. So each works inside its own directory and puts back anything
it changed.
"""

import atexit
import importlib
import os
import pkgutil
import re
import threading
import time

from ..driver.shell import PROMPT, CTRL_C, ShellError, strip_ansi

DEFAULT_PORTAL_PORT = 80
PORTAL_OWN_WAIT = 10.0

IPV4 = re.compile(r"\b(\d{1,3}(?:\.\d{1,3}){3})\b")

GREEN = "\033[32m"
RED = "\033[31m"
YELLOW = "\033[33m"
DIM = "\033[2m"
RESET = "\033[0m"

TESTS = []


class Skip(Exception):
    """Raised by a test that finds the target cannot do what it needs."""


def expect_in(needle, haystack, what):
    if needle not in haystack:
        raise AssertionError("%s: expected %r in:\n%s" % (what, needle, haystack))


def expect_not_in(needle, haystack, what):
    if needle in haystack:
        raise AssertionError("%s: did not expect %r in:\n%s" % (what, needle, haystack))


def expect_any(needles, haystack, what):
    if not any(needle in haystack for needle in needles):
        raise AssertionError("%s: expected one of %r in:\n%s" % (what, needles, haystack))


def ssh_port(t):
    """
    The port the target's ssh server is really on.

    A board serves 22. A host process cannot bind a privileged port and moves
    to a shadow, so asking 22 there reaches the developer machine's own sshd
    and tests it instead of the target.
    """
    probe = getattr(t.shell, "is_listening", None)
    found = probe(22) if probe is not None else 22
    if not found:
        raise Skip("the target has no ssh listener to probe")
    return found


class Test(object):

    def __init__(self, feature, name, fn, needs, mounts, services, su, slow, unsettles_network=False):
        self.feature = feature
        self.name = name
        self.fn = fn
        self.needs = tuple(needs)
        self.mounts = tuple(mounts)
        self.services = tuple(services)
        self.su = su
        self.slow = slow
        self.unsettles_network = unsettles_network

    @property
    def full_name(self):
        return "%s.%s" % (self.feature, self.name)


def listed(path):
    """The suite.name lines of a test list, blank lines and # comments left out."""
    if path not in _LISTS:
        with open(path) as names:
            _LISTS[path] = set(line.strip() for line in names
                               if line.strip() and not line.lstrip().startswith("#"))
    return _LISTS[path]


_LISTS = {}


def selected(only, full_name):
    """
    Whether a filter picks a test. A filter holding a dot is anchored at the
    suite, so "fs." never reaches "synthfs."; a bare word matches anywhere.
    "@<file>" picks the tests the file lists, "@<file>#<suite>" those of one suite.
    """
    if not only:
        return True
    if only.startswith("@"):
        path, _, suite = only[1:].partition("#")
        return full_name in listed(path) and (not suite or full_name.startswith(suite + "."))
    if "." in only:
        return full_name.startswith(only)
    return only in full_name


def test(name, needs=(), mounts=(), services=(), su=False, slow=False, unsettles_network=False):
    """
    Register one test.

    needs/mounts/services are what the target must have for the test to mean
    anything; absent, it is skipped. su marks a test that changes the logged in
    user, so the runner puts the session back afterwards. unsettles_network
    marks a test that changes the radio, which a board's station may answer by
    leaving the network for a while: the runner gives it the serial lane, then
    waits the drop out before the network lanes get the next test.
    """
    def register(fn):
        feature = fn.__module__.rsplit(".", 1)[-1]
        if feature.startswith("test_"):
            feature = feature[len("test_"):]
        TESTS.append(Test(feature, name, fn, needs, mounts, services, su, slow, unsettles_network))
        return fn
    return register


_UNFINISHED = []


def _finish_unfinished():
    """
    Undo what suites set up on a target whose run never reached its end, so a
    run stopped by Ctrl+C, a kill or a lost connection still leaves the board
    as it was found.
    """
    while _UNFINISHED:
        _UNFINISHED.pop().finish()


atexit.register(_finish_unfinished)


class Target(object):
    """What a test is handed: a shell, what it can do, and a place to work."""

    def __init__(self, shell, caps, username, password, timeout=20.0, peer_factory=None):
        self.shell = shell
        self.caps = caps
        self.username = username
        self.password = password
        self.timeout = timeout
        self._peer_factory = peer_factory
        self._workspaces = []
        self._made = []
        self._sync = 0
        self._portal_at = None
        self._portals = []
        self._finalizers = []

    def adopt_finalizers(self, other):
        """
        Take over another target's pending suite teardown.

        Used when a transport is re-dialled mid-run: the suite that registered
        the restore is still running, and the work still has to be undone.
        """
        self._finalizers = other._finalizers
        other._finalizers = []
        if other in _UNFINISHED:
            _UNFINISHED.remove(other)
        if self._finalizers and self not in _UNFINISHED:
            _UNFINISHED.append(self)

    def at_exit(self, fn):
        """
        Run fn once, after the last test of the suite that registered it,
        instead of after this one.

        For state that is expensive to set up and has to be put back: a suite
        that reconfigures a persistent setting registers the restore here so
        the tests in between share one setup, and the suites after it find the
        board as it was, with nothing of this suite's still running on it.
        """
        self._finalizers.append(fn)
        if self not in _UNFINISHED:
            _UNFINISHED.append(self)

    def finish(self):
        import inspect
        while self._finalizers:
            fn = self._finalizers.pop()
            try:
                # a cleanup that takes an argument is handed the target that is
                # finishing, which may be a later lane than the one that set it up
                try:
                    takes_target = len(inspect.signature(fn).parameters) > 0
                except (TypeError, ValueError):
                    takes_target = False
                if takes_target:
                    fn(self)
                else:
                    fn()
            except Exception as err:
                print("       %scould not undo a suite's setup: %s%s"
                      % (DIM, err, RESET), flush=True)
        if self in _UNFINISHED:
            _UNFINISHED.remove(self)

    def dial(self, password=None):
        """
        Open another connection and hand it back unauthenticated.

        Raises ShellError when the target refuses, which a caller testing a
        refusal wants to see rather than have turned into a skip.
        """
        if self._peer_factory is None:
            raise Skip("this transport cannot open a second session")

        return self._peer_factory(password or self.password)

    def peer(self, login=True):
        """
        A second, independent session on the same target.

        Only a transport that can dial again has one: a board on a serial cable
        is a single terminal. Dialling is not enough either — a service that
        serves one client at a time accepts the connection and then never
        speaks to it, so the session is skipped unless it actually reaches a
        prompt. The caller closes what it opens.

        A target with a small session pool releases the previous peer a second
        or two after it goes away, and these tests open and close peers back to
        back. So a refusal is retried for a while before it is believed: the
        difference between "cannot" and "not yet" is the whole point of the
        skip, and getting it wrong reports a working target as a limited one.
        """
        deadline = time.time() + max(self.timeout, 20.0)
        last = None

        while True:
            try:
                peer = self.dial()
            except ShellError as err:
                last = "a second connection was refused: %s" % err
                peer = None

            if peer is not None:
                if not login:
                    return peer

                try:
                    peer.attach(self.username, self.password,
                                timeout=min(self.timeout, 12.0))
                    return peer
                except ShellError:
                    last = "the target serves one session at a time"
                    peer.close()

            if time.time() >= deadline:
                raise Skip(last)

            time.sleep(2.0)

    def address(self):
        """
        An address the target answers on from here.

        A network transport already holds one. A board on a serial cable is
        asked for its own, which is also the only honest source: the station
        address is whatever the operator's network handed it.
        """
        known = getattr(self.shell, "host", None)
        if known:
            return known

        for found in IPV4.findall(self.run("net ip")):
            if found not in ("0.0.0.0", "255.255.255.255"):
                return found

        raise Skip("the target has no address to reach its portal on")

    def portal(self, login=True, username=None, password=None):
        """
        A fresh conversation with the web portal, logged in by default.

        The address and port are found once and reused; the session is not, so
        one test cannot inherit another's cookie. The table holds only a couple
        of sessions, so every one opened here is logged out again in cleanup
        even if the test that opened it failed.
        """
        from ..driver.portal import Portal, PortalError

        if self._portal_at is None:
            if hasattr(self.shell, "owned_ports"):
                began = time.time()
                port = self.shell.is_listening(DEFAULT_PORTAL_PORT)
                while 0 == port and time.time() - began < PORTAL_OWN_WAIT:
                    time.sleep(0.2)
                    port = self.shell.is_listening(DEFAULT_PORTAL_PORT)
                found = Portal.reachable(self.address(), port=port, timeout=min(self.timeout, 15.0)) if port else None
            else:
                found = Portal.reachable(self.address(), timeout=min(self.timeout, 15.0))
            self._portal_at = (found.host, found.port, found.secure) if found else ()

        if not self._portal_at:
            raise Skip("the target serves no http portal")

        portal = Portal(self._portal_at[0], self._portal_at[1],
                        timeout=min(self.timeout, 15.0),
                        secure=self._portal_at[2])
        self._portals.append(portal)

        if login:
            who = username or self.username
            answer = portal.login(who, password or self.password)
            if portal.session_cookie() is None:
                said = re.findall(r"(Wrong Credentials\.|Too many attempts[^<]*|No session slot free\.)", answer.body or "")
                raise PortalError("the portal refused %s: status %d %s"
                                  % (who, answer.status, said))

        return portal

    def run(self, command, timeout=None):
        return self.shell.run(command, timeout or self.timeout)

    def keep_awake_while(self, work):
        """
        Run work, a call that holds this test on a connection of its own for a
        long time, such as a large transfer, while this lane's shell is given
        something harmless to do every KEEPALIVE_AFTER seconds. The target is
        entitled to reclaim a shell left idle, and the test is still using it.
        Returns what work returned and raises what it raised.
        """
        outcome = {}

        def body():
            try:
                outcome["value"] = work()
            except BaseException as err:
                outcome["error"] = err

        worker = threading.Thread(target=body, daemon=True)
        worker.start()
        while True:
            worker.join(KEEPALIVE_AFTER)
            if not worker.is_alive():
                break
            self.run("pwd", min(self.timeout, 10.0))

        if "error" in outcome:
            raise outcome["error"]
        return outcome.get("value")

    def workspace(self, name):
        """
        A directory of this test's own, emptied first in case a previous run
        died before it could clean up. Returns the path, with the session
        already in it.
        """
        path = "/" + name
        self.run("cd /")
        self.run("rm -r %s" % path)
        made = self.run("mkdir %s" % path)
        self.run("cd %s" % path)

        # a workspace that could not be made leaves the session in /, and every
        # file the test goes on to write would land there and never be removed
        if path not in self.run("pwd"):
            raise AssertionError("could not make the workspace %s: %s" % (path, made.strip()))

        self._workspaces.append(path)
        return path

    def make_dir(self, path):
        """
        Make a directory outside the workspace, for a file the target only reads
        from one fixed place. Cleanup removes it again with whatever it holds
        when this test was the one that made it, and leaves one that was already
        there; a parent that cannot be listed counts as already there.
        """
        parent, name = path.rstrip("/").rsplit("/", 1)
        names = dir_names(self, parent or "/")
        self.run("mkdir %s" % path)
        if names is not None and name not in names:
            self._made.append(path)
        return path

    def write(self, path, text):
        """
        Put a line of text in a file the only way a terminal can. Callers that
        need several lines call this once per line with >> .
        """
        self.run("echo %s > %s" % (text, path))

    def append(self, path, text):
        self.run("echo %s >> %s" % (text, path))

    def become_root(self):
        self.run("su %s %s" % (self.username, self.password))

    def resync(self):
        """
        Get back to a prompt before anything else is typed.

        A test that failed part way through an interactive command leaves that
        command waiting for input, and the next line typed — a cleanup command,
        or the first line of the next test — is swallowed as its answer. That
        turns one failure into a cascade of them, so the session is interrupted
        and confirmed at a prompt first.
        """
        for _ in range(3):
            self.shell.send_raw(CTRL_C)
            self.shell.drain(0.4, 4.0)

            # a token rather than a prompt: counting prompts goes wrong the
            # moment one arrives later than the drain waited, and from then on
            # every command reads the previous command's output. Reading up to
            # something only this call could have produced discards whatever
            # was queued, however much of it there is.
            self._sync += 1
            token = "sync%d" % self._sync
            try:
                self.shell.send_line("echo %s" % token)
                self.shell.expect(token, 8.0)
                self.shell.expect(PROMPT, 8.0)
                return True
            except ShellError:
                continue

        return False

    def cleanup(self):
        for portal in self._portals:
            try:
                portal.logout()
            except Exception:
                pass
        self._portals = []

        self.resync()
        self.run("cd /")
        for path in self._workspaces:
            self.run("rm -r %s" % path)
        self._workspaces = []
        for path in reversed(self._made):
            self.run("rm -r %s" % path)
        self._made = []


# names the framework keeps at the top of the root itself; the end-of-run sweep
# never removes one, even when it first appeared during the run
ROOT_KEEP = frozenset((".", "..", ".env", ".ssh", ".term_history", "etc", "var", "temp",
                       "tmp", "proc", "sys", "dev"))


def root_names(target):
    """The names at the top of /, or None when the listing could not be read."""
    return dir_names(target, "/")


def dir_names(target, path):
    """The names in a directory, or None when the listing could not be read."""
    try:
        out = target.run("ls -la %s" % path)
    except Exception:
        return None

    names = set()
    for line in out.splitlines():
        cols = line.split()
        if len(cols) >= 6 and cols[0][:1] in ("-", "d", "l", "c", "b"):
            names.add(cols[-1])

    # every listing carries . and .. — one without them was not a listing, and
    # treating it as an empty directory would sweep everything after it
    if not {".", ".."} <= names:
        return None
    return names


def sweep_root(target, before):
    """
    Remove what the run left at the top of /: only a name that was not there
    when the run began and that the framework does not keep there itself. A
    test that died before its own cleanup is the usual source.
    """
    if before is None:
        return

    after = root_names(target)
    if after is None:
        return

    target.run("cd /")
    for name in sorted(after - before - ROOT_KEEP):
        target.run("rm -r /%s" % name)
        print("       %sremoved /%s, left behind by the run%s" % (DIM, name, RESET), flush=True)


MEMINFO = re.compile(r"^(MemFree|MemMaxBlock|AllocRefused):\s*(\d+)", re.M)


def meminfo(target):
    """The heap figures /proc/meminfo reports, or None when it cannot be read."""
    try:
        out = target.run("cat /proc/meminfo")
    except Exception:
        return None
    found = dict((key, int(value)) for key, value in MEMINFO.findall(out))
    return found if "MemFree" in found else None


def task_names(target):
    """The tasks ps lists, as name(pid), or None when ps cannot be read."""
    try:
        out = strip_ansi(target.run("ps"))
    except Exception:
        return None
    rows = [line.split() for line in out.splitlines()]
    return set("%s(%s)" % (row[-1], row[0]) for row in rows if len(row) >= 10 and row[0].isdigit())


class HeapWatch(object):
    """
    The board's heap at every suite boundary, so a suite that leaves memory
    behind or drives the allocator into refusals shows by name. The heap moves
    between discrete levels, so a lone reading is not a measurement: the start
    and the end of the run take the median of three. This only reports; the
    thresholds that fail a run come once runs have shown what is normal.
    """

    def __init__(self, target):
        self.target = target
        self.start = self._median()
        self.last = self.start
        self.refused_at_start = self.start.get("AllocRefused") if self.start else None
        self.rows = []
        self.tasks = task_names(target)

    def _median(self):
        readings = [r for r in (meminfo(self.target) for _ in range(3)) if r]
        if not readings:
            return None
        keys = set(readings[0])
        return dict((key, sorted(r.get(key, 0) for r in readings)[len(readings) // 2])
                    for key in keys)

    def suite_done(self, suite):
        now = meminfo(self.target)
        if not now or not self.last:
            return
        refused = now.get("AllocRefused", 0) - self.last.get("AllocRefused", 0)
        change = now["MemFree"] - self.last["MemFree"]
        self.rows.append((suite, now["MemFree"], change, now.get("MemMaxBlock"), refused))
        note = ", %d allocation(s) refused" % refused if refused > 0 else ""
        print("       %sheap after %s: %d B free (%+d), largest block %s B%s%s"
              % (DIM, suite, now["MemFree"], change, now.get("MemMaxBlock", "?"), note, RESET),
              flush=True)
        tasks = task_names(self.target)
        if tasks is not None and self.tasks is not None and tasks != self.tasks:
            print("       %stasks after %s: started %s, ended %s%s"
                  % (DIM, suite, " ".join(sorted(tasks - self.tasks)) or "none",
                     " ".join(sorted(self.tasks - tasks)) or "none", RESET), flush=True)
        self.tasks = tasks if tasks is not None else self.tasks
        self.last = now

    def summary(self):
        if not self.start:
            print("       %sheap: /proc/meminfo could not be read, nothing was watched%s"
                  % (DIM, RESET), flush=True)
            return
        end = self._median()
        if not end:
            return
        change = end["MemFree"] - self.start["MemFree"]
        refused = end.get("AllocRefused", 0) - (self.refused_at_start or 0)
        print("  %sheap over the run: %d -> %d B free (%+d), largest block %s -> %s B, "
              "%d allocation(s) refused%s"
              % (DIM, self.start["MemFree"], end["MemFree"], change,
                 self.start.get("MemMaxBlock", "?"), end.get("MemMaxBlock", "?"), refused, RESET),
              flush=True)
        worst = sorted(self.rows, key=lambda row: row[2])[:3]
        for suite, free, delta, block, ref in worst:
            if delta < 0:
                print("  %s  most heap left behind: %s %+d B%s" % (DIM, suite, delta, RESET),
                      flush=True)


def discover():
    """Import every test_*.py beside this file so its decorators run."""
    package = os.path.dirname(os.path.abspath(__file__))
    for entry in sorted(pkgutil.iter_modules([package])):
        if entry.name.startswith("test_"):
            importlib.import_module("%s.%s" % (__package__, entry.name))

    return TESTS


class Lane(object):
    """One transport in the rotation, and how to open it again."""

    def __init__(self, label, target, reopen=None):
        self.label = label
        self.target = target
        self.reopen = reopen


def run_interleaved(lanes, only=None, verbose=False):
    """
    Run the suite once across several targets at the same time, rotating which
    one each test lands on. Returns (passed, failed, skipped).

    Every session stays open for the whole run, so the target is held at the
    multi-session load it would see in use, which running one transport after
    another never does. Tests still execute one at a time: they share the
    board's mqtt config, /etc/hosts and user store, so two running at once
    would corrupt each other rather than test anything.

    Each test runs once rather than once per transport, which is where the time
    goes. A test the assigned target cannot do is offered to the others before
    it is called a skip, so a transport-limited test still runs wherever it can.

    lanes is a list of Lane. A transport that dies is re-dialled and stays in
    the rotation; only one that cannot be re-opened is dropped.
    """
    discover()

    alive = list(lanes)
    for lane in list(alive):
        try:
            lane.target.resync()
        except ShellError:
            _recover(alive, lane)

    before_root = root_names(alive[0].target) if alive else None
    watch = HeapWatch(alive[0].target) if alive else None
    current = None

    passed = 0
    failed = []
    skipped = []
    turn = 0
    started = time.time()
    touched = dict((lane.label, time.time()) for lane in lanes)
    declined = dict((lane.label, 0) for lane in lanes)
    revived = {}
    unsettled = False

    for item in TESTS:
        if not selected(only, item.full_name):
            continue

        if current is not None and item.feature != current:
            _finish_suite(alive, lanes)
            if unsettled:
                _settle(alive, _serial_lane(alive), "the end of %s" % current)
                unsettled = False
            if watch is not None and alive:
                watch.target = alive[0].target
                watch.suite_done(current)
            _revive(alive, lanes, revived)
        current = item.feature

        if not alive:
            skipped.append((item.full_name, "not run, every connection was lost"))
            continue

        # offer the test to each target in turn, starting where the rotation
        # left off, until one of them is able to run it
        reasons = []
        ran = False

        order = [alive[(turn + offset) % len(alive)] for offset in range(len(alive))]
        if item.unsettles_network:
            order.sort(key=lambda each: SERIAL_LANE != each.label)

        for lane in order:
            label, target = lane.label, lane.target

            reason = target.caps.why_skip(item.needs, item.mounts, item.services)
            if reason:
                reasons.append("%s: %s" % (label, reason))
                declined[label] = declined.get(label, 0) + 1
                continue

            began = time.time()
            others = _OthersAwake(alive, lane, touched)
            try:
                with others:
                    item.fn(target)
                took = (time.time() - began) * 1000.0
                passed += 1
                ran = True
                if verbose:
                    print("  %sok%s   %s %s[%s, %.0f ms]%s"
                          % (GREEN, RESET, item.full_name, DIM, label, took, RESET), flush=True)
                else:
                    print("  %sok%s   %s %s[%s]%s"
                          % (GREEN, RESET, item.full_name, DIM, label, RESET), flush=True)
            except Skip as reason:
                reasons.append("%s: %s" % (label, reason))
                declined[label] = declined.get(label, 0) + 1
            except Exception as err:
                failed.append(item.full_name)
                ran = True
                print("  %sFAIL%s %s %s[%s]%s"
                      % (RED, RESET, item.full_name, DIM, label, RESET), flush=True)
                print("       %s" % str(err).replace("\n", "\n       "), flush=True)
                if isinstance(err, ShellError):
                    _recover(alive, lane)
            finally:
                try:
                    target.cleanup()
                    if item.su:
                        target.become_root()
                except Exception as err:
                    print("       %scould not restore %s: %s%s"
                          % (DIM, label, err, RESET), flush=True)
                    if isinstance(err, ShellError):
                        _recover(alive, lane)

            for other in others.failed:
                if other in alive:
                    _recover(alive, other)

            if ran:
                touched[label] = time.time()
                if item.unsettles_network:
                    unsettled = True
                    _settle(alive, lane, item.full_name)
                break

        turn += 1
        _keep_awake(alive, touched)

        if not ran:
            note = "; ".join(reasons) if reasons else "no target could run it"
            skipped.append((item.full_name, note))
            print("  %sskip%s %s %s(%s)%s"
                  % (YELLOW, RESET, item.full_name, DIM, note, RESET), flush=True)

    _finish_suite(alive, lanes)

    if watch is not None and alive and current is not None:
        watch.target = alive[0].target
        watch.suite_done(current)

    for lane in alive:
        try:
            sweep_root(lane.target, before_root)
            break
        except Exception as err:
            print("       %scould not sweep / on %s: %s%s" % (DIM, lane.label, err, RESET), flush=True)

    if watch is not None and alive:
        watch.target = alive[0].target
        watch.summary()

    elapsed = (time.time() - started) * 1000.0
    print("")

    # a transport that quietly declines everything still looks fine, because
    # another one picks the test up and reports the pass
    for lane in lanes:
        if declined.get(lane.label):
            print("%s%s declined %d test(s); another transport ran them%s"
                  % (YELLOW, lane.label, declined[lane.label], RESET))

    # a byte that is not text can corrupt a read without failing anything, so
    # say so even on a green run rather than losing it to the transcript
    for lane in lanes:
        seen = getattr(lane.target.shell, "raw_anomalies", None)
        if seen:
            print("%s%s read %d chunk(s) that were not text: %s%s"
                  % (YELLOW, lane.label, len(seen), ", ".join(seen[:4]), RESET))

    print("----------------------------------------------------------")
    total = passed + len(failed) + len(skipped)
    if failed:
        print("%s%d failed%s, %d passed, %d skipped, %d total in %.0f ms"
              % (RED, len(failed), RESET, passed, len(skipped), total, elapsed))
    else:
        print("%s%d passed%s, %d skipped, %d total in %.0f ms"
              % (GREEN, passed, RESET, len(skipped), total, elapsed))

    return passed, failed, skipped


# A shell the target considers idle is reclaimed after a few minutes, which is
# correct for an abandoned client and wrong for a session waiting its turn: a
# slow suite can leave one untouched for longer than the window. Well inside it,
# each waiting transport is given something harmless to do.
KEEPALIVE_AFTER = 60.0

# A radio setting changed on a board can take its station off the network some
# seconds later and bring it back some seconds after that (esp8266: about 9 s,
# then 5 to 10 s). The serial lane watches the station until it has stayed
# joined for SETTLE_QUIET, or has come back from a drop, before the network
# lanes are given the next test; SETTLE_REJOIN caps the wait.
SERIAL_LANE = "serial"
SETTLE_QUIET = 20.0
SETTLE_REJOIN = 90.0
SETTLE_POLL = 2.0


def _serial_lane(alive):
    return next((lane for lane in alive if SERIAL_LANE == lane.label), None)


def _joined(target):
    """True while the station is on the network, False while it is not, None when the shell did not answer."""
    try:
        out = target.run("net ip", min(target.timeout, 10.0))
    except ShellError:
        return None
    if "failing to connect" in out:
        return False
    return re.search(r"^\s*rssi\b", out, re.M) is not None


def _settle(alive, lane, after):
    """
    Wait out a drop a radio change may cause, watching from the serial lane, then
    put every network lane back, re-dialling the ones the drop closed. What it saw
    goes in the run's log, so a drop reads as a drop and not as the failure of
    whichever test the network lanes ran next.
    """
    if lane is None or SERIAL_LANE != lane.label or len(alive) < 2:
        return

    began = time.time()
    dropped_at = None
    back_at = None
    while True:
        waited = time.time() - began
        joined = _joined(lane.target)
        if joined is False and dropped_at is None:
            dropped_at = waited
        if joined and dropped_at is not None and back_at is None:
            back_at = waited
        if joined and waited >= SETTLE_QUIET and (back_at is None or waited - back_at >= SETTLE_POLL):
            break
        if waited >= SETTLE_REJOIN:
            break
        time.sleep(SETTLE_POLL)

    waited = time.time() - began
    if dropped_at is None:
        seen = "the station stayed on the network for %.0f s" % waited
    elif back_at is None:
        seen = "the station left the network at %.0f s and was not back after %.0f s" % (dropped_at, waited)
    else:
        seen = "the station left the network at %.0f s and was back at %.0f s" % (dropped_at, back_at)
    print("       %safter %s: %s%s" % (DIM, after, seen, RESET), flush=True)

    for other in list(alive):
        if other is not lane:
            _recover(alive, other)


def _finish_suite(alive, lanes):
    """
    Undo what the suite that just ended set up. Every lane's cleanup runs on a
    lane that is still connected: the lane that set a fixture up may have been
    closed and re-dialled since.
    """
    if alive:
        keeper = alive[0].target
        for lane in lanes:
            if lane.target is not keeper and lane.target._finalizers:
                keeper._finalizers = lane.target._finalizers + keeper._finalizers
                lane.target._finalizers = []
                if lane.target in _UNFINISHED:
                    _UNFINISHED.remove(lane.target)
        keeper.finish()
    for lane in lanes:
        lane.target.finish()


class _OthersAwake(object):
    """
    While one test runs, the lanes it is not using are given something harmless
    to do once they have been idle for KEEPALIVE_AFTER, so a test that runs past
    the target's idle window does not cost them their shells. One test runs at a
    time, so those lanes are free. A lane that answers late or not at all keeps
    its turns, since a line it was sent still counts as activity on the target,
    and is handed back once the test is over to be resynced or recovered there.
    """

    def __init__(self, alive, busy, touched):
        self.others = [lane for lane in alive if lane is not busy]
        self.touched = touched
        self.failed = []
        self.done = threading.Event()
        self.worker = threading.Thread(target=self._loop, daemon=True)

    def __enter__(self):
        if self.others:
            self.worker.start()
        return self

    def __exit__(self, *exc):
        self.done.set()
        if self.worker.is_alive():
            self.worker.join()
        return False

    def _loop(self):
        while not self.done.wait(5.0):
            for lane in self.others:
                if time.time() - self.touched.get(lane.label, time.time()) < KEEPALIVE_AFTER:
                    continue
                try:
                    lane.target.run("pwd", min(lane.target.timeout, 10.0))
                except Exception:
                    if lane not in self.failed:
                        self.failed.append(lane)
                self.touched[lane.label] = time.time()


# A lane given up on is dialled again at a suite boundary, so a target that
# restarted mid-run gets its transports back; this many times at most.
REVIVE_ATTEMPTS = 5


def _revive(alive, lanes, attempts):
    """
    Dial each lane that left the rotation again, and put it back when it
    answers. The finalizers it carried have already moved to a live lane.
    """
    for lane in lanes:
        if lane in alive or lane.reopen is None:
            continue
        if attempts.get(lane.label, 0) >= REVIVE_ATTEMPTS:
            continue
        attempts[lane.label] = attempts.get(lane.label, 0) + 1
        try:
            lane.target = lane.reopen()
        except Exception as err:
            print("       %s%s is still gone: %s%s" % (DIM, lane.label, err, RESET), flush=True)
            continue
        alive.append(lane)
        print("       %s%s is back; %d transport(s)%s" % (DIM, lane.label, len(alive), RESET), flush=True)


def _keep_awake(alive, touched):
    now = time.time()

    for lane in list(alive):
        if now - touched.get(lane.label, now) < KEEPALIVE_AFTER:
            continue

        try:
            lane.target.run("pwd", min(lane.target.timeout, 10.0))
        except Exception:
            _recover(alive, lane)
        touched[lane.label] = time.time()


def _recover(alive, lane):
    """
    Put a lane back in service, or take it out of the rotation.

    A target is entitled to reclaim a shell it considers idle, and a slow test
    elsewhere can leave one untouched for longer than that. Losing the
    transport for the rest of the run would cost the coverage it was carrying,
    so it is dialled again before it is given up on.
    """
    try:
        if lane.target.resync():
            return
    except Exception:
        pass

    if lane.reopen is not None:
        try:
            fresh = lane.reopen()
            fresh.adopt_finalizers(lane.target)
            lane.target = fresh
            print("       %s%s was dropped and has been reconnected%s"
                  % (DIM, lane.label, RESET), flush=True)
            return
        except Exception as err:
            print("       %s%s could not be reconnected: %s%s"
                  % (DIM, lane.label, err, RESET), flush=True)

    if lane in alive:
        alive.remove(lane)

    print("       %s%s is gone; %d transport(s) left%s"
          % (DIM, lane.label, len(alive), RESET), flush=True)


def run(shell, caps, username, password, only=None, verbose=False, timeout=20.0,
        peer_factory=None):
    """
    Run every discovered test against one already logged in shell. Returns
    (passed, failed, skipped).
    """
    discover()

    target = Target(shell, caps, username, password, timeout, peer_factory)
    target.resync()
    before_root = root_names(target)
    watch = HeapWatch(target)
    current = None

    passed = 0
    failed = []
    skipped = []

    started = time.time()
    lost = None
    aborted = None
    for index, item in enumerate(TESTS):
        if not selected(only, item.full_name):
            continue

        if current is not None and item.feature != current:
            target.finish()
            watch.suite_done(current)
        current = item.feature

        reason = caps.why_skip(item.needs, item.mounts, item.services)
        if reason:
            skipped.append((item.full_name, reason))
            print("  %sskip%s %s %s(%s)%s" % (YELLOW, RESET, item.full_name, DIM, reason, RESET),
                  flush=True)
            continue

        began = time.time()
        try:
            item.fn(target)
            took = (time.time() - began) * 1000.0
            passed += 1
            if verbose:
                print("  %sok%s   %s %s(%.0f ms)%s" % (GREEN, RESET, item.full_name, DIM, took, RESET),
                      flush=True)
            else:
                print("  %sok%s   %s" % (GREEN, RESET, item.full_name), flush=True)
        except Skip as reason:
            skipped.append((item.full_name, str(reason)))
            print("  %sskip%s %s %s(%s)%s" % (YELLOW, RESET, item.full_name, DIM, reason, RESET),
                  flush=True)
        except Exception as err:
            failed.append(item.full_name)
            print("  %sFAIL%s %s" % (RED, RESET, item.full_name), flush=True)
            print("       %s" % str(err).replace("\n", "\n       "), flush=True)
            if isinstance(err, ShellError):
                lost = err
        finally:
            # a test that failed part way through still has a directory open
            # and may have left the session as another user
            try:
                target.cleanup()
                if item.su:
                    target.become_root()
            except Exception as err:
                print("       %scould not restore the session: %s%s" % (DIM, err, RESET), flush=True)
                if lost is None and isinstance(err, ShellError):
                    lost = err

        # Once the target has closed the connection every remaining test fails
        # on the same dead socket, which buries the one real failure under a
        # hundred identical ones and wastes the rest of the run. One resync
        # decides whether the transport is really gone before giving up on it.
        if lost is not None:
            alive = False
            try:
                alive = target.resync()
            except Exception:
                alive = False

            if not alive:
                remaining = TESTS[index + 1:]
                if only:
                    remaining = [t for t in remaining if only in t.full_name]
                aborted = (str(lost), len(remaining))
                for pending in remaining:
                    skipped.append((pending.full_name, "not run, the connection was lost"))
                break

            lost = None

    target.finish()

    if aborted is None:
        if current is not None:
            watch.suite_done(current)
        try:
            sweep_root(target, before_root)
        except Exception as err:
            print("       %scould not sweep /: %s%s" % (DIM, err, RESET), flush=True)
        watch.summary()

    elapsed = (time.time() - started) * 1000.0
    print("")
    if aborted is not None:
        print("%sthe target closed the connection: %s%s" % (RED, aborted[0], RESET))
        print("%sstopped here; %d further tests were not run%s" % (DIM, aborted[1], RESET))

    seen = getattr(target.shell, "raw_anomalies", None)
    if seen:
        print("%sread %d chunk(s) that were not text: %s%s"
              % (YELLOW, len(seen), ", ".join(seen[:4]), RESET))

    print("----------------------------------------------------------")
    total = passed + len(failed) + len(skipped)
    if failed:
        print("%s%d failed%s, %d passed, %d skipped, %d total in %.0f ms"
              % (RED, len(failed), RESET, passed, len(skipped), total, elapsed))
    else:
        print("%s%d passed%s, %d skipped, %d total in %.0f ms"
              % (GREEN, passed, RESET, len(skipped), total, elapsed))

    return passed, failed, skipped
