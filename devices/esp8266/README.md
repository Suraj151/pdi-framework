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
| `DEVICE_SUPPORTS_CONTEXTUAL_EXECUTION` | tasks on their own stack beside the loop | off until TLS is on |
| `DEVICE_SUPPORTS_OFFLOOP_NETWORK_TASK` | HTTP requests on a background task | off until TLS is on; `wget` and the GPIO posts run in the loop |
| `DEVICE_SUPPORTS_DB_SEALING` | credentials sealed in the settings database | on |
| `DEVICE_SUPPORTS_NTP` | network time, `date`, `timedatectl`, cron | on |
| `DEVICE_SUPPORTS_DRIVER_CORE`, `_I2C`, `_SPI` | drivers bound from `/etc/devices.conf`: an SD card on SPI, I2C devices (no I2S) | on |
| power calls (`iPowerUtilInterface`) | the power service: profiles, clock, radio power saving, sleep | on |

It does not declare certificate generation or program execution, so those stay out of its build.

**Details of this port.**

- **Random numbers** come from the hardware RNG.
- **File transfer speed.** Over WiFi, about 18 KB/s up and 8 to 35 KB/s down.

## Things to know

- **Keep the access point off unless you use it.** With it on, the radio holds its answers to nearby devices' probe requests in the same heap the sessions use, and under several sessions at once that heap can run out. A device keeps the access point setting it has stored, so check `net ip` after an upgrade and turn it off with `net disap`.
- **WiFi standard.** The station joins with `WIFI_STA_PHY_DEFAULT` (`device_config.h`), 802.11g, which keeps the radio's management buffers free under mixed load. A router that refuses 802.11g clients is still joined: until the first join since boot, every `WIFI_PHY_FALLBACK_FAILS` failed joins switch to the other standard, and each first switch leaves `WiFi: no join after <n> attempts, trying 802.11<n|g>` in `syslog.warning`. `syslog.warning` also keeps `WiFi: station disconnected, reason <n>` with the radio's code for why a link went: `200` beacon timeout, `201` network not found, `202` authentication failed, `203` association refused, `15` and `204` handshake timeout (usually a wrong password), `2`, `4` and `8` the router or the device ended the association.
- **Changing the radio's power saving drops the network for a short while.** `power radio` and `power profile` (which sets
  the radio's power saving as well) change the radio's sleep type while the station is connected. On the NONOS SDK the
  board package builds with by default, 2.2.1+100 (190703), the station stops receiving the router's beacons after such a
  change: about 9 seconds later it leaves the network (`WiFi: station disconnected, reason 200` in `syslog.warning`) and
  rejoins within 10 to 20 seconds. Leaving the network clears the station's address, so every open Telnet, SSH and portal
  connection is closed; the serial shell and the device itself carry on, and the setting is kept. The commands print a
  note that network services may be affected. Make such a change over serial, or expect to reconnect after it. The
  board package's later 2.2.1+119 (191122) build does not drop the station after the change, but on this port it has
  restarted the device under load, and the package keeps 190703 as its default for its reconnect stability
  ([esp8266/Arduino #7421](https://github.com/esp8266/Arduino/issues/7421)).
- **Ping.** Every five seconds the WiFi service checks the internet with a ping of its own, and for the second it waits the device does not answer other pings, so about one ping in four goes unanswered. TCP and UDP are not affected: judge the link by a TCP connection.
- **Serial input** holds 256 bytes of typed input. A longer line arriving while the device is busy loses its first characters; keep serial lines under about 250 characters, or send long ones over SSH or Telnet.

## Settings store

The eeprom lives in one flash sector with a copy in a second, written first then second on each save. A power cut while the first is written leaves a sector that still reads as valid, so the sealing key at its top is lost, a new one is made, and the sealed records can no longer be read. The eeprom is written only when the key is first made, on `db save`, and on every change on a device running the eeprom tier. The copy sits in sector 255: unused space on 4 MB and larger layouts, but the end of the WiFi system parameters on 1 MB layouts and part of the OTA staging area on the 2m1m and 2m512 layouts — so pick a 4 MB layout.
