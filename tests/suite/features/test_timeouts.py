#!/usr/bin/env python3

"""
The idle and handshake timeouts, observed by waiting them out.

These are the behaviours only a clock reveals: a connection that stops being
used is reclaimed so its session slot is not held for ever, and a connection
that never finishes its handshake is not left half-open. Each test opens its
own connection to the board by address — independent of the transport the suite
is reached on — idles it, and checks the board honoured the timeout its config
promises (SshConfig.h / TelnetConfig.h). The shell timeouts are minutes long,
so all but the handshake one are slow.

The one thing that has to be arranged: while a separate connection is left to
time out, the suite's own lane must be kept alive, or it is reaped too and the
run cannot continue. _keepalive touches it on a period well inside its window.
"""

import socket
import time

from .registry import test, expect_in, Skip, ssh_port
from ..driver.shell import ShellError
from ..driver.host_shell import HostShell, SHADOW_PORT_BASE


def _keepalive(t, seconds, step=20.0):
    end = time.time() + seconds
    while time.time() < end:
        time.sleep(min(step, max(0.0, end - time.time())))
        try:
            t.run("pwd")
        except ShellError:
            pass


def _telnet_peer(t):
    from ..driver.connect import connect

    try:
        peer, _ = connect("telnet:%s" % t.address())
    except (ShellError, OSError) as err:
        raise Skip("cannot reach telnet on the board: %s" % err)

    try:
        peer.attach(t.username, t.password, timeout=min(t.timeout, 15.0))
    except ShellError as err:
        peer.close()
        raise Skip("cannot open a second telnet session: %s" % err)
    return peer


@test("an ssh connection that never handshakes is dropped", slow=True)
def ssh_handshake_idle_timeout(t):
    """A tcp client that opens the ssh port and never sends its version banner
    must be closed on SSH_HANDSHAKE_IDLE_MS, not held open."""
    try:
        sock = socket.create_connection((t.address(), ssh_port(t)), timeout=15)
    except OSError as err:
        raise Skip("no ssh server reachable: %s" % err)

    sock.settimeout(25)
    try:
        start = time.time()
        closed = False
        while time.time() - start < 30:
            try:
                if not sock.recv(256):
                    closed = True
                    break
            except socket.timeout:
                break

        elapsed = time.time() - start
        if not closed:
            raise AssertionError("the server held an un-handshaked connection past its handshake timeout")
        if elapsed < 3:
            raise AssertionError("the connection dropped at once (%.1fs), not on the idle timeout" % elapsed)
    finally:
        sock.close()


@test("an ssh connection that stalls after its banner is dropped", slow=True)
def ssh_stalled_handshake_timeout(t):
    """A client that sends its version banner and then stops holds a pool slot.
    Only the banner used to be timed, so a session stalled anywhere later in the
    handshake kept its slot until the client went away on its own."""
    try:
        sock = socket.create_connection((t.address(), ssh_port(t)), timeout=15)
    except OSError as err:
        raise Skip("no ssh server reachable: %s" % err)

    sock.settimeout(30)
    try:
        sock.sendall(b"SSH-2.0-pdi_stall_probe\r\n")

        start = time.time()
        closed = False
        while time.time() - start < 40:
            try:
                if not sock.recv(512):
                    closed = True
                    break
            except socket.timeout:
                break

        elapsed = time.time() - start
        if not closed:
            raise AssertionError("the server held a stalled handshake past its idle timeout")
        if elapsed < 3:
            raise AssertionError("the connection dropped at once (%.1fs), not on the idle timeout" % elapsed)
    finally:
        sock.close()


@test("an idle sftp session is closed after the sftp timeout", slow=True)
def sftp_idle_timeout(t):
    from .test_sftp import sftp_open

    client, sftp = sftp_open(t)
    try:
        sftp.listdir(".")
        _keepalive(t, 150)   # SSH_SFTP_IDLE_MS is 120s

        try:
            sftp.listdir(".")
        except Exception:
            return           # closed as promised
        raise AssertionError("the sftp session was still alive after its idle timeout")
    finally:
        try:
            sftp.close()
        except Exception:
            pass
        client.close()


@test("an idle telnet session is closed after the telnet timeout", slow=True)
def telnet_idle_timeout(t):
    peer = _telnet_peer(t)
    try:
        peer.run("pwd", timeout=8)
        _keepalive(t, 200)   # TELNET_SHELL_IDLE_MS is 180s

        try:
            peer.run("pwd", timeout=8)
        except ShellError:
            return           # closed as promised
        raise AssertionError("the telnet session was still alive after its idle timeout")
    finally:
        peer.close()


def _telnet_at_login(t):
    port = SHADOW_PORT_BASE + 23 if isinstance(t.shell, HostShell) else 23
    try:
        sock = socket.create_connection((t.address(), port), timeout=15)
    except OSError as err:
        raise Skip("cannot reach telnet on the board: %s" % err)

    sock.settimeout(5)
    seen = b""
    start = time.time()
    while b"login:" not in seen and time.time() - start < 20:
        try:
            got = sock.recv(256)
        except socket.timeout:
            continue
        if not got:
            sock.close()
            raise Skip("the board closed the connection before its login prompt: %r" % seen[-80:])
        seen += got
    if b"login:" not in seen:
        sock.close()
        raise Skip("no login prompt within 20s: %r" % seen[-80:])
    return sock


def _closed_within(t, sock, seconds, key=None, every=20.0):
    sock.settimeout(2)
    start = time.time()
    touched = start
    while time.time() - start < seconds:
        try:
            if not sock.recv(256):
                return time.time() - start
        except socket.timeout:
            pass
        except OSError:
            return time.time() - start
        if time.time() - touched >= every:
            touched = time.time()
            try:
                t.run("pwd")
            except ShellError:
                pass
            if key is not None:
                try:
                    sock.sendall(key)
                except OSError:
                    return time.time() - start
    return None


@test("a telnet client silent at the login prompt is closed after the login timeout", slow=True)
def telnet_login_prompt_timeout(t):
    """A client that connects and never logs in holds a pool slot. It is closed on
    TELNET_LOGIN_TIMEOUT_MS (60s), not kept because the login waits for its answer."""
    sock = _telnet_at_login(t)
    try:
        elapsed = _closed_within(t, sock, 120)
        if elapsed is None:
            raise AssertionError("a client silent at the login prompt was still connected after 120s")
        if elapsed < 40:
            raise AssertionError("the connection dropped at %.1fs, not on the login timeout" % elapsed)
    finally:
        sock.close()


@test("a telnet client typing at the login prompt without logging in is closed after the login timeout", slow=True)
def telnet_login_timeout_counts_from_connect(t):
    """Keys that never complete a login do not extend the time to log in: the
    login timeout runs from the connection, as the slot's idle window does not."""
    sock = _telnet_at_login(t)
    try:
        elapsed = _closed_within(t, sock, 120, key=b"x")
        if elapsed is None:
            raise AssertionError("a client typing at the login prompt every 20s was still connected after 120s")
    finally:
        sock.close()


@test("a telnet session running a command is not reaped while it works", slow=True)
def busy_telnet_survives_idle(t):
    """The idle timeout must not reap a session that has a command in flight;
    a watch keeps one busy with no keyboard input for longer than the window."""
    peer = _telnet_peer(t)
    try:
        peer.send_line("watch c=whoami,i=5000,n=1000")

        # the watch having produced output is what makes the session busy, so
        # wait for that rather than for two quiet seconds. a watch that never
        # started leaves the session genuinely idle, and it would then be reaped
        # correctly and read as this test failing
        if t.username not in peer.expect_count(t.username, 1, max(t.timeout, 20.0)):
            raise Skip("the watch never produced output to keep the session busy")

        _keepalive(t, 200)   # past the 180s telnet idle window

        peer.send_raw("\x03")
        peer.drain(1.0)
        expect_in(t.username, peer.run("whoami", timeout=max(t.timeout, 20.0)),
                  "the busy session survived past its idle window")
    finally:
        peer.close()
