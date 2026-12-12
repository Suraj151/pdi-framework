# 15. Utility Library

[src/utility/](../src/utility/) is the foundation: small, dependency-light primitives every layer above uses. Anything here may include the abstract interfaces, but never a device header — the same source file compiles under every port with no conditionals.

Most of these have already appeared in passing. This is the index.

| Component | What it is |
|---|---|
| interface foundations | the four abstract bases the framework rests on: stream I/O, utility, power, instance factory |
| type definitions | `task_t`, task states and signals, `session_t`, callback aliases, input sequences, addresses |
| database engine | [§5](database.md#5-database-layer) |
| task scheduler | [§4](scheduler.md#4-task-scheduler) |
| command base | [§7](shell.md#7-command-line--terminal) |
| event bus | cross-service publish and subscribe |
| string operations | bounded C-string helpers for fixed-size NVM data |
| data conversions | integer, hex and BCD conversions with no `printf` |
| Base64 | encode, decode, and a unique-key generator |
| regex | a minimal engine behind `grep`, and a check that a pattern can be matched as written |
| error text | the words a user is shown for an error code |
| safe alloc | heap-checked allocation that refuses to breach a margin |
| queues | a byte ring, a record queue, and a length-prefixed parser |
| crypto | hashes, HMAC, AES, Curve25519, Ed25519, RSA |
| PdiSTL | a trimmed standard library for constrained targets |
| umbrella header | one include that pulls the whole foundation in |

## 15.1 Event bus

`__utl_event` is a synchronous publisher. Services add listeners at boot and fire events from state changes, without any of them taking a direct dependency on another. Subscribing returns an id and `remove_event_listener(id)` gives it back, which is what lets a service that listens rather than scheduling a task be stopped and restarted without leaving listeners behind. Event names are centralised, and the usage patterns are in [§6.4](services.md#64-the-event-bus).

## 15.2 String operations

Bounded, `printf`-free helpers — substring search, trim, compare, find-and-replace, a small JSON field extractor, IPv4 conversions, case folding. Every one takes an explicit length bound, defaulting to 300, because the NVM config strings are fixed-size arrays that are often not null-terminated. Keep the bound.

## 15.3 Data conversions

Integer, hex and BCD conversions in both directions with no `stdio` dependency. Using these instead of libc's formatter is worth four to eight kilobytes of flash on the smaller targets.

Two kinds of reader sit side by side. `StringTo*` read as much of a number as the text starts with, for text already known to hold one, and hold at their type's limits rather than wrapping. `ParseUint32`, `ParseInt64` and `ParseOctal` (with a largest value) take only text that is one whole number that fits, and say whether it was, which is what anything a user typed goes through. `BytesToSizeString` writes a size in bytes or in K to E, and `FilePermsToString` the ten character `ls -l` mode, its first letter from the entry's type.

`ErrorToText(code)` gives the words for a framework, storage, lwIP, littlefs or FAT code — `File exists`, `Directory not empty`, `Connection reset` — or null for a code that has none yet, so a message can fall back to the number.

A library below the framework keeps its own error numbers: they come through unchanged inside that library's band (`PDI_ERR_FROM_LWIP(err)`, `PDI_ERR_FROM_LFS(err)`, `PDI_ERR_FROM_FAT(res)`), so a failure always reads as framework band plus the original code. `ErrorEquivalent(code)` gives the framework code a failure stands for without changing it: a framework code is its own, a library's code gives its framework equivalent (`PDI_ERR_FROM_LWIP(-14)` → `NET_ERROR_RESET`, `PDI_ERR_FROM_LWIP(-3)` → `PDI_ERR_TIMEOUT`). There is one vocabulary of failures, the `pdi_err` codes; code that decides what to do next compares against those, never against one library's numbers, and the POSIX layer's `errno` is built from the same equivalents.

## 15.4 Base64

Encode and decode, plus a unique-key generator used for SFTP file handles. Curve25519 keys, SSH host-key seeds and password salts come from `random_fill()`: the hardware RNG where the port has one (`random_is_hardware()`), else `rand()` seeded once from the microsecond clock. Web session and CSRF tokens do not come from here — they are drawn from the platform random source behind `random_now()`, which is the hardware RNG where the device port has one.

## 15.5 Queues

Three layers, useful when byte-level discipline matters:

```
  RINGBUF        a byte ring — put, get, init over a caller-supplied buffer
      │
  QUEUE          length-tagged records on top of the ring
      │
  PROTO_PARSER   length-prefixed packets with a completion callback
```

MQTT uses the parser to reassemble frames out of a TCP byte stream, which is what they exist for. New code that just needs a container should reach for `pdiutil::vector` instead. One parser belongs to one stream — it carries state across calls.

## 15.6 Crypto

A small, production-quality kit. Everything is plain functions over fixed-size buffers, with no allocation and no hidden global state beyond contexts you own.

| Kind | What's there |
|---|---|
| hashes | SHA-1, SHA-256, SHA-512, each with streaming and one-shot forms |
| HMAC | HMAC-SHA1, HMAC-SHA256 |
| symmetric | AES-128 and AES-256 in ECB, CBC and CTR; AES-CTR through `aesCtrInit` / `aesCtrXcrypt` runs in the port's engine where it has one (`iCryptoInterface`) and in software otherwise |
| key agreement | Curve25519, a fresh key pair for each exchange |
| signing | Ed25519, and RSA with a portable big-integer layer and PKCS#1 v1.5 |

The Curve25519 and Ed25519 code comes from the standard portable reference. The RSA and big-integer layer is self-contained and device-agnostic, and the caller injects the RNG.

Every long asymmetric operation yields through one shared hook, `crypto_set_yield_hook` — the RSA ladder, the Ed25519 scalar multiplications and the Curve25519 ladder all call it from their inner loops. Install it around the operation and clear it afterwards, including on an early return, or the next caller inherits it. That is what carries on-device keygen and a handshake through without disabling the watchdog — on some ports disabling it stops the hardware feed rather than suspending it, which defeats the purpose entirely. SSH leans on all of it: host key generation, the key exchange, host-key signing, public-key authentication, and AES-CTR for transport encryption.

One property worth knowing before you rely on it: constant-time behaviour holds only where the upstream implementation provides it. Ed25519 verification is constant-time; the table-based AES and the big-integer path are not hardened against timing observation.

## 15.7 PdiSTL

The framework's own small standard library, in [src/utility/stl/](../src/utility/stl/), written for small heaps so the framework builds the same on targets that ship no C++ standard library. It holds what the framework uses and no more: `string`, `vector` and `function` (reached as `pdiutil::string`, `pdiutil::vector`, `pdiutil::function`), `to_string`, the allocator, iterators and `reverse_iterator`, a few algorithms (`min`, `max`, `swap`, `rotate`, `reverse`, `lexicographical_compare`), `move`, `forward` and the type traits they need, all under `pdistd::`. It takes nothing from the C or C++ library beyond the types in `<stddef.h>`: every character operation goes through its own `char_traits` (length, comparison, search, copy, overlapping move, fill), and a checked access past the end stops the program through the compiler's trap.

In framework code, write `pdiutil::string` and `pdiutil::vector` with the namespace spelled out, never a `using namespace`. It keeps a later swap to the host standard library mechanical.

Every allocation a container makes goes through the same heap check as `pdiutil::safe_new` ([§12](memory-performance.md#12-memory--performance-notes)). An empty `vector` or `string` holds no memory until the first element arrives, and each grows by half again what it holds. When the heap check refuses to grow one, it is left exactly as it was — same size, same contents — so code that must not lose data checks the size after an append, insert or resize. A range copied in — `insert` or `assign` of a range, or a vector built from one — takes room for the whole range first, so it lands whole or not at all; `assign` keeps the old contents when the new ones do not fit. `pdiutil::to_string` follows the same rule: on a heap too low to hold the digits it returns an empty string.

`pdiutil::string` is its own class — a pointer and two counts — and keeps room for its terminator whenever it grows, so `c_str()` and `data()` are plain reads that never touch the heap. Every search — `find`, `rfind` and the `find_*_of` family — works in place without allocating, appending, inserting or replacing from the string's own text is safe, and moving a string hands its buffer over rather than copying it, so `return` and a growing `vector` of strings cost no copies. A position past the end is taken as the end; `at()` past the end is a programming error and stops the program. It has no small-string buffer, so a non-empty string is always a heap allocation, and `replace(search, with)` replaces every occurrence. Check the header before assuming an API is there.

`pdiutil::function` is one pointer wide: every callable goes to the heap behind that pointer, through the same check as everything else, and a refusal leaves the function empty. Copies, moves, captures, `swap` and comparison with `nullptr` behave as in the standard, and a function built from a null function pointer or an empty function is empty. Calling an empty function returns a default value instead of throwing, and pointers to members are not callable targets.

## 15.8 The umbrella header

`utility/Utility.h` is the single include that pulls in the scheduler variant the config selected, the event bus, conversions, string operations, the queues, Base64, I/O and the command base. It is the right include for a file that genuinely consumes the whole foundation, and the wrong one for a file that needs a single helper — it carries twenty-odd headers with it.
