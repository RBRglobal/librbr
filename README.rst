.. Copyright (c) 2026 RBR Ltd.
.. SPDX-License-Identifier: Apache-2.0

libRBR
======

libRBR is a C library for talking to RBR oceanographic instruments
from a microcontroller or a computer.
It turns each instrument command into a function with typed arguments,
wakes the instrument when it is asleep,
and parses its replies and samples.

It is plain C99,
never allocates memory,
and does no input or output of its own:
you give it a few functions which read, write and tell the time,
and it works over any link and on any platform.

For example,
this takes one sample of every channel of an instrument:

.. code-block:: c

   double readings[8];
   RBRGen4Sample sample = {.readings = readings, .size = 8};
   RBRGen4Error err = RBRGen4_poll(&conn, true, &sample);
   if (err == RBRGEN4_SUCCESS) {
       printf("%d readings, the first is %f\n", (int) sample.channelCount, readings[0]);
   }

You still need to know which commands to send.
The command references and the instrument documentation
are at https://docs.rbr-global.com/.

This project is maintained
`on GitHub <https://github.com/RBRglobal/librbr>`__.

Which API Is Yours?
-------------------

RBR has two generations of instruments in use,
with different command sets.
The library has one API for each, and both are built by default.
The two are independent:
use one, or both in the same program.

=================================  ==============  =====================
Your instrument                    Functions       Header
=================================  ==============  =====================
Generation 4 (Gen4)                ``RBRGen4…``    ``RBRGen4Commands.h``
Generation 3 (Gen3), and Logger2   ``RBRGen3…``    ``RBRGen3Commands.h``
=================================  ==============  =====================

If you do not know which you have,
the instrument reports its *firmware type*:
look for ``fwtype`` in the reply to its ``id`` command,
or run ``posix-detect`` in ``examples/posixMultiGen``.

Where to Start
--------------

**With a Gen4 instrument**,
read `Getting started with Gen4`_:
it goes from nothing to a first sample,
a first deployment and a first download.
Then keep the `Gen4 API guide`_ at hand.

**With a Gen3 instrument**,
read `the introduction`_
and start from an example in ``examples/posixGen3``:
``posix-fetch`` asks for one sample,
``posix-stream`` receives samples as they are taken,
and ``posix-parse-download`` downloads stored data
and decodes it with ``RBRGen3Parser.h``.

**To move an application from Gen3 to Gen4**,
read `Moving from Gen3 to Gen4`_.

.. note::

   libRBR does not decode the data you download from a Gen4 instrument yet.
   It decodes polled and streamed samples of both generations,
   and Gen3 downloads in the EasyParse format.

Supported Instruments
---------------------

=============  ==========  =======================  ==============================
Firmware type  Generation  Instrument               Supported versions
=============  ==========  =======================  ==============================
150            Gen4        Logger4, standard        Gen4 command API 3.2
130, 131       Gen4        RBRsolo⁴ and RBRduet⁴    Gen4 command API 3.2
206            Gen4        RBRcoda⁴ OpH             Gen4 command API 3.2
104            Gen3        Logger3, standard        Firmware 1.102 and later
202            Gen3        RBRtridente              Firmware 1.000 and later
203            Gen3        RBRquadrante             Firmware 1.000 and later
204            Gen3        Turbidity sensor         Firmware 1.000 and later
205            Gen3        Chlorophyll-a sensor     Firmware 1.001 and later
103            Gen3 API    Logger2, standard        Firmware 1.440
=============  ==========  =======================  ==============================

Later versions should work too:
RBR rarely changes a command in a way which breaks existing software.

**The Gen3 sensors, types 202 to 205, support part of the Gen3 API.**
They measure and send samples, but do not log.
`Gen3 sensors`_ says which functions work.

**Other types are accepted, but are not on this list.**
``RBRGen3_open()`` also opens types 100 to 102, 105 to 110 and 200,
as well as old firmware which reports no type.
Among them are the RBRcoda³ T.D (105 and 107),
the RBRcoda³ PAR (110) and the RBRcoda T.ODO (200).
Test your application on yours.
Every other type gives ``RBRGEN4_UNSUPPORTED`` or ``RBRGEN3_UNSUPPORTED``.

**libRBR does not check the Gen4 API version.**
``RBRGen4_getId4()`` reads it into ``RBRGen4Id4.apiVersion``:
check it before you change anything on an instrument.
For firmware which implements API 2.1, use libRBR 2.x.

The dynamic correction module improves the salinity computed on a moving profiler,
where the sensors respond at different speeds.
It works on samples of any generation.

Building
--------

You need GNU Make and a C99 compiler.
On Windows, see Windows_.
On a microcontroller,
`the documentation on porting`_ says what the library needs
of the compiler and the C library.
In short, both APIs work with newlib-nano,
and the Gen3 API then needs the linker option ``-u _printf_float``.

.. code-block:: sh

   git clone https://github.com/RBRglobal/librbr.git
   cd librbr
   make lib

This builds ``bin/libRBR.a``.
Other targets are:

========================  =====================================================
Command                   What it does
========================  =====================================================
``make GEN3=0 lib``       Builds the Gen4 API alone
``make GEN4=0 lib``       Builds the Gen3 API alone
``make tests``            Builds the library and runs its tests
``make docs``             Builds the documentation; needs
                          `Doxygen <https://www.doxygen.nl/>`__ and the
                          Python packages in ``docs/requirements.txt``
``make`` or ``make all``  Does all of this, the documentation included
========================  =====================================================

Run ``make clean`` when you change ``GEN3`` or ``GEN4``.

The Examples
~~~~~~~~~~~~

Most examples run on Linux, macOS and Cygwin.
Each directory has a readme which describes its programs:

- ``examples/posixGen4`` for Gen4 instruments
- ``examples/posixGen3`` for Gen3 instruments
- ``examples/posixMultiGen`` for programs which use both APIs
- ``examples/dynamicCorrection`` for the dynamic correction module
- ``examples/zephyrGen3`` for a Gen3 instrument on Zephyr

For example, to poll a Gen4 instrument,
which changes nothing on it:

.. code-block:: sh

   cd examples/posixGen4
   make
   # Change /dev/ttyACM0 to the port of your instrument
   ./posix-poll /dev/ttyACM0

Other examples change the configuration of the instrument,
and some can delete the data on it.
Read the readme before you run one,
and download what you need first.

One Gen3 example, ``posix-stream-sdl``,
needs the `SDL2 <https://www.libsdl.org/>`__ library.
To build the others without it, run ``make nosdl`` in ``examples/posixGen3``.

On Zephyr
~~~~~~~~~

The repository is a `Zephyr <https://zephyrproject.org/>`__ module.
Add it to the ``west.yml`` of your application:

.. code-block:: yaml

   manifest:
     projects:
       - name: librbr
         url: https://github.com/RBRglobal/librbr.git
         revision: v3.0.0
         path: modules/lib/librbr

Then choose what to build in ``prj.conf``:

====================================  ===========  ============================
Option                                Default      What it adds
====================================  ===========  ============================
``CONFIG_LIBRBR``                     ``n``        The library
``CONFIG_LIBRBR_GEN3``                ``y``        The Gen3 API
``CONFIG_LIBRBR_GEN4``                ``y``        The Gen4 API
``CONFIG_LIBRBR_DYNAMIC_CORRECTION``  ``n``        The dynamic correction module
====================================  ===========  ============================

The Gen3 API also needs ``CONFIG_PICOLIBC_IO_FLOAT=y``.
``examples/zephyrGen3`` is a complete application.

In Your Own Build
~~~~~~~~~~~~~~~~~

You can also compile the sources as part of your project.
Add ``src/RBRCommon.c``,
all of ``src/RBRGen4*.c`` or ``src/RBRGen3*.c``, or both,
and put ``include/`` on the include path.
Nothing needs to be configured.
A `Git submodule <https://git-scm.com/docs/git-submodule>`__
makes later updates easy.

Dynamic Correction Alone
~~~~~~~~~~~~~~~~~~~~~~~~

The dynamic correction module depends on nothing else in the library.
``make libdynamiccorrection`` builds ``bin/libRBRDynamicCorrection.a``.
To try it on the sample data provided:

.. code-block:: sh

   cd examples/dynamicCorrection
   make
   ./dynamicCorrection-example ../sampledata/dynamiccorrection-sample.csv

Using
-----

`The introduction`_ explains the conventions both APIs share:
how functions report errors,
who owns memory,
and why you read a structure before you write it.
`The documentation on timeouts`_ says how long a call can take,
and what to do when an instrument does not answer in time.

The full documentation, with a reference of every function,
is at https://librbr.readthedocs.io/en/stable/.
``make docs`` builds it into ``docs/_build/html/``.

Coming from libRBR 1.x?
~~~~~~~~~~~~~~~~~~~~~~~

libRBR 1.x supported Gen3 instruments and older.
Its API is the Gen3 API of today, with these changes,
which were made in version 2.0 and hold for 3.x:

- **Names.**
  Most names which started with ``RBRInstrument`` now start with ``RBRGen3``.
- **No dynamic allocation.**
  ``RBRGen3_open()`` and ``RBRGen3Parser_init()``
  no longer allocate the structure for you if you give none.
  The library does not use ``malloc()`` at all.
- **Your buffers.**
  You give the library its command and response buffers,
  and the arrays for things whose number depends on the instrument,
  such as its channels.
  They used to have a fixed size set when the library was compiled.

Contributing
------------

The library is primarily maintained by RBR
and development is directed by our needs
and the needs of our `OEM <https://rbr-global.com/products/oem>`__ customers.
However, we're happy to take contributions_ generally.

License
-------

This project is licensed under the terms
of the Apache License, Version 2.0;
see https://www.apache.org/licenses/LICENSE-2.0.

- The license is not “viral”.
  You can include it
  either as source
  or by linking against it,
  statically or dynamically,
  without affecting the licensing
  of your own code.
- You do not need to include RBR's copyright notice
  in your documentation,
  nor do you need to display it
  at program runtime.
  You must retain RBR's copyright notice
  in library source files.
- You are under no legal obligation
  to share your own modifications
  (although we would appreciate it
  if you did so).
- If you make changes to the source,
  in addition to retaining RBR's copyright notice,
  you must add a notice stating that you changed it.
  You may add your own copyright notices.

.. Links below are repository-relative; the Sphinx build (docs/) redefines them.

.. _Getting started with Gen4: docs/getting-started-gen4.rst
.. _Gen4 API guide: docs/gen4-guide.rst
.. _Moving from Gen3 to Gen4: docs/gen3-to-gen4.rst
.. _Gen3 sensors: docs/gen3-sensors.rst
.. _the introduction: docs/introduction.rst
.. _the documentation on timeouts: docs/timeouts.rst
.. _the documentation on porting: docs/porting.rst
.. _Windows: docs/windows.rst
.. _contributions: CONTRIBUTING.rst
