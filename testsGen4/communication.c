/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file communication.c
 *
 * \brief Tests for instrument communication commands.
 */

#include "tests.h"
#include "RBRGen4Communication.h"
#include "RBRGen4Deployment.h"

typedef struct LinkTest {
    const char *response;
    RBRGen4LinkType expected;
} LinkTest;

static bool test_link(RBRGen4 *conn, TestIOBuffers *buffers, LinkTest *tests)
{
    RBRGen4Error err;
    RBRGen4Link actual;

    for (int i = 0; tests[i].response != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getLink(conn, &actual);
        TEST_ASSERT_STR_EQ("link" COMMAND_TERMINATOR, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_ENUM_EQ(tests[i].expected, actual.type, RBRGen4LinkType);
    }

    return true;
}

/* A late reply to `link serial`, whose path extends `link`, is skipped: after
 * the echo of the command, a reply carries keys, not more of a path. */
TEST_LOGGER4(linkSkipsReplyWithLongerPath)
{
    RBRGen4Link link;
    TestIOBuffers_init(buffers,
                       "link serial mode=rs232 baudrate=230400" RESPONSE_TERMINATOR
                       "link type=usb" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getLink(conn, &link);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_LINK_TYPE_USB, link.type, RBRGen4LinkType);
    TEST_ASSERT_EQ(buffers->readBufferSize, buffers->readBufferPos, "%" PRIi32);

    return true;
}

TEST_LOGGER4(link)
{
    LinkTest tests[] = {
        {
            .response = "link type=usb" RESPONSE_TERMINATOR,
            .expected = RBRGEN4_LINK_TYPE_USB,
        },
        {
            .response = "link type=serial" RESPONSE_TERMINATOR,
            .expected = RBRGEN4_LINK_TYPE_SERIAL,
        },
        {
            .response = "link type=wifi" RESPONSE_TERMINATOR,
            .expected = RBRGEN4_LINK_TYPE_WIFI,
        },
        /* A value the library does not know is reported as unknown. */
        {
            .response = "link type=ethernet" RESPONSE_TERMINATOR,
            .expected = RBRGEN4_UNKNOWN_LINK_TYPE,
        },
        {0},
    };

    return test_link(conn, buffers, tests);
}

typedef struct LinkSerialTest {
    const char *response;
    RBRGen4LinkSerial expected;
    RBRGen4Error expectedError;
} LinkSerialTest;

TEST_LOGGER4(linkSerial)
{
    LinkSerialTest tests[] = {
        {
            .response = "link serial baudrate=230400 mode=rs232" RESPONSE_TERMINATOR,
            .expected =
                {
                    .baudRate = RBRGEN4_LINK_SERIAL_BAUD_230400,
                    .mode = RBRGEN4_LINK_SERIAL_MODE_RS232,
                },
            .expectedError = RBRGEN4_SUCCESS,
        },
        {
            .response = "link serial baudrate=115200 mode=uart" RESPONSE_TERMINATOR,
            .expected =
                {
                    .baudRate = RBRGEN4_LINK_SERIAL_BAUD_115200,
                    .mode = RBRGEN4_LINK_SERIAL_MODE_UART,
                },
            .expectedError = RBRGEN4_SUCCESS,
        },
        /* Values the library does not know are reported as unknown;
         * API 3.x has no `uart_idlelow`. */
        {
            .response = "link serial baudrate=115200 mode=uart_idlelow" RESPONSE_TERMINATOR,
            .expected =
                {
                    .baudRate = RBRGEN4_LINK_SERIAL_BAUD_115200,
                    .mode = RBRGEN4_LINK_SERIAL_MODE_NONE,
                },
            .expectedError = RBRGEN4_SUCCESS,
        },
        {
            .response = "link serial baudrate=921600 mode=rs485h" RESPONSE_TERMINATOR,
            .expected =
                {
                    .baudRate = RBRGEN4_LINK_SERIAL_BAUD_NONE,
                    .mode = RBRGEN4_LINK_SERIAL_MODE_NONE,
                },
            .expectedError = RBRGEN4_SUCCESS,
        },
        {0},
    };

    RBRGen4Error err;
    RBRGen4LinkSerial actual;

    for (int i = 0; tests[i].response != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getLinkSerial(conn, &actual);
        TEST_ASSERT_STR_EQ("link serial" COMMAND_TERMINATOR, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_ENUM_EQ(tests[i].expected.baudRate, actual.baudRate, RBRGen4LinkSerialBaudRate);
        TEST_ASSERT_ENUM_EQ(tests[i].expected.mode, actual.mode, RBRGen4LinkSerialMode);
    }

    return true;
}

typedef struct SetLinkSerialTest {
    const char *command;
    const char *response;
    RBRGen4Error expectedError;
    RBRGen4LinkSerial serial;
} SetLinkSerialTest;

TEST_LOGGER4(setLinkSerial)
{
    SetLinkSerialTest tests[] = {
        {
            .command = "link serial baudrate=19200 mode=rs232" COMMAND_TERMINATOR,
            .response = "link serial baudrate=19200 mode=rs232" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .serial =
                {
                    .baudRate = RBRGEN4_LINK_SERIAL_BAUD_19200,
                    .mode = RBRGEN4_LINK_SERIAL_MODE_RS232,
                },
        },
        {
            .command = "link serial baudrate=9600 mode=uart" COMMAND_TERMINATOR,
            .response = "link serial baudrate=9600 mode=uart" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .serial =
                {
                    .baudRate = RBRGEN4_LINK_SERIAL_BAUD_9600,
                    .mode = RBRGEN4_LINK_SERIAL_MODE_UART,
                },
        },
        /* A value the getter could not read reaches the setter as `none`, a
         * value out of range is a mistake, and the command takes one rate and
         * one mode so a combination of flags is a mistake too: none of the
         * three is sent. */
        {
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
            .serial =
                {
                    .baudRate = RBRGEN4_LINK_SERIAL_BAUD_NONE,
                    .mode = RBRGEN4_LINK_SERIAL_MODE_RS232,
                },
        },
        {
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
            .serial =
                {
                    .baudRate = RBRGEN4_LINK_SERIAL_BAUD_115200,
                    .mode = RBRGEN4_LINK_SERIAL_MODE_NONE,
                },
        },
        {
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
            .serial =
                {
                    .baudRate = RBRGEN4_LINK_SERIAL_BAUD_MAX << 1,
                    .mode = RBRGEN4_LINK_SERIAL_MODE_RS232,
                },
        },
        {
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
            .serial =
                {
                    .baudRate = RBRGEN4_LINK_SERIAL_BAUD_115200,
                    .mode = RBRGEN4_LINK_SERIAL_MODE_UART << 1,
                },
        },
        {
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
            .serial =
                {
                    .baudRate = RBRGEN4_LINK_SERIAL_BAUD_9600 | RBRGEN4_LINK_SERIAL_BAUD_19200,
                    .mode = RBRGEN4_LINK_SERIAL_MODE_RS232,
                },
        },
        {0},
    };

    RBRGen4Error err;
    for (int i = 0; tests[i].command != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_setLinkSerial(conn, &(tests[i].serial));
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
    }

    return true;
}

/*
 * While `settings busyindicator` is on, a command that runs longer than a
 * second is preceded by a line holding a period alone, once a second. No
 * response starts with a period, so those lines are skipped whatever the
 * setting: before a reply, and before an error.
 */
TEST_LOGGER4(busyIndicator)
{
    const char *responses[] = {
        "." RESPONSE_TERMINATOR "link type=usb" RESPONSE_TERMINATOR,
        "." RESPONSE_TERMINATOR "." RESPONSE_TERMINATOR "." RESPONSE_TERMINATOR
        "link type=usb" RESPONSE_TERMINATOR,
        /* The prompt left by the previous command is trimmed first. */
        "ready: ." RESPONSE_TERMINATOR "link type=usb" RESPONSE_TERMINATOR,
        NULL,
    };

    RBRGen4Error err;
    RBRGen4Link actual;
    for (int i = 0; responses[i] != NULL; i++) {
        TestIOBuffers_init(buffers, responses[i], 0);
        err = RBRGen4_getLink(conn, &actual);
        TEST_ASSERT_STR_EQ("link" COMMAND_TERMINATOR, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_LINK_TYPE_USB, actual.type, RBRGen4LinkType);
    }

    RBRGen4DeploymentStatus status = RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS;
    TestIOBuffers_init(buffers,
                       "." RESPONSE_TERMINATOR "." RESPONSE_TERMINATOR
                       "ERR-406 cannot pause while disabled" RESPONSE_TERMINATOR,
                       0);
    err = RBRGen4_pause(conn, &status);
    TEST_ASSERT_STR_EQ("pause" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_RESPONSE_ERROR, conn->response.type, RBRGen4ResponseType);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR_CANNOT_PAUSE_WHILE_DISABLED,
                        RBRGen4_getLastHardwareError(conn),
                        RBRGen4HardwareError);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS, status, RBRGen4DeploymentStatus);

    return true;
}

/** \brief A clock which advances by a second on every call. */
static RBRGen4DateTime busyClock;
static RBRGen4Error busyTime(const RBRGen4 *conn, RBRGen4DateTime *time)
{
    (void) conn;
    busyClock += 1000;
    *time = busyClock;
    return RBRGEN4_SUCCESS;
}

/** \brief How many reads find nothing before the fixture starts arriving. */
static int32_t busySilentReads;

/**
 * \brief A read callback which hands over the fixture one line per call, after
 * #busySilentReads reads which find nothing, so that the clock is read
 * between lines as it is when they arrive a second apart.
 */
static RBRGen4Error busyRead(const RBRGen4 *conn, void *data, int32_t *size)
{
    TestIOBuffers *buffers = (TestIOBuffers *) RBRGen4_getUserData(conn);

    if (busySilentReads > 0) {
        --busySilentReads;
        *size = 0;
        return RBRGEN4_SUCCESS;
    }

    const char *line = buffers->readBuffer + buffers->readBufferPos;
    int32_t length = buffers->readBufferSize - buffers->readBufferPos;
    if (length <= 0) {
        return RBRGEN4_CALLBACK_ERROR;
    }
    const char *end = strstr(line, RESPONSE_TERMINATOR);
    if (end != NULL) {
        length = (int32_t) (end - line) + (int32_t) strlen(RESPONSE_TERMINATOR);
    }
    if (length > *size) {
        length = *size;
    }

    memcpy(data, line, (size_t) length);
    *size = length;
    buffers->readBufferPos += length;
    return RBRGEN4_SUCCESS;
}

/** \brief Eight busy indicator lines: a command running for eight seconds. */
#define BUSY_INDICATORS                                                     \
    "." RESPONSE_TERMINATOR "." RESPONSE_TERMINATOR "." RESPONSE_TERMINATOR \
    "." RESPONSE_TERMINATOR "." RESPONSE_TERMINATOR "." RESPONSE_TERMINATOR \
    "." RESPONSE_TERMINATOR "." RESPONSE_TERMINATOR

/**
 * \brief Run \a call over \a reply, preceded once by busy indicator lines and
 * once by as many seconds of silence, and check that only the silence times
 * out.
 */
static bool test_busyIndicatorWait(RBRGen4 *conn, TestIOBuffers *buffers, const char *reply,
                                   RBRGen4Error (*call)(RBRGen4 *conn))
{
    RBRGen4Environment saved = conn->environment;
    RBRGen4DateTime savedCommandTimeout = conn->commandTimeout;
    RBRGen4DateTime savedPollTimeout = conn->pollTimeout;
    static char busyReply[COMMAND_RESPONSE_SIZE];
    snprintf(busyReply, sizeof(busyReply), "%s%s", BUSY_INDICATORS, reply);

    conn->environment.time = busyTime;
    conn->environment.read = busyRead;
    conn->commandTimeout = 4500;
    conn->pollTimeout = 4500;

    busyClock = 0;
    busySilentReads = 0;
    TestIOBuffers_init(buffers, busyReply, 0);
    conn->lastActivityTime = 0;
    RBRGen4Error busyErr = call(conn);

    busyClock = 0;
    busySilentReads = 8;
    TestIOBuffers_init(buffers, reply, 0);
    conn->lastActivityTime = 0;
    RBRGen4Error silentErr = call(conn);

    conn->environment = saved;
    conn->commandTimeout = savedCommandTimeout;
    conn->pollTimeout = savedPollTimeout;
    conn->lastActivityTime = 0;

    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, busyErr, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TIMEOUT, silentErr, RBRGen4Error);

    return true;
}

static RBRGen4Error busyGetLink(RBRGen4 *conn)
{
    RBRGen4Link link;
    return RBRGen4_getLink(conn, &link);
}

static RBRGen4Error busyPollGroups(RBRGen4 *conn)
{
    RBRGEN4_LABEL_LIST_DECL(groupList, 1);
    snprintf(groupList.labels[0], sizeof(groupList.labels[0]), "g_depth");
    groupList.len = 1;
    RBRGEN4_SAMPLE_DECL(sample, TESTS_CHANNEL_MAX);
    return RBRGen4_pollGroups(conn, true, &groupList, &sample);
}

/*
 * A busy indicator line says the command is still running, so each one
 * restarts the wait: a command slower than the timeout succeeds, where the
 * same wait in silence times out. This holds for a command's reply, a
 * warmup's included (it answers once the channels have settled), a polled
 * sample and a streamed sample.
 */
TEST_LOGGER4(busyIndicatorRestartsWait)
{
    RBRGen4OutputFormat savedOutputFormat = conn->outputFormat;
    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = true, .dateTime = true, .crc = false};

    bool passed =
        test_busyIndicatorWait(conn, buffers, "link type=usb" RESPONSE_TERMINATOR, busyGetLink) &&
        test_busyIndicatorWait(conn, buffers, "warmup" RESPONSE_TERMINATOR, RBRGen4_warmup) &&
        test_busyIndicatorWait(
            conn,
            buffers,
            "polling 2024-10-21 11:53:58.000 12.7035490 2.69152730" RESPONSE_TERMINATOR,
            busyPollGroups) &&
        test_busyIndicatorWait(conn,
                               buffers,
                               "sch_fast_CTD 2024-06-10 11:24:14.125 38.6671142e+000 "
                               "22.0217124e+000 1.95962418e+003" RESPONSE_TERMINATOR,
                               RBRGen4_readSample);

    conn->outputFormat = savedOutputFormat;
    return passed;
}

TEST_LOGGER4(sleep)
{
    TestIOBuffers_init(buffers, "", 0);
    RBRGen4Error err = RBRGen4_sleep(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("sleep" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT(conn->lastActivityTime < 0);

    /* Wake up the simulated instrument, expecting the two wakeup sequences.
     * The instrument acknowledges the sleep command when confirmation is on,
     * but the command is not one we wait for a response to, so that
     * acknowledgement is still unread: it must be skipped in favour of the
     * response to the next command. */
    RBRGen4Link actual;
    TestIOBuffers_init(buffers, "sleep" RESPONSE_TERMINATOR "link type=usb" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_getLink(conn, &actual);
    TEST_ASSERT_STR_EQ(COMMAND_TERMINATOR COMMAND_TERMINATOR "link" COMMAND_TERMINATOR,
                       buffers->writeBuffer);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_LINK_TYPE_USB, actual.type, RBRGen4LinkType);

    return true;
}
