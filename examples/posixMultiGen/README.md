<!-- Copyright (c) 2026 RBR Ltd. -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# Examples using both instrument generations

For an application which talks to both Gen3 and Gen4 instruments.
They use the Gen3 (`RBRGen3…`) and Gen4 (`RBRGen4…`) APIs in one program,
so the library must be built with both, as it is by default.

## Building

Run `make` in this directory.
It builds the library first if necessary.
`make clean` removes what it built.

The serial port is opened at 115200 baud.
If your instrument uses another rate,
change it in `openSerialPort()`, in `posix-shared.c`.
Over USB, any rate works.

## The examples

Neither changes anything on an instrument.

| Example | Arguments | What it shows |
| ------- | --------- | ------------- |
| `posix-detect` | `<device>` | Finding out which generation an instrument is, and opening it with the matching API. |
| `posix-shared-buffers` | `<gen3-device> <gen4-device>` | Talking to two instruments in turn through one pair of buffers, to save memory. |

~~~{.sh}
$ ./posix-detect /dev/ttyACM0
$ ./posix-shared-buffers /dev/ttyACM0 /dev/ttyACM1
~~~

`posix-shared.c` has the callbacks for both APIs.
Mind one difference if you write your own:
when no data has arrived,
a Gen4 read callback returns success with a size of 0, and libRBR asks again;
a Gen3 one must wait, then return `RBRGEN3_TIMEOUT`.
