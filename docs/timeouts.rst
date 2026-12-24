.. Copyright (c) 2026 RBR Ltd.
.. SPDX-License-Identifier: Apache-2.0

Timeouts
========

Four times decide how long a call to libRBR can take:

.. list-table::
   :header-rows: 1
   :widths: 25 45 30

   * - Time
     - What it does
     - Who sets it
   * - Instrument sleep
     - After 10 seconds of silence, the instrument must be woken
     - Nobody: libRBR handles it
   * - Command timeout
     - The longest wait for a reply
     - You, in ``RBRGen3_open()`` or ``RBRGen4_open()``
   * - Poll timeout (Gen4)
     - The longest wait for a polled sample or a warmup
     - You, or twice the command timeout
   * - Character timeout
     - The longest silence your read callback accepts
     - You, in the callback

Instrument Sleep
----------------

RBR instruments go to sleep after 10 seconds without input.
libRBR remembers when it last sent a command,
and wakes the instrument before the next one if necessary.
You have nothing to do.

Command Timeout
---------------

The command timeout is the longest time libRBR waits
for the reply to a command.
You give it to :c:func:`RBRGen3_open` or :c:func:`RBRGen4_open`,
and can change it with :c:func:`RBRGen3_setCommandTimeout`
or :c:func:`RBRGen4_setCommandTimeout`.

libRBR can check the time only between two calls of your read callback,
so a wait can last longer by the time one call takes.
It can also end sooner:
see "Character Timeout" below.

On Gen4, the timeout bounds the whole wait,
however many other lines arrive meanwhile.
There are two exceptions:

- **A download.**
  Once its data starts,
  the timeout bounds the silence since the last byte,
  not the whole transfer, which can take far longer than any command.
- **The busy indicator.**
  An instrument with ``settings busyindicator`` on
  sends a line holding a single period
  once a second while a command is still running.
  Each such line starts the wait again,
  so a slow command succeeds while the instrument says that it is busy.
  An instrument which never stops sending them holds the call.
  :ref:`gen4-timing` shows how to turn the indicator on.

Poll Timeout
------------

On Gen4, a polled sample comes only once the channels have powered up and settled,
which can take longer than any command.
So these functions wait for the *poll timeout* instead:
:c:func:`RBRGen4_poll`,
:c:func:`RBRGen4_pollChannels`,
:c:func:`RBRGen4_pollGroups`,
:c:func:`RBRGen4_warmup`,
:c:func:`RBRGen4_warmupChannels`
and :c:func:`RBRGen4_warmupGroups`.

:c:func:`RBRGen4_open` sets it to twice the command timeout.
Change it with :c:func:`RBRGen4_setPollTimeout`;
changing the command timeout later does not change it.
The busy indicator starts this wait again too.

Character Timeout
-----------------

libRBR does not read from your port: your read callback does.
How long it waits for a byte is up to you.
What it returns when none arrives decides who is in charge of the timeout:

- **On Gen4, a size of 0 with** ``RBRGEN4_SUCCESS`` means "nothing yet".
  The library calls again,
  until its own command or poll timeout has passed.
  Keep each call short, some milliseconds.
- ``RBRGEN4_TIMEOUT`` or ``RBRGEN3_TIMEOUT`` ends the wait at once,
  whatever the command or poll timeout.

On Gen3, always return ``RBRGEN3_TIMEOUT`` after a time of silence.
:c:func:`RBRGen3_readData` applies no timeout of its own while the data arrives,
so with a size of 0 a download which stalls would wait for ever.

The Gen4 POSIX examples take the first way.
The Gen3 ones return a timeout after a few seconds of silence,
so a command which takes longer than that fails there,
even with a longer command timeout.

.. _timeouts-after:

After a Timeout
---------------

A Gen4 function which returned ``RBRGEN4_TIMEOUT`` has given up,
but the instrument may still answer.
A later call can then take that late answer for its own.

**To be safe, call** :c:func:`RBRGen4_getId4` **until it succeeds**,
before the next command or poll.
Treat the link as lost after a few failed attempts:

.. code-block:: c

   RBRGen4Id4 id;
   RBRGen4Error err = RBRGEN4_TIMEOUT;
   for (int attempt = 0; attempt < 5 && err != RBRGEN4_SUCCESS; ++attempt) {
       err = RBRGen4_getId4(conn, &id);
   }

An attempt may time out while the instrument is still busy,
or return an error, which may be the late answer itself.
Once one succeeds,
the instrument has finished the earlier command,
and libRBR has read everything it sent before.
The instrument answers ``id4`` in every state.

If you know that the instrument has finished,
you can instead empty the receive buffer of your port
and call :c:func:`RBRGen4_resetResponseBuffer`.
Do both:
the late answer may already be in libRBR's response buffer.

Which Late Answers Are Skipped
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

libRBR recognises a reply because it starts with the words of the command,
up to the first parameter:
``group g_1``, or ``dataset delete d_1``.

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - A late…
     - What happens to it
   * - reply to another command, or to another object
     - It is skipped.
   * - reply to a command with the same words,
       such as a set of ``g_1`` before a get of ``g_1``
     - **The next such call takes it**,
       with the values the object had then.
   * - reply to a download from another offset
     - It is skipped, with its data.
       The wait for the right reply starts again.
   * - reply to a warmup
     - **The next warmup takes it**, whatever its channels,
       and returns before they have settled.
       The next poll waits for them instead.
   * - polled sample
     - **The next poll takes it.**
       Any other call skips it,
       or passes it to your sample callback if you gave one,
       with the label ``polling``.
   * - error or warning
     - **The next call takes it**, and returns ``RBRGEN4_HARDWARE_ERROR``.
