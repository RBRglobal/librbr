/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file RBRGen4HardwareErrors.c
 *
 * \brief Library implementation.
 */

/* Required for size_t. */
#include <stddef.h>
/* Required for strlen. */
#include <string.h>

#include "RBRGen4.h"
#include "RBRGen4HardwareErrors.h"

/**
 * \brief Every hardware error and its name, as `X(error, name)`.
 *
 * Expanded twice below, into the codes and into the names, so that each code
 * is written beside its name.
 */
#define HARDWARE_ERRORS(X)                                                                         \
    X(RBRGEN4_HARDWARE_ERROR_NONE, "none")                                                         \
    X(RBRGEN4_HARDWARE_ERROR_COMMAND_PARSER_BUSY, "command parser busy")                           \
    X(RBRGEN4_HARDWARE_ERROR_INVALID_COMMAND, "invalid command")                                   \
    X(RBRGEN4_HARDWARE_ERROR_FEATURE_NOT_YET_IMPLEMENTED, "feature not yet implemented")           \
    X(RBRGEN4_HARDWARE_ERROR_COMMAND_PROHIBITED_WHILE_LOGGING, "command prohibited while logging") \
    X(RBRGEN4_HARDWARE_ERROR_COMMAND_PROHIBITED_DURING_POLLING_PERSISTENCE_WINDOW,                 \
      "command prohibited during polling persistence window")                                      \
    X(RBRGEN4_HARDWARE_ERROR_EXPECTED_ARGUMENT_MISSING, "expected argument missing")               \
    X(RBRGEN4_HARDWARE_ERROR_INVALID_ARGUMENT_TO_COMMAND, "invalid argument to command")           \
    X(RBRGEN4_HARDWARE_ERROR_FEATURE_NOT_AVAILABLE, "feature not available")                       \
    X(RBRGEN4_HARDWARE_ERROR_BUFFER_FULL, "buffer full")                                           \
    X(RBRGEN4_HARDWARE_ERROR_COMMAND_FAILED, "command failed")                                     \
    X(RBRGEN4_HARDWARE_ERROR_FEATURE_NOT_SUPPORTED_BY_HARDWARE,                                    \
      "feature not supported by hardware")                                                         \
    X(RBRGEN4_HARDWARE_ERROR_SYNTAX_ERROR, "syntax error")                                         \
    X(RBRGEN4_HARDWARE_ERROR_PARSE_ERROR, "parse error")                                           \
    X(RBRGEN4_HARDWARE_ERROR_UNKNOWN_QUALIFIER, "unknown qualifier")                               \
    X(RBRGEN4_HARDWARE_ERROR_INVALID_QUALIFIER, "invalid qualifier")                               \
    X(RBRGEN4_HARDWARE_ERROR_MISSING_QUALIFIER, "missing qualifier")                               \
    X(RBRGEN4_HARDWARE_ERROR_LABEL_ALREADY_IN_USE, "label is already in use")                      \
    X(RBRGEN4_HARDWARE_ERROR_NO_QUALIFIED_OBJECTS, "no qualified objects")                         \
    X(RBRGEN4_HARDWARE_ERROR_VALUE_IS_TOO_LONG, "value is too long")                               \
    X(RBRGEN4_HARDWARE_ERROR_VALUE_IS_A_KEYWORD_AND_CANNOT_BE_USED_AS_A_VALUE,                     \
      "value is a keyword and cannot be used as a value")                                          \
    X(RBRGEN4_HARDWARE_ERROR_VALUE_CANNOT_BE_SET_MULTIPLE_TIMES,                                   \
      "value cannot be set multiple times")                                                        \
    X(RBRGEN4_HARDWARE_ERROR_PARAMETER_IS_READ_ONLY, "parameter is read only")                     \
    X(RBRGEN4_HARDWARE_ERROR_ARGUMENTS_RESULT_IN_AMBIGUOUS_COMMAND,                                \
      "arguments result in ambiguous command")                                                     \
    X(RBRGEN4_HARDWARE_ERROR_NO_VALUE_HAS_BEEN_SET, "no value has been set")                       \
    X(RBRGEN4_HARDWARE_ERROR_MISPLACED_ARGUMENT, "misplaced argument")                             \
    X(RBRGEN4_HARDWARE_ERROR_NO_MORE_ENTRIES_ALLOWED_IN_LIST, "no more entries allowed in list")   \
    X(RBRGEN4_HARDWARE_ERROR_LABEL_IS_A_KEYWORD_AND_CANNOT_BE_USED_AS_A_LABEL,                     \
      "label is a keyword and cannot be used as a label")                                          \
    X(RBRGEN4_HARDWARE_ERROR_ILLEGAL_CHARACTER_IN_LABEL, "illegal character in label")             \
    X(RBRGEN4_HARDWARE_ERROR_MEMORY_ERASE_NOT_COMPLETED, "memory erase not completed")             \
    X(RBRGEN4_HARDWARE_ERROR_DOWNLOAD_TRACKING_FAILED,                                             \
      "download tracking failed, specify all parameters")                                          \
    X(RBRGEN4_HARDWARE_ERROR_STORAGE_ACCESS_MUST_BE_SET_TO_INSTRUMENT,                             \
      "storage access must be set to 'instrument' prior to being used")                            \
    X(RBRGEN4_HARDWARE_ERROR_DATASET_NOT_FOUND, "dataset not found")                               \
    X(RBRGEN4_HARDWARE_ERROR_STORAGE_ACCESS_ALREADY_AT_SELECTED_LOCATION,                          \
      "storage access already at selected location")                                               \
    X(RBRGEN4_HARDWARE_ERROR_EEPROM_MEMORY_ERROR, "eeprom memory error")                           \
    X(RBRGEN4_HARDWARE_ERROR_STORAGE_MEDIA_ERROR, "storage media error")                           \
    X(RBRGEN4_HARDWARE_ERROR_ESTIMATED_MEMORY_USAGE_EXCEEDS_CAPACITY,                              \
      "estimated memory usage exceeds capacity")                                                   \
    X(RBRGEN4_HARDWARE_ERROR_MEMORY_NOT_EMPTY_ERASE_FIRST, "memory not empty, erase first")        \
    X(RBRGEN4_HARDWARE_ERROR_END_TIME_MUST_BE_AFTER_START_TIME,                                    \
      "end time must be after start time")                                                         \
    X(RBRGEN4_HARDWARE_ERROR_END_TIME_MUST_BE_AFTER_CURRENT_TIME,                                  \
      "end time must be after current time")                                                       \
    X(RBRGEN4_HARDWARE_ERROR_FAILED_TO_ENABLE_FOR_LOGGING, "failed to enable for logging")         \
    X(RBRGEN4_HARDWARE_ERROR_CANNOT_PAUSE_WHILE_DISABLED, "cannot pause while disabled")           \
    X(RBRGEN4_HARDWARE_ERROR_CANNOT_RESUME_WHILE_DISABLED, "cannot resume while disabled")         \
    X(RBRGEN4_HARDWARE_ERROR_INSTRUMENT_WAS_ALREADY_ENABLED, "instrument was already enabled")     \
    X(RBRGEN4_HARDWARE_ERROR_NO_SAMPLING_CHANNELS_ACTIVE, "no sampling channels active")           \
    X(RBRGEN4_HARDWARE_ERROR_PERIOD_NOT_VALID_FOR_SELECTED_MODE,                                   \
      "period not valid for selected mode")                                                        \
    X(RBRGEN4_HARDWARE_ERROR_BURST_PARAMETERS_INCONSISTENT, "burst parameters inconsistent")       \
    X(RBRGEN4_HARDWARE_ERROR_PERIOD_TOO_SHORT_FOR_SERIAL_STREAMING,                                \
      "period too short for serial streaming")                                                     \
    X(RBRGEN4_HARDWARE_ERROR_THRESHOLDING_INTERVAL_NOT_VALID, "thresholding interval not valid")   \
    X(RBRGEN4_HARDWARE_ERROR_MORE_THAN_ONE_GATING_CONDITION_IS_ENABLED,                            \
      "more than one gating condition is enabled")                                                 \
    X(RBRGEN4_HARDWARE_ERROR_WRONG_REGIMES_SETTING, "wrong regimes setting")                       \
    X(RBRGEN4_HARDWARE_ERROR_NO_GATING_ALLOWED_WITH_REGIMES_MODE,                                  \
      "no gating allowed with regimes mode")                                                       \
    X(RBRGEN4_HARDWARE_ERROR_CAST_DETECTION_NEEDS_A_PRESSURE_DEPTH_CHANNEL,                        \
      "cast detection needs a pressure/depth channel")                                             \
    X(RBRGEN4_HARDWARE_ERROR_CALIBRATION_COEFFICIENTS_ARE_MISSING,                                 \
      "calibration coefficients are missing")                                                      \
    X(RBRGEN4_HARDWARE_ERROR_REQUIRED_CHANNEL_IS_TURNED_OFF, "required channel is turned off")     \
    X(RBRGEN4_HARDWARE_ERROR_DDSAMPLING_MODE_NEEDS_PRESSURE_CHANNEL,                               \
      "ddsampling mode needs pressure channel")                                                    \
    X(RBRGEN4_HARDWARE_ERROR_WRONG_DDSAMPLING_SETTINGS, "wrong ddsampling settings")               \
    X(RBRGEN4_HARDWARE_ERROR_UNABLE_TO_ESTIMATE_MEMORY_USAGE, "unable to estimate memory usage")   \
    X(RBRGEN4_HARDWARE_ERROR_EMPTY_SCHEDULE_LIST_IN_CONFIGURATION,                                 \
      "empty schedule list in configuration")                                                      \
    X(RBRGEN4_HARDWARE_ERROR_DATASET_LIMIT_REACHED,                                                \
      "dataset limit reached, delete dataset(s) to make space")                                    \
    X(RBRGEN4_HARDWARE_ERROR_NO_START_TIME_SPECIFIED_FOR_GATING_BY_TIME,                           \
      "no start time specified for gating by time")                                                \
    X(RBRGEN4_HARDWARE_ERROR_STARTTIME_ACCESSIBLE_ONLY_IF_GATING_BY_TIME,                          \
      "starttime accessible only if gating by time")                                               \
    X(RBRGEN4_HARDWARE_ERROR_INSTRUMENT_STATE_IS_ALREADY_DISABLED,                                 \
      "instrument state is already disabled")                                                      \
    X(RBRGEN4_HARDWARE_ERROR_ALREADY_ENABLED_WITH_DIFFERENT_SETTINGS,                              \
      "instrument was already enabled with different settings")                                    \
    X(RBRGEN4_HARDWARE_ERROR_INVALID_ARGUMENT_DATA_STORAGE_IS_NOT_AVAILABLE,                       \
      "invalid argument, data storage is not available")                                           \
    X(RBRGEN4_HARDWARE_ERROR_CHANNELS_ON_SENSOR_SPLIT_ACROSS_SCHEDULES,                            \
      "channels on sensor split across schedules")                                                 \
    X(RBRGEN4_HARDWARE_ERROR_NO_SAMPLING_GROUPS_ACTIVE_IN_SCHEDULE,                                \
      "no sampling groups active in schedule")                                                     \
    X(RBRGEN4_HARDWARE_ERROR_INCOMPATIBLE_PERIODS_FOR_SCHEDULES_WITH_COMMON_CHANNELS,              \
      "incompatible periods for schedules with common channels")                                   \
    X(RBRGEN4_HARDWARE_ERROR_CONFIG_HAS_TOO_MANY_CHANNELS_SENSORS_FOR_GIVEN_SAMPLING_RATE,         \
      "config has too many channels/sensors for given sampling rate(s)")                           \
    X(RBRGEN4_HARDWARE_ERROR_CONFIG_STREAMING_TOO_MUCH_DATA_FOR_CURRENT_BAUD_RATE,                 \
      "config streaming too much data for current baud rate")                                      \
    X(RBRGEN4_HARDWARE_ERROR_CHANNEL_IS_MISCONFIGURED, "channel is misconfigured")                 \
    X(RBRGEN4_HARDWARE_ERROR_PERIOD_TOO_SHORT_FOR_CHANNEL, "period too short for channel")         \
    X(RBRGEN4_HARDWARE_ERROR_REQUIRED_NUMBER_OF_SCHEDULES_EXCEEDS_LIMIT,                           \
      "required number of schedules exceeds limit")                                                \
    X(RBRGEN4_HARDWARE_ERROR_CANNOT_PAUSE_A_GATED_DEPLOYMENT, "cannot pause a gated deployment")   \
    X(RBRGEN4_HARDWARE_ERROR_CANNOT_RESUME_A_GATED_DEPLOYMENT, "cannot resume a gated deployment") \
    X(RBRGEN4_HARDWARE_ERROR_TOO_MANY_CHANNEL_READINGS_IN_SCHEDULE,                                \
      "too many channel readings in schedule")                                                     \
    X(RBRGEN4_HARDWARE_ERROR_SCHEDULE_HAS_NO_SUBSCHEDULES, "schedule has no sub-schedules")        \
    X(RBRGEN4_HARDWARE_ERROR_SUBSCHEDULE_NEVER_EXITS_AND_IS_NOT_LAST_IN_ITS_SCHEDULE,              \
      "sub-schedule never exits and is not last in its schedule")                                  \
    X(RBRGEN4_HARDWARE_ERROR_KEY_OF_SUBSCHEDULE_IS_NOT_SET, "key of sub-schedule is not set")      \
    X(RBRGEN4_HARDWARE_ERROR_REPEATCOUNT_OF_SCHEDULE_IS_NOT_SET,                                   \
      "repeatcount of schedule is not set")                                                        \
    X(RBRGEN4_HARDWARE_ERROR_KEY_OF_NOTIFIER_IS_NOT_SET, "key of notifier is not set")             \
    X(RBRGEN4_HARDWARE_ERROR_VALUE_OF_MESSAGE_IS_NOT_SET, "value of message is not set")           \
    X(RBRGEN4_HARDWARE_ERROR_REFERENCE_IS_NOT_RELEASED_BY_A_SCHEDULE_OF_THE_CONFIGURATION,         \
      "reference is not released by a schedule of the configuration")                              \
    X(RBRGEN4_HARDWARE_ERROR_WINDOW_SETTINGS_OF_SUBSCHEDULE_ARE_INCONSISTENT,                      \
      "window settings of sub-schedule are inconsistent")                                          \
    X(RBRGEN4_HARDWARE_ERROR_CHANNEL_OF_AN_AGGREGATING_SCHEDULE_IS_NOT_AN_AGGREGATE_CHANNEL,       \
      "channel of an aggregating schedule is not an aggregate channel")                            \
    X(RBRGEN4_HARDWARE_ERROR_RAW_MODE_IS_NOT_AVAILABLE_WITH_A_NOTIFIER_OR_A_WINDOW_REFERENCE,      \
      "raw mode is not available with a notifier or a window reference")                           \
    X(RBRGEN4_HARDWARE_ERROR_MESSAGE_LISTED_BY_A_CHANNEL_IS_NOT_VALUED,                            \
      "message listed by a channel is not valued")                                                 \
    X(RBRGEN4_HARDWARE_ERROR_CANNOT_POST_A_MESSAGE_WHILE_DISABLED,                                 \
      "cannot post a message while disabled")                                                      \
    X(RBRGEN4_HARDWARE_ERROR_RAW_MODE_IS_NOT_AVAILABLE_WITH_CAST_DETECTION_OR_THE_WET_SWITCH,      \
      "raw mode is not available with cast detection or the wet switch")                           \
    X(RBRGEN4_HARDWARE_ERROR_SUBSCHEDULE_TAKES_NO_SAMPLES_BUT_NEEDS_THEM,                          \
      "sub-schedule takes no samples but needs them")                                              \
    X(RBRGEN4_HARDWARE_ERROR_ITEM_IS_NOT_CONFIGURED, "item is not configured")                     \
    X(RBRGEN4_HARDWARE_ERROR_NO_CHANNELS_CONFIGURED, "no channels configured")                     \
    X(RBRGEN4_HARDWARE_ERROR_SENSOR_HAS_NO_ROOT_CHANNELS, "sensor has no root channels")           \
    X(RBRGEN4_HARDWARE_ERROR_CHANNEL_DOES_NOT_BELONG_TO_A_PERIPHERAL,                              \
      "channel does not belong to a peripheral")                                                   \
    X(RBRGEN4_HARDWARE_ERROR_NO_CALIBRATION_FOR_CHANNEL, "no calibration for channel")             \
    X(RBRGEN4_HARDWARE_ERROR_DEVICE_ERROR, "device error")                                         \
    X(RBRGEN4_HARDWARE_ERROR_NO_DEVICES_CONFIGURED, "no devices configured")                       \
    X(RBRGEN4_HARDWARE_ERROR_DEVICE_SCHEDULE_INCONSISTENT, "device schedule inconsistent")         \
    X(RBRGEN4_HARDWARE_ERROR_DEVICE_IS_NOT_ENABLED, "device is not enabled")                       \
    X(RBRGEN4_HARDWARE_ERROR_MULTIPLE_OPERATIONS_NOT_SUPPORTED,                                    \
      "multiple operations not supported")                                                         \
    X(RBRGEN4_HARDWARE_ERROR_DISCOVERY_INCOMPLETE, "discovery incomplete")                         \
    X(RBRGEN4_HARDWARE_ERROR_UNSUPPORTED_INSTRUMENT, "unsupported instrument")                     \
    X(RBRGEN4_HARDWARE_ERROR_UNSUPPORTED_FIRMWARE_VERSION, "unsupported firmware version")         \
    X(RBRGEN4_HARDWARE_ERROR_FAILED_TO_INITIALIZE_PERIPHERAL, "failed to initialize peripheral")   \
    X(RBRGEN4_HARDWARE_ERROR_PERIPHERAL_DOES_NOT_SUPPORT_PASSTHROUGH,                              \
      "peripheral does not support passthrough")                                                   \
    X(RBRGEN4_HARDWARE_ERROR_LEAVING_PASSTHROUGH, "leaving passthrough")

/** \brief Expand an entry of #HARDWARE_ERRORS to its code. */
#define HARDWARE_ERROR_CODE(error, name) error,
/** \brief Expand an entry of #HARDWARE_ERRORS to its name and the null ending it. */
#define HARDWARE_ERROR_NAME(error, name) name "\0"

/** \brief The code of every hardware error, in the order of #hardwareErrorNames. */
static const uint16_t hardwareErrorCodes[] = {HARDWARE_ERRORS(HARDWARE_ERROR_CODE)};

/**
 * \brief The name of every hardware error, each ended by a null, in the order
 * of #hardwareErrorCodes.
 *
 * One string rather than an array of pointers spares a pointer for every name.
 * It must stay within the 4095 characters ISO C99 requires a compiler to
 * accept in a string literal, which `-pedantic` checks.
 */
static const char hardwareErrorNames[] = HARDWARE_ERRORS(HARDWARE_ERROR_NAME);

const char *RBRGen4HardwareError_name(RBRGen4HardwareError error)
{
    const char *name = hardwareErrorNames;
    for (size_t i = 0; i < sizeof(hardwareErrorCodes) / sizeof(hardwareErrorCodes[0]); ++i) {
        if (hardwareErrorCodes[i] == error) {
            return name;
        }
        name += strlen(name) + 1;
    }

    return "unknown hardware error";
}
