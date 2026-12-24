/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file main.c
 *
 * \brief Runner for library tests.
 */

/* Required for isprint. */
#include <ctype.h>

#include "RBRGen4.h"
#include "tests.h"
#include "RBRGen4Realtime.h"

char *rbr_strnesccntrl(char *destination, const char *source, size_t num)
{
    size_t pos = 0;
    while (*source && pos < num - 4) {
        if (!isprint((unsigned char) *source)) {
            destination[pos++] = '<';

            if (*source == '\r') {
                destination[pos++] = 'C';
                destination[pos++] = 'R';
            } else if (*source == '\n') {
                destination[pos++] = 'L';
                destination[pos++] = 'F';
            } else {
                sprintf(&destination[pos], "%02X", *source);
                pos += 2;
            }

            destination[pos++] = '>';
        } else {
            destination[pos++] = *source;
        }

        ++source;
    }
    destination[pos] = '\0';

    return destination;
}

void rbr_prepareCommandResponse(const char *text, char *expectedCommand, char *response)
{
    if (strlen(text) != 0) {
        strcpy(expectedCommand, text);
        strcat(expectedCommand, COMMAND_TERMINATOR);

        strcpy(response, text);
        strcat(response, RESPONSE_TERMINATOR);
    }
    /* In some test cases, no command will be sent because the call is rejected before anything is
       written. In such cases, expectedCommand should be an empty string. */
    else {
        expectedCommand[0] = '\0';
    }
}

void TestIOBuffers_init(TestIOBuffers *buffers, const char *readBuffer, int32_t readBufferSize)
{
    memset(buffers, 0, sizeof(TestIOBuffers));
    buffers->streamSample.readings = buffers->streamReadings;
    buffers->streamSample.size = TESTS_CHANNEL_MAX;
    buffers->readBuffer = readBuffer;
    if (readBufferSize == 0) {
        buffers->readBufferSize = strlen(readBuffer);
    } else {
        buffers->readBufferSize = readBufferSize;
    }
}

RBRGen4Error TestIOBuffers_time(const RBRGen4 *conn, RBRGen4DateTime *time)
{
    /* No-op. */
    *time = 0;
    (void) conn;
    return RBRGEN4_SUCCESS;
}

RBRGen4Error TestIOBuffers_sleep(const RBRGen4 *conn, RBRGen4DateTime time)
{
    /* No-op. */
    (void) conn;
    (void) time;
    return RBRGEN4_SUCCESS;
}

RBRGen4Error TestIOBuffers_read(const RBRGen4 *conn, void *data, int32_t *size)
{
    TestIOBuffers *buffers;
    buffers = (TestIOBuffers *) RBRGen4_getUserData(conn);

    int32_t readLength = buffers->readBufferSize - buffers->readBufferPos;
    /* If we're out of data, the link is quiet for a while, if the test says so. */
    if (readLength <= 0 && buffers->idleReads > 0) {
        --buffers->idleReads;
        *size = 0;
        return RBRGEN4_SUCCESS;
    }
    /* Otherwise, indicate a callback error. */
    if (readLength <= 0) {
        fprintf(stderr,
                "%s line %d, TestIOBuffers_read: read buffer underrun! (%" PRIi32 "B "
                "requested.)\n",
                __FILE__,
                __LINE__,
                *size);
        return RBRGEN4_CALLBACK_ERROR;
    } else if (readLength > *size) {
        readLength = *size;
    }
    /* Otherwise, provide as much as we can from the read buffer. */
    memcpy(data, buffers->readBuffer + buffers->readBufferPos, readLength);
    *size = readLength;
    buffers->readBufferPos += readLength;
    return RBRGEN4_SUCCESS;
}

RBRGen4Error TestIOBuffers_write(const RBRGen4 *conn, const void *const data, int32_t size)
{
    TestIOBuffers *buffers;
    buffers = (TestIOBuffers *) RBRGen4_getUserData(conn);

    int32_t remaining = TESTIOBUFFERS_WRITE_BUFFER_SIZE - buffers->writeBufferPos;
    /* If we're out of space, indicate a callback error. */
    if (remaining < size) {
        fprintf(stderr,
                "TestIOBuffers_write: write buffer full! (Tried to write %" PRIi32
                "B but only had space for %" PRIi32 "B.)\n",
                size,
                remaining);
        return RBRGEN4_CALLBACK_ERROR;
    }
    /* Otherwise, store the data to the write buffer. */
    memcpy(buffers->writeBuffer + buffers->writeBufferPos, data, size);
    buffers->writeBufferPos += size;
    /* Null-terminate the buffer so we can do string comparisons with it. */
    buffers->writeBuffer[buffers->writeBufferPos] = '\0';
    return RBRGEN4_SUCCESS;
}

RBRGen4Error TestIOBuffers_sample(const RBRGen4 *conn, const RBRGen4Sample *const sample)
{
    TestIOBuffers *buffers;
    buffers = (TestIOBuffers *) RBRGen4_getUserData(conn);
    if (sample != &buffers->streamSample) {
        return RBRGEN4_CALLBACK_ERROR;
    }
    buffers->deliveredSample = *sample;
    buffers->deliveredSample.readings = buffers->deliveredReadings;
    memcpy(buffers->deliveredReadings,
           sample->readings,
           (size_t) sample->channelCount * sizeof(*sample->readings));
    return RBRGEN4_SUCCESS;
}

const char *bool_name(bool value)
{
    if (value) {
        return "true";
    } else {
        return "false";
    }
}

bool TestLabel_refusesAll(RBRGen4 *conn, TestIOBuffers *buffers, TestLabelFunction *function)
{
    static const char *const labels[] = {
        "",
        "all",
        "ALL",
        "All",
        "aLl",
        " all",
        "all ",
        "s_1 all",
        /* A carriage return or a line feed ends a command: the instrument
         * would act on `all` alone. */
        "all\r",
        "all\n",
        "ALL\r\n",
        "all\t",
        "a/b",
        "a.b",
        /* The same without `all`: each would split or redirect the command. */
        "s_1\r",
        "s_1\n",
        "s 1",
        "s_1/data",
        NULL,
    };

    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); ++i) {
        TestIOBuffers_init(buffers, "", 0);
        RBRGen4Error err = function(conn, labels[i]);
        if (err != RBRGEN4_INVALID_PARAMETER_VALUE || buffers->writeBuffer[0] != '\0') {
            char label[64];
            char sent[64];
            rbr_strnesccntrl(label, labels[i] == NULL ? "(null)" : labels[i], sizeof(label));
            rbr_strnesccntrl(sent, buffers->writeBuffer, sizeof(sent));
            printf(" label \"%s\": %s, sent \"%s\"", label, RBRGen4Error_name(err), sent);
            return false;
        }
    }

    return true;
}

bool TestLabel_acceptsValid(RBRGen4 *conn, TestIOBuffers *buffers, TestLabelFunction *function,
                            const char *command)
{
    static const char *const labels[] = {
        "all_ctd",
        "alltemps",
        "ALL-1",
        "a",
        "s-1_A9",
        /* RBRGEN4_LABEL_NAME_MAX (31) characters. */
        "abcdefghijklmnopqrstuvwxyz01234",
    };

    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); ++i) {
        char expected[COMMAND_RESPONSE_SIZE];
        char response[COMMAND_RESPONSE_SIZE];
        snprintf(expected, sizeof(expected), "%s %s" COMMAND_TERMINATOR, command, labels[i]);
        snprintf(response, sizeof(response), "%s %s" RESPONSE_TERMINATOR, command, labels[i]);
        TestIOBuffers_init(buffers, response, 0);
        RBRGen4Error err = function(conn, labels[i]);
        if (err != RBRGEN4_SUCCESS || strcmp(expected, buffers->writeBuffer) != 0) {
            printf(" label \"%s\": %s, sent \"%s\"",
                   labels[i],
                   RBRGen4Error_name(err),
                   buffers->writeBuffer);
            return false;
        }
    }

    return true;
}

bool TestValue_refusesNonTokens(RBRGen4 *conn, TestIOBuffers *buffers, TestLabelFunction *function)
{
    static const char *const values[] = {
        " s_1",
        "s_1 ",
        "s 1",
        "s_1\r",
        "s_1\n",
        "s_1\r\n",
        "s_1\t",
        "\rs_1",
        "s_1\x7f",
        /* `é` in UTF-8: bytes from 0x80 on, refused whether `char` is signed or not. */
        "s_\xc3\xa9",
        "s_\x80",
        "s_\xff",
    };

    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        TestIOBuffers_init(buffers, "", 0);
        RBRGen4Error err = function(conn, values[i]);
        if (err != RBRGEN4_INVALID_PARAMETER_VALUE || buffers->writeBuffer[0] != '\0') {
            char value[64];
            char sent[64];
            rbr_strnesccntrl(value, values[i], sizeof(value));
            rbr_strnesccntrl(sent, buffers->writeBuffer, sizeof(sent));
            printf(" value \"%s\": %s, sent \"%s\"", value, RBRGen4Error_name(err), sent);
            return false;
        }
    }

    return true;
}

bool TestValue_sendsTokens(RBRGen4 *conn, TestIOBuffers *buffers, TestLabelFunction *function,
                           const char *format)
{
    static const char *const values[] = {
        "temperature_00",
        "mean_f32(temperature_00)",
        "count_i32()",
        "s_1.mean_f32(pressure_00)",
        "ALL-1",
        /* Printable, so sent: the instrument refuses a name which is not an
         * object's. */
        "all",
        "a/b",
        "a|b",
        "a=b",
    };

    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        char command[COMMAND_RESPONSE_SIZE];
        char expected[COMMAND_RESPONSE_SIZE + sizeof(COMMAND_TERMINATOR)];
        char response[COMMAND_RESPONSE_SIZE + sizeof(RESPONSE_TERMINATOR)];
        snprintf(command, sizeof(command), format, values[i]);
        snprintf(expected, sizeof(expected), "%s" COMMAND_TERMINATOR, command);
        snprintf(response, sizeof(response), "%s" RESPONSE_TERMINATOR, command);
        TestIOBuffers_init(buffers, response, 0);
        RBRGen4Error err = function(conn, values[i]);
        if (err != RBRGEN4_SUCCESS || strcmp(expected, buffers->writeBuffer) != 0) {
            char sent[COMMAND_RESPONSE_SIZE];
            rbr_strnesccntrl(sent, buffers->writeBuffer, sizeof(sent));
            printf(" value \"%s\": %s, sent \"%s\"", values[i], RBRGen4Error_name(err), sent);
            return false;
        }
    }

    return true;
}

int main(void)
{
    RBRGen4Error err;
    TestIOBuffers ioBuffers;
    static uint8_t commandBuffer[RBRGEN4_COMMAND_BUFFER_DEFAULT];
    static uint8_t responseBuffer[RBRGEN4_RESPONSE_BUFFER_DEFAULT];
    RBRGen4Environment instrumentEnvironment = {
        .time = TestIOBuffers_time,
        .sleep = TestIOBuffers_sleep,
        .read = TestIOBuffers_read,
        .write = TestIOBuffers_write,
        .sample = TestIOBuffers_sample,
        .sampleBuffer = &ioBuffers.streamSample,
        .command = commandBuffer,
        .commandCapacity = sizeof(commandBuffer),
        .response = responseBuffer,
        .responseCapacity = sizeof(responseBuffer),
    };

    RBRGen4 instrumentL4Buffer;
    RBRGen4 *instrumentL4 = &instrumentL4Buffer;

    TestIOBuffers_init(&ioBuffers,
                       "id4 model=L4 sn=999999 fwversion=3.0.0 "
                       "semver=3.0.0-beta.0-10-g1bb23d9c8 fwtype=150 "
                       "apiversion=3.2" RESPONSE_TERMINATOR
                       "instrument outputformat sn=off schedulelabel=on datetime=on "
                       "crc=off" RESPONSE_TERMINATOR,
                       0);
    err = RBRGen4_open(instrumentL4,
                       &instrumentEnvironment,
                       /* command timeout */ 0,
                       &ioBuffers);
    if (err != RBRGEN4_SUCCESS) {
        fprintf(
            stderr, "Failure initializing Logger4 test instrument: %s.\n", RBRGen4Error_name(err));
        return EXIT_FAILURE;
    } else {
        printf("Initialized Logger4 test instrument.\n");
    }

    printf("Running tests...\n");
    int success = EXIT_SUCCESS;
    RBRGen4 *testInstrument;
    int32_t testsTotal = 0;
    int32_t testsPassed = 0;
    for (int32_t i = 0; instrumentTests[i].function != NULL; i++) {
        if (instrumentTests[i].generation == RBRCOMMON_LOGGER4) {
            testInstrument = instrumentL4;
        } else {
            printf("Error: only Logger4 test is covered!");
        }

        /* Start every test from an awake instrument. Commands which end a
         * session — `sleep`, `instrument reboot` — clear the activity time,
         * which would otherwise make the next test see an unexpected wake
         * sequence in its write buffer and leave the suite dependent on the
         * order the modules happen to be listed in. */
        testInstrument->lastActivityTime = 0;

        printf("Running %s test \"%s\"...",
               RBRCommonGeneration_name(instrumentTests[i].generation),
               instrumentTests[i].name);
        ++testsTotal;
        if (instrumentTests[i].function(testInstrument, &ioBuffers)) {
            printf(" \033[32mpass\033[0m\n");
            ++testsPassed;
        } else {
            printf(" \033[31mfail\033[0m\n");
            success = EXIT_FAILURE;
        }
    }

    printf("Tests completed (%" PRIi32 "/%" PRIi32 " passed).\n", testsPassed, testsTotal);

    return success;
}
