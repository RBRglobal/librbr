.. Copyright (c) 2026 RBR Ltd.
.. SPDX-License-Identifier: Apache-2.0

Getting Started with Gen4
=========================

This page takes you from nothing
to a first sample,
a first deployment
and a first download
with a Generation 4 (Gen4) instrument.
For a Gen3 instrument,
start from the ``examples/posixGen3`` examples;
to move an application from Gen3 to Gen4,
see :doc:`gen3-to-gen4`.

Two things to know before you plan your application:

- **libRBR cannot decode Gen4 downloads yet.**
  It copies the stored data out of the instrument
  and checks each transfer,
  but you must interpret the bytes yourself.
  Polled and streamed samples *are* decoded for you.
- **Download the metadata too.**
  The metadata says which channels each sample holds,
  in which order
  and in which format.
  Without it,
  the downloaded data cannot be read.

What You Need
-------------

- A Gen4 instrument which implements Gen4 command API 3.2.
- A link to it: USB, or a serial port.
  Over a serial port,
  open yours at the baud rate the instrument is set to.
- libRBR, built with the Gen4 API.
  It is built by default;
  see "Building" in the :doc:`readme <index>`.

One header declares the whole Gen4 API:

.. code-block:: c

   #include "RBRGen4Commands.h"

The Four Callbacks
------------------

libRBR does no input or output of its own.
You give it four functions,
and it calls them when it needs the outside world.
Each returns ``RBRGEN4_SUCCESS``,
or ``RBRGEN4_CALLBACK_ERROR`` for a fault it cannot recover from.

:c:type:`time <RBRGen4TimeCallback>`
   Gives the time in milliseconds.
   Any starting point will do,
   but the time must be positive and must never go back.
   Every timeout is measured with this clock,
   so a clock which stands still disables them all.

:c:type:`sleep <RBRGen4SleepCallback>`
   Waits for the given number of milliseconds.

:c:type:`read <RBRGen4ReadCallback>`
   Waits for data from the instrument,
   writes what has arrived to ``data``,
   and sets ``size`` to the number of bytes written.
   It need not fill the buffer: one byte is enough.
   When nothing arrives for a short time,
   it returns ``RBRGEN4_SUCCESS`` with a size of 0,
   and libRBR calls it again until libRBR's own timeout has passed.
   (It can return ``RBRGEN4_TIMEOUT`` instead,
   which ends the wait at once:
   see :doc:`timeouts`.)

:c:type:`write <RBRGen4WriteCallback>`
   Sends all ``size`` bytes of ``data``,
   and returns once they are sent.

A fifth callback, ``sample``, is optional.
It receives the samples the instrument streams;
you do not need it to poll.

The Two Buffers
---------------

libRBR never allocates memory,
so you also give it two buffers:
one in which it builds a command,
and one in which it receives a reply.
``RBRGEN4_COMMAND_BUFFER_DEFAULT`` (256 bytes)
and ``RBRGEN4_RESPONSE_BUFFER_DEFAULT`` (1024 bytes)
are enough for this page.
:ref:`gen4-buffers` says when you need more.
Both must exist for as long as the connection is open.

A First Poll
------------

A *poll* asks the instrument for one sample now.
It changes nothing on the instrument,
stores nothing in its memory,
and works whether or not the instrument is recording,
so it is a safe first test.

This program opens an instrument,
reads the labels of its channels,
polls every channel,
and prints the readings.
Replace the four ``board…`` functions with your own:

.. code-block:: c

   #include <inttypes.h>
   #include <stdbool.h>
   #include <stdio.h>

   #include "RBRGen4Commands.h"

   /* The most channels this program expects. */
   #define CHANNELS_MAX 16

   /* Write these four for your board. */
   int64_t boardMillis(void);
   void boardSleep(int64_t milliseconds);
   /* Returns the number of bytes read, 0 when none arrives for a few
    * milliseconds, or a negative number on a fault. */
   int32_t boardRead(void *data, int32_t size);
   /* Returns false on a fault. */
   bool boardWrite(const void *data, int32_t size);

   static RBRGen4Error timeCallback(const RBRGen4 *conn, RBRGen4DateTime *time)
   {
       (void) conn;
       *time = boardMillis();
       return RBRGEN4_SUCCESS;
   }

   static RBRGen4Error sleepCallback(const RBRGen4 *conn, RBRGen4DateTime time)
   {
       (void) conn;
       boardSleep(time);
       return RBRGEN4_SUCCESS;
   }

   static RBRGen4Error readCallback(const RBRGen4 *conn, void *data, int32_t *size)
   {
       (void) conn;
       int32_t length = boardRead(data, *size);
       if (length < 0) {
           return RBRGEN4_CALLBACK_ERROR;
       }
       *size = length;
       return RBRGEN4_SUCCESS;
   }

   static RBRGen4Error writeCallback(const RBRGen4 *conn, const void *const data, int32_t size)
   {
       (void) conn;
       return boardWrite(data, size) ? RBRGEN4_SUCCESS : RBRGEN4_CALLBACK_ERROR;
   }

   RBRGen4Error firstPoll(void)
   {
       static uint8_t command[RBRGEN4_COMMAND_BUFFER_DEFAULT];
       static uint8_t response[RBRGEN4_RESPONSE_BUFFER_DEFAULT];
       const RBRGen4Environment environment = {
           .time = timeCallback,
           .sleep = sleepCallback,
           .read = readCallback,
           .write = writeCallback,
           .command = command,
           .commandCapacity = sizeof(command),
           .response = response,
           .responseCapacity = sizeof(response),
       };

       /* Wait up to 5 seconds for each reply. */
       static RBRGen4 conn;
       RBRGen4Error err = RBRGen4_open(&conn, &environment, 5000, NULL);
       if (err != RBRGEN4_SUCCESS) {
           printf("open: %s\n", RBRGen4Error_name(err));
           return err;
       }

       static RBRGen4Channel channels[CHANNELS_MAX];
       RBRGen4ChannelPool pool = {.size = CHANNELS_MAX, .pool = channels};
       err = RBRGen4_getChannelPool(&conn, &pool);

       static double readings[CHANNELS_MAX];
       RBRGen4Sample sample = {.readings = readings, .size = CHANNELS_MAX};
       if (err == RBRGEN4_SUCCESS) {
           err = RBRGen4_poll(&conn, true, &sample);
       }

       if (err != RBRGEN4_SUCCESS) {
           printf("poll: %s\n", RBRGen4Error_name(err));
       } else {
           for (int32_t i = 0; i < sample.channelCount && i < pool.len; ++i) {
               if (RBRGen4Reading_isError(readings[i])) {
                   printf("%s: error %d\n", channels[i].label,
                          (int) RBRGen4Reading_getError(readings[i]));
               } else {
                   printf("%s: %f\n", channels[i].label, readings[i]);
               }
           }
       }

       RBRGen4_close(&conn);
       return err;
   }

With a three-channel instrument, it prints something like:

.. code-block:: text

   temperature_00: 18.174513
   pressure_00: 12.705297
   conductivity_00: 38.667114

A few points on the code:

- A *channel* is one quantity the instrument measures or computes,
  and its *label*, such as ``temperature_00``, is its name in every command.
  A poll of every channel reports them in the order of the channel list.
- :c:func:`RBRGen4_getChannelPool` fills in the labels alone.
  :c:func:`RBRGen4_getChannel` reads the rest of a channel,
  such as its units.
- The second argument of :c:func:`RBRGen4_poll` asks for a polled sample,
  not one the instrument happens to stream at that moment.
- A reading the instrument could not take is not a number,
  and carries an error code.
  Test for it with :c:func:`RBRGen4Reading_isError`
  before you use the value.
- libRBR itself needs no floating-point ``printf()``,
  but this program's ``%f`` does.
  Many embedded C libraries leave it out by default:
  see :doc:`porting`.

If it fails:

``unsupported`` from :c:func:`RBRGen4_open`
   Nothing answered,
   or what answered is not a Gen4 instrument.
   Check the port, the wiring and the baud rate first.

``unsupported`` from :c:func:`RBRGen4_poll`
   The instrument's output format leaves out the schedule label,
   by which a polled sample is recognised.
   Pass ``false`` as the second argument
   if the instrument does not stream over this link.

``timeout`` from :c:func:`RBRGen4_poll`
   The channels took longer to power up and settle
   than the poll timeout allows,
   which is twice the time you gave :c:func:`RBRGen4_open`.
   Raise it with :c:func:`RBRGen4_setPollTimeout`.
   An instrument with a ``bytes128`` channel gives the same error:
   see :ref:`gen4-samples`.

``truncated``
   The instrument has more than ``CHANNELS_MAX`` channels.

``examples/posixGen4/posix-poll.c`` is the same idea as a complete program
for Linux, macOS and Cygwin,
and also polls a chosen list of channels.

A First Deployment
------------------

In a *deployment*,
the instrument samples on its own,
and stores or streams the samples,
until you end it.
You describe what to sample in objects which you create on the instrument.
Each has a label of your choice,
and lists the labels of the ones below it:

.. list-table::
   :header-rows: 1
   :widths: 20 45 35

   * - Object
     - What it says
     - Written with
   * - Configuration
     - Which schedules run together.
       You enable the instrument with one configuration.
     - :c:func:`RBRGen4_setConfig`
   * - Schedule
     - Which groups are sampled,
       and whether the samples are stored, streamed or both.
     - :c:func:`RBRGen4_setSchedule`
   * - Sub-schedule
     - When and how often a schedule samples.
       A schedule runs its sub-schedules in turn.
     - :c:func:`RBRGen4_setSubschedule`
   * - Group
     - Which channels are sampled together.
     - :c:func:`RBRGen4_setGroup`

To start a deployment,
work from the bottom of that table to the top:

#. **Check what you are talking to.**
   libRBR does not check the version of the command API.
   :c:func:`RBRGen4_getId4` reads it into ``apiVersion``:
   it must be 3.2, or a later 3.x.
#. **Disable the instrument** with :c:func:`RBRGen4_disable`.
   Nothing below can be changed while a deployment is enabled.
   If none is,
   the instrument answers with a warning (435),
   which libRBR returns as ``RBRGEN4_HARDWARE_ERROR``.
   Read its number with :c:func:`RBRGen4_getLastHardwareError`
   and carry on.
#. **Set the clock** with :c:func:`RBRGen4_setClock`.
   Every stored sample carries its time.
#. **Create a group**, a **sub-schedule**, a **schedule** and a **configuration**.
   Do the same for each:
   create it by its label,
   read it back to get the instrument's defaults,
   change what you need,
   and write it.
   :ref:`gen4-not-set` explains why you read it first.
   For one sample a second until the deployment ends,
   a sub-schedule needs no change at all:
   that is what a new one does.
#. **Say when to start** with :c:func:`RBRGen4_setDeployment`:
   at once (``RBRGEN4_DEPLOYMENT_GATE_OFF``)
   or at a given time (``RBRGEN4_DEPLOYMENT_GATE_TIME``).
#. **Check the result** with :c:func:`RBRGen4_verify`.
   It makes every check that enabling makes,
   and changes nothing.
#. **Enable the instrument** with :c:func:`RBRGen4_enable`,
   giving a label for the *dataset*,
   which is where the instrument stores what this deployment records.
   The label must be new:
   an instrument keeps the datasets of several deployments.
   An instrument which has no storage takes ``NULL`` instead.

Once enabled, the instrument needs nothing more from you.
:c:func:`RBRGen4_getDeployment` reports whether it is sampling,
you can still poll it,
and :c:func:`RBRGen4_disable` ends the deployment and closes its dataset.

When a call returns ``RBRGEN4_HARDWARE_ERROR``,
the instrument refused the command.
:c:func:`RBRGen4_getLastHardwareErrorMessage` gives its own words,
which often name what it objected to.
For example,
creating an object whose label is taken gives error 120.

These examples in ``examples/posixGen4`` do all of this:

- ``posix-prepare`` sets the clock and the busy indicator before a deployment.
- ``posix-enable`` runs one deployment.
- ``posix-enable-multiconfig`` keeps two configurations on the instrument
  and switches between them.
- ``posix-disable`` ends a deployment.

.. warning::

   With ``--erase``, an example deletes the data already on the instrument.
   Download what you need first.

A First Download
----------------

A dataset holds,
for each schedule of the deployment,
its *data* (the samples)
and its *events* (what happened, and when),
and one block of *metadata* which describes them all.
You download each of these separately.

#. **Find the dataset.**
   :c:func:`RBRGen4_getDatasetPool` lists the labels.
   :c:func:`RBRGen4_getDataset` reads one dataset
   and lists the schedules it holds.
#. **Ask for the sizes** with :c:func:`RBRGen4_getDatasetMetaBlock`,
   :c:func:`RBRGen4_getDatasetScheduleDataBlock`
   and :c:func:`RBRGen4_getDatasetScheduleEventsBlock`.
#. **Download the metadata** with :c:func:`RBRGen4_downloadDatasetMeta`,
   and store it next to the data.
#. **Download the data** with :c:func:`RBRGen4_downloadDatasetScheduleData`,
   and the events with :c:func:`RBRGen4_downloadDatasetScheduleEvents`.

Each download call copies one piece into a buffer of yours,
from the offset you give.
Make the piece as small as your memory requires,
and add what you received to the offset for the next one:

.. code-block:: c

   uint8_t piece[512];
   RBRGen4DownloadData download = {
       .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES,
       .start = 0,
       .data = piece,
       .dataSize = sizeof(piece),
   };
   while (err == RBRGEN4_SUCCESS && download.start < block.byteCount) {
       download.count = sizeof(piece);
       err = RBRGen4_downloadDatasetScheduleData(&conn, &dataset, "sch_pt", &download);
       if (err == RBRGEN4_SUCCESS) {
           store(piece, download.byteCount);
           download.start += download.byteCount;
       }
   }

The instrument ends every piece with a checksum,
which libRBR verifies.
After ``RBRGEN4_CHECKSUM_ERROR`` or ``RBRGEN4_TIMEOUT``,
ask for the same offset again,
a limited number of times.

``examples/posixGen4/posix-download.c`` downloads the data and the metadata to files.
To decode them,
see "Metadata layout" and "Sample data storage format"
in the command reference at https://docs.rbr-global.com/.

Where to Go Next
----------------

- :doc:`gen4-guide` holds the rules of the Gen4 API:
  labels, buffer sizes, values which are not set, memory.
- :doc:`timeouts` says how long each call waits,
  and what to do after one times out.
- :doc:`introduction` explains the conventions both APIs share.
- ``examples/posixGen4/posix-stream.c`` receives samples as the instrument takes them,
  and ``posix-direction.c`` changes the sampling rate
  as the instrument rises and falls.
