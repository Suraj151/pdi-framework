#!/usr/bin/env python3

"""
The network stack against a link and a peer that behave badly.

lwIP's harder paths — a sender that dribbles one small segment at a time, a peer
that resets in the middle of a body, a reader that stops reading so the window
closes, a connection that stalls — are reached only by accident in the other
suites. Here an impairing proxy sits between the framework and a server of our
own and makes those paths happen on purpose. The server side is reached the same
way, by impairing the bytes the framework's own server sends back.

The rule throughout: the operation completes or fails with an error, the shell
answers afterwards, and nothing is left hung. These drive the framework's HTTP
client (wget), because it is the client with a server double to misbehave as.
"""

import socket

from .registry import test, Skip, expect_in
from ..driver.http_origin import Origin
from ..driver.impair import ImpairProxy, Direction
from ..driver.mdns import local_address_towards

_ORIGIN = {}


def origin(t):
    """One shared origin, reachable from the target, for this run."""
    if "origin" not in _ORIGIN:
        try:
            address = local_address_towards(t.address())
            serv = Origin("0.0.0.0", 0).start()
        except Exception as err:
            raise Skip("could not stand up an origin: %s" % err)
        _ORIGIN["origin"] = serv
        _ORIGIN["address"] = address
        t.at_exit(serv.stop)
    return _ORIGIN["origin"], _ORIGIN["address"]


def proxy_for(t, to_target=None, from_target=None):
    serv, address = origin(t)
    proxy = ImpairProxy("127.0.0.1", serv.port, to_target=to_target,
                        from_target=from_target, listen_host="0.0.0.0")
    return proxy, address


def wget_through(t, proxy, address, path, dest="/nr_dl.bin", timeout=120.0):
    url = "http://%s:%d%s" % (address, proxy.port, path)
    t.run("rm %s" % dest)
    out = t.run("wget %s %s" % (dest, url), timeout=timeout)
    return out


def alive(t):
    expect_in("alive", t.run("echo alive"), "the shell after the transfer")


@test("a download arrives whole when the link sends one byte at a time",
      needs=("wget", "rm", "cat"))
def tiny_segments(t):
    proxy, address = proxy_for(t, from_target=Direction(chunk=1))
    try:
        out = wget_through(t, proxy, address, "/sized.bin")
    finally:
        proxy.close()
    size = t.run("wc /nr_dl.bin")
    t.run("rm /nr_dl.bin")
    if "4000" not in out or "saved" not in out:
        raise AssertionError("a 4000 byte body over 1-byte segments did not finish:\n%s" % out)
    if "4000" not in size:
        raise AssertionError("the saved file is not 4000 bytes: %s" % size)
    alive(t)


@test("a download fails cleanly when the server resets mid-body",
      needs=("wget", "rm"))
def reset_mid_body(t):
    proxy, address = proxy_for(t, from_target=Direction(reset_after=1000))
    try:
        out = wget_through(t, proxy, address, "/sized.bin", timeout=60.0)
    finally:
        proxy.close()
    t.run("rm /nr_dl.bin")
    # it must come back to a prompt, not hang, whatever it says about the body
    alive(t)


@test("a download survives a server that stalls partway", needs=("wget", "rm"))
def stall_partway(t):
    proxy, address = proxy_for(t, from_target=Direction(stall=3.0, stall_after=1200))
    try:
        out = wget_through(t, proxy, address, "/sized.bin", timeout=90.0)
    finally:
        proxy.close()
    t.run("rm /nr_dl.bin")
    alive(t)


@test("a connect that never completes times out rather than hanging",
      needs=("wget", "rm"))
def dead_peer(t):
    # a listener that accepts and then says nothing: the connect succeeds but no
    # response ever comes, which is the timeout the client must enforce
    serv, address = origin(t)
    dead = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    dead.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    dead.bind(("0.0.0.0", 0))
    dead.listen(4)
    port = dead.getsockname()[1]
    try:
        url = "http://%s:%d/sized.bin" % (address, port)
        t.run("rm /nr_dl.bin")
        t.run("wget /nr_dl.bin %s" % url, timeout=90.0)
    finally:
        dead.close()
    t.run("rm /nr_dl.bin")
    alive(t)


@test("the server keeps serving a second client while one reads slowly",
      needs=("wget",))
def server_side_slow_reader(t):
    """
    A client that reads a page one small piece at a time, with a tiny receive
    buffer so its window keeps closing, holds the framework's own http server's
    send path open. A second client must still be answered.
    """
    host, port, secure = (None, None, False)
    from ..driver.portal import Portal
    found = Portal.reachable(t.address(), timeout=min(t.timeout, 15.0))
    if not found:
        raise Skip("the target serves no http portal")
    if found.secure:
        raise Skip("the slow-reader proxy is plain http only")

    proxy = ImpairProxy(found.host, found.port,
                        from_target=Direction(chunk=64, delay=0.05, rcvbuf=512),
                        listen_host="127.0.0.1")
    slow = None
    try:
        slow = socket.create_connection((proxy.host, proxy.port), timeout=t.timeout)
        slow.sendall(b"GET / HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n")
        slow.recv(64)  # take only a little, then leave the window shut

        fast = Portal(found.host, found.port, timeout=min(t.timeout, 15.0), secure=False)
        answer = fast.get("/", attempts=1)
        if answer.status >= 500 or not answer.raw:
            raise AssertionError("the second client got %d while one read slowly" % answer.status)
    finally:
        if slow is not None:
            try:
                slow.close()
            except OSError:
                pass
        proxy.close()
    alive(t)


@test("clients that connect to the portal at the same instant are all answered")
def portal_simultaneous_connects(t):
    """
    A browser opens several sockets at once. The one the portal serves and the
    one its listener lets wait are both answered; the waiting one is not reset
    because it arrived behind the other.
    """
    import ssl
    import threading
    from ..driver.portal import Portal

    found = Portal.reachable(t.address(), timeout=min(t.timeout, 15.0))
    if not found:
        raise Skip("the target serves no http portal")

    count = 2
    gate = threading.Barrier(count)
    answers = [None] * count

    def ask(i):
        sock = None
        try:
            gate.wait(10)
            sock = socket.create_connection((found.host, found.port), timeout=45)
            if found.secure:
                ctx = ssl.create_default_context()
                ctx.check_hostname = False
                ctx.verify_mode = ssl.CERT_NONE
                sock = ctx.wrap_socket(sock, server_hostname=found.host)
            sock.sendall(b"GET / HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n")
            seen = b""
            while b"\r\n" not in seen and len(seen) < 64:
                part = sock.recv(64)
                if not part:
                    break
                seen += part
            answers[i] = seen.split(b"\r\n")[0].decode("latin-1", "replace")
        except Exception as err:
            answers[i] = "%s: %r" % (type(err).__name__, err)
        finally:
            if sock is not None:
                try:
                    sock.close()
                except OSError:
                    pass

    threads = [threading.Thread(target=ask, args=(i,), daemon=True) for i in range(count)]
    for th in threads:
        th.start()
    for th in threads:
        th.join(120)
    unanswered = [a for a in answers if not (a or "").startswith("HTTP/1.")]
    if unanswered:
        raise AssertionError("%d of %d clients that connected at once got no answer: %s"
                             % (len(unanswered), count, "; ".join(str(a) for a in unanswered)))
    alive(t)


def portal_or_skip(t):
    """The portal the target serves, or a skip when it serves none."""
    from ..driver.portal import Portal
    found = Portal.reachable(t.address(), timeout=min(t.timeout, 15.0))
    if not found:
        raise Skip("the target serves no http portal")
    return found


def portal_socket(found, timeout=30.0, secure=True):
    """A connection to the portal, through TLS when the portal speaks it and secure is asked."""
    import ssl
    sock = socket.create_connection((found.host, found.port), timeout=timeout)
    if secure and found.secure:
        ctx = ssl.create_default_context()
        ctx.check_hostname = False
        ctx.verify_mode = ssl.CERT_NONE
        sock = ctx.wrap_socket(sock, server_hostname=found.host)
    return sock


def status_line(sock, limit=64):
    """The first line the portal answers with, empty when it closes first."""
    seen = b""
    while b"\r\n" not in seen and len(seen) < limit:
        part = sock.recv(limit)
        if not part:
            break
        seen += part
    return seen.split(b"\r\n")[0].decode("latin-1", "replace")


def trickle(sock, pieces=3, gap=0.8):
    """A request still arriving: its line, then a header every gap seconds, each inside the portal's header wait."""
    import time
    sock.sendall(b"GET /login HTTP/1.1\r\nHost: x\r\n")
    for i in range(pieces):
        time.sleep(gap)
        sock.sendall(b"X-Pad-%d: arriving\r\n" % i)


@test("a connection that sends nothing does not keep a waiting client from the portal")
def silent_connection_gives_up_its_turn(t):
    """
    A browser's spare socket, or one a client abandoned, never sends a byte.
    The portal serves one connection at a time, so the one behind it must not
    wait the grace a request that is still arriving is given.
    """
    import time
    found = portal_or_skip(t)

    def answered_in():
        began = time.time()
        sock = portal_socket(found)
        try:
            sock.sendall(b"GET /login HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n")
            line = status_line(sock)
        finally:
            sock.close()
        if not line.startswith("HTTP/1."):
            raise AssertionError("the client behind a silent connection got %r" % line)
        return time.time() - began

    alone = min(answered_in() for _ in range(2))
    for _ in range(3):
        time.sleep(1.0)
        silent = socket.create_connection((found.host, found.port), timeout=30)
        try:
            time.sleep(0.3)
            took = answered_in()
        finally:
            silent.close()
        if took - alone > 2.5:
            raise AssertionError("the client behind a silent connection was answered after %.1f s, %.1f s alone"
                                 % (took, alone))
    alive(t)


@test("a request still arriving keeps its turn while another client waits")
def arriving_request_keeps_its_turn(t):
    """
    A request whose first bytes are in keeps the portal for the grace its first
    request is given, even with another connection waiting behind it, and both
    are answered.
    """
    import time
    import threading
    found = portal_or_skip(t)
    first = portal_socket(found)
    behind = {"line": None}

    def wait_behind():
        try:
            sock = portal_socket(found, timeout=45)
            try:
                sock.sendall(b"GET /login HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n")
                behind["line"] = status_line(sock)
            finally:
                sock.close()
        except Exception as err:
            behind["line"] = "%s: %r" % (type(err).__name__, err)

    try:
        waiter = threading.Thread(target=wait_behind, daemon=True)
        waiter.start()
        trickle(first)
        first.sendall(b"Connection: close\r\n\r\n")
        line = status_line(first)
    finally:
        first.close()
    waiter.join(60)
    if not line.startswith("HTTP/1."):
        raise AssertionError("the request still arriving got %r once another waited" % line)
    if not (behind["line"] or "").startswith("HTTP/1."):
        raise AssertionError("the client that waited behind it got %r" % behind["line"])
    alive(t)


@test("a connection past the portal's waiting room waits for room and is then answered")
def past_the_waiting_room_waits(t):
    """
    The portal lets one connection wait while it serves one, so waiting
    connections never hold more memory than that. One more is not taken in and
    not reset: its connect waits, the way a full listen backlog leaves it, and it
    is answered once there is room.
    """
    import time
    if getattr(t.shell, "plug_devices", None) is not None:
        raise Skip("only a board's listener holds the waiting limit; the host's queues every connection")
    import threading
    found = portal_or_skip(t)
    served = portal_socket(found)
    arriving = threading.Thread(target=trickle, args=(served,), daemon=True)
    arriving.start()
    time.sleep(0.05)
    waiting = socket.create_connection((found.host, found.port), timeout=30)
    try:
        time.sleep(0.3)
        outcome = None
        extra = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        extra.settimeout(1.5)
        try:
            extra.connect((found.host, found.port))
            extra.settimeout(1.0)
            try:
                got = extra.recv(1)
                outcome = "taken in and closed" if not got else "taken in and answered"
            except socket.timeout:
                outcome = "taken in"
            except (ConnectionResetError, ConnectionAbortedError):
                outcome = "reset"
        except socket.timeout:
            outcome = "left to wait"
        except (ConnectionResetError, ConnectionRefusedError, ConnectionAbortedError):
            outcome = "reset"
        finally:
            extra.close()
        arriving.join(10)
        served.sendall(b"Connection: close\r\n\r\n")
        line = status_line(served)
    finally:
        served.close()
        waiting.close()
    if "left to wait" != outcome:
        raise AssertionError("a connection past the waiting room was %s" % outcome)
    if not line.startswith("HTTP/1."):
        raise AssertionError("the connection being served got %r" % line)
    time.sleep(1.0)
    sock = portal_socket(found)
    try:
        sock.sendall(b"GET /login HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n")
        line = status_line(sock)
    finally:
        sock.close()
    if not line.startswith("HTTP/1."):
        raise AssertionError("the portal once there was room again answered %r" % line)
    alive(t)


def answer_then_close(sock, wait=8.0):
    """The status line the portal answers with and whether it then closes, within wait seconds."""
    import time
    sock.settimeout(wait)
    line = status_line(sock)
    closed = False
    began = time.time()
    try:
        while time.time() - began < wait:
            if not sock.recv(1024):
                closed = True
                break
    except socket.timeout:
        pass
    except (ConnectionResetError, ConnectionAbortedError):
        closed = True
    return line, closed


@test("a request the portal refuses gets that one answer and no page after it")
def refused_request_answered_once(t):
    """
    A refused request is answered with its refusal alone; a page handler running
    after it would put a second response on the wire.
    """
    import time
    found = portal_or_skip(t)
    for start in (b"GET /ota-config HTTP/1.1\r\nHost: x\r\n",
                  b"POST /ota-config HTTP/1.1\r\nHost: x\r\nContent-Length: 10\r\n"):
        sock = portal_socket(found)
        seen = b""
        try:
            sock.settimeout(10.0)
            sock.sendall(start)
            began = time.time()
            while time.time() - began < 10.0:
                try:
                    part = sock.recv(4096)
                except socket.timeout:
                    break
                if not part:
                    break
                seen += part
        finally:
            sock.close()
        answers = seen.count(b"HTTP/1.")
        if 1 != answers:
            raise AssertionError("%r was answered %d times: %r" % (start.split(b"\r\n")[0], answers,
                                 [l for l in seen.split(b"\r\n") if l.startswith(b"HTTP/1.")]))


@test("a request whose headers never end is answered 408 and the connection closed")
def unended_headers_time_out(t):
    """
    A header block the client stops sending before its blank line is not a
    request; the portal answers 408 once the header wait is over and closes,
    and serves the next client as usual.
    """
    import time
    found = portal_or_skip(t)
    sock = portal_socket(found)
    try:
        began = time.time()
        sock.sendall(b"GET /login HTTP/1.1\r\nHost: x\r\n")
        line, closed = answer_then_close(sock)
        took = time.time() - began
    finally:
        sock.close()
    if not line.startswith("HTTP/1.1 408"):
        raise AssertionError("headers that never ended were answered %r" % line)
    if not closed:
        raise AssertionError("the connection stayed open after the 408")
    if took > 6.0:
        raise AssertionError("the 408 came %.1f s after the headers stopped" % took)
    sock = portal_socket(found)
    try:
        sock.sendall(b"GET /login HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n")
        line = status_line(sock)
    finally:
        sock.close()
    if not line.startswith("HTTP/1.1 200"):
        raise AssertionError("the next client after a 408 was answered %r" % line)
    alive(t)


@test("a request line that never ends is answered 408")
def unended_request_line_times_out(t):
    """A request line cut short before its end of line gets the same 408 and close."""
    found = portal_or_skip(t)
    sock = portal_socket(found)
    try:
        sock.sendall(b"GET /login HT")
        line, closed = answer_then_close(sock)
    finally:
        sock.close()
    if not line.startswith("HTTP/1.1 408"):
        raise AssertionError("a request line that never ended was answered %r" % line)
    if not closed:
        raise AssertionError("the connection stayed open after the 408")
    alive(t)


def read_answer(sock):
    """One whole answer off a kept connection: its head as text and whether it says it closes."""
    data = b""
    while b"\r\n\r\n" not in data:
        part = sock.recv(1024)
        if not part:
            raise EOFError("closed before an answer")
        data += part
    head, body = data.split(b"\r\n\r\n", 1)
    length = 0
    for line in head.split(b"\r\n"):
        if line.lower().startswith(b"content-length:"):
            length = int(line.split(b":", 1)[1])
    while len(body) < length:
        part = sock.recv(4096)
        if not part:
            raise EOFError("closed mid-answer")
        body += part
    return head.decode("latin-1", "replace"), b"connection: close" in head.lower()


@test("a keep-alive client that keeps asking does not keep a waiting client from the portal")
def busy_keep_alive_gives_way(t):
    """
    A client asking again the moment each answer arrives always has a request
    ready. With another connection waiting, the portal gives the busy one up,
    answering it with Connection: close or closing it between answers, so the
    waiting client is served within moments rather than when the busy one stops.
    """
    import time
    import threading
    found = portal_or_skip(t)
    told = {"close": False, "answers": 0, "ended": False}
    stop = threading.Event()

    def keep_asking():
        sock = portal_socket(found)
        try:
            while not stop.is_set():
                sock.sendall(b"GET /login HTTP/1.1\r\nHost: x\r\nConnection: keep-alive\r\n\r\n")
                head, closes = read_answer(sock)
                told["answers"] += 1
                if closes:
                    told["close"] = True
                    break
        except (EOFError, OSError):
            told["ended"] = not stop.is_set()
        finally:
            sock.close()

    busy = threading.Thread(target=keep_asking, daemon=True)
    busy.start()
    time.sleep(2.0)
    began = time.time()
    sock = portal_socket(found, timeout=30)
    try:
        sock.sendall(b"GET /login HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n")
        line = status_line(sock)
    finally:
        sock.close()
    took = time.time() - began
    stop.set()
    busy.join(30)
    if not line.startswith("HTTP/1.1 200"):
        raise AssertionError("the client waiting behind a busy one got %r" % line)
    if took > 6.0:
        raise AssertionError("the client waiting behind a busy one was answered after %.1f s" % took)
    if not told["close"] and not told["ended"]:
        raise AssertionError("the busy client's connection was neither told it closes nor closed (%d answers)"
                             % told["answers"])
    alive(t)
