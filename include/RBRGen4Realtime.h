/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file RBRGen4Realtime.h
 *
 * \brief Instrument commands and structures pertaining to streamed and
 * on-demand data acquisition.
 */

#ifndef LIBRBR_RBRGEN4REALTIME_H
#define LIBRBR_RBRGEN4REALTIME_H

#ifdef __cplusplus
extern "C" {
#endif

#include "RBRGen4.h"

/**
 * \brief Error codes carried by an error reading.
 *
 * \see RBRGen4Reading_getError()
 * \see RBRGen4Reading_setError()
 */
typedef enum RBRGen4ReadingError {
    /** -NaN; General error condition; error from undefined mathematical operation */
    RBRGEN4_READING_ERROR_GENERAL,
    /** ADC error – end of conversion */
    RBRGEN4_READING_ERROR_ADC_END_OF_CONVERSION,
    /** ADC error – invalid value */
    RBRGEN4_READING_ERROR_ADC_INVALID_VALUE,
    /** Bus error – invalid address */
    RBRGEN4_READING_ERROR_BUS_INVALID_ADDRESS,
    /** Bus error – frame overflow */
    RBRGEN4_READING_ERROR_BUS_FRAME_OVERFLOW,
    /** Bus error – locked */
    RBRGEN4_READING_ERROR_BUS_LOCKED,
    /** Bus error – cannot transmit */
    RBRGEN4_READING_ERROR_BUS_CANNOT_TRANSMIT,
    /** Bus error – receive timed out */
    RBRGEN4_READING_ERROR_BUS_RECEIVE_TIMEOUT,
    /** Bus error – invalid frame */
    RBRGEN4_READING_ERROR_BUS_INVALID_FRAME,
    /** Sample error – no sample started */
    RBRGEN4_READING_ERROR_SAMPLE_NONE_STARTED,
    /** Sample error – sample in progress */
    RBRGEN4_READING_ERROR_SAMPLE_IN_PROGRESS,
    /** Sample error – sample failed */
    RBRGEN4_READING_ERROR_SAMPLE_FAILED,
    /** Sample error – averaging failed */
    RBRGEN4_READING_ERROR_SAMPLE_AVERAGING_FAILED,
    /** Bus error – packet truncated */
    RBRGEN4_READING_ERROR_BUS_PACKET_TRUNCATED,
    /** Data error – unable to compute */
    RBRGEN4_READING_ERROR_DATA_UNABLE_TO_COMPUTE,
    /** Safety – high power consumption */
    RBRGEN4_READING_ERROR_SAFETY_HIGH_POWER_CONSUMPTION,
    /** Data error – out of range */
    RBRGEN4_READING_ERROR_DATA_OUT_OF_RANGE,
    /** Data error – under range */
    RBRGEN4_READING_ERROR_DATA_UNDER_RANGE,
    /** Data error – over range */
    RBRGEN4_READING_ERROR_DATA_OVER_RANGE,
    /** Sensor error – communications timeout */
    RBRGEN4_READING_ERROR_SENSOR_COMMUNICATIONS_TIMEOUT,
    /** Sensor error – cannot parse response */
    RBRGEN4_READING_ERROR_SENSOR_CANNOT_PARSE_RESPONSE,
    /** Data error – not calibrated / invalid calibration */
    RBRGEN4_READING_ERROR_DATA_NOT_CALIBRATED,
    /** Data error – malformed floating point number */
    RBRGEN4_READING_ERROR_DATA_MALFORMED_NUMBER,
    /** Data error – no sample logged */
    RBRGEN4_READING_ERROR_DATA_NO_SAMPLE_LOGGED,
    /** Sensor error – OpH reference signal too high */
    RBRGEN4_READING_ERROR_SENSOR_OPH_REFERENCE_SIGNAL_TOO_HIGH,
    /** Bus error – FE module address not found */
    RBRGEN4_READING_ERROR_BUS_FE_MODULE_ADDRESS_NOT_FOUND,
    /** Sample error – requested channel not ready */
    RBRGEN4_READING_ERROR_SAMPLE_REQUESTED_CHANNEL_NOT_READY,
    /**
     * Data error – derived channel in raw mode: the channel is computed from
     * other channels and has no raw reading
     */
    RBRGEN4_READING_ERROR_DATA_DERIVED_CHANNEL_IN_RAW_MODE,
    /**
     * Power error – port not powered: the channel's port needs high power and
     * the instrument detects power on neither its internal batteries nor its
     * external power input
     */
    RBRGEN4_READING_ERROR_POWER_PORT_NOT_POWERED,
    /** The number of reading flags. */
    RBRGEN4_READING_ERROR_COUNT,
    /** An unknown or unrecognized reading flag. */
    RBRGEN4_UNKNOWN_READING_ERROR,
} RBRGen4ReadingError;

/**
 * \brief Check whether a reading is an error rather than a value.
 *
 * An error reading is a negative NaN carrying an error code, which is how the
 * instrument stores one, so this works on the readings of a sample and on the
 * `float64` and `float32` readings of downloaded data alike. A `float32` one
 * is passed as it is: its conversion to `double` keeps the code on most
 * platforms, the Cortex-M4 among them. A plain NaN, which is positive, is not
 * an error reading.
 *
 * Check a reading before converting it to `float`. Not every platform keeps
 * the code in that conversion: GCC's run-time library for the Cortex-M4 turns
 * every NaN into a plain one, and the error is lost.
 *
 * The other datatypes of downloaded data have errors of their own, which are
 * not NaNs: -2147483648 for `int32` and `enum`, and a first byte of 0xFF for
 * `bytes128`.
 *
 * \param [in] reading the reading
 * \return whether the reading is an error
 * \see RBRGen4Reading_getError() to get the error code
 * \see RBRGen4Reading_setError() to create an error reading
 */
bool RBRGen4Reading_isError(double reading);

/**
 * \brief Get the error code from an error reading.
 *
 * Meaningful only when RBRGen4Reading_isError() is true; returns 0
 * otherwise. As RBRGen4Reading_isError(), it works on the readings of a sample
 * and of downloaded data alike.
 *
 * A code this library does not name is returned as its number, or as
 * #RBRGEN4_UNKNOWN_READING_ERROR past 255.
 *
 * \param [in] reading the reading
 * \return the error code of the reading
 * \see RBRGen4Reading_isError() to check for an error first
 * \see RBRGen4Reading_setError() to create an error reading
 */
RBRGen4ReadingError RBRGen4Reading_getError(double reading);

/**
 * \brief Synthesize an error reading, as the instrument would store it in a
 * `float64` channel.
 *
 * \param [in] error the error code
 * \return the error reading
 * \see RBRGen4Reading_isError() to check for an error
 * \see RBRGen4Reading_getError() to get the error code
 */
double RBRGen4Reading_setError(RBRGen4ReadingError error);

/**
 * \brief An instrument sample.
 *
 * Declare a sample zero-initialised, then give it its storage, as
 * `RBRGen4Sample sample = {.readings = readings, .size = 8};` does. The
 * fields RBRGen4Sample.dataTypes, RBRGen4Sample.bytes and
 * RBRGen4Sample.bytesSize are reserved: the library ignores them, but they
 * must be zero.
 */
typedef struct RBRGen4Sample {
    /** \brief The timestamp of the sample. */
    RBRGen4DateTime timestamp;
    /**
     * \brief The schedule label reported with the sample.
     *
     * An empty string when the output format omits the schedule label.
     */
    char scheduleLabel[RBRGEN4_LABEL_NAME_MAX + 1];
    /**
     * \brief The number of populated sample readings.
     *
     * Set by the library. Never exceeds RBRGen4Sample.size.
     */
    int32_t channelCount;
    /**
     * \brief Whether the instrument reported more readings than
     * RBRGen4Sample.readings can hold.
     *
     * Set by the library. When `true`, the first RBRGen4Sample.size readings
     * were stored and the rest were dropped. A poll also returns
     * #RBRGEN4_TRUNCATED then; for a streamed sample, this is the only sign.
     */
    bool readingsDropped;
    /**
     * \brief The capacity of RBRGen4Sample.readings.
     *
     * Set by the caller, along with RBRGen4Sample.readings, before the sample
     * is passed to the library. Never changed by the library.
     */
    int32_t size;
    /** \brief Reserved. Must be 0; the library ignores it. */
    int32_t bytesSize;
    /** \brief Reserved. Must be `NULL`; the library ignores it. */
    const RBRGen4DataType *dataTypes;
    /** \brief Reserved. Must be `NULL`; the library ignores it. */
    uint8_t *bytes;
    /** \brief Reserved. The library sets it to 0. */
    int32_t bytesLen;
    /* The readings stay the last field: GCC 6 to 10 take a compound literal
     * in a designated initializer, such as `.readings = (double[]) {0}`, for
     * the end of the designators, and -Wmissing-field-initializers then warns
     * about every field after it. */
    /**
     * \brief The sample readings, in caller-supplied storage.
     *
     * The library populates the first RBRGen4Sample.channelCount entries and
     * sets any remaining entries up to RBRGen4Sample.size to 0.
     *
     * Copying the sample copies this pointer, not the readings, and the
     * library reuses the storage for the next sample it parses. A copy that
     * must outlive that, such as one queued by a sample callback, must also
     * copy the first RBRGen4Sample.channelCount readings.
     *
     * Readings are represented as double-precision floating point. An error
     * is a negative NaN which carries its code, as the instrument stores it.
     *
     * The library reads every value as a number, so `bytes128` channels are not
     * supported in polled or streamed samples. Such a channel's value is
     * hexadecimal digits, or `%` when empty. A line holding one which is not a
     * number is not returned as a sample, but one made only of decimal
     * digits, or of digits around one `E`, such as `1234` or `1E05`, cannot be
     * told from a number and is read as that number. Keep `bytes128` channels
     * out of the channels you poll and the groups you stream. `int32` and
     * `enum` values are read exactly.
     *
     * \see RBRGen4Reading_isError() to check for an error
     * \see RBRGen4Reading_getError() to get the error code
     * \see RBRGen4Reading_setError() to synthesize an error reading
     */
    double *readings;
} RBRGen4Sample;

/**
 * \brief Retrieve and parse data streamed from the instrument.
 *
 * This function waits for a streamed sample to arrive, parses it, then calls
 * the RBRGen4SampleCallback provided to the instrument via
 * RBRGen4Environment.sample, delivering the sample into
 * RBRGen4Environment.sampleBuffer.
 *
 * This requires RBRGen4Environment.sample and
 * RBRGen4Environment.sampleBuffer to be populated.
 *
 * A streamed line holding a value which is not a number, such as a `bytes128`
 * channel's, is not delivered as a sample: see RBRGen4Sample.readings. Nor is
 * one whose CRC is wrong or missing, with RBRGen4OutputFormat.crc on.
 *
 * A streamed sample with more readings than the buffer can hold is delivered
 * with RBRGen4Sample.readingsDropped set, and this function still returns
 * #RBRGEN4_SUCCESS, where a poll returns #RBRGEN4_TRUNCATED: the sample
 * callback checks the field.
 *
 * \param [in] conn the instrument connection
 * \return #RBRGEN4_SUCCESS when a streaming sample has been read
 * \return #RBRGEN4_MISSING_CALLBACK when the connection was opened without a sample callback
 * \return #RBRGEN4_TIMEOUT when a timeout occurs, or when no sample arrives within
 *         RBRGen4.commandTimeout, however many other lines do
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 */
RBRGen4Error RBRGen4_readSample(RBRGen4 *conn);

/**
 * \brief Requests an "on-demand" sample of every channel from the
 * instrument.
 *
 * \command{poll}
 *
 * Unlike streaming data/RBRGen4_readSample(), polled data is
 * returned directly to the caller (independent of any
 * RBRGen4SampleCallback defined in
 * RBRGen4Environment.sample).
 *
 * With \a requireLabel set, only a sample labelled `polling` is returned;
 * any streamed samples read while waiting for it are passed to
 * RBRGen4Environment.sample instead. With \a requireLabel unset, the
 * first sample read is returned, which may be a streamed sample, not a
 * polled sample, if the instrument is streaming over this link.
 *
 * The instrument powers up the channels and lets them settle before it
 * samples them, unless a poll or warmup left them powered less than
 * RBRGen4Settings.pollPowerOffDelay ago. To take that delay before the poll,
 * ready the channels with RBRGen4_warmup().
 *
 * A line holding a value which is not a number, such as a `bytes128`
 * channel's, is not taken for the sample: the poll keeps waiting, and returns
 * #RBRGEN4_TIMEOUT if no other sample arrives. Every channel is sampled,
 * `bytes128` ones included: on an instrument which has one, poll the other
 * channels with RBRGen4_pollChannels() or RBRGen4_pollGroups(). See
 * RBRGen4Sample.readings.
 *
 * With RBRGen4OutputFormat.crc on, a line whose CRC is wrong or missing is
 * dropped in the same way: the poll returns #RBRGEN4_TIMEOUT, not
 * #RBRGEN4_CHECKSUM_ERROR, if no other sample arrives.
 *
 * \param [in] conn the instrument connection
 * \param [in] requireLabel whether to require and wait for a sample labelled `polling`
 * \param [in,out] sample the polled sample; RBRGen4Sample.readings and RBRGen4Sample.size must be
 *                        set by the caller
 * \return #RBRGEN4_SUCCESS when a sample is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs, or when no polled sample arrives within
 *         RBRGen4.pollTimeout; the sample may still arrive, and the next poll take it for its own
 *         (see #RBRGEN4_TIMEOUT)
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \return #RBRGEN4_TRUNCATED when the instrument reported more readings than \a sample can hold,
 *         the first RBRGen4Sample.size being stored and RBRGen4Sample.readingsDropped set
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a sample has no readings storage
 * \return #RBRGEN4_UNSUPPORTED when \a requireLabel is set but RBRGen4OutputFormat.scheduleLabel is
 *         false
 * \see RBRGen4_pollChannels()
 * \see RBRGen4_pollGroups()
 * \see RBRGen4_warmup()
 */
RBRGen4Error RBRGen4_poll(RBRGen4 *conn, bool requireLabel, RBRGen4Sample *sample);

/**
 * \brief Requests an "on-demand" sample of the given channels from the
 * instrument.
 *
 * \command{poll channellist=<channel_list>}
 *
 * The entries of \a channelList are sent as the `channellist` parameter
 * value; each is a channel label, or an aggregate channel such as
 * `mean_f32(temperature_00)`. An aggregate channel is sampled by a filtered
 * poll, whose window parameters (`period`, `window`, `windowsize`) this
 * function does not send.
 *
 * Unlike streaming data/RBRGen4_readSample(), polled data is
 * returned directly to the caller (independent of any
 * RBRGen4SampleCallback defined in
 * RBRGen4Environment.sample).
 *
 * With \a requireLabel set, only a sample labelled `polling` is returned;
 * any streamed samples read while waiting for it are passed to
 * RBRGen4Environment.sample instead. With \a requireLabel unset, the
 * first sample read is returned, which may be a streamed sample, not a
 * polled sample, if the instrument is streaming over this link.
 *
 * A line holding a value which is not a number, such as a `bytes128`
 * channel's, is not taken for the sample: the poll keeps waiting, and returns
 * #RBRGEN4_TIMEOUT if no other sample arrives. See RBRGen4Sample.readings.
 *
 * With RBRGen4OutputFormat.crc on, a line whose CRC is wrong or missing is
 * dropped in the same way: the poll returns #RBRGEN4_TIMEOUT, not
 * #RBRGEN4_CHECKSUM_ERROR, if no other sample arrives.
 *
 * \param [in] conn the instrument connection
 * \param [in] requireLabel whether to require and wait for a sample labelled `polling`
 * \param [in] channelList the channels to sample
 * \param [in,out] sample the polled sample; RBRGen4Sample.readings and RBRGen4Sample.size must be
 *                        set by the caller
 * \return #RBRGEN4_SUCCESS when a sample is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the list does not fit the command
 * \return #RBRGEN4_TIMEOUT when a timeout occurs, or when no polled sample arrives within
 *         RBRGen4.pollTimeout; the sample may still arrive, and the next poll take it for its own
 *         (see #RBRGEN4_TIMEOUT)
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when an invalid channel is requested, or another hardware error
 *         occurs
 * \return #RBRGEN4_TRUNCATED when the instrument reported more readings than \a sample can hold,
 *         the first RBRGen4Sample.size being stored and RBRGen4Sample.readingsDropped set
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a sample has no readings storage, or when
 *         \a channelList is `NULL`, empty, its count is out of range, or a channel is empty or
 *         holds a space, a control character, DEL or a byte from 0x80 on: nothing is sent
 * \return #RBRGEN4_UNSUPPORTED when \a requireLabel is set but RBRGen4OutputFormat.scheduleLabel is
 *         false
 * \see RBRGen4_poll()
 * \see RBRGen4_pollGroups()
 * \see RBRGen4_warmupChannels()
 */
RBRGen4Error RBRGen4_pollChannels(RBRGen4 *conn, bool requireLabel,
                                  const RBRGen4ChannelReferenceList *channelList,
                                  RBRGen4Sample *sample);

/**
 * \brief Requests an "on-demand" sample of the given groups of channels from
 * the instrument.
 *
 * \command{poll grouplist=<group_list>}
 *
 * The labels of \a groupList are sent as the `grouplist` parameter value.
 *
 * Unlike streaming data/RBRGen4_readSample(), polled data is
 * returned directly to the caller (independent of any
 * RBRGen4SampleCallback defined in
 * RBRGen4Environment.sample).
 *
 * With \a requireLabel set, only a sample labelled `polling` is returned;
 * any streamed samples read while waiting for it are passed to
 * RBRGen4Environment.sample instead. With \a requireLabel unset, the
 * first sample read is returned, which may be a streamed sample, not a
 * polled sample, if the instrument is streaming over this link.
 *
 * A line holding a value which is not a number, such as a `bytes128`
 * channel's, is not taken for the sample: the poll keeps waiting, and returns
 * #RBRGEN4_TIMEOUT if no other sample arrives. See RBRGen4Sample.readings.
 *
 * With RBRGen4OutputFormat.crc on, a line whose CRC is wrong or missing is
 * dropped in the same way: the poll returns #RBRGEN4_TIMEOUT, not
 * #RBRGEN4_CHECKSUM_ERROR, if no other sample arrives.
 *
 * \param [in] conn the instrument connection
 * \param [in] requireLabel whether to require and wait for a sample labelled `polling`
 * \param [in] groupList the groups of channels to sample
 * \param [in,out] sample the polled sample; RBRGen4Sample.readings and RBRGen4Sample.size must be
 *                        set by the caller
 * \return #RBRGEN4_SUCCESS when a sample is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the list does not fit the command
 * \return #RBRGEN4_TIMEOUT when a timeout occurs, or when no polled sample arrives within
 *         RBRGen4.pollTimeout; the sample may still arrive, and the next poll take it for its own
 *         (see #RBRGEN4_TIMEOUT)
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when an invalid group is requested, or another hardware error
 *         occurs
 * \return #RBRGEN4_TRUNCATED when the instrument reported more readings than \a sample can hold,
 *         the first RBRGen4Sample.size being stored and RBRGen4Sample.readingsDropped set
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a sample has no readings storage, or when
 *         \a groupList is `NULL`, empty, its count is out of range, or a group label is empty or
 *         holds a space, a control character, DEL or a byte from 0x80 on: nothing is sent
 * \return #RBRGEN4_UNSUPPORTED when \a requireLabel is set but RBRGen4OutputFormat.scheduleLabel is
 *         false
 * \see RBRGen4_poll()
 * \see RBRGen4_pollChannels()
 * \see RBRGen4_warmupGroups()
 */
RBRGen4Error RBRGen4_pollGroups(RBRGen4 *conn, bool requireLabel, const RBRGen4LabelList *groupList,
                                RBRGen4Sample *sample);

/**
 * \brief Ready every channel for polling: power it up and let it settle,
 * without sampling it.
 *
 * \command{warmup}
 *
 * The instrument answers once the hardware is ready, which can take as long
 * as the longest power-up and settling time among the channels, then keeps
 * it powered for RBRGen4Settings.pollPowerOffDelay, as after a poll. A poll
 * sent within that delay answers without the settling delay; each poll or
 * warmup restarts the delay. A warmup stores and streams nothing, and does
 * not disturb an enabled deployment.
 *
 * The answer comes as late as a polled sample would, so it is awaited for
 * RBRGen4.pollTimeout, not RBRGen4.commandTimeout; each busy indicator line
 * restarts the wait. It is recognised, as every answer is, by its echo of the
 * command up to the first key: here the path, `warmup`, which the answer to a
 * warmup of a list may carry with or without the list. So nothing in an
 * answer tells one warmup from another: after a warmup returns
 * #RBRGEN4_TIMEOUT, its late answer is taken by the next warmup, whatever its
 * list, which then returns before its own channels have settled (the polls
 * which follow wait for them instead). See #RBRGEN4_TIMEOUT for how to
 * resynchronise.
 *
 * \param [in] conn the instrument connection
 * \return #RBRGEN4_SUCCESS when the channels are ready
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs, or when no answer arrives within
 *         RBRGen4.pollTimeout; an error the instrument reports later may be taken by the next
 *         call (see #RBRGEN4_TIMEOUT)
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error, such as
 *         RBRGEN4_HARDWARE_ERROR_FEATURE_NOT_YET_IMPLEMENTED from firmware which does not
 *         implement `warmup` yet
 * \see RBRGen4_warmupChannels()
 * \see RBRGen4_warmupGroups()
 * \see RBRGen4_poll()
 */
RBRGen4Error RBRGen4_warmup(RBRGen4 *conn);

/**
 * \brief Ready the given channels for polling: power them up and let them
 * settle, without sampling them.
 *
 * \command{warmup channellist=<channel_list>}
 *
 * The entries of \a channelList are sent as the `channellist` parameter
 * value; each is a channel label, or an aggregate channel such as
 * `mean_f32(temperature_00)`, which readies the channel it is a function of.
 * Otherwise as RBRGen4_warmup().
 *
 * \param [in] conn the instrument connection
 * \param [in] channelList the channels to ready
 * \return #RBRGEN4_SUCCESS when the channels are ready
 * \return #RBRGEN4_COMMAND_TOO_LONG when the list does not fit the command
 * \return #RBRGEN4_TIMEOUT when a timeout occurs, or when no answer arrives within
 *         RBRGen4.pollTimeout; an error the instrument reports later may be taken by the next
 *         call (see #RBRGEN4_TIMEOUT)
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when an invalid channel is requested, or another hardware error
 *         occurs, as for RBRGen4_warmup()
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a channelList is `NULL`, empty, its count is out
 *         of range, or a channel is empty or holds a space, a control character, DEL or a byte
 *         from 0x80 on; the command is not sent
 * \see RBRGen4_warmup()
 * \see RBRGen4_warmupGroups()
 * \see RBRGen4_pollChannels()
 */
RBRGen4Error RBRGen4_warmupChannels(RBRGen4 *conn, const RBRGen4ChannelReferenceList *channelList);

/**
 * \brief Ready the channels of the given groups for polling: power them up
 * and let them settle, without sampling them.
 *
 * \command{warmup grouplist=<group_list>}
 *
 * The labels of \a groupList are sent as the `grouplist` parameter value.
 * Otherwise as RBRGen4_warmup().
 *
 * \param [in] conn the instrument connection
 * \param [in] groupList the groups of channels to ready
 * \return #RBRGEN4_SUCCESS when the channels are ready
 * \return #RBRGEN4_COMMAND_TOO_LONG when the list does not fit the command
 * \return #RBRGEN4_TIMEOUT when a timeout occurs, or when no answer arrives within
 *         RBRGen4.pollTimeout; an error the instrument reports later may be taken by the next
 *         call (see #RBRGEN4_TIMEOUT)
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when an invalid group is requested, or another hardware error
 *         occurs, as for RBRGen4_warmup()
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a groupList is `NULL`, empty, its count is out of
 *         range, or a group label is empty or holds a space, a control character, DEL or a byte
 *         from 0x80 on; the command is not sent
 * \see RBRGen4_warmup()
 * \see RBRGen4_warmupChannels()
 * \see RBRGen4_pollGroups()
 */
RBRGen4Error RBRGen4_warmupGroups(RBRGen4 *conn, const RBRGen4LabelList *groupList);

#ifdef __cplusplus
}
#endif

#endif /* LIBRBR_RBRGEN4REALTIME_H */
