#!/usr/bin/env python3

"""
SFTP: the file transfer subsystem, checked from both ends.

Every assertion here pairs the two views the way the portal suite does. A file
put over sftp is read back with `cat`; a file written by the shell is fetched
over sftp. Neither view alone separates a working transfer from a client and a
server that agree with each other and are both wrong.

The subsystem reassembles its own packets out of ssh channel data, so the sizes
here matter: one test deliberately writes more than fits in a single channel
payload, which is the case that used to reset the connection.
"""

import struct

from .registry import test, expect_in, expect_not_in, Skip, ssh_port

# large enough to be split across ssh channel-data payloads on the way in,
# small enough to stay quick on a board writing to littlefs
SPLIT_SIZE = 8192

# the request types the malformed-input tests aim at
SSH_FXP_OPEN = 3
SSH_FXP_OPENDIR = 11
SSH_FXP_REALPATH = 16
SSH_FXP_STAT = 17


def sftp_open(t, attempts=3, username=None, password=None):
    """
    An sftp session on the target, on its own ssh connection.

    A board serves one channel per session, so this does not share the shell's
    connection. Skips when ssh or the subsystem is not there; anything past the
    subsystem opening is a real failure.
    """
    import time

    try:
        import paramiko
    except ImportError as err:
        raise Skip("paramiko is not installed: %s" % err)

    # registers the standard curve25519 name the board offers
    from ..driver import ssh_shell  # noqa: F401

    last = None
    for attempt in range(attempts):
        client = paramiko.SSHClient()
        client.set_missing_host_key_policy(paramiko.AutoAddPolicy())
        try:
            client.connect(t.address(), port=ssh_port(t), username=username or t.username,
                           password=password or t.password, timeout=45, banner_timeout=45,
                           auth_timeout=45, allow_agent=False, look_for_keys=False)
        except Exception as err:
            last = err
            client.close()
            if attempt + 1 < attempts:
                time.sleep(3.0)
            continue

        try:
            return client, client.open_sftp()
        except Exception as err:
            client.close()
            raise Skip("the target has no sftp subsystem: %s" % err)

    raise Skip("the target has no reachable ssh server: %s" % last)


def need_room(t, size):
    """
    Skips when the root filesystem cannot hold a file of size bytes, counted in
    whole 4 KB blocks with one more for its metadata.
    """
    for line in t.run("df").splitlines():
        parts = line.split()
        if len(parts) >= 5 and parts[0] == "/" and parts[4].isdigit():
            room = int(parts[4])
            wanted = ((size + 4095) // 4096 + 1) * 4096
            if room < wanted:
                raise Skip("the root filesystem has %d bytes free, this needs %d" % (room, wanted))
            return


def patterned(size):
    """Bytes with every value in them, so a lost or reordered chunk shows."""
    return bytes(bytearray(i % 256 for i in range(size)))


@test("the sftp subsystem opens and resolves the working directory")
def sftp_realpath(t):
    """
    REALPATH is the first thing a client sends after opening the subsystem.
    Answering it wrongly used to reset the connection before any transfer.
    """
    client, sftp = sftp_open(t)
    try:
        where = sftp.normalize(".")
        if not where.startswith("/"):
            raise AssertionError("realpath answered %r, which is not an absolute path"
                                 % where)
    finally:
        sftp.close()
        client.close()


@test("a directory listing agrees with the shell", needs=("ls", "echo", "rm"))
def sftp_listing_matches(t):
    name = "sftp_seen.txt"

    t.run("rm /%s" % name)
    t.run("echo listed > /%s" % name)

    client, sftp = sftp_open(t)
    try:
        listed = sftp.listdir("/")
        if name not in listed:
            raise AssertionError("sftp did not list %s:\n%s" % (name, listed))
    finally:
        sftp.close()
        client.close()
        t.run("rm /%s" % name)


@test("a file put over sftp is on the target", needs=("cat", "rm"))
def sftp_put_reaches_the_target(t):
    name = "sftp_put.txt"

    t.run("rm /%s" % name)
    client, sftp = sftp_open(t)
    try:
        with sftp.open("/%s" % name, "wb") as fh:
            fh.write(b"put over sftp\n")

        expect_in("put over sftp", t.run("cat /%s" % name),
                  "what the target holds after an sftp put")
    finally:
        sftp.close()
        client.close()
        t.run("rm /%s" % name)


@test("a file written by the shell is readable over sftp", needs=("echo", "rm"))
def sftp_get_reads_shell_file(t):
    name = "sftp_get.txt"

    t.run("rm /%s" % name)
    t.run("echo written by the shell > /%s" % name)

    client, sftp = sftp_open(t)
    try:
        with sftp.open("/%s" % name, "rb") as fh:
            body = fh.read()

        expect_in("written by the shell", body.decode(errors="replace"),
                  "what sftp reads back")
    finally:
        sftp.close()
        client.close()
        t.run("rm /%s" % name)


@test("stat reports the size the shell reports", needs=("echo", "wc", "rm"))
def sftp_stat_size(t):
    name = "sftp_stat.txt"

    t.run("rm /%s" % name)
    t.run("echo sized > /%s" % name)

    counted = t.run("wc /%s" % name).split()
    if len(counted) < 3 or not counted[2].isdigit():
        raise Skip("wc did not report a byte count: %s" % counted)
    expected = int(counted[2])

    client, sftp = sftp_open(t)
    try:
        got = sftp.stat("/%s" % name).st_size
        if got != expected:
            raise AssertionError("sftp says %d bytes, wc says %d" % (got, expected))
    finally:
        sftp.close()
        client.close()
        t.run("rm /%s" % name)


@test("a binary file round trips byte for byte", needs=("rm",))
def sftp_binary_round_trip(t):
    name = "sftp_bin.dat"
    blob = b"\x00\xff\r\n" + patterned(512) + b"\x00tail\r\n"

    t.run("rm /%s" % name)
    client, sftp = sftp_open(t)
    try:
        with sftp.open("/%s" % name, "wb") as fh:
            fh.write(blob)
        with sftp.open("/%s" % name, "rb") as fh:
            back = fh.read()

        if back != blob:
            raise AssertionError("sent %d bytes, got %d back\nsent: %r\ngot:  %r"
                                 % (len(blob), len(back), blob[:40], back[:40]))
    finally:
        sftp.close()
        client.close()
        t.run("rm /%s" % name)


@test("a transfer larger than one channel payload round trips", needs=("rm",), slow=True)
def sftp_reassembly(t):
    """
    The subsystem accumulates ssh channel data and cuts complete sftp packets
    out of it. A payload big enough to be split across channel messages is what
    exercises that; getting it wrong used to close the connection outright.
    """
    name = "sftp_big.dat"
    blob = patterned(SPLIT_SIZE)

    t.run("rm /%s" % name)
    client, sftp = sftp_open(t)
    try:
        with sftp.open("/%s" % name, "wb") as fh:
            fh.write(blob)

        size = sftp.stat("/%s" % name).st_size
        if size != len(blob):
            raise AssertionError("stored %d of %d bytes" % (size, len(blob)))

        with sftp.open("/%s" % name, "rb") as fh:
            back = fh.read()

        if back != blob:
            first = next((i for i in range(min(len(back), len(blob)))
                          if back[i] != blob[i]), min(len(back), len(blob)))
            raise AssertionError("%d bytes back, first difference at %d"
                                 % (len(back), first))
    finally:
        sftp.close()
        client.close()
        t.run("rm /%s" % name)


@test("a read deep in a file returns the bytes at that offset", needs=("rm",))
def sftp_read_at_offset(t):
    name = "sftp_offset.bin"
    body = patterned(20000)

    t.run("rm /%s" % name)
    need_room(t, len(body))
    client, sftp = sftp_open(t)
    try:
        with sftp.open("/%s" % name, "wb") as fh:
            fh.write(body)

        with sftp.open("/%s" % name, "rb") as fh:
            for offset in (0, 5000, 12345, 19990):
                fh.seek(offset)
                got = fh.read(64)
                if got != body[offset:offset + 64]:
                    raise AssertionError("a read at %d returned %r, expected %r"
                                         % (offset, got[:16], body[offset:offset + 16]))
    finally:
        sftp.close()
        client.close()
        t.run("rm /%s" % name)


@test("one read answers with more than a kilobyte", needs=("rm",))
def sftp_read_answers_in_large_pieces(t):
    name = "sftp_piece.bin"
    body = patterned(SPLIT_SIZE)

    t.run("rm /%s" % name)
    need_room(t, len(body))
    client, sftp = sftp_open(t)
    try:
        with sftp.open("/%s" % name, "wb") as fh:
            fh.write(body)

        with sftp.open("/%s" % name, "rb") as fh:
            single = getattr(fh, "_read", None)
            if single is None:
                raise Skip("this paramiko has no single-request read")
            got = single(SPLIT_SIZE)

        if len(got) <= 1024:
            raise AssertionError("one read of %d bytes answered with %d" % (SPLIT_SIZE, len(got)))
        if got != body[:len(got)]:
            raise AssertionError("a large read answered with the wrong bytes")
    finally:
        sftp.close()
        client.close()
        t.run("rm /%s" % name)


@test("an upload longer than the channel window arrives whole", needs=("rm",), slow=True)
def sftp_upload_beyond_the_window(t):
    name = "sftp_window.bin"
    body = patterned(65536)

    t.run("rm /%s" % name)
    need_room(t, len(body))
    client, sftp = sftp_open(t)
    try:
        with sftp.open("/%s" % name, "wb") as fh:
            fh.write(body)

        with sftp.open("/%s" % name, "rb") as fh:
            got = fh.read()
        if got != body:
            raise AssertionError("a %d byte upload read back as %d bytes" % (len(body), len(got)))
    finally:
        sftp.close()
        client.close()
        t.run("rm /%s" % name)


def deep_body(size):
    """Random bytes of a fixed seed, so a lost, doubled or reordered piece shows."""
    import random
    rng = random.Random(size)
    return bytes(bytearray(rng.getrandbits(8) for _ in range(size)))


@test("a download with every read in flight at once arrives whole", needs=("rm",), slow=True)
def sftp_download_with_many_reads_in_flight(t):
    import hashlib
    name = "sftp_deep_read.bin"
    body = deep_body(786432)

    t.run("rm /%s" % name)
    need_room(t, len(body))
    client, sftp = sftp_open(t)
    try:
        def transfer():
            with sftp.open("/%s" % name, "wb") as fh:
                fh.set_pipelined(True)
                fh.write(body)
            with sftp.open("/%s" % name, "rb") as fh:
                return list(fh.readv([(offset, 16384) for offset in range(0, len(body), 16384)]))

        pieces = t.keep_awake_while(transfer)
        got = b"".join(pieces)
        if hashlib.md5(got).hexdigest() != hashlib.md5(body).hexdigest():
            raise AssertionError("%d reads in flight gave %d bytes back, not the %d written"
                                 % (len(pieces), len(got), len(body)))
    finally:
        sftp.close()
        client.close()
        t.run("rm /%s" % name)


@test("an upload with its writes pipelined arrives whole and reads back the same", needs=("rm",), slow=True)
def sftp_upload_with_many_writes_in_flight(t):
    import hashlib
    name = "sftp_deep_write.bin"
    body = deep_body(786433)

    t.run("rm /%s" % name)
    need_room(t, len(body))
    client, sftp = sftp_open(t)
    try:
        def upload():
            with sftp.open("/%s" % name, "wb") as fh:
                fh.set_pipelined(True)
                for offset in range(0, len(body), 32768):
                    fh.write(body[offset:offset + 32768])
            return sftp.stat("/%s" % name).st_size

        stored = t.keep_awake_while(upload)
        if stored != len(body):
            raise AssertionError("the upload stored %d bytes, not %d" % (stored, len(body)))

        def download():
            with sftp.open("/%s" % name, "rb") as fh:
                fh.prefetch()
                return fh.read()

        got = t.keep_awake_while(download)
        if hashlib.md5(got).hexdigest() != hashlib.md5(body).hexdigest():
            raise AssertionError("a pipelined upload read back as %d different bytes" % len(got))
    finally:
        sftp.close()
        client.close()
        t.run("rm /%s" % name)


@test("a transfer dropped without closing its file does not keep the file open",
      needs=("dd", "rm", "echo"), slow=True)
def sftp_dropped_transfer_releases_the_file(t):
    import time

    name = "sftp_drop.bin"
    copy = "sftp_drop.cpy"
    t.run("rm /%s" % name)
    t.run("rm /%s" % copy)
    try:
        for attempt in range(6):
            client, sftp = sftp_open(t)
            fh = sftp.open("/%s" % name, "wb")
            fh.write(b"held open\n")
            client.get_transport().sock.close()
            client.close()
        time.sleep(2)

        t.run("echo after the drops > /sftp_drop.src")
        out = t.run("dd if=/sftp_drop.src of=/%s" % copy)
        expect_in("bytes copied", out, "dd once dropped sftp sessions held files open")
        expect_in("after the drops", t.run("cat /%s" % copy), "the copy dd made")
    finally:
        t.run("rm /%s" % name)
        t.run("rm /%s" % copy)
        t.run("rm /sftp_drop.src")


@test("a file removed over sftp is gone from the target",
      needs=("echo", "cat", "ls", "rm"))
def sftp_remove(t):
    # the sentinel must not appear in the path: a failing `cat` echoes the path
    # it was given, so a marker shared with the filename always looks present
    name = "sftp_rm.txt"
    marker = "stillhere"

    t.run("rm /%s" % name)
    t.run("echo %s > /%s" % (marker, name))
    expect_in(marker, t.run("cat /%s" % name), "the file before sftp removes it")

    client, sftp = sftp_open(t)
    try:
        sftp.remove("/%s" % name)
    finally:
        sftp.close()
        client.close()

    expect_not_in(marker, t.run("cat /%s" % name),
                  "the contents after sftp removed it")
    expect_not_in(name, t.run("ls /"), "the listing after sftp removed it")


@test("a directory made over sftp is visible to the shell", needs=("ls", "rm"))
def sftp_mkdir(t):
    name = "sftp_dir"

    t.run("rm /%s" % name)
    client, sftp = sftp_open(t)
    try:
        sftp.mkdir("/%s" % name)
        expect_in(name, t.run("ls /"), "the directory sftp created")

        sftp.rmdir("/%s" % name)
        expect_not_in(name, t.run("ls /"), "the directory after sftp removed it")
    finally:
        sftp.close()
        client.close()
        t.run("rm /%s" % name)


@test("sftp and a shell session can be open at once", needs=("cat", "rm"))
def sftp_alongside_a_shell(t):
    """
    Editing a file in a graphical client opens a second connection while the
    first is still there — the case the session pool was widened for. The shell
    session the suite is already running on counts as one of them here.
    """
    name = "sftp_concurrent.txt"

    t.run("rm /%s" % name)
    client, sftp = sftp_open(t)
    try:
        with sftp.open("/%s" % name, "wb") as fh:
            fh.write(b"written while a shell is open\n")

        # the suite's own session must still work with sftp holding a slot
        expect_in("written while a shell is open", t.run("cat /%s" % name),
                  "the shell reading a file sftp just wrote")
    finally:
        sftp.close()
        client.close()
        t.run("rm /%s" % name)


def sftp_channel(t):
    """
    A raw sftp channel, so a test can send bytes paramiko would never build.

    Everything above goes through paramiko's client, which only ever sends well
    formed requests. The parser's bounds checks are only reachable from here.
    """
    import paramiko  # noqa: F401

    client, sftp = sftp_open(t)
    try:
        channel = client.get_transport().open_session()
        channel.settimeout(20.0)
        channel.invoke_subsystem("sftp")
    except Exception as err:
        sftp.close()
        client.close()
        raise Skip("the target would not open a second sftp channel: %s" % err)

    return client, sftp, channel


def sftp_packet(fxp_type, request_id, body=b""):
    payload = bytes(bytearray([fxp_type])) + struct.pack(">I", request_id) + body
    return struct.pack(">I", len(payload)) + payload


def still_answers(t, channel):
    """Whether the channel still serves a request after being sent rubbish."""
    channel.sendall(sftp_packet(SSH_FXP_REALPATH, 99, ssh_string(b".")))

    seen = b""
    try:
        while len(seen) < 4:
            block = channel.recv(4096)
            if not block:
                return False
            seen += block
    except Exception:
        return False

    return len(seen) >= 4


def ssh_string(payload):
    return struct.pack(">I", len(payload)) + payload


@test("a truncated sftp request does not end the session")
def sftp_short_request_is_rejected(t):
    """
    The request header is a type byte and a request id. A packet whose declared
    length cannot hold them used to be read past its end, because only the
    length itself was checked against the buffer. Its own frame is intact, so
    the server passes over it and keeps serving rather than dropping the client.
    """
    client, sftp, channel = sftp_channel(t)
    try:
        channel.sendall(struct.pack(">I", 5) + bytes(bytearray([1])) + struct.pack(">I", 3))
        channel.recv(4096)

        for declared in (0, 1, 4):
            channel.sendall(struct.pack(">I", declared) + bytes(bytearray([16] * declared)))

        if not still_answers(t, channel):
            raise AssertionError("the sftp channel stopped answering after a short request")
    finally:
        channel.close()
        sftp.close()
        client.close()


@test("an sftp path longer than the packet is refused")
def sftp_overlong_path_is_refused(t):
    """
    Every string field in a request carries its own length. A length larger
    than what arrived, including one near 2^32, must be refused rather than
    read past the end of the packet.
    """
    client, sftp, channel = sftp_channel(t)
    try:
        channel.sendall(struct.pack(">I", 5) + bytes(bytearray([1])) + struct.pack(">I", 3))
        channel.recv(4096)

        for fxp_type in (SSH_FXP_REALPATH, SSH_FXP_STAT, SSH_FXP_OPEN, SSH_FXP_OPENDIR):
            for claimed in (0xFFFFFFFF, 0x7FFFFFFF, 4096):
                body = struct.pack(">I", claimed) + b"/etc"
                channel.sendall(sftp_packet(fxp_type, 7, body))

        if not still_answers(t, channel):
            raise AssertionError("the sftp channel stopped answering after an overlong length")
    finally:
        channel.close()
        sftp.close()
        client.close()


@test("the sftp session survives a stream of malformed requests", slow=True)
def sftp_survives_garbage(t):
    """
    The board must not be left unusable by a peer that never sends a valid
    request. Sizes here straddle the header length and the reassembly cut.
    """
    client, sftp, channel = sftp_channel(t)
    try:
        channel.sendall(struct.pack(">I", 5) + bytes(bytearray([1])) + struct.pack(">I", 3))
        channel.recv(4096)

        for size in (1, 2, 3, 5, 8, 16, 31, 33):
            channel.sendall(bytes(bytearray([0xA5] * size)))

        # a session the board gave up on is gone, which is a pass here only if
        # the board itself is still serving new ones
        channel.close()
        sftp.close()
        client.close()
        client, sftp = sftp_open(t)

        listed = sftp.listdir("/")
        if not isinstance(listed, list):
            raise AssertionError("the target would not list after malformed sftp traffic")
    finally:
        try:
            sftp.close()
            client.close()
        except Exception:
            pass


@test("an sftp user writes only where their account may, whoever typed last",
      needs=("useradd", "userdel", "cat", "rm", "echo"))
def sftp_runs_as_its_own_user(t):
    """
    An sftp request is served between lines typed on other sessions. It must
    act as the account that logged in over ssh, not as whoever used a shell
    last, which on a board is usually root on the console.
    """
    account = "sftpusr"
    t.run("userdel u=%s" % account)
    out = t.run("useradd u=%s p=%s" % (account, "sftpusrpw1"))
    if "added" not in out:
        raise Skip("this target would not make a scratch account: %s" % out)
    t.run("rm /etc/sftp_intruder")

    client, sftp = sftp_open(t, username=account, password="sftpusrpw1")
    try:
        t.run("echo root typed > /tmp/sftp_root_typed")
        refused = False
        try:
            with sftp.open("/etc/sftp_intruder", "wb") as remote:
                remote.write(b"written by a user\n")
        except Exception:
            refused = True

        t.run("echo root typed > /tmp/sftp_root_typed")
        with sftp.open("/home/%s/mine.txt" % account, "wb") as remote:
            remote.write(b"in my own home\n")

        expect_not_in("written by a user", t.run("cat /etc/sftp_intruder"),
                      "/etc after a user wrote to it over sftp")
        expect_in("in my own home", t.run("cat /home/%s/mine.txt" % account),
                  "the user's home after an sftp write")
        if not refused:
            raise AssertionError("the sftp server accepted a write into /etc from %s" % account)
    finally:
        sftp.close()
        client.close()
        t.run("rm /etc/sftp_intruder")
        t.run("rm /tmp/sftp_root_typed")
        t.run("userdel u=%s" % account)


@test("an sftp read the heap cannot answer is refused with the path and the reason in the syslog",
      needs=("cat", "rm"))
def sftp_refused_read_is_logged(t):
    """
    A read the server cannot answer reaches the client as a bare failure, so the
    syslog is the only place that says which file, where in it and why. Once the
    heap is back the same handle reads the file whole.
    """
    import time

    if getattr(t.shell, "set_heap", None) is None:
        raise Skip("only the host process can have its heap squeezed on cue")
    path = "/sftp_read_refused.bin"
    body = bytes(range(256)) * 32
    text = "SSH: sftp read of %s at " % path
    t.run("rm %s" % path)
    client, sftp = sftp_open(t)
    try:
        with sftp.open(path, "wb") as remote:
            remote.write(body)
        before = t.run("cat /var/log/syslog.error").count(text)
        refused = 0
        with sftp.open(path, "rb") as remote:
            for block in (1200, 900, 600, 400):
                t.shell.set_heap(block=block)
                time.sleep(0.3)
                try:
                    remote.seek(0)
                    remote.read(2048)
                except IOError:
                    refused += 1
                except Exception as err:
                    raise AssertionError("an sftp read squeezed to %d B ended the session: %r" % (block, err))
                finally:
                    t.shell.set_heap()
                    time.sleep(0.3)
            remote.seek(0)
            back = remote.read(len(body))
        if 0 == refused:
            raise AssertionError("no squeeze down to 400 B refused an sftp read, so nothing was proved")
        logged = t.run("cat /var/log/syslog.error").count(text) - before
        if logged < refused:
            raise AssertionError("%d sftp read(s) were refused but the syslog names %d" % (refused, logged))
        if back != body:
            raise AssertionError("after the heap came back the file read %d bytes, not the %d written whole"
                                 % (len(back), len(body)))
    finally:
        sftp.close()
        client.close()
        t.run("rm %s" % path)


SSH_FXP_READ = 5
SSH_FXP_MKDIR = 14
SSH_FXP_STATUS = 101
SSH_FXF_READ = 0x01
SSH_FXF_WRITE = 0x02
SSH_FXF_CREAT = 0x08
SSH_FXF_TRUNC = 0x10
SSH_FXP_CLOSE = 4
SSH_FXP_WRITE = 6
SSH_FXP_HANDLE = 102

# the status codes of sftp version 3, the version the server agrees to: a reply
# carrying any other code is one a version 3 client has no name for
SFTP_V3_CODES = range(0, 9)
SSH_FX_NO_SUCH_FILE = 2
SSH_FX_FAILURE = 4
SSH_FX_BAD_MESSAGE = 5
SSH_FX_OP_UNSUPPORTED = 8


def raw_status(channel, fxp_type, request_id, body=b""):
    """Sends one request on a raw channel and reads its reply as (code, message); None when it is not a status."""
    channel.sendall(sftp_packet(fxp_type, request_id, body))
    seen = b""
    while len(seen) < 4 or len(seen) < 4 + struct.unpack(">I", seen[:4])[0]:
        block = channel.recv(4096)
        if not block:
            raise AssertionError("the sftp channel closed instead of answering request type %d" % fxp_type)
        seen += block
    if SSH_FXP_STATUS != seen[4] or struct.unpack(">I", seen[5:9])[0] != request_id:
        return None
    code = struct.unpack(">I", seen[9:13])[0]
    size = struct.unpack(">I", seen[13:17])[0]
    return code, seen[17:17 + size].decode(errors="replace")


def refusals(channel, kept):
    """
    Five requests the server refuses, each for its own reason, as (name, the
    words the syslog line carries, code, message): a missing file opened, a
    directory made where one exists, a read through a handle never opened, a
    request type the protocol does not have, and a request cut short.
    """
    channel.sendall(struct.pack(">I", 5) + bytes(bytearray([1])) + struct.pack(">I", 3))
    channel.recv(4096)
    no_attrs = struct.pack(">I", 0)
    asked = [
        ("open of a missing file", None, SSH_FXP_OPEN,
         ssh_string(b"/sftp_refusal_missing.bin") + struct.pack(">I", SSH_FXF_READ) + no_attrs),
        ("mkdir where a directory exists", "sftp mkdir", SSH_FXP_MKDIR, ssh_string(kept.encode()) + no_attrs),
        ("read through a handle never opened", "sftp read", SSH_FXP_READ,
         ssh_string(b"zz9") + struct.pack(">QI", 0, 64)),
        ("request type 150", "sftp request 150", 150, b""),
        ("realpath with its path cut off", "sftp realpath", SSH_FXP_REALPATH, b"\x00"),
    ]
    answers = []
    for number, (name, logged, fxp_type, body) in enumerate(asked, start=40):
        answer = raw_status(channel, fxp_type, number, body)
        if answer is None:
            raise AssertionError("the %s was answered with something other than a status" % name)
        answers.append((name, logged, answer[0], answer[1]))
    return answers


@test("every sftp refusal is a version 3 status that says why in words", needs=("mkdir", "rm"))
def sftp_refusals_say_why(t):
    """
    The server agrees to sftp version 3, so the codes 0 to 8 are all a client
    can name; a refusal outside them, or one with no message, reaches the user
    as a bare error with nothing to go on.
    """
    kept = "/sftp_refusal_dir"
    t.run("rm -r %s" % kept)
    t.run("mkdir %s" % kept)
    client, sftp, channel = sftp_channel(t)
    try:
        answers = refusals(channel, kept)
    finally:
        channel.close()
        sftp.close()
        client.close()
        t.run("rm -r %s" % kept)

    wrong = []
    for name, _, code, message in answers:
        if code not in SFTP_V3_CODES:
            wrong.append("the %s came back as code %d, which sftp version 3 does not have" % (name, code))
        if not message.strip():
            wrong.append("the %s came back as code %d with no message" % (name, code))
    expected = {"open of a missing file": SSH_FX_NO_SUCH_FILE, "request type 150": SSH_FX_OP_UNSUPPORTED,
                "realpath with its path cut off": SSH_FX_BAD_MESSAGE}
    for name, _, code, _ in answers:
        if name in expected and code != expected[name]:
            wrong.append("the %s came back as code %d, expected %d" % (name, code, expected[name]))
    if wrong:
        raise AssertionError("; ".join(wrong))


@test("each sftp refusal leaves a line in the syslog naming the request and the reason",
      needs=("cat", "mkdir", "rm"))
def sftp_refusals_are_logged(t):
    """
    The client is told the reason; the syslog is what the owner of the device
    reads afterwards. A missing file is the ordinary answer to a client asking
    whether a name is free, so it is not logged; every other refusal is.
    """
    kept = "/sftp_refusal_dir"
    t.run("rm -r %s" % kept)
    t.run("mkdir %s" % kept)
    before = t.run("cat /var/log/syslog.error")
    client, sftp, channel = sftp_channel(t)
    try:
        answers = refusals(channel, kept)
    finally:
        channel.close()
        sftp.close()
        client.close()
        t.run("rm -r %s" % kept)
    after = t.run("cat /var/log/syslog.error")

    missing = []
    for name, logged, _, message in answers:
        if logged is None:
            continue
        found = [line for line in after.splitlines() if logged in line and message.strip() in line]
        if len(found) <= sum(1 for line in before.splitlines() if logged in line and message.strip() in line):
            missing.append("%s (looked for '%s' and '%s')" % (name, logged, message.strip()))
    if missing:
        raise AssertionError("refused with no syslog line: %s" % "; ".join(missing))


def raw_reply(channel):
    """Reads one sftp reply off a raw channel as (type, request id, the rest)."""
    seen = b""
    while len(seen) < 4 or len(seen) < 4 + struct.unpack(">I", seen[:4])[0]:
        block = channel.recv(65536)
        if not block:
            raise AssertionError("the sftp channel closed while a reply was awaited")
        seen += block
    size = struct.unpack(">I", seen[:4])[0]
    if len(seen) != 4 + size:
        raise AssertionError("two replies arrived at once where one was awaited")
    return seen[4], struct.unpack(">I", seen[5:9])[0], seen[9:4 + size]


def status_of(rest):
    """(code, message) out of the rest of an SSH_FXP_STATUS reply."""
    code = struct.unpack(">I", rest[:4])[0]
    size = struct.unpack(">I", rest[4:8])[0]
    return code, rest[8:8 + size].decode(errors="replace")


@test("an upload the disk cannot hold is refused at the write that does not fit and at the close, with the reason",
      needs=("df", "rm"))
def sftp_upload_past_the_free_space_is_refused(t):
    """
    Writes go one at a time on a raw channel, each answer read, as a careful
    client does. The write the disk cannot take is refused saying the disk is
    full. The close is refused as well: a client that pipelines its writes
    commonly looks only at the answer to the close, and the file it leaves is
    not the file that was sent.
    """
    free = None
    for line in t.run("df").splitlines():
        parts = line.split()
        if len(parts) >= 5 and parts[0] == "/" and parts[4].isdigit():
            free = int(parts[4])
    if free is None:
        raise Skip("df does not report the root filesystem's free space")
    if free > 1280 * 1024:
        raise Skip("the root filesystem has %d bytes free; filling it takes too long here" % free)
    path = "/sftp_past_free.bin"
    chunk = patterned(4000)
    t.run("rm %s" % path)
    client, sftp, channel = sftp_channel(t)
    refused = None
    try:
        channel.sendall(struct.pack(">I", 5) + bytes(bytearray([1])) + struct.pack(">I", 3))
        raw_reply(channel)
        channel.sendall(sftp_packet(SSH_FXP_OPEN, 60, ssh_string(path.encode()) +
                                    struct.pack(">II", SSH_FXF_WRITE | SSH_FXF_CREAT | SSH_FXF_TRUNC, 0)))
        kind, _, rest = raw_reply(channel)
        if SSH_FXP_HANDLE != kind:
            raise AssertionError("opening %s to write was answered with type %d" % (path, kind))
        handle = rest[4:4 + struct.unpack(">I", rest[:4])[0]]
        offset = 0
        number = 61
        while offset < free + 65536:
            channel.sendall(sftp_packet(SSH_FXP_WRITE, number, ssh_string(handle) + struct.pack(">Q", offset) +
                                        ssh_string(chunk)))
            kind, _, rest = raw_reply(channel)
            code, message = status_of(rest)
            if 0 != code:
                refused = (offset, code, message)
                break
            offset += len(chunk)
            number += 1
        channel.sendall(sftp_packet(SSH_FXP_CLOSE, number + 1, ssh_string(handle)))
        _, _, rest = raw_reply(channel)
        closed = status_of(rest)
    finally:
        channel.close()
        sftp.close()
        client.close()
        t.run("rm %s" % path)

    if refused is None:
        raise AssertionError("%d bytes went onto %d bytes free and every write was answered as stored"
                             % (offset, free))
    if "space" not in refused[2].lower():
        raise AssertionError("the write at %d that did not fit was refused as code %d '%s', not as a full disk"
                             % refused)
    if 0 == closed[0]:
        raise AssertionError("the close after a refused write was answered as stored")
    if not closed[1].strip():
        raise AssertionError("the close was refused as code %d with no message" % closed[0])
