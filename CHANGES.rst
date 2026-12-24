.. Copyright (c) 2026 RBR Ltd.
.. SPDX-License-Identifier: Apache-2.0

Changes
=======

v3.0.0
------

Released 2026-12-24

The Gen4 API moves from Gen4 command API 2.1 to 3.2,
which breaks source and binary compatibility for Gen4 applications.
The functions of the Gen3 API are unchanged, but some bugs are fixed.
The dynamic correction library is unchanged.

Added
~~~~~

- Sub-schedules, which replace the sampling mode of a schedule:
  ``RBRGen4Subschedule`` and its functions.
  ``RBRGEN4_SUBSCHEDULE_COMMAND_MAX`` helps to size the command buffer for them.
- Messages and notifiers:
  ``RBRGen4Message``, ``RBRGen4Notifier`` and their functions,
  ``RBRGen4_postMessage()`` among them.
- The repeat rule of a schedule,
  ``RBRGen4Schedule.repeat`` and ``RBRGen4Schedule.repeatCount``,
  and the messages it publishes when it completes.
- Aggregate channels, such as ``mean_f32(pressure_00)``,
  in groups, polls and warmups:
  ``RBRGen4ChannelReference`` and ``RBRGen4ChannelReferenceList``.
- ``RBRGen4_warmup()``, ``RBRGen4_warmupChannels()`` and ``RBRGen4_warmupGroups()``.
- Cast detection settings:
  ``RBRGen4_getCastDetectionSettings()`` and ``RBRGen4_setCastDetectionSettings()``.
- The busy indicator:
  ``RBRGen4Settings.busyIndicator`` turns it on,
  and its lines restart the wait for a reply.
- ``RBRGen4Channel.dataType``.
- Reserved fields in ``RBRGen4Sample``, which must be zero:
  declare a sample zero-initialised.
- ``RBRGEN4_NOT_SET``,
  the value of an integer which the instrument reports as not set.
- Wi-Fi as a link and as a stream destination,
  the ``COMPLETED`` deployment status,
  the ``OTHER`` internal battery type,
  reading errors 24 to 28,
  and hardware errors 128, 406, 407, 445 to 454 and 456 to 463.
- ``RBRGen4_open()`` accepts the RBRcoda⁴ OpH, firmware type 206.
- Examples for Gen4:
  ``posix-prepare``, ``posix-disable`` and ``posix-direction``.
- Documentation: a first tutorial and a guide for the Gen4 API,
  a guide to move an application from Gen3 to Gen4,
  the functions which Gen3 sensors support,
  and what the library needs of the C library.

Changed
~~~~~~~

- ``RBRGen4_getSchedule()`` and ``RBRGen4_setSchedule()``
  also take the list of sub-schedules and the list of exit messages.
- ``RBRGen4_getGroup()``, ``RBRGen4_setGroup()`` and ``RBRGen4_pollChannels()``
  take an ``RBRGen4ChannelReferenceList`` instead of an ``RBRGen4LabelList``.
- ``RBRGen4_verify()`` and ``RBRGen4_enable()`` no longer take a storage mode.
- ``RBRGen4_setCalibration()`` takes the group of coefficients to send,
  and no longer sends the read-only ``m`` references.
- ``RBRGen4Calibration.dateTime`` is in milliseconds since the Unix epoch.
- ``RBRGEN4_DEPLOYMENT_STATUS_SAMPLING`` is renamed ``RBRGEN4_DEPLOYMENT_STATUS_ACTIVE``,
  and ``RBRGEN4_DEPLOYMENT_GATE_NONE`` is renamed ``RBRGEN4_DEPLOYMENT_GATE_OFF``.
- ``RBRGen4DataType`` now means the datatype of a channel.
- The values of the ``COUNT`` and ``UNKNOWN`` enumerators
  of reading errors, library errors, deployment statuses, schedule streams,
  link types, internal batteries and datatypes,
  and of ``RBRGEN4_LINK_SERIAL_MODE_MAX``.
- ``RBRGen4_setSchedule()`` leaves out a parameter which is not set or does not apply,
  and refuses a pool entry whose parameters have not been read.
- A list entry, label or reference which is too long for its field,
  and a polled sample with too many readings,
  give ``RBRGEN4_TRUNCATED`` instead of ``RBRGEN4_SUCCESS``.
- Labels are checked before anything is sent.
  An invalid one, or ``all``, gives ``RBRGEN4_INVALID_PARAMETER_VALUE``.
- A polled or streamed line which holds a value that is not a number,
  such as that of a ``bytes128`` channel,
  is not taken for a sample.
- A clock offset, voltage, energy, parameter or calibration value
  which is not set reads as NaN, not as 0.
- The Gen4 ``_name()`` functions return ``unknown``
  for a count and for an unknown value.
- The Gen4 examples are simpler.
  They delete what is on the instrument only with ``--erase``,
  and ``posix-download`` also downloads the metadata.
  ``posix-shared-buffers`` moves from ``examples/posixCommon``, which is removed,
  to ``examples/posixMultiGen``.

Fixed
~~~~~

- Gen3: the milliseconds of a sample's time are read correctly
  when they start with a zero.
  Since version 2.0, ``.050`` was read as 40 ms,
  and a time from ``.080`` to ``.099`` also added a false first reading to the sample.
- The Gen3 API reads samples with newlib-nano.
- ``RBRGen3_fetch()`` works with the RBRtridente, RBRquadrante,
  turbidity and chlorophyll-a sensors.
  It always sent ``sleepafter``, which they refuse,
  and now sends it only when you ask the instrument to sleep.
- ``RBRGen3_getOutputFormat()`` reports ``caltext03``, ``caltext04`` and ``caltext07``.
  It gave ``RBRGEN3_OUTFORMAT_NONE`` for them.
- ``RBRGen3Parser_parse()`` takes data at any address.
  It read values where they lay,
  which faults on some microcontrollers when the address is not aligned.
- The Gen3 API builds without warnings when enums are short (``-fshort-enums``).
- The Gen4 API works with C libraries whose ``printf()`` and ``scanf()``
  have no 64-bit integers or floating point, such as newlib-nano.
- The Gen4 API reads and writes numbers with a period in every locale.
- A late reply to another command is no longer taken for the reply to this one,
  nor the late data of a download for that of another offset.
- A reply with spaces around ``=`` is read correctly.
- ``RBRGen4_readSample()`` returns ``RBRGEN4_TIMEOUT``
  when no sample arrives within the command timeout,
  however many other lines do.
- A download which stalls returns ``RBRGEN4_TIMEOUT``.
- A download whose size was damaged on the link returns ``RBRGEN4_CHECKSUM_ERROR``.
  It could write outside the caller's buffer.
- The size of a download is read as a 64-bit value on every platform.
- A sample line without a CRC is dropped when the output format has one.
- ``RBRGen4_getPowerSource()`` recognises internal and external power.
- ``RBRGen4Reading_isError()``, ``RBRGen4Reading_getError()`` and ``RBRGen4Reading_setError()``
  use the encoding of the instrument,
  so they also work on downloaded data.
- A pool entry, and a channel which could not be read,
  report an unknown nature or status.
- ``RBRGen4_getLastHardwareErrorMessage()`` no longer starts with a space,
  and ``RBRGen4HardwareError_name()`` names error 402 as the instrument does.
- Examples: the time callback no longer overflows a 32-bit ``time_t``
  after 25 days,
  and the Gen4 read callback leaves the wait for a slow command to the library.

Removed
~~~~~~~

- ``RBRGen4ScheduleMode``, ``RBRGen4ScheduleModeContinuous``,
  ``RBRGen4ScheduleModeBursting``,
  ``RBRGen4Schedule.mode``, ``RBRGen4Schedule.parameters``
  and ``RBRGen4SchedulePool.maxRegimes``.
- ``RBRGen4DeploymentStorageMode`` and ``RBRGEN4_DATA_TYPE_CALFLOAT64``.
- The ``dataType`` of ``RBRGen4OutputFormat``, ``RBRGen4Instrument`` and ``RBRGen4Dataset``.
- ``RBRGen4Deployment.simulation``.
- ``RBRGen4_getDatasetEventsBlock()`` and ``RBRGen4_downloadDatasetEvents()``.
  The instrument keeps events for each schedule only.
- ``RBRGEN4_LINK_SERIAL_MODE_UART_IDLE_LOW``,
  ``RBRGen4ModuleAddress`` and ``RBRGEN4_COMMUNICATION_ERROR``.

v2.0.0
------

Released 2026-10-09

Added
~~~~~

- Initial support for Gen4 instruments.
  This release covers most of the Gen4 API,
  but support for parsing downloaded data
  is deferred to a future release.
  Compiling libRBR includes both Gen4 support
  and older Gen3/Gen2 support by default.
  Standalone support for either generation can be achieved
  by setting ``GEN3=0`` or ``GEN4=0`` when running ``make``.


Changed
~~~~~~~

The following list is not exhaustive,
but highlights the high level changes coming from 1.x

- Naming: the ``RBRInstrument`` prefix found on most identifiers
  was shortened to ``RBRGen3`` for the Gen3 API
  and ``RBRGen4`` for the Gen4 API
- The constructors ``RBRGen3_open()`` and ``RBRGen3Parser_init()``
  no longer offer the ability to dynamically allocate memory.
  libRBR has no dependency on ``malloc``, ``calloc``, ``realloc``, or ``free``.
- Buffers throughout the library are now provided by the user
  rather than being sized statically at compile time.
  This includes the command buffer,
  the response buffer,
  and buffers for pools of objects (e.g. channels)
  that can vary in size based on the specific instrument.
  The aim is to give users in memory constrained environments more control
  over system resources at runtime.

v1.2.4
------

Released 2025-04-07

Added
~~~~~

- fixed timestamp datatype in dynamiccorrection algorithm (RBRDynamicCorrection.c and .h files) so that they can batter span long periods without trancation /rounding errors.
- fixed the timestamp comparision logic in dynamiccorrection algorithm (RBRDynamicCorrection.c and .h files) so that pressure velocity calculation starts with the second sample.

Changed
~~~~~~~

- changed \_isFasterSampling in dynamiccorrection algorithm to cached value to improve performance.
- changed pressure velocity calculation in dynamiccorrection algorithm for one path with no unused calculation to improve performance.
- changed calculation of RBRDynamicCorrectionParams in dynamiccorrection algorithm to eliminate duplicate conversions to improve performance.

Removed
~~~~~~~

- Removed support for gcc6 compilation in pipeline due to Jessie(Debian 8) EOL (jessie/main amd64 Packages not found in http://deb.debian.org, which blocks installation of libsdl2-dev).

v1.2.3
------

Released 2022-11-25

Added
~~~~~

- support for variable ascent rate in dynamic correction algorithm.
- support for outputformat caltext07 for LOGGER3 with fw 1.109 or later.
- support pause/resume feature for LOGGER3 with fw 1.116 or later.
- added example bash file to auto connect to RBRinstrument wifi.
- added error code RBRINSTRUMENT_COMMUNICATION_ERROR.

Changed
~~~~~~~

- changed command terminator to ``\r`` instead of ``\r\n``.
- checks if offset in response matches request.
- updated description of function RBRInstrumentSleepCallBack in RBRInstrument.h.

v1.2.2
------

Released 2021-12-01

Changed
~~~~~~~

- default coefficients for dynamic correction updated.

v1.2.1
------

Released 2021-10-21

Changed
~~~~~~~

- method of dynamic correction updated.
- default coefficients updated.
- added README.md for the posix examples and the example in dynamicCorrection folder.

v1.2.0
------

Released 2021-06-04

Added
~~~~~

- new feature: standalone library for dynamic correction provided:

..

   Dynamic correction corrects all the dynamic errors affecting the salinity estimates for a profiling CTD, such as response time and sensor misalignments, or thermal mass errors.

   A standalone dynamic correction library is provided, together with various examples on how to apply the dynamic correction to a .csv data file, or to loggers during/after logging.

..

   Refer to ``README.md`` for more details.

- Download over Wi-Fi example.

v1.1.2
------

Released 2020-04-23

Added
~~~~~

- Bitbucket Pipelines: build with GCC 9 and Clang 9.

Changed
~~~~~~~

- Moved developer tools into ``tools/``.
  An attempt to keep only universally interesting things
  in the top level of the project directory.
- Added explicit array index subscript to unsigned char to remove char-subscripts warning.
- PRIi64 use in sscanf is avoided.

v1.1.0
------

Released 2019-05-22.

Added
~~~~~

- Added support for the ``id mode`` parameter.
- Added support for the ``postprocessing`` command.

Changed
~~~~~~~

- Building: Better detection of ``-U`` flag support for ``ar(1)``.
- Added missing parameter range validation
  for some memory commands.

v1.0.5
------

Released 2019-03-12.

Changed
~~~~~~~

- More compatible wake behaviour.
  Wake-from-sleep should now be more broadly compatible
  with alternative transport layers,
  particularly those with conservative/infrequent packetization.
- Escaping of special characters
  in string comparisons
  shown upon test failures.

Fixed
~~~~~

- Fixed uninitialized variable in POSIX examples.
- Reset instrument activity timer when rebooting the instrument
  (in ``RBRInstrument_reboot()``).
  This will cause the library
  to attempt to wake the instrument
  before performing any subsequent operations.

v1.0.4
------

Released 2019-02-15.

Fixed
~~~~~

- Fixed compatibility error with Logger2 instruments
  in ``RBRInstrument_setClock()``.

v1.0.3
------

Released 2019-01-29.

Changed
~~~~~~~

- Moved public headers out of the ``src/`` directory
  into ``include/``.
  This helps enforce the distinction
  between public and internal APIs
  and makes it slightly easier
  for consumer projects
  to include the library headers.

v1.0.2
------

Released 2019-01-03.

Changed
~~~~~~~

- Rebrand slightly from librbr to libRBR.
  This is reflected
  by the name of the library archive,
  which has changed
  from ``librbr.a``
  to ``libRBR.a``
  (and subsequently,
  must now be linked with ``-lRBR``
  instead of ``-lrbr``).

v1.0.1
------

Released 2018-12-06.

Added
~~~~~

- To the readme:

  - Added a short example of what user code might look like.
  - Added firmware support list.

Fixed
~~~~~

- Added release date for v1.0.0 to this changelog.

v1.0.0
------

Released 2018-12-05.

The initial library release version.
