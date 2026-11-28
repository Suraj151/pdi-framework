# arduinomega device port

The port for the Arduino Mega 2560. It carries the shell over serial, GPIO, time and settings. It has not yet been run on hardware.

## Board package and settings

| Board package | Version |
|---|---|
| Arduino AVR Boards (Arduino Boards Manager) | 1.8.6 |

- **Select the port once,** from a terminal in the installed library's `scripts` folder:
  ```
  python3 DeviceSetup.py -d arduinomega
  ```
  Run it again with another port name to switch back. The board's default Tools settings work.

## Size

What the stock `PdiStack` sketch takes, built as it ships:

| Flash | RAM |
|---|---|
| 101,018 of 253,952 B, 39% | 3,467 of 8,192 B |

## What the port gives the framework

What the port declares in `device_config.h`, and the framework features each one makes possible. The framework itself is the same on every port ([services](../../doc/services.md), [configuration](../../doc/configuration.md)).

| The port declares | So the framework can run | In the stock build |
|---|---|---|
| the shell (`ENABLE_CMD_SERVICE`) | the shell over serial | on |
| GPIO (`ENABLE_GPIO_BASIC_ONLY`) | reading and driving pins, without the network-based GPIO alerts | on |
| settings storage | the settings database | on |
| the clock | time and scheduling | on |

It declares no storage and no network, so the filesystem, user accounts, the portal and every network service stay out of its build. Without user accounts the device goes straight to the shell prompt with no login. It sets `PDI_NO_POWER_SERVICE`: the board can neither change its clock nor sleep.

**Random numbers** come from a microsecond-seeded generator, which is fine for filling buffers and not for keys.
