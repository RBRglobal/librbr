/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file realtime.c
 *
 * \brief Tests for instrument realtime data commands.
 */

/* Required for INFINITY, NAN, isnan. */
#include <math.h>
/* Required for memcpy, memset. */
#include <string.h>

#include "tests.h"
#include "RBRGen4Realtime.h"

typedef struct PollTest {
    const char *channelList;
    const char *groupList;
    bool requireLabel;
    const char *expectedCommand;
    const char *response;
    RBRGen4OutputFormat outputFormat;
    RBRGen4Error expectedError;
    RBRGen4Sample expected;
    /** \brief The streamed sample expected to reach the sample callback;
     * asserted only when its channelCount is non-zero. */
    RBRGen4Sample expectedStreamed;
} PollTest;

#define OUTPUTFORMAT_DEFAULT {.sn = false, .scheduleLabel = false, .dateTime = true, .crc = false}

/**
 * \brief Fill a list's \a entries, \a size of \a entrySize bytes, with the
 * pipe-separated values of \a values, and set \a len to their number.
 *
 * Lets a PollTest spell its list the way the command does.
 */
static void PollTest_list(const char *values, char *entries, size_t entrySize, int32_t size,
                          int32_t *len)
{
    *len = 0;
    while (*values != '\0' && *len < size) {
        const char *separator = strchr(values, '|');
        size_t length = separator != NULL ? (size_t) (separator - values) : strlen(values);
        snprintf(entries + (size_t) *len * entrySize, entrySize, "%.*s", (int) length, values);
        ++*len;
        values += separator != NULL ? length + 1 : length;
    }
}

/** \brief Fill \a list with the pipe-separated labels of \a labels. */
static void PollTest_labelList(const char *labels, RBRGen4LabelList *list)
{
    PollTest_list(labels, (char *) list->labels, sizeof(*list->labels), list->size, &list->len);
}

/** \brief Fill \a list with the pipe-separated channels of \a channels. */
static void PollTest_channelList(const char *channels, RBRGen4ChannelReferenceList *list)
{
    PollTest_list(
        channels, (char *) list->references, sizeof(*list->references), list->size, &list->len);
}

TEST_LOGGER4(poll)
{
    PollTest tests[] = {
        /* A bare poll samples every channel. */
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response =
                "2024-03-10 07:01:06.000 Error-01 Error-09 Error-09 Error-09" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 1710054066000LL,
                    .channelCount = 4,
                    .readings =
                        (double[]) {
                            RBRGen4Reading_setError(1),
                            RBRGen4Reading_setError(9),
                            RBRGen4Reading_setError(9),
                            RBRGen4Reading_setError(9),
                        },
                },
            .expectedStreamed = {0},
        },
        {
            .channelList = "temperature_00",
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll channellist=temperature_00" COMMAND_TERMINATOR,
            .response = "2024-03-10 07:01:07.000 Error-01" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 1710054067000LL,
                    .channelCount = 1,
                    .readings = (double[]) {RBRGen4Reading_setError(1)},
                },
            .expectedStreamed = {0},
        },
        /* A sample's timestamp may be a bare count of milliseconds. */
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "12345 12.5364470e+000 9.91695000e+000" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 12345LL,
                    .channelCount = 2,
                    .readings = (double[]) {12.5364470, 9.91695000},
                },
            .expectedStreamed = {0},
        },
        /* The count is decimal, whatever it starts with. */
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "0100 12.5364470e+000 9.91695000e+000" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 100LL,
                    .channelCount = 2,
                    .readings = (double[]) {12.5364470, 9.91695000},
                },
            .expectedStreamed = {0},
        },
        /* A reading is never taken for a millisecond timestamp, so a line
         * missing its timestamp is refused as a sample. The library then
         * keeps waiting for one; here the read buffer runs dry first. */
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "12.5364470e+000 9.91695000e+000" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_CALLBACK_ERROR,
            .expected = {0},
            .expectedStreamed = {0},
        },
        /* A repeated channel is reported at every requested position. */
        {
            .channelList = "pressure_00|temperature_00|pressure_00",
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand =
                "poll channellist=pressure_00|temperature_00|pressure_00" COMMAND_TERMINATOR,
            .response = "2024-03-10 07:01:09.000 Error-09 Error-01 Error-09" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 1710054069000LL,
                    .channelCount = 3,
                    .readings =
                        (double[]) {
                            RBRGen4Reading_setError(9),
                            RBRGen4Reading_setError(1),
                            RBRGen4Reading_setError(9),
                        },
                },
            .expectedStreamed = {0},
        },
        {
            .channelList = NULL,
            .groupList = "g",
            .requireLabel = false,
            .expectedCommand = "poll grouplist=g" COMMAND_TERMINATOR,
            .response = "2024-03-10 07:01:10.000 Error-09" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 1710054070000LL,
                    .channelCount = 1,
                    .readings = (double[]) {RBRGen4Reading_setError(9)},
                },
            .expectedStreamed = {0},
        },
        /* Successful readings parse as their values. */
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response =
                "2024-10-21 11:50:49.000 18.1745130 12.7052970 2.69308210" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 1729511449000LL,
                    .channelCount = 3,
                    .readings = (double[]) {18.1745130, 12.7052970, 2.69308210},
                },
            .expectedStreamed = {0},
        },
        /* While the instrument is powered from USB alone, a float channel on a
         * high-power port polls as Error-28 (port not powered), and the other
         * channels are sampled as usual. */
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response =
                "2024-10-21 11:50:49.000 18.1745130 Error-28 2.69308210" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 1729511449000LL,
                    .channelCount = 3,
                    .readings =
                        (double[]) {
                            18.1745130,
                            RBRGen4Reading_setError(RBRGEN4_READING_ERROR_POWER_PORT_NOT_POWERED),
                            2.69308210,
                        },
                },
            .expectedStreamed = {0},
        },
        /*
         * The library reads every value as a number. A bytes128 channel's
         * value (hexadecimal digits, or `%` when empty) which is not one
         * refuses the whole line as a sample, rather than reading as its
         * leading digits: `0A4F` would otherwise read as 0. The library then
         * keeps waiting; here the read buffer runs dry first, and on a link
         * the poll times out. A known limit: a value made only of decimal
         * digits, or of digits around one `E` (`1234`, `1E05`), cannot be
         * told from a number without the channel's datatype, and reads as
         * that number.
         */
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "2024-10-21 11:50:49.000 18.1745130 0A4F -17" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_CALLBACK_ERROR,
            .expected = {0},
            .expectedStreamed = {0},
        },
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "2024-10-21 11:50:49.000 18.1745130 4F00 -17" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_CALLBACK_ERROR,
            .expected = {0},
            .expectedStreamed = {0},
        },
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "2024-10-21 11:50:49.000 18.1745130 1E5F -17" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_CALLBACK_ERROR,
            .expected = {0},
            .expectedStreamed = {0},
        },
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "2024-10-21 11:50:49.000 18.1745130 % -17" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_CALLBACK_ERROR,
            .expected = {0},
            .expectedStreamed = {0},
        },
        /* Polled samples carry the “polling” schedule label when enabled. */
        {
            .channelList = "temperature_00",
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll channellist=temperature_00" COMMAND_TERMINATOR,
            .response = "polling 2024-03-10 07:01:31.000 Error-01" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = false,
                    .scheduleLabel = true,
                    .dateTime = true,
                    .crc = false,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 1710054091000LL,
                    .scheduleLabel = "polling",
                    .channelCount = 1,
                    .readings = (double[]) {RBRGen4Reading_setError(1)},
                },
            .expectedStreamed = {0},
        },
        {
            .channelList = "temperature_00",
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll channellist=temperature_00" COMMAND_TERMINATOR,
            .response = "RBR 999999 2024-03-10 07:01:33.000 Error-01" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = true,
                    .scheduleLabel = false,
                    .dateTime = true,
                    .crc = false,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 1710054093000LL,
                    .channelCount = 1,
                    .readings = (double[]) {RBRGen4Reading_setError(1)},
                },
            .expectedStreamed = {0},
        },
        {
            .channelList = "temperature_00",
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll channellist=temperature_00" COMMAND_TERMINATOR,
            .response = "2024-03-10 07:01:35.000 Error-01 0x3C7A" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = false,
                    .scheduleLabel = false,
                    .dateTime = true,
                    .crc = true,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 1710054095000LL,
                    .channelCount = 1,
                    .readings = (double[]) {RBRGen4Reading_setError(1)},
                },
            .expectedStreamed = {0},
        },
        /* A single reading with no other fields is a one-token sample. */
        {
            .channelList = "pressure_00",
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll channellist=pressure_00" COMMAND_TERMINATOR,
            .response = "9.85289000e+000" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = false,
                    .scheduleLabel = false,
                    .dateTime = false,
                    .crc = false,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 0,
                    .channelCount = 1,
                    .readings = (double[]) {9.85289000},
                },
            .expectedStreamed = {0},
        },
        {
            .channelList = "pressure_00",
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll channellist=pressure_00" COMMAND_TERMINATOR,
            .response = "9.80449000e+000 0xF80B" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = false,
                    .scheduleLabel = false,
                    .dateTime = false,
                    .crc = true,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 0,
                    .channelCount = 1,
                    .readings = (double[]) {9.80449000},
                },
            .expectedStreamed = {0},
        },
        /* The first reading is not dropped when the timestamp,
         * schedule label, and serial number are all omitted. */
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "12.5363015e+000 9.82848000e+000 -304.020648e-003"
                        " -302.152465e-003" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = false,
                    .scheduleLabel = false,
                    .dateTime = false,
                    .crc = false,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 0,
                    .channelCount = 4,
                    .readings = (double[]) {12.5363015, 9.82848000, -0.304020648, -0.302152465},
                },
            .expectedStreamed = {0},
        },
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "12.5361167e+000 9.82034000e+000 -312.160648e-003"
                        " -310.242445e-003 0x1E75" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = false,
                    .scheduleLabel = false,
                    .dateTime = false,
                    .crc = true,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 0,
                    .channelCount = 4,
                    .readings = (double[]) {12.5361167, 9.82034000, -0.312160648, -0.310242445},
                },
            .expectedStreamed = {0},
        },
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "polling 12.5356691e+000 9.81261000e+000 -319.890648e-003"
                        " -317.924945e-003" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = false,
                    .scheduleLabel = true,
                    .dateTime = false,
                    .crc = false,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 0,
                    .scheduleLabel = "polling",
                    .channelCount = 4,
                    .readings = (double[]) {12.5356691, 9.81261000, -0.319890648, -0.317924945},
                },
            .expectedStreamed = {0},
        },
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "polling 12.5356399e+000 9.79543000e+000 -337.070648e-003"
                        " -334.999375e-003 0x271D" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = false,
                    .scheduleLabel = true,
                    .dateTime = false,
                    .crc = true,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 0,
                    .scheduleLabel = "polling",
                    .channelCount = 4,
                    .readings = (double[]) {12.5356399, 9.79543000, -0.337070648, -0.334999375},
                },
            .expectedStreamed = {0},
        },
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "RBR 999999 12.5360777e+000 9.80820000e+000 -324.300648e-003"
                        " -322.307846e-003" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = true,
                    .scheduleLabel = false,
                    .dateTime = false,
                    .crc = false,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 0,
                    .channelCount = 4,
                    .readings = (double[]) {12.5360777, 9.80820000, -0.324300648, -0.322307846},
                },
            .expectedStreamed = {0},
        },
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "RBR 999999 12.5362042e+000 9.81825000e+000 -314.250648e-003"
                        " -312.319602e-003 0x3BE3" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = true,
                    .scheduleLabel = false,
                    .dateTime = false,
                    .crc = true,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 0,
                    .channelCount = 4,
                    .readings = (double[]) {12.5362042, 9.81825000, -0.314250648, -0.312319602},
                },
            .expectedStreamed = {0},
        },
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "RBR 999999 polling 12.5369048e+000 9.81109000e+000"
                        " -321.410648e-003 -319.435605e-003" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = true,
                    .scheduleLabel = true,
                    .dateTime = false,
                    .crc = false,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 0,
                    .scheduleLabel = "polling",
                    .channelCount = 4,
                    .readings = (double[]) {12.5369048, 9.81109000, -0.321410648, -0.319435605},
                },
            .expectedStreamed = {0},
        },
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "RBR 999999 polling 12.5369632e+000 9.80959000e+000"
                        " -322.910648e-003 -320.926387e-003 0xF4F3" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = true,
                    .scheduleLabel = true,
                    .dateTime = false,
                    .crc = true,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 0,
                    .scheduleLabel = "polling",
                    .channelCount = 4,
                    .readings = (double[]) {12.5369632, 9.80959000, -0.322910648, -0.320926387},
                },
            .expectedStreamed = {0},
        },
        /* A float64-encoded sample with every optional prefix still
         * retains its first reading. */
        {
            .channelList = NULL,
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll" COMMAND_TERMINATOR,
            .response = "RBR 999999 polling 2024-03-13 12:37:36.000"
                        " 12.5369242316864e+000 9.80062000000000e+000"
                        " -331.880648498535e-003 -329.841267502290e-003 0xE4EE" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = true,
                    .scheduleLabel = true,
                    .dateTime = true,
                    .crc = true,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .timestamp = 1710333456000LL,
                    .scheduleLabel = "polling",
                    .channelCount = 4,
                    .readings =
                        (double[]) {
                            12.5369242316864,
                            9.80062000000000,
                            -0.331880648498535,
                            -0.329841267502290,
                        },
                },
            .expectedStreamed = {0},
        },
        /* requireLabel is checked before anything is sent. */
        {
            .channelList = "pressure_00",
            .groupList = NULL,
            .requireLabel = true,
            .expectedCommand = "",
            .response = "",
            .outputFormat =
                {
                    .sn = false,
                    .scheduleLabel = false,
                    .dateTime = false,
                    .crc = false,
                },
            .expectedError = RBRGEN4_UNSUPPORTED,
            .expected = {0},
            .expectedStreamed = {0},
        },
        /* With requireLabel set, streamed samples read while waiting for
         * the polled one are forwarded to the sample callback and skipped. */
        {
            .channelList = "pressure_00",
            .groupList = NULL,
            .requireLabel = true,
            .expectedCommand = "poll channellist=pressure_00" COMMAND_TERMINATOR,
            .response = "RBR 999999 sch_asc_pts 9.84050000e+000 12.5362918e+000" RESPONSE_TERMINATOR
                        "RBR 999999 polling 9.83602000e+000" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = true,
                    .scheduleLabel = true,
                    .dateTime = false,
                    .crc = false,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .scheduleLabel = "polling",
                    .channelCount = 1,
                    .readings = (double[]) {9.83602000},
                },
            .expectedStreamed =
                {
                    .scheduleLabel = "sch_asc_pts",
                    .channelCount = 2,
                    .readings = (double[]) {9.84050000, 12.5362918},
                },
        },
        /* Without requireLabel, the first sample read wins, even if it's a
         * streamed sample. */
        {
            .channelList = "pressure_00",
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll channellist=pressure_00" COMMAND_TERMINATOR,
            .response = "RBR 999999 sch_asc_pts 9.84050000e+000 12.5362918e+000" RESPONSE_TERMINATOR
                        "RBR 999999 polling 9.83602000e+000" RESPONSE_TERMINATOR,
            .outputFormat =
                {
                    .sn = true,
                    .scheduleLabel = true,
                    .dateTime = false,
                    .crc = false,
                },
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .scheduleLabel = "sch_asc_pts",
                    .channelCount = 2,
                    .readings = (double[]) {9.84050000, 12.5362918},
                },
            .expectedStreamed = {0},
        },
        /* An unknown channel or group label is a hardware error. */
        {
            .channelList = "nosuchchannel_00",
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "poll channellist=nosuchchannel_00" COMMAND_TERMINATOR,
            .response = "ERR-117 'nosuchchannel_00' is not a known qualifier" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expected = {0},
            .expectedStreamed = {0},
        },
        {
            .channelList = NULL,
            .groupList = "nosuchgroup",
            .requireLabel = false,
            .expectedCommand = "poll grouplist=nosuchgroup" COMMAND_TERMINATOR,
            .response = "ERR-117 'nosuchgroup' is not a known qualifier" RESPONSE_TERMINATOR,
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expected = {0},
            .expectedStreamed = {0},
        },
        /* An empty list is refused before the command: `poll` has no
         * equivalent of the `none` an empty list is otherwise sent as. */
        {
            .channelList = "",
            .groupList = NULL,
            .requireLabel = false,
            .expectedCommand = "",
            .response = "",
            .outputFormat = OUTPUTFORMAT_DEFAULT,
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
            .expected = {0},
            .expectedStreamed = {0},
        },
        {0},
    };

    RBRGen4Error err;
    RBRGEN4_SAMPLE_DECL(actual, TESTS_CHANNEL_MAX);

    for (int i = 0; tests[i].expectedCommand != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        conn->outputFormat = tests[i].outputFormat;
        RBRGEN4_LABEL_LIST_DECL(list, TESTS_CHANNEL_MAX);
        RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, TESTS_CHANNEL_MAX);
        if (tests[i].channelList != NULL) {
            PollTest_channelList(tests[i].channelList, &channelList);
            err = RBRGen4_pollChannels(conn, tests[i].requireLabel, &channelList, &actual);
        } else if (tests[i].groupList != NULL) {
            PollTest_labelList(tests[i].groupList, &list);
            err = RBRGen4_pollGroups(conn, tests[i].requireLabel, &list, &actual);
        } else {
            err = RBRGen4_poll(conn, tests[i].requireLabel, &actual);
        }
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].expectedCommand, buffers->writeBuffer);

        if (tests[i].expectedError != RBRGEN4_SUCCESS) {
            continue;
        }

        TEST_ASSERT_EQ(tests[i].expected.timestamp, actual.timestamp, "%" PRIi64);
        TEST_ASSERT_EQ(tests[i].expected.channelCount, actual.channelCount, "%" PRIi32);
        TEST_ASSERT_STR_EQ(tests[i].expected.scheduleLabel, actual.scheduleLabel);
        for (int32_t channel = 0; channel < actual.channelCount; ++channel) {
            TEST_ASSERT_ENUM_EQ(RBRGen4Reading_isError(tests[i].expected.readings[channel]),
                                RBRGen4Reading_isError(actual.readings[channel]),
                                bool);

            if (RBRGen4Reading_isError(actual.readings[channel])) {
                TEST_ASSERT_EQ(RBRGen4Reading_getError(tests[i].expected.readings[channel]),
                               RBRGen4Reading_getError(actual.readings[channel]),
                               "%" PRIi8);
            } else {
                TEST_ASSERT_EQ(
                    tests[i].expected.readings[channel], actual.readings[channel], "%lf");
            }
        }

        if (tests[i].expectedStreamed.channelCount != 0) {
            TEST_ASSERT_EQ(tests[i].expectedStreamed.channelCount,
                           buffers->streamSample.channelCount,
                           "%" PRIi32);
            TEST_ASSERT_STR_EQ(tests[i].expectedStreamed.scheduleLabel,
                               buffers->streamSample.scheduleLabel);
            for (int32_t channel = 0; channel < tests[i].expectedStreamed.channelCount; ++channel) {
                TEST_ASSERT_EQ(tests[i].expectedStreamed.readings[channel],
                               buffers->streamSample.readings[channel],
                               "%lf");
            }
        }
    }

    /* A channel list too long to send is refused before the command. */
    RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(longList, TESTS_CHANNEL_MAX);
    for (longList.len = 0; longList.len < longList.size; longList.len++) {
        memset(longList.references[longList.len], 'a', RBRGEN4_LABEL_NAME_MAX);
        longList.references[longList.len][RBRGEN4_LABEL_NAME_MAX] = '\0';
    }
    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_pollChannels(conn, false, &longList, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_COMMAND_TOO_LONG, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/* A poll sends no window parameters (`period`, `window`, `windowsize`), an
 * aggregate channel included. A refusal is a hardware error carrying the
 * instrument's code. */
TEST_LOGGER4(pollAggregateChannel)
{
    RBRGEN4_SAMPLE_DECL(actual, TESTS_CHANNEL_MAX);
    RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, 1);
    PollTest_channelList("mean_f32(pressure_00)", &channelList);

    conn->outputFormat = (RBRGen4OutputFormat) OUTPUTFORMAT_DEFAULT;
    TestIOBuffers_init(buffers, "ERR-104 feature not yet implemented" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_pollChannels(conn, false, &channelList, &actual);
    TEST_ASSERT_STR_EQ("poll channellist=mean_f32(pressure_00)" COMMAND_TERMINATOR,
                       buffers->writeBuffer);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR_FEATURE_NOT_YET_IMPLEMENTED,
                        RBRGen4_getLastHardwareError(conn),
                        RBRGen4HardwareError);

    return true;
}

/** \brief A fake clock, advanced by pollTimeoutTime() on every call. */
static RBRGen4DateTime pollTimeoutClock;

/** \brief A time callback that advances #pollTimeoutClock by less than a
 * third of RBRGen4.pollTimeout on every call, so a poll's
 * overall timeout can be exercised without waiting in real time. */
static RBRGen4Error pollTimeoutTime(const RBRGen4 *conn, RBRGen4DateTime *time)
{
    (void) conn;
    *time = pollTimeoutClock;
    pollTimeoutClock += 3000;
    return RBRGEN4_SUCCESS;
}

/* The caller sizes the command buffer, so a poll command which does not fit
 * is refused before anything reaches the instrument. */
TEST_LOGGER4(pollCommandBufferTooSmall)
{
    RBRGen4Error err;
    RBRGEN4_SAMPLE_DECL(sample, TESTS_CHANNEL_MAX);
    const RBRGen4Environment before = conn->environment;
    uint8_t commandBuffer[5];

    err = RBRGen4_setCommandBuffer(conn, commandBuffer, sizeof(commandBuffer));
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_poll(conn, false, &sample);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_COMMAND_TOO_LONG, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    err = RBRGen4_setCommandBuffer(conn, before.command, before.commandCapacity);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    return true;
}

TEST_LOGGER4(pollTimeout)
{
    RBRGen4Error err;
    RBRGEN4_SAMPLE_DECL(actual, TESTS_CHANNEL_MAX);
    RBRGen4TimeCallback savedTime = conn->environment.time;
    RBRGen4DateTime savedPollTimeout = conn->pollTimeout;

    pollTimeoutClock = 0;
    conn->environment.time = pollTimeoutTime;
    conn->pollTimeout = 10000;

    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = true, .dateTime = false, .crc = false};
    /* Six streamed samples, and no polled sample at all: if the overall
     * poll timeout didn't bound the wait, the read buffer would exhaust
     * before the poll gave up. */
    TestIOBuffers_init(buffers,
                       "sch_asc_pts 9.84050000e+000 12.5362918e+000" RESPONSE_TERMINATOR
                       "sch_asc_pts 9.84050000e+000 12.5362918e+000" RESPONSE_TERMINATOR
                       "sch_asc_pts 9.84050000e+000 12.5362918e+000" RESPONSE_TERMINATOR
                       "sch_asc_pts 9.84050000e+000 12.5362918e+000" RESPONSE_TERMINATOR
                       "sch_asc_pts 9.84050000e+000 12.5362918e+000" RESPONSE_TERMINATOR
                       "sch_asc_pts 9.84050000e+000 12.5362918e+000" RESPONSE_TERMINATOR,
                       0);

    RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, 1);
    PollTest_channelList("pressure_00", &channelList);
    err = RBRGen4_pollChannels(conn, true, &channelList, &actual);

    conn->environment.time = savedTime;
    conn->pollTimeout = savedPollTimeout;

    TEST_ASSERT_ENUM_EQ(RBRGEN4_TIMEOUT, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("poll channellist=pressure_00" COMMAND_TERMINATOR, buffers->writeBuffer);
    /* At least one streamed sample must have been forwarded before the
     * timeout fired. */
    TEST_ASSERT_EQ(2, buffers->streamSample.channelCount, "%" PRIi32);

    return true;
}

/* A line with a bytes128 value between two numeric ones is refused as a
 * sample rather than read with a silent 0 in its place, so the poll waits
 * for its sample and times out. */
TEST_LOGGER4(pollTimesOutOnByteValue)
{
    RBRGEN4_SAMPLE_DECL(actual, TESTS_CHANNEL_MAX);
    RBRGen4TimeCallback savedTime = conn->environment.time;
    RBRGen4DateTime savedPollTimeout = conn->pollTimeout;

    pollTimeoutClock = 0;
    conn->environment.time = pollTimeoutTime;
    conn->pollTimeout = 10000;
    conn->outputFormat = (RBRGen4OutputFormat) OUTPUTFORMAT_DEFAULT;
    TestIOBuffers_init(
        buffers, "2024-10-21 11:50:49.000 18.1745130 0A4F -17" RESPONSE_TERMINATOR, 0);
    buffers->idleReads = 100;

    RBRGen4Error err = RBRGen4_poll(conn, false, &actual);

    conn->environment.time = savedTime;
    conn->pollTimeout = savedPollTimeout;

    TEST_ASSERT_ENUM_EQ(RBRGEN4_TIMEOUT, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("poll" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(buffers->readBufferSize, buffers->readBufferPos, "%" PRIi32);

    return true;
}

/** \brief A fake clock, advanced by pollSlowResponseTime() on every call. */
static RBRGen4DateTime pollSlowResponseClock;

/** \brief A time callback that advances #pollSlowResponseClock by more than
 * a small commandTimeout on every call, so that a wait spanning several
 * such ticks can be exercised without waiting in real time. */
static RBRGen4Error pollSlowResponseTime(const RBRGen4 *conn, RBRGen4DateTime *time)
{
    (void) conn;
    *time = pollSlowResponseClock;
    pollSlowResponseClock += 500;
    return RBRGEN4_SUCCESS;
}

TEST_LOGGER4(pollSlowResponse)
{
    RBRGen4Error err;
    RBRGEN4_SAMPLE_DECL(actual, TESTS_CHANNEL_MAX);
    RBRGen4TimeCallback savedTime = conn->environment.time;
    RBRGen4DateTime savedCommandTimeout = conn->commandTimeout;
    RBRGen4DateTime savedPollTimeout = conn->pollTimeout;

    pollSlowResponseClock = 0;
    conn->environment.time = pollSlowResponseTime;
    /* commandTimeout is small enough that it would trip on its own between
     * clock ticks; only pollTimeout is large enough to bound the wait. */
    conn->commandTimeout = 100;
    conn->pollTimeout = 10000;

    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = true, .dateTime = false, .crc = false};
    /* A single polled sample, arriving only after silence long enough to
     * exceed commandTimeout. */
    TestIOBuffers_init(buffers, "polling 12.5364470e+000 9.91695000e+000" RESPONSE_TERMINATOR, 0);

    err = RBRGen4_poll(conn, true, &actual);

    conn->environment.time = savedTime;
    conn->commandTimeout = savedCommandTimeout;
    conn->pollTimeout = savedPollTimeout;

    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, actual.channelCount, "%" PRIi32);

    return true;
}

typedef struct ReadSampleTest {
    RBRGen4OutputFormat outputFormat;
    const char *response;
    RBRGen4Sample expected;
} ReadSampleTest;

TEST_LOGGER4(readSample)
{
    ReadSampleTest tests[] = {
        /* sn, scheduleLabel, dateTime, and crc all on. */
        {
            .outputFormat =
                {
                    .sn = true,
                    .scheduleLabel = true,
                    .dateTime = true,
                    .crc = true,
                },
            .response = "RBR 999999 sch_asc_pts 2024-03-13 12:45:53.000 9.84033000e+000"
                        " 12.5358150e+000 0x25C8" RESPONSE_TERMINATOR,
            .expected =
                {
                    .timestamp = 1710333953000LL,
                    .scheduleLabel = "sch_asc_pts",
                    .channelCount = 2,
                    .readings = (double[]) {9.84033000, 12.5358150},
                },
        },
        /* sn, scheduleLabel, dateTime, and crc all off. */
        {
            .outputFormat =
                {
                    .sn = false,
                    .scheduleLabel = false,
                    .dateTime = false,
                    .crc = false,
                },
            .response = "9.85054000e+000 12.5359318e+000" RESPONSE_TERMINATOR,
            .expected =
                {
                    .timestamp = 0,
                    .scheduleLabel = "",
                    .channelCount = 2,
                    .readings = (double[]) {9.85054000, 12.5359318},
                },
        },
        /* Only scheduleLabel and crc on. */
        {
            .outputFormat =
                {
                    .sn = false,
                    .scheduleLabel = true,
                    .dateTime = false,
                    .crc = true,
                },
            .response = "sch_asc_pts 9.83676000e+000 12.5361556e+000 0xC4EC" RESPONSE_TERMINATOR,
            .expected =
                {
                    .timestamp = 0,
                    .scheduleLabel = "sch_asc_pts",
                    .channelCount = 2,
                    .readings = (double[]) {9.83676000, 12.5361556},
                },
        },
        /* Only sn on, with a float64-encoded sample. */
        {
            .outputFormat =
                {
                    .sn = true,
                    .scheduleLabel = false,
                    .dateTime = false,
                    .crc = false,
                },
            .response =
                "RBR 999999 9.84050000000000e+000 12.5362917963016e+000" RESPONSE_TERMINATOR,
            .expected =
                {
                    .timestamp = 0,
                    .scheduleLabel = "",
                    .channelCount = 2,
                    .readings = (double[]) {9.84050000000000, 12.5362917963016},
                },
        },
        /* The same as the first row, but preceded by the command prompt,
         * which must be trimmed before the sample is parsed. */
        {
            .outputFormat =
                {
                    .sn = true,
                    .scheduleLabel = true,
                    .dateTime = true,
                    .crc = true,
                },
            .response = "ready: RBR 999999 sch_asc_pts 2024-03-13 12:45:49.000"
                        " 9.83297000e+000 12.5356886e+000 0x29C1" RESPONSE_TERMINATOR,
            .expected =
                {
                    .timestamp = 1710333949000LL,
                    .scheduleLabel = "sch_asc_pts",
                    .channelCount = 2,
                    .readings = (double[]) {9.83297000, 12.5356886},
                },
        },
    };

    RBRGen4Error err;

    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        conn->outputFormat = tests[i].outputFormat;

        err = RBRGen4_readSample(conn);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

        TEST_ASSERT_EQ(tests[i].expected.timestamp, buffers->streamSample.timestamp, "%" PRIi64);
        TEST_ASSERT_STR_EQ(tests[i].expected.scheduleLabel, buffers->streamSample.scheduleLabel);
        TEST_ASSERT_EQ(
            tests[i].expected.channelCount, buffers->streamSample.channelCount, "%" PRIi32);
        for (int32_t channel = 0; channel < buffers->streamSample.channelCount; ++channel) {
            TEST_ASSERT_ENUM_EQ(RBRGen4Reading_isError(tests[i].expected.readings[channel]),
                                RBRGen4Reading_isError(buffers->streamSample.readings[channel]),
                                bool);

            if (RBRGen4Reading_isError(buffers->streamSample.readings[channel])) {
                TEST_ASSERT_EQ(RBRGen4Reading_getError(tests[i].expected.readings[channel]),
                               RBRGen4Reading_getError(buffers->streamSample.readings[channel]),
                               "%" PRIi8);
            } else {
                TEST_ASSERT_EQ(tests[i].expected.readings[channel],
                               buffers->streamSample.readings[channel],
                               "%lf");
            }
        }
    }

    return true;
}

TEST_LOGGER4(readSampleBadCrc)
{
    RBRGen4Error err;

    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = true, .dateTime = false, .crc = true};
    /* The last CRC digit is altered (...C4EC becomes ...C4ED), so the
     * checksum won't match. */
    TestIOBuffers_init(
        buffers, "sch_asc_pts 9.83676000e+000 12.5361556e+000 0xC4ED" RESPONSE_TERMINATOR, 0);

    err = RBRGen4_readSample(conn);
    /* The checksum failure makes the parser reject the line as a sample;
     * with no error/warning prefix, errorCheckResponse() then treats it as
     * an ordinary command response, so readSample() loops back for another
     * response and, finding no more data, fails with a callback error
     * rather than a checksum or timeout error. */
    TEST_ASSERT_ENUM_EQ(RBRGEN4_CALLBACK_ERROR, err, RBRGen4Error);

    return true;
}

/* With `crc=on`, every sample line ends with its CRC: a line without one is
 * cut short or not a sample, so it is dropped as one with a wrong CRC is, and
 * the sample behind it is taken. */
TEST_LOGGER4(sampleWithoutCrc)
{
    RBRGEN4_SAMPLE_DECL(actual, TESTS_CHANNEL_MAX);

    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = true, .dateTime = false, .crc = true};
    const char *response = "sch_asc_pts 9.83676000e+000 12.5361556e+000" RESPONSE_TERMINATOR
                           "sch_asc_pts 9.83676000e+000" RESPONSE_TERMINATOR
                           "sch_asc_pts 9.83676000e+000 12.5361556e+000 0xC4EC" RESPONSE_TERMINATOR;

    TestIOBuffers_init(buffers, response, 0);
    RBRGen4Error err = RBRGen4_poll(conn, false, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(buffers->readBufferSize, buffers->readBufferPos, "%" PRIi32);
    TEST_ASSERT_EQ(conn->responseBufferLength, conn->lastResponseLength, "%" PRIi32);
    TEST_ASSERT_EQ(2, actual.channelCount, "%" PRIi32);

    TestIOBuffers_init(buffers, response, 0);
    err = RBRGen4_readSample(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(conn->responseBufferLength, conn->lastResponseLength, "%" PRIi32);
    TEST_ASSERT_EQ(2, buffers->deliveredSample.channelCount, "%" PRIi32);

    return true;
}

/* Busy indicator lines, a period alone, can come before the polled sample; a
 * sample streamed meanwhile reaches the callback and the lines around it are
 * skipped. */
TEST_LOGGER4(pollStreamedSampleBetweenBusyIndicators)
{
    RBRGen4Error err;
    RBRGEN4_SAMPLE_DECL(actual, TESTS_CHANNEL_MAX);

    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = true, .dateTime = true, .crc = false};
    TestIOBuffers_init(buffers,
                       "." RESPONSE_TERMINATOR
                       "sch_fast_CTD 2024-06-10 11:24:14.125 38.6671142e+000 22.0217124e+000 "
                       "1.95962418e+003" RESPONSE_TERMINATOR "." RESPONSE_TERMINATOR
                       "." RESPONSE_TERMINATOR
                       "polling 2024-10-21 11:53:58.000 12.7035490 2.69152730" RESPONSE_TERMINATOR,
                       0);

    RBRGEN4_LABEL_LIST_DECL(groupList, 1);
    PollTest_labelList("g_depth", &groupList);
    err = RBRGen4_pollGroups(conn, true, &groupList, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("poll grouplist=g_depth" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_STR_EQ("polling", actual.scheduleLabel);
    TEST_ASSERT_EQ((RBRGen4DateTime) 1729511638000LL, actual.timestamp, "%" PRIi64);
    TEST_ASSERT_EQ(2, actual.channelCount, "%" PRIi32);
    TEST_ASSERT_EQ(12.7035490, actual.readings[0], "%lf");
    TEST_ASSERT_EQ(2.69152730, actual.readings[1], "%lf");

    TEST_ASSERT_STR_EQ("sch_fast_CTD", buffers->deliveredSample.scheduleLabel);
    TEST_ASSERT_EQ(
        (RBRGen4DateTime) 1718018654125LL, buffers->deliveredSample.timestamp, "%" PRIi64);
    TEST_ASSERT_EQ(3, buffers->deliveredSample.channelCount, "%" PRIi32);
    TEST_ASSERT_EQ(38.6671142, buffers->deliveredSample.readings[0], "%lf");
    TEST_ASSERT_EQ(22.0217124, buffers->deliveredSample.readings[1], "%lf");
    TEST_ASSERT_EQ(1959.62418, buffers->deliveredSample.readings[2], "%lf");

    return true;
}

/* Each reading error code is carried by its error reading, the codes API 3.2
 * adds included. */
TEST_LOGGER4(readSampleReadingErrors)
{
    const RBRGen4ReadingError expected[] = {
        RBRGEN4_READING_ERROR_SENSOR_OPH_REFERENCE_SIGNAL_TOO_HIGH,
        RBRGEN4_READING_ERROR_BUS_FE_MODULE_ADDRESS_NOT_FOUND,
        RBRGEN4_READING_ERROR_SAMPLE_REQUESTED_CHANNEL_NOT_READY,
        RBRGEN4_READING_ERROR_DATA_DERIVED_CHANNEL_IN_RAW_MODE,
        RBRGEN4_READING_ERROR_POWER_PORT_NOT_POWERED,
    };

    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = true, .dateTime = true, .crc = false};
    TestIOBuffers_init(buffers,
                       "sch_fast_CTD 2024-06-10 11:24:14.125 Error-24 Error-25 Error-26 Error-27 "
                       "Error-28" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_readSample(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(5, buffers->streamSample.channelCount, "%" PRIi32);
    for (int32_t channel = 0; channel < buffers->streamSample.channelCount; ++channel) {
        TEST_ASSERT_EQ(24 + channel, (int32_t) expected[channel], "%" PRIi32);
        TEST_ASSERT(RBRGen4Reading_isError(buffers->streamSample.readings[channel]));
        TEST_ASSERT_EQ(expected[channel],
                       RBRGen4Reading_getError(buffers->streamSample.readings[channel]),
                       "%d");
    }

    return true;
}

/** \brief The double with the given bits, as read from downloaded data. */
static double readingFromBits(uint64_t bits)
{
    double reading;
    memcpy(&reading, &bits, sizeof(reading));
    return reading;
}

/** \brief The bits of a double. */
static uint64_t readingBits(double reading)
{
    uint64_t bits;
    memcpy(&bits, &reading, sizeof(bits));
    return bits;
}

/* An error reading has the instrument's own encoding, a negative NaN whose
 * payload is the code, so that the
 * same functions read the errors of samples and of downloaded data, float64
 * and float32. */
TEST_LOGGER4(readingErrorEncoding)
{
    (void) conn;
    (void) buffers;

    for (int32_t code = 0; code < RBRGEN4_READING_ERROR_COUNT; ++code) {
        double reading = RBRGen4Reading_setError((RBRGen4ReadingError) code);
        TEST_ASSERT(isnan(reading));
        TEST_ASSERT(RBRGen4Reading_isError(reading));
        TEST_ASSERT_EQ(code, (int32_t) RBRGen4Reading_getError(reading), "%" PRIi32);
        TEST_ASSERT_EQ(UINT64_C(0xFFF8000000000000) + ((uint64_t) code << 29),
                       readingBits(reading),
                       "%" PRIx64);

        /* The same error in float32, converted by the compiler. */
        uint32_t stored = UINT32_C(0xFFC00000) + (uint32_t) code;
        volatile float single;
        memcpy((void *) &single, &stored, sizeof(single));
        TEST_ASSERT(RBRGen4Reading_isError((double) single));
        TEST_ASSERT_EQ(code, (int32_t) RBRGen4Reading_getError((double) single), "%" PRIi32);

        /* An error cast to float keeps its code where the conversion keeps a
         * NaN's payload, as that of any host the tests run on does. */
        single = (float) reading;
        TEST_ASSERT(RBRGen4Reading_isError((double) single));
        TEST_ASSERT_EQ(code, (int32_t) RBRGen4Reading_getError((double) single), "%" PRIi32);
    }

    /* The instrument's float64 values. */
    static const struct {
        uint64_t bits;
        int32_t code;
    } errors[] = {
        {UINT64_C(0xFFF8000000000000), 0},
        {UINT64_C(0xFFF8000020000000), 1},
        {UINT64_C(0xFFF8000160000000), 11},
        {UINT64_C(0xFFF8000200000000), 16},
        {UINT64_C(0xFFF8000380000000), 28},
        /* The quiet bit does not identify an error. */
        {UINT64_C(0xFFF0000160000000), 11},
        /* One this library does not name keeps its number, as far as the enum
         * holds it. */
        {UINT64_C(0xFFF8000800000000), 64},
        {UINT64_C(0xFFF8002160000000), RBRGEN4_UNKNOWN_READING_ERROR},
    };
    for (size_t i = 0; i < sizeof(errors) / sizeof(errors[0]); ++i) {
        double reading = readingFromBits(errors[i].bits);
        TEST_ASSERT(RBRGen4Reading_isError(reading));
        TEST_ASSERT_EQ(errors[i].code, (int32_t) RBRGen4Reading_getError(reading), "%" PRIi32);
    }

    return true;
}

/* A plain NaN, which is positive, is a reading like any other, and so is an
 * infinity or a negative number. */
TEST_LOGGER4(readingWithoutError)
{
    const double readings[] = {
        (double) NAN,
        readingFromBits(UINT64_C(0x7FF8000000000000)),
        readingFromBits(UINT64_C(0x7FF8000160000000)),
        (double) INFINITY,
        -(double) INFINITY,
        0.0,
        -0.0,
        -1.5,
    };
    for (size_t i = 0; i < sizeof(readings) / sizeof(readings[0]); ++i) {
        TEST_ASSERT(!RBRGen4Reading_isError(readings[i]));
        TEST_ASSERT_EQ(0, (int32_t) RBRGen4Reading_getError(readings[i]), "%" PRIi32);
    }

    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = true, .dateTime = false, .crc = false};
    TestIOBuffers_init(buffers, "sch_a nan -inf Error-00 Error-11" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_readSample(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(4, buffers->streamSample.channelCount, "%" PRIi32);
    TEST_ASSERT(isnan(buffers->streamReadings[0]));
    TEST_ASSERT(!RBRGen4Reading_isError(buffers->streamReadings[0]));
    TEST_ASSERT(!RBRGen4Reading_isError(buffers->streamReadings[1]));
    TEST_ASSERT(RBRGen4Reading_isError(buffers->streamReadings[2]));
    TEST_ASSERT_EQ(0, (int32_t) RBRGen4Reading_getError(buffers->streamReadings[2]), "%" PRIi32);
    TEST_ASSERT(RBRGen4Reading_isError(buffers->streamReadings[3]));
    TEST_ASSERT_EQ(11, (int32_t) RBRGen4Reading_getError(buffers->streamReadings[3]), "%" PRIi32);

    return true;
}

/* A streamed sample read after busy indicator lines is delivered. */
TEST_LOGGER4(readSampleAfterBusyIndicators)
{
    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = true, .dateTime = true, .crc = false};
    TestIOBuffers_init(buffers,
                       "." RESPONSE_TERMINATOR "." RESPONSE_TERMINATOR
                       "sch_fast_CTD 2024-06-10 11:24:14.125 38.6671142e+000 22.0217124e+000 "
                       "1.95962418e+003" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_readSample(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);
    TEST_ASSERT_STR_EQ("sch_fast_CTD", buffers->streamSample.scheduleLabel);
    TEST_ASSERT_EQ(3, buffers->streamSample.channelCount, "%" PRIi32);
    TEST_ASSERT_EQ(38.6671142, buffers->streamSample.readings[0], "%lf");

    return true;
}

/* A streamed line with a bytes128 value which is not a number is not
 * delivered as a sample: the next sample is. */
TEST_LOGGER4(readSampleSkipsByteValue)
{
    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = true, .dateTime = true, .crc = false};
    TestIOBuffers_init(buffers,
                       "sch_a 2024-10-21 11:50:49.000 18.1745130 0A4F -17" RESPONSE_TERMINATOR
                       "sch_a 2024-10-21 11:50:50.000 18.1745131 -16" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_readSample(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, buffers->deliveredSample.channelCount, "%" PRIi32);
    TEST_ASSERT_EQ(18.1745131, buffers->deliveredSample.readings[0], "%lf");
    TEST_ASSERT_EQ(-16.0, buffers->deliveredSample.readings[1], "%lf");
    TEST_ASSERT_EQ(buffers->readBufferSize, buffers->readBufferPos, "%" PRIi32);

    return true;
}

/* The command timeout bounds the whole wait for a sample: a steady stream of
 * lines which are not one, here a bytes128 channel's, does not keep the call
 * waiting one line at a time. */
TEST_LOGGER4(readSampleTimeout)
{
    /* Several response buffers' worth, so that the clock is read long before
     * the fixture runs dry. */
    const char *line = "sch_a 2024-10-21 11:50:49.000 18.1745130 0A4F" RESPONSE_TERMINATOR;
    static char stream[8 * RBRGEN4_RESPONSE_BUFFER_DEFAULT];
    size_t length = strlen(line);
    for (size_t at = 0; at + length < sizeof(stream); at += length) {
        strcpy(stream + at, line);
    }

    RBRGen4TimeCallback savedTime = conn->environment.time;
    RBRGen4DateTime savedCommandTimeout = conn->commandTimeout;

    pollTimeoutClock = 0;
    conn->environment.time = pollTimeoutTime;
    conn->commandTimeout = 10000;
    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = true, .dateTime = true, .crc = false};
    TestIOBuffers_init(buffers, stream, 0);

    RBRGen4Error err = RBRGen4_readSample(conn);

    conn->environment.time = savedTime;
    conn->commandTimeout = savedCommandTimeout;
    RBRGen4_resetResponseBuffer(conn);

    TEST_ASSERT_ENUM_EQ(RBRGEN4_TIMEOUT, err, RBRGen4Error);
    TEST_ASSERT(buffers->readBufferPos < buffers->readBufferSize);

    return true;
}

static RBRGen4Error pollEvery(RBRGen4 *conn, RBRGen4Sample *sample)
{
    return RBRGen4_poll(conn, true, sample);
}

static RBRGen4Error pollChannelList(RBRGen4 *conn, RBRGen4Sample *sample)
{
    RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, 2);
    PollTest_channelList("temperature_00|pressure_00", &channelList);
    return RBRGen4_pollChannels(conn, true, &channelList, sample);
}

static RBRGen4Error pollGroupList(RBRGen4 *conn, RBRGen4Sample *sample)
{
    const RBRGen4LabelList groupList = {
        .size = 1,
        .len = 1,
        .labels = (RBRGen4Label[]) {"g_1"},
    };
    return RBRGen4_pollGroups(conn, true, &groupList, sample);
}

/* The caller sizes the readings storage, so a sample with more readings than
 * it holds keeps the first ones, flags the rest as dropped and is reported as
 * truncated: by each poll, whether the sample is parsed into the caller's
 * storage or, when that has more room, into the sample callback's. A streamed
 * sample which is truncated on the way to one which fits is not reported. */
TEST_LOGGER4(pollReadingsTruncated)
{
    RBRGen4Error (*const polls[])(RBRGen4 *, RBRGen4Sample *) = {
        pollEvery,
        pollChannelList,
        pollGroupList,
    };
    const int32_t callbackSizes[] = {1, TESTS_CHANNEL_MAX};

    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = true, .dateTime = true, .crc = false};
    for (size_t i = 0; i < 2 * sizeof(polls) / sizeof(polls[0]); ++i) {
        RBRGEN4_SAMPLE_DECL(actual, 1);

        TestIOBuffers_init(buffers,
                           "polling 2024-03-10 07:01:06.000 12.5364470e+000 "
                           "9.91695000e+000" RESPONSE_TERMINATOR,
                           0);
        buffers->streamSample.size = callbackSizes[i % 2];
        RBRGen4Error err = polls[i / 2](conn, &actual);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
        TEST_ASSERT_EQ(1, actual.channelCount, "%" PRIi32);
        TEST_ASSERT_EQ(true, actual.readingsDropped, "%d");
        TEST_ASSERT_EQ(1, actual.size, "%" PRIi32);
        TEST_ASSERT_EQ(12.5364470, actual.readings[0], "%lf");

        TestIOBuffers_init(buffers,
                           "sch_a 2024-03-10 07:01:06.000 1.5 2.5" RESPONSE_TERMINATOR
                           "polling 2024-03-10 07:01:06.000 3.5" RESPONSE_TERMINATOR,
                           0);
        buffers->streamSample.size = callbackSizes[i % 2];
        err = polls[i / 2](conn, &actual);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_EQ(1, actual.channelCount, "%" PRIi32);
        TEST_ASSERT_EQ(false, actual.readingsDropped, "%d");
        TEST_ASSERT_EQ(3.5, actual.readings[0], "%lf");
        TEST_ASSERT_STR_EQ("sch_a", buffers->deliveredSample.scheduleLabel);
        TEST_ASSERT_EQ(callbackSizes[i % 2] == 1, buffers->deliveredSample.readingsDropped, "%d");
    }

    return true;
}

/* A streamed sample which does not fit is a success: only the sample callback
 * learns of it, from the sample. */
TEST_LOGGER4(readSampleReadingsTruncated)
{
    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = true, .dateTime = true, .crc = false};
    TestIOBuffers_init(buffers, "sch_a 2024-03-10 07:01:06.000 1.5 2.5" RESPONSE_TERMINATOR, 0);
    buffers->streamSample.size = 1;

    RBRGen4Error err = RBRGen4_readSample(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, buffers->deliveredSample.channelCount, "%" PRIi32);
    TEST_ASSERT_EQ(true, buffers->deliveredSample.readingsDropped, "%d");
    TEST_ASSERT_EQ(1.5, buffers->deliveredSample.readings[0], "%lf");

    return true;
}

/* A sample without readings storage is refused before anything is sent. */
TEST_LOGGER4(pollRejectsSampleWithoutReadings)
{
    RBRGen4Error err;
    RBRGen4Sample noStorage = {.size = 4, .readings = NULL};
    RBRGEN4_SAMPLE_DECL(noCapacity, 1);
    noCapacity.size = 0;

    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_poll(conn, false, &noStorage);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    err = RBRGen4_poll(conn, false, &noCapacity);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/* A list that counts entries but has no array to hold them is refused before
 * anything is sent. */
TEST_LOGGER4(pollChannelsWithoutListStorage)
{
    RBRGen4Error err;
    RBRGEN4_SAMPLE_DECL(actual, 1);
    RBRGen4ChannelReferenceList channelList = {
        .size = 1,
        .len = 1,
        .references = NULL,
    };

    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_pollChannels(conn, false, &channelList, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

static RBRGen4Error pollChannelsValue(RBRGen4 *conn, const char *channel)
{
    RBRGEN4_SAMPLE_DECL(sample, 2);
    RBRGen4ChannelReference referenceBuf[] = {"temperature_00", ""};
    const RBRGen4ChannelReferenceList channelList = {
        .size = 2,
        .len = 2,
        .references = referenceBuf,
    };
    TEST_COPY_LABEL(referenceBuf[1], channel);
    return RBRGen4_pollChannels(conn, false, &channelList, &sample);
}

static RBRGen4Error pollGroupsValue(RBRGen4 *conn, const char *group)
{
    RBRGEN4_SAMPLE_DECL(sample, 2);
    RBRGen4Label labelBuf[] = {"g_1", ""};
    const RBRGen4LabelList groupList = {
        .size = 2,
        .len = 2,
        .labels = labelBuf,
    };
    TEST_COPY_LABEL(labelBuf[1], group);
    return RBRGen4_pollGroups(conn, false, &groupList, &sample);
}

/* Each entry of a poll's channel or group list is checked before the
 * command: a space, a carriage return or a line feed would split it. */
TEST_LOGGER4(pollRefusesNonTokens)
{
    TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, pollChannelsValue));
    TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, pollGroupsValue));

    return true;
}

/* A line whose serial number starts with a byte outside ASCII is not a
 * sample: the poll skips it and takes the sample which follows. */
TEST_LOGGER4(pollSkipsSerialNumberOutsideAscii)
{
    RBRGen4Error err;
    RBRGEN4_SAMPLE_DECL(actual, TESTS_CHANNEL_MAX);
    const RBRGen4OutputFormat savedOutputFormat = conn->outputFormat;

    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = true, .scheduleLabel = false, .dateTime = false, .crc = false};
    TestIOBuffers_init(buffers,
                       "RBR \xC9"
                       "99999 1.5 2.5" RESPONSE_TERMINATOR
                       "RBR 999999 12.5364470e+000 9.91695000e+000" RESPONSE_TERMINATOR,
                       0);
    err = RBRGen4_poll(conn, false, &actual);
    conn->outputFormat = savedOutputFormat;

    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, actual.channelCount, "%" PRIi32);
    TEST_ASSERT_EQ(12.5364470, actual.readings[0], "%lf");
    TEST_ASSERT_EQ(9.91695000, actual.readings[1], "%lf");

    return true;
}

/* A streamed sample forwarded to the callback fills the callback sample's
 * own storage even when the polled sample has less. */
TEST_LOGGER4(streamedSampleFillsLargerCallbackStorage)
{
    RBRGen4Error err;
    RBRGEN4_SAMPLE_DECL(actual, 1);

    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = true, .scheduleLabel = true, .dateTime = false, .crc = false};
    TestIOBuffers_init(
        buffers,
        "ready: RBR 999999 sch_asc_pts 9.84050000e+000 12.5362918e+000" RESPONSE_TERMINATOR
        "RBR 999999 polling 9.83602000e+000" RESPONSE_TERMINATOR,
        0);

    RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, 1);
    PollTest_channelList("pressure_00", &channelList);
    err = RBRGen4_pollChannels(conn, true, &channelList, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("polling", actual.scheduleLabel);
    TEST_ASSERT_EQ(1, actual.channelCount, "%" PRIi32);
    TEST_ASSERT_EQ(false, actual.readingsDropped, "%d");
    TEST_ASSERT_EQ(9.83602000, actual.readings[0], "%lf");

    TEST_ASSERT_STR_EQ("sch_asc_pts", buffers->deliveredSample.scheduleLabel);
    TEST_ASSERT_EQ(2, buffers->deliveredSample.channelCount, "%" PRIi32);
    TEST_ASSERT_EQ(false, buffers->deliveredSample.readingsDropped, "%d");
    TEST_ASSERT_EQ(9.84050000, buffers->deliveredSample.readings[0], "%lf");
    TEST_ASSERT_EQ(12.5362918, buffers->deliveredSample.readings[1], "%lf");

    return true;
}

/* When the callback sample is the smaller one, it receives what fits and is
 * flagged, while the polled sample keeps everything. */
TEST_LOGGER4(streamedSampleTruncatedToSmallerCallbackStorage)
{
    RBRGen4Error err;
    RBRGEN4_SAMPLE_DECL(actual, TESTS_CHANNEL_MAX);

    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = true, .scheduleLabel = true, .dateTime = false, .crc = false};
    TestIOBuffers_init(buffers,
                       "RBR 999999 sch_asc_pts 9.84050000e+000 12.5362918e+000" RESPONSE_TERMINATOR
                       "RBR 999999 polling 9.83602000e+000 1.5e+000" RESPONSE_TERMINATOR,
                       0);
    buffers->streamSample.size = 1;
    buffers->streamReadings[1] = -1.0;

    RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, 1);
    PollTest_channelList("pressure_00", &channelList);
    err = RBRGen4_pollChannels(conn, true, &channelList, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("polling", actual.scheduleLabel);
    TEST_ASSERT_EQ(2, actual.channelCount, "%" PRIi32);
    TEST_ASSERT_EQ(false, actual.readingsDropped, "%d");
    TEST_ASSERT_EQ(9.83602000, actual.readings[0], "%lf");
    TEST_ASSERT_EQ(1.5, actual.readings[1], "%lf");

    TEST_ASSERT_STR_EQ("sch_asc_pts", buffers->deliveredSample.scheduleLabel);
    TEST_ASSERT_EQ(1, buffers->deliveredSample.channelCount, "%" PRIi32);
    TEST_ASSERT_EQ(true, buffers->deliveredSample.readingsDropped, "%d");
    TEST_ASSERT_EQ(9.84050000, buffers->deliveredSample.readings[0], "%lf");
    /* Untouched: the copy stops at the callback sample's own size. */
    TEST_ASSERT_EQ(-1.0, buffers->streamReadings[1], "%lf");

    return true;
}

/** \brief The datatypes a test's samples carry, which the library never reads. */
static const RBRGen4DataType reservedDataTypes[TESTS_CHANNEL_MAX] = {
    RBRGEN4_DATA_TYPE_FLOAT32,
    RBRGEN4_DATA_TYPE_BYTES128,
    RBRGEN4_DATA_TYPE_INT32,
};

/** \brief The fill of a test's byte buffers, which the library never writes. */
#define RESERVED_FILL 0xA5

/**
 * \brief Set the reserved fields of a sample, which the library must ignore: the
 * datatypes, a byte buffer filled with #RESERVED_FILL, its size, and a
 * byte count left from an earlier sample.
 *
 * \param [in,out] sample the sample
 * \param [out] bytes the byte buffer
 * \param [in] bytesSize the byte buffer's size
 */
static void reservedFields_set(RBRGen4Sample *sample, uint8_t *bytes, int32_t bytesSize)
{
    memset(bytes, RESERVED_FILL, (size_t) bytesSize);
    sample->dataTypes = reservedDataTypes;
    sample->bytes = bytes;
    sample->bytesSize = bytesSize;
    sample->bytesLen = 7;
}

/**
 * \brief Whether a sample's reserved fields are as reservedFields_set() left
 * them, the byte count aside, which the library clears; and whether neither
 * the datatypes nor the byte buffer was written.
 *
 * \param [in] sample the sample
 * \param [in] bytes the byte buffer reservedFields_set() was given
 * \param [in] bytesSize its size
 * \return whether the fields survived untouched
 */
static bool reservedFields_survived(const RBRGen4Sample *sample, const uint8_t *bytes,
                                    int32_t bytesSize)
{
    TEST_ASSERT(sample->dataTypes == reservedDataTypes);
    TEST_ASSERT(sample->bytes == bytes);
    TEST_ASSERT_EQ(bytesSize, sample->bytesSize, "%" PRIi32);
    TEST_ASSERT_EQ(0, sample->bytesLen, "%" PRIi32);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_DATA_TYPE_FLOAT32, reservedDataTypes[0], RBRGen4DataType);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_DATA_TYPE_BYTES128, reservedDataTypes[1], RBRGen4DataType);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_DATA_TYPE_INT32, reservedDataTypes[2], RBRGen4DataType);
    for (int32_t i = 0; i < bytesSize; ++i) {
        TEST_ASSERT_EQ(RESERVED_FILL, bytes[i], "%d");
    }

    return true;
}

/* The reserved fields a caller sets survive a poll, whichever sample the
 * poll parses into, and a streamed read; the library neither reads them nor
 * writes through them, and clears the byte count. */
TEST_LOGGER4(reservedFieldsSurvivePollAndStream)
{
    uint8_t pollBytes[16];
    uint8_t streamBytes[24];
    RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, 1);
    PollTest_channelList("pressure_00", &channelList);
    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = true, .scheduleLabel = true, .dateTime = false, .crc = false};

    /* A poll parsed into the caller's sample, with a streamed sample before
     * it copied to the callback's. */
    RBRGEN4_SAMPLE_DECL(actual, TESTS_CHANNEL_MAX);
    TestIOBuffers_init(buffers,
                       "RBR 999999 sch_a 9.84050000e+000 12.5362918e+000" RESPONSE_TERMINATOR
                       "RBR 999999 polling 9.83602000e+000" RESPONSE_TERMINATOR,
                       0);
    reservedFields_set(&actual, pollBytes, sizeof(pollBytes));
    reservedFields_set(&buffers->streamSample, streamBytes, sizeof(streamBytes));
    RBRGen4Error err = RBRGen4_pollChannels(conn, true, &channelList, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(9.83602000, actual.readings[0], "%lf");
    TEST_ASSERT(reservedFields_survived(&actual, pollBytes, sizeof(pollBytes)));
    TEST_ASSERT(reservedFields_survived(&buffers->streamSample, streamBytes, sizeof(streamBytes)));
    TEST_ASSERT(buffers->deliveredSample.dataTypes == reservedDataTypes);

    /* A poll parsed into the callback's larger sample, then copied to the
     * caller's. */
    RBRGEN4_SAMPLE_DECL(small, 1);
    TestIOBuffers_init(buffers,
                       "RBR 999999 sch_a 9.84050000e+000 12.5362918e+000" RESPONSE_TERMINATOR
                       "RBR 999999 polling 9.83602000e+000" RESPONSE_TERMINATOR,
                       0);
    reservedFields_set(&small, pollBytes, sizeof(pollBytes));
    reservedFields_set(&buffers->streamSample, streamBytes, sizeof(streamBytes));
    err = RBRGen4_pollChannels(conn, true, &channelList, &small);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(9.83602000, small.readings[0], "%lf");
    TEST_ASSERT(reservedFields_survived(&small, pollBytes, sizeof(pollBytes)));
    TEST_ASSERT(reservedFields_survived(&buffers->streamSample, streamBytes, sizeof(streamBytes)));

    /* A streamed read. */
    TestIOBuffers_init(
        buffers, "RBR 999999 sch_a 9.84050000e+000 12.5362918e+000" RESPONSE_TERMINATOR, 0);
    reservedFields_set(&buffers->streamSample, streamBytes, sizeof(streamBytes));
    err = RBRGen4_readSample(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, buffers->deliveredSample.channelCount, "%" PRIi32);
    TEST_ASSERT(reservedFields_survived(&buffers->streamSample, streamBytes, sizeof(streamBytes)));

    return true;
}

/* The reserved fields change nothing: a bytes128 column the datatypes name is
 * read as a number, and one which is not a number makes the line no sample, so
 * a poll waits for one and times out. */
TEST_LOGGER4(reservedFieldsAreIgnored)
{
    uint8_t bytes[16];
    RBRGEN4_SAMPLE_DECL(actual, TESTS_CHANNEL_MAX);
    RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, 3);
    PollTest_channelList("temperature_00|serial_00|count_00", &channelList);
    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = true, .dateTime = false, .crc = false};

    TestIOBuffers_init(buffers, "polling 18.1745130 1234 -17" RESPONSE_TERMINATOR, 0);
    reservedFields_set(&actual, bytes, sizeof(bytes));
    RBRGen4Error err = RBRGen4_pollChannels(conn, true, &channelList, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(3, actual.channelCount, "%" PRIi32);
    TEST_ASSERT_EQ(1234.0, actual.readings[1], "%lf");
    TEST_ASSERT(reservedFields_survived(&actual, bytes, sizeof(bytes)));

    TestIOBuffers_init(buffers, "polling 18.1745130 0A4F -17" RESPONSE_TERMINATOR, 0);
    reservedFields_set(&actual, bytes, sizeof(bytes));
    err = RBRGen4_pollChannels(conn, true, &channelList, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_CALLBACK_ERROR, err, RBRGen4Error);
    TEST_ASSERT(reservedFields_survived(&actual, bytes, sizeof(bytes)));

    return true;
}

TEST_LOGGER4(readSampleWithoutCallback)
{
    RBRGen4Error err;
    RBRGen4SampleCallback savedCallback = conn->environment.sample;

    conn->environment.sample = NULL;

    conn->outputFormat = (RBRGen4OutputFormat) {
        .sn = false,
        .scheduleLabel = false,
        .dateTime = false,
        .crc = false,
    };
    TestIOBuffers_init(buffers, "9.85054000e+000 12.5359318e+000" RESPONSE_TERMINATOR, 0);

    err = RBRGen4_readSample(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_MISSING_CALLBACK, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    conn->environment.sample = savedCallback;

    return true;
}

typedef struct WarmupTest {
    const char *channelList;
    const char *groupList;
    const char *expectedCommand;
    const char *response;
    RBRGen4Error expectedError;
    /** \brief Asserted only when expectedError is #RBRGEN4_HARDWARE_ERROR. */
    RBRGen4HardwareError expectedHardwareError;
} WarmupTest;

TEST_LOGGER4(warmup)
{
    WarmupTest tests[] = {
        /* A bare warmup readies every channel, and is echoed. */
        {
            .channelList = NULL,
            .groupList = NULL,
            .expectedCommand = "warmup" COMMAND_TERMINATOR,
            .response = "warmup" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        /* A warmup with a list may be answered with the list or without it.
         * Either is its answer. */
        {
            .channelList = NULL,
            .groupList = "g_ctd",
            .expectedCommand = "warmup grouplist=g_ctd" COMMAND_TERMINATOR,
            .response = "warmup grouplist=g_ctd" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        {
            .channelList = NULL,
            .groupList = "g_ctd",
            .expectedCommand = "warmup grouplist=g_ctd" COMMAND_TERMINATOR,
            .response = "warmup" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        {
            .channelList = "conductivity_00|temperature_00",
            .groupList = NULL,
            .expectedCommand =
                "warmup channellist=conductivity_00|temperature_00" COMMAND_TERMINATOR,
            .response = "warmup" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        /* An aggregate channel readies the channel it is a function of. */
        {
            .channelList = "conductivity_00|temperature_00|mean_f32(pressure_00)",
            .groupList = NULL,
            .expectedCommand = "warmup channellist=conductivity_00|temperature_00|"
                               "mean_f32(pressure_00)" COMMAND_TERMINATOR,
            .response = "warmup channellist=conductivity_00|temperature_00|"
                        "mean_f32(pressure_00)" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        /* An unknown channel or group label is a hardware error. */
        {
            .channelList = "nosuchchannel_00",
            .groupList = NULL,
            .expectedCommand = "warmup channellist=nosuchchannel_00" COMMAND_TERMINATOR,
            .response = "ERR-117 'nosuchchannel_00' is not a known qualifier" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedHardwareError = RBRGEN4_HARDWARE_ERROR_UNKNOWN_QUALIFIER,
        },
        {
            .channelList = NULL,
            .groupList = "nosuchgroup",
            .expectedCommand = "warmup grouplist=nosuchgroup" COMMAND_TERMINATOR,
            .response = "ERR-117 'nosuchgroup' is not a known qualifier" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedHardwareError = RBRGEN4_HARDWARE_ERROR_UNKNOWN_QUALIFIER,
        },
        /* A refusal is a hardware error carrying the instrument's code. */
        {
            .channelList = NULL,
            .groupList = "g_1",
            .expectedCommand = "warmup grouplist=g_1" COMMAND_TERMINATOR,
            .response = "ERR-104 feature not yet implemented" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedHardwareError = RBRGEN4_HARDWARE_ERROR_FEATURE_NOT_YET_IMPLEMENTED,
        },
        /* An empty list is refused before the command, as for `poll`: the
         * instrument answers `warmup channellist=` with ERR-115 and takes
         * `grouplist=none` for a group label (ERR-117). */
        {
            .channelList = "",
            .groupList = NULL,
            .expectedCommand = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
        },
        {
            .channelList = NULL,
            .groupList = "",
            .expectedCommand = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
        },
        {0},
    };

    RBRGen4Error err;
    for (int i = 0; tests[i].expectedCommand != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        RBRGEN4_LABEL_LIST_DECL(groupList, TESTS_CHANNEL_MAX);
        RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, TESTS_CHANNEL_MAX);
        if (tests[i].channelList != NULL) {
            PollTest_channelList(tests[i].channelList, &channelList);
            err = RBRGen4_warmupChannels(conn, &channelList);
        } else if (tests[i].groupList != NULL) {
            PollTest_labelList(tests[i].groupList, &groupList);
            err = RBRGen4_warmupGroups(conn, &groupList);
        } else {
            err = RBRGen4_warmup(conn);
        }
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].expectedCommand, buffers->writeBuffer);
        if (tests[i].expectedError == RBRGEN4_HARDWARE_ERROR) {
            TEST_ASSERT_ENUM_EQ(tests[i].expectedHardwareError,
                                RBRGen4_getLastHardwareError(conn),
                                RBRGen4HardwareError);
        }
    }

    /* No list at all is refused before the command. */
    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_warmupChannels(conn, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    err = RBRGen4_warmupGroups(conn, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    /* A channel list too long to send is refused before the command. */
    RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(longList, TESTS_CHANNEL_MAX);
    for (longList.len = 0; longList.len < longList.size; longList.len++) {
        memset(longList.references[longList.len], 'a', RBRGEN4_LABEL_NAME_MAX);
        longList.references[longList.len][RBRGEN4_LABEL_NAME_MAX] = '\0';
    }
    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_warmupChannels(conn, &longList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_COMMAND_TOO_LONG, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

static RBRGen4Error warmupChannelsValue(RBRGen4 *conn, const char *channel)
{
    RBRGen4ChannelReference referenceBuf[] = {"temperature_00", ""};
    const RBRGen4ChannelReferenceList channelList = {
        .size = 2,
        .len = 2,
        .references = referenceBuf,
    };
    TEST_COPY_LABEL(referenceBuf[1], channel);
    return RBRGen4_warmupChannels(conn, &channelList);
}

static RBRGen4Error warmupGroupsValue(RBRGen4 *conn, const char *group)
{
    RBRGen4Label labelBuf[] = {"g_1", ""};
    const RBRGen4LabelList groupList = {
        .size = 2,
        .len = 2,
        .labels = labelBuf,
    };
    TEST_COPY_LABEL(labelBuf[1], group);
    return RBRGen4_warmupGroups(conn, &groupList);
}

/* Each entry of a warmup's channel or group list is checked before the
 * command, as a poll's is: a space, a carriage return or a line feed would
 * split it. */
TEST_LOGGER4(warmupRefusesNonTokens)
{
    TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, warmupChannelsValue));
    TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, warmupGroupsValue));
    TEST_ASSERT(TestValue_sendsTokens(
        conn, buffers, warmupChannelsValue, "warmup channellist=temperature_00|%s"));
    TEST_ASSERT(TestValue_sendsTokens(conn, buffers, warmupGroupsValue, "warmup grouplist=g_1|%s"));

    return true;
}

/*
 * A warmup's reply is recognised by its path, `warmup`, as every reply is by
 * its echo up to its first key: the firmware may leave the list out of it, so
 * nothing in it tells one warmup from another. A late reply to an earlier
 * warmup, such as one which timed out, is therefore taken by the next warmup,
 * whatever its list, which then returns before its own channels have settled
 * (the next poll waits for them instead). A reply to another command is still
 * skipped.
 */
TEST_LOGGER4(warmupMatchesItsPath)
{
    const struct {
        const char *groupList;
        const char *channelList;
        const char *response;
        RBRGen4Error expectedError;
        /** \brief The line taken for the answer, when it is one. */
        const char *taken;
    } cases[] = {
        /* After a warmup of `g_ctd` timed out, a warmup of `g_bad` takes the
         * late `g_ctd` reply for its own and succeeds; the ERR-117 which
         * refuses `g_bad` is left for the next call (see #RBRGEN4_TIMEOUT). */
        {
            .groupList = "g_bad",
            .response = "warmup grouplist=g_ctd" RESPONSE_TERMINATOR
                        "ERR-117 'g_bad' is not a known qualifier" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .taken = "warmup grouplist=g_ctd",
        },
        /* Without a late reply before it, the error is this warmup's. */
        {
            .groupList = "g_bad",
            .response = "ERR-117 'g_bad' is not a known qualifier" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
        },
        /* A late reply to a warmup of `g_ctd2` is taken by a warmup of
         * `g_ctd`. */
        {
            .groupList = "g_ctd",
            .response = "warmup grouplist=g_ctd2" RESPONSE_TERMINATOR
                        "warmup grouplist=g_ctd" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .taken = "warmup grouplist=g_ctd2",
        },
        /* Case, spaces around `=` and the list itself do not matter. */
        {
            .groupList = "g_ctd",
            .response = "warmup grouplist=G_CTD" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .taken = "warmup grouplist=G_CTD",
        },
        {
            .groupList = "g_ctd",
            .response = "warmup grouplist = g_ctd" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .taken = "warmup grouplist = g_ctd",
        },
        {
            .channelList = "mean_f32(pressure_00)",
            .response = "warmup channellist=MEAN_F32(pressure_00)" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .taken = "warmup channellist=MEAN_F32(pressure_00)",
        },
        /* A list warmup answered without its list. */
        {
            .channelList = "temperature_00",
            .response = "WARMUP" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .taken = "WARMUP",
        },
        /* A bare warmup takes a late reply to a warmup of a list. */
        {
            .response = "warmup grouplist=g_ctd" RESPONSE_TERMINATOR "warmup" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .taken = "warmup grouplist=g_ctd",
        },
        /* A late reply to another command is skipped: another path, a path
         * which only starts with `warmup`'s letters, or a sample. */
        {
            .groupList = "g_ctd",
            .response = "group g_ctd channellist=temperature_00" RESPONSE_TERMINATOR
                        "warmups" RESPONSE_TERMINATOR "warmup" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .taken = "warmup",
        },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        RBRGen4Error err;
        /* Nothing an earlier case left is read. */
        RBRGen4_resetResponseBuffer(conn);
        TestIOBuffers_init(buffers, cases[i].response, 0);
        if (cases[i].channelList != NULL) {
            RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, TESTS_CHANNEL_MAX);
            PollTest_channelList(cases[i].channelList, &channelList);
            err = RBRGen4_warmupChannels(conn, &channelList);
        } else if (cases[i].groupList != NULL) {
            RBRGEN4_LABEL_LIST_DECL(groupList, TESTS_CHANNEL_MAX);
            PollTest_labelList(cases[i].groupList, &groupList);
            err = RBRGen4_warmupGroups(conn, &groupList);
        } else {
            err = RBRGen4_warmup(conn);
        }
        TEST_ASSERT_ENUM_EQ(cases[i].expectedError, err, RBRGen4Error);
        if (err == RBRGEN4_HARDWARE_ERROR) {
            TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR_UNKNOWN_QUALIFIER,
                                RBRGen4_getLastHardwareError(conn),
                                RBRGen4HardwareError);
        }
        /* The read buffer is served whole, so it is the line taken that
         * shows which answer was. */
        if (cases[i].taken != NULL) {
            TEST_ASSERT_STR_EQ(cases[i].taken, conn->response.response);
        }
    }

    return true;
}

/** \brief The command timeout a warmup must leave as it is. */
static RBRGen4DateTime warmupCommandTimeout;

/** \brief Whether warmupSlowResponseTime() saw another command timeout. */
static bool warmupCommandTimeoutChanged;

/** \brief As pollSlowResponseTime(), also noting whether RBRGen4.commandTimeout
 * differs from #warmupCommandTimeout while the warmup waits for its answer. */
static RBRGen4Error warmupSlowResponseTime(const RBRGen4 *conn, RBRGen4DateTime *time)
{
    if (conn->commandTimeout != warmupCommandTimeout) {
        warmupCommandTimeoutChanged = true;
    }
    return pollSlowResponseTime(conn, time);
}

/* A warmup answers once the channels have settled, as a polled sample comes,
 * so its echo is awaited for the poll timeout rather than the command
 * timeout, which is never changed, not even while the warmup waits. */
TEST_LOGGER4(warmupSlowResponse)
{
    RBRGen4TimeCallback savedTime = conn->environment.time;
    RBRGen4DateTime savedCommandTimeout = conn->commandTimeout;
    RBRGen4DateTime savedPollTimeout = conn->pollTimeout;
    conn->environment.time = warmupSlowResponseTime;

    /* The echo arrives after a tick of silence, longer than the command
     * timeout but within the poll timeout. */
    pollSlowResponseClock = 0;
    conn->lastActivityTime = 0;
    conn->commandTimeout = 100;
    conn->pollTimeout = 10000;
    warmupCommandTimeout = 100;
    warmupCommandTimeoutChanged = false;
    TestIOBuffers_init(buffers, "warmup" RESPONSE_TERMINATOR, 0);
    RBRGen4Error withinPollTimeout = RBRGen4_warmup(conn);
    bool changedWithin = warmupCommandTimeoutChanged;
    RBRGen4DateTime commandTimeoutAfter = conn->commandTimeout;

    /* The same echo past the poll timeout times out, however long the
     * command timeout. */
    pollSlowResponseClock = 0;
    conn->lastActivityTime = 0;
    conn->commandTimeout = 10000;
    conn->pollTimeout = 100;
    warmupCommandTimeout = 10000;
    warmupCommandTimeoutChanged = false;
    TestIOBuffers_init(buffers, "warmup" RESPONSE_TERMINATOR, 0);
    RBRGen4Error pastPollTimeout = RBRGen4_warmup(conn);
    bool changedPast = warmupCommandTimeoutChanged;
    RBRGen4DateTime commandTimeoutAfterTimeout = conn->commandTimeout;

    conn->environment.time = savedTime;
    conn->commandTimeout = savedCommandTimeout;
    conn->pollTimeout = savedPollTimeout;
    conn->lastActivityTime = 0;

    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, withinPollTimeout, RBRGen4Error);
    TEST_ASSERT_EQ(false, changedWithin, "%d");
    TEST_ASSERT_EQ((RBRGen4DateTime) 100, commandTimeoutAfter, "%" PRIi64);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TIMEOUT, pastPollTimeout, RBRGen4Error);
    TEST_ASSERT_EQ(false, changedPast, "%d");
    TEST_ASSERT_EQ((RBRGen4DateTime) 10000, commandTimeoutAfterTimeout, "%" PRIi64);
    TEST_ASSERT_STR_EQ("warmup" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}
