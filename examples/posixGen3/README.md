<!-- Copyright (c) 2026 RBR Ltd. -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# libRBR POSIX examples

## Requirements

* Hardware:
  RBR L3 board stack,
  RS-232/RS-485/USB connection
  (~12V power supply required for RS-232/RS-485)
* Firmware: RBR firmware (1.135+ required for some dynamic correction examples)

> ℹ️ The file parsing examples do not require a connected device.

* Environment: GNU Make and a C99-compliant C compiler; this can be [Cygwin]

[Cygwin]: ../../docs/windows.rst

## Building

These examples link statically
against the libRBR library archives
(`libRBR.a` and `libRBRDynamicCorrection.a`)
built from the sources in the grandparent directory.
Before building any examples, ensure these have been built:

~~~{.sh}
$ pwd
$ /path/to/librbr/examples/posixGen3
$ make --directory=../../ lib libdynamiccorrection
make: Leaving directory '/path/to/librbr'
~~~

To build examples,
invoke one of two Make targets:

* To build all examples,
  invoke the default target, aka “all”:

  ~~~{.sh}
  $ make
  $ make all
  ~~~

* To build examples that do not depend on SDL,
  invoke the “nosdl” target:

  ~~~{.sh}
  $ make nosdl
  ~~~

## Tips

### Check the baud rate

By default, these examples attempt communication at 9600 baud.
If your instrument is configured to use 9600 baud, no change is necessary.
Otherwise, you'll need to modify
the `cfsetospeed(3)` call in `./posix-shared.c`.
For example, to use 115,200 baud:

~~~{.diff}
diff --git a/examples/posixGen3/posix-shared.c b/examples/posixGen3/posix-shared.c
index c50c366..8cb1b71 100644
--- a/examples/posixGen3/posix-shared.c
+++ b/examples/posixGen3/posix-shared.c
@@ -64,7 +64,7 @@ int openSerialFd(char *devicePath)
     /*important!!!
      change baudrate below if one is using 115200:
      */
-    cfsetospeed(&portSettings, B9600);
+    cfsetospeed(&portSettings, B115200);

     /* Input baud rate of 0 causes the output baud rate to be used. */
     cfsetispeed(&portSettings, B0);
~~~

### Confirm which port is in use

Windows COM ports are 1-based, while Cygwin ports are 0-based.
E.g., Cygwin exposes COM6 as /dev/ttyS5.

* To list all Windows COM ports, use the [mode] command.
* To list all Cygwin serial ports, run `ls /dev/ttyS*`.

[mode]: https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/mode

### How to clean the built files

The library and example build artifacts (`.a`, `.o`, and `.exe`)
can be removed by invoking the “clean” Make target
in the corresponding source directory:

~~~
$ make --directory=../../ clean
$ make clean
~~~

### Dynamic correction channel dependency

For `posix-stream-dynamiccorrection.c` example,
make sure these channels are ON:

* conductivity_00
* temperature_00
* pressure_00/seapressure_00
* conductivitycelltemperature_00

### Downloading from postprocessed data

For the `posix-parse-download-dataset.c` example,
when downloading from dataset 4,
ensure the number of channels expected by the example
matches the number of channels configured in the instrument.
For example, if we have configured five postprocessing channels
in the instrument:

~~~
>> postprocessing channels = mean(temperature_00_dyn_corr)|mean(pressure_00)|mean(salinity_00_dyn_corr)|mean(salinity_00)|mean(conductivitycelltemperature_00)
~~~

The example source must also expect five channels:

~~~{.c}
// posix-parse-download-dataset.c:
        // Important! This must match the postprocessing channels configured
        // in the instrument.
        enabledChannels = 5;
~~~

## Usage for each example

`<device>` is the instrument's port, such as `/dev/ttyUSB0`;
see above, “Confirm which port is in use”.

> ⚠️ An example which starts a deployment **erases the instrument's memory**,
> replaces its sampling mode, sampling period, deployment times and memory format
> (with EasyParse),
> and turns thresholding and twist activation off.
> The table says which do.

| Example | Arguments | What it does | What it changes on the instrument |
| ------- | --------- | ------------ | --------------------------------- |
| `posix-stream` | `<device>` | Prints samples as the instrument streams them. | Turns streaming on over the link in use. If the instrument is not logging, starts a deployment, which **erases its memory**. |
| `posix-stream-sdl` | `<device>` | Plots streamed samples in a window. Needs SDL 2. | As `posix-stream`. |
| `posix-stream-dynamiccorrection` | `<device>` | Applies the dynamic correction to streamed samples. See above, “Dynamic correction channel dependency”. | As `posix-stream`. |
| `posix-fetch` | `<device>` | Asks for one sample after another. | Turns streaming off over the link in use. |
| `posix-pauseresume` | `<device>` | Pauses a running deployment, then resumes it. | Turns streaming on over the link in use. |
| `posix-download` | `<device>` | Downloads the instrument's memory to `<serial number>.bin` in the current directory. Run again, it continues where the file ends. | Nothing. |
| `posix-download-wifi` | none | As `posix-download`, over the instrument's Wi-Fi. Join its network first, whose name is `RBR` and the serial number. | Nothing. |
| `posix-parse-download` | `<device>` | Starts a deployment, then downloads and prints its samples as they are recorded. | Turns streaming off. Always starts a new deployment, which **erases its memory**. |
| `posix-parse-download-dataset` | `<device> <dataset>` | Downloads and prints dataset 1 (the samples) or 4 (the post-processed data). See above, “Downloading from postprocessed data”. | Turns streaming off. |
| `posix-postprocessing` | `<device>` | Has the instrument summarise the last half-hour of its data: sample count, mean and standard deviation. Its data must be in the EasyParse format. | Replaces the post-processing configuration and its results. |
| `posix-parse-file` | `<file> <channels>` | Prints the samples of a file `posix-download` made from data in the EasyParse format, with that many channels. | Needs no instrument. |
| `posix-parse-file-dynamiccorrection` | `<file> <channels>` | Applies the dynamic correction to such a file. Its channels must be conductivity (mS/cm), temperature (°C), sea pressure (dbar) and conductivity cell temperature (°C), in that order. | Needs no instrument. |

To try the last one with the sample data:

~~~{.sh}
$ ./posix-parse-file-dynamiccorrection ../sampledata/dynamiccorrection-sample.bin 4
~~~

## Contributing

The library is primarily maintained by RBR
and development is directed by our needs
and the needs of our [OEM] customers.
However, we're happy to take [contributions] generally.

[OEM]: https://rbr-global.com/products/oem
[contributions]: ../../CONTRIBUTING.rst

## License

This project is licensed under the terms
of the Apache License, Version 2.0;
see https://www.apache.org/licenses/LICENSE-2.0.

* The license is not “viral”.
  You can include it
  either as source
  or by linking against it,
  statically or dynamically,
  without affecting the licensing
  of your own code.
* You do not need to include RBR's copyright notice
  in your documentation,
  nor do you need to display it
  at program runtime.
  You must retain RBR's copyright notice
  in library source files.
* You are under no legal obligation
  to share your own modifications
  (although we would appreciate it
  if you did so).
* If you make changes to the source,
  in addition to retaining RBR's copyright notice,
  you must add a notice stating that you changed it.
  You may add your own copyright notices.
