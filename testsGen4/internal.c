/*
 * Copyright (c) 2026 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file internal.c
 *
 * \brief Tests for internal helpers, exercised on their own rather than
 * through a public function.
 *
 * The helpers are declared in src/RBRGen4Internal.h, which is not on the
 * include path of the tests, and linked from the library like any other
 * function.
 */

/* Required for FLT_MAX, FLT_MIN. */
#include <float.h>
/* Required for INFINITY, isnan. */
#include <math.h>
/* Required for memset, strlen. */
#include <string.h>

#include "tests.h"
#include "../src/RBRGen4Internal.h"

/* An integer which is not set is reported as `na`. */
TEST_LOGGER4(parseInteger)
{
    TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, RBRGen4_parseInteger("na"), "%" PRIi64);
    TEST_ASSERT_EQ(-1, RBRGEN4_NOT_SET, "%d");
    TEST_ASSERT_EQ((int64_t) 1000, RBRGen4_parseInteger("1000"), "%" PRIi64);
    TEST_ASSERT_EQ((int64_t) 0, RBRGen4_parseInteger("0"), "%" PRIi64);

    return true;
}

/* The API gives counts and durations no maximum: values past INT32_MAX, such as
 * 3000000000 and 4294967295, are read exactly, whatever the width of long. */
TEST_LOGGER4(parseIntegerPastInt32)
{
    int64_t value = RBRGen4_parseInteger("3000000000");
    TEST_ASSERT_EQ((int64_t) 3000000000LL, value, "%" PRIi64);
    value = RBRGen4_parseInteger("4294967295");
    TEST_ASSERT_EQ((int64_t) 4294967295LL, value, "%" PRIi64);

    return true;
}

/* A real which is not set is reported as `na`. */
TEST_LOGGER4(parseReal)
{
    TEST_ASSERT(isnan(RBRGen4_parseReal("na")));
    TEST_ASSERT_FLOAT_EQ(-0.05f, RBRGen4_parseReal("-0.05"), 0.0f);
    TEST_ASSERT_FLOAT_EQ(2.5f, RBRGen4_parseReal("2.5"), 0.0f);

    return true;
}

/* An integer is written whole at either end of int64_t. */
TEST_LOGGER4(appendInteger)
{
    const struct {
        int64_t value;
        const char *expected;
    } tests[] = {
        {0, " k=0"},
        {-1, " k=-1"},
        {10, " k=10"},
        {4294967296, " k=4294967296"},
        {INT64_MAX, " k=9223372036854775807"},
        {INT64_MIN, " k=-9223372036854775808"},
    };

    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i) {
        RBRGen4_beginCommand(conn);
        RBRGen4Error err = RBRGen4_appendInteger(conn, "k", tests[i].value);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].expected, (const char *) conn->environment.command);
        TEST_ASSERT_EQ((int32_t) strlen(tests[i].expected), conn->commandBufferLength, "%" PRIi32);
    }

    return true;
}

/* A real is written as printf()'s `%.9g` writes it, but for a number halfway
 * between two of nine digits: that one is rounded up. Either reads back as the
 * same float. */
TEST_LOGGER4(appendReal)
{
    const float values[] = {
        0.0f,
        1.0f,
        10.0f,
        100000000.0f,
        0.1f,
        10.1325006f,
        -250.000012e-6f,
        /* On either side of the change to an exponent. */
        0.0001f,
        0.000100000005f,
        999999936.0f,
        1e9f,
        /* Rounded up to the next power of ten. */
        1e-23f,
        /* The ends of the range, and of the denormals. */
        FLT_MAX,
        FLT_MIN,
        1.17549421e-38f,
        1.40129846e-45f,
        INFINITY,
    };

    for (size_t i = 0; i < 2 * sizeof(values) / sizeof(values[0]); ++i) {
        float value = i % 2 == 0 ? values[i / 2] : -values[i / 2];
        char expected[32];
        snprintf(expected, sizeof(expected), " k=%.9g", (double) value);

        RBRGen4_beginCommand(conn);
        RBRGen4Error err = RBRGen4_appendReal(conn, "k", value);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(expected, (const char *) conn->environment.command);
        TEST_ASSERT_EQ((int32_t) strlen(expected), conn->commandBufferLength, "%" PRIi32);
    }

    RBRGen4_beginCommand(conn);
    RBRGen4Error err = RBRGen4_appendReal(conn, "k", NAN);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ(" k=nan", (const char *) conn->environment.command);

    RBRGen4_beginCommand(conn);
    err = RBRGen4_appendReal(conn, "k", 1048576.125f);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ(" k=1048576.13", (const char *) conn->environment.command);

    return true;
}

/* A number which does not fit whole, its exponent included, is reported and
 * leaves a command which is not sent. */
TEST_LOGGER4(appendNumberTooLong)
{
    const RBRGen4Environment before = conn->environment;
    uint8_t commandBuffer[64];
    const int32_t capacity = (int32_t) sizeof(commandBuffer);
    int32_t integers = 0;
    int32_t reals = 0;

    TestIOBuffers_init(buffers, "", 0);
    RBRGen4Error err = RBRGen4_setCommandBuffer(conn, commandBuffer, capacity);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    /* With their terminator they need 24 and 19 bytes. */
    for (int32_t room = 1; room <= capacity; ++room) {
        conn->commandBufferLength = capacity - room;
        integers += RBRGen4_appendInteger(conn, "k", INT64_MIN) == RBRGEN4_COMMAND_TOO_LONG &&
                    RBRGen4_sendBuffer(conn) == RBRGEN4_COMMAND_TOO_LONG;
        conn->commandBufferLength = capacity - room;
        reals += RBRGen4_appendReal(conn, "k", -1.40129846e-45f) == RBRGEN4_COMMAND_TOO_LONG &&
                 RBRGen4_sendBuffer(conn) == RBRGEN4_COMMAND_TOO_LONG;
    }

    err = RBRGen4_setCommandBuffer(conn, before.command, before.commandCapacity);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(23, integers, "%" PRIi32);
    TEST_ASSERT_EQ(18, reals, "%" PRIi32);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/* A label or reference which is not set is reported as `null`. */
TEST_LOGGER4(copyNullable)
{
    RBRGen4Error err;

    RBRGen4Label label = "previous";
    err = RBRGen4_copyNullable(label, sizeof(label), "null");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", label);
    err = RBRGen4_copyNullable(label, sizeof(label), "m_descent");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("m_descent", label);

    RBRGen4ScheduleChannelReference reference = "previous";
    err = RBRGen4_copyNullable(reference, sizeof(reference), "null");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", reference);
    err = RBRGen4_copyNullable(reference, sizeof(reference), "ref.mean_f32(pressure_00)");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("ref.mean_f32(pressure_00)", reference);

    /* The longest: a schedule label of the longest length, the period, and
     * the longest channel reference. */
    const char *longest =
        "sch_reference_for_the_window_00.median_f32(conductivity_temperature_corr00)";
    TEST_ASSERT_EQ(RBRGEN4_SCHEDULE_CHANNEL_REFERENCE_MAX, (int) strlen(longest), "%d");
    err = RBRGen4_copyNullable(reference, sizeof(reference), longest);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ(longest, reference);

    return true;
}

/* A value too long for its field keeps what fits and is reported. */
TEST_LOGGER4(copyNullableTruncated)
{
    RBRGen4Error err;

    /* One character past the longest reference. */
    const char *tooLong =
        "sch_reference_for_the_window_000.median_f32(conductivity_temperature_corr00)";
    TEST_ASSERT_EQ(RBRGEN4_SCHEDULE_CHANNEL_REFERENCE_MAX + 1, (int) strlen(tooLong), "%d");
    RBRGen4ScheduleChannelReference reference;
    err = RBRGen4_copyNullable(reference, sizeof(reference), tooLong);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ(
        "sch_reference_for_the_window_000.median_f32(conductivity_temperature_corr00", reference);

    /* One character past the longest label. */
    RBRGen4Label label;
    err = RBRGen4_copyNullable(label, sizeof(label), "m_descent_message_label_of_32_ch");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("m_descent_message_label_of_32_c", label);

    return true;
}

/* The pool helper fills elements of any stride which starts with a label,
 * down to a bare label: a label too long for its entry keeps what fits, and it
 * and labels past the array's capacity are reported. */
TEST_LOGGER4(getPoolOfLabels)
{
    RBRGen4Label labels[2];
    int32_t len = -1;

    TestIOBuffers_init(buffers,
                       "subschedule count=2 maxcount=16 "
                       "list=s_1hz|ss_label_longer_than_31_characters" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err =
        RBRGen4_getPool(conn, "subschedule", (char *) labels, (int32_t) sizeof(labels[0]), 2, &len);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("subschedule" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(2, len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("s_1hz", labels[0]);
    TEST_ASSERT_STR_EQ("ss_label_longer_than_31_charact", labels[1]);

    TestIOBuffers_init(
        buffers,
        "subschedule count=3 maxcount=16 list=s_1hz|s_burst|s_wait" RESPONSE_TERMINATOR,
        0);
    err =
        RBRGen4_getPool(conn, "subschedule", (char *) labels, (int32_t) sizeof(labels[0]), 2, &len);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("s_1hz", labels[0]);
    TEST_ASSERT_STR_EQ("s_burst", labels[1]);

    return true;
}
