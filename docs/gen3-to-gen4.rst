.. Copyright (c) 2026 RBR Ltd.
.. SPDX-License-Identifier: Apache-2.0

Moving from Gen3 to Gen4
========================

This page is for an application which talks to Gen3 instruments
through the ``RBRGen3…`` functions
and must now talk to Gen4 instruments.

A Gen4 instrument has a different command set,
so you use a second API, ``RBRGen4…``, not the same one with other settings.
Much of your code keeps its shape;
what changes most is how you describe sampling
and how you find stored data.
If you have not used the Gen4 API before,
read :doc:`getting-started-gen4` first.

.. contents::
   :local:
   :depth: 1

What Stays the Same
-------------------

- The connection structure,
  the four callbacks,
  the two buffers
  and the optional sample callback have the same shape.
  Only the prefix changes, but look again at your read callback.
  A Gen3 one returns a timeout when nothing arrives.
  On Gen4 that would also cut short a slow command or poll:
  return ``RBRGEN4_SUCCESS`` with a size of 0 instead
  (see "Character Timeout" in :doc:`timeouts`).
- Functions return an error,
  and hand results back through pointers.
- You read a structure, change it and write it back.
- The dynamic correction library works with samples of either generation.

One program can hold both APIs.
Call :c:func:`RBRGen3_open` first.
If it returns ``RBRGEN3_UNSUPPORTED``
and :c:func:`RBRGen3_getGeneration` says ``RBRCOMMON_LOGGER4``,
call :c:func:`RBRGen4_open`.
``examples/posixMultiGen/posix-detect.c`` does this.

What Changes
------------

Describing What to Sample
~~~~~~~~~~~~~~~~~~~~~~~~~

A Gen3 instrument has one set of sampling parameters.
You choose a mode and a period,
turn channels on or off,
and enable the instrument.

A Gen4 instrument has no modes, and its channels are never off.
You create objects on the instrument, each with a label:

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - Gen3
     - Gen4
   * - A channel, by its index
     - A channel, by its *label*, such as ``temperature_00``
   * - Channels turned on or off
     - A *group*: a list of channels to sample together
   * - The sampling mode, the period and the burst parameters
     - A *sub-schedule*: when to start and stop, how often to sample,
       and how to combine what is measured
   * - The one sampling program
     - A *schedule*: groups to sample, sub-schedules to run in turn,
       and where the samples go
   * - –
     - A *configuration*: the schedules to run at the same time
   * - The stored data, in one memory
     - A *dataset* for each deployment

A Gen4 instrument can therefore sample its channels at different rates at once,
with one schedule for each rate.
"Sampling Modes as Sub-Schedules" below rebuilds each Gen3 mode.

Starting and Stopping
~~~~~~~~~~~~~~~~~~~~~

- :c:func:`RBRGen4_enable` takes a configuration and the label of a new dataset.
  It never erases anything.
  Where you passed ``true`` for ``eraseMemory``,
  call :c:func:`RBRGen4_deleteDatasetAll` first,
  or keep the old datasets if there is room.
- A start time has an effect only with the gate ``RBRGEN4_DEPLOYMENT_GATE_TIME``.
- There is no end time.
  To stop after a given time without the host,
  give the last sub-schedule an exit after a duration.
  The deployment then reports ``RBRGEN4_DEPLOYMENT_STATUS_COMPLETED``,
  and stays enabled until you disable it.
- Disabling an instrument which is not enabled
  returns ``RBRGEN4_HARDWARE_ERROR`` with warning 435.
  You can ignore it.

Stored Data
~~~~~~~~~~~

- Each deployment has its own dataset, with a label.
  In it, each schedule has its own samples and events,
  and one block of metadata describes them all.
- **libRBR cannot decode Gen4 data yet.**
  There is no counterpart of :c:type:`RBRGen3Parser`.
  Download the metadata with the data:
  it says how the samples are laid out.
- There is no memory format to choose.
  Each channel is stored in its own datatype.

Streaming and Output Format
~~~~~~~~~~~~~~~~~~~~~~~~~~~

- Each schedule says which link it streams to, or none:
  ``RBRGen4Schedule.stream``.
  You no longer turn streaming on for a link.
- A sample carries the label of its schedule,
  ``RBRGen4Sample.scheduleLabel``.
  Use it when several schedules stream.
  A polled sample has the label ``polling``,
  so libRBR can tell it from a streamed one.
- The output format is no longer one of a list.
  Four switches add or remove the serial number, the schedule label,
  the time and a checksum (:c:type:`RBRGen4OutputFormat`).
- A failed reading is still a NaN,
  but it has one error code and no flags.
  Test it with :c:func:`RBRGen4Reading_isError`,
  not with the ``RBRGen3Reading_…`` functions.

Smaller Differences
~~~~~~~~~~~~~~~~~~~

- No command needs a permit.
- Settings which had a function each are now members of one structure,
  :c:type:`RBRGen4Settings` or :c:type:`RBRGen4Parameters`.
- Polling waits for its own timeout,
  twice the command timeout unless you change it.
- Calibration coefficients are named ``a`` and ``b``, not ``c`` and ``x``,
  and mean something else:
  do not copy them from one to the other.
- ``RBRGEN3_COMMUNICATION_ERROR`` has no counterpart.

.. _gen3-to-gen4-recipes:

Sampling Modes as Sub-Schedules
-------------------------------

Each recipe below starts from the Gen3 settings.
``conn`` is an open connection,
and the instrument is disabled.
Error handling is left out to keep them short: add it.

Continuous
~~~~~~~~~~

The Gen3 application:

.. code-block:: c

   sampling.mode = RBRGEN3_SAMPLING_CONTINUOUS;
   sampling.period = 1000;
   RBRGen3_setSampling(&gen3, &sampling);
   RBRGen3_enable(&gen3, false, &status);

On Gen4, one sub-schedule which never exits does the same.
This recipe shows the whole chain, from the channels to the deployment.
The ones after it change only the sub-schedules:

.. code-block:: c

   /* The channels to sample. */
   RBRGen4Group group = {.label = "g_pt"};
   const RBRGen4ChannelReferenceList channelList = {
       .size = 2,
       .len = 2,
       .references = (RBRGen4ChannelReference[]){"pressure_00", "temperature_00"},
   };
   RBRGen4_createGroup(&conn, group.label);
   RBRGen4_setGroup(&conn, &group, &channelList);

   /* When to sample them. */
   RBRGen4Subschedule continuous = {.label = "ss_1hz"};
   RBRGen4_createSubschedule(&conn, continuous.label);
   RBRGen4_getSubschedule(&conn, &continuous, NULL, NULL);
   continuous.exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE;
   continuous.period = 1000;
   RBRGen4_setSubschedule(&conn, &continuous, NULL, NULL);

   /* The schedule puts the two together. A new one stores its samples and
    * streams nothing. */
   RBRGen4Schedule schedule = {.label = "sch_pt"};
   const RBRGen4LabelList groupList = {
       .size = 1,
       .len = 1,
       .labels = (RBRGen4Label[]){"g_pt"},
   };
   const RBRGen4LabelList subscheduleList = {
       .size = 1,
       .len = 1,
       .labels = (RBRGen4Label[]){"ss_1hz"},
   };
   RBRGen4_createSchedule(&conn, schedule.label);
   RBRGen4_getSchedule(&conn, &schedule, NULL, NULL, NULL);
   schedule.repeat = RBRGEN4_SCHEDULE_REPEAT_OFF;
   RBRGen4_setSchedule(&conn, &schedule, &groupList, &subscheduleList, NULL);

   /* The configuration holds the schedule, and the deployment runs it. */
   RBRGen4Config config = {.label = "cf_pt"};
   const RBRGen4LabelList scheduleList = {
       .size = 1,
       .len = 1,
       .labels = (RBRGen4Label[]){"sch_pt"},
   };
   RBRGen4InstrumentState state;
   RBRGen4_createConfig(&conn, config.label);
   RBRGen4_setConfig(&conn, &config, &scheduleList);

   /* Start at once, whatever gate an earlier deployment left. */
   RBRGen4_setDeployment(&conn, &(RBRGen4Deployment){.gate = RBRGEN4_DEPLOYMENT_GATE_OFF});

   RBRGen4_verify(&conn, &config, "ds_001", &state);
   RBRGen4_enable(&conn, &config, "ds_001", &state);

Burst and Wave
~~~~~~~~~~~~~~

The Gen3 application takes ``burstLength`` samples, ``period`` apart,
and starts again every ``burstInterval``:

.. code-block:: c

   sampling.mode = RBRGEN3_SAMPLING_BURST; /* or _WAVE */
   sampling.period = 250;
   sampling.burstLength = 4096;
   sampling.burstInterval = 1800000;
   RBRGen3_setSampling(&gen3, &sampling);
   RBRGen3_setBurstSampling(&gen3, &sampling);

On Gen4, one sub-schedule takes the burst,
a second one waits for the rest of the interval,
and the schedule repeats the two for ever.
A period of 0 samples nothing.

You need the time the burst takes.
The two fastest periods are rounded names for exact rates:
31 stands for 32 Hz and 63 for 16 Hz.
So do not simply multiply:

.. code-block:: c

   int64_t burstDuration(int32_t burstLength, RBRGen4Period period)
   {
       switch (period) {
       case 31:
           return (int64_t) burstLength * 1000 / 32;
       case 63:
           return (int64_t) burstLength * 1000 / 16;
       default:
           return (int64_t) burstLength * period;
       }
   }

For the result to be exact,
make the burst length a multiple of 4 at 32 Hz, and of 2 at 16 Hz.

.. code-block:: c

   RBRGen4Subschedule burst = {.label = "ss_burst"};
   RBRGen4_createSubschedule(&conn, burst.label);
   RBRGen4_getSubschedule(&conn, &burst, NULL, NULL);
   burst.exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_SAMPLECOUNT; /* or _WAVE */
   burst.sampleCount = burstLength;
   burst.period = period;
   RBRGen4_setSubschedule(&conn, &burst, NULL, NULL);

   RBRGen4Subschedule wait = {.label = "ss_wait"};
   RBRGen4_createSubschedule(&conn, wait.label);
   RBRGen4_getSubschedule(&conn, &wait, NULL, NULL);
   wait.exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_DURATION;
   wait.duration = burstInterval - burstDuration(burstLength, period);
   wait.period = 0;
   RBRGen4_setSubschedule(&conn, &wait, NULL, NULL);

   const RBRGen4LabelList subscheduleList = {
       .size = 2,
       .len = 2,
       .labels = (RBRGen4Label[]){"ss_burst", "ss_wait"},
   };
   schedule.repeat = RBRGEN4_SCHEDULE_REPEAT_INF;
   RBRGen4_setSchedule(&conn, &schedule, &groupList, &subscheduleList, NULL);

The duration must be more than 0.
If it is not, the bursts leave no gap: sample continuously instead.

A wave is a burst under another name, which tells other software what it is for.
``RBRGEN4_SUBSCHEDULE_EXIT_COND_WAVE`` needs the instrument's ``wave`` permission.

Average and Tide
~~~~~~~~~~~~~~~~

These modes take a burst and keep one averaged sample of it.
On Gen4, that is a *window* on the burst's sub-schedule:
it gathers ``burstLength`` acquisitions and releases one sample.

.. code-block:: c

   burst.exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_SAMPLECOUNT;
   burst.sampleCount = 1;
   burst.period = period;
   burst.window = RBRGEN4_SUBSCHEDULE_WINDOW_SAMPLECOUNT; /* or _TIDE */
   burst.windowSize = (float) burstLength;
   burst.downsampling = true;
   RBRGen4_setSubschedule(&conn, &burst, NULL, NULL);

The wait and the schedule are those of a burst.
To average without a gap,
use this sub-schedule alone,
with ``RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE``.

The group must say how to combine each channel.
In a schedule with a window,
every channel is an *aggregate channel*, such as a mean:

.. code-block:: c

   const RBRGen4ChannelReferenceList channelList = {
       .size = 2,
       .len = 2,
       .references = (RBRGen4ChannelReference[]){"mean_f32(pressure_00)",
                                                 "mean_f32(temperature_00)"},
   };
   RBRGen4_setGroup(&conn, &group, &channelList);

``median``, ``min``, ``max``, ``stdev`` and ``slope`` work the same way.
A window needs the instrument's ``windowing`` permission,
and ``RBRGEN4_SUBSCHEDULE_WINDOW_TIDE`` the ``tide`` permission too.

Direction-Dependent Sampling
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The Gen3 mode (``RBRGEN3_SAMPLING_DDSAMPLING``)
samples fast in one direction and slowly in the other.
Gen4 has no such mode,
but gives you the parts to build it:

- a *message* is a named signal inside the instrument,
  and a sub-schedule can start or stop when one is published;
- a *notifier* watches a channel,
  and publishes a message when it crosses a value.

This is a replacement, not a translation of your settings.
The thresholds of the Gen3 mode are pressures, in dbar.
Here the instrument switches on its vertical speed instead,
the slope of the pressure in dbar per second.

The code below shows what differs from the recipes above:
create each object, read it, and list it in the one above it, in the same way.

First, a *reference schedule*, ``sch_ref``,
measures the slope over the last five seconds.
It is neither stored nor streamed:

.. code-block:: c

   const RBRGen4ChannelReferenceList slope = {
       .size = 1,
       .len = 1,
       .references = (RBRGen4ChannelReference[]){"slope_f32(pressure_00)"},
   };
   RBRGen4_setGroup(&conn, &referenceGroup, &slope);

   referenceSubschedule.period = 1000;
   referenceSubschedule.window = RBRGEN4_SUBSCHEDULE_WINDOW_SAMPLECOUNT;
   referenceSubschedule.windowSize = 5;
   referenceSubschedule.downsampling = false;
   RBRGen4_setSubschedule(&conn, &referenceSubschedule, NULL, NULL);

   referenceSchedule.stream = RBRGEN4_SCHEDULE_STREAM_OFF;
   if (referenceSchedule.storage != RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE) {
       referenceSchedule.storage = RBRGEN4_SCHEDULE_STORAGE_OFF;
   }
   RBRGen4_setSchedule(&conn, &referenceSchedule, &referenceGroupList,
                       &referenceSubscheduleList, NULL);

Then a notifier publishes ``going_down`` as the slope rises above 1 dbar/s.
A second one publishes ``going_up`` as it falls below 0.6 dbar/s,
with the operator ``RBRGEN4_NOTIFIER_OPERATOR_LT``.
The gap between the two values keeps noise from switching back and forth:

.. code-block:: c

   RBRGen4_createMessage(&conn, "going_down");
   RBRGen4Notifier notifier = {.label = "n_going_down"};
   RBRGen4_createNotifier(&conn, notifier.label);
   RBRGen4_getNotifier(&conn, &notifier);
   strcpy(notifier.reference, "sch_ref.slope_f32(pressure_00)");
   notifier.notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_GT;
   notifier.value = 1.0f;
   strcpy(notifier.message, "going_down");
   RBRGen4_setNotifier(&conn, &notifier);

Last, the sampling schedule repeats two sub-schedules for ever:
``fast`` runs until ``going_down``, and ``slow`` until ``going_up``:

.. code-block:: c

   fast.exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE;
   strcpy(fast.exitMsg, "going_down");
   fast.period = 63;
   RBRGen4_setSubschedule(&conn, &fast, NULL, NULL);

   slow.exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE;
   strcpy(slow.exitMsg, "going_up");
   slow.period = 1000;
   RBRGen4_setSubschedule(&conn, &slow, NULL, NULL);

Put both schedules in the configuration.
Without the reference schedule nothing publishes the messages,
and :c:func:`RBRGen4_verify` does not notice.
``examples/posixGen4/posix-direction.c`` builds the whole configuration.

Regimes
~~~~~~~

A Gen3 regime is a range of depth with its own sampling period and bin size.
On Gen4, each regime is a sub-schedule,
and each boundary is a notifier and its message.
A reference schedule releases the pressure they compare,
as in the recipe above but with ``seapressure_00`` in its group and no window.

For an ascent with a boundary at 2000 dbar:

.. code-block:: c

   RBRGen4_createMessage(&conn, "at_2000");
   RBRGen4Notifier notifier = {.label = "n_at_2000"};
   RBRGen4_createNotifier(&conn, notifier.label);
   RBRGen4_getNotifier(&conn, &notifier);
   strcpy(notifier.reference, "sch_ref.seapressure_00");
   notifier.notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_LTE;
   notifier.value = 2000.0f;
   notifier.trigger = RBRGEN4_NOTIFIER_TRIGGER_LEVEL;
   strcpy(notifier.message, "at_2000");
   RBRGen4_setNotifier(&conn, &notifier);

``LEVEL`` publishes the message at every reference sample at 2000 dbar or shallower,
so a regime is not missed if the instrument is already past its boundary.

The regime runs from that message to the one of the next boundary.
Its window gathers the acquisitions of each 100 dbar of water into one sample:

.. code-block:: c

   regime.entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_MESSAGE;
   strcpy(regime.entryMsg, "at_2000");
   regime.exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE;
   strcpy(regime.exitMsg, "at_1000");
   regime.period = 10000;
   regime.window = RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE;
   strcpy(regime.windowReference, "sch_ref.seapressure_00");
   regime.windowSize = 100.0f;
   regime.windowAlign = 2000.0f;
   regime.binDirection = RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_DECREMENTING;
   regime.downsampling = true;
   RBRGen4_setSubschedule(&conn, &regime, NULL, NULL);

- List the regimes in order in the schedule, which does not repeat.
  Only the first waits for a message;
  the next ones enter at once (``RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE``),
  as the regime before them ends.
- The schedule has a window,
  so its group holds aggregate channels, as for an average.
  A regime without bins has the window ``RBRGEN4_SUBSCHEDULE_WINDOW_OFF``:
  the mean of one acquisition is that acquisition.
- Enable the instrument at the bottom, before it rises.
  Enabled on the way down, above 2000 dbar,
  it has already met the first condition and starts at once.
- For a descent, use ``RBRGEN4_NOTIFIER_OPERATOR_GTE``
  and ``RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_INCREMENTING``.
- This sub-schedule makes a command longer than the default buffer can hold
  once its labels are long: see :ref:`gen4-buffers`.

"Integrating with a profiling float" in the command reference
works through a whole mission.

Gated Sampling
~~~~~~~~~~~~~~

*Twist activation* is a gate of the deployment:
``RBRGEN4_DEPLOYMENT_GATE_TWISTACTIVATION``.

*Thresholding* samples while a channel is above or below a value.
On Gen4, build it from a reference schedule and two notifiers,
one for each side of the value,
as for regimes.
One sub-schedule enters on the first message and exits on the second,
and its schedule repeats for ever (``RBRGEN4_SCHEDULE_REPEAT_INF``).

Function by Function
--------------------

.. |none| replace:: No counterpart
.. |unwrapped| replace:: Not in libRBR

"|none|" means that the instrument has no such feature.
"|unwrapped|" means that libRBR 3.0 has no function for it;
the instrument's own command, if there is one, is in brackets.

Connection
~~~~~~~~~~

These keep their name after the prefix,
such as :c:func:`RBRGen4_open` for :c:func:`RBRGen3_open`:
``open``, ``close``,
``setCommandBuffer``, ``setResponseBuffer``, ``resetResponseBuffer``,
``getGeneration``,
``getCommandTimeout``, ``setCommandTimeout``,
``getUserData``, ``setUserData``,
``getLastHardwareError``, ``getLastHardwareErrorMessage``.
:c:func:`RBRGen4_getPollTimeout` and :c:func:`RBRGen4_setPollTimeout` are new.

Identity, Links and Settings
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - Gen3
     - Gen4
   * - :c:func:`RBRGen3_getId`
     - :c:func:`RBRGen4_getId4`
   * - :c:func:`RBRGen3_getInfo`
     - :c:func:`RBRGen4_getInstrument` (``pn`` and ``fwLock``)
   * - :c:func:`RBRGen3_getHardwareRevision`
     - |unwrapped| (``pcba``)
   * - :c:func:`RBRGen3Version_compare`
     - |unwrapped|.
       Read ``RBRGen4Id4.apiVersion``,
       such as ``3.2``, and compare it yourself.
   * - :c:func:`RBRGen3_getLink`
     - :c:func:`RBRGen4_getLink`
   * - :c:func:`RBRGen3_getSerial`,
       :c:func:`RBRGen3_setSerial`
     - :c:func:`RBRGen4_getLinkSerial`,
       :c:func:`RBRGen4_setLinkSerial`
   * - :c:func:`RBRGen3_getWiFi`,
       :c:func:`RBRGen3_setWiFi`
     - |unwrapped| (``link wifi``)
   * - :c:func:`RBRGen3_sleep`
     - :c:func:`RBRGen4_sleep`
   * - :c:func:`RBRGen3_reboot`
     - :c:func:`RBRGen4_reboot`
   * - :c:func:`RBRGen3_permit`
     - |none|, and none is needed
   * - :c:func:`RBRGen3_getPrompt`,
       :c:func:`RBRGen3_setPrompt`,
       :c:func:`RBRGen3_getConfirmation`,
       :c:func:`RBRGen3_setConfirmation`,
       :c:func:`RBRGen3_getFetchPowerOffDelay`,
       :c:func:`RBRGen3_setFetchPowerOffDelay`
     - :c:func:`RBRGen4_getSettings`,
       :c:func:`RBRGen4_setSettings`.
       The last is ``pollPowerOffDelay``.
   * - :c:func:`RBRGen3_getInputTimeout`,
       :c:func:`RBRGen3_setInputTimeout`,
       :c:func:`RBRGen3_isSensorPowerAlwaysOn`,
       :c:func:`RBRGen3_setSensorPowerAlwaysOn`
     - |none|
   * - :c:func:`RBRGen3_getValueSetting`,
       :c:func:`RBRGen3_setValueSetting`
     - :c:func:`RBRGen4_getParameters`,
       :c:func:`RBRGen4_setParameters`
   * - :c:func:`RBRGen3_getPower`
     - :c:func:`RBRGen4_getPowerSource`,
       and ``voltage`` from the two functions below
   * - :c:func:`RBRGen3_getPowerInternal`,
       :c:func:`RBRGen3_getPowerExternal`
     - :c:func:`RBRGen4_getPowerInternal`,
       :c:func:`RBRGen4_getPowerExternal`
   * - :c:func:`RBRGen3_setPowerInternalBatteryType`,
       :c:func:`RBRGen3_setPowerExternalBatteryType`
     - :c:func:`RBRGen4_setPowerInternalBatteryType`,
       :c:func:`RBRGen4_setPowerExternalBatteryType`
   * - :c:func:`RBRGen3_resetPowerInternalUsed`,
       :c:func:`RBRGen3_resetPowerExternalUsed`
     - :c:func:`RBRGen4_resetPowerInternalUsed`,
       :c:func:`RBRGen4_resetPowerExternalUsed`

Channels
~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - Gen3
     - Gen4
   * - :c:func:`RBRGen3_getChannelCount`
     - :c:func:`RBRGen4_getChannelCount`
   * - :c:func:`RBRGen3_getChannels`
     - :c:func:`RBRGen4_getChannelPool` for the labels,
       then :c:func:`RBRGen4_getChannel`
       and :c:func:`RBRGen4_getCalibration` for each
   * - :c:func:`RBRGen3_getChannelsWithoutCalibrations`
     - :c:func:`RBRGen4_getChannelPool`,
       then :c:func:`RBRGen4_getChannel` for each
   * - :c:func:`RBRGen3_setChannelStatus`
     - :c:func:`RBRGen4_setGroup`:
       list the channels to sample
   * - :c:func:`RBRGen3_getEnabledChannelCount`,
       :c:func:`RBRGen3_getChannelsList`,
       :c:func:`RBRGen3_getLabelsList`
     - :c:func:`RBRGen4_getGroup` for each group of the schedule
   * - :c:func:`RBRGen3_setCalibration`
     - :c:func:`RBRGen4_setCalibration`
   * - :c:func:`RBRGen3_setChannelGain`
     - |none|
   * - :c:func:`RBRGen3_getSensorParameter`,
       :c:func:`RBRGen3_getSensorParameters`,
       :c:func:`RBRGen3_setSensorParameter`
     - |unwrapped| (``device``)

Sampling and Deployment
~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - Gen3
     - Gen4
   * - :c:func:`RBRGen3_getClock`,
       :c:func:`RBRGen3_setClock`
     - :c:func:`RBRGen4_getClock`,
       :c:func:`RBRGen4_setClock`
   * - :c:func:`RBRGen3_getSampling`,
       :c:func:`RBRGen3_setSampling`,
       :c:func:`RBRGen3_setBurstSampling`
     - :c:func:`RBRGen4_getSubschedule`,
       :c:func:`RBRGen4_setSubschedule`,
       :c:func:`RBRGen4_getSchedule`,
       :c:func:`RBRGen4_setSchedule`
       (see the recipes above)
   * - :c:func:`RBRGen3_getRegimes`,
       :c:func:`RBRGen3_setRegimes`,
       :c:func:`RBRGen3_getRegime`,
       :c:func:`RBRGen3_setRegime`,
       :c:func:`RBRGen3_getDirectionDependentSampling`,
       :c:func:`RBRGen3_setDirectionDependentSampling`,
       :c:func:`RBRGen3_getThresholding`,
       :c:func:`RBRGen3_setThresholding`
     - The same, with
       :c:func:`RBRGen4_setNotifier`
       and :c:func:`RBRGen4_createMessage`
   * - :c:func:`RBRGen3_getTwistActivation`,
       :c:func:`RBRGen3_setTwistActivation`
     - :c:func:`RBRGen4_getDeployment`,
       :c:func:`RBRGen4_setDeployment` (``gate``)
   * - :c:func:`RBRGen3_getCastDetection`,
       :c:func:`RBRGen3_setCastDetection`
     - ``RBRGen4Schedule.castDetection`` for each schedule,
       and :c:func:`RBRGen4_setCastDetectionSettings`
       for the pressure channel it needs.
       (A *cast* is one descent or ascent through the water.)
   * - :c:func:`RBRGen3_getDeployment`,
       :c:func:`RBRGen3_setDeployment`
     - :c:func:`RBRGen4_getDeployment`,
       :c:func:`RBRGen4_setDeployment` (no end time)
   * - :c:func:`RBRGen3_verify`,
       :c:func:`RBRGen3_enable`,
       :c:func:`RBRGen3_disable`
     - :c:func:`RBRGen4_verify`,
       :c:func:`RBRGen4_enable`,
       :c:func:`RBRGen4_disable`
   * - :c:func:`RBRGen3_pause`,
       :c:func:`RBRGen3_resume`
     - :c:func:`RBRGen4_pause`,
       :c:func:`RBRGen4_resume`
   * - :c:func:`RBRGen3_getPauseResume`
     - :c:func:`RBRGen4_getDeployment` (``status``)
   * - :c:func:`RBRGen3_getSimulation`,
       :c:func:`RBRGen3_setSimulation`
     - |none|

Polled and Streamed Samples
~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - Gen3
     - Gen4
   * - :c:func:`RBRGen3_fetch`
     - :c:func:`RBRGen4_poll`,
       :c:func:`RBRGen4_pollChannels`
       or :c:func:`RBRGen4_pollGroups`,
       then :c:func:`RBRGen4_sleep` for ``sleepAfter``
   * - :c:func:`RBRGen3_readSample`
     - :c:func:`RBRGen4_readSample`
   * - :c:func:`RBRGen3_getUSBStreamingState`,
       :c:func:`RBRGen3_setUSBStreamingState`,
       :c:func:`RBRGen3_getSerialStreamingState`,
       :c:func:`RBRGen3_setSerialStreamingState`
     - ``RBRGen4Schedule.stream``
   * - :c:func:`RBRGen3_getOutputFormat`,
       :c:func:`RBRGen3_setOutputFormat`
     - :c:func:`RBRGen4_getOutputFormat`,
       :c:func:`RBRGen4_setOutputFormat`
   * - :c:func:`RBRGen3_getAvailableOutputFormats`
     - |none|
   * - :c:func:`RBRGen3_getAuxOutput`,
       :c:func:`RBRGen3_setAuxOutput`
     - |none|
   * - :c:func:`RBRGen3Reading_getFlag`,
       :c:func:`RBRGen3Reading_getError`,
       :c:func:`RBRGen3Reading_setError`
     - :c:func:`RBRGen4Reading_isError`,
       :c:func:`RBRGen4Reading_getError`,
       :c:func:`RBRGen4Reading_setError`

Stored Data
~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - Gen3
     - Gen4
   * - :c:func:`RBRGen3_getMemoryInfo`
     - :c:func:`RBRGen4_getStorage` for the whole memory,
       :c:func:`RBRGen4_getDataset` for one deployment
   * - :c:func:`RBRGen3_readData`
     - :c:func:`RBRGen4_downloadDatasetScheduleData`,
       :c:func:`RBRGen4_downloadDatasetScheduleEvents`,
       :c:func:`RBRGen4_downloadDatasetMeta`
   * - :c:func:`RBRGen3_memoryClear`
     - :c:func:`RBRGen4_deleteDataset`,
       or :c:func:`RBRGen4_deleteDatasetAll` for every one
   * - :c:func:`RBRGen3_getAvailableMemoryFormats`,
       :c:func:`RBRGen3_getCurrentMemoryFormat`,
       :c:func:`RBRGen3_getNewMemoryFormat`,
       :c:func:`RBRGen3_setNewMemoryFormat`
     - |none|
   * - :c:func:`RBRGen3_getPostprocessing`,
       :c:func:`RBRGen3_setPostprocessing`,
       :c:func:`RBRGen3_setPostprocessingCommand`
     - |none|.
       A sub-schedule's window averages or bins during the deployment instead.
   * - :c:func:`RBRGen3Parser_init`,
       :c:func:`RBRGen3Parser_parse`
       and the other ``RBRGen3Parser_…`` functions
     - |unwrapped|:
       it cannot decode Gen4 data yet

The Gen4 API also has functions with no Gen3 counterpart:
the pools of each kind of object,
:c:func:`RBRGen4_warmup`,
:c:func:`RBRGen4_postMessage`
and :c:func:`RBRGen4_factoryReset`.
