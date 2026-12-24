<!-- Copyright (c) 2026 RBR Ltd. -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# Gen4 POSIX examples

Programs which talk to an RBR Generation 4 instrument (L4, SL4 or SEN4)
over USB or a serial line,
from Linux, macOS or Cygwin.
The instrument's firmware must implement Gen4 command API 3.2, or a later 3.x.

## Where to start

1. Read `posix-poll.c`, the simplest example.
2. Read `posix-shared.c`,
   which shows how a program connects libRBR to a serial port:
   four callbacks, two buffers, and `RBRGen4_open()`.
   To port the examples to your platform, this is the file to change.
3. Read `posix-enable.c`,
   then `posix-configure.h` and `posix-configure.c`,
   which build the configuration it runs.

A first deployment, from an empty instrument to its data:

~~~{.sh}
$ ./posix-prepare /dev/ttyACM0
$ ./posix-enable /dev/ttyACM0
$ ./posix-disable /dev/ttyACM0
$ ./posix-download /dev/ttyACM0
~~~

## Building

Run `make` in this directory.
It builds the library first if necessary.
`make clean` removes what it built.

## Before you run them

* **Find the port.**
  On Linux, the instrument usually appears as `/dev/ttyACM0` over USB,
  and as `/dev/ttyUSB0` through a serial adapter.
  In Cygwin, COM6 is `/dev/ttyS5`.
* **Check the baud rate.**
  The examples use 115200 baud, the instrument's default.
  If yours is configured for another rate,
  change it in `openSerialPort()`, in `posix-shared.c`.
  Over USB, any rate works.
* **Check the channels.**
  Most examples measure `pressure_00` and `temperature_00`.
  `posix-poll` lists the channels your instrument has;
  change the labels at the top of an example to match.

## The examples

Each takes the instrument's port as its argument: `./posix-poll <device>`.
The last column says what is different on the instrument afterwards.

| Example | What it shows | What it changes |
| ------- | ------------- | --------------- |
| `posix-generation` | Identifying the instrument. | Nothing. |
| `posix-poll` | Asking for samples: of every channel, then of pressure and temperature only. | Nothing. Works during a deployment. |
| `posix-communications` | How the instrument is connected and powered, and putting it to sleep. | Nothing. It wakes at the next command, and a deployment goes on. |
| `posix-prepare` | What to do once before a deployment. | Sets the clock to the computer's UTC time and its offset from UTC to 0, and turns the busy indicator on. Needs a disabled instrument. |
| `posix-enable` | One deployment, which records pressure and temperature every second. | Creates a group, a sub-schedule, a schedule, a configuration and the dataset `ds_ascent`. **Leaves the instrument enabled and sampling.** See `--erase` below. |
| `posix-enable-multiconfig` | Two configurations, and how to switch from one to the other. | Creates both configurations, records with the first for ten seconds into `ds_ascent`, then with the second into `ds_park`. **Leaves the instrument enabled and sampling.** See `--erase` below. |
| `posix-disable` | Stopping a deployment. | Leaves the instrument disabled. The recorded data and the configuration stay. |
| `posix-stream` | Printing samples as the instrument streams them, until Ctrl-C. | Creates a configuration and the dataset `ds_stream`, in which nothing is stored. Leaves the instrument disabled. See `--erase` below. |
| `posix-download` | Downloading what `posix-enable` recorded, and the metadata which says how to read it. | Nothing. Writes two new files in the current directory: the samples, and the metadata of the dataset. Overwrites no file. |
| `posix-direction` | Sampling fast on the way up and slowly on the way down, with sub-schedules, notifiers and messages. | Nothing: it creates a configuration, has the instrument verify it, and deletes what it created. Needs a disabled instrument, which allows windowing and sampling at 16 Hz. |
| `posix-footprint` | How much memory the library's structures take. | Needs no instrument, and takes no argument. |

### `--erase`

`posix-enable`, `posix-enable-multiconfig` and `posix-stream`
need an empty instrument.
If it holds a dataset, a configuration, a schedule, a sub-schedule or a group,
they say what it holds, change nothing and stop.

To empty it first, add `--erase`:

~~~{.sh}
$ ./posix-enable /dev/ttyACM0 --erase
~~~

**This stops any deployment,
and deletes every dataset (all the recorded data),
configuration, schedule, sub-schedule and group on the instrument.**
Download what you want to keep first.

All three set the deployment gate to off,
so that sampling starts as soon as the instrument is enabled.

They also check, before they change anything,
that the instrument has the channels they measure
and that its clock is right.
If it is not, run `posix-prepare`.

## Contributing

The library is primarily maintained by RBR, and development is directed by our needs and the needs of our [OEM] customers.
However, we're happy to take [contributions] generally.

[OEM]: https://rbr-global.com/products/oem
[contributions]: ../../CONTRIBUTING.rst

## License

This project is licensed under the terms of the Apache License, Version 2.0;
see https://www.apache.org/licenses/LICENSE-2.0.

* The license is not “viral”.
  You can include it either as source or by linking against it, statically or dynamically, without affecting the licensing
  of your own code.
* You do not need to include RBR's copyright notice in your documentation, nor do you need to display it at program runtime.
  You must retain RBR's copyright notice in library source files.
* You are under no legal obligation to share your own modifications (although we would appreciate it if you did so).
* If you make changes to the source, in addition to retaining RBR's copyright notice,
  you must add a notice stating that you changed it.
  You may add your own copyright notices.
