# Programs for the esp32 port

The esp32 port loads programs as relocatable ELF images, built with ESP-IDF and its `elf_loader`
component. This folder is one ESP-IDF project that builds any example in `../../examples`.

## Setup

ESP-IDF 6.0 with the esp32 target. With the installer's environment active (for an EIM install,
`source ~/.espressif/tools/activate_idf_v6.0.2.sh`), `idf.py --version` answers.

## Build

```bash
./build.sh                      # every example
./build.sh hello_args files     # the ones named
```

Each lands in `build/<name>/<name>.app.elf`. By hand, one example:

```bash
idf.py -B build/hello_args -DPDI_PROGRAM=hello_args set-target esp32
idf.py -B build/hello_args -DPDI_PROGRAM=hello_args elf
```

`main/idf_component.yml` pulls the `elf_loader` component; the first build fetches it.

## Run

```bash
sftp pdiStack@<device ip>
sftp> mkdir /apps
sftp> put build/hello_args/hello_args.app.elf /apps/hello_args.app.elf
```

Then from the device's shell, as root:

```
exec /apps/hello_args.app.elf one two
```

The program must call only names the firmware has: the `pdi_` calls of the POSIX layer and the C
library calls `elf_loader` exports. A call outside both stops the load, and the serial console names
it (`Can't find symbol <name>`). `snprintf` and `memcmp` are two the loader does not export. `build.sh`
checks each program's names against the firmware's lists after building it, and names any the firmware
does not have.
