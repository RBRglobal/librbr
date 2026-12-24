.. Copyright (c) 2026 RBR Ltd.
.. SPDX-License-Identifier: Apache-2.0

Porting
=======

libRBR is plain C99.
It needs no operating system and no hardware support:
the callbacks you write are the only link to your platform
(see "Callbacks" in the :doc:`introduction`).
This page lists what it expects of the compiler and the C library.

Both APIs work with small C libraries, newlib-nano included,
but **the Gen3 API needs a** ``printf()`` **which supports floating point**.

Processor and Compiler
----------------------

- **Little-endian.**
  The library assumes that the host is little-endian.
- **64-bit integers.**
  All dates and times are 64-bit signed integers,
  in milliseconds since 1970-01-01T00:00:00.000Z.
- **Short enums.**
  Bare-metal ARM compilers store an enum in as few bytes as it needs
  (``-fshort-enums``).
  Build the library and your application with the same setting,
  as it changes the size of structures.

The Gen4 sources compile without warnings
with GCC 14.3 for a Cortex-M4,
with all the warnings the ``Makefile`` turns on.
The Gen3 sources do not:
they give ``-Wtype-limits`` and ``-Wformat`` warnings there.
Leave out ``-Werror`` when you build them for such a target.

.. _porting-c-library:

The C Library
-------------

What each part of libRBR calls,
besides the memory and string functions of ``string.h``:

.. list-table::
   :header-rows: 1
   :widths: 25 75

   * - Part
     - Functions
   * - Gen4 API
     - ``snprintf``, ``vsnprintf``, ``sscanf``,
       ``strtod``, ``strtol``, ``strtoll``,
       ``mktime``, ``gmtime``, ``localeconv``
   * - Gen3 API
     - ``snprintf``, ``vsnprintf``, ``sscanf``,
       ``strtod``, ``atof``, ``strtol``, ``strtoul``, ``strtok``,
       ``mktime``, ``gmtime``
   * - Dynamic correction
     - ``expf``, ``powf``, ``sqrtf``

Small C libraries save space by leaving features out of ``printf()`` and ``scanf()``.

- **Neither API** needs 64-bit integers in either of them.
- **The Gen4 API** does not need floating point either.
- **The Gen3 API** needs floating point in ``printf()``
  to write a real value, such as a calibration or a setting.
  Without it, the command goes out with no value,
  and the instrument refuses it.
  Reading samples does not need it.

newlib-nano
~~~~~~~~~~~

Many STM32 projects use newlib-nano (``--specs=nano.specs``).

- The Gen4 API works with it, without any option.
- The Gen3 API needs the linker option ``-u _printf_float``,
  which brings back floating point in ``printf()``.

Zephyr
~~~~~~

Zephyr's default C library, picolibc, also leaves floating point out by default.
For the Gen3 API, set:

.. code-block:: cfg

   CONFIG_PICOLIBC_IO_FLOAT=y

``examples/zephyrGen3`` does this.
The Gen4 API does not need it.
Zephyr's *minimal* C library is not enough for either API:
it has no ``sscanf()``, ``strtod()`` or ``mktime()``.

Your Own Code
~~~~~~~~~~~~~

These needs are those of libRBR alone.
If your application prints a reading with ``%f``,
or a time with ``PRId64``,
your ``printf()`` needs the feature whichever API you use.

Memory Allocation
~~~~~~~~~~~~~~~~~

libRBR never calls ``malloc()``, ``calloc()``, ``realloc()`` or ``free()``.
Your C library may:
newlib allocates memory inside ``strtod()``,
and newlib-nano inside ``gmtime()`` and ``strtok()`` as well.
With either, leave some heap,
even if your own code uses none.

Threads
~~~~~~~

libRBR has no locks.
Use each connection from one thread at a time.
``gmtime()`` and ``strtok()`` can share their state between threads,
so where your C library does that,
let one thread at a time call libRBR at all.

Time and Locale
~~~~~~~~~~~~~~~

- The library converts dates with ``mktime()`` and ``gmtime()``.
  A 32-bit ``time_t`` cannot hold a date after 2038-01-19.
- It measures the offset of the local time zone once,
  at the first date it converts.
  Do not change the time zone after that.
- The Gen4 API reads and writes numbers with a period
  whatever the locale says.
  The Gen3 API follows ``LC_NUMERIC``:
  leave it at ``"C"``, as it is unless you call ``setlocale()``.
