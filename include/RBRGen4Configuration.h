/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file RBRGen4Configuration.h
 *
 * \brief Instrument commands and structures pertaining to instrument
 * configuration information and calibration.
 */

#ifndef LIBRBR_RBRGEN4CONFIGURATION_H
#define LIBRBR_RBRGEN4CONFIGURATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "RBRGen4.h"

/**
 * \brief The maximum number of coefficients in a calibration group.
 *
 * All three groups share one pool of this size on the instrument, so the
 * three counts sum to no more than this.
 *
 * \see RBRGen4Calibration.a
 * \see RBRGen4Calibration.b
 * \see RBRGen4Calibration.m
 */
#define RBRGEN4_CALIBRATION_COEFFICIENT_MAX 14

/**
 * \brief The maximum number of characters in a calibration equation name.
 *
 * Does not include any null terminator.
 *
 * \see RBRGen4Calibration.equation
 */
#define RBRGEN4_CALIBRATION_EQUATION_MAX 31

/**
 * \brief The coefficient groups RBRGen4_setCalibration() can write.
 *
 * One `calibration` command sets the coefficients of a single group.
 *
 * \see RBRGen4_setCalibration()
 */
typedef enum RBRGen4CalibrationGroup {
    /** Neither group: the date, the offset and the slope alone. */
    RBRGEN4_CALIBRATION_GROUP_NONE,
    /** The a coefficients, which any user may change. */
    RBRGEN4_CALIBRATION_GROUP_A,
    /** The b coefficients, which only RBR or an expert should change. */
    RBRGEN4_CALIBRATION_GROUP_B,
    /** The number of specific groups. */
    RBRGEN4_CALIBRATION_GROUP_COUNT,
} RBRGen4CalibrationGroup;

/**
 * \brief `calibration <channel_label>` command parameters.
 *
 * The number and kind of coefficients depend on the channel's equation.
 * Coefficients the equation does not use are absent from the response and the
 * instrument rejects them, so a group's count bounds what is present.
 *
 * \see RBRGen4Channel
 * \see RBRGen4_getCalibration()
 * \see RBRGen4_setCalibration()
 */
typedef struct RBRGen4Calibration {
    /**
     * \brief The label of the channel the calibration belongs to.
     *
     * Set by the caller to select the calibration to read; see
     * RBRGen4_getCalibration(). Calibrations are one to one with
     * channels and cannot be created or deleted.
     */
    char label[RBRGEN4_LABEL_NAME_MAX + 1];

    /**
     * \brief The formula used to convert raw readings to physical units.
     *
     * E.g. `temperature`, `linear`, `depth`.
     *
     * \readonly
     */
    char equation[RBRGEN4_CALIBRATION_EQUATION_MAX + 1];

    /**
     * \brief The date and time of the calibration, or #RBRGEN4_NOT_SET.
     *
     * #RBRGEN4_DATETIME_MIN, which the instrument reports as
     * `20000101000000`, means the channel has never been calibrated.
     *
     * #RBRGEN4_NOT_SET leaves the date out of the command: the instrument then
     * stamps the current time when a coefficient changes. A getter sets it
     * when the instrument reports no date.
     *
     * \warning Writing back a calibration as it was read keeps its old date.
     * When you change a coefficient, set a new date or #RBRGEN4_NOT_SET.
     */
    RBRGen4DateTime dateTime;

    /**
     * \brief A linear offset applied to the final value.
     *
     * Not part of the calibration proper; provided for a rough field
     * correction when a recalibration is not possible.
     */
    float userOffset;

    /**
     * \brief A linear slope applied to the final value.
     *
     * Not part of the calibration proper; provided for a rough field
     * correction when a recalibration is not possible.
     */
    float userSlope;

    /** \brief The number of a coefficients the equation uses. */
    int32_t aCount;

    /** \brief The a coefficients. */
    float a[RBRGEN4_CALIBRATION_COEFFICIENT_MAX];

    /** \brief The number of b coefficients the equation uses. */
    int32_t bCount;

    /** \brief The b coefficients; only RBR or an expert should change them. */
    float b[RBRGEN4_CALIBRATION_COEFFICIENT_MAX];

    /**
     * \brief One more than the index of the last m reference set; 0 when none
     * is.
     *
     * \readonly
     */
    int32_t mCount;

    /**
     * \brief The cross-channel references the equation takes as inputs.
     *
     * Each is the label of another channel, a `param_`-prefixed name from the
     * `parameters` command, or `internal`. A reference reported as `none` is
     * empty. They are set at the factory, and never sent.
     *
     * \readonly
     * \see RBRGen4_getParameters()
     */
    char m[RBRGEN4_CALIBRATION_COEFFICIENT_MAX][RBRGEN4_LABEL_NAME_MAX + 1];
} RBRGen4Calibration;

/**
 * \brief Whether a channel carries a measurement or an instrument housekeeping
 * value.
 *
 * \see RBRGen4Channel
 */
typedef enum RBRGen4ChannelNature {
    /** The channel measures a physical parameter. */
    RBRGEN4_CHANNEL_NATURE_SCIENTIFIC,
    /** The channel reports an instrument housekeeping value. */
    RBRGEN4_CHANNEL_NATURE_SYSTEM,
    /** The number of specific channel natures. */
    RBRGEN4_CHANNEL_NATURE_COUNT,
    /** An unknown or unrecognized channel nature. */
    RBRGEN4_UNKNOWN_CHANNEL_NATURE,
} RBRGen4ChannelNature;

/**
 * \brief Get a human-readable string name for a channel nature.
 *
 * \param [in] nature the channel nature
 * \return a string name for the channel nature
 * \see RBRGen4Error_name() for a description of the format of names
 */
const char *RBRGen4ChannelNature_name(RBRGen4ChannelNature nature);

/**
 * \brief Instrument `channel <channel_label>` command parameters.
 *
 * \see RBRGen4_getChannel()
 * \see RBRGen4_setChannel()
 */
typedef struct RBRGen4Channel {
    /**
     * \brief The channel's label.
     *
     * Set by the caller to select the channel to read; see
     * RBRGen4_getChannel().
     */
    char label[RBRGEN4_LABEL_NAME_MAX + 1];

    /**
     * \brief A short, pre-defined generic name for the installed channel.
     *
     * E.g. `temp006`, `pres003`, `dpth001`.
     *
     * \readonly
     */
    char type[RBRGEN4_CHANNEL_TYPE_MAX + 1];

    /**
     * \brief Settling time in milliseconds; zero on a derived channel.
     *
     * \readonly
     */
    RBRGen4Period settlingTime;

    /**
     * \brief Measuring time in milliseconds; zero on a derived channel.
     *
     * \readonly
     */
    RBRGen4Period measuringTime;

    /**
     * \brief Read-out time in milliseconds; zero on a derived channel.
     *
     * \readonly
     */
    RBRGen4Period readOutTime;

    /**
     * \brief The unit in which processed data is reported.
     *
     * The only parameter of the command a caller may change: printable ASCII
     * characters other than a space, such as `C`, `mS/cm` or `%`.
     */
    char userUnits[RBRGEN4_CHANNEL_UNIT_MAX + 1];

    /**
     * \brief Whether the channel measures or reports housekeeping.
     *
     * \readonly
     */
    RBRGen4ChannelNature nature;

    /**
     * \brief `datatype`: the type in which the channel's readings are stored
     * and streamed.
     *
     * #RBRGEN4_UNKNOWN_DATA_TYPE when the instrument does not report it, as
     * before API 3.0, or reports one this library does not know. It describes
     * the channel's column in a sample: see RBRGen4Sample.dataTypes.
     *
     * \readonly
     */
    RBRGen4DataType dataType;

    /**
     * \brief Whether the channel is computed from other channels rather than
     * measured.
     *
     * \readonly
     */
    bool derived;
} RBRGen4Channel;

/**
 * \brief `channel` command parameters. The `list` is stored in a user provided
 * buffer (#pool).
 *
 * \see RBRGen4_getChannelPool()
 * \see RBRGen4_getChannelPoolByNature()
 */
typedef struct RBRGen4ChannelPool {
    /** \brief The number of channels #pool can hold. */
    int32_t size;

    /**
     * \brief The number of channels stored in #pool. Never exceeds #size.
     *
     * \see RBRGen4_getChannelCount() for the number the instrument has.
     */
    int32_t len;

    /**
     * \brief User provided buffer of the channels reported.
     *
     * Discovery reports nothing but the labels; read a channel's parameters
     * with RBRGen4_getChannel().
     */
    RBRGen4Channel *pool;
} RBRGen4ChannelPool;

/**
 * \brief Populate the parameters of a channel.
 *
 * \command{channel <channel_label>}
 *
 * The caller sets RBRGen4Channel.label to select the channel to
 * read.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] channel the channel to read, selected by its label
 * \return #RBRGEN4_SUCCESS when the channel is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the channel does not exist, or another hardware error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case: nothing is sent
 * \see RBRGen4_getChannelPool()
 * \see RBRGen4_setChannel()
 */
RBRGen4Error RBRGen4_getChannel(RBRGen4 *conn, RBRGen4Channel *channel);

/**
 * \brief Update a channel's user units.
 *
 * \command{channel <channel_label>}
 *
 * RBRGen4Channel.userUnits is the only parameter of the command a
 * caller may change; every other field of the structure is read-only. Read
 * the channel with RBRGen4_getChannel(), change the units, and write
 * the structure back.
 *
 * \param [in] conn the instrument connection
 * \param [in] channel the channel to write, selected by its label
 * \return #RBRGEN4_SUCCESS when the channel is successfully written
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the channel cannot be changed, or another hardware error
 *         occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case, or the units are empty or hold a
 *         space, a control character, DEL or a byte from 0x80 on: nothing is sent
 * \see RBRGen4_getChannel()
 */
RBRGen4Error RBRGen4_setChannel(RBRGen4 *conn, const RBRGen4Channel *channel);

/**
 * \brief Read the labels of the channels configured on the instrument.
 *
 * \command{channel}
 *
 * Reports nothing but the labels: the rest of each entry reads as
 * RBRGen4_getChannel() leaves what the instrument does not report, its nature
 * and datatype as unknown. Read a channel's parameters with
 * RBRGen4_getChannel().
 *
 * \param [in] conn the instrument connection
 * \param [in,out] channelPool the channels present, labels only
 * \return #RBRGEN4_SUCCESS when the pool is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the channel pool cannot be read, or another hardware error
 *         occurs
 * \return #RBRGEN4_TRUNCATED when \a channelPool cannot hold every reported channel, the first
 *         RBRGen4ChannelPool.size being stored, or a channel label is longer than
 *         #RBRGEN4_LABEL_NAME_MAX, what fits being stored
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a channelPool has no storage
 * \see RBRGen4_getChannelPoolByNature()
 */
RBRGen4Error RBRGen4_getChannelPool(RBRGen4 *conn, RBRGen4ChannelPool *channelPool);

/**
 * \brief Read the labels of the channels of one nature.
 *
 * \par Command:
 * `channel scientific` or `channel system`
 *
 * Reports nothing but the labels: the rest of each entry reads as
 * RBRGen4_getChannel() leaves what the instrument does not report, its nature
 * and datatype as unknown. Read a channel's parameters with
 * RBRGen4_getChannel().
 *
 * \param [in] conn the instrument connection
 * \param [in] nature the nature of the channels to report
 * \param [in,out] channelPool the channels present, labels only
 * \return #RBRGEN4_SUCCESS when the pool is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the channel pool cannot be read, or another hardware error
 *         occurs
 * \return #RBRGEN4_TRUNCATED when \a channelPool cannot hold every reported channel, the first
 *         RBRGen4ChannelPool.size being stored, or a channel label is longer than
 *         #RBRGEN4_LABEL_NAME_MAX, what fits being stored
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the nature is not one the command accepts, or
 *         \a channelPool has no storage
 * \see RBRGen4_getChannelPool()
 */
RBRGen4Error RBRGen4_getChannelPoolByNature(RBRGen4 *conn, RBRGen4ChannelNature nature,
                                            RBRGen4ChannelPool *channelPool);

/**
 * \brief Read the number of channels present on the instrument.
 *
 * \command{channel count}
 *
 * \param [in] conn the instrument connection
 * \param [out] count the number of channels present
 * \return #RBRGEN4_SUCCESS when the count is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the count cannot be read, or another hardware error occurs
 * \see RBRGen4_getChannelPool()
 */
RBRGen4Error RBRGen4_getChannelCount(RBRGen4 *conn, int32_t *count);

/**
 * \brief Read a channel's calibration.
 *
 * \command{calibration <channel_label>}
 *
 * The caller sets RBRGen4Calibration.label to select the channel.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] calibration the calibration to read, selected by its label
 * \return #RBRGEN4_SUCCESS when the calibration is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the channel does not exist, or another hardware error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case: nothing is sent; or when the
 *         reported date is not in the range of RBRGen4DateTime
 * \see RBRGen4_setCalibration()
 */
RBRGen4Error RBRGen4_getCalibration(RBRGen4 *conn, RBRGen4Calibration *calibration);

/**
 * \brief Update a channel's calibration.
 *
 * \command{calibration <channel_label>}
 *
 * Sends the date, if set, the offset, the slope, and the coefficients of
 * \a group. The instrument takes one group per command, so writing both takes
 * two calls. Read the calibration with RBRGen4_getCalibration(), change what
 * you need, and write the structure back: the counts read there are what
 * bounds the coefficients sent.
 *
 * A calibration written back with the date it was read with keeps that date:
 * when you change a coefficient, set RBRGen4Calibration.dateTime to a new
 * date, or to #RBRGEN4_NOT_SET for the instrument to stamp the current time.
 *
 * The equation and the m references are read-only and never sent.
 *
 * \param [in] conn the instrument connection
 * \param [in] calibration the calibration to write, selected by its label
 * \param [in] group the group whose coefficients to write, or #RBRGEN4_CALIBRATION_GROUP_NONE; the
 *             b group is for RBR or an expert
 * \return #RBRGEN4_SUCCESS when the calibration is successfully written
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the calibration cannot be changed, or another hardware error
 *         occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case, the group is not a real value, its
 *         coefficient count is out of range, or the date is neither #RBRGEN4_NOT_SET nor in the
 *         range of RBRGen4DateTime: nothing is sent
 * \see RBRGen4_getCalibration()
 */
RBRGen4Error RBRGen4_setCalibration(RBRGen4 *conn, const RBRGen4Calibration *calibration,
                                    RBRGen4CalibrationGroup group);

/**
 * \brief The state of a `settings` parameter the instrument may not offer.
 *
 * \see RBRGen4Settings.prompt
 * \see RBRGen4Settings.confirmation
 * \see RBRGen4Settings.busyIndicator
 */
typedef enum RBRGen4SettingsState {
    /** The setting is off. */
    RBRGEN4_SETTINGS_STATE_OFF,
    /** The setting is on. */
    RBRGEN4_SETTINGS_STATE_ON,
    /** The number of specific setting states. */
    RBRGEN4_SETTINGS_STATE_COUNT,
    /** The parameter is not available on this instrument. */
    RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
    /** The parameter was reported with a value the library does not know. */
    RBRGEN4_UNKNOWN_SETTINGS_STATE,
} RBRGen4SettingsState;

/**
 * \brief Get a human-readable string name for a setting state.
 *
 * \param [in] state the setting state
 * \return a string name for the setting state
 * \see RBRGen4Error_name() for a description of the format of names
 */
const char *RBRGen4SettingsState_name(RBRGen4SettingsState state);

/**
 * \brief Instrument `settings` command parameters.
 *
 * \see RBRGen4_getSettings()
 * \see RBRGen4_setSettings()
 */
typedef struct RBRGen4Settings {
    /**
     * \brief Whether the instrument returns the "Ready:" prompt following a
     * response.
     */
    RBRGen4SettingsState prompt;

    /**
     * \brief Whether the instrument returns a response from a create or
     * set/modify operation to verify the new state.
     */
    RBRGen4SettingsState confirmation;

    /**
     * \brief Whether the instrument sends a busy indicator, a line holding a
     * period alone, once a second while a command runs longer than that.
     *
     * libRBR skips each such line and restarts its wait for the reply, so
     * with the indicator on, a command which outlasts the timeout succeeds
     * while the instrument reports it busy. See the Timeouts page of the
     * documentation. A new instrument's is off.
     */
    RBRGen4SettingsState busyIndicator;

    /**
     * \brief The delay in milliseconds between the completion of a poll and
     * the removal of sensor power.
     */
    RBRGen4Period pollPowerOffDelay;
} RBRGen4Settings;

/**
 * \brief Get miscellaneous logger settings.
 *
 * \command{settings}
 *
 * A parameter the instrument does not report is set to
 * #RBRGEN4_SETTINGS_STATE_UNAVAILABLE, and one reported with a value the
 * library does not know to #RBRGEN4_UNKNOWN_SETTINGS_STATE.
 *
 * \param [in] conn the instrument connection
 * \param [out] settings the logger settings
 * \return #RBRGEN4_SUCCESS when the setting is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \see RBRGen4_setSettings()
 */
RBRGen4Error RBRGen4_getSettings(RBRGen4 *conn, RBRGen4Settings *settings);

/**
 * \brief Set the miscellaneous logger settings.
 *
 * \command{settings}
 *
 * A parameter in #RBRGEN4_SETTINGS_STATE_UNAVAILABLE is left out of the
 * command, so settings read back from an instrument can be written to it
 * unchanged.
 *
 * \warning With RBRGen4Settings.confirmation #RBRGEN4_SETTINGS_STATE_OFF, this
 * function only sends the command, as the instrument does not answer it:
 * #RBRGEN4_SUCCESS means sent, and a refusal is returned by the next call which
 * waits for a reply. From then on, a set, a create or a delete gets no reply
 * unless it is refused, so its function returns #RBRGEN4_TIMEOUT although it
 * took effect. Getters still work. To turn confirmation back on, call this
 * function with #RBRGEN4_SETTINGS_STATE_ON, which is answered.
 *
 * \param [in] conn the instrument connection
 * \param [in] settings the values for the settings in the logger
 * \return #RBRGEN4_SUCCESS when the setting is successfully written, or only sent when it turns
 *         confirmation off
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the settings cannot be changed, or when a parameter is set
 *         where the instrument does not offer it, or another hardware error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the power-off delay is negative, or a setting state
 *         is unknown
 * \see RBRGen4_getSettings()
 */
RBRGen4Error RBRGen4_setSettings(RBRGen4 *conn, const RBRGen4Settings *settings);

/**
 * \brief Instrument `settings castdetection` command parameters: how casts are
 * detected for the schedules with RBRGen4Schedule.castDetection on.
 *
 * An empty reference is a value, not a parameter left out:
 * RBRGen4_setCastDetectionSettings() clears the instrument's. Start from
 * RBRGen4_getCastDetectionSettings() rather than from a zeroed structure.
 *
 * \see RBRGen4_getCastDetectionSettings()
 * \see RBRGen4_setCastDetectionSettings()
 */
typedef struct RBRGen4CastDetectionSettings {
    /**
     * \brief `presreference`: the label of the channel used as the pressure
     * reference, an absolute or a sea pressure channel.
     *
     * Empty when there is none (`null`), the default. One must be set before
     * a schedule with RBRGen4Schedule.castDetection on is deployed.
     */
    RBRGen4Label presReference;

    /**
     * \brief `condreference`: the label of the channel used as the
     * conductivity reference.
     *
     * Optional: with one, a conductivity below #condThreshold also ends a
     * cast. Empty when there is none (`null`), the default.
     */
    RBRGen4Label condReference;

    /**
     * \brief `presthreshold`: the change in pressure which begins or ends a
     * cast, in the pressure reference's units.
     *
     * From 0.1 to 10; the default is 3. NaN when it is not reported.
     */
    float presThreshold;

    /**
     * \brief `condthreshold`: the conductivity above which the instrument is
     * taken to be in the water, in the conductivity reference's units.
     *
     * From 0.01 to 1; the default is 0.05. NaN when it is not reported.
     */
    float condThreshold;

    /**
     * \brief `refperiod`: the time in milliseconds between samples of the
     * references.
     *
     * The default is 1000. #RBRGEN4_NOT_SET when it is not reported.
     */
    RBRGen4Period refPeriod;
} RBRGen4CastDetectionSettings;

/**
 * \brief Get how the instrument detects casts.
 *
 * \command{settings castdetection}
 *
 * \param [in] conn the instrument connection
 * \param [out] settings the cast detection settings
 * \return #RBRGEN4_SUCCESS when the settings are successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \return #RBRGEN4_TRUNCATED when a reference is longer than #RBRGEN4_LABEL_NAME_MAX, what fits
 *         being stored; the rest of the settings are still read
 * \see RBRGen4_setCastDetectionSettings()
 */
RBRGen4Error RBRGen4_getCastDetectionSettings(RBRGen4 *conn,
                                              RBRGen4CastDetectionSettings *settings);

/**
 * \brief Set how the instrument detects casts.
 *
 * \command{settings castdetection}
 *
 * Both references are always sent, an empty one as `null`, which clears it: it
 * is the only way to clear one, and unlike the empty references of
 * RBRGen4_setSubschedule() and RBRGen4_setNotifier(), which are left out. A
 * threshold which is NaN and a period of #RBRGEN4_NOT_SET are left out. So
 * settings read back from an instrument can be written to it unchanged, but
 * those of a failed read, or a zeroed structure, clear both references.
 *
 * A write is not atomic when the instrument refuses a value: the parameters
 * before the refused one in the command are applied. The library does not
 * check the ranges of the thresholds and the period.
 *
 * \param [in] conn the instrument connection
 * \param [in] settings the cast detection settings
 * \return #RBRGEN4_SUCCESS when the settings are successfully written
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when a deployment is enabled, the instrument refuses a value, or
 *         another hardware error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when a reference holds a space, a control character, DEL
 *         or a byte from 0x80 on: nothing is sent
 * \see RBRGen4_getCastDetectionSettings()
 * \see RBRGen4Schedule.castDetection
 */
RBRGen4Error RBRGen4_setCastDetectionSettings(RBRGen4 *conn,
                                              const RBRGen4CastDetectionSettings *settings);

/**
 * \brief `parameters` command parameters.
 *
 * \see RBRGen4_getParameters()
 * \see RBRGen4_setParameters()
 */
typedef struct RBRGen4Parameters {
    /**
     * \brief The temperature coefficient used to correct the derived channel
     * for specific conductivity to 25°C. Its value depends on the ionic
     * composition of the water being monitored, and should be set to an
     * appropriate value for best results.
     * A typical range of values is 0.0191 to 0.0214, with the lower end
     * suitable for KCl solutions and the upper end for NaCl solutions.
     */
    float specCondTempCo;
    /** \brief The height above the seabed in metres at which the logger
     * is deployed. This is a user-entered parameter which is required by
     * host software to calculate statistics and parameters for
     * wave analysis. Can be ignored if not used. */
    float altitude;
    /** \brief Below are default parameter values, to be used when the logger does
     * not have a channel which measures the named parameter, but one or more
     * cross-channel calibration equations requires it as an input.
     * Temperature in °C, default value 15.0.
     */
    float temperature;
    /** \brief Absolute pressure in dbar, default value 10.132501 (1 standard atmosphere). */
    float pressure;
    /** \brief Atmospheric pressure in dbar, default value 10.132501. */
    float atmosphere;
    /** \brief Water density in g/cm3, default value 1.026021. */
    float density;
    /** \brief Salinity in PSU, default value 35. */
    float salinity;
    /** \brief The average sound speed in m/s, default value 1506.8. */
    float avgSoundSpeed;
} RBRGen4Parameters;

/**
 * \brief Get parameters which may be required when computing calibrated output.
 *
 * \command{parameters}
 *
 * \param [in] conn the instrument connection
 * \param [out] parameters the parameters in the logger
 * \return #RBRGEN4_SUCCESS when the parameters are successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \see RBRGen4_setParameters()
 */
RBRGen4Error RBRGen4_getParameters(RBRGen4 *conn, RBRGen4Parameters *parameters);

/**
 * \brief Set parameters which may be required when computing calibrated output.
 *
 * \command{parameters}
 *
 * Every parameter is sent, a NaN included: unlike RBRGen4_setSubschedule(),
 * this function leaves nothing out. Read the parameters with
 * RBRGen4_getParameters(), change what you need, and write them back.
 *
 * \param [in] conn the instrument connection
 * \param [in] parameters the values for the parameters in the logger
 * \return #RBRGEN4_SUCCESS when the parameters are successfully written
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the parameters cannot be changed, or another hardware error
 *         occurs
 * \see RBRGen4_getParameters()
 */
RBRGen4Error RBRGen4_setParameters(RBRGen4 *conn, const RBRGen4Parameters *parameters);

/**
 * \brief `group <group_label>` command parameters.
 *
 * \see RBRGen4GroupPool
 * \see RBRGen4_getGroup()
 * \see RBRGen4_setGroup()
 */
typedef struct RBRGen4Group {
    /**
     * \brief The group's label.
     *
     * Set by the caller to select the group to read.
     */
    char label[RBRGEN4_LABEL_NAME_MAX + 1];
} RBRGen4Group;

/**
 * \brief Read the channels in a group.
 *
 * \command{group <group_label>}
 *
 * The caller sets RBRGen4Group.label to select the group to read.
 * The group's channels are written to \a channelList when it is given: each
 * a channel label, or an aggregate channel such as `mean_f32(temperature_00)`.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] group the group to read, selected by its label
 * \param [in,out] channelList the channels in the group, or `NULL` to skip them
 * \return #RBRGEN4_SUCCESS when the group is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the group does not exist, or another hardware error occurs
 * \return #RBRGEN4_TRUNCATED when \a channelList cannot hold every reported channel, the first
 *         RBRGen4ChannelReferenceList.size being stored, or a channel is longer than
 *         #RBRGEN4_CHANNEL_REFERENCE_MAX, what fits being stored
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case, or \a channelList is given without
 *         storage: nothing is sent
 * \see RBRGen4_getGroupPool()
 * \see RBRGen4_setGroup()
 */
RBRGen4Error RBRGen4_getGroup(RBRGen4 *conn, RBRGen4Group *group,
                              RBRGen4ChannelReferenceList *channelList);

/**
 * \brief Set the channels in a group.
 *
 * \command{group <group_label>}
 *
 * Sends `channellist`, the only writable parameter. An entry of
 * \a channelList is a channel label, or an aggregate channel such as
 * `mean_f32(temperature_00)`. An empty \a channelList sends `none`.
 *
 * \param [in] conn the instrument connection
 * \param [in] group the group to write, selected by its label
 * \param [in] channelList the channels to put in the group
 * \return #RBRGEN4_SUCCESS when the group is successfully written
 * \return #RBRGEN4_COMMAND_TOO_LONG when the list does not fit the command
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the group cannot be written, or another hardware error
 *         occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case, \a channelList is `NULL`, its
 *         length does not fit its array, or a channel is empty or holds a space, a control
 *         character, DEL or a byte from 0x80 on: nothing is sent
 * \see RBRGen4_getGroup()
 */
RBRGen4Error RBRGen4_setGroup(RBRGen4 *conn, const RBRGen4Group *group,
                              const RBRGen4ChannelReferenceList *channelList);

/**
 * \brief `group` command parameters. The `list` is stored in a user provided
 * buffer (#pool).
 *
 * \see RBRGen4_getGroupPool()
 */
typedef struct RBRGen4GroupPool {
    /** \brief The number of groups #pool can hold. */
    int32_t size;

    /**
     * \brief The number of groups stored in #pool. Never exceeds #size.
     *
     * \see RBRGen4_getGroupCount() for the number the instrument has.
     * \see RBRGen4_getGroupMaxCount() for the number it can hold.
     */
    int32_t len;

    /** \brief User provided buffer of the groups defined. */
    RBRGen4Group *pool;
} RBRGen4GroupPool;

/**
 * \brief Populate the pool of the instrument's groups.
 *
 * \command{group}
 *
 * Only the labels are reported; read a group's parameters with
 * RBRGen4_getGroup().
 *
 * \param [in] conn the instrument connection
 * \param [in,out] groupPool the groups defined, labels only
 * \return #RBRGEN4_SUCCESS when the groups are successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \return #RBRGEN4_TRUNCATED when \a groupPool cannot hold every reported group, the first
 *         RBRGen4GroupPool.size being stored, or a group label is longer than
 *         #RBRGEN4_LABEL_NAME_MAX, what fits being stored
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a groupPool has no storage
 * \see RBRGen4_getGroup()
 */
RBRGen4Error RBRGen4_getGroupPool(RBRGen4 *conn, RBRGen4GroupPool *groupPool);

/**
 * \brief Read the number of groups defined on the instrument.
 *
 * \command{group count}
 *
 * \param [in] conn the instrument connection
 * \param [out] count the number of groups defined
 * \return #RBRGEN4_SUCCESS when the count is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the count cannot be read, or another hardware error occurs
 * \see RBRGen4_getGroupPool()
 * \see RBRGen4_getGroupMaxCount()
 */
RBRGen4Error RBRGen4_getGroupCount(RBRGen4 *conn, int32_t *count);

/**
 * \brief Read the maximum number of groups the instrument can hold.
 *
 * \command{group maxcount}
 *
 * \param [in] conn the instrument connection
 * \param [out] maxCount the maximum number of groups
 * \return #RBRGEN4_SUCCESS when the maximum is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the maximum cannot be read, or another hardware error occurs
 * \see RBRGen4_getGroupCount()
 */
RBRGen4Error RBRGen4_getGroupMaxCount(RBRGen4 *conn, int32_t *maxCount);

/**
 * \brief Create an empty group.
 *
 * \command{group create <group_label>}
 *
 * Add channels with RBRGen4_setGroup().
 *
 * \param [in] conn the instrument connection
 * \param [in] label the label to give the new group
 * \return #RBRGEN4_SUCCESS when the group is successfully created
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the group cannot be created, or another hardware error
 *         occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is NULL or empty, holds a character other
 *         than a letter, a digit, `_` or `-`, or is `all` in any case, which the API reserves:
 *         nothing is sent
 * \see RBRGen4_deleteGroup()
 */
RBRGen4Error RBRGen4_createGroup(RBRGen4 *conn, const char *label);

/**
 * \brief Delete a group.
 *
 * \command{group delete <group_label>}
 *
 * \param [in] conn the instrument connection
 * \param [in] label the label of the group to delete
 * \return #RBRGEN4_SUCCESS when the group is successfully deleted
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the group does not exist, or another hardware error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is NULL or empty, holds a character other
 *         than a letter, a digit, `_` or `-`, or is `all` in any case, which the API reserves:
 *         nothing is sent (use RBRGen4_deleteGroupAll() to delete every one)
 * \see RBRGen4_deleteGroupAll()
 * \see RBRGen4_createGroup()
 */
RBRGen4Error RBRGen4_deleteGroup(RBRGen4 *conn, const char *label);

/**
 * \brief Delete every group.
 *
 * \command{group delete all}
 *
 * \param [in] conn the instrument connection
 * \return #RBRGEN4_SUCCESS when the groups are successfully deleted
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \see RBRGen4_deleteGroup()
 */
RBRGen4Error RBRGen4_deleteGroupAll(RBRGen4 *conn);

/**
 * \brief Whether a schedule's data is stored in memory.
 *
 * \see RBRGen4Schedule.storage
 */
typedef enum RBRGen4ScheduleStorage {
    /** Data for this schedule is not stored in memory. */
    RBRGEN4_SCHEDULE_STORAGE_OFF,
    /** Data for this schedule is stored in memory. */
    RBRGEN4_SCHEDULE_STORAGE_ON,
    /** The number of specific storage states. */
    RBRGEN4_SCHEDULE_STORAGE_COUNT,
    /** The parameter is not available on this instrument. */
    RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
    /** The parameter was reported with a value the library does not know. */
    RBRGEN4_UNKNOWN_SCHEDULE_STORAGE,
} RBRGen4ScheduleStorage;

/**
 * \brief Get a human-readable string name for a storage state.
 *
 * \param [in] storage the storage state
 * \return a string name for the storage state
 * \see RBRGen4Error_name() for a description of the format of names
 */
const char *RBRGen4ScheduleStorage_name(RBRGen4ScheduleStorage storage);

/**
 * \brief Destinations for a schedule's real-time data.
 *
 * \see RBRGen4Schedule.stream
 */
typedef enum RBRGen4ScheduleStream {
    /** Data for this schedule is not streamed in real time. */
    RBRGEN4_SCHEDULE_STREAM_OFF,
    /** Data for this schedule is streamed over the USB CDC link. */
    RBRGEN4_SCHEDULE_STREAM_USB,
    /** Data for this schedule is streamed over the serial link. */
    RBRGEN4_SCHEDULE_STREAM_SERIAL,
    /**
     * Data for this schedule is streamed over the Wi-Fi link. On the L4 only,
     * and only while the `wifi` permission is allowed.
     */
    RBRGEN4_SCHEDULE_STREAM_WIFI,
    /** The number of specific stream destinations. */
    RBRGEN4_SCHEDULE_STREAM_COUNT,
    /** An unknown or unrecognized stream destination. */
    RBRGEN4_UNKNOWN_SCHEDULE_STREAM,
} RBRGen4ScheduleStream;

/**
 * \brief Get a human-readable string name for a stream destination.
 *
 * \param [in] stream the stream destination
 * \return a string name for the stream destination
 * \see RBRGen4Error_name() for a description of the format of names
 */
const char *RBRGen4ScheduleStream_name(RBRGen4ScheduleStream stream);

/**
 * \brief A schedule's exit condition, counted in cycles.
 *
 * One cycle runs each of the schedule's sub-schedules once, in order. A
 * completed schedule samples nothing more until the deployment is enabled
 * again.
 *
 * \see RBRGen4Schedule.repeat
 */
typedef enum RBRGen4ScheduleRepeat {
    /** The schedule completes after one cycle; a new schedule's rule. */
    RBRGEN4_SCHEDULE_REPEAT_OFF,
    /**
     * The schedule completes after RBRGen4Schedule.repeatCount cycles: the
     * rule `count`, named with `_VALUE` because #RBRGEN4_SCHEDULE_REPEAT_COUNT
     * is, as in every enum of the library, the number of rules.
     */
    RBRGEN4_SCHEDULE_REPEAT_COUNT_VALUE,
    /** The schedule never completes. */
    RBRGEN4_SCHEDULE_REPEAT_INF,
    /** The number of specific repeat rules. */
    RBRGEN4_SCHEDULE_REPEAT_COUNT,
    /** An unknown or unrecognized repeat rule. */
    RBRGEN4_UNKNOWN_SCHEDULE_REPEAT,
} RBRGen4ScheduleRepeat;

/**
 * \brief Get a human-readable string name for a repeat rule.
 *
 * \param [in] repeat the repeat rule
 * \return a string name for the repeat rule
 * \see RBRGen4Error_name() for a description of the format of names
 */
const char *RBRGen4ScheduleRepeat_name(RBRGen4ScheduleRepeat repeat);

/**
 * \brief `schedule <schedule_label>` command parameters.
 *
 * Start from RBRGen4_getSchedule(), of a newly created schedule for the
 * instrument's defaults, rather than from a zeroed structure: zero is a value
 * RBRGen4_setSchedule() sends, and for RBRGen4Schedule.storage it is
 * #RBRGEN4_SCHEDULE_STORAGE_OFF, which stores no data. To write a schedule's
 * lists alone, read the schedule first too.
 *
 * \see RBRGen4SchedulePool
 * \see RBRGen4_getSchedule()
 * \see RBRGen4_setSchedule()
 */
typedef struct RBRGen4Schedule {
    /**
     * \brief The schedule's label.
     *
     * Set by the caller to select the schedule to read.
     */
    char label[RBRGEN4_LABEL_NAME_MAX + 1];

    /** \brief Where the schedule's data is streamed in real time. */
    RBRGen4ScheduleStream stream;

    /** \brief Whether the schedule's data is stored in memory. */
    RBRGen4ScheduleStorage storage;

    /**
     * \brief `castdetection`: whether up- and downcasts are detected.
     *
     * It needs a pressure reference, which a new instrument does not have: set
     * RBRGen4CastDetectionSettings.presReference before the schedule is
     * deployed.
     *
     * \see RBRGen4_setCastDetectionSettings()
     */
    bool castDetection;

    /** \brief `repeat`: when the schedule completes. */
    RBRGen4ScheduleRepeat repeat;

    /**
     * \brief `repeatcount`: the number of cycles the schedule runs with
     * #RBRGEN4_SCHEDULE_REPEAT_COUNT_VALUE, or #RBRGEN4_NOT_SET.
     *
     * The instrument reports and takes it only with
     * #RBRGEN4_SCHEDULE_REPEAT_COUNT_VALUE. A getter sets #RBRGEN4_NOT_SET when it
     * is not reported, as with any other rule, or reported as not set yet
     * (`na`). A setter sends it only with that rule and a count other than
     * #RBRGEN4_NOT_SET; a count below 1 is sent, and the instrument refuses
     * it. The API gives the count no maximum, so it is 64 bits wide. The L4
     * firmware takes counts up to 4294967294, and stores 4294967295 as not
     * set: it reports `na` for it.
     */
    int64_t repeatCount;
} RBRGen4Schedule;

/**
 * \brief Populate the parameters of a schedule.
 *
 * \command{schedule <schedule_label>}
 *
 * The caller sets RBRGen4Schedule.label to select the schedule.
 * The labels of each of its lists are written to the matching list when that
 * list is given; a `NULL` list is not read. An empty list, reported as `none`,
 * has a length of zero.
 *
 * `storage` is set to #RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE where the
 * instrument does not report it, and `repeatCount` to #RBRGEN4_NOT_SET where
 * it is not reported or not set. A parameter reported with a value the
 * library does not know is set to its `UNKNOWN` state.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] schedule the schedule to read, selected by its label
 * \param [in,out] groupList `grouplist`: the groups whose channels the schedule samples, in the
 *                 order their channels are streamed and stored; or `NULL`, not to read it
 * \param [in,out] subscheduleList `subschedulelist`: the sub-schedules the schedule runs, in
 *                 order; or `NULL`, not to read it
 * \param [in,out] onExit `onexit`: the messages published, in order, when the schedule
 *                 completes; or `NULL`, not to read it
 * \return #RBRGEN4_SUCCESS when the schedule is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the schedule does not exist, or another hardware error
 *         occurs
 * \return #RBRGEN4_TRUNCATED when a list cannot hold every reported label, the first
 *         RBRGen4LabelList.size being stored, or a label is longer than its entry, what fits
 *         being stored; the rest of the schedule is still read
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case, or a list is given without
 *         storage: nothing is sent
 * \see RBRGen4_getSchedulePool()
 * \see RBRGen4_setSchedule()
 */
RBRGen4Error RBRGen4_getSchedule(RBRGen4 *conn, RBRGen4Schedule *schedule,
                                 RBRGen4LabelList *groupList, RBRGen4LabelList *subscheduleList,
                                 RBRGen4LabelList *onExit);

/**
 * \brief Set the parameters of a schedule.
 *
 * \command{schedule <schedule_label>}
 *
 * A `storage` of #RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE is left out of the
 * command, so a schedule read back from an instrument can be written to it
 * unchanged. So is a `repeatcount` of #RBRGEN4_NOT_SET, or with any rule
 * other than #RBRGEN4_SCHEDULE_REPEAT_COUNT_VALUE. Any other count is sent: one
 * below 1 is refused by the instrument.
 *
 * Each list given is sent, an empty one as `none`; a `NULL` list leaves the
 * instrument's list as it is. The lists are only read, so lists the
 * application keeps `const` can be given.
 * Three long lists make a long command: give the connection a command buffer
 * that can hold it (RBRGen4_setCommandBuffer()).
 *
 * A write is not atomic when the instrument refuses a value: the parameters
 * before the refused one in the command are applied.
 *
 * \param [in] conn the instrument connection
 * \param [in] schedule the schedule to write
 * \param [in] groupList `grouplist`: the groups whose channels the schedule samples, in the order
 *            their channels are streamed and stored; or `NULL`, to leave it as it is
 * \param [in] subscheduleList `subschedulelist`: the sub-schedules the schedule runs, in order; or
 *            `NULL`, to leave it as it is
 * \param [in] onExit `onexit`: the messages published, in order, when the schedule completes; or
 *            `NULL`, to leave it as it is
 * \return #RBRGEN4_SUCCESS when the schedule is successfully written
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer; nothing is
 *         sent
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the schedule cannot be written, or when a parameter is set
 *         where the instrument does not offer it, or another hardware error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case, a list's length does not fit its
 *         array, a label in a list is empty or holds a space, a control character, DEL or a byte
 *         from 0x80 on, or the stream destination, storage state or repeat rule is unknown or
 *         an end marker such as #RBRGEN4_SCHEDULE_REPEAT_COUNT: nothing is sent
 * \see RBRGen4_getSchedule()
 */
RBRGen4Error RBRGen4_setSchedule(RBRGen4 *conn, const RBRGen4Schedule *schedule,
                                 const RBRGen4LabelList *groupList,
                                 const RBRGen4LabelList *subscheduleList,
                                 const RBRGen4LabelList *onExit);

/**
 * \brief `schedule` command parameters. The `list` is stored in a user
 * provided buffer (#pool).
 *
 * \see RBRGen4_getSchedulePool()
 */
typedef struct RBRGen4SchedulePool {
    /** \brief The number of schedules #pool can hold. */
    int32_t size;

    /**
     * \brief The number of schedules stored in #pool. Never exceeds #size.
     *
     * \see RBRGen4_getScheduleCount() for the number the instrument has.
     * \see RBRGen4_getScheduleMaxCount() for the number it can hold.
     */
    int32_t len;

    /** \brief User provided buffer of the schedules defined. */
    RBRGen4Schedule *pool;
} RBRGen4SchedulePool;

/**
 * \brief Populate the pool of the instrument's schedules.
 *
 * \command{schedule}
 *
 * Only the labels are reported: each entry's label is filled, and the rest of
 * it reads as RBRGen4_getSchedule() leaves what the instrument does not
 * report. RBRGen4_setSchedule() refuses such an entry
 * (#RBRGEN4_INVALID_PARAMETER_VALUE), so read the schedule's parameters with
 * RBRGen4_getSchedule() before writing it.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] schedulePool the schedules defined, labels only
 * \return #RBRGEN4_SUCCESS when the schedules are successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \return #RBRGEN4_TRUNCATED when \a schedulePool cannot hold every reported schedule, the first
 *         RBRGen4SchedulePool.size being stored, or a schedule label is longer than
 *         #RBRGEN4_LABEL_NAME_MAX, what fits being stored
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a schedulePool has no storage
 * \see RBRGen4_getSchedule()
 */
RBRGen4Error RBRGen4_getSchedulePool(RBRGen4 *conn, RBRGen4SchedulePool *schedulePool);

/**
 * \brief Read the number of schedules defined on the instrument.
 *
 * \command{schedule count}
 *
 * \param [in] conn the instrument connection
 * \param [out] count the number of schedules defined
 * \return #RBRGEN4_SUCCESS when the count is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the count cannot be read, or another hardware error occurs
 * \see RBRGen4_getSchedulePool()
 * \see RBRGen4_getScheduleMaxCount()
 */
RBRGen4Error RBRGen4_getScheduleCount(RBRGen4 *conn, int32_t *count);

/**
 * \brief Read the maximum number of schedules the instrument can hold.
 *
 * \command{schedule maxcount}
 *
 * \param [in] conn the instrument connection
 * \param [out] maxCount the maximum number of schedules
 * \return #RBRGEN4_SUCCESS when the maximum is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the maximum cannot be read, or another hardware error occurs
 * \see RBRGen4_getScheduleCount()
 */
RBRGen4Error RBRGen4_getScheduleMaxCount(RBRGen4 *conn, int32_t *maxCount);

/**
 * \brief Create a schedule with default parameters.
 *
 * \command{schedule create <schedule_label>}
 *
 * Configure it with RBRGen4_setSchedule().
 *
 * \param [in] conn the instrument connection
 * \param [in] label the label to give the new schedule
 * \return #RBRGEN4_SUCCESS when the schedule is successfully created
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the schedule cannot be created, or another hardware error
 *         occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is NULL or empty, holds a character other
 *         than a letter, a digit, `_` or `-`, or is `all` in any case, which the API reserves:
 *         nothing is sent
 * \see RBRGen4_deleteSchedule()
 */
RBRGen4Error RBRGen4_createSchedule(RBRGen4 *conn, const char *label);

/**
 * \brief Delete a schedule.
 *
 * \command{schedule delete <schedule_label>}
 *
 * \param [in] conn the instrument connection
 * \param [in] label the label of the schedule to delete
 * \return #RBRGEN4_SUCCESS when the schedule is successfully deleted
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the schedule does not exist, or another hardware error
 *         occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is NULL or empty, holds a character other
 *         than a letter, a digit, `_` or `-`, or is `all` in any case, which the API reserves:
 *         nothing is sent (use RBRGen4_deleteScheduleAll() to delete every one)
 * \see RBRGen4_deleteScheduleAll()
 * \see RBRGen4_createSchedule()
 */
RBRGen4Error RBRGen4_deleteSchedule(RBRGen4 *conn, const char *label);

/**
 * \brief Delete every schedule.
 *
 * \command{schedule delete all}
 *
 * \param [in] conn the instrument connection
 * \return #RBRGEN4_SUCCESS when the schedules are successfully deleted
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \see RBRGen4_deleteSchedule()
 */
RBRGen4Error RBRGen4_deleteScheduleAll(RBRGen4 *conn);

/**
 * \brief When a sub-schedule starts sampling.
 *
 * Until its entry condition is met, the schedule does not sample. Once it is
 * met, the sub-schedule's `onentry` messages are published and the condition
 * is not evaluated again.
 *
 * \see RBRGen4Subschedule.entryCond
 */
typedef enum RBRGen4SubscheduleEntryCond {
    /** Met as soon as the schedule reaches the sub-schedule; a new sub-schedule's condition. */
    RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE,
    /**
     * Met when RBRGen4Subschedule.entryMsg is processed while the
     * sub-schedule waits for it.
     */
    RBRGEN4_SUBSCHEDULE_ENTRY_COND_MESSAGE,
    /** The number of specific entry conditions. */
    RBRGEN4_SUBSCHEDULE_ENTRY_COND_COUNT,
    /** An unknown or unrecognized entry condition. */
    RBRGEN4_UNKNOWN_SUBSCHEDULE_ENTRY_COND,
} RBRGen4SubscheduleEntryCond;

/**
 * \brief Get a human-readable string name for an entry condition.
 *
 * \param [in] entryCond the entry condition
 * \return a string name for the entry condition
 * \see RBRGen4Error_name() for a description of the format of names
 */
const char *RBRGen4SubscheduleEntryCond_name(RBRGen4SubscheduleEntryCond entryCond);

/**
 * \brief When a sub-schedule stops sampling and the schedule moves on to its
 * next sub-schedule.
 *
 * \see RBRGen4Subschedule.exitCond
 */
typedef enum RBRGen4SubscheduleExitCond {
    /**
     * Never met: the sub-schedule samples until the deployment ends; a new
     * sub-schedule's condition. A schedule can list one such sub-schedule, as
     * its last.
     */
    RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE,
    /** Met once the sub-schedule has run for RBRGen4Subschedule.duration. */
    RBRGEN4_SUBSCHEDULE_EXIT_COND_DURATION,
    /** Met once the sub-schedule has released RBRGen4Subschedule.sampleCount samples. */
    RBRGEN4_SUBSCHEDULE_EXIT_COND_SAMPLECOUNT,
    /**
     * #RBRGEN4_SUBSCHEDULE_EXIT_COND_SAMPLECOUNT under another name, which
     * needs the `wave` permission.
     */
    RBRGEN4_SUBSCHEDULE_EXIT_COND_WAVE,
    /**
     * Met when RBRGen4Subschedule.exitMsg is processed after the sub-schedule
     * enters.
     */
    RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE,
    /** The number of specific exit conditions. */
    RBRGEN4_SUBSCHEDULE_EXIT_COND_COUNT,
    /** An unknown or unrecognized exit condition. */
    RBRGEN4_UNKNOWN_SUBSCHEDULE_EXIT_COND,
} RBRGen4SubscheduleExitCond;

/**
 * \brief Get a human-readable string name for an exit condition.
 *
 * \param [in] exitCond the exit condition
 * \return a string name for the exit condition
 * \see RBRGen4Error_name() for a description of the format of names
 */
const char *RBRGen4SubscheduleExitCond_name(RBRGen4SubscheduleExitCond exitCond);

/**
 * \brief The window over which a sub-schedule aggregates its acquisitions
 * into the samples it releases.
 *
 * Every window but #RBRGEN4_SUBSCHEDULE_WINDOW_OFF needs the `windowing`
 * permission, and every channel of the schedule to be an aggregate channel,
 * such as `mean_f32(pressure_00)`.
 *
 * \see RBRGen4Subschedule.window
 */
typedef enum RBRGen4SubscheduleWindow {
    /** Every acquisition is released as a sample; a new sub-schedule's window. */
    RBRGEN4_SUBSCHEDULE_WINDOW_OFF,
    /** The window holds RBRGen4Subschedule.windowSize acquisitions. */
    RBRGEN4_SUBSCHEDULE_WINDOW_SAMPLECOUNT,
    /**
     * #RBRGEN4_SUBSCHEDULE_WINDOW_SAMPLECOUNT under another name, which also
     * needs the `tide` permission.
     */
    RBRGEN4_SUBSCHEDULE_WINDOW_TIDE,
    /**
     * Acquisitions are binned by the value of RBRGen4Subschedule.windowReference,
     * in bins RBRGen4Subschedule.windowSize wide. Needs
     * RBRGen4Subschedule.downsampling.
     */
    RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE,
    /** The number of specific windows. */
    RBRGEN4_SUBSCHEDULE_WINDOW_COUNT,
    /** An unknown or unrecognized window. */
    RBRGEN4_UNKNOWN_SUBSCHEDULE_WINDOW,
} RBRGen4SubscheduleWindow;

/**
 * \brief Get a human-readable string name for a window.
 *
 * \param [in] window the window
 * \return a string name for the window
 * \see RBRGen4Error_name() for a description of the format of names
 */
const char *RBRGen4SubscheduleWindow_name(RBRGen4SubscheduleWindow window);

/**
 * \brief How a reference window rejects loops of its reference.
 *
 * \see RBRGen4Subschedule.binDirection
 */
typedef enum RBRGen4SubscheduleBinDirection {
    /**
     * The reference can return to a bin it has left, and the bin is released
     * again; a new sub-schedule's direction.
     */
    RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_EITHER,
    /**
     * A reference value outside the current bin is ignored unless it lies
     * above the bin.
     */
    RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_INCREMENTING,
    /**
     * A reference value outside the current bin is ignored unless it lies
     * below the bin.
     */
    RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_DECREMENTING,
    /** The number of specific bin directions. */
    RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_COUNT,
    /** An unknown or unrecognized bin direction. */
    RBRGEN4_UNKNOWN_SUBSCHEDULE_BIN_DIRECTION,
} RBRGen4SubscheduleBinDirection;

/**
 * \brief Get a human-readable string name for a bin direction.
 *
 * \param [in] binDirection the bin direction
 * \return a string name for the bin direction
 * \see RBRGen4Error_name() for a description of the format of names
 */
const char *RBRGen4SubscheduleBinDirection_name(RBRGen4SubscheduleBinDirection binDirection);

/**
 * \brief `subschedule <subschedule_label>` command parameters.
 *
 * A sub-schedule is one stage of a schedule's sampling: when it starts and
 * stops sampling, how often, and how it aggregates. A schedule runs the
 * sub-schedules of its `subschedulelist` in order (RBRGen4_setSchedule()).
 *
 * Several parameters apply only with a given condition or window. The
 * instrument reports them only then, and RBRGen4_setSubschedule() sends them
 * only then. A parameter that does not apply, or is not set, reads as
 * #RBRGEN4_NOT_SET, NaN, or an empty string.
 *
 * Start from RBRGen4_getSubschedule(), of a newly created sub-schedule for
 * the instrument's defaults, as the examples do, rather than from a zeroed
 * structure. Zero is the API default of the conditions
 * (#RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE,
 * #RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE), the window
 * (#RBRGEN4_SUBSCHEDULE_WINDOW_OFF), the bin direction
 * (#RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_EITHER), `downsampling` (off) and
 * `windowAlign`, but not of the rest:
 * - `period`: a new sub-schedule's is 1000, and 0 starts no acquisitions;
 * - `duration` and `sampleCount`: not set is #RBRGEN4_NOT_SET, and the
 *   instrument refuses 0 (`ERR-108`);
 * - `windowSize`: not set is NaN (`na`), a new sub-schedule's value, and 0 is
 *   sent as a size of 0;
 * - the messages and the reference: empty is not set, and is not sent.
 *
 * A write is not atomic when the instrument refuses a value: the parameters
 * before the refused one in the command are applied.
 *
 * The members are ordered to keep padding out of this large structure, which
 * a pool holds many of: by size, but for RBRGen4Subschedule.period, which
 * fills the four bytes that would otherwise pad the 64-bit members onto an
 * 8-byte boundary.
 *
 * \see RBRGen4SubschedulePool
 * \see RBRGen4_getSubschedule()
 * \see RBRGen4_setSubschedule()
 */
typedef struct RBRGen4Subschedule {
    /**
     * \brief The sub-schedule's label.
     *
     * Set by the caller to select the sub-schedule to read.
     */
    char label[RBRGEN4_LABEL_NAME_MAX + 1];

    /**
     * \brief `entrymsg`: the message whose processing meets
     * #RBRGEN4_SUBSCHEDULE_ENTRY_COND_MESSAGE.
     *
     * Applies only with that condition; empty when it does not apply or is
     * not set (`null`).
     */
    char entryMsg[RBRGEN4_LABEL_NAME_MAX + 1];

    /**
     * \brief `exitmsg`: the message whose processing meets
     * #RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE.
     *
     * Applies only with that condition; empty when it does not apply or is
     * not set (`null`).
     */
    char exitMsg[RBRGEN4_LABEL_NAME_MAX + 1];

    /**
     * \brief `windowreference`: the channel whose value bins the acquisitions
     * of #RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE, as another schedule releases
     * it, such as `ref.mean_f32(pressure_00)`.
     *
     * Applies only with that window; empty when it does not apply or is not
     * set (`null`).
     */
    RBRGen4ScheduleChannelReference windowReference;

    /**
     * \brief `period`: the time in milliseconds between acquisitions.
     *
     * 0 starts no acquisitions: the sub-schedule only waits for its exit
     * condition. A new sub-schedule's period is 1000. Unlike most
     * RBRGen4Period parameters, it can be 0; it is at most 86,400,000
     * (24 hours). The fast periods 31 and 63 stand for 32 Hz and 16 Hz:
     * acquisitions are 31.25 ms and 62.5 ms apart.
     */
    RBRGen4Period period;

    /**
     * \brief `duration`: how long, in milliseconds, the sub-schedule runs
     * with #RBRGEN4_SUBSCHEDULE_EXIT_COND_DURATION.
     *
     * Applies only with that condition; #RBRGEN4_NOT_SET when it does not
     * apply or is not set (`na`). The instrument refuses 0. The API gives it
     * no maximum, so it is 64 bits wide rather than an RBRGen4Period. The L4
     * firmware takes up to 4294967294 (49.7 days), and stores 4294967295 as
     * not set: it reports `na` for it.
     */
    int64_t duration;

    /**
     * \brief `samplecount`: the number of samples the sub-schedule releases
     * with #RBRGEN4_SUBSCHEDULE_EXIT_COND_SAMPLECOUNT or
     * #RBRGEN4_SUBSCHEDULE_EXIT_COND_WAVE.
     *
     * Applies only with those conditions; #RBRGEN4_NOT_SET when it does not
     * apply or is not set (`na`). With down-sampling, a sample is one window.
     * The API gives it no maximum, so it is 64 bits wide. An instrument
     * takes up to 4294967294, and stores 4294967295 as not set: it reports
     * `na` for it.
     */
    int64_t sampleCount;

    /**
     * \brief `windowsize`: the number of acquisitions in a
     * #RBRGEN4_SUBSCHEDULE_WINDOW_SAMPLECOUNT or
     * #RBRGEN4_SUBSCHEDULE_WINDOW_TIDE window, or the width of a
     * #RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE bin in the reference's units.
     *
     * Applies with any window but #RBRGEN4_SUBSCHEDULE_WINDOW_OFF; NaN when
     * it does not apply or is not set (`na`).
     */
    float windowSize;

    /**
     * \brief `windowalign`: a reference value at which a bin of
     * #RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE starts; every bin starts a whole
     * number of bin widths away from it.
     *
     * Applies only with that window, where a new sub-schedule's alignment is
     * 0; NaN when it does not apply. Since API 3.2.
     */
    float windowAlign;

    /** \brief `entrycond`: when the sub-schedule starts sampling. */
    RBRGen4SubscheduleEntryCond entryCond;

    /** \brief `exitcond`: when the sub-schedule stops sampling. */
    RBRGen4SubscheduleExitCond exitCond;

    /** \brief `window`: how the sub-schedule aggregates its acquisitions. */
    RBRGen4SubscheduleWindow window;

    /**
     * \brief `bindirection`: how #RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE
     * rejects loops of its reference.
     *
     * Applies only with that window; the default,
     * #RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_EITHER, when it does not apply.
     */
    RBRGen4SubscheduleBinDirection binDirection;

    /**
     * \brief `downsampling`: whether a window is discrete, releasing one
     * sample when it is full, rather than rolling, releasing one sample per
     * acquisition once full.
     *
     * Needs a window other than #RBRGEN4_SUBSCHEDULE_WINDOW_OFF, and
     * #RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE needs it.
     */
    bool downsampling;
} RBRGen4Subschedule;

/**
 * \brief Populate the parameters of a sub-schedule.
 *
 * \command{subschedule <subschedule_label>}
 *
 * The caller sets RBRGen4Subschedule.label to select the sub-schedule. The
 * labels of each of its lists are written to the matching list when that list
 * is given; a `NULL` list is not read. An empty list, reported as `none`, has
 * a length of zero.
 *
 * A parameter the instrument does not report, as it does not apply, or
 * reports as not set (`na`, `null`), reads as #RBRGEN4_NOT_SET, NaN or an
 * empty string; RBRGen4Subschedule.binDirection reads as its default. A
 * condition or window the library does not know is set to its `UNKNOWN`
 * state.
 *
 * The reply also lists the schedules that run the sub-schedule, and its two
 * message lists. Long lists can make it longer than
 * #RBRGEN4_RESPONSE_BUFFER_DEFAULT, which gives #RBRGEN4_RESPONSE_TOO_LONG:
 * give the connection a response buffer that can hold it
 * (RBRGen4_setResponseBuffer()).
 *
 * \param [in] conn the instrument connection
 * \param [in,out] subschedule the sub-schedule to read, selected by its label
 * \param [in,out] onEntry `onentry`: the messages published, in order, when the entry condition
 *                 is met; or `NULL`, not to read it
 * \param [in,out] onExit `onexit`: the messages published, in order, when the exit condition is
 *                 met; or `NULL`, not to read it
 * \return #RBRGEN4_SUCCESS when the sub-schedule is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the sub-schedule does not exist, or another hardware error
 *         occurs
 * \return #RBRGEN4_TRUNCATED when a list cannot hold every reported label, the first
 *         RBRGen4LabelList.size being stored, or a label or reference is longer than its field,
 *         what fits being stored; the rest of the sub-schedule is still read
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case, or a list is given without
 *         storage: nothing is sent
 * \see RBRGen4_getSubschedulePool()
 * \see RBRGen4_setSubschedule()
 */
RBRGen4Error RBRGen4_getSubschedule(RBRGen4 *conn, RBRGen4Subschedule *subschedule,
                                    RBRGen4LabelList *onEntry, RBRGen4LabelList *onExit);

/**
 * \brief The length of the longest command RBRGen4_setSubschedule() sends
 * before its two lists, its terminator included.
 *
 * Every parameter at its longest: the label, both messages and the window
 * reference at #RBRGEN4_LABEL_NAME_MAX and #RBRGEN4_SCHEDULE_CHANNEL_REFERENCE_MAX characters,
 * the entry and exit conditions on a message, a reference window, which sends
 * `windowsize`, `windowreference`, `windowalign` and `bindirection`, each real
 * in 15 characters (`%.9g`), and the period at `INT32_MIN`: the setter does
 * not bound the period, and one the instrument accepts (at most 86400000) is
 * 3 characters shorter. An exit on a duration or a sample count, even at
 * `INT64_MIN`, is shorter than an exit on a message.
 *
 * It is more than #RBRGEN4_COMMAND_BUFFER_DEFAULT. A command buffer
 * (RBRGen4Environment.commandCapacity) of
 * `RBRGEN4_SUBSCHEDULE_COMMAND_MAX + 1` bytes, the one for the null after the
 * command, holds every sub-schedule written without lists. For the lists,
 * add, for each list given to RBRGen4_setSubschedule():
 * - its key: ` onentry=` (9 characters) or ` onexit=` (8);
 * - its labels, with a `|` between each two: at most `32 * n - 1` characters
 *   for `n` labels of #RBRGEN4_LABEL_NAME_MAX characters, or `none` (4) for
 *   an empty list.
 *
 * A list not given (`NULL`) adds nothing.
 *
 * \see RBRGen4_setCommandBuffer() to give a connection a larger command buffer
 */
#define RBRGEN4_SUBSCHEDULE_COMMAND_MAX 386

/**
 * \brief Set the parameters of a sub-schedule.
 *
 * \command{subschedule <subschedule_label>}
 *
 * Sends the conditions, the period, `downsampling` and the window, and only
 * the parameters that apply to them, which the instrument would otherwise
 * refuse:
 * - `entrymsg` with #RBRGEN4_SUBSCHEDULE_ENTRY_COND_MESSAGE;
 * - `duration`, `samplecount` or `exitmsg` with the exit condition it
 *   belongs to;
 * - `windowsize` with any window but #RBRGEN4_SUBSCHEDULE_WINDOW_OFF;
 * - `windowreference`, `windowalign` and `bindirection` with
 *   #RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE.
 *
 * A parameter that is not set (#RBRGEN4_NOT_SET, NaN, an empty string) is
 * not sent either, and stays as it is on the instrument. A sub-schedule read
 * back from an instrument can therefore be written to it unchanged. With
 * #RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE, `bindirection` is always sent, as it
 * has no value that is not set; a `windowAlign` of NaN, which is what reads
 * where the window is not a reference window, is not sent, and the
 * instrument keeps its alignment. As an empty message or reference is not
 * sent, one once set cannot be unset by a write. It applies only with the
 * condition or window that uses it, so changing that is usually enough;
 * otherwise delete the sub-schedule and create it again, which also removes
 * it from the sub-schedule list of every schedule that lists it (see
 * RBRGen4_deleteSubschedule()).
 *
 * Each list given is sent, an empty one as `none`; a `NULL` list leaves the
 * instrument's list as it is. The lists are only read, so lists the
 * application keeps `const` can be given.
 *
 * The library sends the command in one piece, or, when it does not fit the
 * command buffer, not at all. Before its two lists it is up to
 * #RBRGEN4_SUBSCHEDULE_COMMAND_MAX characters, its terminator included, more
 * than #RBRGEN4_COMMAND_BUFFER_DEFAULT: give the connection a command buffer
 * that can hold it and the lists (RBRGen4_setCommandBuffer());
 * #RBRGEN4_SUBSCHEDULE_COMMAND_MAX says how to size one.
 *
 * \param [in] conn the instrument connection
 * \param [in] subschedule the sub-schedule to write
 * \param [in] onEntry `onentry`: the messages published, in order, when the entry condition is met;
 *            or `NULL`, to leave it as it is
 * \param [in] onExit `onexit`: the messages published, in order, when the exit condition is met; or
 *            `NULL`, to leave it as it is
 * \return #RBRGEN4_SUCCESS when the sub-schedule is successfully written
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer; nothing is
 *         sent
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the sub-schedule cannot be written, a message or reference
 *         does not exist, a condition or window needs a permission the instrument denies, or
 *         another hardware error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case, a list's length does not fit its
 *         array, a label in a list is empty, a message, the window reference or a label in a list
 *         sent holds a space, a control character, DEL or a byte from 0x80 on, or a condition, the
 *         window or a bin direction sent is unknown: nothing is sent
 * \see RBRGen4_getSubschedule()
 */
RBRGen4Error RBRGen4_setSubschedule(RBRGen4 *conn, const RBRGen4Subschedule *subschedule,
                                    const RBRGen4LabelList *onEntry,
                                    const RBRGen4LabelList *onExit);

/**
 * \brief `subschedule` command parameters. The `list` is stored in a user
 * provided buffer (#pool).
 *
 * Each entry is a whole RBRGen4Subschedule: 208 bytes on a Cortex-M4 built
 * with GCC (short enums), so size the buffer for the sub-schedules you expect.
 *
 * \see RBRGen4_getSubschedulePool()
 */
typedef struct RBRGen4SubschedulePool {
    /** \brief The number of sub-schedules #pool can hold. */
    int32_t size;

    /**
     * \brief The number of sub-schedules stored in #pool. Never exceeds
     * #size.
     *
     * \see RBRGen4_getSubscheduleCount() for the number the instrument has.
     * \see RBRGen4_getSubscheduleMaxCount() for the number it can hold.
     */
    int32_t len;

    /** \brief User provided buffer of the sub-schedules defined. */
    RBRGen4Subschedule *pool;
} RBRGen4SubschedulePool;

/**
 * \brief Populate the pool of the instrument's sub-schedules.
 *
 * \command{subschedule}
 *
 * Only the labels are reported, in the order the sub-schedules were created:
 * each entry's label is filled, and the rest of it reads as
 * RBRGen4_getSubschedule() leaves what the instrument does not report.
 * RBRGen4_setSubschedule() refuses such an entry
 * (#RBRGEN4_INVALID_PARAMETER_VALUE), so read the sub-schedule's parameters
 * with RBRGen4_getSubschedule() before writing it.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] subschedulePool the sub-schedules defined, labels only
 * \return #RBRGEN4_SUCCESS when the sub-schedules are successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \return #RBRGEN4_TRUNCATED when \a subschedulePool cannot hold every reported sub-schedule, the
 *         first RBRGen4SubschedulePool.size being stored, or a sub-schedule label is longer than
 *         #RBRGEN4_LABEL_NAME_MAX, what fits being stored
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a subschedulePool has no storage
 * \see RBRGen4_getSubschedule()
 */
RBRGen4Error RBRGen4_getSubschedulePool(RBRGen4 *conn, RBRGen4SubschedulePool *subschedulePool);

/**
 * \brief Read the number of sub-schedules defined on the instrument.
 *
 * \command{subschedule count}
 *
 * \param [in] conn the instrument connection
 * \param [out] count the number of sub-schedules defined
 * \return #RBRGEN4_SUCCESS when the count is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the count cannot be read, or another hardware error occurs
 * \see RBRGen4_getSubschedulePool()
 * \see RBRGen4_getSubscheduleMaxCount()
 */
RBRGen4Error RBRGen4_getSubscheduleCount(RBRGen4 *conn, int32_t *count);

/**
 * \brief Read the maximum number of sub-schedules the instrument can hold.
 *
 * \command{subschedule maxcount}
 *
 * \param [in] conn the instrument connection
 * \param [out] maxCount the maximum number of sub-schedules
 * \return #RBRGEN4_SUCCESS when the maximum is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the maximum cannot be read, or another hardware error occurs
 * \see RBRGen4_getSubscheduleCount()
 */
RBRGen4Error RBRGen4_getSubscheduleMaxCount(RBRGen4 *conn, int32_t *maxCount);

/**
 * \brief Create a sub-schedule with default parameters.
 *
 * \command{subschedule create <subschedule_label>}
 *
 * A new sub-schedule samples every second from the moment it is reached and
 * never exits; configure it with RBRGen4_setSubschedule(), and run it by
 * listing it in a schedule's `subschedulelist` (RBRGen4_setSchedule()).
 *
 * \param [in] conn the instrument connection
 * \param [in] label the label to give the new sub-schedule
 * \return #RBRGEN4_SUCCESS when the sub-schedule is successfully created
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the sub-schedule cannot be created, or another hardware
 *         error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is NULL or empty, holds a character other
 *         than a letter, a digit, `_` or `-`, or is `all` in any case, which the API reserves:
 *         nothing is sent
 * \see RBRGen4_deleteSubschedule()
 */
RBRGen4Error RBRGen4_createSubschedule(RBRGen4 *conn, const char *label);

/**
 * \brief Delete a sub-schedule.
 *
 * \command{subschedule delete <subschedule_label>}
 *
 * The sub-schedule is removed from the `subschedulelist` of every schedule
 * that lists it, and a list left empty reports `none`, which `verify` and
 * `enable` refuse. To delete a sub-schedule and create it again, first read
 * each schedule's lists with RBRGen4_getSchedule(), and once the sub-schedule
 * exists again, write each list back in the same order with
 * RBRGen4_setSchedule().
 *
 * \param [in] conn the instrument connection
 * \param [in] label the label of the sub-schedule to delete
 * \return #RBRGEN4_SUCCESS when the sub-schedule is successfully deleted
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the sub-schedule does not exist, or another hardware error
 *         occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is NULL or empty, holds a character other
 *         than a letter, a digit, `_` or `-`, or is `all` in any case, which the API reserves:
 *         nothing is sent (use RBRGen4_deleteSubscheduleAll() to delete every one)
 * \see RBRGen4_deleteSubscheduleAll()
 * \see RBRGen4_createSubschedule()
 */
RBRGen4Error RBRGen4_deleteSubschedule(RBRGen4 *conn, const char *label);

/**
 * \brief Delete every sub-schedule.
 *
 * \command{subschedule delete all}
 *
 * \param [in] conn the instrument connection
 * \return #RBRGEN4_SUCCESS when the sub-schedules are successfully deleted
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \see RBRGen4_deleteSubschedule()
 */
RBRGen4Error RBRGen4_deleteSubscheduleAll(RBRGen4 *conn);

/**
 * \brief What a message carries.
 *
 * \see RBRGen4Message.messageClass
 */
typedef enum RBRGen4MessageClass {
    /** The message carries nothing beyond its publication; a new message's class. */
    RBRGEN4_MESSAGE_CLASS_PURE,
    /**
     * Publishing the message writes RBRGen4Message.value, once, to every
     * channel whose `messagelist` names it.
     */
    RBRGEN4_MESSAGE_CLASS_VALUED,
    /** The number of specific classes. */
    RBRGEN4_MESSAGE_CLASS_COUNT,
    /** An unknown or unrecognized class. */
    RBRGEN4_UNKNOWN_MESSAGE_CLASS,
} RBRGen4MessageClass;

/**
 * \brief Get a human-readable string name for a message class.
 *
 * \param [in] messageClass the message class
 * \return a string name for the message class
 * \see RBRGen4Error_name() for a description of the format of names
 */
const char *RBRGen4MessageClass_name(RBRGen4MessageClass messageClass);

/**
 * \brief `message <message_label>` command parameters.
 *
 * A message is a named event published during a deployment: by a notifier
 * (RBRGen4Notifier), by a sub-schedule on entry or exit
 * (RBRGen4_setSubschedule()), by a schedule on exit (RBRGen4_setSchedule()),
 * or by the host with RBRGen4_postMessage(). A sub-schedule can wait for one
 * to enter or exit (RBRGen4Subschedule.entryMsg, RBRGen4Subschedule.exitMsg).
 *
 * Zero is the API default of the class (#RBRGEN4_MESSAGE_CLASS_PURE) and of
 * `storage` (off), but not of `value`, which is not set (NaN, `na`) on a new
 * valued message; 0 is sent as a value of 0. Start from
 * RBRGen4_getMessage() of the message to keep what the instrument holds.
 *
 * A valued message is bound to a channel on the channel (`messagelist`),
 * which this library does not offer: it reads which channels list the
 * message, through RBRGen4_getMessage().
 *
 * \see RBRGen4MessagePool
 * \see RBRGen4_getMessage()
 * \see RBRGen4_setMessage()
 */
typedef struct RBRGen4Message {
    /**
     * \brief The message's label.
     *
     * Set by the caller to select the message to read.
     */
    char label[RBRGEN4_LABEL_NAME_MAX + 1];

    /**
     * \brief `value`: what publishing a #RBRGEN4_MESSAGE_CLASS_VALUED message
     * writes to its channels, in their units.
     *
     * Applies only with that class; NaN when it does not apply or is not set
     * (`na`).
     */
    float value;

    /**
     * \brief `class`: what the message carries.
     *
     * Named so that the header compiles as C++, where `class` is a keyword.
     */
    RBRGen4MessageClass messageClass;

    /**
     * \brief `storage`: whether each publication of the message is written to
     * the dataset, whatever the storage of the schedule behind it.
     */
    bool storage;
} RBRGen4Message;

/**
 * \brief Populate the parameters of a message.
 *
 * \command{message <message_label>}
 *
 * The caller sets RBRGen4Message.label to select the message. When
 * \a channelList is given, the labels of the channels whose `messagelist`
 * names the message are written to it. It is empty (`none`) for a pure
 * message, and for a valued message that no channel's `messagelist` names.
 *
 * `value` reads as NaN for a pure message, which has none, and for a value
 * not set (`na`). A class the library does not know is set to
 * #RBRGEN4_UNKNOWN_MESSAGE_CLASS.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] message the message to read, selected by its label
 * \param [in,out] channelList the channels that list the message, or `NULL` to skip them
 * \return #RBRGEN4_SUCCESS when the message is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the message does not exist, or another hardware error
 *         occurs
 * \return #RBRGEN4_TRUNCATED when \a channelList cannot hold every reported channel, the first
 *         RBRGen4LabelList.size being stored, or a channel label is longer than
 *         #RBRGEN4_LABEL_NAME_MAX, what fits being stored; the rest of the message is still read
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case, or \a channelList is given
 *         without storage: nothing is sent
 * \see RBRGen4_getMessagePool()
 * \see RBRGen4_setMessage()
 */
RBRGen4Error RBRGen4_getMessage(RBRGen4 *conn, RBRGen4Message *message,
                                RBRGen4LabelList *channelList);

/**
 * \brief Set the parameters of a message.
 *
 * \command{message <message_label>}
 *
 * Sends the class and `storage`, and `value` only with
 * #RBRGEN4_MESSAGE_CLASS_VALUED, as the instrument refuses it otherwise. A
 * `value` of NaN is not sent either, and the instrument keeps its value. A
 * message read back from an instrument can therefore be written to it
 * unchanged; its channels are read-only, and are not sent.
 *
 * The longest command, 86 characters and the terminator, fits
 * #RBRGEN4_COMMAND_BUFFER_DEFAULT.
 *
 * A write is not atomic when the instrument refuses a value: the parameters
 * before the refused one in the command are applied.
 *
 * \param [in] conn the instrument connection
 * \param [in] message the message to write
 * \return #RBRGEN4_SUCCESS when the message is successfully written
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer; nothing is
 *         sent
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the message does not exist, a deployment is enabled, or
 *         another hardware error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case, or the class is unknown: nothing
 *         is sent
 * \see RBRGen4_getMessage()
 */
RBRGen4Error RBRGen4_setMessage(RBRGen4 *conn, const RBRGen4Message *message);

/**
 * \brief `message` command parameters. The `list` is stored in a user provided
 * buffer (#pool).
 *
 * Each entry is a whole RBRGen4Message: 40 bytes on a Cortex-M4 built with
 * GCC (short enums), so size the buffer for the messages you expect.
 *
 * \see RBRGen4_getMessagePool()
 */
typedef struct RBRGen4MessagePool {
    /** \brief The number of messages #pool can hold. */
    int32_t size;

    /**
     * \brief The number of messages stored in #pool. Never exceeds #size.
     *
     * \see RBRGen4_getMessageCount() for the number the instrument has.
     * \see RBRGen4_getMessageMaxCount() for the number it can hold.
     */
    int32_t len;

    /** \brief User provided buffer of the messages defined. */
    RBRGen4Message *pool;
} RBRGen4MessagePool;

/**
 * \brief Populate the pool of the instrument's messages.
 *
 * \command{message}
 *
 * Only the labels are reported, in the order the messages were created: each
 * entry's label is filled, and the rest of it reads as RBRGen4_getMessage()
 * leaves what the instrument does not report. RBRGen4_setMessage() refuses
 * such an entry (#RBRGEN4_INVALID_PARAMETER_VALUE), so read the message's
 * parameters with RBRGen4_getMessage() before writing it.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] messagePool the messages defined, labels only
 * \return #RBRGEN4_SUCCESS when the messages are successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \return #RBRGEN4_TRUNCATED when \a messagePool cannot hold every reported message, the first
 *         RBRGen4MessagePool.size being stored, or a message label is longer than
 *         #RBRGEN4_LABEL_NAME_MAX, what fits being stored
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a messagePool has no storage
 * \see RBRGen4_getMessage()
 */
RBRGen4Error RBRGen4_getMessagePool(RBRGen4 *conn, RBRGen4MessagePool *messagePool);

/**
 * \brief Read the number of messages defined on the instrument.
 *
 * \command{message count}
 *
 * \param [in] conn the instrument connection
 * \param [out] count the number of messages defined
 * \return #RBRGEN4_SUCCESS when the count is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the count cannot be read, or another hardware error occurs
 * \see RBRGen4_getMessagePool()
 * \see RBRGen4_getMessageMaxCount()
 */
RBRGen4Error RBRGen4_getMessageCount(RBRGen4 *conn, int32_t *count);

/**
 * \brief Read the maximum number of messages the instrument can hold.
 *
 * \command{message maxcount}
 *
 * \param [in] conn the instrument connection
 * \param [out] maxCount the maximum number of messages
 * \return #RBRGEN4_SUCCESS when the maximum is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the maximum cannot be read, or another hardware error occurs
 * \see RBRGen4_getMessageCount()
 */
RBRGen4Error RBRGen4_getMessageMaxCount(RBRGen4 *conn, int32_t *maxCount);

/**
 * \brief Create a message with default parameters.
 *
 * \command{message create <message_label>}
 *
 * A new message is pure, and its publications are not stored; configure it
 * with RBRGen4_setMessage().
 *
 * \param [in] conn the instrument connection
 * \param [in] label the label to give the new message
 * \return #RBRGEN4_SUCCESS when the message is successfully created
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the message cannot be created, as the label is in use or
 *         the instrument holds as many messages as it can, a deployment is enabled, or another
 *         hardware error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is NULL or empty, holds a character other
 *         than a letter, a digit, `_` or `-`, or is `all` in any case, which the API reserves:
 *         nothing is sent
 * \see RBRGen4_deleteMessage()
 */
RBRGen4Error RBRGen4_createMessage(RBRGen4 *conn, const char *label);

/**
 * \brief Delete a message.
 *
 * \command{message delete <message_label>}
 *
 * The message is removed from every list that names it, and every parameter
 * that names it, such as RBRGen4Subschedule.entryMsg, is unset.
 *
 * \param [in] conn the instrument connection
 * \param [in] label the label of the message to delete
 * \return #RBRGEN4_SUCCESS when the message is successfully deleted
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the message does not exist, a deployment is enabled, or
 *         another hardware error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is NULL or empty, holds a character other
 *         than a letter, a digit, `_` or `-`, or is `all` in any case, which the API reserves:
 *         nothing is sent (use RBRGen4_deleteMessageAll() to delete every one)
 * \see RBRGen4_deleteMessageAll()
 * \see RBRGen4_createMessage()
 */
RBRGen4Error RBRGen4_deleteMessage(RBRGen4 *conn, const char *label);

/**
 * \brief Delete every message.
 *
 * \command{message delete all}
 *
 * \param [in] conn the instrument connection
 * \return #RBRGEN4_SUCCESS when the messages are successfully deleted
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when a deployment is enabled, or another hardware error occurs
 * \see RBRGen4_deleteMessage()
 */
RBRGen4Error RBRGen4_deleteMessageAll(RBRGen4 *conn);

/**
 * \brief Publish a message once, on demand.
 *
 * \command{message post <message_label>}
 *
 * The message is processed like any other: a sub-schedule waiting for it
 * enters or exits, and a valued message writes its value to its channels.
 * The instrument answers once the resulting sub-schedule transitions have
 * taken effect.
 *
 * A message can be posted only while a deployment is enabled. The instrument
 * refuses the post with a hardware error, read with
 * RBRGen4_getLastHardwareError():
 * - RBRGEN4_HARDWARE_ERROR_CANNOT_POST_A_MESSAGE_WHILE_DISABLED when no
 *   deployment is enabled (`ERR-461`);
 * - RBRGEN4_HARDWARE_ERROR_VALUE_OF_MESSAGE_IS_NOT_SET when the message is
 *   valued and its value is not set (`ERR-454`);
 * - RBRGEN4_HARDWARE_ERROR_MESSAGE_LISTED_BY_A_CHANNEL_IS_NOT_VALUED when a
 *   channel's `messagelist` names the message and it is not valued
 *   (`ERR-460`).
 *
 * \param [in] conn the instrument connection
 * \param [in] label the label of the message to publish
 * \return #RBRGEN4_SUCCESS when the message is published
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when no answer arrives in time. The instrument may nevertheless have
 *         received the post and published the message: it answers only once the resulting
 *         transitions have taken effect. Posting again publishes the message a second time,
 *         which may move a schedule on by one more sub-schedule and records the message again,
 *         so check the instrument's state before you retry; the first post's late answer may
 *         also be taken for the second's (see RBRGEN4_TIMEOUT).
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument refuses the post, as above, the message does
 *         not exist, or another hardware error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is NULL or empty, holds a character other
 *         than a letter, a digit, `_` or `-`, or is `all` in any case, which the API reserves:
 *         nothing is sent
 * \see RBRGen4_getLastHardwareError()
 */
RBRGen4Error RBRGen4_postMessage(RBRGen4 *conn, const char *label);

/**
 * \brief How a notifier compares its reference with its value.
 *
 * \see RBRGen4Notifier.notifierOperator
 */
typedef enum RBRGen4NotifierOperator {
    /** The reference is greater than or equal to the value; a new notifier's operator. */
    RBRGEN4_NOTIFIER_OPERATOR_GTE,
    /** The reference is greater than the value. */
    RBRGEN4_NOTIFIER_OPERATOR_GT,
    /** The reference is less than the value. */
    RBRGEN4_NOTIFIER_OPERATOR_LT,
    /** The reference is less than or equal to the value. */
    RBRGEN4_NOTIFIER_OPERATOR_LTE,
    /** The reference is equal to the value. */
    RBRGEN4_NOTIFIER_OPERATOR_EQ,
    /** The number of specific operators. */
    RBRGEN4_NOTIFIER_OPERATOR_COUNT,
    /** An unknown or unrecognized operator. */
    RBRGEN4_UNKNOWN_NOTIFIER_OPERATOR,
} RBRGen4NotifierOperator;

/**
 * \brief Get a human-readable string name for a notifier operator.
 *
 * \param [in] notifierOperator the operator
 * \return a string name for the operator
 * \see RBRGen4Error_name() for a description of the format of names
 */
const char *RBRGen4NotifierOperator_name(RBRGen4NotifierOperator notifierOperator);

/**
 * \brief When a notifier publishes its message.
 *
 * \see RBRGen4Notifier.trigger
 */
typedef enum RBRGen4NotifierTrigger {
    /**
     * On the first released sample of the reference for which the comparison
     * holds, and again only after a sample for which it does not: one message
     * per crossing. A new notifier's trigger.
     */
    RBRGEN4_NOTIFIER_TRIGGER_EDGE,
    /** On every released sample of the reference for which the comparison holds. */
    RBRGEN4_NOTIFIER_TRIGGER_LEVEL,
    /** The number of specific triggers. */
    RBRGEN4_NOTIFIER_TRIGGER_COUNT,
    /** An unknown or unrecognized trigger. */
    RBRGEN4_UNKNOWN_NOTIFIER_TRIGGER,
} RBRGen4NotifierTrigger;

/**
 * \brief Get a human-readable string name for a notifier trigger.
 *
 * \param [in] trigger the trigger
 * \return a string name for the trigger
 * \see RBRGen4Error_name() for a description of the format of names
 */
const char *RBRGen4NotifierTrigger_name(RBRGen4NotifierTrigger trigger);

/**
 * \brief `notifier <notifier_label>` command parameters.
 *
 * A notifier watches a reference channel, as a schedule releases it, and
 * publishes a message (RBRGen4Message) when the reference compares with a
 * value as its operator says: once per crossing, or on every such sample, as
 * its trigger says. A sub-schedule can wait for that message
 * (RBRGen4Subschedule.entryMsg, RBRGen4Subschedule.exitMsg). The message is
 * created separately, with RBRGen4_createMessage().
 *
 * Zero is the API default of the operator (#RBRGEN4_NOTIFIER_OPERATOR_GTE)
 * and of the trigger (#RBRGEN4_NOTIFIER_TRIGGER_EDGE), but not of `value`,
 * which is not set (NaN, `na`) on a new notifier; 0 is sent as a value of 0.
 * An empty `reference` or `message`, and a NaN `value`, are not sent, and the
 * instrument keeps its own: to unset the reference or the message, delete the
 * notifier and create it again. Start from RBRGen4_getNotifier() of the
 * notifier to keep what the instrument holds.
 *
 * `verify` and `enable` check a notifier only when its reference names a
 * schedule the configuration includes; they then refuse the configuration if
 * that schedule does not release the reference, or if `value` or `message`
 * is not set.
 *
 * \see RBRGen4NotifierPool
 * \see RBRGen4_getNotifier()
 * \see RBRGen4_setNotifier()
 */
typedef struct RBRGen4Notifier {
    /**
     * \brief The notifier's label.
     *
     * Set by the caller to select the notifier to read.
     */
    char label[RBRGEN4_LABEL_NAME_MAX + 1];

    /**
     * \brief `reference`: the channel the notifier watches, as a schedule
     * releases it, such as `pres_ref.mean_f32(pressure_00)`.
     *
     * A numeric channel: one whose datatype is float32, float64, int32 or
     * enum, an enum being compared as its 0-based index. Empty when not set
     * (`null`); deleting the schedule unsets it.
     */
    RBRGen4ScheduleChannelReference reference;

    /**
     * \brief `value`: what the reference is compared with, in its units.
     *
     * NaN when not set (`na`).
     */
    float value;

    /**
     * \brief `message`: the label of the message published.
     *
     * Empty when not set (`null`); deleting the message unsets it.
     */
    char message[RBRGEN4_LABEL_NAME_MAX + 1];

    /**
     * \brief `operator`: how the reference is compared with the value.
     *
     * Named so that the header compiles as C++, where `operator` is a keyword.
     */
    RBRGen4NotifierOperator notifierOperator;

    /**
     * \brief `trigger`: whether the message is published once per crossing or
     * on every sample for which the comparison holds.
     *
     * Since API 3.2.
     */
    RBRGen4NotifierTrigger trigger;
} RBRGen4Notifier;

/**
 * \brief Populate the parameters of a notifier.
 *
 * \command{notifier <notifier_label>}
 *
 * The caller sets RBRGen4Notifier.label to select the notifier. A reference
 * or message not set (`null`) reads as an empty string, and a value not set
 * (`na`) as NaN. An operator or trigger the library does not know, or which
 * the instrument does not report, is set to #RBRGEN4_UNKNOWN_NOTIFIER_OPERATOR
 * or #RBRGEN4_UNKNOWN_NOTIFIER_TRIGGER.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] notifier the notifier to read, selected by its label
 * \return #RBRGEN4_SUCCESS when the notifier is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the notifier does not exist, or another hardware error
 *         occurs
 * \return #RBRGEN4_TRUNCATED when the reference or the message is too long for its field, which
 *         keeps what fits; the rest of the notifier is still read
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case: nothing is sent
 * \see RBRGen4_getNotifierPool()
 * \see RBRGen4_setNotifier()
 */
RBRGen4Error RBRGen4_getNotifier(RBRGen4 *conn, RBRGen4Notifier *notifier);

/**
 * \brief Set the parameters of a notifier.
 *
 * \command{notifier <notifier_label>}
 *
 * Sends the operator and the trigger, and the reference, value and message
 * only when they are set: an empty `reference` or `message` and a NaN `value`
 * are left out, and the instrument keeps its own. A notifier read back from
 * an instrument can therefore be written to it unchanged, but a write cannot
 * unset the reference or the message: delete the notifier and create it
 * again.
 *
 * The instrument refuses a reference naming a schedule or channel that does
 * not exist, and a message that does not exist.
 *
 * The longest command, 215 characters and the terminator, fits
 * #RBRGEN4_COMMAND_BUFFER_DEFAULT.
 *
 * A write is not atomic when the instrument refuses a value: the parameters
 * before the refused one in the command are applied.
 *
 * \param [in] conn the instrument connection
 * \param [in] notifier the notifier to write
 * \return #RBRGEN4_SUCCESS when the notifier is successfully written
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer; nothing is
 *         sent
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the notifier, or the schedule, channel or message it
 *         names, does not exist, a deployment is enabled, or another hardware error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case, the reference or the message sent
 *         holds a space, a control character, DEL or a byte from 0x80 on, or the operator or the
 *         trigger is unknown: nothing is sent
 * \see RBRGen4_getNotifier()
 */
RBRGen4Error RBRGen4_setNotifier(RBRGen4 *conn, const RBRGen4Notifier *notifier);

/**
 * \brief `notifier` command parameters. The `list` is stored in a user
 * provided buffer (#pool).
 *
 * Each entry is a whole RBRGen4Notifier: 148 bytes on a Cortex-M4 built with
 * GCC (short enums), so size the buffer for the notifiers you expect.
 *
 * \see RBRGen4_getNotifierPool()
 */
typedef struct RBRGen4NotifierPool {
    /** \brief The number of notifiers #pool can hold. */
    int32_t size;

    /**
     * \brief The number of notifiers stored in #pool. Never exceeds #size.
     *
     * \see RBRGen4_getNotifierCount() for the number the instrument has.
     * \see RBRGen4_getNotifierMaxCount() for the number it can hold.
     */
    int32_t len;

    /** \brief User provided buffer of the notifiers defined. */
    RBRGen4Notifier *pool;
} RBRGen4NotifierPool;

/**
 * \brief Populate the pool of the instrument's notifiers.
 *
 * \command{notifier}
 *
 * Only the labels are reported, in the order the notifiers were created: each
 * entry's label is filled, and the rest of it reads as RBRGen4_getNotifier()
 * leaves what the instrument does not report. RBRGen4_setNotifier() refuses
 * such an entry (#RBRGEN4_INVALID_PARAMETER_VALUE), so read the notifier's
 * parameters with RBRGen4_getNotifier() before writing it.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] notifierPool the notifiers defined, labels only
 * \return #RBRGEN4_SUCCESS when the notifiers are successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \return #RBRGEN4_TRUNCATED when \a notifierPool cannot hold every reported notifier, the first
 *         RBRGen4NotifierPool.size being stored, or a notifier label is longer than
 *         #RBRGEN4_LABEL_NAME_MAX, what fits being stored
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a notifierPool has no storage
 * \see RBRGen4_getNotifier()
 */
RBRGen4Error RBRGen4_getNotifierPool(RBRGen4 *conn, RBRGen4NotifierPool *notifierPool);

/**
 * \brief Read the number of notifiers defined on the instrument.
 *
 * \command{notifier count}
 *
 * \param [in] conn the instrument connection
 * \param [out] count the number of notifiers defined
 * \return #RBRGEN4_SUCCESS when the count is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the count cannot be read, or another hardware error occurs
 * \see RBRGen4_getNotifierPool()
 * \see RBRGen4_getNotifierMaxCount()
 */
RBRGen4Error RBRGen4_getNotifierCount(RBRGen4 *conn, int32_t *count);

/**
 * \brief Read the maximum number of notifiers the instrument can hold.
 *
 * \command{notifier maxcount}
 *
 * \param [in] conn the instrument connection
 * \param [out] maxCount the maximum number of notifiers
 * \return #RBRGEN4_SUCCESS when the maximum is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the maximum cannot be read, or another hardware error occurs
 * \see RBRGen4_getNotifierCount()
 */
RBRGen4Error RBRGen4_getNotifierMaxCount(RBRGen4 *conn, int32_t *maxCount);

/**
 * \brief Create a notifier with default parameters.
 *
 * \command{notifier create <notifier_label>}
 *
 * A new notifier has no reference, value or message, its operator is
 * #RBRGEN4_NOTIFIER_OPERATOR_GTE and its trigger
 * #RBRGEN4_NOTIFIER_TRIGGER_EDGE; configure it with RBRGen4_setNotifier().
 * Creating a notifier creates no message.
 *
 * \param [in] conn the instrument connection
 * \param [in] label the label to give the new notifier
 * \return #RBRGEN4_SUCCESS when the notifier is successfully created
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the notifier cannot be created, as the label is in use or
 *         the instrument holds as many notifiers as it can, a deployment is enabled, or another
 *         hardware error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is NULL or empty, holds a character other
 *         than a letter, a digit, `_` or `-`, or is `all` in any case, which the API reserves:
 *         nothing is sent
 * \see RBRGen4_deleteNotifier()
 */
RBRGen4Error RBRGen4_createNotifier(RBRGen4 *conn, const char *label);

/**
 * \brief Delete a notifier.
 *
 * \command{notifier delete <notifier_label>}
 *
 * The notifier's message, and every reference to it, are left as they were.
 *
 * \param [in] conn the instrument connection
 * \param [in] label the label of the notifier to delete
 * \return #RBRGEN4_SUCCESS when the notifier is successfully deleted
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the notifier does not exist, a deployment is enabled, or
 *         another hardware error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is NULL or empty, holds a character other
 *         than a letter, a digit, `_` or `-`, or is `all` in any case, which the API reserves:
 *         nothing is sent (use RBRGen4_deleteNotifierAll() to delete every one)
 * \see RBRGen4_deleteNotifierAll()
 * \see RBRGen4_createNotifier()
 */
RBRGen4Error RBRGen4_deleteNotifier(RBRGen4 *conn, const char *label);

/**
 * \brief Delete every notifier.
 *
 * \command{notifier delete all}
 *
 * \param [in] conn the instrument connection
 * \return #RBRGEN4_SUCCESS when the notifiers are successfully deleted
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when a deployment is enabled, or another hardware error occurs
 * \see RBRGen4_deleteNotifier()
 */
RBRGen4Error RBRGen4_deleteNotifierAll(RBRGen4 *conn);

/**
 * \brief `config <config_label>` command parameters.
 *
 * \see RBRGen4ConfigPool
 * \see RBRGen4_getConfig()
 * \see RBRGen4_setConfig()
 */
typedef struct RBRGen4Config {
    /**
     * \brief The configuration's label.
     *
     * Set by the caller to select the configuration to read.
     */
    char label[RBRGEN4_LABEL_NAME_MAX + 1];
} RBRGen4Config;

/**
 * \brief Read the schedules in a configuration.
 *
 * \command{config <config_label>}
 *
 * The caller sets RBRGen4Config.label to select the configuration.
 * The labels of the configuration's schedules are written to
 * \a scheduleList when it is given.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] config the configuration to read, selected by its label
 * \param [in,out] scheduleList the schedules in the configuration, or `NULL` to skip them
 * \return #RBRGEN4_SUCCESS when the configuration is read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the configuration does not exist, or another hardware error
 *         occurs
 * \return #RBRGEN4_TRUNCATED when \a scheduleList cannot hold every reported schedule, the first
 *         RBRGen4LabelList.size being stored, or a schedule label is longer than
 *         #RBRGEN4_LABEL_NAME_MAX, what fits being stored
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case, or \a scheduleList is given
 *         without storage: nothing is sent
 * \see RBRGen4_getConfigPool()
 * \see RBRGen4_setConfig()
 */
RBRGen4Error RBRGen4_getConfig(RBRGen4 *conn, RBRGen4Config *config,
                               RBRGen4LabelList *scheduleList);

/**
 * \brief Set the schedules in a configuration.
 *
 * \command{config <config_label>}
 *
 * Sends `schedulelist`, the command's only parameter. An empty
 * \a scheduleList sends `none`.
 *
 * \param [in] conn the instrument connection
 * \param [in] config the configuration to write, selected by its label
 * \param [in] scheduleList the schedules to put in the configuration
 * \return #RBRGEN4_SUCCESS when the configuration is written
 * \return #RBRGEN4_COMMAND_TOO_LONG when the list does not fit the command
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the configuration cannot be written, or another hardware
 *         error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is empty, holds a character other than a
 *         letter, a digit, `_` or `-`, or is `all` in any case, \a scheduleList is `NULL`, its
 *         length does not fit its array, or a schedule label is empty or holds a space, a control
 *         character, DEL or a byte from 0x80 on: nothing is sent
 * \see RBRGen4_getConfig()
 */
RBRGen4Error RBRGen4_setConfig(RBRGen4 *conn, const RBRGen4Config *config,
                               const RBRGen4LabelList *scheduleList);

/**
 * \brief `config` command parameters. The `list` is stored in a user provided
 * buffer (#pool).
 *
 * \see RBRGen4_getConfigPool()
 */
typedef struct RBRGen4ConfigPool {
    /** \brief The number of configurations #pool can hold. */
    int32_t size;

    /**
     * \brief The number of configurations stored in #pool. Never exceeds
     * #size.
     *
     * \see RBRGen4_getConfigCount() for the number the instrument has.
     * \see RBRGen4_getConfigMaxCount() for the number it can hold.
     */
    int32_t len;

    /** \brief User provided buffer of the configurations defined. */
    RBRGen4Config *pool;
} RBRGen4ConfigPool;

/**
 * \brief Populate the pool of the instrument's configurations.
 *
 * \command{config}
 *
 * Only the labels are reported; read a configuration's parameters with
 * RBRGen4_getConfig().
 *
 * \param [in] conn the instrument connection
 * \param [in,out] configPool the configurations defined, labels only
 * \return #RBRGEN4_SUCCESS when the configurations are read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \return #RBRGEN4_TRUNCATED when \a configPool cannot hold every reported configuration, the first
 *         RBRGen4ConfigPool.size being stored, or a configuration label is longer than
 *         #RBRGEN4_LABEL_NAME_MAX, what fits being stored
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a configPool has no storage
 * \see RBRGen4_getConfig()
 */
RBRGen4Error RBRGen4_getConfigPool(RBRGen4 *conn, RBRGen4ConfigPool *configPool);

/**
 * \brief Read the number of configurations defined on the instrument.
 *
 * \command{config count}
 *
 * \param [in] conn the instrument connection
 * \param [out] count the number of configurations defined
 * \return #RBRGEN4_SUCCESS when the count is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the count cannot be read, or another hardware error occurs
 * \see RBRGen4_getConfigPool()
 * \see RBRGen4_getConfigMaxCount()
 */
RBRGen4Error RBRGen4_getConfigCount(RBRGen4 *conn, int32_t *count);

/**
 * \brief Read the maximum number of configurations the instrument can hold.
 *
 * \command{config maxcount}
 *
 * \param [in] conn the instrument connection
 * \param [out] maxCount the maximum number of configurations
 * \return #RBRGEN4_SUCCESS when the maximum is successfully read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the maximum cannot be read, or another hardware error occurs
 * \see RBRGen4_getConfigCount()
 */
RBRGen4Error RBRGen4_getConfigMaxCount(RBRGen4 *conn, int32_t *maxCount);

/**
 * \brief Create an empty configuration.
 *
 * \command{config create <config_label>}
 *
 * Add schedules with RBRGen4_setConfig().
 *
 * \param [in] conn the instrument connection
 * \param [in] label the label to give the new configuration
 * \return #RBRGEN4_SUCCESS when the configuration is successfully created
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the configuration cannot be created, or another hardware
 *         error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is NULL or empty, holds a character other
 *         than a letter, a digit, `_` or `-`, or is `all` in any case, which the API reserves:
 *         nothing is sent
 * \see RBRGen4_deleteConfig()
 */
RBRGen4Error RBRGen4_createConfig(RBRGen4 *conn, const char *label);

/**
 * \brief Delete a configuration.
 *
 * \command{config delete <config_label>}
 *
 * \param [in] conn the instrument connection
 * \param [in] label the label of the configuration to delete
 * \return #RBRGEN4_SUCCESS when the configuration is successfully deleted
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the configuration does not exist, or another hardware error
 *         occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the label is NULL or empty, holds a character other
 *         than a letter, a digit, `_` or `-`, or is `all` in any case, which the API reserves:
 *         nothing is sent (use RBRGen4_deleteConfigAll() to delete every one)
 * \see RBRGen4_deleteConfigAll()
 * \see RBRGen4_createConfig()
 */
RBRGen4Error RBRGen4_deleteConfig(RBRGen4 *conn, const char *label);

/**
 * \brief Delete every configuration.
 *
 * \command{config delete all}
 *
 * \param [in] conn the instrument connection
 * \return #RBRGEN4_SUCCESS when the configurations are successfully deleted
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \see RBRGen4_deleteConfig()
 */
RBRGen4Error RBRGen4_deleteConfigAll(RBRGen4 *conn);

#ifdef __cplusplus
}
#endif

#endif /* LIBRBR_RBRGEN4CONFIGURATION_H */
