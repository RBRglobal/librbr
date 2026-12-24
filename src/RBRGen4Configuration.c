/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file RBRGen4Configuration.c
 *
 * \brief Library implementation.
 */

/* Required for PRId32. */
#include <inttypes.h>
/* Required for isnan, NAN. */
#include <math.h>
/* Required for snprintf. */
#include <stdio.h>
/* Required for strtol. */
#include <stdlib.h>
/* Required for memcpy, memset, strcat, strcmp. */
#include <string.h>

#include "RBRGen4.h"
#include "RBRGen4Internal.h"
#include "RBRGen4Configuration.h"

/**
 * \brief Find the enum value a response value names.
 *
 * \param [in] value the response value
 * \param [in] names the API's spellings, indexed by the enum's values
 * \param [in] count the number of names
 * \param [in] unknown the enum's value for a name the library does not know
 * \return the enum value, or \a unknown
 */
static unsigned int RBRGen4_parseName(const char *value, const char *const names[],
                                      unsigned int count, unsigned int unknown)
{
    for (unsigned int i = 0; i < count; ++i) {
        if (strcmp(names[i], value) == 0) {
            return i;
        }
    }

    return unknown;
}

RBRGen4Error RBRGen4_getCalibration(RBRGen4 *conn, RBRGen4Calibration *calibration)
{
    if (!RBRGen4_isLabel(calibration->label)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    /* The label selects the calibration to read, so it survives the reset. */
    RBR_RESET_EXCEPT(calibration, label);
    calibration->dateTime = RBRGEN4_NOT_SET;

    RBR_TRY(RBRGen4_converse(conn, "calibration %s", calibration->label));

    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        }

        /* A coefficient key is a group letter and an index: `a0`, `m11`. */
        char *end = NULL;
        char group = parameter.key[0];
        int32_t index = strtol(parameter.key + 1, &end, 10);
        bool coefficient = (parameter.key[1] != '\0' && *end == '\0' && index >= 0 &&
                            index < RBRGEN4_CALIBRATION_COEFFICIENT_MAX);

        if (strcmp(parameter.key, "equation") == 0) {
            snprintf(calibration->equation, sizeof(calibration->equation), "%s", parameter.value);
        } else if (strcmp(parameter.key, "datetime") == 0) {
            RBR_TRY(
                RBRGen4DateTime_parseScheduleTime(parameter.value, &calibration->dateTime, NULL));
        } else if (strcmp(parameter.key, "offset") == 0) {
            calibration->userOffset = RBRGen4_parseReal(parameter.value);
        } else if (strcmp(parameter.key, "slope") == 0) {
            calibration->userSlope = RBRGen4_parseReal(parameter.value);
        } else if (coefficient && group == 'a') {
            calibration->a[index] = RBRGen4_parseReal(parameter.value);
            if (index >= calibration->aCount) {
                calibration->aCount = index + 1;
            }
        } else if (coefficient && group == 'b') {
            calibration->b[index] = RBRGen4_parseReal(parameter.value);
            if (index >= calibration->bCount) {
                calibration->bCount = index + 1;
            }
        } else if (coefficient && group == 'm') {
            /* A reference which is not set is reported as `none`. */
            if (strcmp(parameter.value, "none") == 0) {
                continue;
            }

            snprintf(calibration->m[index], sizeof(calibration->m[index]), "%s", parameter.value);
            if (index >= calibration->mCount) {
                calibration->mCount = index + 1;
            }
        }
    }

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_setCalibration(RBRGen4 *conn, const RBRGen4Calibration *calibration,
                                    RBRGen4CalibrationGroup group)
{
    /* The group to send; the count of the other one is not read. */
    const float *coefficients = calibration->a;
    int32_t count = 0;
    char letter = 'a';
    if (group == RBRGEN4_CALIBRATION_GROUP_A) {
        count = calibration->aCount;
    } else if (group == RBRGEN4_CALIBRATION_GROUP_B) {
        coefficients = calibration->b;
        count = calibration->bCount;
        letter = 'b';
    }

    const bool dated = calibration->dateTime != RBRGEN4_NOT_SET;
    if (!RBRGen4_isLabel(calibration->label) || group >= RBRGEN4_CALIBRATION_GROUP_COUNT ||
        count < 0 || count > RBRGEN4_CALIBRATION_COEFFICIENT_MAX ||
        (dated && (calibration->dateTime < RBRGEN4_DATETIME_MIN ||
                   calibration->dateTime > RBRGEN4_DATETIME_MAX))) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn, "calibration %s", calibration->label));
    if (dated) {
        RBR_TRY(RBRGen4_appendCommand(conn, " datetime="));
        RBR_TRY(RBRGen4_appendDateTime(conn, calibration->dateTime));
    }
    RBR_TRY(RBRGen4_appendReal(conn, "offset", calibration->userOffset));
    RBR_TRY(RBRGen4_appendReal(conn, "slope", calibration->userSlope));
    for (int32_t i = 0; i < count; ++i) {
        char key[13];
        snprintf(key, sizeof(key), "%c%" PRId32, letter, i);
        RBR_TRY(RBRGen4_appendReal(conn, key, coefficients[i]));
    }

    return RBRGen4_converseBuffer(conn);
}

/** \brief The API's spellings of RBRGen4ScheduleStream's values. */
static const char *const RBRGen4ScheduleStream_names[RBRGEN4_SCHEDULE_STREAM_COUNT] = {
    [RBRGEN4_SCHEDULE_STREAM_OFF] = "off",
    [RBRGEN4_SCHEDULE_STREAM_USB] = "usb",
    [RBRGEN4_SCHEDULE_STREAM_SERIAL] = "serial",
    [RBRGEN4_SCHEDULE_STREAM_WIFI] = "wifi",
};

const char *RBRGen4ScheduleStream_name(RBRGen4ScheduleStream stream)
{
    if ((unsigned int) stream >= RBRGEN4_SCHEDULE_STREAM_COUNT) {
        return "unknown";
    }
    return RBRGen4ScheduleStream_names[stream];
}

/** \brief The API's spellings of RBRGen4ScheduleRepeat's values. */
static const char *const RBRGen4ScheduleRepeat_names[RBRGEN4_SCHEDULE_REPEAT_COUNT] = {
    [RBRGEN4_SCHEDULE_REPEAT_OFF] = "off",
    [RBRGEN4_SCHEDULE_REPEAT_COUNT_VALUE] = "count",
    [RBRGEN4_SCHEDULE_REPEAT_INF] = "inf",
};

const char *RBRGen4ScheduleRepeat_name(RBRGen4ScheduleRepeat repeat)
{
    if ((unsigned int) repeat >= RBRGEN4_SCHEDULE_REPEAT_COUNT) {
        return "unknown";
    }
    return RBRGen4ScheduleRepeat_names[repeat];
}

/** \brief The API's spellings of RBRGen4ChannelNature's values. */
static const char *const RBRGen4ChannelNature_names[RBRGEN4_CHANNEL_NATURE_COUNT] = {
    [RBRGEN4_CHANNEL_NATURE_SCIENTIFIC] = "scientific",
    [RBRGEN4_CHANNEL_NATURE_SYSTEM] = "system",
};

const char *RBRGen4ChannelNature_name(RBRGen4ChannelNature nature)
{
    if ((unsigned int) nature >= RBRGEN4_CHANNEL_NATURE_COUNT) {
        return "unknown";
    }
    return RBRGen4ChannelNature_names[nature];
}

static RBRGen4ChannelNature RBRGen4ChannelNature_parse(const char *value)
{
    return RBRGen4_parseName(value,
                             RBRGen4ChannelNature_names,
                             RBRGEN4_CHANNEL_NATURE_COUNT,
                             RBRGEN4_UNKNOWN_CHANNEL_NATURE);
}

/**
 * \brief Find the datatype a response value names.
 *
 * \param [in] value the response value
 * \return the datatype, or #RBRGEN4_UNKNOWN_DATA_TYPE
 */
static RBRGen4DataType RBRGen4DataType_parse(const char *value)
{
    for (int32_t dataType = 0; dataType < RBRGEN4_DATA_TYPE_COUNT; ++dataType) {
        if (strcmp(value, RBRGen4DataType_name(dataType)) == 0) {
            return dataType;
        }
    }

    return RBRGEN4_UNKNOWN_DATA_TYPE;
}

/**
 * \brief Set every member of a channel but its label to what it reads as when
 * the instrument does not report it.
 *
 * \param [in,out] entry the RBRGen4Channel
 */
static void RBRGen4Channel_reset(void *entry)
{
    RBRGen4Channel *channel = entry;

    RBR_RESET_EXCEPT(channel, label);
    channel->nature = RBRGEN4_UNKNOWN_CHANNEL_NATURE;
    channel->dataType = RBRGEN4_UNKNOWN_DATA_TYPE;
}

RBRGen4Error RBRGen4_getChannel(RBRGen4 *conn, RBRGen4Channel *channel)
{
    if (!RBRGen4_isLabel(channel->label)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBRGen4Channel_reset(channel);

    RBR_TRY(RBRGen4_converse(conn, "channel %s", channel->label));

    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "type") == 0) {
            snprintf(channel->type, sizeof(channel->type), "%s", parameter.value);
        } else if (strcmp(parameter.key, "settlingtime") == 0) {
            channel->settlingTime = strtol(parameter.value, NULL, 10);
        } else if (strcmp(parameter.key, "measuringtime") == 0) {
            channel->measuringTime = strtol(parameter.value, NULL, 10);
        } else if (strcmp(parameter.key, "readouttime") == 0) {
            channel->readOutTime = strtol(parameter.value, NULL, 10);
        } else if (strcmp(parameter.key, "userunits") == 0) {
            snprintf(channel->userUnits, sizeof(channel->userUnits), "%s", parameter.value);
        } else if (strcmp(parameter.key, "nature") == 0) {
            channel->nature = RBRGen4ChannelNature_parse(parameter.value);
        } else if (strcmp(parameter.key, "datatype") == 0) {
            channel->dataType = RBRGen4DataType_parse(parameter.value);
        } else if (strcmp(parameter.key, "derived") == 0) {
            channel->derived = (strcmp(parameter.value, "true") == 0);
        }
    }

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_setChannel(RBRGen4 *conn, const RBRGen4Channel *channel)
{
    if (!RBRGen4_isLabel(channel->label) || !RBRGen4_isToken(channel->userUnits)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    return RBRGen4_converse(conn, "channel %s userunits=%s", channel->label, channel->userUnits);
}

RBR_ASSERT_LABEL_FIRST(RBRGen4Channel);

RBRGen4Error RBRGen4_getChannelPool(RBRGen4 *conn, RBRGen4ChannelPool *channelPool)
{
    return RBRGen4_getResetPool(conn,
                                "channel",
                                (char *) channelPool->pool,
                                (int32_t) sizeof(*channelPool->pool),
                                channelPool->size,
                                &channelPool->len,
                                RBRGen4Channel_reset);
}

RBRGen4Error RBRGen4_getChannelPoolByNature(RBRGen4 *conn, RBRGen4ChannelNature nature,
                                            RBRGen4ChannelPool *channelPool)
{
    if (nature >= RBRGEN4_CHANNEL_NATURE_COUNT) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    return RBRGen4_getResetPool(conn,
                                nature == RBRGEN4_CHANNEL_NATURE_SYSTEM ? "channel system"
                                                                        : "channel scientific",
                                (char *) channelPool->pool,
                                (int32_t) sizeof(*channelPool->pool),
                                channelPool->size,
                                &channelPool->len,
                                RBRGen4Channel_reset);
}

RBRGen4Error RBRGen4_getChannelCount(RBRGen4 *conn, int32_t *count)
{
    return RBRGen4_getInt(conn, "channel", "count", count);
}

/** \brief The API's spellings of RBRGen4SettingsState's values. */
static const char *const RBRGen4SettingsState_names[RBRGEN4_SETTINGS_STATE_COUNT] = {
    [RBRGEN4_SETTINGS_STATE_OFF] = "off",
    [RBRGEN4_SETTINGS_STATE_ON] = "on",
};

const char *RBRGen4SettingsState_name(RBRGen4SettingsState state)
{
    if (state == RBRGEN4_SETTINGS_STATE_UNAVAILABLE) {
        return "unavailable setting state";
    }
    if ((unsigned int) state >= RBRGEN4_SETTINGS_STATE_COUNT) {
        return "unknown";
    }
    return RBRGen4SettingsState_names[state];
}

/**
 * \brief Find the setting state a response value names.
 *
 * \param [in] value the response value
 * \return the state, or #RBRGEN4_UNKNOWN_SETTINGS_STATE
 */
static RBRGen4SettingsState RBRGen4SettingsState_parse(const char *value)
{
    return RBRGen4_parseName(value,
                             RBRGen4SettingsState_names,
                             RBRGEN4_SETTINGS_STATE_COUNT,
                             RBRGEN4_UNKNOWN_SETTINGS_STATE);
}

RBRGen4Error RBRGen4_getSettings(RBRGen4 *conn, RBRGen4Settings *settings)
{
    memset(settings, 0, sizeof(RBRGen4Settings));
    settings->prompt = RBRGEN4_SETTINGS_STATE_UNAVAILABLE;
    settings->confirmation = RBRGEN4_SETTINGS_STATE_UNAVAILABLE;
    settings->busyIndicator = RBRGEN4_SETTINGS_STATE_UNAVAILABLE;

    RBR_TRY(RBRGen4_converse(conn, "settings"));

    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "prompt") == 0) {
            settings->prompt = RBRGen4SettingsState_parse(parameter.value);
        } else if (strcmp(parameter.key, "confirmation") == 0) {
            settings->confirmation = RBRGen4SettingsState_parse(parameter.value);
        } else if (strcmp(parameter.key, "busyindicator") == 0) {
            settings->busyIndicator = RBRGen4SettingsState_parse(parameter.value);
        } else if (strcmp(parameter.key, "pollpoweroffdelay") == 0) {
            settings->pollPowerOffDelay = strtol(parameter.value, NULL, 10);
        }
    }

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_setSettings(RBRGen4 *conn, const RBRGen4Settings *settings)
{
    if (settings->pollPowerOffDelay < 0 ||
        (settings->prompt >= RBRGEN4_SETTINGS_STATE_COUNT &&
         settings->prompt != RBRGEN4_SETTINGS_STATE_UNAVAILABLE) ||
        (settings->confirmation >= RBRGEN4_SETTINGS_STATE_COUNT &&
         settings->confirmation != RBRGEN4_SETTINGS_STATE_UNAVAILABLE) ||
        (settings->busyIndicator >= RBRGEN4_SETTINGS_STATE_COUNT &&
         settings->busyIndicator != RBRGEN4_SETTINGS_STATE_UNAVAILABLE)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn, "settings "));

    /* An unavailable parameter is left out. */
    if (settings->prompt < RBRGEN4_SETTINGS_STATE_COUNT) {
        RBR_TRY(
            RBRGen4_appendCommand(conn, "prompt=%s ", RBRGen4SettingsState_name(settings->prompt)));
    }
    if (settings->confirmation < RBRGEN4_SETTINGS_STATE_COUNT) {
        RBR_TRY(RBRGen4_appendCommand(
            conn, "confirmation=%s ", RBRGen4SettingsState_name(settings->confirmation)));
    }
    if (settings->busyIndicator < RBRGEN4_SETTINGS_STATE_COUNT) {
        RBR_TRY(RBRGen4_appendCommand(
            conn, "busyindicator=%s ", RBRGen4SettingsState_name(settings->busyIndicator)));
    }

    RBR_TRY(RBRGen4_appendCommand(conn, "pollpoweroffdelay=%" PRId32, settings->pollPowerOffDelay));

    /* The instrument answers with nothing at all once confirmation is off. */
    if (settings->confirmation == RBRGEN4_SETTINGS_STATE_OFF) {
        RBR_TRY(RBRGen4_appendCommand(conn, RBRGEN4_SEND_COMMAND_TERMINATOR));
        return RBRGen4_sendBuffer(conn);
    }

    return RBRGen4_converseBuffer(conn);
}

RBRGen4Error RBRGen4_getCastDetectionSettings(RBRGen4 *conn, RBRGen4CastDetectionSettings *settings)
{
    memset(settings, 0, sizeof(*settings));
    settings->presThreshold = NAN;
    settings->condThreshold = NAN;
    settings->refPeriod = RBRGEN4_NOT_SET;

    RBR_TRY(RBRGen4_converse(conn, "settings castdetection"));

    RBRGen4Error err = RBRGEN4_SUCCESS;
    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        /* A reference too long for its field. */
        RBRGen4Error copyErr = RBRGEN4_SUCCESS;
        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "presreference") == 0) {
            copyErr = RBRGen4_copyNullable(
                settings->presReference, sizeof(settings->presReference), parameter.value);
        } else if (strcmp(parameter.key, "presthreshold") == 0) {
            settings->presThreshold = RBRGen4_parseReal(parameter.value);
        } else if (strcmp(parameter.key, "condreference") == 0) {
            copyErr = RBRGen4_copyNullable(
                settings->condReference, sizeof(settings->condReference), parameter.value);
        } else if (strcmp(parameter.key, "condthreshold") == 0) {
            settings->condThreshold = RBRGen4_parseReal(parameter.value);
        } else if (strcmp(parameter.key, "refperiod") == 0) {
            settings->refPeriod = (RBRGen4Period) RBRGen4_parseInteger(parameter.value);
        }

        /* A truncated field is reported even when the rest of the reply fits. */
        if (copyErr != RBRGEN4_SUCCESS) {
            err = copyErr;
        }
    }

    return err;
}

/**
 * \brief Append ` <key>=<value>` to the command when the real is set (not
 * NaN).
 *
 * \param [in] conn the instrument connection
 * \param [in] key the parameter's key
 * \param [in] value the parameter's value; NaN when not set, which leaves the instrument's value as
 *                   it is
 * \return #RBRGEN4_SUCCESS when the parameter is appended, or not set
 * \return #RBRGEN4_COMMAND_TOO_LONG when it does not fit the command buffer
 */
static RBRGen4Error RBRGen4_appendSetReal(RBRGen4 *conn, const char *key, float value)
{
    if (isnan(value)) {
        return RBRGEN4_SUCCESS;
    }

    return RBRGen4_appendReal(conn, key, value);
}

RBRGen4Error RBRGen4_setCastDetectionSettings(RBRGen4 *conn,
                                              const RBRGen4CastDetectionSettings *settings)
{
    /* Nothing else clears a reference, so an empty one is sent, as `null`. */
    const char *presReference =
        settings->presReference[0] == '\0' ? RBRGEN4_NOT_SET_LABEL : settings->presReference;
    const char *condReference =
        settings->condReference[0] == '\0' ? RBRGEN4_NOT_SET_LABEL : settings->condReference;
    if (!RBRGen4_isToken(presReference) || !RBRGen4_isToken(condReference)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    /* The instrument bounds the thresholds and the period. Keys go in the
     * order it reports them. */
    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn, "settings castdetection presreference=%s", presReference));
    RBR_TRY(RBRGen4_appendSetReal(conn, "presthreshold", settings->presThreshold));
    RBR_TRY(RBRGen4_appendCommand(conn, " condreference=%s", condReference));
    RBR_TRY(RBRGen4_appendSetReal(conn, "condthreshold", settings->condThreshold));
    if (settings->refPeriod != RBRGEN4_NOT_SET) {
        RBR_TRY(RBRGen4_appendInteger(conn, "refperiod", settings->refPeriod));
    }

    return RBRGen4_converseBuffer(conn);
}

RBRGen4Error RBRGen4_getParameters(RBRGen4 *conn, RBRGen4Parameters *parameters)
{
    memset(parameters, 0, sizeof(RBRGen4Parameters));

    RBR_TRY(RBRGen4_converse(conn, "parameters"));

    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "altitude") == 0) {
            parameters->altitude = RBRGen4_parseReal(parameter.value);
        } else if (strcmp(parameter.key, "atmosphere") == 0) {
            parameters->atmosphere = RBRGen4_parseReal(parameter.value);
        } else if (strcmp(parameter.key, "avgsoundspeed") == 0) {
            parameters->avgSoundSpeed = RBRGen4_parseReal(parameter.value);
        } else if (strcmp(parameter.key, "density") == 0) {
            parameters->density = RBRGen4_parseReal(parameter.value);
        } else if (strcmp(parameter.key, "pressure") == 0) {
            parameters->pressure = RBRGen4_parseReal(parameter.value);
        } else if (strcmp(parameter.key, "salinity") == 0) {
            parameters->salinity = RBRGen4_parseReal(parameter.value);
        } else if (strcmp(parameter.key, "speccondtempco") == 0) {
            parameters->specCondTempCo = RBRGen4_parseReal(parameter.value);
        } else if (strcmp(parameter.key, "temperature") == 0) {
            parameters->temperature = RBRGen4_parseReal(parameter.value);
        }
    }

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_setParameters(RBRGen4 *conn, const RBRGen4Parameters *parameters)
{
    /* The instrument bounds these values. */
    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn, "parameters"));
    RBR_TRY(RBRGen4_appendReal(conn, "altitude", parameters->altitude));
    RBR_TRY(RBRGen4_appendReal(conn, "atmosphere", parameters->atmosphere));
    RBR_TRY(RBRGen4_appendReal(conn, "avgsoundspeed", parameters->avgSoundSpeed));
    RBR_TRY(RBRGen4_appendReal(conn, "density", parameters->density));
    RBR_TRY(RBRGen4_appendReal(conn, "pressure", parameters->pressure));
    RBR_TRY(RBRGen4_appendReal(conn, "salinity", parameters->salinity));
    RBR_TRY(RBRGen4_appendReal(conn, "speccondtempco", parameters->specCondTempCo));
    RBR_TRY(RBRGen4_appendReal(conn, "temperature", parameters->temperature));
    return RBRGen4_converseBuffer(conn);
}

RBRGen4Error RBRGen4_getGroup(RBRGen4 *conn, RBRGen4Group *group,
                              RBRGen4ChannelReferenceList *channelList)
{
    if (!RBRGen4_isLabel(group->label) ||
        (channelList != NULL && (channelList->references == NULL || channelList->size <= 0))) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBR_RESET_EXCEPT(group, label);
    if (channelList != NULL) {
        channelList->len = 0;
    }

    RBR_TRY(RBRGen4_converse(conn, "group %s", group->label));

    RBRGen4Error err = RBRGEN4_SUCCESS;
    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "channellist") == 0 && channelList != NULL) {
            err = RBRGen4_copyChannelReferenceList(channelList, parameter.value);
        }
    }

    return err;
}

RBRGen4Error RBRGen4_setGroup(RBRGen4 *conn, const RBRGen4Group *group,
                              const RBRGen4ChannelReferenceList *channelList)
{
    if (!RBRGen4_isLabel(group->label)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn, "group %s channellist=", group->label));
    RBR_TRY(RBRGen4_appendChannelReferenceList(conn, channelList));
    return RBRGen4_converseBuffer(conn);
}

RBR_ASSERT_LABEL_FIRST(RBRGen4Group);

RBRGen4Error RBRGen4_getGroupPool(RBRGen4 *conn, RBRGen4GroupPool *groupPool)
{
    return RBRGen4_getPool(conn,
                           "group",
                           (char *) groupPool->pool,
                           (int32_t) sizeof(*groupPool->pool),
                           groupPool->size,
                           &groupPool->len);
}

RBRGen4Error RBRGen4_getGroupCount(RBRGen4 *conn, int32_t *count)
{
    return RBRGen4_getInt(conn, "group", "count", count);
}

RBRGen4Error RBRGen4_getGroupMaxCount(RBRGen4 *conn, int32_t *maxCount)
{
    return RBRGen4_getInt(conn, "group", "maxcount", maxCount);
}

RBRGen4Error RBRGen4_createGroup(RBRGen4 *conn, const char *label)
{
    return RBRGen4_poolAction(conn, "group", "create", label);
}

RBRGen4Error RBRGen4_deleteGroup(RBRGen4 *conn, const char *label)
{
    return RBRGen4_poolAction(conn, "group", "delete", label);
}

RBRGen4Error RBRGen4_deleteGroupAll(RBRGen4 *conn)
{
    return RBRGen4_poolDeleteAll(conn, "group");
}

RBRGen4Error RBRGen4_getConfig(RBRGen4 *conn, RBRGen4Config *config, RBRGen4LabelList *scheduleList)
{
    if (!RBRGen4_isLabel(config->label) ||
        (scheduleList != NULL && (scheduleList->labels == NULL || scheduleList->size <= 0))) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBR_RESET_EXCEPT(config, label);
    if (scheduleList != NULL) {
        scheduleList->len = 0;
    }

    RBR_TRY(RBRGen4_converse(conn, "config %s", config->label));

    RBRGen4Error err = RBRGEN4_SUCCESS;
    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "schedulelist") == 0 && scheduleList != NULL) {
            err = RBRGen4_copyLabelList(scheduleList, parameter.value);
        }
    }

    return err;
}

RBRGen4Error RBRGen4_setConfig(RBRGen4 *conn, const RBRGen4Config *config,
                               const RBRGen4LabelList *scheduleList)
{
    if (!RBRGen4_isLabel(config->label)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn, "config %s schedulelist=", config->label));
    RBR_TRY(RBRGen4_appendLabelList(conn, scheduleList));
    return RBRGen4_converseBuffer(conn);
}

RBR_ASSERT_LABEL_FIRST(RBRGen4Config);

RBRGen4Error RBRGen4_getConfigPool(RBRGen4 *conn, RBRGen4ConfigPool *configPool)
{
    return RBRGen4_getPool(conn,
                           "config",
                           (char *) configPool->pool,
                           (int32_t) sizeof(*configPool->pool),
                           configPool->size,
                           &configPool->len);
}

RBRGen4Error RBRGen4_getConfigCount(RBRGen4 *conn, int32_t *count)
{
    return RBRGen4_getInt(conn, "config", "count", count);
}

RBRGen4Error RBRGen4_getConfigMaxCount(RBRGen4 *conn, int32_t *maxCount)
{
    return RBRGen4_getInt(conn, "config", "maxcount", maxCount);
}

RBRGen4Error RBRGen4_createConfig(RBRGen4 *conn, const char *label)
{
    return RBRGen4_poolAction(conn, "config", "create", label);
}

RBRGen4Error RBRGen4_deleteConfig(RBRGen4 *conn, const char *label)
{
    return RBRGen4_poolAction(conn, "config", "delete", label);
}

RBRGen4Error RBRGen4_deleteConfigAll(RBRGen4 *conn)
{
    return RBRGen4_poolDeleteAll(conn, "config");
}

/** \brief The API's spellings of RBRGen4ScheduleStorage's values. */
static const char *const RBRGen4ScheduleStorage_names[RBRGEN4_SCHEDULE_STORAGE_COUNT] = {
    [RBRGEN4_SCHEDULE_STORAGE_OFF] = "off",
    [RBRGEN4_SCHEDULE_STORAGE_ON] = "on",
};

const char *RBRGen4ScheduleStorage_name(RBRGen4ScheduleStorage storage)
{
    if (storage == RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE) {
        return "unavailable schedule storage";
    }
    if ((unsigned int) storage >= RBRGEN4_SCHEDULE_STORAGE_COUNT) {
        return "unknown";
    }
    return RBRGen4ScheduleStorage_names[storage];
}

/**
 * \brief Find the stream destination a response value names.
 *
 * \param [in] value the response value
 * \return the destination, or #RBRGEN4_UNKNOWN_SCHEDULE_STREAM
 */
static RBRGen4ScheduleStream RBRGen4ScheduleStream_parse(const char *value)
{
    return RBRGen4_parseName(value,
                             RBRGen4ScheduleStream_names,
                             RBRGEN4_SCHEDULE_STREAM_COUNT,
                             RBRGEN4_UNKNOWN_SCHEDULE_STREAM);
}

/**
 * \brief Find the storage state a response value names.
 *
 * \param [in] value the response value
 * \return the state, or #RBRGEN4_UNKNOWN_SCHEDULE_STORAGE
 */
static RBRGen4ScheduleStorage RBRGen4ScheduleStorage_parse(const char *value)
{
    return RBRGen4_parseName(value,
                             RBRGen4ScheduleStorage_names,
                             RBRGEN4_SCHEDULE_STORAGE_COUNT,
                             RBRGEN4_UNKNOWN_SCHEDULE_STORAGE);
}

/**
 * \brief Find the repeat rule a response value names.
 *
 * \param [in] value the response value
 * \return the rule, or #RBRGEN4_UNKNOWN_SCHEDULE_REPEAT
 */
static RBRGen4ScheduleRepeat RBRGen4ScheduleRepeat_parse(const char *value)
{
    return RBRGen4_parseName(value,
                             RBRGen4ScheduleRepeat_names,
                             RBRGEN4_SCHEDULE_REPEAT_COUNT,
                             RBRGEN4_UNKNOWN_SCHEDULE_REPEAT);
}

/**
 * \brief Check the label lists given to an object's getter, then empty them.
 *
 * \param [in,out] lists the lists; `NULL` where not given
 * \param [in] count the number of entries of \a lists
 * \return #RBRGEN4_SUCCESS when every list given has storage
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when a list given has none; no list is changed
 */
static RBRGen4Error RBRGen4_resetLabelLists(RBRGen4LabelList *const lists[], int32_t count)
{
    for (int32_t i = 0; i < count; ++i) {
        if (lists[i] != NULL && (lists[i]->labels == NULL || lists[i]->size <= 0)) {
            return RBRGEN4_INVALID_PARAMETER_VALUE;
        }
    }
    for (int32_t i = 0; i < count; ++i) {
        if (lists[i] != NULL) {
            lists[i]->len = 0;
        }
    }

    return RBRGEN4_SUCCESS;
}

/**
 * \brief Copy a reply parameter into the label list its key names, if that
 * list is given.
 *
 * \param [in] keys the keys of \a lists, in the same order
 * \param [in,out] lists the lists; `NULL` where not given
 * \param [in] count the number of entries of \a keys and \a lists
 * \param [in] parameter the reply parameter; its value is consumed when it is copied
 * \param [in] err the getter's result so far
 * \return #RBRGEN4_TRUNCATED when the list cannot hold every label, otherwise \a err: a truncated
 *         list is reported even when a later one fits
 */
static RBRGen4Error RBRGen4_copyKeyedLabelList(const char *const keys[],
                                               RBRGen4LabelList *const lists[], int32_t count,
                                               const RBRGen4ResponseParameter *parameter,
                                               RBRGen4Error err)
{
    for (int32_t i = 0; i < count; ++i) {
        if (lists[i] != NULL && strcmp(parameter->key, keys[i]) == 0 &&
            RBRGen4_copyLabelList(lists[i], parameter->value) != RBRGEN4_SUCCESS) {
            err = RBRGEN4_TRUNCATED;
        }
    }

    return err;
}

/**
 * \brief Append ` <key>=<labels>` to the command for each label list given;
 * an empty list as `none`.
 *
 * \param [in] conn the instrument connection
 * \param [in] keys the keys of \a lists, in the same order
 * \param [in] lists the lists; `NULL` where not given, which leaves the instrument's list as it is
 * \param [in] count the number of entries of \a keys and \a lists
 * \return #RBRGEN4_SUCCESS when every list given is appended
 * \return #RBRGEN4_COMMAND_TOO_LONG when the lists do not fit the command buffer
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when a list's length does not fit its array, or a label
 *         in it is empty
 */
static RBRGen4Error RBRGen4_appendKeyedLabelLists(RBRGen4 *conn, const char *const keys[],
                                                  const RBRGen4LabelList *const lists[],
                                                  int32_t count)
{
    for (int32_t i = 0; i < count; ++i) {
        if (lists[i] != NULL) {
            RBR_TRY(RBRGen4_appendCommand(conn, " %s=", keys[i]));
            RBR_TRY(RBRGen4_appendLabelList(conn, lists[i]));
        }
    }

    return RBRGEN4_SUCCESS;
}

/**
 * \brief Append ` <key>=<value>` to the command when the string is set (not
 * empty).
 *
 * Every string sent this way is a label or a reference, so it is checked as a
 * list entry is (RBRGen4_isToken()).
 *
 * \param [in] conn the instrument connection
 * \param [in] key the parameter's key
 * \param [in] value the parameter's value; empty when not set, which leaves the instrument's value
 *                   as it is
 * \return #RBRGEN4_SUCCESS when the parameter is appended, or not set
 * \return #RBRGEN4_COMMAND_TOO_LONG when it does not fit the command buffer
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the value is not a token; the command is not sent
 */
static RBRGen4Error RBRGen4_appendSetString(RBRGen4 *conn, const char *key, const char *value)
{
    if (value[0] == '\0') {
        return RBRGEN4_SUCCESS;
    }
    if (!RBRGen4_isToken(value)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    return RBRGen4_appendCommand(conn, " %s=%s", key, value);
}

/** \brief The number of label lists a schedule has. */
#define RBRGEN4_SCHEDULE_LIST_COUNT 3

/**
 * \brief The keys of a schedule's label lists, in the order of the getter's
 * and the setter's list parameters.
 */
static const char *const RBRGen4_scheduleListKeys[RBRGEN4_SCHEDULE_LIST_COUNT] = {
    "grouplist",
    "subschedulelist",
    "onexit",
};

/**
 * \brief Set every member of a schedule but its label to what it reads as when
 * the instrument does not report it.
 *
 * RBRGen4_setSchedule() refuses a schedule in this state.
 *
 * \param [in,out] entry the RBRGen4Schedule
 */
static void RBRGen4Schedule_reset(void *entry)
{
    RBRGen4Schedule *schedule = entry;

    RBR_RESET_EXCEPT(schedule, label);
    schedule->stream = RBRGEN4_UNKNOWN_SCHEDULE_STREAM;
    schedule->storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE;
    schedule->repeat = RBRGEN4_UNKNOWN_SCHEDULE_REPEAT;
    /* `repeatcount` is reported only with `repeat=count`. */
    schedule->repeatCount = RBRGEN4_NOT_SET;
}

RBRGen4Error RBRGen4_getSchedule(RBRGen4 *conn, RBRGen4Schedule *schedule,
                                 RBRGen4LabelList *groupList, RBRGen4LabelList *subscheduleList,
                                 RBRGen4LabelList *onExit)
{
    /* The lists, in the order of their keys, so that one loop walks them. */
    RBRGen4LabelList *const labelLists[RBRGEN4_SCHEDULE_LIST_COUNT] = {
        groupList,
        subscheduleList,
        onExit,
    };

    if (!RBRGen4_isLabel(schedule->label)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }
    RBR_TRY(RBRGen4_resetLabelLists(labelLists, RBRGEN4_SCHEDULE_LIST_COUNT));

    RBRGen4Schedule_reset(schedule);

    RBR_TRY(RBRGen4_converse(conn, "schedule %s", schedule->label));

    RBRGen4Error err = RBRGEN4_SUCCESS;
    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "stream") == 0) {
            schedule->stream = RBRGen4ScheduleStream_parse(parameter.value);
        } else if (strcmp(parameter.key, "storage") == 0) {
            schedule->storage = RBRGen4ScheduleStorage_parse(parameter.value);
        } else if (strcmp(parameter.key, "castdetection") == 0) {
            schedule->castDetection = strcmp(parameter.value, "on") == 0;
        } else if (strcmp(parameter.key, "repeat") == 0) {
            schedule->repeat = RBRGen4ScheduleRepeat_parse(parameter.value);
        } else if (strcmp(parameter.key, "repeatcount") == 0) {
            schedule->repeatCount = RBRGen4_parseInteger(parameter.value);
        } else {
            err = RBRGen4_copyKeyedLabelList(
                RBRGen4_scheduleListKeys, labelLists, RBRGEN4_SCHEDULE_LIST_COUNT, &parameter, err);
        }
    }

    return err;
}

RBRGen4Error RBRGen4_setSchedule(RBRGen4 *conn, const RBRGen4Schedule *schedule,
                                 const RBRGen4LabelList *groupList,
                                 const RBRGen4LabelList *subscheduleList,
                                 const RBRGen4LabelList *onExit)
{
    if (!RBRGen4_isLabel(schedule->label) || schedule->stream >= RBRGEN4_SCHEDULE_STREAM_COUNT ||
        (schedule->storage >= RBRGEN4_SCHEDULE_STORAGE_COUNT &&
         schedule->storage != RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE) ||
        schedule->repeat >= RBRGEN4_SCHEDULE_REPEAT_COUNT) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    /* The lists, in the order of their keys, so that one loop walks them. */
    const RBRGen4LabelList *const labelLists[RBRGEN4_SCHEDULE_LIST_COUNT] = {
        groupList,
        subscheduleList,
        onExit,
    };

    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn, "schedule %s", schedule->label));
    RBR_TRY(RBRGen4_appendKeyedLabelLists(
        conn, RBRGen4_scheduleListKeys, labelLists, RBRGEN4_SCHEDULE_LIST_COUNT));

    /* An unavailable `storage` is left out. */
    const char *storage = "";
    if (schedule->storage != RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE) {
        storage = schedule->storage == RBRGEN4_SCHEDULE_STORAGE_ON ? " storage=on" : " storage=off";
    }

    RBR_TRY(RBRGen4_appendCommand(conn,
                                  " stream=%s%s castdetection=%s repeat=%s",
                                  RBRGen4ScheduleStream_name(schedule->stream),
                                  storage,
                                  schedule->castDetection ? "on" : "off",
                                  RBRGen4ScheduleRepeat_name(schedule->repeat)));

    /* The instrument refuses `repeatcount` with any other rule, and refuses
     * `na`: a count not set is left as it is. */
    if (schedule->repeat == RBRGEN4_SCHEDULE_REPEAT_COUNT_VALUE &&
        schedule->repeatCount != RBRGEN4_NOT_SET) {
        RBR_TRY(RBRGen4_appendInteger(conn, "repeatcount", schedule->repeatCount));
    }

    return RBRGen4_converseBuffer(conn);
}

RBR_ASSERT_LABEL_FIRST(RBRGen4Schedule);

RBRGen4Error RBRGen4_getSchedulePool(RBRGen4 *conn, RBRGen4SchedulePool *schedulePool)
{
    return RBRGen4_getResetPool(conn,
                                "schedule",
                                (char *) schedulePool->pool,
                                (int32_t) sizeof(*schedulePool->pool),
                                schedulePool->size,
                                &schedulePool->len,
                                RBRGen4Schedule_reset);
}

RBRGen4Error RBRGen4_getScheduleCount(RBRGen4 *conn, int32_t *count)
{
    return RBRGen4_getInt(conn, "schedule", "count", count);
}

RBRGen4Error RBRGen4_getScheduleMaxCount(RBRGen4 *conn, int32_t *maxCount)
{
    return RBRGen4_getInt(conn, "schedule", "maxcount", maxCount);
}

RBRGen4Error RBRGen4_createSchedule(RBRGen4 *conn, const char *label)
{
    return RBRGen4_poolAction(conn, "schedule", "create", label);
}

RBRGen4Error RBRGen4_deleteSchedule(RBRGen4 *conn, const char *label)
{
    return RBRGen4_poolAction(conn, "schedule", "delete", label);
}

RBRGen4Error RBRGen4_deleteScheduleAll(RBRGen4 *conn)
{
    return RBRGen4_poolDeleteAll(conn, "schedule");
}

/** \brief The API's spellings of RBRGen4SubscheduleEntryCond's values. */
static const char *const RBRGen4SubscheduleEntryCond_names[RBRGEN4_SUBSCHEDULE_ENTRY_COND_COUNT] = {
    [RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE] = "immediate",
    [RBRGEN4_SUBSCHEDULE_ENTRY_COND_MESSAGE] = "message",
};

const char *RBRGen4SubscheduleEntryCond_name(RBRGen4SubscheduleEntryCond entryCond)
{
    if ((unsigned int) entryCond >= RBRGEN4_SUBSCHEDULE_ENTRY_COND_COUNT) {
        return "unknown";
    }
    return RBRGen4SubscheduleEntryCond_names[entryCond];
}

/** \brief The API's spellings of RBRGen4SubscheduleExitCond's values. */
static const char *const RBRGen4SubscheduleExitCond_names[RBRGEN4_SUBSCHEDULE_EXIT_COND_COUNT] = {
    [RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE] = "none",
    [RBRGEN4_SUBSCHEDULE_EXIT_COND_DURATION] = "duration",
    [RBRGEN4_SUBSCHEDULE_EXIT_COND_SAMPLECOUNT] = "samplecount",
    [RBRGEN4_SUBSCHEDULE_EXIT_COND_WAVE] = "wave",
    [RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE] = "message",
};

const char *RBRGen4SubscheduleExitCond_name(RBRGen4SubscheduleExitCond exitCond)
{
    if ((unsigned int) exitCond >= RBRGEN4_SUBSCHEDULE_EXIT_COND_COUNT) {
        return "unknown";
    }
    return RBRGen4SubscheduleExitCond_names[exitCond];
}

/** \brief The API's spellings of RBRGen4SubscheduleWindow's values. */
static const char *const RBRGen4SubscheduleWindow_names[RBRGEN4_SUBSCHEDULE_WINDOW_COUNT] = {
    [RBRGEN4_SUBSCHEDULE_WINDOW_OFF] = "off",
    [RBRGEN4_SUBSCHEDULE_WINDOW_SAMPLECOUNT] = "samplecount",
    [RBRGEN4_SUBSCHEDULE_WINDOW_TIDE] = "tide",
    [RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE] = "reference",
};

const char *RBRGen4SubscheduleWindow_name(RBRGen4SubscheduleWindow window)
{
    if ((unsigned int) window >= RBRGEN4_SUBSCHEDULE_WINDOW_COUNT) {
        return "unknown";
    }
    return RBRGen4SubscheduleWindow_names[window];
}

/** \brief The API's spellings of RBRGen4SubscheduleBinDirection's values. */
static const char
    *const RBRGen4SubscheduleBinDirection_names[RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_COUNT] = {
        [RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_EITHER] = "either",
        [RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_INCREMENTING] = "incrementing",
        [RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_DECREMENTING] = "decrementing",
};

const char *RBRGen4SubscheduleBinDirection_name(RBRGen4SubscheduleBinDirection binDirection)
{
    if ((unsigned int) binDirection >= RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_COUNT) {
        return "unknown";
    }
    return RBRGen4SubscheduleBinDirection_names[binDirection];
}

/**
 * \brief Find the entry condition a response value names.
 *
 * \param [in] value the response value
 * \return the condition, or #RBRGEN4_UNKNOWN_SUBSCHEDULE_ENTRY_COND
 */
static RBRGen4SubscheduleEntryCond RBRGen4SubscheduleEntryCond_parse(const char *value)
{
    return RBRGen4_parseName(value,
                             RBRGen4SubscheduleEntryCond_names,
                             RBRGEN4_SUBSCHEDULE_ENTRY_COND_COUNT,
                             RBRGEN4_UNKNOWN_SUBSCHEDULE_ENTRY_COND);
}

/**
 * \brief Find the exit condition a response value names.
 *
 * \param [in] value the response value
 * \return the condition, or #RBRGEN4_UNKNOWN_SUBSCHEDULE_EXIT_COND
 */
static RBRGen4SubscheduleExitCond RBRGen4SubscheduleExitCond_parse(const char *value)
{
    return RBRGen4_parseName(value,
                             RBRGen4SubscheduleExitCond_names,
                             RBRGEN4_SUBSCHEDULE_EXIT_COND_COUNT,
                             RBRGEN4_UNKNOWN_SUBSCHEDULE_EXIT_COND);
}

/**
 * \brief Find the window a response value names.
 *
 * \param [in] value the response value
 * \return the window, or #RBRGEN4_UNKNOWN_SUBSCHEDULE_WINDOW
 */
static RBRGen4SubscheduleWindow RBRGen4SubscheduleWindow_parse(const char *value)
{
    return RBRGen4_parseName(value,
                             RBRGen4SubscheduleWindow_names,
                             RBRGEN4_SUBSCHEDULE_WINDOW_COUNT,
                             RBRGEN4_UNKNOWN_SUBSCHEDULE_WINDOW);
}

/**
 * \brief Find the bin direction a response value names.
 *
 * \param [in] value the response value
 * \return the direction, or #RBRGEN4_UNKNOWN_SUBSCHEDULE_BIN_DIRECTION
 */
static RBRGen4SubscheduleBinDirection RBRGen4SubscheduleBinDirection_parse(const char *value)
{
    return RBRGen4_parseName(value,
                             RBRGen4SubscheduleBinDirection_names,
                             RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_COUNT,
                             RBRGEN4_UNKNOWN_SUBSCHEDULE_BIN_DIRECTION);
}

/** \brief The number of label lists a sub-schedule has. */
#define RBRGEN4_SUBSCHEDULE_LIST_COUNT 2

/**
 * \brief The keys of a sub-schedule's label lists, in the order of the getter's
 * and the setter's list parameters.
 */
static const char *const RBRGen4_subscheduleListKeys[RBRGEN4_SUBSCHEDULE_LIST_COUNT] = {
    "onentry",
    "onexit",
};

/**
 * \brief Set every member of a sub-schedule but its label to what it reads as
 * when the instrument does not report it.
 *
 * RBRGen4_setSubschedule() refuses a sub-schedule in this state.
 *
 * \param [in,out] entry the RBRGen4Subschedule
 */
static void RBRGen4Subschedule_reset(void *entry)
{
    RBRGen4Subschedule *subschedule = entry;

    RBR_RESET_EXCEPT(subschedule, label);
    subschedule->entryCond = RBRGEN4_UNKNOWN_SUBSCHEDULE_ENTRY_COND;
    subschedule->exitCond = RBRGEN4_UNKNOWN_SUBSCHEDULE_EXIT_COND;
    subschedule->window = RBRGEN4_UNKNOWN_SUBSCHEDULE_WINDOW;
    /* A parameter which applies only with a given condition or window is
     * reported only then. */
    subschedule->duration = RBRGEN4_NOT_SET;
    subschedule->sampleCount = RBRGEN4_NOT_SET;
    subschedule->windowSize = NAN;
    subschedule->windowAlign = NAN;
}

RBRGen4Error RBRGen4_getSubschedule(RBRGen4 *conn, RBRGen4Subschedule *subschedule,
                                    RBRGen4LabelList *onEntry, RBRGen4LabelList *onExit)
{
    /* The lists, in the order of their keys, so that one loop walks them. */
    RBRGen4LabelList *const labelLists[RBRGEN4_SUBSCHEDULE_LIST_COUNT] = {
        onEntry,
        onExit,
    };

    if (!RBRGen4_isLabel(subschedule->label)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }
    RBR_TRY(RBRGen4_resetLabelLists(labelLists, RBRGEN4_SUBSCHEDULE_LIST_COUNT));

    RBRGen4Subschedule_reset(subschedule);

    RBR_TRY(RBRGen4_converse(conn, "subschedule %s", subschedule->label));

    RBRGen4Error err = RBRGEN4_SUCCESS;
    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        /* A message or reference too long for its field. */
        RBRGen4Error copyErr = RBRGEN4_SUCCESS;
        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "entrycond") == 0) {
            subschedule->entryCond = RBRGen4SubscheduleEntryCond_parse(parameter.value);
        } else if (strcmp(parameter.key, "entrymsg") == 0) {
            copyErr = RBRGen4_copyNullable(
                subschedule->entryMsg, sizeof(subschedule->entryMsg), parameter.value);
        } else if (strcmp(parameter.key, "exitcond") == 0) {
            subschedule->exitCond = RBRGen4SubscheduleExitCond_parse(parameter.value);
        } else if (strcmp(parameter.key, "duration") == 0) {
            subschedule->duration = RBRGen4_parseInteger(parameter.value);
        } else if (strcmp(parameter.key, "samplecount") == 0) {
            subschedule->sampleCount = RBRGen4_parseInteger(parameter.value);
        } else if (strcmp(parameter.key, "exitmsg") == 0) {
            copyErr = RBRGen4_copyNullable(
                subschedule->exitMsg, sizeof(subschedule->exitMsg), parameter.value);
        } else if (strcmp(parameter.key, "period") == 0) {
            subschedule->period = strtol(parameter.value, NULL, 10);
        } else if (strcmp(parameter.key, "downsampling") == 0) {
            subschedule->downsampling = strcmp(parameter.value, "on") == 0;
        } else if (strcmp(parameter.key, "window") == 0) {
            subschedule->window = RBRGen4SubscheduleWindow_parse(parameter.value);
        } else if (strcmp(parameter.key, "windowsize") == 0) {
            subschedule->windowSize = RBRGen4_parseReal(parameter.value);
        } else if (strcmp(parameter.key, "windowreference") == 0) {
            copyErr = RBRGen4_copyNullable(subschedule->windowReference,
                                           sizeof(subschedule->windowReference),
                                           parameter.value);
        } else if (strcmp(parameter.key, "windowalign") == 0) {
            subschedule->windowAlign = RBRGen4_parseReal(parameter.value);
        } else if (strcmp(parameter.key, "bindirection") == 0) {
            subschedule->binDirection = RBRGen4SubscheduleBinDirection_parse(parameter.value);
        } else {
            err = RBRGen4_copyKeyedLabelList(RBRGen4_subscheduleListKeys,
                                             labelLists,
                                             RBRGEN4_SUBSCHEDULE_LIST_COUNT,
                                             &parameter,
                                             err);
        }

        /* A truncated field is reported even when the rest of the reply fits. */
        if (copyErr != RBRGEN4_SUCCESS) {
            err = copyErr;
        }
    }

    return err;
}

RBRGen4Error RBRGen4_setSubschedule(RBRGen4 *conn, const RBRGen4Subschedule *subschedule,
                                    const RBRGen4LabelList *onEntry, const RBRGen4LabelList *onExit)
{
    const bool reference = subschedule->window == RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE;
    if (!RBRGen4_isLabel(subschedule->label) ||
        subschedule->entryCond >= RBRGEN4_SUBSCHEDULE_ENTRY_COND_COUNT ||
        subschedule->exitCond >= RBRGEN4_SUBSCHEDULE_EXIT_COND_COUNT ||
        subschedule->window >= RBRGEN4_SUBSCHEDULE_WINDOW_COUNT ||
        (reference && subschedule->binDirection >= RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_COUNT)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    /* The lists, in the order of their keys, so that one loop walks them. */
    const RBRGen4LabelList *const labelLists[RBRGEN4_SUBSCHEDULE_LIST_COUNT] = {
        onEntry,
        onExit,
    };

    /* A parameter is sent only with the condition or window it applies to,
     * as the instrument refuses it otherwise, and only when it is set, as
     * the instrument refuses `na` and `null` would clear it. */
    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn,
                                  "subschedule %s entrycond=%s",
                                  subschedule->label,
                                  RBRGen4SubscheduleEntryCond_name(subschedule->entryCond)));
    if (subschedule->entryCond == RBRGEN4_SUBSCHEDULE_ENTRY_COND_MESSAGE) {
        RBR_TRY(RBRGen4_appendSetString(conn, "entrymsg", subschedule->entryMsg));
    }

    RBR_TRY(RBRGen4_appendCommand(
        conn, " exitcond=%s", RBRGen4SubscheduleExitCond_name(subschedule->exitCond)));
    switch (subschedule->exitCond) {
    case RBRGEN4_SUBSCHEDULE_EXIT_COND_DURATION:
        if (subschedule->duration != RBRGEN4_NOT_SET) {
            RBR_TRY(RBRGen4_appendInteger(conn, "duration", subschedule->duration));
        }
        break;
    case RBRGEN4_SUBSCHEDULE_EXIT_COND_SAMPLECOUNT:
    case RBRGEN4_SUBSCHEDULE_EXIT_COND_WAVE:
        if (subschedule->sampleCount != RBRGEN4_NOT_SET) {
            RBR_TRY(RBRGen4_appendInteger(conn, "samplecount", subschedule->sampleCount));
        }
        break;
    case RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE:
        RBR_TRY(RBRGen4_appendSetString(conn, "exitmsg", subschedule->exitMsg));
        break;
    default:
        break;
    }

    RBR_TRY(RBRGen4_appendCommand(conn,
                                  " period=%" PRId32 " downsampling=%s window=%s",
                                  subschedule->period,
                                  subschedule->downsampling ? "on" : "off",
                                  RBRGen4SubscheduleWindow_name(subschedule->window)));
    if (subschedule->window != RBRGEN4_SUBSCHEDULE_WINDOW_OFF) {
        RBR_TRY(RBRGen4_appendSetReal(conn, "windowsize", subschedule->windowSize));
    }
    /* `bindirection` has no value that is not set, so a reference window
     * always sends it; a NaN `windowalign` is left out. */
    if (reference) {
        RBR_TRY(RBRGen4_appendSetString(conn, "windowreference", subschedule->windowReference));
        RBR_TRY(RBRGen4_appendSetReal(conn, "windowalign", subschedule->windowAlign));
        RBR_TRY(
            RBRGen4_appendCommand(conn,
                                  " bindirection=%s",
                                  RBRGen4SubscheduleBinDirection_name(subschedule->binDirection)));
    }

    RBR_TRY(RBRGen4_appendKeyedLabelLists(
        conn, RBRGen4_subscheduleListKeys, labelLists, RBRGEN4_SUBSCHEDULE_LIST_COUNT));

    return RBRGen4_converseBuffer(conn);
}

RBR_ASSERT_LABEL_FIRST(RBRGen4Subschedule);

RBRGen4Error RBRGen4_getSubschedulePool(RBRGen4 *conn, RBRGen4SubschedulePool *subschedulePool)
{
    return RBRGen4_getResetPool(conn,
                                "subschedule",
                                (char *) subschedulePool->pool,
                                (int32_t) sizeof(*subschedulePool->pool),
                                subschedulePool->size,
                                &subschedulePool->len,
                                RBRGen4Subschedule_reset);
}

RBRGen4Error RBRGen4_getSubscheduleCount(RBRGen4 *conn, int32_t *count)
{
    return RBRGen4_getInt(conn, "subschedule", "count", count);
}

RBRGen4Error RBRGen4_getSubscheduleMaxCount(RBRGen4 *conn, int32_t *maxCount)
{
    return RBRGen4_getInt(conn, "subschedule", "maxcount", maxCount);
}

RBRGen4Error RBRGen4_createSubschedule(RBRGen4 *conn, const char *label)
{
    return RBRGen4_poolAction(conn, "subschedule", "create", label);
}

RBRGen4Error RBRGen4_deleteSubschedule(RBRGen4 *conn, const char *label)
{
    return RBRGen4_poolAction(conn, "subschedule", "delete", label);
}

RBRGen4Error RBRGen4_deleteSubscheduleAll(RBRGen4 *conn)
{
    return RBRGen4_poolDeleteAll(conn, "subschedule");
}

/** \brief The API's spellings of RBRGen4MessageClass's values. */
static const char *const RBRGen4MessageClass_names[RBRGEN4_MESSAGE_CLASS_COUNT] = {
    [RBRGEN4_MESSAGE_CLASS_PURE] = "pure",
    [RBRGEN4_MESSAGE_CLASS_VALUED] = "valued",
};

const char *RBRGen4MessageClass_name(RBRGen4MessageClass messageClass)
{
    if ((unsigned int) messageClass >= RBRGEN4_MESSAGE_CLASS_COUNT) {
        return "unknown";
    }
    return RBRGen4MessageClass_names[messageClass];
}

/**
 * \brief Find the message class a response value names.
 *
 * \param [in] value the response value
 * \return the class, or #RBRGEN4_UNKNOWN_MESSAGE_CLASS
 */
static RBRGen4MessageClass RBRGen4MessageClass_parse(const char *value)
{
    return RBRGen4_parseName(value,
                             RBRGen4MessageClass_names,
                             RBRGEN4_MESSAGE_CLASS_COUNT,
                             RBRGEN4_UNKNOWN_MESSAGE_CLASS);
}

/**
 * \brief Set every member of a message but its label to what it reads as when
 * the instrument does not report it.
 *
 * RBRGen4_setMessage() refuses a message in this state.
 *
 * \param [in,out] entry the RBRGen4Message
 */
static void RBRGen4Message_reset(void *entry)
{
    RBRGen4Message *message = entry;

    RBR_RESET_EXCEPT(message, label);
    message->messageClass = RBRGEN4_UNKNOWN_MESSAGE_CLASS;
    /* `value` is reported only for a valued message. */
    message->value = NAN;
}

RBRGen4Error RBRGen4_getMessage(RBRGen4 *conn, RBRGen4Message *message,
                                RBRGen4LabelList *channelList)
{
    if (!RBRGen4_isLabel(message->label)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }
    /* Checks the list's storage before emptying it, as the other getters do. */
    RBR_TRY(RBRGen4_resetLabelLists(&channelList, 1));

    RBRGen4Message_reset(message);

    RBR_TRY(RBRGen4_converse(conn, "message %s", message->label));

    RBRGen4Error err = RBRGEN4_SUCCESS;
    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "class") == 0) {
            message->messageClass = RBRGen4MessageClass_parse(parameter.value);
        } else if (strcmp(parameter.key, "storage") == 0) {
            message->storage = strcmp(parameter.value, "on") == 0;
        } else if (strcmp(parameter.key, "value") == 0) {
            message->value = RBRGen4_parseReal(parameter.value);
        } else if (strcmp(parameter.key, "channellist") == 0 && channelList != NULL) {
            err = RBRGen4_copyLabelList(channelList, parameter.value);
        }
    }

    return err;
}

RBRGen4Error RBRGen4_setMessage(RBRGen4 *conn, const RBRGen4Message *message)
{
    if (!RBRGen4_isLabel(message->label) || message->messageClass >= RBRGEN4_MESSAGE_CLASS_COUNT) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn,
                                  "message %s class=%s storage=%s",
                                  message->label,
                                  RBRGen4MessageClass_name(message->messageClass),
                                  message->storage ? "on" : "off"));
    /* The instrument refuses `value` for a pure message, and refuses `na`: a
     * value not set is left as it is. */
    if (message->messageClass == RBRGEN4_MESSAGE_CLASS_VALUED) {
        RBR_TRY(RBRGen4_appendSetReal(conn, "value", message->value));
    }

    return RBRGen4_converseBuffer(conn);
}

RBR_ASSERT_LABEL_FIRST(RBRGen4Message);

RBRGen4Error RBRGen4_getMessagePool(RBRGen4 *conn, RBRGen4MessagePool *messagePool)
{
    return RBRGen4_getResetPool(conn,
                                "message",
                                (char *) messagePool->pool,
                                (int32_t) sizeof(*messagePool->pool),
                                messagePool->size,
                                &messagePool->len,
                                RBRGen4Message_reset);
}

RBRGen4Error RBRGen4_getMessageCount(RBRGen4 *conn, int32_t *count)
{
    return RBRGen4_getInt(conn, "message", "count", count);
}

RBRGen4Error RBRGen4_getMessageMaxCount(RBRGen4 *conn, int32_t *maxCount)
{
    return RBRGen4_getInt(conn, "message", "maxcount", maxCount);
}

RBRGen4Error RBRGen4_createMessage(RBRGen4 *conn, const char *label)
{
    return RBRGen4_poolAction(conn, "message", "create", label);
}

RBRGen4Error RBRGen4_deleteMessage(RBRGen4 *conn, const char *label)
{
    return RBRGen4_poolAction(conn, "message", "delete", label);
}

RBRGen4Error RBRGen4_deleteMessageAll(RBRGen4 *conn)
{
    return RBRGen4_poolDeleteAll(conn, "message");
}

RBRGen4Error RBRGen4_postMessage(RBRGen4 *conn, const char *label)
{
    /* `message post <label>` has the form of a pool action. */
    return RBRGen4_poolAction(conn, "message", "post", label);
}

/** \brief The API's spellings of RBRGen4NotifierOperator's values. */
static const char *const RBRGen4NotifierOperator_names[RBRGEN4_NOTIFIER_OPERATOR_COUNT] = {
    [RBRGEN4_NOTIFIER_OPERATOR_GTE] = "gte",
    [RBRGEN4_NOTIFIER_OPERATOR_GT] = "gt",
    [RBRGEN4_NOTIFIER_OPERATOR_LT] = "lt",
    [RBRGEN4_NOTIFIER_OPERATOR_LTE] = "lte",
    [RBRGEN4_NOTIFIER_OPERATOR_EQ] = "eq",
};

const char *RBRGen4NotifierOperator_name(RBRGen4NotifierOperator notifierOperator)
{
    if ((unsigned int) notifierOperator >= RBRGEN4_NOTIFIER_OPERATOR_COUNT) {
        return "unknown";
    }
    return RBRGen4NotifierOperator_names[notifierOperator];
}

/** \brief The API's spellings of RBRGen4NotifierTrigger's values. */
static const char *const RBRGen4NotifierTrigger_names[RBRGEN4_NOTIFIER_TRIGGER_COUNT] = {
    [RBRGEN4_NOTIFIER_TRIGGER_EDGE] = "edge",
    [RBRGEN4_NOTIFIER_TRIGGER_LEVEL] = "level",
};

const char *RBRGen4NotifierTrigger_name(RBRGen4NotifierTrigger trigger)
{
    if ((unsigned int) trigger >= RBRGEN4_NOTIFIER_TRIGGER_COUNT) {
        return "unknown";
    }
    return RBRGen4NotifierTrigger_names[trigger];
}

/**
 * \brief Find the notifier operator a response value names.
 *
 * \param [in] value the response value
 * \return the operator, or #RBRGEN4_UNKNOWN_NOTIFIER_OPERATOR
 */
static RBRGen4NotifierOperator RBRGen4NotifierOperator_parse(const char *value)
{
    return RBRGen4_parseName(value,
                             RBRGen4NotifierOperator_names,
                             RBRGEN4_NOTIFIER_OPERATOR_COUNT,
                             RBRGEN4_UNKNOWN_NOTIFIER_OPERATOR);
}

/**
 * \brief Find the notifier trigger a response value names.
 *
 * \param [in] value the response value
 * \return the trigger, or #RBRGEN4_UNKNOWN_NOTIFIER_TRIGGER
 */
static RBRGen4NotifierTrigger RBRGen4NotifierTrigger_parse(const char *value)
{
    return RBRGen4_parseName(value,
                             RBRGen4NotifierTrigger_names,
                             RBRGEN4_NOTIFIER_TRIGGER_COUNT,
                             RBRGEN4_UNKNOWN_NOTIFIER_TRIGGER);
}

/**
 * \brief Set every member of a notifier but its label to what it reads as when
 * the instrument does not report it.
 *
 * RBRGen4_setNotifier() refuses a notifier in this state.
 *
 * \param [in,out] entry the RBRGen4Notifier
 */
static void RBRGen4Notifier_reset(void *entry)
{
    RBRGen4Notifier *notifier = entry;

    RBR_RESET_EXCEPT(notifier, label);
    notifier->notifierOperator = RBRGEN4_UNKNOWN_NOTIFIER_OPERATOR;
    notifier->trigger = RBRGEN4_UNKNOWN_NOTIFIER_TRIGGER;
    notifier->value = NAN;
}

RBRGen4Error RBRGen4_getNotifier(RBRGen4 *conn, RBRGen4Notifier *notifier)
{
    if (!RBRGen4_isLabel(notifier->label)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBRGen4Notifier_reset(notifier);

    RBR_TRY(RBRGen4_converse(conn, "notifier %s", notifier->label));

    RBRGen4Error err = RBRGEN4_SUCCESS;
    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        /* A reference or message too long for its field. */
        RBRGen4Error copyErr = RBRGEN4_SUCCESS;
        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "reference") == 0) {
            copyErr = RBRGen4_copyNullable(
                notifier->reference, sizeof(notifier->reference), parameter.value);
        } else if (strcmp(parameter.key, "operator") == 0) {
            notifier->notifierOperator = RBRGen4NotifierOperator_parse(parameter.value);
        } else if (strcmp(parameter.key, "value") == 0) {
            notifier->value = RBRGen4_parseReal(parameter.value);
        } else if (strcmp(parameter.key, "message") == 0) {
            copyErr =
                RBRGen4_copyNullable(notifier->message, sizeof(notifier->message), parameter.value);
        } else if (strcmp(parameter.key, "trigger") == 0) {
            notifier->trigger = RBRGen4NotifierTrigger_parse(parameter.value);
        }

        /* A truncated field is reported even when the rest of the reply fits. */
        if (copyErr != RBRGEN4_SUCCESS) {
            err = copyErr;
        }
    }

    return err;
}

RBRGen4Error RBRGen4_setNotifier(RBRGen4 *conn, const RBRGen4Notifier *notifier)
{
    if (!RBRGen4_isLabel(notifier->label) ||
        notifier->notifierOperator >= RBRGEN4_NOTIFIER_OPERATOR_COUNT ||
        notifier->trigger >= RBRGEN4_NOTIFIER_TRIGGER_COUNT) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    /* A reference, value or message is sent only when it is set, as the
     * instrument refuses `na` and `null` would clear it. Keys go in the order
     * the instrument reports them. */
    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn, "notifier %s", notifier->label));
    RBR_TRY(RBRGen4_appendSetString(conn, "reference", notifier->reference));
    RBR_TRY(RBRGen4_appendCommand(
        conn, " operator=%s", RBRGen4NotifierOperator_name(notifier->notifierOperator)));
    RBR_TRY(RBRGen4_appendSetReal(conn, "value", notifier->value));
    RBR_TRY(RBRGen4_appendSetString(conn, "message", notifier->message));
    RBR_TRY(
        RBRGen4_appendCommand(conn, " trigger=%s", RBRGen4NotifierTrigger_name(notifier->trigger)));

    return RBRGen4_converseBuffer(conn);
}

RBR_ASSERT_LABEL_FIRST(RBRGen4Notifier);

RBRGen4Error RBRGen4_getNotifierPool(RBRGen4 *conn, RBRGen4NotifierPool *notifierPool)
{
    return RBRGen4_getResetPool(conn,
                                "notifier",
                                (char *) notifierPool->pool,
                                (int32_t) sizeof(*notifierPool->pool),
                                notifierPool->size,
                                &notifierPool->len,
                                RBRGen4Notifier_reset);
}

RBRGen4Error RBRGen4_getNotifierCount(RBRGen4 *conn, int32_t *count)
{
    return RBRGen4_getInt(conn, "notifier", "count", count);
}

RBRGen4Error RBRGen4_getNotifierMaxCount(RBRGen4 *conn, int32_t *maxCount)
{
    return RBRGen4_getInt(conn, "notifier", "maxcount", maxCount);
}

RBRGen4Error RBRGen4_createNotifier(RBRGen4 *conn, const char *label)
{
    return RBRGen4_poolAction(conn, "notifier", "create", label);
}

RBRGen4Error RBRGen4_deleteNotifier(RBRGen4 *conn, const char *label)
{
    return RBRGen4_poolAction(conn, "notifier", "delete", label);
}

RBRGen4Error RBRGen4_deleteNotifierAll(RBRGen4 *conn)
{
    return RBRGen4_poolDeleteAll(conn, "notifier");
}
