# esp8266 device port

The port for ESP8266 boards on the Arduino core. It carries the whole framework, with the web portal over HTTP.

## Board package and settings

| Board package | Version |
|---|---|
| esp8266 (Arduino Boards Manager) | 3.1.2 |

- **Select the port once,** from a terminal in the installed library's `scripts` folder:
  ```
  python3 DeviceSetup.py -d esp8266
  ```
  Run it again with another port name to switch back. The board's default Tools settings work.
- **Flash layout:** pick a 4 MB layout when the device keeps its settings database in the eeprom (see [Settings store](#settings-store)).
- **PlatformIO** ([Build & Toolchain](../../doc/build.md#22-installing)):
  ```ini
  [env:esp8266]
  platform = espressif8266
  board = nodemcuv2
  framework = arduino
  lib_deps = https://github.com/Suraj151/pdi-framework.git
  build_flags = -DPDI_DEVICE=esp8266
  ```

## Size

What the stock `PdiStack` sketch takes, built as it ships with the NodeMCU defaults:

| Flash | IRAM | RAM |
|---|---|---|
| 919,024 of 1,048,576 B, 87% | 62,275 of 65,536 B, 95% | 40,304 of 80,192 B |

IRAM is the tightest: code that has to run from IRAM, such as an interrupt handler, has little room left.

## Pins

**Pin map.** `/sys/class/gpio/<pin>` uses the framework's pin number; this is the NodeMCU label and GPIO each one drives. Pin 4 is D4, the on-board LED: `echo 3 > /sys/class/gpio/4/mode` then `echo 500 > /sys/class/gpio/4/value` blinks it.

| `<pin>` | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|---|
| NodeMCU label · GPIO | D0 · 16 | D1 · 5 | D2 · 4 | D3 · 0 | D4 · 2 | D5 · 14 | D6 · 12 | D7 · 13 | D8 · 15 | A0 |

**Default bus pins.** The GPIOs a driver's bus runs on when `/etc/devices.conf` names no pins for it. They stay ordinary GPIOs until a line in that file uses the bus; an SPI device names its own chip select with `cs=` (GPIO 5, D1, in the SD card example).

| I2S | I2C — SDA, SCL | SPI — SCK, MISO, MOSI |
|---|---|---|
| — | 4, 5 | 14, 12, 13 (fixed) |

## What the port gives the framework

What the port declares in `device_config.h`, and the framework features each one makes possible. The framework itself is the same on every port ([services](../../doc/services.md), [configuration](../../doc/configuration.md)).

| The port declares | So the framework can run | In the stock build |
|---|---|---|
| storage (`ENABLE_STORAGE_SERVICE`) | the filesystem tree, user accounts and permissions, SFTP and scp | on; one SFTP transfer at a time (`SSH_MAX_TRANSFERS 1`), so two never compete for the heap |
| network (`ENABLE_NETWORK_SERVICE`) | WiFi, the web portal, SSH, Telnet, MQTT, OTA, email, mDNS, syslog forwarding; NAT through its network stack | on, the portal over HTTP; NAT is off until `ENABLE_NAPT` is set ([NAT and mesh](../../doc/build.md#241-nat-and-mesh)) |
| `DEVICE_SUPPORTS_TLS` | TLS clients and HTTPS | off: turn on `ENABLE_TLS_SERVICE` when the heap can spare it ([what costs the most](../../doc/memory-performance.md#123-the-expensive-features)) |
| `DEVICE_SUPPORTS_CONTEXTUAL_EXECUTION` | tasks on their own stack beside the loop; threads of the POSIX layer | off until TLS or the POSIX layer (`ENABLE_POSIX_API`) is on; it adds 772 B of static RAM, 1,084 B of IRAM and about 10.5 KB of flash to the stock build |
| `DEVICE_SUPPORTS_OFFLOOP_NETWORK_TASK` | HTTP requests on a background task | off until TLS or the POSIX layer is on; until then `wget` and the GPIO posts run in the loop |
| `DEVICE_SUPPORTS_DB_SEALING` | credentials sealed in the settings database | on |
| `DEVICE_SUPPORTS_NTP` | network time, `date`, `timedatectl`, cron | on |
| `DEVICE_SUPPORTS_DRIVER_CORE`, `_I2C`, `_SPI` | drivers bound from `/etc/devices.conf`: an SD card on SPI, I2C devices (no I2S) | on |
| power calls (`iPowerUtilInterface`) | the power service: profiles, clock, radio power saving, sleep | on |

It does not declare certificate generation or program execution, so those stay out of its build.

**Details of this port.**

- **Random numbers** come from the hardware RNG.
- **Network sockets** are the framework's lwIP implementations ([porting](../../doc/porting.md#142-required-versus-optional)). The port guards lwIP calls with its lwIP lock when tasks run beside the loop, keeps received data in the stack's own buffers and resolves names with the stack's asynchronous lookup. TLS is the framework's client and server over the port's secure channel on BearSSL, whose handshake runs on a cooperative task. A record the peer sends must fit the 2 KB receive buffer.
- **File transfer speed.** Over WiFi, about 18 KB/s up and 8 to 35 KB/s down.

## Things to know

- **Keep the access point off unless you use it.** With it on, the radio holds its answers to nearby devices' probe requests in the same heap the sessions use, and under several sessions at once that heap can run out. A device keeps the access point setting it has stored, so check `net ip` after an upgrade and turn it off with `net disap`.
- **WiFi standard.** The station joins with `WIFI_STA_PHY_DEFAULT` (`device_config.h`), 802.11g, which keeps the radio's management buffers free under mixed load. A router that refuses 802.11g clients is still joined: until the first join since boot, every `WIFI_PHY_FALLBACK_FAILS` failed joins switch to the other standard, and each first switch leaves `WiFi: no join after <n> attempts, trying 802.11<n|g>` in `syslog.warning`. `syslog.warning` also keeps `WiFi: station disconnected, reason <n>` with the radio's code for why a link went: `200` beacon timeout, `201` network not found, `202` authentication failed, `203` association refused, `15` and `204` handshake timeout (usually a wrong password), `2`, `4` and `8` the router or the device ended the association.
- **A radio power saving set while the station is connected waits for the next time the link is down.** `power radio`
  and `power profile` (which sets the radio's power saving as well) report and keep the new level at once; the radio
  takes it up when the station next leaves the network, or at once when it is not connected.
- **Ping.** Every five seconds the WiFi service checks the internet with a ping of its own, and for the second it waits the device does not answer other pings, so about one ping in four goes unanswered. TCP and UDP are not affected: judge the link by a TCP connection.
- **Serial input** holds 256 bytes of typed input. A longer line arriving while the device is busy loses its first characters; keep serial lines under about 250 characters, or send long ones over SSH or Telnet.

## Preemptive tasks: how the switch works

The NONOS SDK has no task switching of its own, so this port switches tasks by replacing an interrupt's return
frame. Timer1 interrupts every `__timer_period` microseconds through the SDK's level-1 interrupt dispatcher. The
port's handler (`timer1_isr_coroutine`) keeps a copy of the interrupted exception frame (it sits on the interrupted
stack) as the running task's context, then overwrites that frame in place, byte for byte, with the frame saved for
the next task. When the SDK's interrupt exit restores "its" frame, execution continues in the next task. Only builds
with contextual execution (`ENABLE_CONTEXTUAL_EXECUTION`) contain any of this.

Every change in `threading/` keeps these rules:

1. **Only a frame on a stack the port owns is swapped**: the loop's `cont` stack or a task's own stack, never the
   SDK's `sys` stack (`is_switchable_context`). Swapping the SDK's frame abandons a half-run SDK callback.
2. **Nothing unmasks interrupts between saving the interrupted frame and the SDK restoring the swapped one.** Code
   that runs inside the switch interrupt takes no critical section (its `interrupts()` would unmask mid-swap) and
   calls nothing that could.
3. **Only a frame the switch itself saved is ever restored**, of the same size and layout, and only while its
   task still exists: an ended or released task's frame is never put back.
4. **Code that waits to be switched away** (`exit()`'s spin) runs on a swappable stack with interrupts unmasked.
5. **The switch interrupt runs from IRAM only**: no flash-resident code (it can land while a flash write has the
   cache off) and no framework call that takes a lock or reaches a framework table.

Cooperative tasks run on stacks of their own, which are never switched away from. A framework lock taken in one
belongs to that task; when it is busy the task gives up its turn and tries again on its next one, instead of being
parked like a preemptive task. A cooperative task that has finished hands the processor back to the loop, and the
loop frees it on its own stack. A lock call from an SDK callback takes no lock.

## Settings store

The eeprom lives in one flash sector with a copy in a second, written first then second on each save. A power cut while the first is written leaves a sector that still reads as valid, so the sealing key at its top is lost, a new one is made, and the sealed records can no longer be read. The eeprom is written only when the key is first made, on `db save`, and on every change on a device running the eeprom tier. The copy sits in sector 255: unused space on 4 MB and larger layouts, but the end of the WiFi system parameters on 1 MB layouts and part of the OTA staging area on the 2m1m and 2m512 layouts — so pick a 4 MB layout.
