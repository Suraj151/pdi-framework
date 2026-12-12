#!/usr/bin/env python3
"""
run_board.py - the on-board test sketches: build each one for a board, upload it, read its
verdict from the serial port, then put the stock PdiStack firmware back.

    python3 tests/board/run_board.py --board esp8266=/dev/serial/by-path/...@10.0.0.5 \\
                                     --board esp32=/dev/serial/by-path/...@10.0.0.6
    python3 tests/board/run_board.py --only threadsafe --board esp32=/dev/ttyUSB1

Sketches: threadsafe (preemptive tasks and the loop on one resource at once, then ended
while they run), posixself, posixthread, posixnet (the PC plays the peer; needs @ip), tls (the
PC plays every TLS peer; PDI_WIFI_SSID and PDI_WIFI_PASS in the environment give the station).
A board is given as kind=serial-port[@ip]. Boards run side by side, one job per board;
builds take turns because the device setup step rewrites shared headers.
Opening the serial port resets the board, which starts the sketch's run.
PDI_SKETCHBOOK builds against another checkout's sketchbook (a worktree) instead of ~/Arduino.
"""
import argparse
import random
import os
import re
import socket
import ssl
import subprocess
import sys
import threading
import time

BOARD = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(BOARD))
FQBN = {
    "esp8266": "esp8266com:esp8266:nodemcuv2:led=2,baud=115200,xtal=160,eesz=4M2M,dbg=Disabled,lvl=None____,"
               "ip=lm2f,vt=flash,exception=disabled,stacksmash=disabled,wipe=none,ssl=all,mmu=3232,non32xfer=fast",
    "esp32": "espressif:esp32:esp32:UploadSpeed=921600,CPUFreq=240,FlashFreq=80,FlashMode=qio,FlashSize=4M,"
             "PartitionScheme=no_ota,DebugLevel=none,PSRAM=disabled,LoopCore=1,EventsCore=1,EraseFlash=none,"
             "JTAGAdapter=default,ZigbeeMode=default",
}
CONTEXTUAL = {"esp8266": "-DENABLE_CONTEXTUAL_EXECUTION", "esp32": ""}
SKETCHES = ("threadsafe", "posixself", "posixthread", "posixnet", "tls")
CRASH = ("Exception", "rst cause", "Guru", "abort", "panic", "Soft WDT", "stack smashing", "Backtrace")
BUILD_TURN = threading.Lock()


def sketch_plan(name, kind):
    """The sketch file, its line marker, extra build flags and how long its run may take."""
    if "threadsafe" == name:
        return "threadsafe/threadsafe.ino", "TSF", CONTEXTUAL[kind], 1500
    if "posixself" == name:
        return "posixselftest/posixselftest.ino", "PXT", "-DENABLE_POSIX_API", 180
    if "posixthread" == name:
        return "posixthreadtest/posixthreadtest.ino", "PXH", "-DENABLE_POSIX_API " + CONTEXTUAL[kind], 300
    if "tls" == name:
        return "tlstest/tlstest.ino", "TLT", "-DENABLE_TLS_SERVICE " + CONTEXTUAL[kind], 900
    return "posixnettest/posixnettest.ino", "PXN", "-DENABLE_POSIX_API", 240


def build_and_upload(kind, port, sketch, flags, build_dir, log):
    """Selects the device, then builds and uploads one sketch; returns the uploader's exit code."""
    with BUILD_TURN:
        setup = subprocess.run([sys.executable, "DeviceSetup.py", "-d", kind], cwd=os.path.join(REPO, "scripts"),
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if 0 != setup.returncode:
            log.write(setup.stdout)
            return setup.returncode
        cmd = ["arduino", "--upload", "--port", port, "--board", FQBN[kind], "--pref", "build.path=" + build_dir]
        if os.environ.get("PDI_SKETCHBOOK"):
            cmd += ["--pref", "sketchbook.path=" + os.environ["PDI_SKETCHBOOK"]]
        if flags.strip():
            cmd += ["--pref", "compiler.cpp.extra_flags=" + flags.strip()]
        cmd.append(sketch)
        done = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        log.write(done.stdout)
        return done.returncode


def net_peer(board_ip, line, note):
    """Answers the board's network steps from the PC as the net sketch asks for them."""
    if "PXN LISTEN 7777" == line:
        time.sleep(1)
        try:
            c = socket.create_connection((board_ip, 7777), 10)
            c.settimeout(10)
            c.sendall(b"hello")
            got = c.recv(16)
            note("PC  echo %r %s" % (got, "OK" if got == b"hello" else "BAD"))
            c.close()
        except Exception as err:
            note("PC  echo %s" % err)
    elif "PXN UDP 7779" == line:
        time.sleep(1)
        u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        u.settimeout(3)
        got = None
        for _ in range(5):
            u.sendto(b"udp-ping", (board_ip, 7779))
            try:
                got, _ = u.recvfrom(64)
                break
            except socket.timeout:
                continue
        note("PC  udp %r %s" % (got, "OK" if got == b"udp-pong" else "BAD"))
        u.close()


def net_server(note):
    """The PC end the net sketch connects out to."""
    s = socket.socket()
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(("0.0.0.0", 7778))
    s.listen(1)
    s.settimeout(200)
    try:
        c, _ = s.accept()
        c.settimeout(10)
        data = b""
        while b"from-board" not in data:
            chunk = c.recv(64)
            if not chunk:
                break
            data += chunk
        note("PC  server got %r" % data)
        c.sendall(b"ack")
        time.sleep(1)
        c.close()
    except Exception as err:
        note("PC  server %s" % err)
    s.close()


def make_certs(folder):
    """A test authority, the PC peer's certificate for pdi-tlt-peer and the board's server certificate."""
    if os.path.exists(os.path.join(folder, "server.key")):
        return
    os.makedirs(folder, exist_ok=True)

    def run(*args):
        subprocess.run(["openssl"] + list(args), cwd=folder, check=True, stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL)

    run("ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", "ca.key")
    run("req", "-x509", "-new", "-key", "ca.key", "-days", "30", "-subj", "/CN=pdi-tlt-ca", "-out", "ca.crt")
    for who, name in (("peer", "pdi-tlt-peer"), ("server", "pdi-tlt-board")):
        run("ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", who + ".ec")
        run("pkcs8", "-topk8", "-nocrypt", "-in", who + ".ec", "-out", who + ".key")
        run("req", "-new", "-key", who + ".key", "-subj", "/CN=" + name, "-out", who + ".csr")
        with open(os.path.join(folder, who + ".ext"), "w") as f:
            f.write("subjectAltName=DNS:%s\nbasicConstraints=CA:FALSE\n" % name)
        run("x509", "-req", "-in", who + ".csr", "-CA", "ca.crt", "-CAkey", "ca.key", "-CAcreateserial",
            "-days", "30", "-extfile", who + ".ext", "-out", who + ".crt")
    with open(os.path.join(folder, "index.txt"), "w"):
        pass
    with open(os.path.join(folder, "ca.cnf"), "w") as f:
        f.write("[ca]\ndefault_ca=tlt\n[tlt]\ndir=.\ndatabase=index.txt\nnew_certs_dir=.\nserial=ca.srl\n"
                "default_md=sha256\npolicy=any\ncopy_extensions=copy\nunique_subject=no\n[any]\ncommonName=supplied\n")
    start = time.strftime("%y%m%d%H%M%SZ", time.gmtime(time.time() + 365 * 86400))
    end = time.strftime("%y%m%d%H%M%SZ", time.gmtime(time.time() + 400 * 86400))
    run("ca", "-batch", "-config", "ca.cnf", "-cert", "ca.crt", "-keyfile", "ca.key", "-in", "peer.csr",
        "-extfile", "peer.ext", "-startdate", start, "-enddate", end, "-notext", "-out", "future.crt")


class TlsServers:
    """The PC's TLS echo, silent and goodbye servers, made once and shared by every board's run."""
    made = None
    turn = threading.Lock()

    @classmethod
    def start(cls, folder):
        with cls.turn:
            if cls.made is None:
                cls.made = cls(folder)

    def __init__(self, folder):
        self.ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        self.ctx.load_cert_chain(os.path.join(folder, "peer.crt"), os.path.join(folder, "peer.key"))
        self.future = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        self.future.load_cert_chain(os.path.join(folder, "future.crt"), os.path.join(folder, "peer.key"))
        for port, handler in ((7781, self.echo), (7782, self.silent), (7783, self.bye), (7784, self.early)):
            s = socket.socket()
            s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            s.bind(("0.0.0.0", port))
            s.listen(4)
            threading.Thread(target=self.serve, args=(s, handler), daemon=True).start()

    def serve(self, s, handler):
        while True:
            try:
                c, _ = s.accept()
            except OSError:
                return
            threading.Thread(target=handler, args=(c,), daemon=True).start()

    def wrap(self, c):
        c.settimeout(20)
        try:
            return self.ctx.wrap_socket(c, server_side=True)
        except (ssl.SSLError, OSError):
            c.close()
            return None

    def echo(self, c):
        t = self.wrap(c)
        try:
            while t:
                data = t.recv(4096)
                if not data:
                    break
                t.sendall(data)
        except (ssl.SSLError, OSError):
            pass
        if t:
            t.close()

    def early(self, c):
        c.settimeout(20)
        try:
            self.future.wrap_socket(c, server_side=True).close()
        except (ssl.SSLError, OSError):
            c.close()

    def silent(self, c):
        time.sleep(15)
        c.close()

    def bye(self, c):
        t = self.wrap(c)
        if t:
            try:
                t.sendall(b"bye")
                t.unwrap().close()
            except (ssl.SSLError, OSError):
                t.close()


class TlsPeers:
    """One board's PC side of the tls sketch: what it asks for over serial and the clients of its server."""

    def __init__(self, folder, note):
        self.folder, self.note, self.board_ip, self.station_sent = folder, note, None, False
        TlsServers.start(folder)
        self.client_ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
        self.client_ctx.check_hostname = False
        self.client_ctx.load_verify_locations(os.path.join(folder, "ca.crt"))

    def answer(self, port, line):
        """Writes what the board asks for over serial: the station, then each test file."""
        if line.endswith("TLT WIFI?") and not self.station_sent:
            self.station_sent = True
            port.write(("%s\n%s\n" % (os.environ.get("PDI_WIFI_SSID", ""), os.environ.get("PDI_WIFI_PASS", ""))).encode())
        elif line.startswith("TLT FILE? "):
            name = {"ca.crt": "ca.crt", "server.crt": "server.crt", "server.key": "server.key"}
            with open(os.path.join(self.folder, name[os.path.basename(line.split(" ", 2)[2])])) as f:
                for text in f.read().splitlines():
                    port.write((text + "\n").encode())
                    self.wait_ok(port)
            port.write(b".\n")
        elif "TLT TIME?" == line:
            port.write(("%d\n" % int(time.time())).encode())
        elif line.startswith("TLT IP "):
            self.board_ip = line.split(" ")[2]
        elif line.startswith("TLT SERVE "):
            threading.Thread(target=self.client, args=(line.split(" ")[2],), daemon=True).start()

    def wait_ok(self, port):
        """Waits for the board to say it stored the line just sent, so no line is sent into a full buffer."""
        at = time.time()
        while time.time() - at < 10:
            if port.readline().decode(errors="replace").strip().endswith("TLT OK"):
                return
        self.note("PC  file line not acknowledged")

    def client(self, step):
        """Connects to the board's TLS server as the step names."""
        time.sleep(1)
        try:
            raw = socket.create_connection((self.board_ip, 8443), 20)
            raw.settimeout(20)
            if "garbage" == step:
                raw.sendall(bytes(random.getrandbits(8) for _ in range(300)))
                at = time.time()
                try:
                    while time.time() - at < 15 and raw.recv(256):
                        pass
                except ConnectionResetError:
                    pass
                self.note("PC  serve garbage closed OK")
                raw.close()
                return
            size = 4000 if "echo" == step else 64
            out = bytes((i * 7 + size) & 0xFF for i in range(size))
            t = self.client_ctx.wrap_socket(raw)
            for at in range(0, size, 1000):
                t.sendall(out[at:at + 1000])
            got = b""
            while len(got) < size:
                chunk = t.recv(4096)
                if not chunk:
                    break
                got += chunk
            t.close()
            self.note("PC  serve %s %d %s" % (step, len(got), "OK" if got == out else "BAD"))
        except Exception as err:
            self.note("PC  serve %s %s" % (step, err))


def read_run(port, marker, limit, raw, board_ip=None, out=None):
    """Reads the board until its END line; returns that line and any crash lines seen."""
    import serial
    crashes, end_line = [], None
    lock = threading.Lock()

    def note(text):
        with lock:
            raw.write(text + "\n")
            raw.flush()

    if "PXN" == marker:
        threading.Thread(target=net_server, args=(note,), daemon=True).start()
    peers = TlsPeers(os.path.join(out, "tlt-certs"), note) if "TLT" == marker else None
    p = serial.Serial(port, 115200, timeout=1)
    deadline = time.time() + limit
    try:
        while time.time() < deadline:
            line = p.readline().decode(errors="replace").strip()
            if not line:
                continue
            note(line)
            if any(k in line for k in CRASH):
                crashes.append(line)
            if "PXN" == marker and board_ip:
                net_peer(board_ip, line, note)
            if peers:
                peers.answer(p, line)
            if line.startswith(marker + " END"):
                end_line = line
                break
    finally:
        p.close()
    return end_line, crashes


def verdict(end_line, crashes, raw_text):
    """A run passes when it reached its END line with no failure, no crash and nothing the PC saw go wrong."""
    if crashes:
        return False, "crashed: " + crashes[0]
    if end_line is None:
        return False, "no END line"
    m = re.search(r"fail=(\d+)", end_line)
    if m is None or 0 != int(m.group(1)) or "start-failed" in end_line:
        return False, end_line
    for line in raw_text.splitlines():
        if line.startswith(("PC  echo", "PC  udp", "PC  serve", "PC  file")) and not line.endswith("OK"):
            return False, end_line + " (" + line + ")"
    return True, end_line


def run_board(kind, port, board_ip, names, out, results):
    """Every chosen sketch on one board in turn, then the stock firmware back."""
    for name in names:
        rel, marker, flags, limit = sketch_plan(name, kind)
        if "posixnet" == name and not board_ip:
            results.append((kind, name, None, "skipped: no @ip for the board"))
            continue
        if "posixnet" == name:
            pc = subprocess.run(["ip", "route", "get", board_ip], stdout=subprocess.PIPE, text=True).stdout
            m = re.search(r"src ([0-9.]+)", pc)
            flags += ' -DPXN_PC_IP="%s"' % (m.group(1) if m else "0.0.0.0")
        if "tls" == name:
            if not board_ip or not os.environ.get("PDI_WIFI_SSID"):
                results.append((kind, name, None, "skipped: needs @ip and PDI_WIFI_SSID"))
                continue
            pc = subprocess.run(["ip", "route", "get", board_ip], stdout=subprocess.PIPE, text=True).stdout
            m = re.search(r"src ([0-9.]+)", pc)
            flags += ' -DTLT_PC_IP="%s"' % (m.group(1) if m else "0.0.0.0")
            with TlsServers.turn:
                make_certs(os.path.join(out, "tlt-certs"))
        stamp = time.strftime("%m%d-%H%M%S")
        build_dir = os.path.join(out, "build-%s-%s" % (name, kind))
        with open(os.path.join(out, "%s-%s-%s.build.log" % (name, kind, stamp)), "w") as log:
            rc = build_and_upload(kind, port, os.path.join(BOARD, rel), flags, build_dir, log)
        if 0 != rc:
            results.append((kind, name, False, "build or upload failed, rc %d" % rc))
            continue
        raw_path = os.path.join(out, "%s-%s-%s.raw.log" % (name, kind, stamp))
        with open(raw_path, "w") as raw:
            end_line, crashes = read_run(port, marker, limit, raw, board_ip, out)
        with open(raw_path) as f:
            ok, why = verdict(end_line, crashes, f.read())
        results.append((kind, name, ok, why))
    with open(os.path.join(out, "stock-%s.build.log" % kind), "w") as log:
        rc = build_and_upload(kind, port, os.path.join(REPO, "examples", "PdiStack", "PdiStack.ino"), "",
                              os.path.join(out, "build-stock-%s" % kind), log)
    results.append((kind, "stock firmware back", 0 == rc, "rc %d" % rc))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--board", action="append", required=True, help="kind=serial-port[@ip], repeatable")
    parser.add_argument("--only", help="comma-separated sketches: " + ",".join(SKETCHES))
    parser.add_argument("--out", help="folder for the logs")
    args = parser.parse_args()

    names = [n for n in SKETCHES if not args.only or n in args.only.split(",")]
    out = args.out or os.path.join(REPO, "tests", ".board", time.strftime("%Y%m%d-%H%M%S"))
    os.makedirs(out, exist_ok=True)
    boards = []
    for spec in args.board:
        kind, _, rest = spec.partition("=")
        port, _, ip = rest.partition("@")
        if kind not in FQBN or not port:
            parser.error("board must be esp8266=port[@ip] or esp32=port[@ip]: " + spec)
        boards.append((kind, port, ip or None))

    results = []
    threads = [threading.Thread(target=run_board, args=(k, p, ip, names, out, results)) for k, p, ip in boards]
    for t in threads:
        t.start()
    for t in threads:
        t.join()

    bad = 0
    for kind, name, ok, why in results:
        state = "skip" if ok is None else ("ok  " if ok else "FAIL")
        bad |= (ok is False)
        print("[board %s] %s %s: %s" % (kind, state, name, why))
    print("== board sketches %s, logs in %s" % ("FAILED" if bad else "all green", out))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
