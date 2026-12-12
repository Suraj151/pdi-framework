# Loadable programs

A loadable program is built apart from the firmware, copied to the device's filesystem and run with
`exec` from the shell, or started from code with `pdi_spawn` or `programSpawn`. It runs on a task of
its own, gets its arguments in `main(argc, argv)`, prints to the terminal of the one who started it,
and ends by returning from `main` or with `pdi_exit` from any depth; that value is its status.

A program calls the framework through the POSIX layer ([doc/posix.md](../doc/posix.md)). It includes
[include/pdi_program.h](include/pdi_program.h), which declares every `pdi_` call with its types and
values, and the device finds each call the program uses by name when it loads the program; a name the
device does not have stops the load. The calls carry a version: a program asks for
`pdi_abi_major_<major>` so a device of another major version refuses it, and a higher minor version
only adds calls. Without the POSIX layer a program still runs, with its arguments, the C library calls
the port's loader offers, and its return as its status. A program cannot open a socket.

## Layout

| Folder | Holds |
|---|---|
| `examples/<name>/main.c` | one program, written once in plain C for every port |
| `ports/<port>/` | how one device port's toolchain builds any example, and its README with the steps |

| Example | Shows |
|---|---|
| `hello_args` | the arguments a program gets, and its return as its status |
| `files` | a file written, read back and removed with `pdi_open`, `pdi_write`, `pdi_read`, `pdi_unlink` |
| `dirlist` | the names in a directory with `pdi_opendir` and `pdi_readdir` |
| `whoami` | the program's pid, the user it acts as (its starter's) and the device's time |
| `spawn_wait` | a program starting a copy of itself with `pdi_spawn`, the copy ending with `pdi_exit` from two calls deep, and `pdi_waitpid` reading its status |

## Running one

1. Build it with the steps in `ports/<port>/README.md`.
2. Copy it to the device, for example with sftp or the portal's upload, as `/apps/<name>.app.elf`.
3. Log in as root and run it:

```
exec /apps/hello_args.app.elf one two
```

## Adding an example

Make `examples/<name>/main.c` with `int main(int argc, char *argv[])`, include
`pdi_program.h` and refer to `pdi_abi_major_<major>` once. Every port folder builds it by name.

## Adding a port

A device port that loads programs gets `ports/<port>/`: a project for its toolchain that builds
`examples/<name>/main.c` into the image its loader takes, and a README with the toolchain's setup and
build steps.
