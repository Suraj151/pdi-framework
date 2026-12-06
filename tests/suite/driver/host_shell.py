#!/usr/bin/env python3

"""
The pdi stack running as a host process, driven as a shell.

Each instance gets its own config store and filesystem image in a scratch
directory, so one test cannot see what another left behind and several can run
at once.
"""

import os
import select
import shutil
import signal
import socket
import subprocess
import tempfile

from .shell import Shell, ShellError

DEFAULT_USER = "pdiStack"
DEFAULT_PASSWORD = "pdiStack@123"

# a listener the host refuses at its real port moves here, see the mock
# TcpServerInterface
SHADOW_PORT_BASE = int(os.environ.get("PDI_PORT_BASE", "10000"))

# the memcheck tier sets this to a log path: the process then runs under valgrind
MEMCHECK_LOG = os.environ.get("PDI_MEMCHECK_LOG")

# what memcheck reports on: every memory error, and the leaks nothing points at;
# an allocator a test replaces to refuse a request is left to it
MEMCHECK_ARGS = [
    "valgrind", "--tool=memcheck", "--leak-check=full",
    "--show-leak-kinds=definite,indirect", "--errors-for-leak-kinds=definite,indirect",
    "--track-origins=yes", "--num-callers=30", "--vgdb=yes",
    "--soname-synonyms=somalloc=nouserintercepts",
]


class HostShell(Shell):

    def __init__(self, binary, workdir=None, seed=1, epoch=0, args=None, quiet_leaks=True):
        super().__init__()

        # the process runs in its own scratch directory, so the path to it has
        # to stop being relative before that happens
        binary = os.path.abspath(binary)
        if not os.path.exists(binary):
            raise ShellError("pdid not built at %s" % binary)

        self._binary = binary
        self._owns_workdir = workdir is None
        self._workdir = workdir or tempfile.mkdtemp(prefix="pdid-")

        argv = [
            binary,
            "--nvm", os.path.join(self._workdir, "nvm.bin"),
            "--fs-image", os.path.join(self._workdir, "fs.img"),
            "--seed", str(seed),
        ]
        if epoch:
            argv += ["--epoch", str(epoch)]
        if 10000 != SHADOW_PORT_BASE:
            argv += ["--port-base", str(SHADOW_PORT_BASE)]
        self._gpio_input = os.path.join(self._workdir, "gpio.in")
        argv += ["--gpio-input", self._gpio_input]
        self._bus_input = os.path.join(self._workdir, "bus.in")
        argv += ["--bus-input", self._bus_input]
        self._heap_input = os.path.join(self._workdir, "heap.in")
        argv += ["--heap-input", self._heap_input]
        if args:
            argv += list(args)
        if MEMCHECK_LOG:
            argv = MEMCHECK_ARGS + ["--log-file=%s" % MEMCHECK_LOG] + argv

        env = dict(os.environ)
        if quiet_leaks:
            # the command registry is a program lifetime static a device never
            # tears down, so it is still held at exit and is not a finding here
            env["ASAN_OPTIONS"] = "detect_leaks=0"
        # the port reads free heap from glibc's in-use count, which also holds
        # the chunks its thread cache keeps after a free; without the cache the
        # reading is the framework's live allocations on every build
        tunables = [part for part in env.get("GLIBC_TUNABLES", "").split(":") if part]
        tunables.append("glibc.malloc.tcache_count=0")
        env["GLIBC_TUNABLES"] = ":".join(tunables)

        self._proc = subprocess.Popen(
            argv,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            env=env,
            cwd=self._workdir,
        )

    @property
    def host(self):
        return "127.0.0.1"

    @property
    def pid(self):
        return self._proc.pid

    @property
    def workdir(self):
        return self._workdir

    @property
    def binary(self):
        return self._binary

    def set_inputs(self, levels):
        """
        Drives the input pins the way a wire to them would: levels is a dict of
        pin label to level, `{"D4": 1, "A0": 512}`. The process reads the file on
        every input sample, so a level holds until the next call replaces it.
        """
        temp = self._gpio_input + ".tmp"
        with open(temp, "w") as out:
            for label, level in levels.items():
                out.write("%s %d\n" % (label, level))
        os.replace(temp, self._gpio_input)

    def set_heap(self, free=None, block=None):
        """
        Squeezes the heap the process reports, the way a busy or fragmented
        board's is: free caps the total free heap, block the largest free block,
        both in bytes; None lifts that limit. The process re-reads the file at
        most every 50 ms, so a caller waits a little before relying on it.
        """
        temp = self._heap_input + ".tmp"
        with open(temp, "w") as out:
            if free:
                out.write("free %d\n" % free)
            if block:
                out.write("block %d\n" % block)
        os.replace(temp, self._heap_input)

    def plug_devices(self, lines):
        """
        Plugs devices into the simulated buses the way a cable would: lines is
        a list such as `["i2c0 0x50 42", "usb0 2 046d c31c 03"]`. The process
        reads the file every time it scans, so what is listed stays plugged in
        until the next call replaces it; an empty list unplugs everything.
        """
        temp = self._bus_input + ".tmp"
        with open(temp, "w") as out:
            for line in lines:
                out.write(line + "\n")
        os.replace(temp, self._bus_input)

    def _send(self, data):
        if self._proc.poll() is not None:
            raise ShellError("pdid exited with %d before input was sent" % self._proc.returncode)
        self._proc.stdin.write(data.encode())
        self._proc.stdin.flush()

    def _recv(self, timeout):
        ready, _, _ = select.select([self._proc.stdout], [], [], timeout)
        if not ready:
            return ""

        chunk = os.read(self._proc.stdout.fileno(), 4096)
        if not chunk:
            return ""

        return chunk.decode(errors="replace")

    def login(self, username=DEFAULT_USER, password=DEFAULT_PASSWORD, timeout=20.0):
        return super().login(username, password, timeout)

    def owned_ports(self):
        """
        The TCP ports this pdid process itself is listening on.

        Read from the process's own sockets, so a listener another program or
        another pdid holds on the same port is never taken for this one's.
        """
        inodes = set()
        try:
            for fd in os.listdir("/proc/%d/fd" % self._proc.pid):
                try:
                    link = os.readlink("/proc/%d/fd/%s" % (self._proc.pid, fd))
                except OSError:
                    continue
                if link.startswith("socket:["):
                    inodes.add(link[8:-1])
        except OSError:
            return set()

        ports = set()
        for table in ("/proc/net/tcp", "/proc/net/tcp6"):
            try:
                with open(table) as rows:
                    next(rows, None)
                    for row in rows:
                        cols = row.split()
                        if len(cols) > 9 and cols[3] == "0A" and cols[9] in inodes:
                            ports.add(int(cols[1].rsplit(":", 1)[1], 16))
            except OSError:
                continue
        return ports

    def is_listening(self, port):
        """
        The port pdid is accepting on, or 0.

        Only a listener this pdid process owns counts: the real port is shared
        with every other program on the machine, other pdid runs included, and a
        port pdid could not bind is exactly the one it moved to its shadow.
        """
        owned = self.owned_ports()
        for candidate in (SHADOW_PORT_BASE + port, port):
            if candidate not in owned:
                continue
            try:
                with socket.create_connection(("127.0.0.1", candidate), timeout=1.0):
                    return candidate
            except OSError:
                continue

        return 0

    def stop(self, timeout=10.0):
        """Signal the way a power down would, and report the exit status."""
        if self._proc.poll() is None:
            self._proc.send_signal(signal.SIGTERM)

        try:
            self._proc.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            self._proc.kill()
            self._proc.wait(timeout=timeout)
            raise ShellError("pdid ignored SIGTERM")

        # whatever the shutdown path wrote is still in the pipe, and it is the
        # part a caller checking an orderly stop cares about
        while True:
            tail = self._recv(0.2)
            if not tail:
                break
            self._buffer += tail
            self._log += tail

        return self._proc.returncode

    def heap_growth(self):
        """
        Under memcheck, the heap blocks that grew since the last call, as valgrind
        lists them; the first call lists every block. None when not under memcheck.
        """
        if not MEMCHECK_LOG:
            return None
        mode = "increased" if getattr(self, "_heap_checked", False) else "any"
        self._heap_checked = True
        result = subprocess.run(["vgdb", "--pid=%d" % self._proc.pid, "leak_check", "full", "reachable", mode],
                                capture_output=True, text=True, timeout=900)
        return result.stdout + result.stderr

    def close(self):
        try:
            if self._proc.poll() is None and MEMCHECK_LOG:
                # a terminate lets valgrind write its exit report, a kill does not
                self._proc.terminate()
                try:
                    self._proc.wait(timeout=600)
                except subprocess.TimeoutExpired:
                    pass
            if self._proc.poll() is None:
                self._proc.kill()
                self._proc.wait(timeout=5)
        finally:
            for stream in (self._proc.stdin, self._proc.stdout):
                try:
                    stream.close()
                except Exception:
                    pass
            if self._owns_workdir:
                shutil.rmtree(self._workdir, ignore_errors=True)

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()
        return False
