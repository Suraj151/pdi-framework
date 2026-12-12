# PDI Framework — Portable Device Interface Stack

**Portable Device Interface (PDI) is a C++ framework that boots your device into a tiny OS.**

Put PDI on a microcontroller and it starts up like a small server, with services on the network and a shell you log in to. You can look around, keep files and settings on it, change them from a web page, and update its firmware without a cable. The groundwork every device project needs is there from the first boot.

PDI is built to sit on any kind of hardware, whatever its architecture and however its firmware gets onto it, and to grow with it. A small device runs the core of the system, and a more capable one runs more of it.

**What you get on the device**

- A shell with 80+ commands. Log in over the serial cable, Telnet or SSH.
- A filesystem with user accounts and file permissions, plus `/proc`, `/sys` and `/dev`. Copy files in and out with SFTP or scp.
- A web portal with a live dashboard, a settings page for every service, GPIO switches and a file browser.
- WiFi that remembers several networks and shows up on your network as `pdi-<id>.local`.
- MQTT, HTTP, email and network time.
- Firmware updates over WiFi.
- Pins you drive like files, with alerts sent over MQTT, HTTP or email.
- Cron jobs, shell scripts and a task scheduler.
- Drivers for SD cards and devices on I2C, I2S and SPI.
- Power profiles and sleep.
- HTTPS and TLS on devices that can carry them.

That is 20 services in all, and the `service` command starts, stops and enables each of them.

**One framework, every device.** PDI is a set of libraries tied together (WiFi, storage, networking, scheduling, security, logging) with the tiny OS running on top of them. It is written against what a device can do, not against a particular chip, so each device gets as much of it as its hardware can give. A device with a radio gets the network services. A device without one simply leaves them out of its build, and nothing above them has to change. Your application moves from one device to another as it is. The same code also builds as a normal program on your computer, so you can try the whole thing on a laptop first.

**Small on the device, big in what it gives you.** It fits in the flash of an ordinary microcontroller, and your own code runs right alongside it. Don't need a service? Switch it off, and the space goes back to your own code.

**Make it yours.** Add your own shell command, web page, settings table or whole service, and it works just like the built-in ones. The bundled examples show each of these in a small program you can copy.

**Stable because it stays inside the device's limits.** Turn on the services your hardware can carry, with flash and RAM as the budget, and the device keeps running without resets or dropped connections. Every change goes through unit tests under address and undefined-behaviour checks, feature tests that use the whole system the way you would (on the computer build, and on two real devices at once over serial, Telnet and SSH together), a memory checker looking for leaks and memory errors, fuzzing of everything a stranger can send before logging in, and builds for every device port and every set of services switched off.

## Quick Start

1. **Install the board package** from the Arduino Boards Manager, at exactly the version in [Device Ports](#device-ports). Boards Manager offers the newest by default; a newer core can need changes in the board's adapter.
2. **Install the library** from the Arduino Library Manager: search **pdi-framework**.
3. **Set up your device port.** Each port's README gives its board settings — the partition scheme, or the one-line script that selects the port. Find yours in [Device Ports](#device-ports).
4. **Open File → Examples → pdi-framework → PdiStack**, select the board and port, and upload. That sketch is the whole application:

   ```cpp
   #include <PdiStack.h>

   void setup() {
    PdiStack.initialize();
   }

   void loop() {
    PdiStack.serve();
   }
   ```

   `initialize()` mounts the filesystem tree and starts every service the build enables. `serve()` is the loop body that keeps them all running. Your own code goes alongside these two calls, not instead of them.
5. **Log in over the cable.** Open the serial monitor at **115200**. The board prints one line per service as it starts, then `login:`. Log in as **`pdiStack`** with password **`pdiStack@123`**, and change that password straight away with `passwd` — the same default opens the portal, and the board's access point when you turn it on. A device port without a filesystem keeps no user accounts, so it goes straight to the prompt.
6. **Put it on your WiFi** (boards with a radio). At the shell:
   ```
   net connsta,<your-ssid>,<your-password>
   net ip
   ```
   `net ip` shows the address your router gave it, and the boot log names it on the network as **`pdi-<xxxxxx>.local`**. Until the board has joined a network it keeps retrying; once it has joined, losing the network for five minutes restarts it to recover. The board's own access point is off unless you turn it on with `net enap` or in the portal's WiFi page (`net disap` turns it off again).
7. **Reach it from your computer.**
   ```
   ssh pdiStack@pdi-<xxxxxx>.local          # or: telnet pdi-<xxxxxx>.local
   scp -s notes.txt pdiStack@pdi-<xxxxxx>.local:/notes.txt
   ```
   The **web portal** is at `http://<board-address>`. With the access point turned on (`net enap`, or the portal's WiFi page), you can also join the board's own network **`pdiStack`** (password `pdiStack@123`) and open **http://192.168.0.1**. On a device built with HTTPS, the portal moves to **HTTPS** once the device has made its certificate, which it does after joining your network: `http://` then forwards to `https://`, and the browser asks you to accept the board's self-signed certificate the first time.

Clone-based installs, PlatformIO, and what the setup script does are in [Build & Toolchain](doc/build.md).

### Device Ports

| Device port | Board package version | What it runs | Details |
|---|---|---|---|
| esp32 | 3.3.3 | the full stack, portal over HTTPS | [devices/esp32](devices/esp32/README.md) |
| esp8266 | 3.1.2 | the full stack, portal over HTTP | [devices/esp8266](devices/esp8266/README.md) |
| arduinomega | 1.8.6 | the shell over serial, GPIO, time and settings; no network, no filesystem; not yet verified fully | [devices/arduinomega](devices/arduinomega/README.md) |

Each port's README holds everything particular to it: board settings, size, the pin map, default bus pins, and what the port can and cannot carry.

## Your First Ten Minutes

Logged in over serial, this is a short tour of what is on the device. The output shown is from one of the test devices.

**What is this, and what is running?**
```
pdiStack@6832150:(/): uname -a
PDIStack pdi-15d3ec x.y.z-uEOS 1.1 <chip>
pdiStack@6832150:(/): service list
SERVICE        STATE     ENABLED  TASKS R/S/Z
Time           active    yes      1     1/0/0
WiFi           active    yes      1     1/0/0
HTTPServer     active    yes      0     0/0/0
SSH            active    yes      1     1/0/0
...
```
`help` lists every command with its usage line; [the command inventory](doc/shell.md#78-built-in-command-inventory) explains each one, and a short table under it shows the few whose arguments work differently from what you might expect.

**Where is it on the network?**
```
pdiStack@6832150:(/): net ip
station :
         ssid      - MyWifi
         ip        - 192.168.1.42
access point : off
```
The access point is off by default; turn it on with `net enap` or in the portal, and `net ip` then lists its ssid, address and bssid. A station turned off with `net dissta` shows as `station : off`.

**Look around the filesystem.** It is one tree, with live system state under `/proc` and `/sys`:
```
pdiStack@6832150:(/): ls /
pdiStack@6832150:(/): df
pdiStack@6832150:(/): cat /proc/meminfo
MemFree:      191564 B
MemMaxBlock:  110580 B
pdiStack@6832150:(/): ps | grep SSH
```

**Drive a pin.** Pins are files. Give a pin a mode first, then a value — mode `1` is digital write, `3` blinks at the value's interval in ms:
```
echo 1 > /sys/class/gpio/4/mode
echo 1 > /sys/class/gpio/4/value
echo 3 > /sys/class/gpio/4/mode
echo 500 > /sys/class/gpio/4/value
```
The number is the framework's pin, not the chip's GPIO number; your device port's README maps each number to the GPIO it drives.

**Keep a note, edit it, copy it off.**
```
echo first line > /notes.txt
fedit /notes.txt                 # Esc, then !w to save
```
and from your computer: `scp -s pdiStack@pdi-<xxxxxx>.local:/notes.txt .` Files of any size move the same way, to the flash or a mounted SD card, while the shell and the portal keep answering; the speed follows the board ([§7.10](doc/shell.md#710-sftp-and-scp-file-transfer)).

**Run something on a schedule.** Add a line to `/etc/crontab` and cron runs it every minute once the board has the time from the internet:
```
echo '* * * * * echo tick >> /tmp/ticks' >> /etc/crontab
```

**Add a user.** As `pdiStack`, which is root:
```
useradd u=alice p=<her-password>
su alice
```

Then open the portal in a browser for the same things with switches and forms, and look at the [examples](doc/examples.md): driving pins, files and an SD card from a sketch, sending a mail, adding your own command, page, settings table or service, and three small complete devices — a sensor logger, a relay switched from the shell, the portal and MQTT, and a board that checks its own memory and flash from a cron job.

## What You Can Do With It

**Log in to your board like a server.** Open a serial monitor, or `ssh` in, or `telnet` in — you get the same login prompt and the same 80+ commands either way. `ls`, `cat`, `grep`, `ps`, `top`, `kill`, `df`, `chmod`, `ping`, `wget` and the rest all behave the way you expect, with tab completion, command history, an in-place file editor and Ctrl+C. Commands pipe into each other and redirect to files, so `ps | grep ssh` and `cat /proc/meminfo > /tmp/mem.txt` do exactly what they look like.

**Run it from a browser.** The device serves its own web portal: a live dashboard, a settings page for each service, GPIO switches, a file browser, MQTT and email testers, and firmware upload. Users sign in with their own accounts and see only what their permissions allow — the same rules the shell uses. It works on a phone and follows your light or dark theme.

**A real filesystem, with real users.** Files live on flash and survive reboots. `/proc` shows live memory, running tasks and network state. `/sys` exposes GPIO pins and network interfaces as files. `/tmp` lives in RAM. Every file has an owner and permission bits, so two people logged in at once genuinely see different things — `/etc/shadow` is readable by root and nobody else, and it means it.

**Control your hardware from anywhere.** Pins are files, so `echo 1 > /sys/class/gpio/5/mode` and then `echo 1 > /sys/class/gpio/5/value` turns one on from any terminal. The portal gives you switches for them. MQTT and HTTP reach them from across the internet, and a pin crossing a threshold can fire off an email or call a web endpoint on its own.

**Get it on the network, and find it again.** Give it your WiFi once over the serial cable with `net connsta`, and it remembers it — up to three networks, tried by priority — the order you added them unless you set it on the portal's WiFi page (`net liststa`, `net delsta`), and `net swchsta,<ssid>` moves it to another one it already knows without the password. After that the device announces itself as `pdi-<id>.local`, so you reach it by name instead of hunting for an IP address — it shows up in your router, in `avahi-browse`, and in Finder.

**Update it without plugging it in.** Push new firmware over WiFi from the portal, or from a file already on the device. No cable, no reflash, no losing your settings.

**Give it jobs to do.** Schedule a function to run every few seconds, once after a delay, or continuously on its own stack. Write shell scripts with `if`, `while`, `for` and variables and run them with `source`. Put ordinary cron lines in `/etc/crontab` for anything that should happen at a particular time. `/etc/rc.local` runs at boot, so a device can bring itself back up exactly as you left it.

**Settings you can read, not reflash.** WiFi, MQTT, OTA and email keep their configuration in plain text files under `/etc` that you can open, edit, copy off over SFTP and compare between two devices. Change a setting and restart the service — no rebuild.

**Secrets stay secret.** Login passwords are kept only as salted hashes, the credentials in the configuration store are sealed with a key the shell and sftp cannot reach, and the SSH and HTTPS private keys are files only root can read, and a line that carries a password — login, useradd, passwd, su or net connsta with one — is never kept in the shell history; taking the chip's flash itself is not covered. SSH uses real host keys, HTTPS is available where the board can support it, and every log line can be shipped to a remote collector as well as kept on disk.

**Spend less power.** Pick a profile — performance, balanced or power-saver — set the clock, the radio's power saving and its transmit power, or put the board to sleep for a time, from the shell with `power` or from `/etc/power/power.conf`. The balanced profile it starts on runs the board exactly as before.

**Try the whole thing on your laptop.** The same code builds as a normal program on your computer — you can `ssh` into it, copy files to it and open its portal in a browser, all without a board plugged in. That is how the test suite checks every change before hardware is involved.

## What's Inside

**20 services** — Time, Cron, WiFi, Web server, MQTT, OTA, SSH, Telnet, Email, GPIO, Serial, Shell, Database, User store, Login, mDNS, Syslog, Factory reset, Power, Device-IoT.

`service list` shows what is running, and `service start`, `stop`, `restart`, `enable` and `disable` do what they say. Stopping the SSH service really gives up port 22 rather than parking it, and the system won't let you stop the service carrying the session you are typing into.
Per-service reference in [§6 Service Providers](doc/services.md#6-service-providers).

**Things the services are built on**, rather than services themselves — TLS/HTTPS, SFTP and scp, link-layer mesh.

**80+ shell commands** — the full list is in [§7.8 Built-in command inventory](doc/shell.md#78-built-in-command-inventory).

**Storage** — one filesystem tree covering flash, `/proc`, `/sys`, `/dev` and `/tmp`, with owners, permissions and access control for several users. An SD card is partitioned, formatted FAT or littlefs and mounted with `sfdisk`, `mkfs`, `wipefs` and `mount`, and `/etc/fstab` mounts it whenever it is put in.
Details in [§6.2.12](doc/services.md#6212-storage-interface-init-no-provider).

**Building blocks** — task scheduler, event bus, queues, string and conversion helpers, crypto, and a compact C++ standard library for boards that ship without one.
Full inventory in [§15 Utility Library](doc/utility.md#15-utility-library).

**POSIX API** — a layer (`ENABLE_POSIX_API`, on with program loading) so code written to the POSIX API runs on the framework: files, directories, streams, sockets, `poll`, threads, mutexes, semaphores and message queues, each a thin wrapper over the framework's own services. It is also the API a loaded program calls. After changing a `pdi_*.h` header, run `python3 scripts/gen_program_exports.py` to write the table programs find the calls in and the header programs include. Details in [§19 POSIX API Layer](doc/posix.md#19-posix-api-layer).

**Extras** — GPIO events over MQTT/HTTP/email, and NAT plus peer-to-peer mesh networking where the radio supports them ([§2.4.1](doc/build.md#241-nat-and-mesh)).

## A Peek at the Terminal and Web UI

<table>
  <tr>
    <td width="50%"><img src="https://github.com/Suraj151/pdi-framework/blob/master/doc/terminal-boot.png" width="100%"></td>
    <td width="50%"><img src="https://github.com/Suraj151/pdi-framework/blob/master/doc/terminal-ls-1.png" width="100%"></td>
  </tr>
  <tr>
    <td width="50%"><img src="https://github.com/Suraj151/pdi-framework/blob/master/doc/terminal-ps-1.png" width="100%"></td>
    <td width="50%"><img src="https://github.com/Suraj151/pdi-framework/blob/master/doc/terminal-service.png" width="100%"></td>
  </tr>
  <tr>
    <td width="50%"><img src="https://github.com/Suraj151/pdi-framework/blob/master/doc/terminal-usradd-1.png" width="100%"></td>
    <td width="50%"><img src="https://github.com/Suraj151/pdi-framework/blob/master/doc/terminal-ssh.png" width="100%"></td>
  </tr>
  <tr>
    <td width="50%"><img src="https://github.com/Suraj151/pdi-framework/blob/master/doc/terminal-net-1.png" width="100%"></td>
    <td width="50%"><img src="https://github.com/Suraj151/pdi-framework/blob/master/doc/terminal-help-1.png" width="100%"></td>
  </tr>
  <tr>
    <td width="50%"><img src="https://github.com/Suraj151/pdi-framework/blob/master/doc/portal_home_menu.png" width="100%"></td>
    <td width="50%"><img src="https://github.com/Suraj151/pdi-framework/blob/master/doc/gpio-control-menu.png" width="100%"></td>
  </tr>
  <tr>
    <td width="50%"><img src="https://github.com/Suraj151/pdi-framework/blob/master/doc/mqtt-submenu.png" width="100%"></td>
    <td width="50%"><img src="https://github.com/Suraj151/pdi-framework/blob/master/doc/storage-home.png" width="100%"></td>
  </tr>
  <tr>
    <td ><img src="https://github.com/Suraj151/pdi-framework/blob/master/doc/dashboard.png" width="100%"></td>
  </tr>
</table>

## Documentation

The reference is in [doc/](doc/), one page per part of the framework:

| Page | What it covers |
|---|---|
| [Architecture](doc/architecture.md) | the layered model, ports and adapters, how a boot runs |
| [Build & Toolchain](doc/build.md) | installing, switching device ports, PlatformIO, the setup scripts, vendored code |
| [Configuration](doc/configuration.md) | every `ENABLE_*` flag, what depends on it, `/etc` config files |
| [Task Scheduler](doc/scheduler.md) | the three task modes, the policies, and how to choose |
| [Database](doc/database.md) | the record store, storage and eeprom tiers, adding a table |
| [Services](doc/services.md) | each service: how it starts, its shell and web surface, its events; devices and storage |
| [Shell](doc/shell.md) | every command, pipes, variables, scripts, cron, SSH and SFTP, adding a command |
| [Web Server](doc/web-server.md) | requests, routes, pages, HTTPS, adding a page |
| [Logger](doc/logger.md) | levels, console and syslog, what ships switched off |
| [Transports](doc/transports.md) | the HTTP, MQTT and SMTP clients |
| [Examples](doc/examples.md) | what each bundled sketch shows, and in which order to read them |
| [Memory & Performance](doc/memory-performance.md) | flash and RAM per feature, what to switch off |
| [Portable Interfaces](doc/interfaces.md) | the interfaces every board adapter implements |
| [Porting](doc/porting.md) | adding a new board |
| [Utility Library](doc/utility.md) | event bus, strings, the embedded STL, crypto |
| [Extending](doc/extending.md) | adding services, commands, pages and tables |
| [Testing](doc/testing.md) | the test tiers, running them, adding a test |
| [POSIX API Layer](doc/posix.md) | the POSIX calls: files, sockets, threads, programs and how they behave on a board |
| [Troubleshooting & FAQ](doc/troubleshooting.md) | common problems and their fixes |

What is particular to one device — its board settings, pins, size and what it can carry — is in that device port's README, linked from [Device Ports](#device-ports).

## License

Apache License 2.0 — see [LICENSE](LICENSE). Use it in open or closed projects; keep the [NOTICE](NOTICE) with what you ship. Issues and questions: <https://github.com/Suraj151/pdi-framework/issues>.
