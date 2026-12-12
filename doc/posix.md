# 19. POSIX API Layer

[src/posix/](../src/posix/) lets code written to the POSIX API — files, directories, sockets, streams, threads — compile and run on the framework. Every call is a thin wrapper over the framework's own services: files go through the VFS and its permissions, sockets through the board's network clients, time through the time service, lines to the system log through the logger. The layer adds no logic of its own to the framework and the framework never includes it.

## 19.1 Switching it on

The layer is built only when `ENABLE_POSIX_API` is defined — in a device port's `device_config.h`, or on the build's command line. Program loading (`ENABLE_PROGRAM_EXEC`) turns it on, because it is the API a loaded program calls ([§19.13](#1913-programs--pdi_waith)); otherwise it is off. With it off nothing of `src/posix` is compiled. With it on for program loading every call stays in the build, so a program can call any of them; with it on alone and nothing calling it, the linker leaves it out, and code that uses it pays only for the calls it makes. Turning it on also turns on contextual execution where the device port supports it, for threads ([§19.11](#1911-threads)); that has a cost of its own, listed in the port's README.

```cpp
#include <posix/pdi_posix.h>
```

Every name carries the `pdi_` prefix (`pdi_open`, `pdi_socket`, `pdi_pthread_create`), and every constant that could meet a C library's own carries `PDI_` (`PDI_AF_INET`, `PDI_POLLIN`). Error numbers and open flags (`ENOENT`, `O_CREAT`, `SEEK_SET`) are the toolchain's own, so code comparing against them reads them unchanged.

## 19.2 Who is calling

Each caller has its own record: a shell session, a task, a thread made by the layer, or the sketch's own code with none of those. The record holds the caller's `pdi_errno`, its descriptors, open directories and streams, and its thread specific data. It is made on the heap at the caller's first call and freed, with every file, socket and directory it holds closed, once its owner is gone — a session that ends, a task that finishes. Every task on a context of its own, cooperative or preemptive, keeps its own record even while several run at once. Nothing is kept in static memory but the list's head.

A call acts with the caller's identity: file permissions are the session user's, or for a task those of the user who made it; a relative path starts at the caller's working directory, which a task takes from its maker and then keeps as its own; `pdi_getenv` reads the session's environment.

## 19.3 The loop never waits

The framework's loop serves every session and service; it never stops to wait. So a call made from the loop that would have to wait answers at once instead:

| Call from the loop | Answers |
|---|---|
| `pdi_read` with no input yet, `pdi_recv`, `pdi_accept` with none waiting | `-1`, `EAGAIN` |
| `pdi_nanosleep`, `pdi_usleep` of any time | `-1`, `EAGAIN`, nothing slept |
| `pdi_poll`, `pdi_select` with nothing ready | `0` at once, the timeout not waited out |
| a mutex another holds, a semaphore at 0, an empty or full queue, `pdi_pthread_join`, `pdi_waitpid` for a running program | `EAGAIN` |

Code that needs to wait runs in a thread ([§19.11](#1911-threads)). Inside a thread every one of these calls waits, giving the loop its turn until what it waits for comes.

## 19.4 Errors — `pdi_errno.h`

| Call | What it does |
|---|---|
| `pdi_errno` | the caller's error number, read and written like a variable |
| `pdi_strerror(n)` | the words for an error number; for the caller's last failure, the framework's own words for it ("No such directory") |
| `pdi_strerror_r(n, buf, len)` | the same into the caller's buffer; `ERANGE` when it does not fit |
| `pdi_err_to_errno(code)` | the error number a framework code stands for, the littlefs, FAT and lwIP codes carried through included |

A call that fails answers `-1` (or `nullptr`) and sets `pdi_errno`. The thread calls answer the error number itself, as POSIX has them.

## 19.5 Files and descriptors — `pdi_fcntl.h`, `pdi_unistd.h`, `pdi_stat.h`

| Calls | |
|---|---|
| `pdi_open` | files on the flash, `/tmp`, an SD card, and for reading `/proc`, `/sys` and `/dev`; `O_RDONLY`, `O_WRONLY`, `O_RDWR` with `O_CREAT`, `O_EXCL`, `O_TRUNC`, `O_APPEND`, `O_NONBLOCK`; a new file gets `mode` less the umask |
| `pdi_close`, `pdi_read`, `pdi_write`, `pdi_lseek`, `pdi_fsync`, `pdi_ftruncate` | on any descriptor; `pdi_lseek` on a stream or socket answers `ESPIPE` |
| `pdi_dup`, `pdi_dup2` | a second descriptor sharing one position |
| `pdi_fcntl` | `F_GETFL`, and `F_SETFL` with `O_NONBLOCK` and `O_APPEND` |
| `pdi_unlink`, `pdi_rmdir`, `pdi_rename`, `pdi_mkdir`, `pdi_chmod`, `pdi_access` | on a path; `pdi_rename` replaces a file already there |
| `pdi_stat`, `pdi_fstat` | type, permissions, owner, size and times; an open file's size is its size now |
| `pdi_umask` | the bits new files and directories leave out |

Descriptors 0, 1 and 2 are the calling session's terminal — its input, output and errors — following any redirection the shell set up. A task uses the terminal it was made with, which goes silent once its session ends. Closing one leaves it with the session; `pdi_dup2` onto one answers `ENOTSUP`. Descriptors from 3 up name files, sockets and copies of 0 to 2.

A file opens on the flash, `/tmp` and an SD card. A file under `/proc`, `/sys` and `/dev` opens with `O_RDONLY` only — any other mode answers `ENOTSUP` — and each `pdi_read` reads it by its path from the descriptor's position, so a file there that changes shows its content at the time of each read. `pdi_lseek` moves that position from the start or from where it is; from the end it answers `EINVAL`. Reading needs the same permission as the shell's `cat`.

## 19.6 Directories — `pdi_dirent.h`

`pdi_opendir`, `pdi_readdir`, `pdi_rewinddir`, `pdi_closedir`. A directory is read one entry at a time, so one of any size is read without holding its whole listing; each entry gives `d_name` and `d_type` (`PDI_DT_REG`, `PDI_DT_DIR` …). A name longer than `PDI_NAME_MAX` answers `EOVERFLOW` for that entry, and the next read goes on.

## 19.7 Time, the caller, the environment and the system log

| Header | Calls |
|---|---|
| `pdi_time.h` | `pdi_time`, `pdi_clock_gettime` (`PDI_CLOCK_REALTIME`, `PDI_CLOCK_MONOTONIC`), `pdi_gmtime_r`, `pdi_timegm`, `pdi_nanosleep` |
| `pdi_unistd.h` | `pdi_getpid`, `pdi_getuid`, `pdi_getgid`, `pdi_isatty`, `pdi_getcwd`, `pdi_chdir`, `pdi_sleep`, `pdi_usleep` |
| `pdi_stdlib.h` | `pdi_getenv`, `pdi_setenv`, `pdi_unsetenv` |
| `pdi_syslog.h` | `pdi_openlog`, `pdi_syslog` (the eight standard priorities, `printf` formatting), `pdi_closelog` |

The wall clock answers `EAGAIN` until it is set. Times are UTC and fit the framework's 32 bit clock, to 2106. A sleep inside a thread lasts at least the time asked.

## 19.8 Streams — `pdi_stdio.h`

`pdi_fopen`, `pdi_fdopen`, `pdi_fclose`, `pdi_fflush`, `pdi_fread`, `pdi_fwrite`, `pdi_fgetc`, `pdi_fgets`, `pdi_fputc`, `pdi_fputs`, `pdi_fprintf`, `pdi_vfprintf`, `pdi_printf`, `pdi_puts`, `pdi_fseek`, `pdi_ftell`, `pdi_rewind`, `pdi_feof`, `pdi_ferror`, `pdi_clearerr`, `pdi_fileno`, and `pdi_stdin`, `pdi_stdout`, `pdi_stderr`.

A stream on a file gathers `PDI_FILE_BUFFER` bytes on the heap; the standard streams write straight through. Formatting is the toolchain's own `printf`, every conversion included. What a stream still holds is written out when its caller is gone.

## 19.9 Sockets — `pdi_socket.h`, `pdi_inet.h`, `pdi_netdb.h`

| Calls | |
|---|---|
| `pdi_socket` | IPv4 stream (`PDI_SOCK_STREAM`) and datagram (`PDI_SOCK_DGRAM`) sockets |
| `pdi_bind`, `pdi_listen`, `pdi_accept`, `pdi_connect` | a socket listens and receives on the address it was bound to, every local address for `PDI_INADDR_ANY`; one bound to an address the device does not hold is refused at `pdi_listen`, and a datagram socket at `pdi_bind`; `pdi_connect` on a non-blocking socket answers `EINPROGRESS` |
| `pdi_send`, `pdi_recv`, `pdi_sendto`, `pdi_recvfrom`, `pdi_shutdown` | `pdi_read` and `pdi_write` work on a socket too |
| `pdi_setsockopt`, `pdi_getsockopt` | `PDI_SO_KEEPALIVE`, `PDI_SO_REUSEADDR`, `PDI_SO_RCVBUF`, `PDI_TCP_NODELAY`, and `PDI_SO_ERROR`, `PDI_SO_TYPE` to read |
| `pdi_getsockname`, `pdi_getpeername` | |
| `pdi_inet_pton`, `pdi_inet_ntop`, `pdi_htons`, `pdi_htonl`, `pdi_ntohs`, `pdi_ntohl` | IPv4 addresses as text and in network order |
| `pdi_getaddrinfo`, `pdi_freeaddrinfo`, `pdi_gai_strerror` | an address as text, then `/etc/hosts`, then DNS; a service is a port number |

Every caller together holds at most `PDI_POSIX_MAX_SOCKETS` sockets, so the shell, SSH and the portal keep theirs; past it `pdi_socket` and `pdi_accept` answer `ENFILE`, and a connection that arrives past it is closed rather than left waiting.

A connect counts as failed once it has taken longer than `PDI_POSIX_CONNECT_MS`: `pdi_poll` then marks `PDI_POLLERR` and `PDI_SO_ERROR` reads `ETIMEDOUT`. A datagram socket holds what arrived in a queue of `PDI_SO_RCVBUF` bytes; a datagram that does not fit is dropped and counted, and the system log says so once. A datagram longer than the reader's buffer is cut to it. `pdi_shutdown` with `PDI_SHUT_WR` ends sending only: the peer reads the end, and the socket still reads the peer's reply; a send after it fails with `EPIPE`. A peer that ended its sending reads as the end (`pdi_recv` returns 0), and the socket can still send to it until the peer closes. A connection whose transport has no half close ends whole.

## 19.10 Readiness — `pdi_poll.h`

`pdi_poll` and `pdi_select` over files, the standard streams and sockets. A file is always ready; standard input when a key waits; a stream socket when there is something to read, when a write would be taken, or when its peer ended its sending (`PDI_POLLIN`, reads 0); `PDI_POLLHUP` only once both directions are closed or the connection was reset; a listener when a connection waits; a datagram socket when its queue holds one. A descriptor the caller does not hold is marked `PDI_POLLNVAL`, or makes `pdi_select` answer `EBADF`. Inside a thread the timeout is waited out; from the loop it is not.

## 19.11 Threads

`pdi_pthread.h` gives `pdi_pthread_create`, `pdi_pthread_join`, `pdi_pthread_detach`, `pdi_pthread_exit`, `pdi_pthread_self`, `pdi_pthread_equal`, `pdi_sched_yield`, and attributes for the stack size and detach state.

A thread runs in a cooperative context: it runs only when the loop gives it its turn, and gives the loop its turn back whenever it waits or yields. The loop and a thread never run at once, so a thread needs no lock to share data with the loop. A thread

- has its own `pdi_errno` and thread specific data,
- shares the descriptors, directories and streams of the caller that made it,
- acts as its maker's user, starts in its maker's working directory, reads the session's environment, and ends once that session is gone,
- shows in `ps` and can be stopped with `kill`.

`pdi_pthread_join` from the loop answers `EAGAIN` until the thread has ended; the loop keeps serving and asks again. `pdi_pthread_exit` leaves the thread from any depth; objects on the thread's stack are not destroyed.

Threads need contextual execution, which `ENABLE_POSIX_API` turns on wherever the device port supports it ([§3](configuration.md#3-configuration-system)). On a port without it, `pdi_pthread_create` answers `ENOSYS` and every other call here still works for the loop alone.

## 19.12 Mutexes, conditions, semaphores and queues

| Header | Calls |
|---|---|
| `pdi_pthread.h` | mutexes (`PDI_PTHREAD_MUTEX_NORMAL`, `_RECURSIVE`, `_ERRORCHECK`), condition variables with `pdi_pthread_cond_timedwait` on the wall clock, `pdi_pthread_once`, keys (`pdi_pthread_key_create` with a destructor run when a thread ends) |
| `pdi_semaphore.h` | unnamed counting semaphores: `pdi_sem_init`, `_wait`, `_trywait`, `_timedwait`, `_post`, `_getvalue`, `_destroy` |
| `pdi_mqueue.h` | named message queues: `pdi_mq_open`, `_send`, `_receive`, `_getattr`, `_close`, `_unlink` |

A mutex, condition or semaphore keeps its state in the caller's own structure, so it needs no heap, and `PDI_PTHREAD_MUTEX_INITIALIZER`, `PDI_PTHREAD_COND_INITIALIZER` and `PDI_PTHREAD_ONCE_INIT` ready one without a call. A message queue is held on the heap and shared by every caller; a higher priority is received first, one priority in the order sent, and a full queue refuses a message, never drops one. An unlinked queue goes once its last descriptor closes.

## 19.13 Programs — `pdi_wait.h`

Where the device port loads programs ([`exec`](shell.md#713-dynamic-app-loading)), `pdi_spawn` starts the program at a path on a task of its own, with the arguments given and `argv[0]` first, or its path alone when none are. The program prints to its starter's terminal, acts as its starter's user and starts in its starter's working directory.

`pdi_waitpid` gives the program's status once it has ended: what its entry returned, or what it passed to `pdi_exit`, which ends it from any depth of its calls; `PDI_WEXITSTATUS` reads it. Only the caller that started a program may wait for it, and once its status is read the program is gone, so a second wait answers `ECHILD`. A program whose starter ends without waiting is freed when it ends. From the loop `pdi_waitpid` answers `EAGAIN` while the program runs, and `0` with `PDI_WNOHANG` from anywhere; on a task or in a thread it waits.

A program cannot open a socket: `pdi_socket` called from one answers `ENOTSUP`. `pdi_spawn` answers `ENOENT` for no file, `ENOEXEC` for a file that is not a program, and `ENOSYS` on a port without program loading.

**Calling the layer from a program.** A loaded program calls these functions by name: it includes `programs/include/pdi_program.h`, which declares every call with its types and values in plain C, and the device looks each name up in its table of the layer's calls when it loads the program. A name the device does not have stops the load, and the console names it. The calls carry a version, `pdi_abi_version`, with `PDI_ABI_MAJOR` and `PDI_ABI_MINOR` in `pdi_posix.h`: a program built for one major version asks for `pdi_abi_major_<major>`, so a device of another major refuses it at load, and a higher minor only adds calls. Changing or removing a call's signature raises the major. The header carries the default limits of [§19.14](#1914-limits-a-port-can-raise); a program for a port that raises one defines the same value before including it.

Without the layer, a build with program loading still runs programs: each gets its arguments, the C library calls the port's loader offers, and the return of its `main` as its status.

**After changing a `pdi_` header.** The table is [src/posix/PosixExports.cpp](../src/posix/PosixExports.cpp) and the program header is [programs/include/pdi_program.h](../programs/include/pdi_program.h), both written from the `pdi_*.h` headers. After adding, renaming or removing a call, write them again:

```bash
python3 scripts/gen_program_exports.py           # writes both files
python3 scripts/gen_program_exports.py --check   # says whether they match the headers
```

CI runs the check and fails while either is out of date.

## 19.14 Limits a port can raise

Each is a `#define` with a default, so a device port with more memory sets its own in `device_config.h`.

| Macro | Default | What it limits |
|---|---|---|
| `PDI_POSIX_MAX_FDS` | 8 | descriptors from 3 up one caller holds |
| `VFS_MAX_OPEN_FILES` | 4 | files open at once on one filesystem, for every user of it |
| `PDI_POSIX_MAX_SOCKETS` | 2 | sockets every caller together holds |
| `PDI_POSIX_UDP_QUEUE` | 512 | bytes a datagram socket holds unread |
| `PDI_POSIX_CONNECT_MS` | 3000 | how long a connect may take |
| `PDI_FILE_BUFFER` | 64 | bytes a stream on a file gathers |
| `PDI_NAME_MAX` | 255 | longest entry name `pdi_readdir` hands back |
| `PDI_POSIX_THREAD_STACK` | 4096 | a thread's stack when its attributes name none |
| `PDI_POSIX_THREAD_STACK_MIN` | 1024 | the least stack a thread may be given |
| `PDI_POSIX_KEYS_MAX` | 8 | thread specific data keys at once |
| `PDI_POSIX_MQ_MAXMSG`, `PDI_POSIX_MQ_MSGSIZE` | 8, 64 | a queue's size when its attributes name none |
| `PDI_POSIX_MQ_NAME_MAX` | 15 | characters in a queue name after its `/` |

## 19.15 What the layer does not provide

`fork` and the `exec` family that replaces the caller (a program is started with `pdi_spawn`), waiting for any one of several programs at once, writing through a descriptor to `/proc`, `/sys` and `/dev`, preemptive threads, signals sent to a thread, symbolic links, a services database for `pdi_getaddrinfo`, and IPv6.

## 19.16 Examples

Sketches in [examples/Posix](../examples/Posix) use the layer from start to end, each with the lines it prints when it works: files and directories (`PosixFiles`), a stdio log capped in size with `pdi_syslog` (`PosixLogger`), threads with a mutex, a semaphore and a message queue (`PosixThreads`), a producer and a consumer on two condition variables (`PosixProducerConsumer`), a TCP echo server on a thread (`PosixEchoServer`), several clients served from the loop with `pdi_poll` (`PosixPollServer`), an HTTP request by hand with `pdi_getaddrinfo` (`PosixHttpGet`), and starting a loaded program and reading its status (`PosixProgram`).

A thread that serves a line from a file to each client that connects, while the shell, SSH and the portal keep answering:

```cpp
#include <PdiStack.h>
#include <posix/pdi_posix.h>

static void *serve(void *)
{
  int listener = pdi_socket(PDI_AF_INET, PDI_SOCK_STREAM, 0);
  struct pdi_sockaddr_in at = {};
  at.sin_family = PDI_AF_INET;
  at.sin_port = pdi_htons(7000);
  pdi_bind(listener, (struct pdi_sockaddr *)&at, sizeof(at));
  pdi_listen(listener, 1);
  for (;;) {
    int client = pdi_accept(listener, nullptr, nullptr);   // waits, the loop keeps serving
    PDI_FILE *f = pdi_fopen("/etc/hostname", "r");
    char line[64];
    if (nullptr != f && nullptr != pdi_fgets(line, sizeof(line), f)) {
      pdi_write(client, line, strlen(line));
    }
    if (nullptr != f) pdi_fclose(f);
    pdi_close(client);
  }
  return nullptr;
}

void setup() {
  PdiStack.initialize();
  pdi_pthread_t t;
  pdi_pthread_create(&t, nullptr, serve, nullptr);
}

void loop() {
  PdiStack.serve();
}
```

The layer's tests are under [tests/host/system/](../tests/host/system/) (`test_posix_*.cpp`); [§17](testing.md#17-test-suite) explains the test tiers.
