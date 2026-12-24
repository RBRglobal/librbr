.. Copyright (c) 2026 RBR Ltd.
.. SPDX-License-Identifier: Apache-2.0

Gen3 Sensors
============

The RBRtridente, the RBRquadrante
and the turbidity and chlorophyll-a sensors
(firmware types 202 to 205)
speak the Gen3 commands over a serial port.
Open one with :c:func:`RBRGen3_open`, as you would a logger.

A sensor measures and sends samples, but does not log:
your application stores the data.
So only part of the Gen3 API applies.

This page describes firmware 1.000 and later,
or 1.001 and later for the chlorophyll-a sensor.
The RBRcoda³ and RBRcoda T.ODO sensors run other firmware,
which this page does not cover.

What Works
----------

.. list-table::
   :header-rows: 1
   :widths: 35 65

   * - To
     - Use
   * - Identify the sensor
     - :c:func:`RBRGen3_getId`,
       :c:func:`RBRGen3_getInfo`,
       :c:func:`RBRGen3_getHardwareRevision`
   * - Take one sample
     - :c:func:`RBRGen3_fetch`, with ``sleepAfter`` false
   * - Receive samples as they are taken
     - :c:func:`RBRGen3_setSerialStreamingState`,
       :c:func:`RBRGen3_readSample`
   * - Set how often it samples
     - :c:func:`RBRGen3_getSampling`,
       :c:func:`RBRGen3_setSampling`, in continuous mode
   * - Know its channels
     - :c:func:`RBRGen3_getChannels`,
       :c:func:`RBRGen3_getChannelsWithoutCalibrations`,
       :c:func:`RBRGen3_getLabelsList`,
       :c:func:`RBRGen3_setChannelStatus`
   * - Read what the factory stored about a channel
     - :c:func:`RBRGen3_getSensorParameter`,
       :c:func:`RBRGen3_getSensorParameters`
   * - Set the serial port
     - :c:func:`RBRGen3_getSerial`,
       :c:func:`RBRGen3_setSerial`, in RS-232 mode
   * - Set its clock, and the values it assumes, such as salinity
     - :c:func:`RBRGen3_setClock`,
       :c:func:`RBRGen3_setValueSetting`
   * - Save power
     - :c:func:`RBRGen3_setFetchPowerOffDelay`,
       :c:func:`RBRGen3_setInputTimeout`,
       and :c:func:`RBRGen3_sleep` (see below)
   * - Turn the prompt and the confirmations on or off
     - :c:func:`RBRGen3_setPrompt`,
       :c:func:`RBRGen3_setConfirmation`

What Is Different
-----------------

**The time of a sample is not a date.**
``RBRGen3Sample.timestamp`` is a count of milliseconds,
which starts again when the sensor restarts its sampling.
Use it only to space the samples of one stream,
and note the date and time in your application.

**The output format is always** ``caltext08``.
libRBR reads its samples, but has no name for it:
:c:func:`RBRGen3_getOutputFormat` gives ``RBRGEN3_OUTFORMAT_NONE``,
and the sensor refuses any format you set.

**Only the newest firmware can be told to sleep.**
:c:func:`RBRGen3_sleep` needs firmware
1.020 on an RBRtridente, 1.007 on an RBRquadrante,
1.008 on a turbidity sensor and 1.003 on a chlorophyll-a sensor.
Older firmware sleeps on its own after the input timeout.

What Does Not Work
------------------

The sensor refuses these,
and the function returns an error, most often ``RBRGEN3_HARDWARE_ERROR``:

- logging: :c:func:`RBRGen3_verify`, :c:func:`RBRGen3_enable`
  and :c:func:`RBRGen3_disable`
- stored data: :c:func:`RBRGen3_readData` and :c:func:`RBRGen3_memoryClear`
- every sampling mode but continuous
- regimes, direction-dependent sampling, thresholding, twist activation,
  pause and resume, and postprocessing
- USB streaming and Wi-Fi
- cast detection, and sensor power which is always on
- :c:func:`RBRGen3_setSensorParameter`

A function which is on neither list has not been checked against these sensors.
Test it on yours before you rely on it.
