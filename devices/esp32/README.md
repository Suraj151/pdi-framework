# esp32 device port

The port for ESP32 boards on the Arduino core. It carries the whole framework, with the web portal over HTTPS.

## Board package and settings

| Board package | Version |
|---|---|
| esp32 (Arduino Boards Manager) | 3.3.3 |

- **Partition scheme:** Tools → Partition Scheme → **No OTA (2MB APP/2MB SPIFFS)**. The image is about 2 MB, and the default scheme's 1.3 MB app slot cannot hold it: the build stops with "Sketch too big". With one app slot the device takes no firmware update over the network; for OTA, pick **Minimal SPIFFS (1.9MB APP with OTA)** and build with `PDI_NO_PROGRAM_EXEC`, which leaves out program loading and the POSIX layer it brings.
- **No setup script needed.** This is the default port: a fresh install builds for it as it comes. To come back to it from another port, run `python3 DeviceSetup.py -d esp32` in the library's `scripts` folder.
- **PlatformIO** ([Build & Toolchain](../../doc/build.md#22-installing)):
  ```ini
  [env:esp32]
  platform = https://github.com/pioarduino/platform-espressif32/releases/download/stable/platform-espressif32.zip
  board = esp32dev
  framework = arduino
  board_build.partitions = no_ota.csv
  lib_deps = https://github.com/Suraj151/pdi-framework.git
  build_flags = -DPDI_DEVICE=esp32
  ```
  `no_ota.csv` gives the app 2 MB, where the `esp32dev` default of 1.31 MB cannot hold the image; for OTA, `min_spiffs.csv` with `-DPDI_NO_PROGRAM_EXEC` in `build_flags`. The platform line points at the `pioarduino` fork because the official `espressif32` platform carries the 2.x Arduino core, while the port is written against the 3.x line. Leave `lib_ldf_mode` at its default: `deep+` stops the dependency finder resolving `Networking` into the bundled `WiFi` library, and the build then fails on a missing `Network.h`. On install, the library manager names two registry packages called `WiFi` and installs neither; the build uses the core's own WiFi library, which `library.json` asks for at version 3 or later.

## Size

What the stock `PdiStack` sketch takes, built as it ships:

| Flash | RAM |
|---|---|
| 2,001,859 of 2,097,152 B, 95% (No OTA) | 54,728 of 327,680 B |
| 1,925,799 of 1,966,080 B, 97% (Minimal SPIFFS, `PDI_NO_PROGRAM_EXEC`) | 53,592 of 327,680 B |

About 93 KB of the No OTA app slot is left for your own code. A sketch that needs more takes a partition scheme with a larger app slot, or leaves out a service with its `PDI_NO_` switch ([what costs the most](../../doc/memory-performance.md#123-the-expensive-features)).

## Pins

**Pin map.** `/sys/class/gpio/<pin>` uses the framework's pin number; this is the GPIO each one drives on a classic board (esp32dev). Pins 12–15 are the analog inputs; 34 and 35 are input only. Other ESP32 variants map their own set (`gpioFromPinMap()` in `DeviceControlInterface.cpp`).

| `<pin>` | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| GPIO | 4 | 5 | 13 | 14 | 16 | 17 | 18 | 19 | 21 | 22 | 23 | 25 | 32 | 33 | 34 | 35 |

**Default bus pins.** The GPIOs a driver's bus runs on when `/etc/devices.conf` names no pins for it. They stay ordinary GPIOs until a line in that file uses the bus. An SPI device's chip select is not among them: every SPI line names its own with `cs=`.

| Board | I2S — SCK, WS, SD | I2C — SDA, SCL | SPI — SCK, MISO, MOSI |
|---|---|---|---|
| esp32 (esp32dev and other classic boards) | 26, 27, 39 | 21, 22 | 18, 19, 23 |
| esp32-c3 | 3, 4, 5 | 8, 9 | 6, 1, 7 |
| esp32-s2 | 5, 6, 7 | 8, 9 | 36, 37, 35 |
| esp32-s3 | 17, 18, 21 | 8, 9 | 12, 13, 11 |
| esp32-c6 | 22, 23, 14 | 6, 7 | 21, 20, 19 |
| esp32-h2 | 5, 6, 7 | 12, 13 | 10, 11, 4 |

They are `I2S_GPIO_PINS`, `I2C_GPIO_PINS` and `SPI_GPIO_PINS` in `DeviceControlInterface.h`.

## What the port gives the framework

What the port declares in `device_config.h`, and the framework features each one makes possible. The framework itself is the same on every port ([services](../../doc/services.md), [configuration](../../doc/configuration.md)).

| The port declares | So the framework can run | In the stock build |
|---|---|---|
| storage (`ENABLE_STORAGE_SERVICE`) | the filesystem tree, user accounts and permissions, SFTP and scp | on |
| network (`ENABLE_NETWORK_SERVICE`) | WiFi, the web portal, SSH, Telnet, MQTT, OTA, email, mDNS, syslog forwarding | on |
| `DEVICE_SUPPORTS_TLS` | HTTPS, TLS clients, MQTT over TLS | on: the portal is served over HTTPS (`ENABLE_HTTPS_SERVER`) |
| `DEVICE_SUPPORTS_TLS_CERT_GENERATION` | the device makes its own HTTPS certificate after joining a network | on |
| `DEVICE_SUPPORTS_CONTEXTUAL_EXECUTION` | tasks on their own stack beside the loop | on, with TLS |
| `DEVICE_SUPPORTS_OFFLOOP_NETWORK_TASK` | HTTP requests on a background task: the shell keeps answering during a `wget` download | on, with TLS |
| `DEVICE_SUPPORTS_DB_SEALING` | credentials sealed in the settings database | on |
| `DEVICE_SUPPORTS_NTP` | network time, `date`, `timedatectl`, cron | on |
| `DEVICE_SUPPORTS_PROGRAM_EXEC` | running a loaded program with `exec`; it turns on the POSIX layer, the API a program calls, about 38 KB of flash | on |
| `PDI_POSIX_MAX_SOCKETS` 4 | the POSIX layer's callers hold up to 4 sockets together, twice the default | with `ENABLE_POSIX_API` |
| `DEVICE_SUPPORTS_DRIVER_CORE`, `_I2C`, `_I2S`, `_SPI` | drivers bound from `/etc/devices.conf`: an SD card on SPI, I2C and I2S devices | on |
| `DEVICE_PROVIDES_FATFS` | FAT volumes through the core's own FatFs, with entries kept in UTC | on |
| power calls (`iPowerUtilInterface`) | the power service: profiles, clock, radio power saving, sleep | on |
| cipher engine (`iCryptoInterface`, `CRYPTO_CAP_AES_CTR`) | SSH transport encryption and the sealed settings database in the chip's AES engine | on |

**Details of this port.**

- **HTTPS portal.** Once the device has made its certificate, which it does after joining your network, `http://` forwards to `https://` and the browser asks once to accept the device's self-signed certificate.
- **Random numbers** come from the hardware RNG.
- **Network sockets** are the framework's lwIP implementations ([porting](../../doc/porting.md#142-required-versus-optional)). The port takes the tcpip core lock around lwIP calls and the receive chain, keeps each arrival in its own heap copy so the WiFi driver's receive buffers are free at once, and resolves names with the stack's blocking lookup. TLS is the framework's client and server over the port's secure channel on mbedTLS, whose handshake runs on a task of its own.
- **Settings store.** The eeprom lives in NVS, whose writes survive a power cut.
- **File transfer speed.** Over WiFi, a file moves to or from the SD card at about 40 to 52 KB/s.
