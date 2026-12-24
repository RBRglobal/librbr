.. Copyright (c) 2026 RBR Ltd.
.. SPDX-License-Identifier: Apache-2.0

Gen4 API Guide
==============

This page states the rules of the Gen4 API which apply across functions.
Read :doc:`getting-started-gen4` first if you are new to it.
Each function's own details are in the :doc:`API reference <api/gen4/index>`,
and the commands themselves in the command reference
at https://docs.rbr-global.com/.

.. contents::
   :local:
   :depth: 1

.. _gen4-labels:

Labels
------

Every object on a Gen4 instrument has a label:
channels, groups, schedules, sub-schedules, messages, notifiers,
configurations and datasets.

**Choose labels of up to 31 letters, digits and underscores.**
The instrument refuses a label which is one of its keywords,
or which starts with ``param_``.
It compares labels without regard to case.

libRBR checks a label before it sends anything,
because a stray character could turn one command into two.
It returns ``RBRGEN4_INVALID_PARAMETER_VALUE``, with nothing sent, for:

- The label of the object a function acts on:
  the one you read, write, create, delete, post, verify, enable or download.
  It is refused when it is ``NULL`` or empty,
  when it holds anything but letters, digits, ``_`` and ``-``,
  or when it is ``all`` in any case.
- A label or reference inside a value:
  an entry of a list,
  a sub-schedule's message or window reference,
  a notifier's reference or message,
  a cast detection reference
  (a *cast* is one descent or ascent through the water).
  It is refused when it holds a space,
  a control character
  or anything outside ASCII.
  An entry of a list is also refused when it is empty.
  An empty message or reference is not refused:
  it means "not set" (see below).
- A channel's units, by the same rule as an entry of a list.

libRBR passes on any other character,
and the instrument refuses a name it does not know.

``all`` is refused because the instrument takes it for every object:
``dataset delete all`` formats the storage.
To delete everything, call the ``RBRGen4_delete…All()`` function of that object.

.. _gen4-not-set:

Read, Change, Write
-------------------

Read an object before you write it,
even one you have just created:

.. code-block:: c

   RBRGen4Subschedule subschedule = {.label = "every_second"};
   err = RBRGen4_createSubschedule(&conn, subschedule.label);
   if (err == RBRGEN4_SUCCESS) {
       err = RBRGen4_getSubschedule(&conn, &subschedule, NULL, NULL);
   }
   if (err == RBRGEN4_SUCCESS) {
       subschedule.period = 1000;
       err = RBRGen4_setSubschedule(&conn, &subschedule, NULL, NULL);
   }

A structure full of zeros is not a new object.
A zeroed sub-schedule has a period of 0, which samples nothing,
and a zeroed schedule stores nothing.

Values Which Are Not Set
~~~~~~~~~~~~~~~~~~~~~~~~

The instrument reports a parameter which has no value as ``na`` or ``null``.
A getter then gives you:

- ``RBRGEN4_NOT_SET`` (-1) for an integer,
- NaN for a real number,
- an empty string for a label or a reference.

It gives the same for a parameter which does not apply,
such as the duration of a sub-schedule which does not end after a duration.

Some setters leave such values out of the command,
so the instrument keeps what it has,
and you can write an object back as you read it.
Others send every value.
This table lists each setter which leaves something out,
and the parameters it leaves out:

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Setter
     - Leaves out
   * - :c:func:`RBRGen4_setSchedule`
     - ``repeatCount`` when it is not set,
       or when ``repeat`` is not ``RBRGEN4_SCHEDULE_REPEAT_COUNT_VALUE``;
       ``storage`` when it is ``RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE``;
       each list given as ``NULL``.
   * - :c:func:`RBRGen4_setSubschedule`
     - Each value which is not set,
       or which does not apply to the chosen conditions and window;
       each list given as ``NULL``.
   * - :c:func:`RBRGen4_setMessage`
     - ``value`` when it is NaN, or when the message is not valued.
   * - :c:func:`RBRGen4_setNotifier`
     - ``reference`` and ``message`` when they are empty,
       ``value`` when it is NaN.
   * - :c:func:`RBRGen4_setCastDetectionSettings`
     - A threshold which is NaN, and ``refPeriod`` when it is not set.
       **It sends an empty reference as** ``null``, **which clears it.**
   * - :c:func:`RBRGen4_setSettings`
     - A setting which is ``RBRGEN4_SETTINGS_STATE_UNAVAILABLE``.
   * - :c:func:`RBRGen4_setCalibration`
     - ``dateTime`` when it is not set:
       the instrument then stamps the current time
       if a coefficient changes.
       Nothing else: a NaN is sent.
   * - :c:func:`RBRGen4_setDeployment`
     - ``startTime`` when ``gate`` is not ``RBRGEN4_DEPLOYMENT_GATE_TIME``.

:c:func:`RBRGen4_setParameters` leaves nothing out, not even a NaN.

An empty list is not a list left out:
it is sent as ``none``, and empties the instrument's list.

Clearing a Message or a Reference
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Because an empty string is left out,
:c:func:`RBRGen4_setSubschedule` and :c:func:`RBRGen4_setNotifier`
cannot clear a message or a reference.

You rarely need to.
A sub-schedule's message or reference has an effect
only with the condition or window which uses it,
so change that condition or window instead.

If you do need to,
delete the object and create it again.
Deleting a notifier changes nothing else.
Deleting a sub-schedule also removes it from every schedule which lists it,
so first read the lists of those schedules with :c:func:`RBRGen4_getSchedule`,
and write them back, in the same order,
once the sub-schedule exists again.

.. _gen4-refused-set:

When the Instrument Refuses a Set
---------------------------------

A set is one command.
If it does not fit the command buffer,
nothing is sent and the function returns ``RBRGEN4_COMMAND_TOO_LONG``.

If the instrument refuses a value,
**it has already applied the ones before it in the same command.**
After ``RBRGEN4_HARDWARE_ERROR`` from a setter,
read the object back before you rely on it.

libRBR needs the instrument to confirm each set,
which it does by default.
Leave ``RBRGen4Settings.confirmation`` on:
with it off, a set, a create or a delete takes effect,
but its function returns ``RBRGEN4_TIMEOUT``.

.. _gen4-buffers:

Sizing the Two Buffers
----------------------

The command buffer must hold the longest command you send,
its terminator, and one byte more.
``RBRGEN4_COMMAND_BUFFER_DEFAULT`` (256) is enough
to poll every channel, to download,
and to write objects with short labels and lists.

These can need more:

- **Sub-schedules.**
  :c:macro:`RBRGEN4_SUBSCHEDULE_COMMAND_MAX` (386) is the longest command
  :c:func:`RBRGen4_setSubschedule` sends before its lists.
  To hold any sub-schedule written without lists:

  .. code-block:: c

     uint8_t commandBuffer[RBRGEN4_SUBSCHEDULE_COMMAND_MAX + 1];

- **Anything with a long list:**
  schedules, groups, configurations,
  and polls and warmups of chosen channels or groups.
  A list of ``n`` labels takes up to ``32 * n - 1`` characters,
  and a list of ``n`` channel references up to ``44 * n - 1``,
  besides its key, such as ``grouplist=``.

The response buffer must hold the longest line the instrument sends you:

- a list of ``n`` labels, at up to 32 characters each,
  as every ``RBRGen4_get…Pool()`` function receives;
- a sample, at up to ``70 + 25 * n`` characters
  for ``n`` channels which are numbers;
- a sub-schedule, with its messages, its reference
  and the schedules which list it.

``RBRGEN4_RESPONSE_BUFFER_DEFAULT`` (1024) covers most instruments.
A line which does not fit gives ``RBRGEN4_RESPONSE_TOO_LONG``.
Downloads do not use this buffer:
they write straight to yours.

:c:func:`RBRGen4_setCommandBuffer` and :c:func:`RBRGen4_setResponseBuffer`
replace a buffer while the connection is open.
Two connections which you never use at the same time can share both buffers;
:c:type:`RBRGen4Environment` gives the rules,
and ``examples/posixMultiGen/posix-shared-buffers.c`` shows them.

.. _gen4-pools:

Pools
-----

The instrument calls each collection of objects a *pool*.
You give the ``RBRGen4_get…Pool()`` function an array of structures and its size:

.. code-block:: c

   RBRGen4Schedule schedules[4];
   RBRGen4SchedulePool pool = {.size = 4, .pool = schedules};
   err = RBRGen4_getSchedulePool(&conn, &pool);

- **A pool call fills in the labels alone.**
  Read the rest of an entry with its own getter,
  such as :c:func:`RBRGen4_getSchedule`.
  Until you do, the setters of schedules, sub-schedules, messages and notifiers
  refuse the entry with ``RBRGEN4_INVALID_PARAMETER_VALUE``.
- **How many objects fit on the instrument** differs between instruments,
  and can be few.
  The ``RBRGen4_get…MaxCount()`` functions report the limit,
  and the ``RBRGen4_get…Count()`` functions how many there are now.

.. _gen4-truncation:

When Something Does Not Fit
---------------------------

``RBRGEN4_TRUNCATED`` means that the command succeeded,
but your storage could not hold the whole answer.
What fits is stored. You get it when:

- a pool or a list has more entries than your array;
- a label or a reference is longer than its field;
- a polled sample has more readings than ``RBRGen4Sample.size``.

A streamed sample with too many readings is still delivered,
with ``RBRGen4Sample.readingsDropped`` set,
and :c:func:`RBRGen4_readSample` returns ``RBRGEN4_SUCCESS``.
Check that field in your sample callback.

.. _gen4-samples:

Samples
-------

**Declare every sample zero-initialised**, then give it its storage:

.. code-block:: c

   double readings[8];
   RBRGen4Sample sample = {.readings = readings, .size = 8};

The fields ``dataTypes``, ``bytes`` and ``bytesSize`` are reserved.
libRBR ignores them, but they must be zero.

**libRBR reads every value as a number.**
A ``double`` holds ``float32``, ``float64``, ``int32`` and ``enum`` values exactly.

**Channels of datatype** ``bytes128`` **are not supported in polled or streamed samples.**
Their value is a string of hexadecimal digits.
libRBR drops a line which holds one,
so a poll returns ``RBRGEN4_TIMEOUT``
and a streamed sample never arrives.
Worse, a value made only of decimal digits,
or of digits around one ``E``,
looks like a number and is read as one.
Keep these channels out of the ones you poll
and out of the groups you stream:
read a channel's datatype with :c:func:`RBRGen4_getChannel`,
and remember that :c:func:`RBRGen4_poll` polls every channel.

**A failed reading** is a NaN which carries an error code.
:c:func:`RBRGen4Reading_isError` finds it,
and :c:func:`RBRGen4Reading_getError` returns the code.
Test the ``double``, before you convert it to ``float``:
on some platforms the conversion loses the code.

**A line which fails its checksum is dropped**,
when the output format has one (``RBRGen4OutputFormat.crc``).
A poll then returns ``RBRGEN4_TIMEOUT``, not ``RBRGEN4_CHECKSUM_ERROR``.

.. _gen4-timing:

Slow Commands and Late Replies
------------------------------

Most commands are answered at once.
Some take seconds:
enabling an instrument,
deleting every dataset (which formats the storage),
and polling or warming up channels which need time to settle.
You can allow for them in two ways:

- **Give the command more time**
  with :c:func:`RBRGen4_setCommandTimeout`
  or :c:func:`RBRGen4_setPollTimeout`.
- **Turn on the busy indicator.**
  The instrument then sends a sign of life every second
  while a command runs,
  and libRBR waits for as long as the signs keep coming.
  It is off on a new instrument, and libRBR never changes it by itself:

  .. code-block:: c

     RBRGen4Settings settings;
     err = RBRGen4_getSettings(&conn, &settings);
     if (err == RBRGEN4_SUCCESS) {
         settings.busyIndicator = RBRGEN4_SETTINGS_STATE_ON;
         err = RBRGen4_setSettings(&conn, &settings);
     }

After a timeout, the instrument may still answer,
and a later call can take that answer for its own.
:doc:`timeouts` describes every timeout,
which late answers are skipped,
and how to resynchronise.

.. _gen4-memory:

Memory
------

libRBR allocates nothing:
every structure and buffer is yours.
These are the sizes in bytes on a Cortex-M4,
built with ``arm-zephyr-eabi-gcc`` 14.3.
The compiler and the target change them;
``examples/posixGen4/posix-footprint`` prints yours.

.. list-table::
   :header-rows: 1
   :widths: 60 20 20

   * - Structure
     - Bytes
     - 16 of them
   * - :c:type:`RBRGen4` (one per connection)
     - 208
     -
   * - Command and response buffers, at their default sizes
     - 1280
     -
   * - :c:type:`RBRGen4Sample`, and 8 more per reading
     - 72
     -
   * - :c:type:`RBRGen4Calibration`
     - 656
     -
   * - :c:type:`RBRGen4Subschedule`
     - 208
     - 3328
   * - :c:type:`RBRGen4Notifier`
     - 148
     - 2368
   * - :c:type:`RBRGen4Channel`
     - 80
     - 1280
   * - :c:type:`RBRGen4Schedule`
     - 48
     - 768
   * - :c:type:`RBRGen4Dataset`
     - 48
     - 768
   * - :c:type:`RBRGen4ChannelReference` (an entry of a channel list)
     - 44
     - 704
   * - :c:type:`RBRGen4Message`
     - 40
     - 640
   * - :c:type:`RBRGen4Group`, :c:type:`RBRGen4Config`,
       :c:type:`RBRGen4Label` (an entry of any other list)
     - 32
     - 512

If your application creates the objects it uses,
it knows their labels and needs no pool:
one structure of each kind, used for one object after another, is enough.
