#!/usr/bin/env python3

"""
More than one session at a time, and what a session leaves behind.

These need a transport that can dial the target twice, so they skip on a board
reached over a single serial cable. They are the only tests that cover what
happens when a client disappears rather than logging out — the case a network
shell hits routinely and a serial console never does.
"""

import time

from .registry import test, expect_in, expect_not_in, Skip, ssh_port
from ..driver.shell import PROMPT


@test("a second session can log in while the first is open", needs=("whoami",))
def second_session(t):
    peer = t.peer()
    try:
        expect_in(t.username, peer.run("whoami", t.timeout), "the second session")
        expect_in(t.username, t.run("whoami"), "the first session still works")
    finally:
        peer.close()


@test("who lists both sessions", needs=("who",))
def who_lists_both(t):
    peer = t.peer()
    try:
        listing = t.run("who")
        rows = [line for line in listing.splitlines()
                if t.username in line and "USER" not in line]
        if len(rows) < 2:
            raise AssertionError("who showed %d session(s) with two open:\n%s"
                                 % (len(rows), listing))
    finally:
        peer.close()


@test("each session has its own working directory", needs=("cd", "pwd", "mkdir"))
def sessions_have_own_pwd(t):
    path = t.workspace("ws_pwd")

    peer = t.peer()
    try:
        # the first session is inside the workspace, the second is not
        expect_in(path, t.run("pwd"), "the first session's directory")
        expect_not_in(path, peer.run("pwd", t.timeout), "the second session's directory")
    finally:
        peer.close()


@test("a session that drops mid-prompt does not hand it to the next client",
      needs=("su", "whoami"))
def dropped_prompt_is_not_inherited(t):
    """
    A client that disappears while a command is waiting for input used to leave
    that command owned by a recycled session slot, so the next client to land on
    it was answering a prompt it never saw. The teardown path releases the
    session's commands now; this is what checks it on a real target.
    """
    first = t.peer()
    try:
        # leave su waiting for a username, then vanish without answering
        first.send_line("su")
        first.expect("user: ", t.timeout)
    finally:
        first.close()

    second = t.peer()
    try:
        # a fresh client must get a shell, not the abandoned prompt
        out = second.run("whoami", t.timeout)

        # An empty answer here says the session was granted and then said
        # nothing, which is a different defect from inheriting the prompt and
        # needs different evidence. Ask the lane that still works what the
        # board thinks it is holding, because this has only ever happened
        # inside a full run and the next occurrence has to be the one that
        # explains itself.
        if not out.strip():
            raise AssertionError(
                "the new session was granted but answered nothing.\n"
                "who says:\n%s\nfree heap:\n%s"
                % (t.run("who"), t.run("cat /proc/meminfo")))

        expect_in(t.username, out, "the new session runs its own command")
        expect_not_in("user:", out, "no inherited prompt")
        expect_not_in("Pass", out, "no inherited prompt")
    finally:
        second.close()


@test("a dropped session is not left in the session table", needs=("who",))
def dropped_session_is_released(t):
    before = len([line for line in t.run("who").splitlines() if t.username in line])

    peer = t.peer()
    peer.close()

    # the service notices the drop on its next pass rather than immediately, and
    # a fast target can be asked many times inside one pass, so wait on time
    deadline = time.time() + 15.0
    while time.time() < deadline:
        after = len([line for line in t.run("who").splitlines() if t.username in line])
        if after <= before:
            return
        time.sleep(0.5)

    raise AssertionError("the session table kept the dropped client: %d before, %d after"
                         % (before, after))


@test("a full session table refuses cleanly instead of granting a dead slot",
      needs=("whoami",), slow=True)
def full_table_refuses_cleanly(t):
    """
    The table used to grant a login when it was already full and then have
    nowhere to put the session, so the client authenticated onto a slot that
    could not run a command. A refusal is the right answer; a granted session
    that cannot run whoami is the bug. The pool must also come back once the
    extra sessions close.
    """
    from ..driver.shell import ShellError

    peers = []
    filled = False
    try:
        for _ in range(8):
            try:
                peer = t.dial()
                peer.attach(t.username, t.password, timeout=min(t.timeout, 12.0))
            except ShellError:
                filled = True
                break

            peers.append(peer)
            expect_in(t.username, peer.run("whoami", t.timeout),
                      "a granted session could not run a command")

        if not peers:
            raise Skip("could not open a session to fill the table")
        if not filled:
            raise Skip("the table did not fill in eight connections")
    finally:
        for peer in peers:
            try:
                peer.close()
            except Exception:
                pass

    recovered = t.peer()
    try:
        expect_in(t.username, recovered.run("whoami", t.timeout),
                  "the pool did not recover after the sessions closed")
    finally:
        recovered.close()


@test("the pool grants a session after a quiet interval once it has been full",
      needs=("whoami",), slow=True)
def pool_recovers_after_quiet(t):
    """
    The pool marks when it filled and gives a waiting client a grace before
    refusing it. That marker used to survive the pool emptying, so a client
    arriving after a quiet interval found a grace that had expired without it
    and was refused at once. Recovery has to hold after the quiet, not only
    on the reconnect that follows immediately.
    """
    import time

    from ..driver.shell import ShellError

    peers = []
    filled = False
    try:
        for _ in range(8):
            try:
                peer = t.dial()
                peer.attach(t.username, t.password, timeout=min(t.timeout, 12.0))
            except ShellError:
                filled = True
                break

            peers.append(peer)

        if not peers:
            raise Skip("could not open a session to fill the table")
        if not filled:
            raise Skip("the table did not fill in eight connections")
    finally:
        for peer in peers:
            try:
                peer.close()
            except Exception:
                pass

    time.sleep(8.0)

    recovered = t.peer()
    try:
        expect_in(t.username, recovered.run("whoami", t.timeout),
                  "the pool refused a session dialled after the quiet interval")
    finally:
        recovered.close()


@test("a wrong password is refused on a fresh connection", needs=("whoami",))
def wrong_password_refused(t):
    """
    Two authentication models, one expectation. Telnet and serial ask at a
    login prompt inside the session; ssh settles it in the handshake, so the
    refusal arrives as a failure to connect at all.
    """
    from ..driver.shell import ShellError

    try:
        peer = t.dial(password="not-the-password")
    except ShellError:
        return

    try:
        try:
            peer.expect("login: ", min(t.timeout, 12.0))
        except ShellError:
            # accepted by the tcp stack and then never spoken to: the same
            # one-client-at-a-time case the rest of this suite skips for
            raise Skip("the target serves one session at a time")

        peer.send_line(t.username)
        peer.expect("Password: ", t.timeout)
        peer.send_line("not-the-password")

        # back to a login prompt, not a shell
        peer.expect("login: ", t.timeout)
    finally:
        peer.close()


@test("the login asks for the password with the usual Password: prompt", needs=("whoami",))
def login_password_prompt(t):
    """
    Scripts and people driving a login wait for the words a login usually
    asks with; the prompt follows the user name and comes before the shell.
    """
    from ..driver.shell import ShellError

    try:
        peer = t.dial()
    except ShellError:
        return

    try:
        try:
            peer.expect("login: ", min(t.timeout, 12.0))
        except ShellError:
            raise Skip("the target serves one session at a time")
        peer.send_line(t.username)
        out = peer.expect("Password: ", t.timeout)
        expect_not_in("Pass : ", out, "the password prompt")
        peer.send_line(t.password)
        peer.expect(PROMPT, t.timeout)
        expect_in(t.username, peer.run("whoami"), "whoami after logging in")
    finally:
        peer.close()


SSH_FULL_POOL_WAIT = 130.0


def ssh_transport(t):
    """
    An ssh transport past its handshake. A pool kept full by other clients is
    waited out once, for the idle timeout of a transfer session and then some.
    """
    import socket
    import paramiko

    for attempt in range(2):
        sock = socket.create_connection((t.address(), ssh_port(t)), timeout=15)
        transport = paramiko.Transport(sock)
        try:
            transport.start_client(timeout=15)
            return transport
        except (paramiko.SSHException, EOFError, OSError):
            transport.close()
            if attempt:
                raise
            time.sleep(SSH_FULL_POOL_WAIT)


@test("a refused password leaves a warning naming the account, cut short and printable",
      needs=("su", "cat"), services=("SSH",), su=True)
def refused_password_is_logged(t):
    """
    A wrong password is refused at every door the same way: the syslog names
    the account that was asked for, cut to the longest name an account can
    have, so a long or binary name cannot fill or garble the log.
    """
    try:
        import paramiko
        from ..driver import ssh_shell  # noqa: F401  registers curve25519
    except ImportError as err:
        raise Skip("paramiko is not installed: %s" % err)

    short = "nosuch%d" % (int(time.time()) % 100000)
    before = t.run("cat /var/log/syslog.warning")
    t.run("su %s not-the-password" % short)
    t.become_root()

    transport = ssh_transport(t)
    try:
        try:
            transport.auth_password("x" * 40, "not-the-password")
            raise AssertionError("a 40 character name with a wrong password was let in")
        except paramiko.AuthenticationException:
            pass
    finally:
        transport.close()
    time.sleep(1.0)
    after = t.run("cat /var/log/syslog.warning")

    line = "auth: password refused for %s" % short
    if after.count(line) <= before.count(line):
        raise AssertionError("a wrong password for %s left no syslog line" % short)
    cut = "auth: password refused for %s" % ("x" * 24)
    if after.count(cut) <= before.count(cut):
        raise AssertionError("a wrong password for a 40 character name left no line with the name cut to 24")
    if "x" * 25 in after:
        raise AssertionError("the logged name was not cut to 24 characters")


@test("a telnet connection the pool has no room for is refused with a line in the syslog",
      needs=("cat",), slow=True)
def telnet_pool_refusal_is_logged(t):
    """
    A client turned away at a full pool only sees the refusal itself; the
    owner of the device learns of it from the syslog.
    """
    from ..driver.shell import ShellError

    before = t.run("cat /var/log/syslog.warning")
    peers = []
    refused = False
    try:
        for _ in range(4):
            try:
                peer = t.dial()
            except ShellError:
                refused = True
                break
            if "TelnetShell" != type(peer).__name__:
                peer.close()
                raise Skip("this lane dials ssh, the telnet pool is not reached from here")
            peers.append(peer)
            try:
                peer.attach(t.username, t.password, timeout=min(t.timeout, 15.0))
            except ShellError:
                refused = True
                break
    finally:
        for peer in peers:
            try:
                peer.close()
            except Exception:
                pass

    if not refused:
        raise Skip("the telnet pool did not fill in four connections")
    time.sleep(1.0)
    after = t.run("cat /var/log/syslog.warning")
    line = "Telnet: no free session, refusing a connection"
    if after.count(line) <= before.count(line):
        raise AssertionError("a telnet connection was refused at a full pool and the syslog says nothing")


@test("an ssh connection the pool has no room for is refused with a line in the syslog",
      needs=("cat",), services=("SSH",), slow=True)
def ssh_pool_refusal_is_logged(t):
    """
    A client turned away at a pool full of logged in sessions only sees its
    connection close; the owner of the device learns of it from the syslog.
    """
    import socket

    try:
        import paramiko
        from ..driver import ssh_shell  # noqa: F401  registers curve25519
    except ImportError as err:
        raise Skip("paramiko is not installed: %s" % err)

    before = t.run("cat /var/log/syslog.warning")
    held = []
    refused = False
    try:
        for _ in range(8):
            sock = socket.create_connection((t.address(), ssh_port(t)), timeout=15)
            transport = paramiko.Transport(sock)
            try:
                transport.start_client(timeout=20)
            except (paramiko.SSHException, EOFError, OSError):
                transport.close()
                refused = True
                break
            held.append(transport)
            transport.auth_password(t.username, t.password)
    finally:
        for transport in held:
            transport.close()

    if not refused:
        raise Skip("the ssh pool did not fill in eight connections")
    time.sleep(1.0)
    after = t.run("cat /var/log/syslog.warning")
    line = "SSH: no free session, refusing a connection"
    if after.count(line) <= before.count(line):
        raise AssertionError("an ssh connection was refused at a full pool and the syslog says nothing")


@test("logout ends the session", needs=("logout", "whoami"))
def logout_ends_session(t):
    """
    A network shell closes its channel on logout; the same command on a serial
    console drops back to a login prompt. Either way the session must stop
    running commands as the user. Driven on a peer so the test's own shell lives.
    """
    from ..driver.shell import ShellError

    peer = t.peer()
    try:
        expect_in(t.username, peer.run("whoami", t.timeout), "the peer is logged in")

        try:
            peer.send_line("logout")
        except ShellError:
            return

        try:
            after = peer.run("whoami", min(t.timeout, 8.0))
        except ShellError:
            return

        expect_not_in(t.username, after,
                      "the session still ran a command as the user after logout")
    finally:
        peer.close()
