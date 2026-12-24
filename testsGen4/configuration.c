/*
 * Copyright (c) 2024 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file configuration.c
 *
 * \brief Tests for instrument configuration commands.
 */

#include <math.h>
#include "tests.h"
#include "RBRGen4Configuration.h"

/** \brief Room for the pools and lists the fixtures report. */
#define POOL_SIZE 16

static bool test_calibration(RBRGen4Calibration *expected, RBRGen4Calibration *actual)
{
    TEST_ASSERT_STR_EQ(expected->label, actual->label);
    TEST_ASSERT_STR_EQ(expected->equation, actual->equation);
    TEST_ASSERT_EQ(expected->dateTime, actual->dateTime, "%" PRIi64);
    TEST_ASSERT_FLOAT_EQ(expected->userOffset, actual->userOffset, 1e-6f);
    TEST_ASSERT_FLOAT_EQ(expected->userSlope, actual->userSlope, 1e-6f);
    TEST_ASSERT_EQ(expected->aCount, actual->aCount, "%" PRIi32);
    for (int32_t a = 0; a < expected->aCount; ++a) {
        TEST_ASSERT_FLOAT_EQ(expected->a[a], actual->a[a], 1e-12f);
    }
    TEST_ASSERT_EQ(expected->bCount, actual->bCount, "%" PRIi32);
    for (int32_t b = 0; b < expected->bCount; ++b) {
        TEST_ASSERT_FLOAT_EQ(expected->b[b], actual->b[b], 1e-12f);
    }
    TEST_ASSERT_EQ(expected->mCount, actual->mCount, "%" PRIi32);
    for (int32_t m = 0; m < expected->mCount; ++m) {
        TEST_ASSERT_STR_EQ(expected->m[m], actual->m[m]);
    }

    return true;
}

TEST_LOGGER4(calibration)
{
    RBRGen4Calibration expected = {
        .label = "temperature_00",
        .equation = "temperature",
        .dateTime = 1513619405000LL,
        .userOffset = 0.0f,
        .userSlope = 1.0f,
        .aCount = 4,
        .a =
            {
                3.50000011e-003f,
                -250.000012e-006f,
                2.70000010e-006f,
                23.0000001e-009f,
            },
        .bCount = 0,
        .mCount = 0,
    };
    RBRGen4Calibration actual = {
        .label = "temperature_00",
    };

    TestIOBuffers_init(
        buffers,
        "calibration temperature_00 equation=temperature "
        "datetime=20171218175005 offset=0 slope=1 a0=3.50000011e-003 "
        "a1=-250.000012e-006 a2=2.70000010e-006 a3=23.0000001e-009" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_getCalibration(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("calibration temperature_00" COMMAND_TERMINATOR, buffers->writeBuffer);

    return test_calibration(&expected, &actual);
}

/* The date of a channel which has never been calibrated is the earliest one. */
TEST_LOGGER4(calibrationCrossChannel)
{
    RBRGen4Calibration expected = {
        .label = "depth_00",
        .equation = "depth",
        .dateTime = RBRGEN4_DATETIME_MIN,
        .userOffset = 0.0f,
        .userSlope = 1.0f,
        .aCount = 0,
        .bCount = 0,
        .mCount = 2,
        .m = {"pressure_00", "param_atmosphere"},
    };
    RBRGen4Calibration actual = {
        .label = "depth_00",
    };

    TestIOBuffers_init(buffers,
                       "calibration depth_00 equation=depth datetime=20000101000000 "
                       "offset=0 slope=1 m0=pressure_00 m1=param_atmosphere" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getCalibration(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("calibration depth_00" COMMAND_TERMINATOR, buffers->writeBuffer);

    return test_calibration(&expected, &actual);
}

/* A reference which is not set reads as empty, and counts only when one which
 * is set follows it. */
TEST_LOGGER4(calibrationUnusedReference)
{
    RBRGen4Calibration actual = {
        .label = "temperature_00",
    };

    TestIOBuffers_init(buffers, "calibration temperature_00 m0=none" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_getCalibration(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, actual.mCount, "%" PRIi32);

    TestIOBuffers_init(buffers,
                       "calibration temperature_00 m0=none m1=pressure_00 "
                       "m2=none" RESPONSE_TERMINATOR,
                       0);
    err = RBRGen4_getCalibration(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, actual.mCount, "%" PRIi32);
    TEST_ASSERT_STR_EQ("", actual.m[0]);
    TEST_ASSERT_STR_EQ("pressure_00", actual.m[1]);

    return true;
}

TEST_LOGGER4(calibrationEmptyGroup)
{
    RBRGen4Calibration actual = {
        .label = "temperature_00",
    };

    TestIOBuffers_init(buffers, "calibration temperature_00" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getCalibration(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ((RBRGen4DateTime) RBRGEN4_NOT_SET, actual.dateTime, "%" PRIi64);
    TEST_ASSERT_EQ(0, actual.aCount, "%" PRIi32);
    TEST_ASSERT_EQ(0, actual.bCount, "%" PRIi32);
    TEST_ASSERT_EQ(0, actual.mCount, "%" PRIi32);

    return true;
}

/* A date the library cannot represent is reported, as the clock's is. */
TEST_LOGGER4(calibrationInvalidDate)
{
    static const char *const replies[] = {
        "calibration temperature_00 datetime=19991231235959" RESPONSE_TERMINATOR,
        "calibration temperature_00 datetime=20241301000000" RESPONSE_TERMINATOR,
        "calibration temperature_00 datetime=na" RESPONSE_TERMINATOR,
    };

    for (size_t i = 0; i < sizeof(replies) / sizeof(replies[0]); ++i) {
        RBRGen4Calibration actual = {
            .label = "temperature_00",
        };
        TestIOBuffers_init(buffers, replies[i], 0);
        RBRGen4Error err = RBRGen4_getCalibration(conn, &actual);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    }

    return true;
}

/* A command sets one group's coefficients, or neither's, and never the
 * read-only equation and `m` references. */
TEST_LOGGER4(calibrationSet)
{
    const RBRGen4Calibration calibration = {
        .label = "conductivity_00",
        .equation = "conductivity",
        .dateTime = 1704110400000LL,
        .userOffset = 0.5f,
        .userSlope = 1.0f,
        .aCount = 4,
        .a =
            {
                3.50000011e-003f,
                -250.000012e-006f,
                2.70000010e-006f,
                23.0000001e-009f,
            },
        .bCount = 2,
        .b = {0.25f, 5.0f},
        .mCount = 3,
        .m = {"temperature_00", "", "param_atmosphere"},
    };
    const struct {
        RBRGen4CalibrationGroup group;
        const char *command;
    } tests[] = {
        {
            .group = RBRGEN4_CALIBRATION_GROUP_NONE,
            .command = "calibration conductivity_00 datetime=20240101120000 offset=0.5 "
                       "slope=1" COMMAND_TERMINATOR,
        },
        {
            .group = RBRGEN4_CALIBRATION_GROUP_A,
            .command = "calibration conductivity_00 datetime=20240101120000 offset=0.5 slope=1"
                       " a0=0.00350000011 a1=-0.000250000012 a2=2.7000001e-06"
                       " a3=2.30000001e-08" COMMAND_TERMINATOR,
        },
        {
            .group = RBRGEN4_CALIBRATION_GROUP_B,
            .command = "calibration conductivity_00 datetime=20240101120000 offset=0.5 slope=1"
                       " b0=0.25 b1=5" COMMAND_TERMINATOR,
        },
    };

    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i) {
        TestIOBuffers_init(
            buffers, "calibration conductivity_00 offset=0.5 slope=1" RESPONSE_TERMINATOR, 0);
        RBRGen4Error err = RBRGen4_setCalibration(conn, &calibration, tests[i].group);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
    }

    return true;
}

/* A date which is not set is left out, for the instrument to stamp; every
 * other one is in the range of an instrument date or is refused. */
TEST_LOGGER4(calibrationSetDate)
{
    const struct {
        RBRGen4DateTime dateTime;
        const char *command;
    } tests[] = {
        {RBRGEN4_NOT_SET, "calibration temperature_00 offset=0 slope=1 a0=2" COMMAND_TERMINATOR},
        {RBRGEN4_DATETIME_MIN,
         "calibration temperature_00 datetime=20000101000000 offset=0 slope=1"
         " a0=2" COMMAND_TERMINATOR},
        {RBRGEN4_DATETIME_MAX,
         "calibration temperature_00 datetime=20991231235959 offset=0 slope=1"
         " a0=2" COMMAND_TERMINATOR},
        {0, NULL},
        {-2, NULL},
        {RBRGEN4_DATETIME_MIN - 1, NULL},
        {RBRGEN4_DATETIME_MAX + 1, NULL},
        /* The digits themselves are not a date. */
        {20240101120000LL, NULL},
    };

    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i) {
        const RBRGen4Calibration calibration = {
            .label = "temperature_00",
            .dateTime = tests[i].dateTime,
            .userSlope = 1.0f,
            .aCount = 1,
            .a = {2.0f},
        };
        const bool sent = tests[i].command != NULL;
        TestIOBuffers_init(
            buffers, sent ? "calibration temperature_00 a0=2" RESPONSE_TERMINATOR : "", 0);
        RBRGen4Error err = RBRGen4_setCalibration(conn, &calibration, RBRGEN4_CALIBRATION_GROUP_A);
        TEST_ASSERT_ENUM_EQ(
            sent ? RBRGEN4_SUCCESS : RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(sent ? tests[i].command : "", buffers->writeBuffer);
    }

    return true;
}

/* A calibration read back is written back unchanged, its date included. */
TEST_LOGGER4(calibrationRoundTrip)
{
    RBRGen4Calibration calibration = {
        .label = "temperature_00",
    };

    TestIOBuffers_init(buffers,
                       "calibration temperature_00 equation=linear datetime=20171218175005 "
                       "offset=0 slope=1 a0=2 a1=3 m0=none" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_getCalibration(conn, &calibration);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    TestIOBuffers_init(buffers, "calibration temperature_00" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_setCalibration(conn, &calibration, RBRGEN4_CALIBRATION_GROUP_A);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("calibration temperature_00 datetime=20171218175005 offset=0 slope=1"
                       " a0=2 a1=3" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

/* An unknown group is refused, and so is a count out of range of the group
 * sent; the other counts are not read. */
TEST_LOGGER4(calibrationSetInvalidGroup)
{
    const struct {
        RBRGen4CalibrationGroup group;
        int32_t aCount;
        int32_t bCount;
        RBRGen4Error expected;
    } tests[] = {
        {RBRGEN4_CALIBRATION_GROUP_COUNT, 0, 0, RBRGEN4_INVALID_PARAMETER_VALUE},
        {RBRGEN4_CALIBRATION_GROUP_A,
         RBRGEN4_CALIBRATION_COEFFICIENT_MAX + 1,
         0,
         RBRGEN4_INVALID_PARAMETER_VALUE},
        {RBRGEN4_CALIBRATION_GROUP_A, -1, 0, RBRGEN4_INVALID_PARAMETER_VALUE},
        {RBRGEN4_CALIBRATION_GROUP_B,
         0,
         RBRGEN4_CALIBRATION_COEFFICIENT_MAX + 1,
         RBRGEN4_INVALID_PARAMETER_VALUE},
        {RBRGEN4_CALIBRATION_GROUP_B, 0, -1, RBRGEN4_INVALID_PARAMETER_VALUE},
        {RBRGEN4_CALIBRATION_GROUP_A, 0, -1, RBRGEN4_SUCCESS},
        {RBRGEN4_CALIBRATION_GROUP_B, -1, 0, RBRGEN4_SUCCESS},
        {RBRGEN4_CALIBRATION_GROUP_NONE, -1, -1, RBRGEN4_SUCCESS},
    };

    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i) {
        const RBRGen4Calibration calibration = {
            .label = "temperature_00",
            .dateTime = RBRGEN4_NOT_SET,
            .userSlope = 1.0f,
            .aCount = tests[i].aCount,
            .bCount = tests[i].bCount,
            .mCount = -1,
        };
        const bool sent = tests[i].expected == RBRGEN4_SUCCESS;
        TestIOBuffers_init(
            buffers, sent ? "calibration temperature_00 slope=1" RESPONSE_TERMINATOR : "", 0);
        RBRGen4Error err = RBRGen4_setCalibration(conn, &calibration, tests[i].group);
        TEST_ASSERT_ENUM_EQ(tests[i].expected, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(sent ? "calibration temperature_00 offset=0 slope=1" COMMAND_TERMINATOR
                                : "",
                           buffers->writeBuffer);
    }

    return true;
}

/* A coefficient is sent as printf()'s `%.9g` writes it, whatever its size: nine
 * significant digits, trailing zeros dropped, and an
 * exponent below 0.0001 and from 1e9. */
TEST_LOGGER4(calibrationSetNumberForms)
{
    RBRGen4Calibration calibration = {
        .label = "temperature_00",
        .dateTime = RBRGEN4_NOT_SET,
        .userOffset = -0.0f,
        .userSlope = 1.0f,
        .aCount = 5,
        .a = {3.40282347e+38f, 1.17549435e-38f, 1.40129846e-45f, -1048576.25f, 1048576.5f},
        .bCount = 3,
        .b = {INFINITY, -INFINITY, 100.0f},
    };

    TestIOBuffers_init(buffers, "calibration temperature_00" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_setCalibration(conn, &calibration, RBRGEN4_CALIBRATION_GROUP_A);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("calibration temperature_00 offset=-0 slope=1"
                       " a0=3.40282347e+38 a1=1.17549435e-38 a2=1.40129846e-45"
                       " a3=-1048576.25 a4=1048576.5" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    TestIOBuffers_init(buffers, "calibration temperature_00" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_setCalibration(conn, &calibration, RBRGEN4_CALIBRATION_GROUP_B);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("calibration temperature_00 offset=-0 slope=1"
                       " b0=inf b1=-inf b2=100" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    calibration = (RBRGen4Calibration) {
        .label = "temperature_00",
        .dateTime = 1787572800000LL,
        .aCount = 6,
        .a = {123456792.0f, 999999936.0f, 1e9f, 0.0001f, 0.000100000005f, 0.1f},
    };
    TestIOBuffers_init(buffers, "calibration temperature_00" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_setCalibration(conn, &calibration, RBRGEN4_CALIBRATION_GROUP_A);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("calibration temperature_00 datetime=20260824120000 offset=0 slope=0"
                       " a0=123456792 a1=999999936 a2=1e+09 a3=9.99999975e-05"
                       " a4=0.000100000005 a5=0.100000001" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

static RBRGen4Error getCalibrationLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Calibration calibration = {0};
    TEST_COPY_LABEL(calibration.label, label);
    return RBRGen4_getCalibration(conn, &calibration);
}

static RBRGen4Error setCalibrationLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Calibration calibration = {.dateTime = RBRGEN4_NOT_SET};
    TEST_COPY_LABEL(calibration.label, label);
    return RBRGen4_setCalibration(conn, &calibration, RBRGEN4_CALIBRATION_GROUP_NONE);
}

/* The channel label, which a carriage return, a line feed, a space or a `/`
 * would split or redirect, is checked before the command. */
TEST_LOGGER4(calibrationRefusesNonLabels)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, getCalibrationLabel));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, setCalibrationLabel));
    TEST_ASSERT(TestLabel_acceptsValid(conn, buffers, getCalibrationLabel, "calibration"));

    return true;
}

TEST_LOGGER4(settings)
{
    RBRGen4Settings expected = {
        .prompt = RBRGEN4_SETTINGS_STATE_ON,
        .confirmation = RBRGEN4_SETTINGS_STATE_ON,
        .busyIndicator = RBRGEN4_SETTINGS_STATE_ON,
        .pollPowerOffDelay = 8000,
    };
    RBRGen4Settings actual;

    TestIOBuffers_init(buffers,
                       "settings prompt=on confirmation=on busyindicator=on "
                       "pollpoweroffdelay=8000" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSettings(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("settings" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_ENUM_EQ(expected.prompt, actual.prompt, RBRGen4SettingsState);
    TEST_ASSERT_ENUM_EQ(expected.confirmation, actual.confirmation, RBRGen4SettingsState);
    TEST_ASSERT_ENUM_EQ(expected.busyIndicator, actual.busyIndicator, RBRGen4SettingsState);
    TEST_ASSERT_EQ(expected.pollPowerOffDelay, actual.pollPowerOffDelay, "%" PRIi32);

    return true;
}

TEST_LOGGER4(settingsSet)
{
    RBRGen4Settings settings = {
        .prompt = RBRGEN4_SETTINGS_STATE_ON,
        .confirmation = RBRGEN4_SETTINGS_STATE_ON,
        .busyIndicator = RBRGEN4_SETTINGS_STATE_ON,
        .pollPowerOffDelay = 9000,
    };

    TestIOBuffers_init(buffers,
                       "settings prompt=on confirmation=on busyindicator=on "
                       "pollpoweroffdelay=9000" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_setSettings(conn, &settings);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("settings prompt=on confirmation=on busyindicator=on "
                       "pollpoweroffdelay=9000" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(settingsSetConfirmationOff)
{
    RBRGen4Settings settings = {
        .prompt = RBRGEN4_SETTINGS_STATE_ON,
        .confirmation = RBRGEN4_SETTINGS_STATE_OFF,
        .busyIndicator = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
        .pollPowerOffDelay = 8000,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setSettings(conn, &settings);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ(
        "settings prompt=on confirmation=off pollpoweroffdelay=8000" COMMAND_TERMINATOR,
        buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(settingsSetInvalidPollPowerOffDelay)
{
    RBRGen4Settings settings = {
        .prompt = RBRGEN4_SETTINGS_STATE_ON,
        .confirmation = RBRGEN4_SETTINGS_STATE_ON,
        .busyIndicator = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
        .pollPowerOffDelay = -1,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setSettings(conn, &settings);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);

    return true;
}

TEST_LOGGER4(settingsWithoutPrompt)
{
    RBRGen4Settings actual;

    TestIOBuffers_init(
        buffers, "settings confirmation=on pollpoweroffdelay=8000" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSettings(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SETTINGS_STATE_UNAVAILABLE, actual.prompt, RBRGen4SettingsState);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SETTINGS_STATE_ON, actual.confirmation, RBRGen4SettingsState);
    TEST_ASSERT_EQ(8000, actual.pollPowerOffDelay, "%" PRIi32);

    return true;
}

TEST_LOGGER4(settingsWithoutConfirmation)
{
    RBRGen4Settings actual;

    TestIOBuffers_init(buffers, "settings prompt=on pollpoweroffdelay=8000" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSettings(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SETTINGS_STATE_ON, actual.prompt, RBRGen4SettingsState);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_SETTINGS_STATE_UNAVAILABLE, actual.confirmation, RBRGen4SettingsState);

    return true;
}

TEST_LOGGER4(settingsUnknownPrompt)
{
    RBRGen4Settings actual;

    TestIOBuffers_init(
        buffers,
        "settings prompt=maybe confirmation=on pollpoweroffdelay=8000" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_getSettings(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_SETTINGS_STATE, actual.prompt, RBRGen4SettingsState);

    return true;
}

TEST_LOGGER4(settingsFailed)
{
    RBRGen4Settings actual;

    TestIOBuffers_init(buffers, "ERR-105 command prohibited while logging" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSettings(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SETTINGS_STATE_UNAVAILABLE, actual.prompt, RBRGen4SettingsState);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_SETTINGS_STATE_UNAVAILABLE, actual.confirmation, RBRGen4SettingsState);

    return true;
}

TEST_LOGGER4(settingsSetWithoutPrompt)
{
    RBRGen4Settings settings = {
        .prompt = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
        .confirmation = RBRGEN4_SETTINGS_STATE_ON,
        .busyIndicator = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
        .pollPowerOffDelay = 9000,
    };

    TestIOBuffers_init(
        buffers, "settings confirmation=on pollpoweroffdelay=9000" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_setSettings(conn, &settings);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("settings confirmation=on pollpoweroffdelay=9000" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(settingsSetWithoutPromptOrConfirmation)
{
    RBRGen4Settings settings = {
        .prompt = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
        .confirmation = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
        .busyIndicator = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
        .pollPowerOffDelay = 9000,
    };

    TestIOBuffers_init(buffers, "settings pollpoweroffdelay=9000" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_setSettings(conn, &settings);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("settings pollpoweroffdelay=9000" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(settingsSetConfirmationOffWithoutPrompt)
{
    RBRGen4Settings settings = {
        .prompt = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
        .confirmation = RBRGEN4_SETTINGS_STATE_OFF,
        .busyIndicator = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
        .pollPowerOffDelay = 8000,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setSettings(conn, &settings);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("settings confirmation=off pollpoweroffdelay=8000" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(settingsSetUnknownConfirmation)
{
    RBRGen4Settings settings = {
        .prompt = RBRGEN4_SETTINGS_STATE_ON,
        .confirmation = RBRGEN4_UNKNOWN_SETTINGS_STATE,
        .busyIndicator = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
        .pollPowerOffDelay = 8000,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setSettings(conn, &settings);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);

    return true;
}

TEST_LOGGER4(settingsSetPromptCount)
{
    RBRGen4Settings settings = {
        .prompt = RBRGEN4_SETTINGS_STATE_COUNT,
        .confirmation = RBRGEN4_SETTINGS_STATE_ON,
        .busyIndicator = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
        .pollPowerOffDelay = 8000,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setSettings(conn, &settings);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);

    return true;
}

TEST_LOGGER4(settingsSetUnknownPrompt)
{
    RBRGen4Settings settings = {
        .prompt = RBRGEN4_UNKNOWN_SETTINGS_STATE,
        .confirmation = RBRGEN4_SETTINGS_STATE_ON,
        .busyIndicator = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
        .pollPowerOffDelay = 8000,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setSettings(conn, &settings);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);

    return true;
}

/* Every state of the busy indicator is sent as it is: `off` too, and one not
 * available is left out. */
TEST_LOGGER4(settingsSetBusyIndicator)
{
    const struct {
        RBRGen4SettingsState state;
        const char *command;
    } cases[] = {
        {RBRGEN4_SETTINGS_STATE_OFF, "settings busyindicator=off pollpoweroffdelay=8000"},
        {RBRGEN4_SETTINGS_STATE_ON, "settings busyindicator=on pollpoweroffdelay=8000"},
        {RBRGEN4_SETTINGS_STATE_UNAVAILABLE, "settings pollpoweroffdelay=8000"},
    };

    for (int32_t i = 0; i < 3; ++i) {
        RBRGen4Settings settings = {
            .prompt = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
            .confirmation = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
            .busyIndicator = cases[i].state,
            .pollPowerOffDelay = 8000,
        };
        char response[128];
        char command[128];
        snprintf(response, sizeof(response), "%s" RESPONSE_TERMINATOR, cases[i].command);
        snprintf(command, sizeof(command), "%s" COMMAND_TERMINATOR, cases[i].command);

        TestIOBuffers_init(buffers, response, 0);
        RBRGen4Error err = RBRGen4_setSettings(conn, &settings);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(command, buffers->writeBuffer);
    }

    return true;
}

/* An instrument which turns the indicator on may already send its lines
 * before the reply to the command which did. */
TEST_LOGGER4(settingsSetBusyIndicatorAnswersBusy)
{
    RBRGen4Settings settings = {
        .prompt = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
        .confirmation = RBRGEN4_SETTINGS_STATE_UNAVAILABLE,
        .busyIndicator = RBRGEN4_SETTINGS_STATE_ON,
        .pollPowerOffDelay = 8000,
    };

    TestIOBuffers_init(buffers,
                       "." RESPONSE_TERMINATOR
                       "settings busyindicator=on pollpoweroffdelay=8000" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_setSettings(conn, &settings);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    return true;
}

TEST_LOGGER4(settingsSetInvalidBusyIndicator)
{
    const RBRGen4SettingsState states[] = {
        RBRGEN4_SETTINGS_STATE_COUNT,
        RBRGEN4_UNKNOWN_SETTINGS_STATE,
    };

    for (int32_t i = 0; i < 2; ++i) {
        RBRGen4Settings settings = {
            .prompt = RBRGEN4_SETTINGS_STATE_ON,
            .confirmation = RBRGEN4_SETTINGS_STATE_ON,
            .busyIndicator = states[i],
            .pollPowerOffDelay = 8000,
        };

        TestIOBuffers_init(buffers, "", 0);
        RBRGen4Error err = RBRGen4_setSettings(conn, &settings);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("", buffers->writeBuffer);
    }

    return true;
}

/* An instrument which does not report the indicator, and one which reports a
 * state the library does not know. */
TEST_LOGGER4(settingsBusyIndicatorNotKnown)
{
    RBRGen4Settings actual;

    TestIOBuffers_init(
        buffers,
        "settings prompt=on confirmation=on pollpoweroffdelay=8000" RESPONSE_TERMINATOR,
        0);
    RBRGen4Error err = RBRGen4_getSettings(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_SETTINGS_STATE_UNAVAILABLE, actual.busyIndicator, RBRGen4SettingsState);

    TestIOBuffers_init(
        buffers, "settings busyindicator=maybe pollpoweroffdelay=8000" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_getSettings(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_SETTINGS_STATE, actual.busyIndicator, RBRGen4SettingsState);

    return true;
}

static bool test_castDetectionSettings(const RBRGen4CastDetectionSettings *expected,
                                       const RBRGen4CastDetectionSettings *actual)
{
    TEST_ASSERT_STR_EQ(expected->presReference, actual->presReference);
    TEST_ASSERT_STR_EQ(expected->condReference, actual->condReference);
    TEST_ASSERT_EQ(isnan(expected->presThreshold) != 0, isnan(actual->presThreshold) != 0, "%d");
    if (!isnan(expected->presThreshold)) {
        TEST_ASSERT_FLOAT_EQ(expected->presThreshold, actual->presThreshold, 0.0f);
    }
    TEST_ASSERT_EQ(isnan(expected->condThreshold) != 0, isnan(actual->condThreshold) != 0, "%d");
    if (!isnan(expected->condThreshold)) {
        TEST_ASSERT_FLOAT_EQ(expected->condThreshold, actual->condThreshold, 0.0f);
    }
    TEST_ASSERT_EQ(expected->refPeriod, actual->refPeriod, "%" PRIi32);

    return true;
}

typedef struct CastDetectionSettingsTest {
    const char *response;
    RBRGen4CastDetectionSettings expected;
    /** \brief What writing the settings back sends. */
    const char *command;
} CastDetectionSettingsTest;

/* Settings read back are written back unchanged: a reference which is cleared
 * as `null`, and a parameter which is not reported, or not set, not at all. */
TEST_LOGGER4(castDetectionSettings)
{
    const CastDetectionSettingsTest tests[] = {
        {
            .response = "settings castdetection presreference=pressure_00 presthreshold=3.0 "
                        "condreference=conductivity_00 condthreshold=0.05 "
                        "refperiod=1000" RESPONSE_TERMINATOR,
            .expected =
                {
                    .presReference = "pressure_00",
                    .condReference = "conductivity_00",
                    .presThreshold = 3.0f,
                    .condThreshold = 0.05f,
                    .refPeriod = 1000,
                },
            .command = "settings castdetection presreference=pressure_00 presthreshold=3 "
                       "condreference=conductivity_00 condthreshold=0.0500000007 "
                       "refperiod=1000" COMMAND_TERMINATOR,
        },
        /* The defaults. */
        {
            .response = "settings castdetection presreference=null presthreshold=3.0 "
                        "condreference=null condthreshold=0.05 "
                        "refperiod=1000" RESPONSE_TERMINATOR,
            .expected =
                {
                    .presThreshold = 3.0f,
                    .condThreshold = 0.05f,
                    .refPeriod = 1000,
                },
            .command = "settings castdetection presreference=null presthreshold=3 "
                       "condreference=null condthreshold=0.0500000007 "
                       "refperiod=1000" COMMAND_TERMINATOR,
        },
        {
            .response = "settings castdetection presreference=pressure_00" RESPONSE_TERMINATOR,
            .expected =
                {
                    .presReference = "pressure_00",
                    .presThreshold = NAN,
                    .condThreshold = NAN,
                    .refPeriod = RBRGEN4_NOT_SET,
                },
            .command = "settings castdetection presreference=pressure_00 "
                       "condreference=null" COMMAND_TERMINATOR,
        },
        {
            .response = "settings castdetection presreference=pressure_00 presthreshold=na "
                        "condthreshold=na refperiod=na" RESPONSE_TERMINATOR,
            .expected =
                {
                    .presReference = "pressure_00",
                    .presThreshold = NAN,
                    .condThreshold = NAN,
                    .refPeriod = RBRGEN4_NOT_SET,
                },
            .command = "settings castdetection presreference=pressure_00 "
                       "condreference=null" COMMAND_TERMINATOR,
        },
    };

    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i) {
        RBRGen4CastDetectionSettings actual;
        memset(&actual, 0x5A, sizeof(actual));

        TestIOBuffers_init(buffers, tests[i].response, 0);
        RBRGen4Error err = RBRGen4_getCastDetectionSettings(conn, &actual);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("settings castdetection" COMMAND_TERMINATOR, buffers->writeBuffer);
        if (!test_castDetectionSettings(&tests[i].expected, &actual)) {
            return false;
        }

        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_setCastDetectionSettings(conn, &actual);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
    }

    return true;
}

/* A reference too long for a label is reported, and the rest is still read. */
TEST_LOGGER4(castDetectionSettingsTruncated)
{
    const RBRGen4CastDetectionSettings expected = {
        .presReference = "abcdefghijklmnopqrstuvwxyz01234",
        .condReference = "conductivity_00",
        .presThreshold = 0.5f,
        .condThreshold = 0.25f,
        .refPeriod = 500,
    };
    RBRGen4CastDetectionSettings actual;

    TestIOBuffers_init(buffers,
                       "settings castdetection presreference=abcdefghijklmnopqrstuvwxyz012345 "
                       "presthreshold=0.5 condreference=conductivity_00 condthreshold=0.25 "
                       "refperiod=500" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_getCastDetectionSettings(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);

    return test_castDetectionSettings(&expected, &actual);
}

/* A late reply to `settings`, whose path is shorter, is skipped, and the
 * instrument's refusals are reported. */
TEST_LOGGER4(castDetectionSettingsReplies)
{
    RBRGen4CastDetectionSettings actual;

    TestIOBuffers_init(buffers,
                       "settings prompt=on confirmation=on" RESPONSE_TERMINATOR
                       "settings castdetection presreference=pressure_00" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_getCastDetectionSettings(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("pressure_00", actual.presReference);

    TestIOBuffers_init(buffers, "ERR-105 command prohibited while logging" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_setCastDetectionSettings(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);

    return true;
}

static RBRGen4Error setCastDetectionPresReference(RBRGen4 *conn, const char *reference)
{
    RBRGen4CastDetectionSettings settings = {.presThreshold = NAN, .condThreshold = NAN};
    TEST_COPY_LABEL(settings.presReference, reference);
    return RBRGen4_setCastDetectionSettings(conn, &settings);
}

static RBRGen4Error setCastDetectionCondReference(RBRGen4 *conn, const char *reference)
{
    RBRGen4CastDetectionSettings settings = {.presThreshold = NAN, .condThreshold = NAN};
    TEST_COPY_LABEL(settings.condReference, reference);
    return RBRGen4_setCastDetectionSettings(conn, &settings);
}

/* Each reference is checked before the command, which a space, a carriage
 * return or a line feed would split. */
TEST_LOGGER4(castDetectionSettingsRefusesNonTokens)
{
    TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, setCastDetectionPresReference));
    TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, setCastDetectionCondReference));

    return true;
}

TEST_LOGGER4(parameters)
{
    RBRGen4Parameters expected = {
        .specCondTempCo = 0.0191f,
        .altitude = 0.0f,
        .temperature = 15.0f,
        .pressure = 10.1325006f,
        .atmosphere = 10.1325006f,
        .density = 1.0260210f,
        .salinity = 35.0f,
        .avgSoundSpeed = 1506.8f,
    };
    RBRGen4Parameters actual;

    TestIOBuffers_init(
        buffers,
        "parameters altitude=0.0000 atmosphere=10.1325006 "
        "avgsoundspeed=1506.8000 density=1.0260210 pressure=10.1325006 "
        "salinity=35.0000 speccondtempco=0.0191 temperature=15.0000" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_getParameters(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("parameters" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_FLOAT_EQ(expected.altitude, actual.altitude, 1e-9f);
    TEST_ASSERT_FLOAT_EQ(expected.atmosphere, actual.atmosphere, 1e-6f);
    TEST_ASSERT_FLOAT_EQ(expected.avgSoundSpeed, actual.avgSoundSpeed, 1e-3f);
    TEST_ASSERT_FLOAT_EQ(expected.density, actual.density, 1e-7f);
    TEST_ASSERT_FLOAT_EQ(expected.pressure, actual.pressure, 1e-6f);
    TEST_ASSERT_FLOAT_EQ(expected.salinity, actual.salinity, 1e-4f);
    TEST_ASSERT_FLOAT_EQ(expected.specCondTempCo, actual.specCondTempCo, 1e-7f);
    TEST_ASSERT_FLOAT_EQ(expected.temperature, actual.temperature, 1e-4f);

    return true;
}

TEST_LOGGER4(parametersSet)
{
    RBRGen4Parameters parameters = {
        .specCondTempCo = 0.0191f,
        .altitude = 0.0f,
        .temperature = 15.0f,
        .pressure = 10.1325006f,
        .atmosphere = 10.1325006f,
        .density = 1.0260210f,
        .salinity = 35.0f,
        .avgSoundSpeed = 1506.8f,
    };

    TestIOBuffers_init(
        buffers,
        "parameters altitude=0.0000 atmosphere=10.1325006 "
        "avgsoundspeed=1506.8000 density=1.0260210 pressure=10.1325006 "
        "salinity=35.0000 speccondtempco=0.0191 temperature=15.0000" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_setParameters(conn, &parameters);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("parameters altitude=0 atmosphere=10.1325006 "
                       "avgsoundspeed=1506.80005 density=1.026021 pressure=10.1325006 "
                       "salinity=35 speccondtempco=0.0190999992 temperature=15" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

static bool test_channel(RBRGen4Channel *expected, RBRGen4Channel *actual)
{
    TEST_ASSERT_STR_EQ(expected->label, actual->label);
    TEST_ASSERT_STR_EQ(expected->type, actual->type);
    TEST_ASSERT_EQ(expected->settlingTime, actual->settlingTime, "%" PRIi32);
    TEST_ASSERT_EQ(expected->measuringTime, actual->measuringTime, "%" PRIi32);
    TEST_ASSERT_EQ(expected->readOutTime, actual->readOutTime, "%" PRIi32);
    TEST_ASSERT_STR_EQ(expected->userUnits, actual->userUnits);
    TEST_ASSERT_ENUM_EQ(expected->nature, actual->nature, RBRGen4ChannelNature);
    TEST_ASSERT_ENUM_EQ(expected->derived, actual->derived, bool);

    return true;
}

TEST_LOGGER4(channellist)
{
    const char *expected[] = {
        "temperature_00",
        "pressure_00",
        "seapressure_00",
        "depth_00",
    };
    RBRGEN4_CHANNEL_POOL_DECL(actual, TESTS_CHANNEL_MAX);

    TestIOBuffers_init(
        buffers,
        "channel count=4 "
        "list=temperature_00|pressure_00|seapressure_00|depth_00" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_getChannelPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("channel" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(4, actual.len, "%" PRIi32);
    for (int32_t channel = 0; channel < actual.len; ++channel) {
        TEST_ASSERT_STR_EQ(expected[channel], actual.pool[channel].label);
    }

    return true;
}

TEST_LOGGER4(channellistTooSmall)
{
    RBRGEN4_CHANNEL_POOL_DECL(actual, 2);

    TestIOBuffers_init(
        buffers,
        "channel count=4 "
        "list=temperature_00|pressure_00|seapressure_00|depth_00" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_getChannelPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("temperature_00", actual.pool[0].label);
    TEST_ASSERT_STR_EQ("pressure_00", actual.pool[1].label);

    return true;
}

/* A pool without storage is refused before anything is sent: a NULL pool, or
 * a size that is zero or negative. */
TEST_LOGGER4(poolsRejectMissingStorage)
{
    RBRGen4Channel channels[1];
    RBRGen4Group groups[1];
    RBRGen4Config configs[1];
    RBRGen4Schedule schedules[1];
    RBRGen4Subschedule subschedules[1];
    RBRGen4Message messages[1];
    RBRGen4Notifier notifiers[1];
    const int32_t sizes[] = {1, 0, -1};
    RBRGen4Error err;

    for (int32_t i = 0; i < 3; ++i) {
        /* The first case pairs a valid size with a NULL pool. */
        bool noPool = i == 0;
        RBRGen4ChannelPool channelPool = {.size = sizes[i], .pool = noPool ? NULL : channels};
        RBRGen4GroupPool groupPool = {.size = sizes[i], .pool = noPool ? NULL : groups};
        RBRGen4ConfigPool configPool = {.size = sizes[i], .pool = noPool ? NULL : configs};
        RBRGen4SchedulePool schedulePool = {.size = sizes[i], .pool = noPool ? NULL : schedules};
        RBRGen4SubschedulePool subschedulePool = {
            .size = sizes[i],
            .pool = noPool ? NULL : subschedules,
        };
        RBRGen4MessagePool messagePool = {
            .size = sizes[i],
            .pool = noPool ? NULL : messages,
        };
        RBRGen4NotifierPool notifierPool = {
            .size = sizes[i],
            .pool = noPool ? NULL : notifiers,
        };

        TestIOBuffers_init(buffers, "", 0);
        err = RBRGen4_getChannelPool(conn, &channelPool);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        err = RBRGen4_getChannelPoolByNature(conn, RBRGEN4_CHANNEL_NATURE_SCIENTIFIC, &channelPool);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        err = RBRGen4_getGroupPool(conn, &groupPool);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        err = RBRGen4_getConfigPool(conn, &configPool);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        err = RBRGen4_getSchedulePool(conn, &schedulePool);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        err = RBRGen4_getSubschedulePool(conn, &subschedulePool);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        err = RBRGen4_getMessagePool(conn, &messagePool);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        err = RBRGen4_getNotifierPool(conn, &notifierPool);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("", buffers->writeBuffer);
    }

    return true;
}

/* A pool reports labels alone, so an entry says nothing of its object's
 * parameters: written as it is, it is refused with nothing sent, rather than
 * turning a schedule's storage off or stopping a sub-schedule's acquisitions.
 * Its getter must read it first. */
TEST_LOGGER4(poolEntriesAreRefusedBySetters)
{
    RBRGEN4_SCHEDULE_POOL_DECL(schedules, 2);
    RBRGEN4_SUBSCHEDULE_POOL_DECL(subschedules, 2);
    RBRGEN4_MESSAGE_POOL_DECL(messages, 2);
    RBRGEN4_NOTIFIER_POOL_DECL(notifiers, 2);
    RBRGen4Error err;

    TestIOBuffers_init(buffers, "schedule count=2 maxcount=8 list=a_1|a_2" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_getSchedulePool(conn, &schedules);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    TestIOBuffers_init(
        buffers, "subschedule count=2 maxcount=8 list=a_1|a_2" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_getSubschedulePool(conn, &subschedules);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    TestIOBuffers_init(buffers, "message count=2 maxcount=8 list=a_1|a_2" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_getMessagePool(conn, &messages);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    TestIOBuffers_init(buffers, "notifier count=2 maxcount=8 list=a_1|a_2" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_getNotifierPool(conn, &notifiers);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    TestIOBuffers_init(buffers, "", 0);
    for (int32_t i = 0; i < 2; ++i) {
        const char *label = i == 0 ? "a_1" : "a_2";
        TEST_ASSERT_STR_EQ(label, schedules.pool[i].label);
        TEST_ASSERT_STR_EQ(label, subschedules.pool[i].label);
        TEST_ASSERT_STR_EQ(label, messages.pool[i].label);
        TEST_ASSERT_STR_EQ(label, notifiers.pool[i].label);

        err = RBRGen4_setSchedule(conn, &schedules.pool[i], NULL, NULL, NULL);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        err = RBRGen4_setSubschedule(conn, &subschedules.pool[i], NULL, NULL);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        err = RBRGen4_setMessage(conn, &messages.pool[i]);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        err = RBRGen4_setNotifier(conn, &notifiers.pool[i]);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    }
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/* The entries a truncated pool kept are refused as well. */
TEST_LOGGER4(truncatedPoolEntriesAreRefusedBySetters)
{
    RBRGEN4_SCHEDULE_POOL_DECL(schedules, 1);

    TestIOBuffers_init(buffers, "schedule count=2 maxcount=8 list=a_1|a_2" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_getSchedulePool(conn, &schedules);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, schedules.len, "%" PRIi32);

    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_setSchedule(conn, &schedules.pool[0], NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/**
 * \brief Check that \a channel holds nothing but its label, and says so: what
 * the instrument has not reported reads as unknown, not as the first of its
 * values, a scientific float32 channel.
 */
static bool test_channelNotReported(const char *label, const RBRGen4Channel *channel)
{
    TEST_ASSERT_STR_EQ(label, channel->label);
    TEST_ASSERT_STR_EQ("", channel->type);
    TEST_ASSERT_STR_EQ("", channel->userUnits);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_CHANNEL_NATURE, channel->nature, RBRGen4ChannelNature);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_DATA_TYPE, channel->dataType, RBRGen4DataType);

    return true;
}

/* A channel pool reports labels alone, so its entries read as not reported
 * until RBRGen4_getChannel() reads them, those of a truncated pool included. */
TEST_LOGGER4(channelPoolEntriesAreNotReported)
{
    RBRGEN4_CHANNEL_POOL_DECL(channels, 2);

    TestIOBuffers_init(buffers, "channel count=2 list=a_1|a_2" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_getChannelPool(conn, &channels);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, channels.len, "%" PRIi32);
    TEST_ASSERT(test_channelNotReported("a_1", &channels.pool[0]));
    TEST_ASSERT(test_channelNotReported("a_2", &channels.pool[1]));

    TestIOBuffers_init(buffers, "channel system count=3 list=b_1|b_2|b_3" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_getChannelPoolByNature(conn, RBRGEN4_CHANNEL_NATURE_SYSTEM, &channels);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("channel system" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(2, channels.len, "%" PRIi32);
    TEST_ASSERT(test_channelNotReported("b_1", &channels.pool[0]));
    TEST_ASSERT(test_channelNotReported("b_2", &channels.pool[1]));

    return true;
}

/* A read which fails leaves the channel as not reported as well, whatever an
 * earlier read left. */
TEST_LOGGER4(channelReadFailureIsNotReported)
{
    RBRGen4Channel channel = {
        .label = "a_1",
        .type = "temp006",
        .userUnits = "C",
        .nature = RBRGEN4_CHANNEL_NATURE_SYSTEM,
        .dataType = RBRGEN4_DATA_TYPE_INT32,
    };

    TestIOBuffers_init(buffers, "ERR-117 'a_1' is not a known qualifier" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_getChannel(conn, &channel);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT(test_channelNotReported("a_1", &channel));

    return true;
}

/* A label or channel list given without storage is refused before anything
 * is sent; a NULL list still skips the labels. */
TEST_LOGGER4(labelListsRejectMissingStorage)
{
    RBRGen4Label labels[1];
    RBRGen4ChannelReference references[1];
    const int32_t sizes[] = {1, 0, -1};
    RBRGen4Error err;

    for (int32_t i = 0; i < 3; ++i) {
        /* The first case pairs a valid size with NULL storage. */
        RBRGen4LabelList list = {.size = sizes[i], .labels = i == 0 ? NULL : labels};
        RBRGen4ChannelReferenceList channelList = {
            .size = sizes[i],
            .references = i == 0 ? NULL : references,
        };
        RBRGen4Group group = {.label = "group1"};
        RBRGen4Config config = {.label = "config1"};
        RBRGen4Schedule schedule = {.label = "schedule1"};
        /* Each of the schedule's lists is checked, whichever others are given:
         * the group list, the sub-schedule list and the exit messages. */
        RBRGEN4_LABEL_LIST_DECL(goodList, 1);
        RBRGen4LabelList *const scheduleLists[][3] = {
            {&list, &goodList, NULL},
            {NULL, &list, NULL},
            {&goodList, NULL, &list},
        };
        RBRGen4Subschedule subschedule = {.label = "s_1hz"};
        /* The entry messages and the exit messages. */
        RBRGen4LabelList *const subscheduleLists[][2] = {
            {&list, &goodList},
            {&goodList, &list},
        };
        RBRGen4Message message = {.label = "valve_atm"};

        TestIOBuffers_init(buffers, "", 0);
        err = RBRGen4_getGroup(conn, &group, &channelList);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        err = RBRGen4_getConfig(conn, &config, &list);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        for (size_t j = 0; j < sizeof(scheduleLists) / sizeof(scheduleLists[0]); ++j) {
            err = RBRGen4_getSchedule(
                conn, &schedule, scheduleLists[j][0], scheduleLists[j][1], scheduleLists[j][2]);
            TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        }
        for (size_t j = 0; j < sizeof(subscheduleLists) / sizeof(subscheduleLists[0]); ++j) {
            err = RBRGen4_getSubschedule(
                conn, &subschedule, subscheduleLists[j][0], subscheduleLists[j][1]);
            TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        }
        err = RBRGen4_getMessage(conn, &message, &list);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("", buffers->writeBuffer);
    }

    return true;
}

TEST_LOGGER4(channellistExactFit)
{
    /* A pool the reported channels exactly fill is not truncated. */
    RBRGEN4_CHANNEL_POOL_DECL(actual, 4);

    TestIOBuffers_init(
        buffers,
        "channel count=4 "
        "list=temperature_00|pressure_00|seapressure_00|depth_00" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_getChannelPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(4, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("depth_00", actual.pool[3].label);

    return true;
}

TEST_LOGGER4(channellistRepeated)
{
    /* A repeated list replaces the pool rather than extending it. */
    RBRGEN4_CHANNEL_POOL_DECL(actual, TESTS_CHANNEL_MAX);

    TestIOBuffers_init(
        buffers, "channel count=1 list=temperature_00 list=pressure_00" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getChannelPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("pressure_00", actual.pool[0].label);

    return true;
}

TEST_LOGGER4(channellistScientific)
{
    RBRGEN4_CHANNEL_POOL_DECL(actual, TESTS_CHANNEL_MAX);

    TestIOBuffers_init(
        buffers,
        "channel scientific count=4 "
        "list=temperature_00|pressure_00|seapressure_00|depth_00" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err =
        RBRGen4_getChannelPoolByNature(conn, RBRGEN4_CHANNEL_NATURE_SCIENTIFIC, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("channel scientific" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(4, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("temperature_00", actual.pool[0].label);

    return true;
}

TEST_LOGGER4(channellistWithoutChannels)
{
    RBRGEN4_CHANNEL_POOL_DECL(actual, TESTS_CHANNEL_MAX);

    TestIOBuffers_init(buffers, "channel system count=0 list=none" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getChannelPoolByNature(conn, RBRGEN4_CHANNEL_NATURE_SYSTEM, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("channel system" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(0, actual.len, "%" PRIi32);

    return true;
}

TEST_LOGGER4(channelCount)
{
    int32_t count = -1;

    TestIOBuffers_init(buffers, "channel count=6" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getChannelCount(conn, &count);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("channel count" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(6, count, "%" PRIi32);

    return true;
}

TEST_LOGGER4(channelCountWithoutChannels)
{
    int32_t count = -1;

    TestIOBuffers_init(buffers, "channel count=0" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getChannelCount(conn, &count);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("channel count" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(0, count, "%" PRIi32);

    return true;
}

TEST_LOGGER4(channellistUnknownNature)
{
    RBRGEN4_CHANNEL_POOL_DECL(actual, TESTS_CHANNEL_MAX);

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err =
        RBRGen4_getChannelPoolByNature(conn, RBRGEN4_UNKNOWN_CHANNEL_NATURE, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);

    return true;
}

TEST_LOGGER4(channel)
{
    RBRGen4Channel expected = {
        .label = "temperature_00",
        .type = "temp006",
        .settlingTime = 100,
        .measuringTime = 13,
        .readOutTime = 1,
        .userUnits = "C",
        .nature = RBRGEN4_CHANNEL_NATURE_SCIENTIFIC,
        .derived = false,
    };
    RBRGen4Channel actual = {
        .label = "temperature_00",
    };

    TestIOBuffers_init(buffers,
                       "channel temperature_00 type=temp006 settlingtime=100 "
                       "measuringtime=13 readouttime=1 userunits=C grouplist=none "
                       "nature=scientific derived=false node=self port=thermistor_00 "
                       "device=thermistor_00" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getChannel(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("channel temperature_00" COMMAND_TERMINATOR, buffers->writeBuffer);

    return test_channel(&expected, &actual);
}

/* A channel's datatype, from a whole reply, then each of the API's values.
 * Not reported, or a value the library does not know, reads as unknown, not
 * as float32, whatever an earlier read left. */
TEST_LOGGER4(channelDataType)
{
    RBRGen4Channel expected = {
        .label = "temperature_00",
        .type = "temp006",
        .settlingTime = 100,
        .measuringTime = 13,
        .readOutTime = 3,
        .userUnits = "C",
        .nature = RBRGEN4_CHANNEL_NATURE_SCIENTIFIC,
        .dataType = RBRGEN4_DATA_TYPE_FLOAT32,
        .derived = false,
    };
    RBRGen4Channel actual = {
        .label = "temperature_00",
        .dataType = RBRGEN4_DATA_TYPE_BYTES128,
    };

    TestIOBuffers_init(buffers,
                       "channel temperature_00 type=temp006 class=input datatype=float32 "
                       "settlingtime=100 measuringtime=13 readouttime=3 userunits=C "
                       "grouplist=none nature=scientific derived=false properties=none "
                       "node=self port=thermistor_00 device=thermistor_00 activepower=0 "
                       "energypersample=0" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_getChannel(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("channel temperature_00" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT(test_channel(&expected, &actual));
    TEST_ASSERT_ENUM_EQ(RBRGEN4_DATA_TYPE_FLOAT32, actual.dataType, RBRGen4DataType);

    const struct {
        const char *response;
        RBRGen4DataType expected;
    } cases[] = {
        {"channel x_00 datatype=float64", RBRGEN4_DATA_TYPE_FLOAT64},
        {"channel x_00 datatype=float32", RBRGEN4_DATA_TYPE_FLOAT32},
        {"channel x_00 datatype=int32", RBRGEN4_DATA_TYPE_INT32},
        {"channel x_00 datatype=enum", RBRGEN4_DATA_TYPE_ENUM},
        {"channel x_00 datatype=bytes128", RBRGEN4_DATA_TYPE_BYTES128},
        {"channel x_00 type=temp006 userunits=C", RBRGEN4_UNKNOWN_DATA_TYPE},
        {"channel x_00 datatype=text8", RBRGEN4_UNKNOWN_DATA_TYPE},
        {"channel x_00 datatype=calfloat64", RBRGEN4_UNKNOWN_DATA_TYPE},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char response[COMMAND_RESPONSE_SIZE];
        snprintf(response, sizeof(response), "%s" RESPONSE_TERMINATOR, cases[i].response);
        RBRGen4Channel channel = {
            .label = "x_00",
            .dataType = RBRGEN4_DATA_TYPE_BYTES128,
        };
        TestIOBuffers_init(buffers, response, 0);
        err = RBRGen4_getChannel(conn, &channel);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_ENUM_EQ(cases[i].expected, channel.dataType, RBRGen4DataType);
    }

    return true;
}

/* Whitespace on either side of `=` is accepted, and a client parser must
 * accept both forms in a response: a spaced pair does not turn the key into
 * an index, here after the channel's label. */
TEST_LOGGER4(channelSpacedEquals)
{
    RBRGen4Channel expected = {
        .label = "temperature_00",
        .type = "temp006",
        .settlingTime = 100,
        .measuringTime = 13,
        .readOutTime = 1,
        .userUnits = "C",
        .nature = RBRGEN4_CHANNEL_NATURE_SCIENTIFIC,
        .derived = false,
    };
    RBRGen4Channel actual = {
        .label = "temperature_00",
    };

    TestIOBuffers_init(buffers,
                       "channel temperature_00  type  =  temp006 settlingtime =100 "
                       "measuringtime= 13 readouttime = 1 userunits = C grouplist = none "
                       "nature = scientific derived = false node = self port = thermistor_00 "
                       "device = thermistor_00" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getChannel(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("channel temperature_00" COMMAND_TERMINATOR, buffers->writeBuffer);

    return test_channel(&expected, &actual);
}

/* An empty value, followed by another pair or at the end of the reply, reads
 * as empty, even with a space after its `=`: the next pair is not taken for
 * its value. */
TEST_LOGGER4(channelEmptyValue)
{
    const char *responses[] = {
        "channel temperature_00 type=temp006 userunits= nature=scientific "
        "derived=false" RESPONSE_TERMINATOR,
        "channel temperature_00 type=temp006 userunits= nature = scientific "
        "derived=false" RESPONSE_TERMINATOR,
        "channel temperature_00 type=temp006 nature=scientific derived=false "
        "userunits=" RESPONSE_TERMINATOR,
        NULL,
    };

    for (int i = 0; responses[i] != NULL; ++i) {
        RBRGen4Channel actual = {
            .label = "temperature_00",
            .userUnits = "C",
        };
        TestIOBuffers_init(buffers, responses[i], 0);

        RBRGen4Error err = RBRGen4_getChannel(conn, &actual);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("temp006", actual.type);
        TEST_ASSERT_STR_EQ("", actual.userUnits);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_CHANNEL_NATURE_SCIENTIFIC, actual.nature, RBRGen4ChannelNature);
    }

    return true;
}

TEST_LOGGER4(channelDerived)
{
    RBRGen4Channel expected = {
        .label = "depth_00",
        .type = "dpth001",
        .settlingTime = 0,
        .measuringTime = 0,
        .readOutTime = 0,
        .userUnits = "m",
        .nature = RBRGEN4_CHANNEL_NATURE_SCIENTIFIC,
        .derived = true,
    };
    RBRGen4Channel actual = {
        .label = "depth_00",
    };

    TestIOBuffers_init(
        buffers,
        "channel depth_00 type=dpth001 userunits=m grouplist=none "
        "nature=scientific derived=true node=na port=na device=na" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_getChannel(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("channel depth_00" COMMAND_TERMINATOR, buffers->writeBuffer);

    return test_channel(&expected, &actual);
}

/* Group membership and the node, port, and device labels are reported by the
 * instrument but not modelled here: the parameters are skipped. */
TEST_LOGGER4(channelWithGroups)
{
    RBRGen4Channel actual = {
        .label = "temperature_00",
    };

    TestIOBuffers_init(buffers,
                       "channel temperature_00 type=temp006 settlingtime=100 "
                       "measuringtime=13 readouttime=1 userunits=C "
                       "grouplist=surface|profile nature=scientific derived=false "
                       "node=self port=thermistor_00 device=thermistor_00" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getChannel(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("temp006", actual.type);
    /* Parsed after the skipped parameter. */
    TEST_ASSERT_ENUM_EQ(RBRGEN4_CHANNEL_NATURE_SCIENTIFIC, actual.nature, RBRGen4ChannelNature);

    return true;
}

TEST_LOGGER4(channelEmptyLabel)
{
    /* An empty label is refused before the command. */
    RBRGen4Channel channel = {
        .label = "",
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_getChannel(conn, &channel);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(channelSet)
{
    RBRGen4Channel channel = {
        .label = "temperature_00",
        .userUnits = "C",
    };

    TestIOBuffers_init(buffers, "channel temperature_00 userunits=C" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_setChannel(conn, &channel);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("channel temperature_00 userunits=C" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

/* The datatype is read-only: a channel read back and written sends only its
 * units. */
TEST_LOGGER4(channelSetSendsNoDataType)
{
    RBRGen4Channel channel = {
        .label = "temperature_00",
        .userUnits = "C",
        .nature = RBRGEN4_CHANNEL_NATURE_SCIENTIFIC,
        .dataType = RBRGEN4_DATA_TYPE_INT32,
    };

    TestIOBuffers_init(buffers, "channel temperature_00 userunits=C" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_setChannel(conn, &channel);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("channel temperature_00 userunits=C" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(channelSetEmptyUserUnits)
{
    RBRGen4Channel channel = {
        .label = "temperature_00",
        .userUnits = "",
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setChannel(conn, &channel);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);

    return true;
}

static RBRGen4Error setChannelUserUnits(RBRGen4 *conn, const char *userUnits)
{
    RBRGen4Channel channel = {
        .label = "temperature_00",
    };
    snprintf(channel.userUnits, sizeof(channel.userUnits), "%s", userUnits);
    return RBRGen4_setChannel(conn, &channel);
}

/* The units are a string with no space: a space, or a carriage
 * return, would split the command, so they are refused before anything is
 * sent. */
TEST_LOGGER4(channelSetRefusesNonTokenUserUnits)
{
    TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, setChannelUserUnits));

    TestIOBuffers_init(buffers, "", 0);
    RBRGen4Error err = setChannelUserUnits(conn, "m\rreboot");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/* Units are not labels: every one the API lists is sent, and so
 * is one of the longest length. */
TEST_LOGGER4(channelSetUserUnits)
{
    static const char *const units[] = {
        "C",
        "cells/mL",
        "counts",
        "dbar",
        "degrees",
        "FTU",
        "g",
        "m",
        "m/s",
        "ms",
        "mS/cm",
        "NTU",
        "ohms",
        "1/m",
        "%",
        "pH_units",
        "ppb",
        "ppm",
        "ps",
        "PSU",
        "raw",
        "RFUB",
        "trans_unit",
        "ug/L",
        "umol/L",
        "uS/cm",
        "uT",
        "umol/m2/s",
        "uW/cm2/nm",
        "V",
        "umol/m2/s/nm/sr",
    };

    for (size_t i = 0; i < sizeof(units) / sizeof(units[0]); ++i) {
        char text[COMMAND_RESPONSE_SIZE / 2];
        char expectedCommand[COMMAND_RESPONSE_SIZE];
        char response[COMMAND_RESPONSE_SIZE];
        snprintf(text, sizeof(text), "channel temperature_00 userunits=%s", units[i]);
        rbr_prepareCommandResponse(text, expectedCommand, response);
        TestIOBuffers_init(buffers, response, 0);
        RBRGen4Error err = setChannelUserUnits(conn, units[i]);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(expectedCommand, buffers->writeBuffer);
    }

    return true;
}

static RBRGen4Error getChannelLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Channel channel = {0};
    TEST_COPY_LABEL(channel.label, label);
    return RBRGen4_getChannel(conn, &channel);
}

static RBRGen4Error setChannelLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Channel channel = {
        .userUnits = "C",
    };
    TEST_COPY_LABEL(channel.label, label);
    return RBRGen4_setChannel(conn, &channel);
}

/* A channel's label is checked before the command, by the getter and by the
 * setter, which checked nothing. */
TEST_LOGGER4(channelRefusesNonLabels)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, getChannelLabel));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, setChannelLabel));
    TEST_ASSERT(TestLabel_acceptsValid(conn, buffers, getChannelLabel, "channel"));

    return true;
}

TEST_LOGGER4(grouplist)
{
    RBRGEN4_GROUP_POOL_DECL(actual, POOL_SIZE);

    TestIOBuffers_init(buffers, "group count=2 maxcount=16 list=g_a|g_b" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getGroupPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("group" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(2, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("g_a", actual.pool[0].label);
    TEST_ASSERT_STR_EQ("g_b", actual.pool[1].label);

    return true;
}

TEST_LOGGER4(grouplistTooSmall)
{
    RBRGEN4_GROUP_POOL_DECL(actual, 1);

    TestIOBuffers_init(buffers, "group count=2 maxcount=16 list=g_a|g_b" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getGroupPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("g_a", actual.pool[0].label);

    return true;
}

/* A label too long for its element keeps what fits, is reported, and the
 * labels after it are still read. */
TEST_LOGGER4(grouplistLabelTooLong)
{
    RBRGEN4_GROUP_POOL_DECL(actual, POOL_SIZE);

    TestIOBuffers_init(
        buffers,
        "group count=2 maxcount=16 list=g_label_longer_than_31_characters|g_b" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_getGroupPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("g_label_longer_than_31_characte", actual.pool[0].label);
    TEST_ASSERT_STR_EQ("g_b", actual.pool[1].label);

    return true;
}

TEST_LOGGER4(grouplistWithoutGroups)
{
    RBRGEN4_GROUP_POOL_DECL(actual, POOL_SIZE);

    TestIOBuffers_init(buffers, "group count=0 maxcount=16 list=none" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getGroupPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("", actual.pool[0].label);

    return true;
}

TEST_LOGGER4(groupCount)
{
    int32_t count = -1;

    TestIOBuffers_init(buffers, "group count=3" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getGroupCount(conn, &count);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("group count" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(3, count, "%" PRIi32);

    return true;
}

TEST_LOGGER4(groupMaxCount)
{
    int32_t maxCount = -1;

    TestIOBuffers_init(buffers, "group maxcount=16" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getGroupMaxCount(conn, &maxCount);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("group maxcount" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(16, maxCount, "%" PRIi32);

    return true;
}

/* The group's schedules are reported by the instrument but not modelled:
 * the parameter is skipped. */
TEST_LOGGER4(group)
{
    RBRGen4Group group = {
        .label = "g_a",
    };
    RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, 4);

    TestIOBuffers_init(
        buffers,
        "group g_a channellist=temperature_00|pressure_00 schedulelist=s_a" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_getGroup(conn, &group, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("group g_a" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(2, channelList.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("temperature_00", channelList.references[0]);
    TEST_ASSERT_STR_EQ("pressure_00", channelList.references[1]);

    return true;
}

/*
 * A reply is recognised by its echo of the command up to its first key: the
 * command word and the label. A late reply to an earlier command for another
 * group, such as one which timed out, is skipped rather than read as this
 * group's. The label is matched without regard to case, as the instrument
 * reports it in the case it was created with, and up to a word boundary.
 */
TEST_LOGGER4(groupSkipsReplyForAnotherGroup)
{
    const char *responses[] = {
        "group g_1 channellist=temperature_00" RESPONSE_TERMINATOR
        "group g_2 channellist=pressure_00" RESPONSE_TERMINATOR,
        "group g_20 channellist=temperature_00" RESPONSE_TERMINATOR
        "group g_2 channellist=pressure_00" RESPONSE_TERMINATOR,
        "group G_2 channellist=pressure_00" RESPONSE_TERMINATOR,
        NULL,
    };

    for (int i = 0; responses[i] != NULL; ++i) {
        RBRGen4Group group = {
            .label = "g_2",
        };
        RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, 4);
        TestIOBuffers_init(buffers, responses[i], 0);

        RBRGen4Error err = RBRGen4_getGroup(conn, &group, &channelList);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("group g_2" COMMAND_TERMINATOR, buffers->writeBuffer);
        TEST_ASSERT_EQ(1, channelList.len, "%" PRIi32);
        TEST_ASSERT_STR_EQ("pressure_00", channelList.references[0]);
        TEST_ASSERT_EQ(buffers->readBufferSize, buffers->readBufferPos, "%" PRIi32);
    }

    return true;
}

/* The same holds for the label after a pool's action: a late reply to the
 * create of another group is skipped. */
TEST_LOGGER4(groupCreateSkipsReplyForAnother)
{
    /* Nothing an earlier test left is read. */
    RBRGen4_resetResponseBuffer(conn);
    TestIOBuffers_init(
        buffers, "group create g_a" RESPONSE_TERMINATOR "group create g_b" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_createGroup(conn, "g_b");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    /* The read buffer is served whole, so it is the line taken that shows
     * which reply was. */
    TEST_ASSERT_STR_EQ("group create g_b", conn->response.response);

    return true;
}

/*
 * A channel list entry may be an aggregate channel: `<function>(<channel>)`,
 * or `<function>()`. The longest, `median_f32` around a channel label of the
 * longest length, round-trips through the getter and the setter.
 */
TEST_LOGGER4(groupAggregateChannels)
{
    const char *longest = "median_f32(conductivity_temperature_corr00)";
    TEST_ASSERT_EQ(RBRGEN4_CHANNEL_REFERENCE_MAX, (int) strlen(longest), "%d");

    RBRGen4Group group = {
        .label = "salinity_grp",
    };
    RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, 4);

    TestIOBuffers_init(buffers,
                       "group salinity_grp channellist=median_f32(conductivity_temperature_corr00)"
                       "|count_i32()|conductivity_00 schedulelist=none" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_getGroup(conn, &group, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("group salinity_grp" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(3, channelList.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ(longest, channelList.references[0]);
    TEST_ASSERT_STR_EQ("count_i32()", channelList.references[1]);
    TEST_ASSERT_STR_EQ("conductivity_00", channelList.references[2]);

    TestIOBuffers_init(buffers,
                       "group salinity_grp channellist=median_f32(conductivity_temperature_corr00)"
                       "|count_i32()|conductivity_00" RESPONSE_TERMINATOR,
                       0);
    err = RBRGen4_setGroup(conn, &group, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("group salinity_grp channellist=median_f32(conductivity_temperature_corr00)"
                       "|count_i32()|conductivity_00" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

/* A channel one character longer than the longest keeps what fits and is
 * reported; the channels after it are still read. */
TEST_LOGGER4(groupChannelTooLong)
{
    RBRGen4Group group = {
        .label = "salinity_grp",
    };
    RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, 4);

    TestIOBuffers_init(buffers,
                       "group salinity_grp channellist=median_f32(conductivity_temperature_corr000)"
                       "|conductivity_00 schedulelist=none" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_getGroup(conn, &group, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, channelList.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("median_f32(conductivity_temperature_corr000", channelList.references[0]);
    TEST_ASSERT_STR_EQ("conductivity_00", channelList.references[1]);

    return true;
}

TEST_LOGGER4(groupWithoutChannels)
{
    RBRGen4Group group = {
        .label = "g_b",
    };
    RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, 4);

    TestIOBuffers_init(
        buffers, "group g_b channellist=none schedulelist=s_a" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getGroup(conn, &group, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, channelList.len, "%" PRIi32);

    return true;
}

TEST_LOGGER4(groupWithoutChannelList)
{
    RBRGen4Group group = {
        .label = "g_a",
    };

    TestIOBuffers_init(
        buffers,
        "group g_a channellist=temperature_00|pressure_00 schedulelist=s_a" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_getGroup(conn, &group, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("group g_a" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(groupChannelListTooSmall)
{
    RBRGen4Group group = {
        .label = "g_a",
    };
    RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(channelList, 1);

    TestIOBuffers_init(
        buffers,
        "group g_a channellist=temperature_00|pressure_00 schedulelist=s_a" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_getGroup(conn, &group, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, channelList.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("temperature_00", channelList.references[0]);

    return true;
}

TEST_LOGGER4(groupEmptyLabel)
{
    /* An empty label is refused before the command. */
    RBRGen4Group group = {
        .label = "",
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_getGroup(conn, &group, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(groupSet)
{
    RBRGen4Group group = {
        .label = "g_a",
    };
    RBRGen4ChannelReference referenceBuf[] = {"temperature_00", "pressure_00"};
    RBRGen4ChannelReferenceList channelList = {
        .size = 2,
        .len = 2,
        .references = referenceBuf,
    };

    TestIOBuffers_init(
        buffers, "group g_a channellist=temperature_00|pressure_00" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_setGroup(conn, &group, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("group g_a channellist=temperature_00|pressure_00" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

/* Commands are assembled directly in the caller's buffer, so a list longer
 * than the library's default size is sent when the buffer has room for it. */
TEST_LOGGER4(groupSetLargeCommandBuffer)
{
    RBRGen4Group group = {
        .label = "g",
    };
    RBRGen4ChannelReference referenceBuf[POOL_SIZE];
    RBRGen4ChannelReferenceList channelList = {
        .size = POOL_SIZE,
        .len = POOL_SIZE,
        .references = referenceBuf,
    };
    char expected[4 * RBRGEN4_COMMAND_BUFFER_DEFAULT] = "group g channellist=";
    for (int32_t i = 0; i < channelList.len; ++i) {
        memset(referenceBuf[i], 'c', RBRGEN4_LABEL_NAME_MAX);
        referenceBuf[i][RBRGEN4_LABEL_NAME_MAX] = '\0';
        if (i > 0) {
            strcat(expected, "|");
        }
        strcat(expected, referenceBuf[i]);
    }
    /* Too long for the default-sized buffer the harness opens with. */
    TEST_ASSERT(strlen(expected) > RBRGEN4_COMMAND_BUFFER_DEFAULT);

    const RBRGen4Environment before = conn->environment;
    uint8_t commandBuffer[4 * RBRGEN4_COMMAND_BUFFER_DEFAULT];
    RBRGen4Error err = RBRGen4_setCommandBuffer(conn, commandBuffer, sizeof(commandBuffer));
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    char response[sizeof(expected) + sizeof(RESPONSE_TERMINATOR)];
    snprintf(response, sizeof(response), "%s" RESPONSE_TERMINATOR, expected);
    TestIOBuffers_init(buffers, response, 0);
    err = RBRGen4_setGroup(conn, &group, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    strcat(expected, COMMAND_TERMINATOR);
    TEST_ASSERT_STR_EQ(expected, buffers->writeBuffer);

    err = RBRGen4_setCommandBuffer(conn, before.command, before.commandCapacity);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    return true;
}

TEST_LOGGER4(groupSetWithoutChannelList)
{
    /* The setter has nothing to send without a list. */
    RBRGen4Group group = {
        .label = "g_a",
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setGroup(conn, &group, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(groupSetClearingChannels)
{
    RBRGen4Group group = {
        .label = "g_a",
    };
    RBRGen4ChannelReference referenceBuf[1];
    RBRGen4ChannelReferenceList channelList = {
        .size = 1,
        .len = 0,
        .references = referenceBuf,
    };

    TestIOBuffers_init(buffers, "group g_a channellist=none" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_setGroup(conn, &group, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("group g_a channellist=none" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(groupSetEmptyLabel)
{
    RBRGen4Group group = {
        .label = "",
    };
    RBRGen4ChannelReference referenceBuf[] = {"temperature_00"};
    RBRGen4ChannelReferenceList channelList = {
        .size = 1,
        .len = 1,
        .references = referenceBuf,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setGroup(conn, &group, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);

    return true;
}

TEST_LOGGER4(groupSetInvalidChannelCount)
{
    /* The count exceeds the array. */
    RBRGen4Group group = {
        .label = "g_a",
    };
    RBRGen4ChannelReference referenceBuf[] = {"temperature_00", "pressure_00"};
    RBRGen4ChannelReferenceList channelList = {
        .size = 2,
        .len = 3,
        .references = referenceBuf,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setGroup(conn, &group, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);

    return true;
}

TEST_LOGGER4(groupSetWithoutChannelStorage)
{
    /* A list that counts entries but has no array to hold them. */
    RBRGen4Group group = {
        .label = "g_a",
    };
    RBRGen4ChannelReferenceList channelList = {
        .size = 1,
        .len = 1,
        .references = NULL,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setGroup(conn, &group, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(groupSetEmptyChannelLabel)
{
    /* An empty entry would produce a malformed list. */
    RBRGen4Group group = {
        .label = "g_a",
    };
    RBRGen4ChannelReference referenceBuf[] = {"temperature_00", ""};
    RBRGen4ChannelReferenceList channelList = {
        .size = 2,
        .len = 2,
        .references = referenceBuf,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setGroup(conn, &group, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);

    return true;
}

TEST_LOGGER4(groupCreate)
{
    TestIOBuffers_init(buffers, "group create g_a" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_createGroup(conn, "g_a");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("group create g_a" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(groupCreateEmptyLabel)
{
    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_createGroup(conn, "");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);

    return true;
}

TEST_LOGGER4(groupDelete)
{
    TestIOBuffers_init(buffers, "group delete g_a" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_deleteGroup(conn, "g_a");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("group delete g_a" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(groupDeleteAll)
{
    TestIOBuffers_init(buffers, "group delete all" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_deleteGroupAll(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("group delete all" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

/* `all`, in any case, names every group, and a space would send several
 * labels: a create or a delete of one group refuses both before the command. */
TEST_LOGGER4(groupReservedLabel)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, RBRGen4_createGroup));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, RBRGen4_deleteGroup));
    TEST_ASSERT(TestLabel_acceptsValid(conn, buffers, RBRGen4_createGroup, "group create"));
    TEST_ASSERT(TestLabel_acceptsValid(conn, buffers, RBRGen4_deleteGroup, "group delete"));

    return true;
}

static RBRGen4Error getGroupLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Group group = {0};
    TEST_COPY_LABEL(group.label, label);
    return RBRGen4_getGroup(conn, &group, NULL);
}

static RBRGen4Error setGroupLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Group group = {0};
    RBRGen4ChannelReference referenceBuf[] = {"temperature_00"};
    const RBRGen4ChannelReferenceList channelList = {
        .size = 1,
        .len = 1,
        .references = referenceBuf,
    };
    TEST_COPY_LABEL(group.label, label);
    return RBRGen4_setGroup(conn, &group, &channelList);
}

static RBRGen4Error setGroupChannel(RBRGen4 *conn, const char *channel)
{
    const RBRGen4Group group = {
        .label = "g_1",
    };
    RBRGen4ChannelReference referenceBuf[] = {"temperature_00", ""};
    const RBRGen4ChannelReferenceList channelList = {
        .size = 2,
        .len = 2,
        .references = referenceBuf,
    };
    TEST_COPY_LABEL(referenceBuf[1], channel);
    return RBRGen4_setGroup(conn, &group, &channelList);
}

/* A group's label is checked before the command, by the getter and by the
 * setter, and each entry of the channel list the setter sends. */
TEST_LOGGER4(groupRefusesNonLabels)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, getGroupLabel));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, setGroupLabel));
    TEST_ASSERT(TestLabel_acceptsValid(conn, buffers, getGroupLabel, "group"));
    TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, setGroupChannel));
    TEST_ASSERT(TestValue_sendsTokens(
        conn, buffers, setGroupChannel, "group g_1 channellist=temperature_00|%s"));

    return true;
}

TEST_LOGGER4(configlist)
{
    RBRGEN4_CONFIG_POOL_DECL(actual, POOL_SIZE);

    TestIOBuffers_init(buffers, "config count=1 maxcount=2 list=c_a" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getConfigPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("config" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(1, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("c_a", actual.pool[0].label);

    return true;
}

TEST_LOGGER4(configlistTooSmall)
{
    RBRGEN4_CONFIG_POOL_DECL(actual, 1);

    TestIOBuffers_init(buffers, "config count=2 maxcount=2 list=c_a|c_b" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getConfigPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("c_a", actual.pool[0].label);

    return true;
}

TEST_LOGGER4(configlistWithoutConfigs)
{
    RBRGEN4_CONFIG_POOL_DECL(actual, POOL_SIZE);

    TestIOBuffers_init(buffers, "config count=0 maxcount=2 list=none" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getConfigPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("", actual.pool[0].label);

    return true;
}

TEST_LOGGER4(configCount)
{
    int32_t count = -1;

    TestIOBuffers_init(buffers, "config count=5" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getConfigCount(conn, &count);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("config count" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(5, count, "%" PRIi32);

    return true;
}

TEST_LOGGER4(configMaxCount)
{
    int32_t maxCount = -1;

    TestIOBuffers_init(buffers, "config maxcount=16" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getConfigMaxCount(conn, &maxCount);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("config maxcount" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(16, maxCount, "%" PRIi32);

    return true;
}

TEST_LOGGER4(config)
{
    RBRGen4Config config = {
        .label = "c_a",
    };
    RBRGEN4_LABEL_LIST_DECL(scheduleList, 4);

    TestIOBuffers_init(buffers, "config c_a schedulelist=s_a" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getConfig(conn, &config, &scheduleList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("config c_a" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(1, scheduleList.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("s_a", scheduleList.labels[0]);

    return true;
}

TEST_LOGGER4(configWithoutSchedules)
{
    RBRGen4Config config = {
        .label = "c_a",
    };
    RBRGEN4_LABEL_LIST_DECL(scheduleList, 4);

    TestIOBuffers_init(buffers, "config c_a schedulelist=none" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getConfig(conn, &config, &scheduleList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, scheduleList.len, "%" PRIi32);

    return true;
}

TEST_LOGGER4(configWithoutScheduleList)
{
    RBRGen4Config config = {
        .label = "c_a",
    };

    TestIOBuffers_init(buffers, "config c_a schedulelist=s_a" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getConfig(conn, &config, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("config c_a" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(configScheduleListTooSmall)
{
    RBRGen4Config config = {
        .label = "c_a",
    };
    RBRGEN4_LABEL_LIST_DECL(scheduleList, 1);

    TestIOBuffers_init(buffers, "config c_a schedulelist=s_a|s_b" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getConfig(conn, &config, &scheduleList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, scheduleList.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("s_a", scheduleList.labels[0]);

    return true;
}

/* A schedule label longer than an entry keeps what fits, and the rest of the
 * list is still read. */
TEST_LOGGER4(configScheduleLabelTooLong)
{
    RBRGen4Config config = {
        .label = "c_a",
    };
    RBRGEN4_LABEL_LIST_DECL(scheduleList, 4);

    TestIOBuffers_init(
        buffers,
        "config c_a schedulelist=s_abcdefghijklmnopqrstuvwxyz0123|s_b" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_getConfig(conn, &config, &scheduleList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, scheduleList.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("s_abcdefghijklmnopqrstuvwxyz012", scheduleList.labels[0]);
    TEST_ASSERT_STR_EQ("s_b", scheduleList.labels[1]);

    return true;
}

TEST_LOGGER4(configEmptyLabel)
{
    /* An empty label is refused before the command. */
    RBRGen4Config config = {
        .label = "",
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_getConfig(conn, &config, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(configSet)
{
    RBRGen4Config config = {
        .label = "cfgPrimary",
    };
    RBRGen4Label labelBuf[] = {"schedule_fast", "schedule_burst"};
    RBRGen4LabelList scheduleList = {
        .size = 2,
        .len = 2,
        .labels = labelBuf,
    };

    TestIOBuffers_init(
        buffers,
        "config cfgPrimary schedulelist=schedule_fast|schedule_burst" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_setConfig(conn, &config, &scheduleList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("config cfgPrimary "
                       "schedulelist=schedule_fast|schedule_burst" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(configSetClearingSchedules)
{
    RBRGen4Config config = {
        .label = "c_a",
    };
    RBRGen4Label labelBuf[1];
    RBRGen4LabelList scheduleList = {
        .size = 1,
        .len = 0,
        .labels = labelBuf,
    };

    TestIOBuffers_init(buffers, "config c_a schedulelist=none" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_setConfig(conn, &config, &scheduleList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("config c_a schedulelist=none" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(configSetEmptyLabel)
{
    RBRGen4Config config = {
        .label = "",
    };
    RBRGen4Label labelBuf[] = {"s_a"};
    RBRGen4LabelList scheduleList = {
        .size = 1,
        .len = 1,
        .labels = labelBuf,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setConfig(conn, &config, &scheduleList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);

    return true;
}

TEST_LOGGER4(configSetEmptyScheduleLabel)
{
    RBRGen4Config config = {
        .label = "c_a",
    };
    RBRGen4Label labelBuf[] = {"s_a", ""};
    RBRGen4LabelList scheduleList = {
        .size = 2,
        .len = 2,
        .labels = labelBuf,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setConfig(conn, &config, &scheduleList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);

    return true;
}

TEST_LOGGER4(configCreate)
{
    TestIOBuffers_init(buffers, "config create c_a" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_createConfig(conn, "c_a");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("config create c_a" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(configDelete)
{
    TestIOBuffers_init(buffers, "config delete c_a" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_deleteConfig(conn, "c_a");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("config delete c_a" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(configDeleteAll)
{
    TestIOBuffers_init(buffers, "config delete all" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_deleteConfigAll(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("config delete all" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(configDeleteEmptyLabel)
{
    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_deleteConfig(conn, "");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);

    return true;
}

/* `all`, in any case, names every configuration, and a space would send
 * several labels: a create or a delete of one configuration refuses both
 * before the command. */
TEST_LOGGER4(configReservedLabel)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, RBRGen4_createConfig));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, RBRGen4_deleteConfig));

    return true;
}

static RBRGen4Error getConfigLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Config config = {0};
    TEST_COPY_LABEL(config.label, label);
    return RBRGen4_getConfig(conn, &config, NULL);
}

static RBRGen4Error setConfigLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Config config = {0};
    RBRGen4Label labelBuf[] = {"s_1"};
    const RBRGen4LabelList scheduleList = {
        .size = 1,
        .len = 1,
        .labels = labelBuf,
    };
    TEST_COPY_LABEL(config.label, label);
    return RBRGen4_setConfig(conn, &config, &scheduleList);
}

static RBRGen4Error setConfigSchedule(RBRGen4 *conn, const char *schedule)
{
    const RBRGen4Config config = {
        .label = "c_1",
    };
    RBRGen4Label labelBuf[] = {"s_1", ""};
    const RBRGen4LabelList scheduleList = {
        .size = 2,
        .len = 2,
        .labels = labelBuf,
    };
    TEST_COPY_LABEL(labelBuf[1], schedule);
    return RBRGen4_setConfig(conn, &config, &scheduleList);
}

/* A configuration's label is checked before the command, by the getter and
 * by the setter, and each entry of the schedule list the setter sends. */
TEST_LOGGER4(configRefusesNonLabels)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, getConfigLabel));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, setConfigLabel));
    TEST_ASSERT(TestLabel_acceptsValid(conn, buffers, getConfigLabel, "config"));
    TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, setConfigSchedule));
    TEST_ASSERT(
        TestValue_sendsTokens(conn, buffers, setConfigSchedule, "config c_1 schedulelist=s_1|%s"));

    return true;
}

TEST_LOGGER4(schedulelist)
{
    RBRGEN4_SCHEDULE_POOL_DECL(actual, POOL_SIZE);

    TestIOBuffers_init(buffers, "schedule count=1 maxcount=16 list=sch_1" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSchedulePool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(1, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("sch_1", actual.pool[0].label);

    return true;
}

TEST_LOGGER4(schedulelistTooSmall)
{
    RBRGEN4_SCHEDULE_POOL_DECL(actual, 1);

    TestIOBuffers_init(buffers, "schedule count=2 maxcount=16 list=s_a|s_b" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSchedulePool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("s_a", actual.pool[0].label);

    return true;
}

TEST_LOGGER4(scheduleCount)
{
    int32_t count = -1;

    TestIOBuffers_init(buffers, "schedule count=3" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getScheduleCount(conn, &count);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule count" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(3, count, "%" PRIi32);

    return true;
}

/* Whitespace on either side of `=` is accepted, and a client parser must
 * accept both forms in a response. */
TEST_LOGGER4(scheduleCountSpacedEquals)
{
    const char *responses[] = {
        "schedule count = 3" RESPONSE_TERMINATOR,
        "schedule count =3" RESPONSE_TERMINATOR,
        "schedule count= 3" RESPONSE_TERMINATOR,
        NULL,
    };

    for (int i = 0; responses[i] != NULL; ++i) {
        int32_t count = -1;
        TestIOBuffers_init(buffers, responses[i], 0);

        RBRGen4Error err = RBRGen4_getScheduleCount(conn, &count);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("schedule count" COMMAND_TERMINATOR, buffers->writeBuffer);
        TEST_ASSERT_EQ(3, count, "%" PRIi32);
    }

    return true;
}

TEST_LOGGER4(schedulelistSpacedEquals)
{
    RBRGEN4_SCHEDULE_POOL_DECL(actual, POOL_SIZE);

    TestIOBuffers_init(
        buffers, "schedule count = 3 maxcount = 8 list = s_a|s_b|s_c" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSchedulePool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(3, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("s_a", actual.pool[0].label);
    TEST_ASSERT_STR_EQ("s_b", actual.pool[1].label);
    TEST_ASSERT_STR_EQ("s_c", actual.pool[2].label);

    return true;
}

TEST_LOGGER4(scheduleMaxCount)
{
    int32_t maxCount = -1;

    TestIOBuffers_init(buffers, "schedule maxcount=16" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getScheduleMaxCount(conn, &maxCount);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule maxcount" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(16, maxCount, "%" PRIi32);

    return true;
}

TEST_LOGGER4(schedulelistEmpty)
{
    /* A `none` list yields an empty pool. */
    RBRGEN4_SCHEDULE_POOL_DECL(actual, POOL_SIZE);

    TestIOBuffers_init(buffers, "schedule count=0 maxcount=16 list=none" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSchedulePool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("", actual.pool[0].label);

    return true;
}

TEST_LOGGER4(schedule)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=none configlist=none stream=off "
                       "castdetection=off subschedulelist=none repeat=off "
                       "onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule s_a" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_STR_EQ("s_a", actual.label);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SCHEDULE_STREAM_OFF, actual.stream, RBRGen4ScheduleStream);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE, actual.storage, RBRGen4ScheduleStorage);
    TEST_ASSERT_EQ(false, actual.castDetection, "%d");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SCHEDULE_REPEAT_OFF, actual.repeat, RBRGen4ScheduleRepeat);
    /* `repeatcount` is reported only with `repeat=count`. */
    TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, actual.repeatCount, "%" PRIi64);

    return true;
}

TEST_LOGGER4(scheduleRepeatCount)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=g_1 configlist=none stream=off castdetection=off "
                       "subschedulelist=s_1hz|s_slow repeat=count repeatcount=3 "
                       "onexit=m1|m2" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SCHEDULE_REPEAT_COUNT_VALUE, actual.repeat, RBRGen4ScheduleRepeat);
    TEST_ASSERT_EQ((int64_t) 3, actual.repeatCount, "%" PRIi64);

    return true;
}

/* The API gives the count no maximum: a count past INT32_MAX reads exactly,
 * whatever the width of long. */
TEST_LOGGER4(scheduleRepeatCountPastInt32)
{
    const struct {
        const char *response;
        int64_t repeatCount;
    } cases[] = {
        {
            .response =
                "schedule s_a grouplist=g_1 configlist=none stream=off castdetection=off "
                "subschedulelist=s_1hz repeat=count repeatcount=3000000000" RESPONSE_TERMINATOR,
            .repeatCount = 3000000000LL,
        },
        {
            .response =
                "schedule s_a grouplist=g_1 configlist=none stream=off castdetection=off "
                "subschedulelist=s_1hz repeat=count repeatcount=4294967295" RESPONSE_TERMINATOR,
            .repeatCount = 4294967295LL,
        },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        RBRGen4Schedule actual = {
            .label = "s_a",
        };
        TestIOBuffers_init(buffers, cases[i].response, 0);

        RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, NULL, NULL, NULL);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_EQ(cases[i].repeatCount, actual.repeatCount, "%" PRIi64);
    }

    return true;
}

/* A count not set yet is reported as `na`. */
TEST_LOGGER4(scheduleRepeatCountNotSet)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=g_1 configlist=none stream=off castdetection=off "
                       "subschedulelist=s_1hz|s_slow repeat=count repeatcount=na "
                       "onexit=m1|m2" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SCHEDULE_REPEAT_COUNT_VALUE, actual.repeat, RBRGen4ScheduleRepeat);
    TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, actual.repeatCount, "%" PRIi64);

    return true;
}

TEST_LOGGER4(scheduleRepeatInf)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=g_1 configlist=none stream=off castdetection=off "
                       "subschedulelist=s_1hz|s_slow repeat=inf onexit=m1|m2" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SCHEDULE_REPEAT_INF, actual.repeat, RBRGen4ScheduleRepeat);
    TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, actual.repeatCount, "%" PRIi64);

    return true;
}

TEST_LOGGER4(scheduleWithUnknownRepeat)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=none configlist=none stream=off "
                       "castdetection=off subschedulelist=none repeat=sometimes "
                       "onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_SCHEDULE_REPEAT, actual.repeat, RBRGen4ScheduleRepeat);

    return true;
}

TEST_LOGGER4(scheduleWithLists)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };
    RBRGEN4_LABEL_LIST_DECL(groupList, 4);
    RBRGEN4_LABEL_LIST_DECL(subscheduleList, 4);
    RBRGEN4_LABEL_LIST_DECL(onExit, 4);

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=g_1 configlist=none stream=off castdetection=off "
                       "subschedulelist=s_1hz|s_slow repeat=count repeatcount=3 "
                       "onexit=m1|m2" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, &groupList, &subscheduleList, &onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule s_a" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(1, groupList.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("g_1", groupList.labels[0]);
    TEST_ASSERT_EQ(2, subscheduleList.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("s_1hz", subscheduleList.labels[0]);
    TEST_ASSERT_STR_EQ("s_slow", subscheduleList.labels[1]);
    TEST_ASSERT_EQ(2, onExit.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("m1", onExit.labels[0]);
    TEST_ASSERT_STR_EQ("m2", onExit.labels[1]);

    return true;
}

/* Empty lists are reported as `none`. */
TEST_LOGGER4(scheduleWithEmptyLists)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };
    RBRGEN4_LABEL_LIST_DECL(groupList, 4);
    RBRGEN4_LABEL_LIST_DECL(subscheduleList, 4);
    RBRGEN4_LABEL_LIST_DECL(onExit, 4);
    groupList.len = subscheduleList.len = onExit.len = 1;

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=none configlist=none stream=off "
                       "castdetection=off subschedulelist=none repeat=off "
                       "onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, &groupList, &subscheduleList, &onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, groupList.len, "%" PRIi32);
    TEST_ASSERT_EQ(0, subscheduleList.len, "%" PRIi32);
    TEST_ASSERT_EQ(0, onExit.len, "%" PRIi32);

    return true;
}

/* The schedule's configurations are reported by the instrument but not
 * modelled: the parameter is skipped. So are the lists not asked for. */
TEST_LOGGER4(scheduleWithGroupsAndConfigs)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };
    RBRGEN4_LABEL_LIST_DECL(groupList, 4);

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=g_a|g_b configlist=c_a stream=off "
                       "castdetection=off subschedulelist=s_1hz repeat=off "
                       "onexit=m1" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, &groupList, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, groupList.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("g_a", groupList.labels[0]);
    TEST_ASSERT_STR_EQ("g_b", groupList.labels[1]);

    return true;
}

/* A list truncated early in the reply is reported even when the later lists
 * fit, and the parameters after it are still read. */
TEST_LOGGER4(scheduleGroupListTooSmall)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };
    RBRGEN4_LABEL_LIST_DECL(groupList, 1);
    RBRGEN4_LABEL_LIST_DECL(subscheduleList, 4);
    RBRGEN4_LABEL_LIST_DECL(onExit, 4);

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=g_a|g_b configlist=c_a stream=off "
                       "castdetection=on subschedulelist=s_1hz repeat=off "
                       "onexit=m1" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, &groupList, &subscheduleList, &onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, groupList.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("g_a", groupList.labels[0]);
    TEST_ASSERT_EQ(true, actual.castDetection, "%d");
    TEST_ASSERT_EQ(1, subscheduleList.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("s_1hz", subscheduleList.labels[0]);
    TEST_ASSERT_EQ(1, onExit.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("m1", onExit.labels[0]);

    return true;
}

TEST_LOGGER4(scheduleOnExitTooSmall)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };
    RBRGEN4_LABEL_LIST_DECL(onExit, 1);

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=g_1 configlist=none stream=off castdetection=off "
                       "subschedulelist=s_1hz|s_slow repeat=count repeatcount=3 "
                       "onexit=m1|m2" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, NULL, NULL, &onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, onExit.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("m1", onExit.labels[0]);

    return true;
}

TEST_LOGGER4(scheduleWithStorage)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=g_1 configlist=none stream=serial storage=on "
                       "castdetection=on subschedulelist=s_1hz repeat=count repeatcount=2 "
                       "onexit=m1" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SCHEDULE_STREAM_SERIAL, actual.stream, RBRGen4ScheduleStream);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SCHEDULE_STORAGE_ON, actual.storage, RBRGen4ScheduleStorage);
    TEST_ASSERT_EQ(true, actual.castDetection, "%d");

    return true;
}

/* API 3.0 adds `stream=wifi` on the L4. */
TEST_LOGGER4(scheduleWithWifiStream)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=none configlist=none stream=wifi "
                       "castdetection=off subschedulelist=none repeat=off "
                       "onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SCHEDULE_STREAM_WIFI, actual.stream, RBRGen4ScheduleStream);

    return true;
}

TEST_LOGGER4(scheduleWithUsbStreamStorageOff)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=none configlist=none stream=usb storage=off "
                       "castdetection=off subschedulelist=none repeat=off "
                       "onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SCHEDULE_STREAM_USB, actual.stream, RBRGen4ScheduleStream);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SCHEDULE_STORAGE_OFF, actual.storage, RBRGen4ScheduleStorage);

    return true;
}

TEST_LOGGER4(scheduleWithUnknownStream)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=none configlist=none stream=maybe storage=on "
                       "castdetection=off subschedulelist=none repeat=off "
                       "onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_SCHEDULE_STREAM, actual.stream, RBRGen4ScheduleStream);

    return true;
}

TEST_LOGGER4(scheduleWithUnknownStorage)
{
    RBRGen4Schedule actual = {
        .label = "s_a",
    };

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=none configlist=none stream=off storage=maybe "
                       "castdetection=off subschedulelist=none repeat=off "
                       "onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_SCHEDULE_STORAGE, actual.storage, RBRGen4ScheduleStorage);

    return true;
}

TEST_LOGGER4(scheduleFailed)
{
    RBRGen4Schedule actual = {
        .label = "s",
    };

    TestIOBuffers_init(buffers, "ERR-105 command prohibited while logging" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &actual, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_SCHEDULE_STREAM, actual.stream, RBRGen4ScheduleStream);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE, actual.storage, RBRGen4ScheduleStorage);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_SCHEDULE_REPEAT, actual.repeat, RBRGen4ScheduleRepeat);
    TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, actual.repeatCount, "%" PRIi64);

    return true;
}

TEST_LOGGER4(scheduleEmptyLabel)
{
    /* An empty label is refused before the command. */
    RBRGen4Schedule schedule = {
        .label = "",
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_getSchedule(conn, &schedule, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(scheduleSet)
{
    RBRGen4Schedule schedule = {
        .label = "s_cap",
        .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
        .castDetection = true,
    };

    RBRGen4Label labelBuf[] = {"g_test"};
    RBRGen4LabelList groupList = {
        .size = sizeof(labelBuf) / sizeof(labelBuf[0]),
        .len = 1,
        .labels = labelBuf,
    };

    TestIOBuffers_init(buffers,
                       "schedule s_cap grouplist=g_test stream=off castdetection=on "
                       "repeat=off" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, &groupList, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule s_cap grouplist=g_test stream=off castdetection=on "
                       "repeat=off" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(scheduleSetLists)
{
    RBRGen4Schedule schedule = {
        .label = "s_a",
        .stream = RBRGEN4_SCHEDULE_STREAM_SERIAL,
        .storage = RBRGEN4_SCHEDULE_STORAGE_ON,
        .castDetection = true,
        .repeat = RBRGEN4_SCHEDULE_REPEAT_COUNT_VALUE,
        .repeatCount = 2,
    };

    RBRGen4Label groupBuf[] = {"g_1"};
    RBRGen4Label subscheduleBuf[] = {"s_1hz"};
    RBRGen4Label onExitBuf[] = {"m1"};
    RBRGen4LabelList groupList = {.size = 1, .len = 1, .labels = groupBuf};
    RBRGen4LabelList subscheduleList = {.size = 1, .len = 1, .labels = subscheduleBuf};
    RBRGen4LabelList onExit = {.size = 1, .len = 1, .labels = onExitBuf};

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=g_1 subschedulelist=s_1hz onexit=m1 stream=serial "
                       "storage=on castdetection=on repeat=count repeatcount=2" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, &groupList, &subscheduleList, &onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule s_a grouplist=g_1 subschedulelist=s_1hz onexit=m1 stream=serial "
                       "storage=on castdetection=on repeat=count repeatcount=2" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

/** \brief A group list an application keeps constant, as in flash. */
static RBRGen4Label scheduleSetConstGroups[] = {"g_1"};
static const RBRGen4LabelList scheduleSetConstGroupList = {
    .size = 1,
    .len = 1,
    .labels = scheduleSetConstGroups,
};

/* The setter only reads the lists, so a caller's `const` lists go through it:
 * this compiles only while that holds. */
TEST_LOGGER4(scheduleSetConstLists)
{
    const RBRGen4Schedule schedule = {
        .label = "s_a",
        .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
    };
    const RBRGen4LabelList onExit = {
        .size = 1,
        .len = 1,
        .labels = (RBRGen4Label[]) {"m1"},
    };

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=g_1 onexit=m1 stream=off castdetection=off "
                       "repeat=off" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err =
        RBRGen4_setSchedule(conn, &schedule, &scheduleSetConstGroupList, NULL, &onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule s_a grouplist=g_1 onexit=m1 stream=off castdetection=off "
                       "repeat=off" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

/* An empty list sends `none`, which clears it. */
TEST_LOGGER4(scheduleSetClearingLists)
{
    RBRGen4Schedule schedule = {
        .label = "s_a",
        .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
    };

    RBRGEN4_LABEL_LIST_DECL(groupList, 1);
    RBRGEN4_LABEL_LIST_DECL(subscheduleList, 1);
    RBRGEN4_LABEL_LIST_DECL(onExit, 1);

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=none subschedulelist=none onexit=none stream=off "
                       "castdetection=off repeat=off" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, &groupList, &subscheduleList, &onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule s_a grouplist=none subschedulelist=none onexit=none stream=off "
                       "castdetection=off repeat=off" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

/* A NULL list is left as it is on the instrument. */
TEST_LOGGER4(scheduleSetSomeLists)
{
    RBRGen4Schedule schedule = {
        .label = "s_a",
        .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
    };

    RBRGen4Label subscheduleBuf[] = {"s_1hz", "s_slow"};
    RBRGen4LabelList subscheduleList = {.size = 2, .len = 2, .labels = subscheduleBuf};

    TestIOBuffers_init(buffers,
                       "schedule s_a subschedulelist=s_1hz|s_slow stream=off castdetection=off "
                       "repeat=off" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, NULL, &subscheduleList, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule s_a subschedulelist=s_1hz|s_slow stream=off castdetection=off "
                       "repeat=off" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

/* A list with an empty label, or a length its array cannot hold, is refused
 * before anything is sent, whichever list it is. */
TEST_LOGGER4(scheduleSetInvalidLists)
{
    RBRGen4Schedule schedule = {
        .label = "s_a",
        .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
    };

    RBRGen4Label goodBuf[] = {"g_1"};
    RBRGen4Label emptyBuf[] = {"s_1hz", ""};
    RBRGen4LabelList good = {.size = 1, .len = 1, .labels = goodBuf};
    RBRGen4LabelList emptyLabel = {.size = 2, .len = 2, .labels = emptyBuf};
    RBRGen4LabelList tooLong = {.size = 1, .len = 2, .labels = goodBuf};
    /* The group list, the sub-schedule list and the exit messages. */
    const RBRGen4LabelList *const cases[][3] = {
        {&emptyLabel, NULL, NULL},
        {&good, &emptyLabel, NULL},
        {&good, &good, &emptyLabel},
        {NULL, &tooLong, NULL},
        {NULL, NULL, &tooLong},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        TestIOBuffers_init(buffers, "", 0);

        RBRGen4Error err =
            RBRGen4_setSchedule(conn, &schedule, cases[i][0], cases[i][1], cases[i][2]);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("", buffers->writeBuffer);
    }

    return true;
}

/* Three lists can make a long command: one which cannot fit the command
 * buffer is reported, not truncated, even when each list would fit alone. A
 * larger buffer then takes it. */
TEST_LOGGER4(scheduleSetListsTooLong)
{
    RBRGen4Schedule schedule = {
        .label = "s_a",
        .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
    };

    /* Each list is three labels of RBRGEN4_LABEL_NAME_MAX characters. */
    RBRGen4Label groupBuf[3];
    RBRGen4Label subscheduleBuf[3];
    RBRGen4Label onExitBuf[3];
    for (int32_t i = 0; i < 3; ++i) {
        memset(groupBuf[i], 'g', RBRGEN4_LABEL_NAME_MAX);
        groupBuf[i][RBRGEN4_LABEL_NAME_MAX] = '\0';
        memset(subscheduleBuf[i], 's', RBRGEN4_LABEL_NAME_MAX);
        subscheduleBuf[i][RBRGEN4_LABEL_NAME_MAX] = '\0';
        memset(onExitBuf[i], 'm', RBRGEN4_LABEL_NAME_MAX);
        onExitBuf[i][RBRGEN4_LABEL_NAME_MAX] = '\0';
    }
    RBRGen4LabelList groupList = {.size = 3, .len = 3, .labels = groupBuf};
    RBRGen4LabelList subscheduleList = {.size = 3, .len = 3, .labels = subscheduleBuf};
    RBRGen4LabelList onExit = {.size = 3, .len = 3, .labels = onExitBuf};
    /* Each list alone: the group list, the sub-schedule list, the exit messages. */
    const RBRGen4LabelList *const alone[][3] = {
        {&groupList, NULL, NULL},
        {NULL, &subscheduleList, NULL},
        {NULL, NULL, &onExit},
    };

    for (size_t i = 0; i < sizeof(alone) / sizeof(alone[0]); ++i) {
        /* The instrument's reply is not checked here: it only has to end the
         * exchange. */
        TestIOBuffers_init(buffers, "schedule s_a" RESPONSE_TERMINATOR, 0);
        RBRGen4Error err =
            RBRGen4_setSchedule(conn, &schedule, alone[i][0], alone[i][1], alone[i][2]);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT(strlen(buffers->writeBuffer) < RBRGEN4_COMMAND_BUFFER_DEFAULT);
    }

    TestIOBuffers_init(buffers, "", 0);
    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, &groupList, &subscheduleList, &onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_COMMAND_TOO_LONG, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    const RBRGen4Environment before = conn->environment;
    uint8_t commandBuffer[2 * RBRGEN4_COMMAND_BUFFER_DEFAULT];
    err = RBRGen4_setCommandBuffer(conn, commandBuffer, sizeof(commandBuffer));
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    TestIOBuffers_init(buffers, "schedule s_a" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_setSchedule(conn, &schedule, &groupList, &subscheduleList, &onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT(strlen(buffers->writeBuffer) > RBRGEN4_COMMAND_BUFFER_DEFAULT);

    err = RBRGen4_setCommandBuffer(conn, before.command, before.commandCapacity);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    return true;
}

TEST_LOGGER4(scheduleSetRepeatCount)
{
    RBRGen4Schedule schedule = {
        .label = "s_a",
        .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
        .repeat = RBRGEN4_SCHEDULE_REPEAT_COUNT_VALUE,
        .repeatCount = 3,
    };

    TestIOBuffers_init(buffers,
                       "schedule s_a stream=off castdetection=off repeat=count "
                       "repeatcount=3" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule s_a stream=off castdetection=off repeat=count "
                       "repeatcount=3" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

/* A count past INT32_MAX is sent exactly. An instrument takes 4294967295 as
 * not set; the library sends it as given. */
TEST_LOGGER4(scheduleSetRepeatCountPastInt32)
{
    const struct {
        int64_t repeatCount;
        const char *command;
    } cases[] = {
        {
            .repeatCount = 3000000000LL,
            .command = "schedule s_a stream=off castdetection=off repeat=count "
                       "repeatcount=3000000000",
        },
        {
            .repeatCount = 4294967295LL,
            .command = "schedule s_a stream=off castdetection=off repeat=count "
                       "repeatcount=4294967295",
        },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        RBRGen4Schedule schedule = {
            .label = "s_a",
            .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
            .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
            .repeat = RBRGEN4_SCHEDULE_REPEAT_COUNT_VALUE,
            .repeatCount = cases[i].repeatCount,
        };

        char response[COMMAND_RESPONSE_SIZE];
        snprintf(response, sizeof(response), "%s" RESPONSE_TERMINATOR, cases[i].command);
        char expected[COMMAND_RESPONSE_SIZE];
        snprintf(expected, sizeof(expected), "%s" COMMAND_TERMINATOR, cases[i].command);
        TestIOBuffers_init(buffers, response, 0);

        RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, NULL, NULL, NULL);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(expected, buffers->writeBuffer);
    }

    return true;
}

/* `repeatcount` is sent only with `repeat=count` and a count that is set: the
 * instrument refuses it with any other rule (ERR-108), and refuses `na`. */
TEST_LOGGER4(scheduleSetRepeatWithoutCount)
{
    const struct {
        RBRGen4ScheduleRepeat repeat;
        int64_t repeatCount;
        const char *command;
    } cases[] = {
        {
            .repeat = RBRGEN4_SCHEDULE_REPEAT_OFF,
            .repeatCount = 5,
            .command = "schedule s_a stream=off castdetection=off repeat=off",
        },
        {
            .repeat = RBRGEN4_SCHEDULE_REPEAT_INF,
            .repeatCount = 5,
            .command = "schedule s_a stream=off castdetection=off repeat=inf",
        },
        {
            .repeat = RBRGEN4_SCHEDULE_REPEAT_COUNT_VALUE,
            .repeatCount = RBRGEN4_NOT_SET,
            .command = "schedule s_a stream=off castdetection=off repeat=count",
        },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        RBRGen4Schedule schedule = {
            .label = "s_a",
            .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
            .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
            .repeat = cases[i].repeat,
            .repeatCount = cases[i].repeatCount,
        };

        char response[COMMAND_RESPONSE_SIZE];
        snprintf(response, sizeof(response), "%s" RESPONSE_TERMINATOR, cases[i].command);
        char expected[COMMAND_RESPONSE_SIZE];
        snprintf(expected, sizeof(expected), "%s" COMMAND_TERMINATOR, cases[i].command);
        TestIOBuffers_init(buffers, response, 0);

        RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, NULL, NULL, NULL);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(expected, buffers->writeBuffer);
    }

    return true;
}

/* The end marker, RBRGEN4_SCHEDULE_REPEAT_COUNT, is not a rule: it and the
 * unknown rule are refused before anything is sent. The rule `count` is
 * RBRGEN4_SCHEDULE_REPEAT_COUNT_VALUE. */
TEST_LOGGER4(scheduleSetUnknownRepeat)
{
    const RBRGen4ScheduleRepeat repeats[] = {
        RBRGEN4_SCHEDULE_REPEAT_COUNT,
        RBRGEN4_UNKNOWN_SCHEDULE_REPEAT,
    };

    for (size_t i = 0; i < sizeof(repeats) / sizeof(repeats[0]); ++i) {
        RBRGen4Schedule schedule = {
            .label = "s_a",
            .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
            .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
            .repeat = repeats[i],
        };

        TestIOBuffers_init(buffers, "", 0);

        RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, NULL, NULL, NULL);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("", buffers->writeBuffer);
    }

    return true;
}

TEST_LOGGER4(scheduleSetWithoutGroupList)
{
    RBRGen4Schedule schedule = {
        .label = "s_cap",
        .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
        .castDetection = true,
    };

    TestIOBuffers_init(
        buffers, "schedule s_cap stream=off castdetection=on repeat=off" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule s_cap stream=off castdetection=on repeat=off" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

/* A schedule streaming over Wi-Fi can be written back as it was read. */
TEST_LOGGER4(scheduleSetWifiStream)
{
    RBRGen4Schedule schedule = {
        .label = "s_a",
        .stream = RBRGEN4_SCHEDULE_STREAM_WIFI,
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
    };

    TestIOBuffers_init(
        buffers, "schedule s_a stream=wifi castdetection=off repeat=off" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule s_a stream=wifi castdetection=off repeat=off" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(scheduleSetUsbStreamStorageOff)
{
    RBRGen4Schedule schedule = {
        .label = "s_a",
        .stream = RBRGEN4_SCHEDULE_STREAM_USB,
        .storage = RBRGEN4_SCHEDULE_STORAGE_OFF,
    };

    TestIOBuffers_init(buffers,
                       "schedule s_a stream=usb storage=off castdetection=off "
                       "repeat=off" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule s_a stream=usb storage=off castdetection=off "
                       "repeat=off" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(scheduleSetWithStorage)
{
    RBRGen4Schedule schedule = {
        .label = "s_a",
        .stream = RBRGEN4_SCHEDULE_STREAM_SERIAL,
        .storage = RBRGEN4_SCHEDULE_STORAGE_ON,
        .castDetection = true,
    };

    RBRGen4Label labelBuf[1];
    RBRGen4LabelList groupList = {
        .size = 1,
        .len = 0,
        .labels = labelBuf,
    };

    TestIOBuffers_init(buffers,
                       "schedule s_a grouplist=none stream=serial storage=on "
                       "castdetection=on repeat=off" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, &groupList, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule s_a grouplist=none stream=serial storage=on "
                       "castdetection=on repeat=off" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(scheduleSetStreamCount)
{
    RBRGen4Schedule schedule = {
        .label = "s_cap",
        .stream = RBRGEN4_SCHEDULE_STREAM_COUNT,
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(scheduleSetStorageCount)
{
    RBRGen4Schedule schedule = {
        .label = "s_cap",
        .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
        .storage = RBRGEN4_SCHEDULE_STORAGE_COUNT,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(scheduleSetUnknownStream)
{
    RBRGen4Schedule schedule = {
        .label = "s_cap",
        .stream = RBRGEN4_UNKNOWN_SCHEDULE_STREAM,
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(scheduleSetUnknownStorage)
{
    RBRGen4Schedule schedule = {
        .label = "s_cap",
        .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
        .storage = RBRGEN4_UNKNOWN_SCHEDULE_STORAGE,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(scheduleSetEmptyLabel)
{
    RBRGen4Schedule schedule = {
        .label = "",
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, NULL, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(scheduleSetEmptyGroupLabel)
{
    RBRGen4Schedule schedule = {
        .label = "s_cap",
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
    };

    RBRGen4Label labelBuf[] = {"g_test", ""};
    RBRGen4LabelList groupList = {
        .size = sizeof(labelBuf) / sizeof(labelBuf[0]),
        .len = 2,
        .labels = labelBuf,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, &groupList, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(scheduleCreate)
{
    TestIOBuffers_init(buffers, "schedule create s_cap" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_createSchedule(conn, "s_cap");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule create s_cap" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(scheduleDelete)
{
    TestIOBuffers_init(buffers, "schedule delete s_cap" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_deleteSchedule(conn, "s_cap");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule delete s_cap" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(scheduleDeleteAll)
{
    TestIOBuffers_init(buffers, "schedule delete all" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_deleteScheduleAll(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("schedule delete all" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

/* `all`, in any case, names every schedule, and a space would send several
 * labels: a create or a delete of one schedule refuses both before the
 * command. */
TEST_LOGGER4(scheduleReservedLabel)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, RBRGen4_createSchedule));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, RBRGen4_deleteSchedule));

    return true;
}

static RBRGen4Error getScheduleLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Schedule schedule = {0};
    TEST_COPY_LABEL(schedule.label, label);
    return RBRGen4_getSchedule(conn, &schedule, NULL, NULL, NULL);
}

static RBRGen4Error setScheduleLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Schedule schedule = {
        .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
        .repeat = RBRGEN4_SCHEDULE_REPEAT_OFF,
    };
    TEST_COPY_LABEL(schedule.label, label);
    return RBRGen4_setSchedule(conn, &schedule, NULL, NULL, NULL);
}

/**
 * \brief Write a schedule with one of its lists holding a first label and
 * \a value.
 *
 * \param [in] conn the instrument connection
 * \param [in] value the list's second entry
 * \param [in] which the list: 0 the groups, 1 the sub-schedules, 2 the exit messages
 * \return the setter's result
 */
static RBRGen4Error setScheduleListEntry(RBRGen4 *conn, const char *value, int which)
{
    const RBRGen4Schedule schedule = {
        .label = "s_1",
        .stream = RBRGEN4_SCHEDULE_STREAM_OFF,
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
        .repeat = RBRGEN4_SCHEDULE_REPEAT_OFF,
    };
    RBRGen4Label labelBuf[] = {"x_1", ""};
    const RBRGen4LabelList list = {
        .size = 2,
        .len = 2,
        .labels = labelBuf,
    };
    TEST_COPY_LABEL(labelBuf[1], value);
    return RBRGen4_setSchedule(conn,
                               &schedule,
                               which == 0 ? &list : NULL,
                               which == 1 ? &list : NULL,
                               which == 2 ? &list : NULL);
}

static RBRGen4Error setScheduleGroup(RBRGen4 *conn, const char *group)
{
    return setScheduleListEntry(conn, group, 0);
}

static RBRGen4Error setScheduleSubschedule(RBRGen4 *conn, const char *subschedule)
{
    return setScheduleListEntry(conn, subschedule, 1);
}

static RBRGen4Error setScheduleExitMessage(RBRGen4 *conn, const char *message)
{
    return setScheduleListEntry(conn, message, 2);
}

/* A schedule's label is checked before the command, by the getter and by the
 * setter, and each entry of every list the setter sends. */
TEST_LOGGER4(scheduleRefusesNonLabels)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, getScheduleLabel));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, setScheduleLabel));
    TEST_ASSERT(TestLabel_acceptsValid(conn, buffers, getScheduleLabel, "schedule"));
    TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, setScheduleGroup));
    TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, setScheduleSubschedule));
    TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, setScheduleExitMessage));
    TEST_ASSERT(TestValue_sendsTokens(
        conn,
        buffers,
        setScheduleGroup,
        "schedule s_1 grouplist=x_1|%s stream=off castdetection=off repeat=off"));
    TEST_ASSERT(TestValue_sendsTokens(
        conn,
        buffers,
        setScheduleSubschedule,
        "schedule s_1 subschedulelist=x_1|%s stream=off castdetection=off repeat=off"));
    TEST_ASSERT(TestValue_sendsTokens(
        conn,
        buffers,
        setScheduleExitMessage,
        "schedule s_1 onexit=x_1|%s stream=off castdetection=off repeat=off"));

    return true;
}

TEST_LOGGER4(scheduleSetCommandTooLong)
{
    /* A command which cannot fit has to be reported, not truncated. */
    RBRGen4Schedule schedule = {
        .label = "s",
        .storage = RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE,
    };

    RBRGen4Label labelBuf[POOL_SIZE];
    RBRGen4LabelList groupList = {
        .size = POOL_SIZE,
        .len = POOL_SIZE,
        .labels = labelBuf,
    };
    for (int32_t i = 0; i < groupList.len; ++i) {
        memset(labelBuf[i], 'g', RBRGEN4_LABEL_NAME_MAX);
        labelBuf[i][RBRGEN4_LABEL_NAME_MAX] = '\0';
    }

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setSchedule(conn, &schedule, &groupList, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_COMMAND_TOO_LONG, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/* The sub-schedule pool, as every pool: only each sub-schedule's label is
 * reported, and the rest of every entry reads as not reported, whatever an
 * earlier read left in it. */
TEST_LOGGER4(subschedulelist)
{
    RBRGEN4_SUBSCHEDULE_POOL_DECL(actual, POOL_SIZE);
    actualBuffer[0].period = 1000;
    actualBuffer[1].windowSize = 2.5f;
    actualBuffer[2].period = 500;
    snprintf(actualBuffer[2].label, sizeof(actualBuffer[2].label), "%s", "s_old");

    TestIOBuffers_init(
        buffers, "subschedule count=2 maxcount=16 list=s_1hz|s_burst" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSubschedulePool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("subschedule" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(2, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("s_1hz", actual.pool[0].label);
    TEST_ASSERT_STR_EQ("s_burst", actual.pool[1].label);
    TEST_ASSERT_EQ(0, actual.pool[0].period, "%" PRIi32);
    TEST_ASSERT(isnan(actual.pool[1].windowSize));
    TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, actual.pool[1].duration, "%" PRIi64);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_UNKNOWN_SUBSCHEDULE_WINDOW, actual.pool[1].window, RBRGen4SubscheduleWindow);
    TEST_ASSERT_STR_EQ("", actual.pool[2].label);
    TEST_ASSERT_EQ(0, actual.pool[2].period, "%" PRIi32);

    return true;
}

TEST_LOGGER4(subschedulelistTooSmall)
{
    RBRGEN4_SUBSCHEDULE_POOL_DECL(actual, 1);

    TestIOBuffers_init(
        buffers, "subschedule count=2 maxcount=16 list=s_1hz|s_burst" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSubschedulePool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("s_1hz", actual.pool[0].label);

    return true;
}

/* A label too long for an entry keeps what fits, and the labels after it are
 * still read. */
TEST_LOGGER4(subschedulelistLabelTooLong)
{
    RBRGEN4_SUBSCHEDULE_POOL_DECL(actual, POOL_SIZE);

    TestIOBuffers_init(buffers,
                       "subschedule count=2 maxcount=16 "
                       "list=ss_label_longer_than_31_characters|s_burst" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSubschedulePool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("ss_label_longer_than_31_charact", actual.pool[0].label);
    TEST_ASSERT_STR_EQ("s_burst", actual.pool[1].label);

    return true;
}

TEST_LOGGER4(subschedulelistEmpty)
{
    /* A `none` list yields an empty pool, and entries left from an earlier
     * read are cleared. */
    RBRGEN4_SUBSCHEDULE_POOL_DECL(actual, POOL_SIZE);
    snprintf(actualBuffer[0].label, sizeof(actualBuffer[0].label), "%s", "s_old");
    actualBuffer[0].period = 1000;
    actual.len = 1;

    TestIOBuffers_init(buffers, "subschedule count=0 maxcount=16 list=none" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSubschedulePool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("", actual.pool[0].label);
    TEST_ASSERT_EQ(0, actual.pool[0].period, "%" PRIi32);

    return true;
}

/* An error reply leaves an empty pool. */
TEST_LOGGER4(subschedulelistFailed)
{
    RBRGEN4_SUBSCHEDULE_POOL_DECL(actual, POOL_SIZE);
    snprintf(actualBuffer[0].label, sizeof(actualBuffer[0].label), "%s", "s_old");
    actual.len = 1;

    TestIOBuffers_init(
        buffers, "ERR-109 feature not available: 'subschedule'" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSubschedulePool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("", actual.pool[0].label);

    return true;
}

TEST_LOGGER4(subscheduleCount)
{
    int32_t count = -1;

    TestIOBuffers_init(buffers, "subschedule count=1" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSubscheduleCount(conn, &count);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("subschedule count" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(1, count, "%" PRIi32);

    return true;
}

TEST_LOGGER4(subscheduleMaxCount)
{
    int32_t maxCount = -1;

    TestIOBuffers_init(buffers, "subschedule maxcount=16" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSubscheduleMaxCount(conn, &maxCount);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("subschedule maxcount" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(16, maxCount, "%" PRIi32);

    return true;
}

TEST_LOGGER4(subscheduleCreate)
{
    TestIOBuffers_init(buffers, "subschedule create s_burst" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_createSubschedule(conn, "s_burst");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("subschedule create s_burst" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(subscheduleCreateInUse)
{
    TestIOBuffers_init(buffers, "ERR-120 's_1hz' is already in use" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_createSubschedule(conn, "s_1hz");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("subschedule create s_1hz" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(subscheduleCreateEmptyLabel)
{
    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_createSubschedule(conn, "");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(subscheduleDelete)
{
    TestIOBuffers_init(buffers, "subschedule delete s_burst" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_deleteSubschedule(conn, "s_burst");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("subschedule delete s_burst" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(subscheduleDeleteEmptyLabel)
{
    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_deleteSubschedule(conn, "");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(subscheduleDeleteAll)
{
    TestIOBuffers_init(buffers, "subschedule delete all" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_deleteSubscheduleAll(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("subschedule delete all" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

/* `all`, in any case, names every sub-schedule, and a space would send
 * several labels: a create or a delete of one sub-schedule refuses both
 * before the command. */
TEST_LOGGER4(subscheduleReservedLabel)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, RBRGen4_createSubschedule));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, RBRGen4_deleteSubschedule));

    return true;
}

static RBRGen4Error getSubscheduleLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Subschedule subschedule = {0};
    TEST_COPY_LABEL(subschedule.label, label);
    return RBRGen4_getSubschedule(conn, &subschedule, NULL, NULL);
}

static RBRGen4Error setSubscheduleLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Subschedule subschedule = {0};
    TEST_COPY_LABEL(subschedule.label, label);
    return RBRGen4_setSubschedule(conn, &subschedule, NULL, NULL);
}

/** \brief Where setSubscheduleValue() puts its value. */
typedef enum TestSubscheduleValue {
    TEST_SUBSCHEDULE_ENTRY_MSG,
    TEST_SUBSCHEDULE_EXIT_MSG,
    TEST_SUBSCHEDULE_WINDOW_REFERENCE,
    TEST_SUBSCHEDULE_ON_ENTRY,
    TEST_SUBSCHEDULE_ON_EXIT,
} TestSubscheduleValue;

/**
 * \brief Write a sub-schedule with \a value as a message, its window
 * reference, or the second entry of a list.
 *
 * \param [in] conn the instrument connection
 * \param [in] value the value
 * \param [in] which where the value goes
 * \return the setter's result
 */
static RBRGen4Error setSubscheduleValue(RBRGen4 *conn, const char *value,
                                        TestSubscheduleValue which)
{
    RBRGen4Subschedule subschedule = {
        .label = "s_1",
    };
    RBRGen4Label labelBuf[] = {"m_1", ""};
    const RBRGen4LabelList list = {
        .size = 2,
        .len = 2,
        .labels = labelBuf,
    };

    switch (which) {
    case TEST_SUBSCHEDULE_ENTRY_MSG:
        subschedule.entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_MESSAGE;
        TEST_COPY_LABEL(subschedule.entryMsg, value);
        break;
    case TEST_SUBSCHEDULE_EXIT_MSG:
        subschedule.exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE;
        TEST_COPY_LABEL(subschedule.exitMsg, value);
        break;
    case TEST_SUBSCHEDULE_WINDOW_REFERENCE:
        subschedule.window = RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE;
        TEST_COPY_LABEL(subschedule.windowReference, value);
        break;
    default:
        TEST_COPY_LABEL(labelBuf[1], value);
        break;
    }
    return RBRGen4_setSubschedule(conn,
                                  &subschedule,
                                  which == TEST_SUBSCHEDULE_ON_ENTRY ? &list : NULL,
                                  which == TEST_SUBSCHEDULE_ON_EXIT ? &list : NULL);
}

static RBRGen4Error setSubscheduleEntryMsg(RBRGen4 *conn, const char *value)
{
    return setSubscheduleValue(conn, value, TEST_SUBSCHEDULE_ENTRY_MSG);
}

static RBRGen4Error setSubscheduleExitMsg(RBRGen4 *conn, const char *value)
{
    return setSubscheduleValue(conn, value, TEST_SUBSCHEDULE_EXIT_MSG);
}

static RBRGen4Error setSubscheduleWindowReference(RBRGen4 *conn, const char *value)
{
    return setSubscheduleValue(conn, value, TEST_SUBSCHEDULE_WINDOW_REFERENCE);
}

static RBRGen4Error setSubscheduleOnEntry(RBRGen4 *conn, const char *value)
{
    return setSubscheduleValue(conn, value, TEST_SUBSCHEDULE_ON_ENTRY);
}

static RBRGen4Error setSubscheduleOnExit(RBRGen4 *conn, const char *value)
{
    return setSubscheduleValue(conn, value, TEST_SUBSCHEDULE_ON_EXIT);
}

/* A sub-schedule's label is checked before the command, by the getter and by
 * the setter, and so are the messages, the window reference and every entry of
 * the lists the setter sends: a space, a carriage return or a line feed in any
 * of them would split the command. */
TEST_LOGGER4(subscheduleRefusesNonLabels)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, getSubscheduleLabel));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, setSubscheduleLabel));
    TEST_ASSERT(TestLabel_acceptsValid(conn, buffers, getSubscheduleLabel, "subschedule"));

    TestLabelFunction *const setters[] = {
        setSubscheduleEntryMsg,
        setSubscheduleExitMsg,
        setSubscheduleWindowReference,
        setSubscheduleOnEntry,
        setSubscheduleOnExit,
    };
    const char *const formats[] = {
        "subschedule s_1 entrycond=message entrymsg=%s exitcond=none period=0 downsampling=off "
        "window=off",
        "subschedule s_1 entrycond=immediate exitcond=message exitmsg=%s period=0 "
        "downsampling=off window=off",
        "subschedule s_1 entrycond=immediate exitcond=none period=0 downsampling=off "
        "window=reference windowsize=0 windowreference=%s windowalign=0 bindirection=either",
        "subschedule s_1 entrycond=immediate exitcond=none period=0 downsampling=off window=off "
        "onentry=m_1|%s",
        "subschedule s_1 entrycond=immediate exitcond=none period=0 downsampling=off window=off "
        "onexit=m_1|%s",
    };
    for (size_t i = 0; i < sizeof(setters) / sizeof(setters[0]); ++i) {
        TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, setters[i]));
        TEST_ASSERT(TestValue_sendsTokens(conn, buffers, setters[i], formats[i]));
    }

    return true;
}

/* A late reply to an earlier create of another sub-schedule, such as one
 * which timed out, is skipped: the reply must echo this one's label. */
TEST_LOGGER4(subscheduleCreateSkipsReplyForAnother)
{
    /* Nothing an earlier test left is read. */
    RBRGen4_resetResponseBuffer(conn);
    TestIOBuffers_init(buffers,
                       "subschedule create s_a" RESPONSE_TERMINATOR
                       "subschedule create s_b" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_createSubschedule(conn, "s_b");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("subschedule create s_b" COMMAND_TERMINATOR, buffers->writeBuffer);
    /* The read buffer is served whole, so it is the line taken that shows
     * which reply was. */
    TEST_ASSERT_STR_EQ("subschedule create s_b", conn->response.response);

    return true;
}

/* Continuous sampling: one sample every second, until the deployment ends.
 * Only the keys that apply are reported, and those that do not read as not
 * set. The schedules that list it are not modelled. */
TEST_LOGGER4(subscheduleContinuous)
{
    RBRGen4Subschedule actual = {
        .label = "s_1hz",
    };

    TestIOBuffers_init(buffers,
                       "subschedule s_1hz schedulelist=s entrycond=immediate exitcond=none "
                       "period=1000 downsampling=off window=off onentry=none "
                       "onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("subschedule s_1hz" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_STR_EQ("s_1hz", actual.label);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE, actual.entryCond, RBRGen4SubscheduleEntryCond);
    TEST_ASSERT_STR_EQ("", actual.entryMsg);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE, actual.exitCond, RBRGen4SubscheduleExitCond);
    TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, actual.duration, "%" PRIi64);
    TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, actual.sampleCount, "%" PRIi64);
    TEST_ASSERT_STR_EQ("", actual.exitMsg);
    TEST_ASSERT_EQ(1000, actual.period, "%" PRIi32);
    TEST_ASSERT_EQ(false, actual.downsampling, "%d");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUBSCHEDULE_WINDOW_OFF, actual.window, RBRGen4SubscheduleWindow);
    TEST_ASSERT(isnan(actual.windowSize));
    TEST_ASSERT_STR_EQ("", actual.windowReference);
    TEST_ASSERT(isnan(actual.windowAlign));
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_EITHER,
                        actual.binDirection,
                        RBRGen4SubscheduleBinDirection);

    return true;
}

/* Whitespace on either side of `=` is accepted, and a client parser must
 * accept both forms in a response: `period = 1000` is not read as 0. */
TEST_LOGGER4(subscheduleSpacedEquals)
{
    const char *responses[] = {
        "subschedule s_1hz schedulelist=s entrycond=immediate exitcond=none "
        "period = 1000 downsampling=off window=off onentry=none onexit=none" RESPONSE_TERMINATOR,
        "subschedule s_1hz schedulelist = s entrycond = immediate exitcond = none "
        "period = 1000 downsampling = off window = off onentry = none "
        "onexit = none" RESPONSE_TERMINATOR,
        NULL,
    };

    for (int i = 0; responses[i] != NULL; ++i) {
        RBRGen4Subschedule actual = {
            .label = "s_1hz",
        };
        TestIOBuffers_init(buffers, responses[i], 0);

        RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, NULL, NULL);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE,
                            actual.entryCond,
                            RBRGen4SubscheduleEntryCond);
        TEST_ASSERT_ENUM_EQ(
            RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE, actual.exitCond, RBRGen4SubscheduleExitCond);
        TEST_ASSERT_EQ(1000, actual.period, "%" PRIi32);
        TEST_ASSERT_ENUM_EQ(
            RBRGEN4_SUBSCHEDULE_WINDOW_OFF, actual.window, RBRGen4SubscheduleWindow);
    }

    return true;
}

/* A late reply to an earlier read of another sub-schedule, such as one which
 * timed out, is skipped rather than read as this sub-schedule's values. */
TEST_LOGGER4(subscheduleSkipsReplyForAnother)
{
    RBRGen4Subschedule actual = {
        .label = "s_b",
    };

    TestIOBuffers_init(buffers,
                       "subschedule s_a schedulelist=s entrycond=immediate exitcond=samplecount "
                       "samplecount=9600 period=31 downsampling=off window=off onentry=none "
                       "onexit=none" RESPONSE_TERMINATOR
                       "subschedule s_b schedulelist=s entrycond=immediate exitcond=none "
                       "period=1000 downsampling=off window=off onentry=none "
                       "onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("subschedule s_b" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE, actual.exitCond, RBRGen4SubscheduleExitCond);
    TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, actual.sampleCount, "%" PRIi64);
    TEST_ASSERT_EQ(1000, actual.period, "%" PRIi32);
    TEST_ASSERT_EQ(buffers->readBufferSize, buffers->readBufferPos, "%" PRIi32);

    return true;
}

/* Burst sampling: 9600 samples at 32Hz, then a wait with no acquisitions. */
TEST_LOGGER4(subscheduleBurst)
{
    RBRGen4Subschedule burst = {
        .label = "s_burst",
    };
    RBRGen4Subschedule wait = {
        .label = "s_wait",
    };

    TestIOBuffers_init(buffers,
                       "subschedule s_burst schedulelist=none entrycond=immediate exitcond=wave "
                       "samplecount=9600 period=31 downsampling=off window=off onentry=none "
                       "onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &burst, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_SUBSCHEDULE_EXIT_COND_WAVE, burst.exitCond, RBRGen4SubscheduleExitCond);
    TEST_ASSERT_EQ((int64_t) 9600, burst.sampleCount, "%" PRIi64);
    TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, burst.duration, "%" PRIi64);
    TEST_ASSERT_EQ(31, burst.period, "%" PRIi32);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUBSCHEDULE_WINDOW_OFF, burst.window, RBRGen4SubscheduleWindow);

    TestIOBuffers_init(buffers,
                       "subschedule s_wait schedulelist=none entrycond=immediate "
                       "exitcond=duration duration=3300000 period=0 downsampling=off window=off "
                       "onentry=none onexit=none" RESPONSE_TERMINATOR,
                       0);

    err = RBRGen4_getSubschedule(conn, &wait, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_SUBSCHEDULE_EXIT_COND_DURATION, wait.exitCond, RBRGen4SubscheduleExitCond);
    TEST_ASSERT_EQ((int64_t) 3300000, wait.duration, "%" PRIi64);
    TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, wait.sampleCount, "%" PRIi64);
    TEST_ASSERT_EQ(0, wait.period, "%" PRIi32);

    return true;
}

/* The API gives `duration` and `samplecount` no maximum: a 30-day duration,
 * or a count past INT32_MAX, reads exactly, whatever the width of long. */
TEST_LOGGER4(subscheduleCountsPastInt32)
{
    const struct {
        const char *response;
        int64_t duration;
        int64_t sampleCount;
    } cases[] = {
        {
            .response = "subschedule s_wait schedulelist=none entrycond=immediate "
                        "exitcond=duration duration=2592000000 period=0 downsampling=off "
                        "window=off onentry=none onexit=none" RESPONSE_TERMINATOR,
            .duration = 2592000000LL,
            .sampleCount = RBRGEN4_NOT_SET,
        },
        {
            .response = "subschedule s_wait schedulelist=none entrycond=immediate "
                        "exitcond=duration duration=4294967295 period=0 downsampling=off "
                        "window=off onentry=none onexit=none" RESPONSE_TERMINATOR,
            .duration = 4294967295LL,
            .sampleCount = RBRGEN4_NOT_SET,
        },
        {
            .response = "subschedule s_wait schedulelist=none entrycond=immediate "
                        "exitcond=samplecount samplecount=3000000000 period=31 downsampling=off "
                        "window=off onentry=none onexit=none" RESPONSE_TERMINATOR,
            .duration = RBRGEN4_NOT_SET,
            .sampleCount = 3000000000LL,
        },
        {
            .response = "subschedule s_wait schedulelist=none entrycond=immediate "
                        "exitcond=samplecount samplecount=4294967295 period=31 downsampling=off "
                        "window=off onentry=none onexit=none" RESPONSE_TERMINATOR,
            .duration = RBRGEN4_NOT_SET,
            .sampleCount = 4294967295LL,
        },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        RBRGen4Subschedule actual = {
            .label = "s_wait",
        };
        TestIOBuffers_init(buffers, cases[i].response, 0);

        RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, NULL, NULL);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_EQ(cases[i].duration, actual.duration, "%" PRIi64);
        TEST_ASSERT_EQ(cases[i].sampleCount, actual.sampleCount, "%" PRIi64);
    }

    return true;
}

/* Averaged sampling: one sample down-sampled from every 9600 acquisitions. */
TEST_LOGGER4(subscheduleTide)
{
    RBRGen4Subschedule actual = {
        .label = "s_avg",
    };

    TestIOBuffers_init(buffers,
                       "subschedule s_avg schedulelist=none entrycond=immediate exitcond=none "
                       "period=31 downsampling=on window=tide windowsize=9600 onentry=none "
                       "onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE, actual.exitCond, RBRGen4SubscheduleExitCond);
    TEST_ASSERT_EQ(31, actual.period, "%" PRIi32);
    TEST_ASSERT_EQ(true, actual.downsampling, "%d");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUBSCHEDULE_WINDOW_TIDE, actual.window, RBRGen4SubscheduleWindow);
    TEST_ASSERT_FLOAT_EQ(9600.0f, actual.windowSize, 0.0f);
    TEST_ASSERT_STR_EQ("", actual.windowReference);
    TEST_ASSERT(isnan(actual.windowAlign));

    return true;
}

/* Binning by a reference channel, entering and exiting on messages. */
TEST_LOGGER4(subscheduleReference)
{
    RBRGen4Subschedule actual = {
        .label = "deep",
    };

    TestIOBuffers_init(buffers,
                       "subschedule deep schedulelist=none entrycond=message entrymsg=p_lte_500 "
                       "exitcond=message exitmsg=p_lte_200 period=1000 downsampling=on "
                       "window=reference windowsize=2.5 "
                       "windowreference=d_ref.mean_f32(pressure_00) windowalign=-1.25 "
                       "bindirection=incrementing onentry=none onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_SUBSCHEDULE_ENTRY_COND_MESSAGE, actual.entryCond, RBRGen4SubscheduleEntryCond);
    TEST_ASSERT_STR_EQ("p_lte_500", actual.entryMsg);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE, actual.exitCond, RBRGen4SubscheduleExitCond);
    TEST_ASSERT_STR_EQ("p_lte_200", actual.exitMsg);
    TEST_ASSERT_EQ(1000, actual.period, "%" PRIi32);
    TEST_ASSERT_EQ(true, actual.downsampling, "%d");
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE, actual.window, RBRGen4SubscheduleWindow);
    TEST_ASSERT_FLOAT_EQ(2.5f, actual.windowSize, 0.0f);
    TEST_ASSERT_STR_EQ("d_ref.mean_f32(pressure_00)", actual.windowReference);
    TEST_ASSERT_FLOAT_EQ(-1.25f, actual.windowAlign, 0.0f);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_INCREMENTING,
                        actual.binDirection,
                        RBRGen4SubscheduleBinDirection);

    return true;
}

/* A number not set yet reads `na`, and a message or reference `null`. */
TEST_LOGGER4(subscheduleNotSet)
{
    const char *const replies[] = {
        "subschedule s_na schedulelist=none entrycond=immediate exitcond=none period=1000 "
        "downsampling=on window=reference windowsize=na windowreference=null windowalign=0 "
        "bindirection=either onentry=none onexit=none" RESPONSE_TERMINATOR,
        "subschedule s_na schedulelist=none entrycond=message entrymsg=null exitcond=message "
        "exitmsg=null period=1000 downsampling=on window=tide windowsize=na onentry=none "
        "onexit=none" RESPONSE_TERMINATOR,
        "subschedule s_na schedulelist=none entrycond=message entrymsg=null exitcond=duration "
        "duration=na period=1000 downsampling=on window=tide windowsize=na onentry=none "
        "onexit=none" RESPONSE_TERMINATOR,
        "subschedule s_na schedulelist=none entrycond=message entrymsg=null exitcond=samplecount "
        "samplecount=na period=1000 downsampling=off window=off onentry=none "
        "onexit=none" RESPONSE_TERMINATOR,
    };

    for (size_t i = 0; i < sizeof(replies) / sizeof(replies[0]); ++i) {
        /* Values left from an earlier read are cleared. */
        RBRGen4Subschedule actual = {
            .label = "s_na",
            .entryMsg = "m_old",
            .exitMsg = "m_old",
            .windowReference = "s_old.temperature_00",
            .duration = 5,
            .sampleCount = 5,
            .windowSize = 5.0f,
            .windowAlign = 5.0f,
            .binDirection = RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_DECREMENTING,
        };

        TestIOBuffers_init(buffers, replies[i], 0);

        RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, NULL, NULL);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("", actual.entryMsg);
        TEST_ASSERT_STR_EQ("", actual.exitMsg);
        TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, actual.duration, "%" PRIi64);
        TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, actual.sampleCount, "%" PRIi64);
        TEST_ASSERT(isnan(actual.windowSize));
        TEST_ASSERT_STR_EQ("", actual.windowReference);
        /* The reference window reports the alignment and direction at their
         * defaults; the other replies leave them out. */
        if (i == 0) {
            TEST_ASSERT_FLOAT_EQ(0.0f, actual.windowAlign, 0.0f);
        } else {
            TEST_ASSERT(isnan(actual.windowAlign));
        }
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_EITHER,
                            actual.binDirection,
                            RBRGen4SubscheduleBinDirection);
    }

    return true;
}

TEST_LOGGER4(subscheduleWithLists)
{
    RBRGen4Subschedule actual = {
        .label = "s_na",
    };
    RBRGEN4_LABEL_LIST_DECL(onEntry, 4);
    RBRGEN4_LABEL_LIST_DECL(onExit, 4);

    TestIOBuffers_init(buffers,
                       "subschedule s_na schedulelist=none entrycond=message entrymsg=null "
                       "exitcond=duration duration=na period=1000 downsampling=on window=tide "
                       "windowsize=na onentry=p_lte_500|p_lte_200 "
                       "onexit=p_lte_200" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, &onEntry, &onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("subschedule s_na" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(2, onEntry.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("p_lte_500", onEntry.labels[0]);
    TEST_ASSERT_STR_EQ("p_lte_200", onEntry.labels[1]);
    TEST_ASSERT_EQ(1, onExit.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("p_lte_200", onExit.labels[0]);

    return true;
}

/* Empty lists are reported as `none`. */
TEST_LOGGER4(subscheduleWithEmptyLists)
{
    RBRGen4Subschedule actual = {
        .label = "s_1hz",
    };
    RBRGEN4_LABEL_LIST_DECL(onEntry, 4);
    RBRGEN4_LABEL_LIST_DECL(onExit, 4);
    onEntry.len = onExit.len = 1;

    TestIOBuffers_init(buffers,
                       "subschedule s_1hz schedulelist=s entrycond=immediate exitcond=none "
                       "period=1000 downsampling=off window=off onentry=none "
                       "onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, &onEntry, &onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, onEntry.len, "%" PRIi32);
    TEST_ASSERT_EQ(0, onExit.len, "%" PRIi32);

    return true;
}

/* A list truncated early in the reply is reported even when the later one
 * fits, and the parameters after it are still read. */
TEST_LOGGER4(subscheduleOnEntryTooSmall)
{
    RBRGen4Subschedule actual = {
        .label = "s_na",
    };
    RBRGEN4_LABEL_LIST_DECL(onEntry, 1);
    RBRGEN4_LABEL_LIST_DECL(onExit, 4);

    TestIOBuffers_init(buffers,
                       "subschedule s_na schedulelist=none entrycond=message entrymsg=null "
                       "exitcond=duration duration=na period=1000 downsampling=on window=tide "
                       "windowsize=na onentry=p_lte_500|p_lte_200 "
                       "onexit=p_lte_200" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, &onEntry, &onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, onEntry.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("p_lte_500", onEntry.labels[0]);
    TEST_ASSERT_EQ(1, onExit.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("p_lte_200", onExit.labels[0]);

    return true;
}

/* A message label too long for its field keeps what fits, and is reported
 * even though the rest of the reply is read. */
TEST_LOGGER4(subscheduleEntryMsgTooLong)
{
    RBRGen4Subschedule actual = {
        .label = "deep",
    };

    TestIOBuffers_init(buffers,
                       "subschedule deep schedulelist=none entrycond=message "
                       "entrymsg=p_lte_500_0123456789012345678901234 exitcond=message "
                       "exitmsg=p_lte_200 period=1000 downsampling=off window=off onentry=none "
                       "onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("p_lte_500_012345678901234567890", actual.entryMsg);
    TEST_ASSERT_STR_EQ("p_lte_200", actual.exitMsg);
    TEST_ASSERT_EQ(1000, actual.period, "%" PRIi32);

    return true;
}

TEST_LOGGER4(subscheduleExitMsgTooLong)
{
    RBRGen4Subschedule actual = {
        .label = "deep",
    };

    TestIOBuffers_init(buffers,
                       "subschedule deep schedulelist=none entrycond=immediate exitcond=message "
                       "exitmsg=p_lte_200_0123456789012345678901234 period=1000 downsampling=off "
                       "window=off onentry=none onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("p_lte_200_012345678901234567890", actual.exitMsg);
    TEST_ASSERT_EQ(1000, actual.period, "%" PRIi32);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUBSCHEDULE_WINDOW_OFF, actual.window, RBRGen4SubscheduleWindow);

    return true;
}

/* A reference one character longer than #RBRGEN4_SCHEDULE_CHANNEL_REFERENCE_MAX. */
TEST_LOGGER4(subscheduleWindowReferenceTooLong)
{
    RBRGen4Subschedule actual = {
        .label = "deep",
    };

    TestIOBuffers_init(
        buffers,
        "subschedule deep schedulelist=none entrycond=immediate exitcond=none period=1000 "
        "downsampling=on window=reference windowsize=1 "
        "windowreference=sch_reference_for_the_window_000.median_f32(conductivity_temperature_"
        "corr00) windowalign=0.5 bindirection=decrementing onentry=none "
        "onexit=none" RESPONSE_TERMINATOR,
        0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ(
        "sch_reference_for_the_window_000.median_f32(conductivity_temperature_corr00",
        actual.windowReference);
    TEST_ASSERT_FLOAT_EQ(0.5f, actual.windowAlign, 0.0f);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_DECREMENTING,
                        actual.binDirection,
                        RBRGen4SubscheduleBinDirection);

    return true;
}

TEST_LOGGER4(subscheduleWithUnknownValues)
{
    RBRGen4Subschedule actual = {
        .label = "deep",
    };

    TestIOBuffers_init(buffers,
                       "subschedule deep schedulelist=none entrycond=sometimes exitcond=sometimes "
                       "period=1000 downsampling=on window=sometimes windowsize=1 "
                       "bindirection=sometimes onentry=none onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_UNKNOWN_SUBSCHEDULE_ENTRY_COND, actual.entryCond, RBRGen4SubscheduleEntryCond);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_UNKNOWN_SUBSCHEDULE_EXIT_COND, actual.exitCond, RBRGen4SubscheduleExitCond);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_UNKNOWN_SUBSCHEDULE_WINDOW, actual.window, RBRGen4SubscheduleWindow);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_SUBSCHEDULE_BIN_DIRECTION,
                        actual.binDirection,
                        RBRGen4SubscheduleBinDirection);

    return true;
}

TEST_LOGGER4(subscheduleFailed)
{
    RBRGen4Subschedule actual = {
        .label = "s_nosuch",
        .period = 1000,
    };

    TestIOBuffers_init(
        buffers, "ERR-117 's_nosuch' is not a known qualifier" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &actual, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("s_nosuch", actual.label);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_UNKNOWN_SUBSCHEDULE_ENTRY_COND, actual.entryCond, RBRGen4SubscheduleEntryCond);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_UNKNOWN_SUBSCHEDULE_EXIT_COND, actual.exitCond, RBRGen4SubscheduleExitCond);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_UNKNOWN_SUBSCHEDULE_WINDOW, actual.window, RBRGen4SubscheduleWindow);
    TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, actual.duration, "%" PRIi64);
    TEST_ASSERT_EQ((int64_t) RBRGEN4_NOT_SET, actual.sampleCount, "%" PRIi64);
    TEST_ASSERT_EQ(0, actual.period, "%" PRIi32);
    TEST_ASSERT(isnan(actual.windowSize));
    TEST_ASSERT(isnan(actual.windowAlign));

    return true;
}

TEST_LOGGER4(subscheduleEmptyLabel)
{
    /* An empty label is refused before the command. */
    RBRGen4Subschedule subschedule = {
        .label = "",
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &subschedule, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/**
 * \brief Write a sub-schedule and check the command sent, the instrument
 * echoing it.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] buffers the test I/O buffers
 * \param [in] subschedule the sub-schedule to write
 * \param [in] onEntry the entry messages to write, or `NULL`
 * \param [in] onExit the exit messages to write, or `NULL`
 * \param [in] command the command expected, without its terminator
 * \return whether the command was accepted and is the one expected
 */
static bool test_setSubschedule(RBRGen4 *conn, TestIOBuffers *buffers,
                                const RBRGen4Subschedule *subschedule,
                                const RBRGen4LabelList *onEntry, const RBRGen4LabelList *onExit,
                                const char *command)
{
    char response[COMMAND_RESPONSE_SIZE];
    char expected[COMMAND_RESPONSE_SIZE];
    rbr_prepareCommandResponse(command, expected, response);
    TestIOBuffers_init(buffers, response, 0);

    RBRGen4Error err = RBRGen4_setSubschedule(conn, subschedule, onEntry, onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ(expected, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(subscheduleSetContinuous)
{
    const RBRGen4Subschedule subschedule = {
        .label = "s_1hz",
        .entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE,
        .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE,
        .period = 1000,
        .downsampling = false,
        .window = RBRGEN4_SUBSCHEDULE_WINDOW_OFF,
    };

    return test_setSubschedule(conn,
                               buffers,
                               &subschedule,
                               NULL,
                               NULL,
                               "subschedule s_1hz entrycond=immediate exitcond=none period=1000 "
                               "downsampling=off window=off");
}

TEST_LOGGER4(subscheduleSetBurst)
{
    const RBRGen4Subschedule burst = {
        .label = "s_burst",
        .entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE,
        .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_WAVE,
        .sampleCount = 9600,
        .period = 31,
        .window = RBRGEN4_SUBSCHEDULE_WINDOW_OFF,
    };
    const RBRGen4Subschedule wait = {
        .label = "s_wait",
        .entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE,
        .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_DURATION,
        .duration = 3300000,
        .period = 0,
        .window = RBRGEN4_SUBSCHEDULE_WINDOW_OFF,
    };

    return test_setSubschedule(conn,
                               buffers,
                               &burst,
                               NULL,
                               NULL,
                               "subschedule s_burst entrycond=immediate exitcond=wave "
                               "samplecount=9600 period=31 downsampling=off window=off") &&
           test_setSubschedule(conn,
                               buffers,
                               &wait,
                               NULL,
                               NULL,
                               "subschedule s_wait entrycond=immediate exitcond=duration "
                               "duration=3300000 period=0 downsampling=off window=off");
}

/* A 30-day duration, or a count past INT32_MAX, is sent exactly. The L4
 * firmware takes 4294967295 as not set; the library sends it as given. */
TEST_LOGGER4(subscheduleSetCountsPastInt32)
{
    const struct {
        RBRGen4SubscheduleExitCond exitCond;
        int64_t duration;
        int64_t sampleCount;
        const char *command;
    } cases[] = {
        {
            .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_DURATION,
            .duration = 2592000000LL,
            .sampleCount = RBRGEN4_NOT_SET,
            .command = "subschedule s_wait entrycond=immediate exitcond=duration "
                       "duration=2592000000 period=0 downsampling=off window=off",
        },
        {
            .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_DURATION,
            .duration = 4294967295LL,
            .sampleCount = RBRGEN4_NOT_SET,
            .command = "subschedule s_wait entrycond=immediate exitcond=duration "
                       "duration=4294967295 period=0 downsampling=off window=off",
        },
        {
            .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_SAMPLECOUNT,
            .duration = RBRGEN4_NOT_SET,
            .sampleCount = 3000000000LL,
            .command = "subschedule s_wait entrycond=immediate exitcond=samplecount "
                       "samplecount=3000000000 period=0 downsampling=off window=off",
        },
        {
            .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_SAMPLECOUNT,
            .duration = RBRGEN4_NOT_SET,
            .sampleCount = 4294967295LL,
            .command = "subschedule s_wait entrycond=immediate exitcond=samplecount "
                       "samplecount=4294967295 period=0 downsampling=off window=off",
        },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const RBRGen4Subschedule subschedule = {
            .label = "s_wait",
            .entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE,
            .exitCond = cases[i].exitCond,
            .duration = cases[i].duration,
            .sampleCount = cases[i].sampleCount,
            .period = 0,
            .window = RBRGEN4_SUBSCHEDULE_WINDOW_OFF,
        };

        if (!test_setSubschedule(conn, buffers, &subschedule, NULL, NULL, cases[i].command)) {
            return false;
        }
    }

    return true;
}

TEST_LOGGER4(subscheduleSetTide)
{
    /* Averaging without a pause, and averaging one burst before a wait. */
    const RBRGen4Subschedule average = {
        .label = "s_avg",
        .entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE,
        .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE,
        .period = 31,
        .downsampling = true,
        .window = RBRGEN4_SUBSCHEDULE_WINDOW_TIDE,
        .windowSize = 9600.0f,
    };
    const RBRGen4Subschedule averageBurst = {
        .label = "s_avg",
        .entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE,
        .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_SAMPLECOUNT,
        .sampleCount = 1,
        .period = 31,
        .downsampling = true,
        .window = RBRGEN4_SUBSCHEDULE_WINDOW_SAMPLECOUNT,
        .windowSize = 9600.0f,
    };

    return test_setSubschedule(conn,
                               buffers,
                               &average,
                               NULL,
                               NULL,
                               "subschedule s_avg entrycond=immediate exitcond=none period=31 "
                               "downsampling=on window=tide windowsize=9600") &&
           test_setSubschedule(conn,
                               buffers,
                               &averageBurst,
                               NULL,
                               NULL,
                               "subschedule s_avg entrycond=immediate exitcond=samplecount "
                               "samplecount=1 period=31 downsampling=on window=samplecount "
                               "windowsize=9600");
}

TEST_LOGGER4(subscheduleSetReference)
{
    const RBRGen4Subschedule subschedule = {
        .label = "deep",
        .entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_MESSAGE,
        .entryMsg = "p_lte_500",
        .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE,
        .exitMsg = "p_lte_200",
        .period = 1000,
        .downsampling = true,
        .window = RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE,
        .windowSize = 1.0f,
        .windowReference = "d_ref.mean_f32(pressure_00)",
        .windowAlign = 0.5f,
        .binDirection = RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_DECREMENTING,
    };

    return test_setSubschedule(conn,
                               buffers,
                               &subschedule,
                               NULL,
                               NULL,
                               "subschedule deep entrycond=message entrymsg=p_lte_500 "
                               "exitcond=message exitmsg=p_lte_200 period=1000 downsampling=on "
                               "window=reference windowsize=1 "
                               "windowreference=d_ref.mean_f32(pressure_00) windowalign=0.5 "
                               "bindirection=decrementing");
}

/* A sub-schedule read back from the instrument is written back unchanged.
 * With its lists, this one makes a command longer than the default command
 * buffer: that is reported, not truncated, and a larger buffer takes it. */
TEST_LOGGER4(subscheduleSetAsRead)
{
    RBRGen4Subschedule subschedule = {
        .label = "deep",
    };
    RBRGEN4_LABEL_LIST_DECL(onEntry, 4);
    RBRGEN4_LABEL_LIST_DECL(onExit, 4);

    TestIOBuffers_init(
        buffers,
        "subschedule deep schedulelist=none entrycond=message entrymsg=p_lte_500 "
        "exitcond=message exitmsg=p_lte_200 period=1000 downsampling=on "
        "window=reference windowsize=2.5 "
        "windowreference=d_ref.mean_f32(pressure_00) windowalign=-1.25 "
        "bindirection=incrementing onentry=none onexit=p_lte_200" RESPONSE_TERMINATOR,
        0);
    RBRGen4Error err = RBRGen4_getSubschedule(conn, &subschedule, &onEntry, &onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_setSubschedule(conn, &subschedule, &onEntry, &onExit);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_COMMAND_TOO_LONG, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    const RBRGen4Environment before = conn->environment;
    uint8_t commandBuffer[2 * RBRGEN4_COMMAND_BUFFER_DEFAULT];
    err = RBRGen4_setCommandBuffer(conn, commandBuffer, sizeof(commandBuffer));
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    bool sent = test_setSubschedule(conn,
                                    buffers,
                                    &subschedule,
                                    &onEntry,
                                    &onExit,
                                    "subschedule deep entrycond=message entrymsg=p_lte_500 "
                                    "exitcond=message exitmsg=p_lte_200 period=1000 "
                                    "downsampling=on window=reference windowsize=2.5 "
                                    "windowreference=d_ref.mean_f32(pressure_00) "
                                    "windowalign=-1.25 bindirection=incrementing onentry=none "
                                    "onexit=p_lte_200");

    err = RBRGen4_setCommandBuffer(conn, before.command, before.commandCapacity);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    return sent;
}

/**
 * \brief Write \a subschedule with the given options, through a command
 * buffer of \a capacity bytes.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] buffers the test I/O buffers
 * \param [in,out] subschedule the sub-schedule; its options are set here
 * \param [in] options the entry condition, exit condition, window and bin direction, in that order
 * \param [in] capacity the command buffer's capacity, at most #RBRGEN4_SUBSCHEDULE_COMMAND_MAX + 1
 * \param [out] length the length of the command sent, or 0
 * \return the setter's result, or the first error of RBRGen4_setCommandBuffer()
 */
static RBRGen4Error test_setSubscheduleWithin(RBRGen4 *conn, TestIOBuffers *buffers,
                                              RBRGen4Subschedule *subschedule, const int options[4],
                                              int32_t capacity, int *length)
{
    uint8_t commandBuffer[RBRGEN4_SUBSCHEDULE_COMMAND_MAX + 1];
    const RBRGen4Environment before = conn->environment;
    RBRGen4Error err = RBRGen4_setCommandBuffer(conn, commandBuffer, capacity);
    if (err != RBRGEN4_SUCCESS) {
        return err;
    }

    subschedule->entryCond = (RBRGen4SubscheduleEntryCond) options[0];
    subschedule->exitCond = (RBRGen4SubscheduleExitCond) options[1];
    subschedule->window = (RBRGen4SubscheduleWindow) options[2];
    subschedule->binDirection = (RBRGen4SubscheduleBinDirection) options[3];
    /* The instrument's reply is not checked here: it only has to end the
     * exchange, which it does by echoing the sub-schedule's label. */
    TestIOBuffers_init(
        buffers, "subschedule sssssssssssssssssssssssssssssss" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_setSubschedule(conn, subschedule, NULL, NULL);
    *length = (int) strlen(buffers->writeBuffer);

    /* The buffer is this function's: the connection must not keep it. */
    RBRGen4Error restoreErr =
        RBRGen4_setCommandBuffer(conn, before.command, before.commandCapacity);
    return err != RBRGEN4_SUCCESS ? err : restoreErr;
}

/* The longest command RBRGen4_setSubschedule() sends before its lists is
 * RBRGEN4_SUBSCHEDULE_COMMAND_MAX characters, its terminator included: with
 * every condition, window and bin direction, and the longest value of every
 * parameter the setter sends, the command fits a buffer of
 * RBRGEN4_SUBSCHEDULE_COMMAND_MAX + 1 bytes, and the longest one does not fit
 * a byte fewer. The setter does not bound the period, so the longest is
 * INT32_MIN's: with a period the instrument accepts (at most 86400000), it is
 * 3 characters shorter. */
TEST_LOGGER4(subscheduleSetLongest)
{
    RBRGen4Subschedule subschedule = {
        .period = INT32_MIN,
        .downsampling = false,
        .duration = INT64_MIN,
        .sampleCount = INT64_MIN,
        /* `%.9g` writes no float in more than 15 characters. */
        .windowSize = -1.17549435e-38f,
        .windowAlign = -1.17549435e-38f,
    };
    memset(subschedule.label, 's', RBRGEN4_LABEL_NAME_MAX);
    memset(subschedule.entryMsg, 'm', RBRGEN4_LABEL_NAME_MAX);
    memset(subschedule.exitMsg, 'n', RBRGEN4_LABEL_NAME_MAX);
    memset(subschedule.windowReference, 'r', RBRGEN4_SCHEDULE_CHANNEL_REFERENCE_MAX);

    TEST_ASSERT(RBRGEN4_SUBSCHEDULE_COMMAND_MAX + 1 > RBRGEN4_COMMAND_BUFFER_DEFAULT);
    TestIOBuffers_init(buffers, "", 0);
    subschedule.entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_MESSAGE;
    subschedule.exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE;
    subschedule.window = RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE;
    RBRGen4Error err = RBRGen4_setSubschedule(conn, &subschedule, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_COMMAND_TOO_LONG, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    int longest = 0;
    int options[4];
    for (options[0] = 0; options[0] < RBRGEN4_SUBSCHEDULE_ENTRY_COND_COUNT; ++options[0]) {
        for (options[1] = 0; options[1] < RBRGEN4_SUBSCHEDULE_EXIT_COND_COUNT; ++options[1]) {
            for (options[2] = 0; options[2] < RBRGEN4_SUBSCHEDULE_WINDOW_COUNT; ++options[2]) {
                for (options[3] = 0; options[3] < RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_COUNT;
                     ++options[3]) {
                    int length = 0;
                    err = test_setSubscheduleWithin(conn,
                                                    buffers,
                                                    &subschedule,
                                                    options,
                                                    RBRGEN4_SUBSCHEDULE_COMMAND_MAX + 1,
                                                    &length);
                    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
                    if (length > longest) {
                        longest = length;
                    }
                }
            }
        }
    }
    TEST_ASSERT_EQ(RBRGEN4_SUBSCHEDULE_COMMAND_MAX, longest, "%d");

    /* The longest: both messages and a reference window. */
    const int longestOptions[4] = {
        RBRGEN4_SUBSCHEDULE_ENTRY_COND_MESSAGE,
        RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE,
        RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE,
        RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_INCREMENTING,
    };
    int length = 0;
    err = test_setSubscheduleWithin(
        conn, buffers, &subschedule, longestOptions, RBRGEN4_SUBSCHEDULE_COMMAND_MAX + 1, &length);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(RBRGEN4_SUBSCHEDULE_COMMAND_MAX, length, "%d");
    TEST_ASSERT(strstr(buffers->writeBuffer, " period=-2147483648 ") != NULL);
    TEST_ASSERT(strstr(buffers->writeBuffer, " windowsize=-1.17549435e-38 ") != NULL);
    TEST_ASSERT(strstr(buffers->writeBuffer, " downsampling=off ") != NULL);

    err = test_setSubscheduleWithin(
        conn, buffers, &subschedule, longestOptions, RBRGEN4_SUBSCHEDULE_COMMAND_MAX, &length);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_COMMAND_TOO_LONG, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, length, "%d");

    return true;
}

/* Reals which are not binary fractions travel in the instrument's own form,
 * `%.9g`, exponent included: the firmware reads both forms back as it was
 * sent them. */
TEST_LOGGER4(subscheduleRealForms)
{
    RBRGen4Subschedule subschedule = {
        .label = "s_real",
    };

    TestIOBuffers_init(buffers,
                       "subschedule s_real schedulelist=none entrycond=immediate exitcond=none "
                       "period=1000 downsampling=on window=reference windowsize=0.100000001 "
                       "windowreference=d_ref.mean_f32(pressure_00) windowalign=9.99999975e-05 "
                       "bindirection=either onentry=none onexit=none" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getSubschedule(conn, &subschedule, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_FLOAT_EQ(0.1f, subschedule.windowSize, 0.0f);
    TEST_ASSERT_FLOAT_EQ(1e-4f, subschedule.windowAlign, 0.0f);

    if (!test_setSubschedule(conn,
                             buffers,
                             &subschedule,
                             NULL,
                             NULL,
                             "subschedule s_real entrycond=immediate exitcond=none period=1000 "
                             "downsampling=on window=reference windowsize=0.100000001 "
                             "windowreference=d_ref.mean_f32(pressure_00) "
                             "windowalign=9.99999975e-05 bindirection=either")) {
        return false;
    }

    subschedule.windowSize = 1e-4f;
    subschedule.windowAlign = 0.1f;
    return test_setSubschedule(conn,
                               buffers,
                               &subschedule,
                               NULL,
                               NULL,
                               "subschedule s_real entrycond=immediate exitcond=none period=1000 "
                               "downsampling=on window=reference windowsize=9.99999975e-05 "
                               "windowreference=d_ref.mean_f32(pressure_00) "
                               "windowalign=0.100000001 bindirection=either");
}

TEST_LOGGER4(subscheduleSetLists)
{
    const RBRGen4Subschedule subschedule = {
        .label = "s_na",
        .entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE,
        .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE,
        .period = 1000,
        .window = RBRGEN4_SUBSCHEDULE_WINDOW_OFF,
    };
    RBRGen4Label onEntryBuf[] = {"p_lte_500", "p_lte_200"};
    RBRGen4Label onExitBuf[] = {"p_lte_200"};
    RBRGen4LabelList onEntry = {.size = 2, .len = 2, .labels = onEntryBuf};
    RBRGen4LabelList onExit = {.size = 1, .len = 1, .labels = onExitBuf};
    RBRGen4LabelList empty = {.size = 1, .len = 0, .labels = onExitBuf};

    return test_setSubschedule(conn,
                               buffers,
                               &subschedule,
                               &onEntry,
                               &onExit,
                               "subschedule s_na entrycond=immediate exitcond=none period=1000 "
                               "downsampling=off window=off onentry=p_lte_500|p_lte_200 "
                               "onexit=p_lte_200") &&
           test_setSubschedule(conn,
                               buffers,
                               &subschedule,
                               &empty,
                               &empty,
                               "subschedule s_na entrycond=immediate exitcond=none period=1000 "
                               "downsampling=off window=off onentry=none onexit=none") &&
           test_setSubschedule(conn,
                               buffers,
                               &subschedule,
                               /* A NULL list is left as it is on the instrument. */
                               NULL,
                               &onExit,
                               "subschedule s_na entrycond=immediate exitcond=none period=1000 "
                               "downsampling=off window=off onexit=p_lte_200");
}

/** \brief A message list an application keeps constant, as in flash. */
static RBRGen4Label subscheduleSetConstMessages[] = {"p_lte_200"};
static const RBRGen4LabelList subscheduleSetConstOnExit = {
    .size = 1,
    .len = 1,
    .labels = subscheduleSetConstMessages,
};

/* The setter only reads the lists, so a caller's `const` lists go through it:
 * this compiles only while that holds. */
TEST_LOGGER4(subscheduleSetConstLists)
{
    const RBRGen4Subschedule subschedule = {
        .label = "s_na",
        .entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE,
        .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE,
        .period = 1000,
        .window = RBRGEN4_SUBSCHEDULE_WINDOW_OFF,
    };
    const RBRGen4LabelList onEntry = {
        .size = 1,
        .len = 1,
        .labels = (RBRGen4Label[]) {"p_lte_500"},
    };

    return test_setSubschedule(conn,
                               buffers,
                               &subschedule,
                               &onEntry,
                               &subscheduleSetConstOnExit,
                               "subschedule s_na entrycond=immediate exitcond=none period=1000 "
                               "downsampling=off window=off onentry=p_lte_500 onexit=p_lte_200");
}

/* A key is sent only with the condition or window it applies to: the
 * instrument refuses it otherwise (ERR-108). */
TEST_LOGGER4(subscheduleSetKeysThatDoNotApply)
{
    const RBRGen4Subschedule base = {
        .label = "s_ord",
        .entryMsg = "p_lte_500",
        .duration = 60000,
        .sampleCount = 3,
        .exitMsg = "p_lte_200",
        .period = 1000,
        .windowSize = 4.0f,
        .windowReference = "d_ref.mean_f32(pressure_00)",
        .windowAlign = 0.5f,
        .binDirection = RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_DECREMENTING,
    };
    const struct {
        RBRGen4SubscheduleExitCond exitCond;
        RBRGen4SubscheduleWindow window;
        const char *command;
    } cases[] = {
        {
            .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE,
            .window = RBRGEN4_SUBSCHEDULE_WINDOW_OFF,
            .command = "subschedule s_ord entrycond=immediate exitcond=none period=1000 "
                       "downsampling=off window=off",
        },
        {
            .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_DURATION,
            .window = RBRGEN4_SUBSCHEDULE_WINDOW_SAMPLECOUNT,
            .command = "subschedule s_ord entrycond=immediate exitcond=duration duration=60000 "
                       "period=1000 downsampling=off window=samplecount windowsize=4",
        },
        {
            .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_SAMPLECOUNT,
            .window = RBRGEN4_SUBSCHEDULE_WINDOW_TIDE,
            .command = "subschedule s_ord entrycond=immediate exitcond=samplecount "
                       "samplecount=3 period=1000 downsampling=off window=tide windowsize=4",
        },
        {
            .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_WAVE,
            .window = RBRGEN4_SUBSCHEDULE_WINDOW_OFF,
            .command = "subschedule s_ord entrycond=immediate exitcond=wave samplecount=3 "
                       "period=1000 downsampling=off window=off",
        },
        {
            .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE,
            .window = RBRGEN4_SUBSCHEDULE_WINDOW_OFF,
            .command = "subschedule s_ord entrycond=immediate exitcond=message "
                       "exitmsg=p_lte_200 period=1000 downsampling=off window=off",
        },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        RBRGen4Subschedule subschedule = base;
        subschedule.exitCond = cases[i].exitCond;
        subschedule.window = cases[i].window;

        if (!test_setSubschedule(conn, buffers, &subschedule, NULL, NULL, cases[i].command)) {
            return false;
        }
    }

    return true;
}

/* A value not set is not sent: the instrument refuses `na` (ERR-115). */
TEST_LOGGER4(subscheduleSetNotSet)
{
    const RBRGen4Subschedule messages = {
        .label = "s_na",
        .entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_MESSAGE,
        .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE,
        .period = 1000,
        .window = RBRGEN4_SUBSCHEDULE_WINDOW_OFF,
    };
    const RBRGen4Subschedule duration = {
        .label = "s_na",
        .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_DURATION,
        .duration = RBRGEN4_NOT_SET,
        .period = 1000,
        .window = RBRGEN4_SUBSCHEDULE_WINDOW_OFF,
    };
    const RBRGen4Subschedule sampleCount = {
        .label = "s_na",
        .exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_SAMPLECOUNT,
        .sampleCount = RBRGEN4_NOT_SET,
        .period = 1000,
        .window = RBRGEN4_SUBSCHEDULE_WINDOW_OFF,
    };
    const RBRGen4Subschedule reference = {
        .label = "s_na",
        .period = 1000,
        .downsampling = true,
        .window = RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE,
        .windowSize = NAN,
        .windowAlign = NAN,
    };

    return test_setSubschedule(conn,
                               buffers,
                               &messages,
                               NULL,
                               NULL,
                               "subschedule s_na entrycond=message exitcond=message period=1000 "
                               "downsampling=off window=off") &&
           test_setSubschedule(conn,
                               buffers,
                               &duration,
                               NULL,
                               NULL,
                               "subschedule s_na entrycond=immediate exitcond=duration "
                               "period=1000 downsampling=off window=off") &&
           test_setSubschedule(conn,
                               buffers,
                               &sampleCount,
                               NULL,
                               NULL,
                               "subschedule s_na entrycond=immediate exitcond=samplecount "
                               "period=1000 downsampling=off window=off") &&
           test_setSubschedule(conn,
                               buffers,
                               &reference,
                               NULL,
                               NULL,
                               "subschedule s_na entrycond=immediate exitcond=none period=1000 "
                               "downsampling=on window=reference bindirection=either");
}

/* An unknown condition, window or direction is refused before anything is
 * sent; a direction is checked only where it is sent. */
TEST_LOGGER4(subscheduleSetUnknownValues)
{
    const RBRGen4Subschedule base = {
        .label = "s_a",
        .period = 1000,
    };
    RBRGen4Subschedule cases[8];
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        cases[i] = base;
    }
    cases[0].entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_COUNT;
    cases[1].entryCond = RBRGEN4_UNKNOWN_SUBSCHEDULE_ENTRY_COND;
    cases[2].exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_COUNT;
    cases[3].exitCond = RBRGEN4_UNKNOWN_SUBSCHEDULE_EXIT_COND;
    cases[4].window = RBRGEN4_SUBSCHEDULE_WINDOW_COUNT;
    cases[5].window = RBRGEN4_UNKNOWN_SUBSCHEDULE_WINDOW;
    cases[6].window = RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE;
    cases[6].binDirection = RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_COUNT;
    cases[7].window = RBRGEN4_SUBSCHEDULE_WINDOW_REFERENCE;
    cases[7].binDirection = RBRGEN4_UNKNOWN_SUBSCHEDULE_BIN_DIRECTION;

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        TestIOBuffers_init(buffers, "", 0);

        RBRGen4Error err = RBRGen4_setSubschedule(conn, &cases[i], NULL, NULL);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("", buffers->writeBuffer);
    }

    /* A direction read as unknown does not stop a write without a reference window. */
    RBRGen4Subschedule unsent = base;
    unsent.binDirection = RBRGEN4_UNKNOWN_SUBSCHEDULE_BIN_DIRECTION;
    return test_setSubschedule(conn,
                               buffers,
                               &unsent,
                               NULL,
                               NULL,
                               "subschedule s_a entrycond=immediate exitcond=none period=1000 "
                               "downsampling=off window=off");
}

TEST_LOGGER4(subscheduleSetEmptyLabel)
{
    const RBRGen4Subschedule subschedule = {
        .label = "",
        .period = 1000,
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setSubschedule(conn, &subschedule, NULL, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/* A list with an empty label, or a length its array cannot hold, is refused
 * before anything is sent, whichever list it is. */
TEST_LOGGER4(subscheduleSetInvalidLists)
{
    const RBRGen4Subschedule subschedule = {
        .label = "s_na",
        .period = 1000,
    };

    RBRGen4Label goodBuf[] = {"p_lte_500"};
    RBRGen4Label emptyBuf[] = {"p_lte_500", ""};
    RBRGen4LabelList good = {.size = 1, .len = 1, .labels = goodBuf};
    RBRGen4LabelList emptyLabel = {.size = 2, .len = 2, .labels = emptyBuf};
    RBRGen4LabelList tooLong = {.size = 1, .len = 2, .labels = goodBuf};
    /* The entry messages and the exit messages. */
    const RBRGen4LabelList *const cases[][2] = {
        {&emptyLabel, NULL},
        {&good, &emptyLabel},
        {&tooLong, NULL},
        {NULL, &tooLong},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        TestIOBuffers_init(buffers, "", 0);

        RBRGen4Error err = RBRGen4_setSubschedule(conn, &subschedule, cases[i][0], cases[i][1]);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("", buffers->writeBuffer);
    }

    return true;
}

/* The message pool, as every pool: only each message's label is reported,
 * and the rest of every entry reads as not reported, whatever an earlier read
 * left in it. */
TEST_LOGGER4(messagelist)
{
    RBRGEN4_MESSAGE_POOL_DECL(actual, POOL_SIZE);
    actualBuffer[0].value = 2.5f;
    actualBuffer[1].storage = true;
    actualBuffer[2].value = 1.0f;
    snprintf(actualBuffer[2].label, sizeof(actualBuffer[2].label), "%s", "m_old");

    TestIOBuffers_init(
        buffers, "message count=2 maxcount=4 list=m_pure|valve_atm" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getMessagePool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("message" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(2, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("m_pure", actual.pool[0].label);
    TEST_ASSERT_STR_EQ("valve_atm", actual.pool[1].label);
    TEST_ASSERT(isnan(actual.pool[0].value));
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_UNKNOWN_MESSAGE_CLASS, actual.pool[0].messageClass, RBRGen4MessageClass);
    TEST_ASSERT_EQ(false, actual.pool[1].storage, "%d");
    TEST_ASSERT_STR_EQ("", actual.pool[2].label);
    TEST_ASSERT_FLOAT_EQ(0.0f, actual.pool[2].value, 0.0f);

    return true;
}

TEST_LOGGER4(messagelistTooSmall)
{
    RBRGEN4_MESSAGE_POOL_DECL(actual, 1);

    TestIOBuffers_init(
        buffers, "message count=2 maxcount=4 list=m_pure|valve_atm" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getMessagePool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("m_pure", actual.pool[0].label);

    return true;
}

/* A label too long for an entry keeps what fits, and the labels after it are
 * still read. */
TEST_LOGGER4(messagelistLabelTooLong)
{
    RBRGEN4_MESSAGE_POOL_DECL(actual, POOL_SIZE);

    TestIOBuffers_init(buffers,
                       "message count=2 maxcount=4 "
                       "list=mm_label_longer_than_31_characters|valve_atm" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getMessagePool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("mm_label_longer_than_31_charact", actual.pool[0].label);
    TEST_ASSERT_STR_EQ("valve_atm", actual.pool[1].label);

    return true;
}

TEST_LOGGER4(messagelistEmpty)
{
    /* A `none` list yields an empty pool, and entries left from an earlier
     * read are cleared. */
    RBRGEN4_MESSAGE_POOL_DECL(actual, POOL_SIZE);
    snprintf(actualBuffer[0].label, sizeof(actualBuffer[0].label), "%s", "m_old");
    actualBuffer[0].value = 2.5f;
    actual.len = 1;

    TestIOBuffers_init(buffers, "message count=0 maxcount=4 list=none" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getMessagePool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("", actual.pool[0].label);
    TEST_ASSERT_FLOAT_EQ(0.0f, actual.pool[0].value, 0.0f);

    return true;
}

/* An error reply leaves an empty pool. */
TEST_LOGGER4(messagelistFailed)
{
    RBRGEN4_MESSAGE_POOL_DECL(actual, POOL_SIZE);
    snprintf(actualBuffer[0].label, sizeof(actualBuffer[0].label), "%s", "m_old");
    actual.len = 1;

    TestIOBuffers_init(buffers, "ERR-109 feature not available: 'message'" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getMessagePool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("", actual.pool[0].label);

    return true;
}

TEST_LOGGER4(messageCount)
{
    int32_t count = -1;

    TestIOBuffers_init(buffers, "message count=2" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getMessageCount(conn, &count);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("message count" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(2, count, "%" PRIi32);

    return true;
}

TEST_LOGGER4(messageMaxCount)
{
    int32_t maxCount = -1;

    TestIOBuffers_init(buffers, "message maxcount=4" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getMessageMaxCount(conn, &maxCount);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("message maxcount" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(4, maxCount, "%" PRIi32);

    return true;
}

TEST_LOGGER4(messageCreate)
{
    TestIOBuffers_init(buffers, "message create valve_atm" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_createMessage(conn, "valve_atm");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("message create valve_atm" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

/* A label in use, a full pool and a label too long are each refused by the
 * instrument. */
TEST_LOGGER4(messageCreateRefused)
{
    const struct {
        const char *label;
        const char *response;
        RBRGen4HardwareError expected;
    } cases[] = {
        {
            .label = "m_pure",
            .response = "ERR-120 'm_pure' is already in use",
            .expected = RBRGEN4_HARDWARE_ERROR_LABEL_ALREADY_IN_USE,
        },
        {
            .label = "m5",
            .response = "ERR-129 no more than 4 entries allowed in list",
            .expected = RBRGEN4_HARDWARE_ERROR_NO_MORE_ENTRIES_ALLOWED_IN_LIST,
        },
        {
            .label = "m_0123456789012345678901234567890",
            .response = "ERR-122 value 'm_0123456789012345678901234567890' is too long",
            .expected = RBRGEN4_HARDWARE_ERROR_VALUE_IS_TOO_LONG,
        },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char response[COMMAND_RESPONSE_SIZE];
        char expected[COMMAND_RESPONSE_SIZE];
        snprintf(response, sizeof(response), "%s" RESPONSE_TERMINATOR, cases[i].response);
        snprintf(
            expected, sizeof(expected), "message create %s" COMMAND_TERMINATOR, cases[i].label);
        TestIOBuffers_init(buffers, response, 0);

        RBRGen4Error err = RBRGen4_createMessage(conn, cases[i].label);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(expected, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(
            cases[i].expected, RBRGen4_getLastHardwareError(conn), RBRGen4HardwareError);
    }

    return true;
}

TEST_LOGGER4(messageCreateEmptyLabel)
{
    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_createMessage(conn, "");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(messageDelete)
{
    TestIOBuffers_init(buffers, "message delete valve_atm" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_deleteMessage(conn, "valve_atm");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("message delete valve_atm" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(messageDeleteEmptyLabel)
{
    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_deleteMessage(conn, "");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(messageDeleteAll)
{
    TestIOBuffers_init(buffers, "message delete all" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_deleteMessageAll(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("message delete all" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

/* `all`, in any case, names every message, and a space would send several
 * labels: a create, a delete or a post of one message refuses both before
 * the command. */
TEST_LOGGER4(messageReservedLabel)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, RBRGen4_createMessage));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, RBRGen4_deleteMessage));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, RBRGen4_postMessage));

    return true;
}

static RBRGen4Error getMessageLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Message message = {0};
    TEST_COPY_LABEL(message.label, label);
    return RBRGen4_getMessage(conn, &message, NULL);
}

static RBRGen4Error setMessageLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Message message = {
        .messageClass = RBRGEN4_MESSAGE_CLASS_PURE,
    };
    TEST_COPY_LABEL(message.label, label);
    return RBRGen4_setMessage(conn, &message);
}

/* A message's label is checked before the command, by the getter and by the
 * setter: a carriage return, a line feed, a space or a `/` would split or
 * redirect it, and `all` names no message. */
TEST_LOGGER4(messageRefusesNonLabels)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, getMessageLabel));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, setMessageLabel));
    TEST_ASSERT(TestLabel_acceptsValid(conn, buffers, getMessageLabel, "message"));

    return true;
}

/* A pure message reports neither a value nor channels: they read as not set,
 * whatever an earlier read left. */
TEST_LOGGER4(messagePure)
{
    RBRGen4Message actual = {
        .label = "m_pure",
        .value = 5.0f,
        .messageClass = RBRGEN4_MESSAGE_CLASS_VALUED,
        .storage = true,
    };
    RBRGEN4_LABEL_LIST_DECL(channelList, 4);
    channelList.len = 1;

    TestIOBuffers_init(buffers, "message m_pure class=pure storage=off" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getMessage(conn, &actual, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("message m_pure" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_STR_EQ("m_pure", actual.label);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_MESSAGE_CLASS_PURE, actual.messageClass, RBRGen4MessageClass);
    TEST_ASSERT_EQ(false, actual.storage, "%d");
    TEST_ASSERT(isnan(actual.value));
    TEST_ASSERT_EQ(0, channelList.len, "%" PRIi32);

    return true;
}

/* A valued message bound to no channel. */
TEST_LOGGER4(messageValued)
{
    RBRGen4Message actual = {
        .label = "valve_atm",
    };
    RBRGEN4_LABEL_LIST_DECL(channelList, 4);
    channelList.len = 1;

    TestIOBuffers_init(buffers,
                       "message valve_atm class=valued storage=on channellist=none "
                       "value=1" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getMessage(conn, &actual, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("message valve_atm" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_MESSAGE_CLASS_VALUED, actual.messageClass, RBRGen4MessageClass);
    TEST_ASSERT_EQ(true, actual.storage, "%d");
    TEST_ASSERT_FLOAT_EQ(1.0f, actual.value, 0.0f);
    TEST_ASSERT_EQ(0, channelList.len, "%" PRIi32);

    return true;
}

/* A new valued message's value is not set: it reads `na`. */
TEST_LOGGER4(messageValueNotSet)
{
    RBRGen4Message actual = {
        .label = "m_na",
        .value = 5.0f,
    };

    TestIOBuffers_init(buffers,
                       "message m_na class=valued storage=off channellist=none "
                       "value=na" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getMessage(conn, &actual, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_MESSAGE_CLASS_VALUED, actual.messageClass, RBRGen4MessageClass);
    TEST_ASSERT_EQ(false, actual.storage, "%d");
    TEST_ASSERT(isnan(actual.value));

    return true;
}

/* The channels whose `messagelist` names the message, as on the message page:
 * `channel valve_00 messagelist=valve_atm`. */
TEST_LOGGER4(messageWithChannels)
{
    RBRGen4Message actual = {
        .label = "valve_atm",
    };
    RBRGEN4_LABEL_LIST_DECL(channelList, 4);

    TestIOBuffers_init(buffers,
                       "message valve_atm class=valued storage=on channellist=valve_00 "
                       "value=1" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getMessage(conn, &actual, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, channelList.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("valve_00", channelList.labels[0]);
    TEST_ASSERT_FLOAT_EQ(1.0f, actual.value, 0.0f);

    return true;
}

/* A channel list too small is reported, and the value after it is still read. */
TEST_LOGGER4(messageChannelListTooSmall)
{
    RBRGen4Message actual = {
        .label = "valve_atm",
    };
    RBRGEN4_LABEL_LIST_DECL(channelList, 1);

    TestIOBuffers_init(buffers,
                       "message valve_atm class=valued storage=on channellist=valve_00|valve_01 "
                       "value=1" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getMessage(conn, &actual, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, channelList.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("valve_00", channelList.labels[0]);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_MESSAGE_CLASS_VALUED, actual.messageClass, RBRGen4MessageClass);
    TEST_ASSERT_FLOAT_EQ(1.0f, actual.value, 0.0f);

    return true;
}

/* Without a channel list, the channels are skipped. */
TEST_LOGGER4(messageWithoutChannelList)
{
    RBRGen4Message actual = {
        .label = "valve_atm",
    };

    TestIOBuffers_init(buffers,
                       "message valve_atm class=valued storage=on channellist=valve_00|valve_01 "
                       "value=1" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getMessage(conn, &actual, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_MESSAGE_CLASS_VALUED, actual.messageClass, RBRGen4MessageClass);
    TEST_ASSERT_EQ(true, actual.storage, "%d");
    TEST_ASSERT_FLOAT_EQ(1.0f, actual.value, 0.0f);

    return true;
}

TEST_LOGGER4(messageWithUnknownClass)
{
    RBRGen4Message actual = {
        .label = "valve_atm",
    };

    TestIOBuffers_init(
        buffers, "message valve_atm class=sometimes storage=on" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getMessage(conn, &actual, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_MESSAGE_CLASS, actual.messageClass, RBRGen4MessageClass);
    TEST_ASSERT_EQ(true, actual.storage, "%d");
    TEST_ASSERT(isnan(actual.value));

    return true;
}

TEST_LOGGER4(messageFailed)
{
    RBRGen4Message actual = {
        .label = "nosuch",
        .value = 5.0f,
        .messageClass = RBRGEN4_MESSAGE_CLASS_VALUED,
        .storage = true,
    };

    TestIOBuffers_init(buffers, "ERR-117 'nosuch' is not a known qualifier" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getMessage(conn, &actual, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR_UNKNOWN_QUALIFIER,
                        RBRGen4_getLastHardwareError(conn),
                        RBRGen4HardwareError);
    TEST_ASSERT_STR_EQ("nosuch", actual.label);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_MESSAGE_CLASS, actual.messageClass, RBRGen4MessageClass);
    TEST_ASSERT_EQ(false, actual.storage, "%d");
    TEST_ASSERT(isnan(actual.value));

    return true;
}

TEST_LOGGER4(messageEmptyLabel)
{
    /* An empty label is refused before the command. */
    RBRGen4Message message = {
        .label = "",
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_getMessage(conn, &message, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/**
 * \brief Write a message and check the command sent, the instrument echoing
 * it.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] buffers the test I/O buffers
 * \param [in] message the message to write
 * \param [in] command the command expected, without its terminator
 * \return whether the command was accepted and is the one expected
 */
static bool test_setMessage(RBRGen4 *conn, TestIOBuffers *buffers, const RBRGen4Message *message,
                            const char *command)
{
    char response[COMMAND_RESPONSE_SIZE];
    char expected[COMMAND_RESPONSE_SIZE];
    rbr_prepareCommandResponse(command, expected, response);
    TestIOBuffers_init(buffers, response, 0);

    RBRGen4Error err = RBRGen4_setMessage(conn, message);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ(expected, buffers->writeBuffer);

    return true;
}

/* A pure message takes no value: the instrument refuses `value` with it
 * (ERR-108), so a value left in the structure is not sent. */
TEST_LOGGER4(messageSetPure)
{
    const RBRGen4Message message = {
        .label = "m_pure",
        .value = 2.0f,
        .messageClass = RBRGEN4_MESSAGE_CLASS_PURE,
        .storage = true,
    };

    return test_setMessage(conn, buffers, &message, "message m_pure class=pure storage=on");
}

TEST_LOGGER4(messageSetValued)
{
    const RBRGen4Message message = {
        .label = "valve_atm",
        .value = 1.0f,
        .messageClass = RBRGEN4_MESSAGE_CLASS_VALUED,
        .storage = true,
    };

    return test_setMessage(
        conn, buffers, &message, "message valve_atm class=valued storage=on value=1");
}

/* A value not set is not sent: the instrument refuses `na` (ERR-115). */
TEST_LOGGER4(messageSetValueNotSet)
{
    const RBRGen4Message message = {
        .label = "m_na",
        .value = NAN,
        .messageClass = RBRGEN4_MESSAGE_CLASS_VALUED,
        .storage = false,
    };

    return test_setMessage(conn, buffers, &message, "message m_na class=valued storage=off");
}

/* A message read back is written back unchanged; its channels, which are
 * read-only, are not sent. */
TEST_LOGGER4(messageSetAsRead)
{
    RBRGen4Message message = {
        .label = "valve_atm",
    };
    RBRGEN4_LABEL_LIST_DECL(channelList, 4);

    TestIOBuffers_init(buffers,
                       "message valve_atm class=valued storage=on channellist=valve_00 "
                       "value=1" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_getMessage(conn, &message, &channelList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    return test_setMessage(
        conn, buffers, &message, "message valve_atm class=valued storage=on value=1");
}

/* Reals which are not binary fractions travel in the instrument's own form,
 * `%.9g`, exponent included: the firmware reads both forms back as it was
 * sent them. */
TEST_LOGGER4(messageRealForms)
{
    RBRGen4Message message = {
        .label = "valve_atm",
    };

    TestIOBuffers_init(buffers,
                       "message valve_atm class=valued storage=on channellist=none "
                       "value=0.100000001" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_getMessage(conn, &message, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_FLOAT_EQ(0.1f, message.value, 0.0f);

    if (!test_setMessage(conn,
                         buffers,
                         &message,
                         "message valve_atm class=valued storage=on value=0.100000001")) {
        return false;
    }

    TestIOBuffers_init(buffers,
                       "message valve_atm class=valued storage=on channellist=none "
                       "value=-9.99999975e-05" RESPONSE_TERMINATOR,
                       0);
    err = RBRGen4_getMessage(conn, &message, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_FLOAT_EQ(-1e-4f, message.value, 0.0f);

    return test_setMessage(
        conn, buffers, &message, "message valve_atm class=valued storage=on value=-9.99999975e-05");
}

/* The longest command a message makes fits the default command buffer: 86
 * characters and the terminator. */
TEST_LOGGER4(messageSetLongest)
{
    RBRGen4Message message = {
        .messageClass = RBRGEN4_MESSAGE_CLASS_VALUED,
        .storage = false,
        /* `%.9g` writes no float in more than 15 characters. */
        .value = -1.17549435e-38f,
    };
    memset(message.label, 'm', RBRGEN4_LABEL_NAME_MAX);

    /* The instrument's reply is not checked here: it only has to end the
     * exchange, which it does by echoing the message's label. */
    TestIOBuffers_init(buffers, "message mmmmmmmmmmmmmmmmmmmmmmmmmmmmmmm" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_setMessage(conn, &message);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(86 + 1, (int) strlen(buffers->writeBuffer), "%d");
    TEST_ASSERT(strstr(buffers->writeBuffer, " value=-1.17549435e-38" COMMAND_TERMINATOR) != NULL);

    return true;
}

/* An unknown class is refused before anything is sent. */
TEST_LOGGER4(messageSetUnknownClass)
{
    const RBRGen4MessageClass classes[] = {
        RBRGEN4_MESSAGE_CLASS_COUNT,
        RBRGEN4_UNKNOWN_MESSAGE_CLASS,
    };

    for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); ++i) {
        const RBRGen4Message message = {
            .label = "valve_atm",
            .value = 1.0f,
            .messageClass = classes[i],
        };

        TestIOBuffers_init(buffers, "", 0);

        RBRGen4Error err = RBRGen4_setMessage(conn, &message);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("", buffers->writeBuffer);
    }

    return true;
}

TEST_LOGGER4(messageSetEmptyLabel)
{
    const RBRGen4Message message = {
        .label = "",
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setMessage(conn, &message);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/* A message is read-only while a deployment is enabled. */
TEST_LOGGER4(messageSetWhileEnabled)
{
    const RBRGen4Message message = {
        .label = "m_go",
        .messageClass = RBRGEN4_MESSAGE_CLASS_PURE,
        .storage = true,
    };

    TestIOBuffers_init(buffers, "ERR-105 command prohibited while logging" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_setMessage(conn, &message);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("message m_go class=pure storage=on" COMMAND_TERMINATOR,
                       buffers->writeBuffer);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR_COMMAND_PROHIBITED_WHILE_LOGGING,
                        RBRGen4_getLastHardwareError(conn),
                        RBRGen4HardwareError);

    return true;
}

/* Posted during an enabled deployment, the message is echoed once it has
 * been processed. */
TEST_LOGGER4(messagePost)
{
    TestIOBuffers_init(buffers, "message post m_go" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_postMessage(conn, "m_go");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("message post m_go" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

/* A late reply to an earlier post of another message, such as one which
 * timed out, is not taken for this post's: the reply must echo this
 * message's label. */
TEST_LOGGER4(messagePostSkipsReplyForAnother)
{
    /* Nothing an earlier test left is read. */
    RBRGen4_resetResponseBuffer(conn);
    TestIOBuffers_init(
        buffers, "message post m_1" RESPONSE_TERMINATOR "message post m_2" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_postMessage(conn, "m_2");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("message post m_2" COMMAND_TERMINATOR, buffers->writeBuffer);
    /* The read buffer is served whole, so it is the line taken that shows
     * which reply was. */
    TEST_ASSERT_STR_EQ("message post m_2", conn->response.response);

    return true;
}

/* The refusals of a post come back as hardware errors: no deployment is
 * enabled (ERR-461), a valued message's value is not set (ERR-454), a channel
 * lists a message which is not valued (ERR-460), or there is no such message
 * (ERR-117). */
TEST_LOGGER4(messagePostRefused)
{
    const struct {
        const char *label;
        const char *response;
        RBRGen4HardwareError expected;
    } cases[] = {
        {
            .label = "m_go",
            .response = "ERR-461 cannot post a message while disabled",
            .expected = RBRGEN4_HARDWARE_ERROR_CANNOT_POST_A_MESSAGE_WHILE_DISABLED,
        },
        {
            .label = "m_na",
            .response = "ERR-454 value of message 'm_na' is not set",
            .expected = RBRGEN4_HARDWARE_ERROR_VALUE_OF_MESSAGE_IS_NOT_SET,
        },
        {
            .label = "valve_atm",
            .response = "ERR-460 message 'valve_atm' listed by a channel is not valued",
            .expected = RBRGEN4_HARDWARE_ERROR_MESSAGE_LISTED_BY_A_CHANNEL_IS_NOT_VALUED,
        },
        {
            .label = "nosuch",
            .response = "ERR-117 'nosuch' is not a known qualifier",
            .expected = RBRGEN4_HARDWARE_ERROR_UNKNOWN_QUALIFIER,
        },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char response[COMMAND_RESPONSE_SIZE];
        char expected[COMMAND_RESPONSE_SIZE];
        snprintf(response, sizeof(response), "%s" RESPONSE_TERMINATOR, cases[i].response);
        snprintf(expected, sizeof(expected), "message post %s" COMMAND_TERMINATOR, cases[i].label);
        TestIOBuffers_init(buffers, response, 0);

        RBRGen4Error err = RBRGen4_postMessage(conn, cases[i].label);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(expected, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_RESPONSE_ERROR, conn->response.type, RBRGen4ResponseType);
        TEST_ASSERT_ENUM_EQ(
            cases[i].expected, RBRGen4_getLastHardwareError(conn), RBRGen4HardwareError);
    }

    return true;
}

TEST_LOGGER4(messagePostEmptyLabel)
{
    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_postMessage(conn, "");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/* The notifier pool, as every pool: only each notifier's label is reported,
 * and the rest of every entry reads as not reported, whatever an earlier read
 * left in it. */
TEST_LOGGER4(notifierlist)
{
    RBRGEN4_NOTIFIER_POOL_DECL(actual, POOL_SIZE);
    snprintf(actualBuffer[0].reference, sizeof(actualBuffer[0].reference), "%s", "s_1.temp");
    actualBuffer[1].value = 2.5f;
    snprintf(actualBuffer[2].label, sizeof(actualBuffer[2].label), "%s", "n_old");
    snprintf(actualBuffer[2].message, sizeof(actualBuffer[2].message), "%s", "m_old");

    TestIOBuffers_init(buffers, "notifier count=2 maxcount=2 list=n_1|n_2" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getNotifierPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("notifier" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(2, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("n_1", actual.pool[0].label);
    TEST_ASSERT_STR_EQ("n_2", actual.pool[1].label);
    TEST_ASSERT_STR_EQ("", actual.pool[0].reference);
    TEST_ASSERT(isnan(actual.pool[1].value));
    TEST_ASSERT_STR_EQ("", actual.pool[2].label);
    TEST_ASSERT_STR_EQ("", actual.pool[2].message);

    return true;
}

TEST_LOGGER4(notifierlistTooSmall)
{
    RBRGEN4_NOTIFIER_POOL_DECL(actual, 1);

    TestIOBuffers_init(buffers, "notifier count=2 maxcount=2 list=n_1|n_2" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getNotifierPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("n_1", actual.pool[0].label);

    return true;
}

/* A label too long for an entry keeps what fits, and the labels after it are
 * still read. */
TEST_LOGGER4(notifierlistLabelTooLong)
{
    RBRGEN4_NOTIFIER_POOL_DECL(actual, POOL_SIZE);

    TestIOBuffers_init(buffers,
                       "notifier count=2 maxcount=2 "
                       "list=nn_label_longer_than_31_characters|n_2" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getNotifierPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("nn_label_longer_than_31_charact", actual.pool[0].label);
    TEST_ASSERT_STR_EQ("n_2", actual.pool[1].label);

    return true;
}

TEST_LOGGER4(notifierlistEmpty)
{
    /* A `none` list yields an empty pool, and entries left from an earlier
     * read are cleared. */
    RBRGEN4_NOTIFIER_POOL_DECL(actual, POOL_SIZE);
    snprintf(actualBuffer[0].label, sizeof(actualBuffer[0].label), "%s", "n_old");
    snprintf(actualBuffer[0].message, sizeof(actualBuffer[0].message), "%s", "m_old");
    actual.len = 1;

    TestIOBuffers_init(buffers, "notifier count=0 maxcount=2 list=none" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getNotifierPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("", actual.pool[0].label);
    TEST_ASSERT_STR_EQ("", actual.pool[0].message);

    return true;
}

/* An error reply leaves an empty pool. */
TEST_LOGGER4(notifierlistFailed)
{
    RBRGEN4_NOTIFIER_POOL_DECL(actual, POOL_SIZE);
    snprintf(actualBuffer[0].label, sizeof(actualBuffer[0].label), "%s", "n_old");
    actual.len = 1;

    TestIOBuffers_init(buffers, "ERR-109 feature not available: 'notifier'" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getNotifierPool(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_EQ(0, actual.len, "%" PRIi32);
    TEST_ASSERT_STR_EQ("", actual.pool[0].label);

    return true;
}

TEST_LOGGER4(notifierCount)
{
    int32_t count = -1;

    TestIOBuffers_init(buffers, "notifier count=2" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getNotifierCount(conn, &count);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("notifier count" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(2, count, "%" PRIi32);

    return true;
}

TEST_LOGGER4(notifierMaxCount)
{
    int32_t maxCount = -1;

    TestIOBuffers_init(buffers, "notifier maxcount=2" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getNotifierMaxCount(conn, &maxCount);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("notifier maxcount" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(2, maxCount, "%" PRIi32);

    return true;
}

TEST_LOGGER4(notifierCreate)
{
    TestIOBuffers_init(buffers, "notifier create n_1" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_createNotifier(conn, "n_1");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("notifier create n_1" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

/* A label in use, a full pool, a label too long and an enabled deployment are
 * each refused by the instrument. */
TEST_LOGGER4(notifierCreateRefused)
{
    const struct {
        const char *label;
        const char *response;
        RBRGen4HardwareError expected;
    } cases[] = {
        {
            .label = "n_1",
            .response = "ERR-120 'n_1' is already in use",
            .expected = RBRGEN4_HARDWARE_ERROR_LABEL_ALREADY_IN_USE,
        },
        {
            .label = "n_3",
            .response = "ERR-129 no more than 2 entries allowed in list",
            .expected = RBRGEN4_HARDWARE_ERROR_NO_MORE_ENTRIES_ALLOWED_IN_LIST,
        },
        {
            .label = "n_0123456789012345678901234567890",
            .response = "ERR-122 value 'n_0123456789012345678901234567890' is too long",
            .expected = RBRGEN4_HARDWARE_ERROR_VALUE_IS_TOO_LONG,
        },
        {
            .label = "n_x",
            .response = "ERR-105 command prohibited while logging",
            .expected = RBRGEN4_HARDWARE_ERROR_COMMAND_PROHIBITED_WHILE_LOGGING,
        },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char response[COMMAND_RESPONSE_SIZE];
        char expected[COMMAND_RESPONSE_SIZE];
        snprintf(response, sizeof(response), "%s" RESPONSE_TERMINATOR, cases[i].response);
        snprintf(
            expected, sizeof(expected), "notifier create %s" COMMAND_TERMINATOR, cases[i].label);
        TestIOBuffers_init(buffers, response, 0);

        RBRGen4Error err = RBRGen4_createNotifier(conn, cases[i].label);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(expected, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(
            cases[i].expected, RBRGen4_getLastHardwareError(conn), RBRGen4HardwareError);
    }

    return true;
}

TEST_LOGGER4(notifierCreateEmptyLabel)
{
    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_createNotifier(conn, "");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(notifierDelete)
{
    TestIOBuffers_init(buffers, "notifier delete n_2" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_deleteNotifier(conn, "n_2");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("notifier delete n_2" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(notifierDeleteEmptyLabel)
{
    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_deleteNotifier(conn, "");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(notifierDeleteAll)
{
    TestIOBuffers_init(buffers, "notifier delete all" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_deleteNotifierAll(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("notifier delete all" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

/* `all`, in any case, names every notifier, and a space would send several
 * labels: a create or a delete of one notifier refuses both before the
 * command. */
TEST_LOGGER4(notifierReservedLabel)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, RBRGen4_createNotifier));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, RBRGen4_deleteNotifier));

    return true;
}

static RBRGen4Error getNotifierLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Notifier notifier = {0};
    TEST_COPY_LABEL(notifier.label, label);
    return RBRGen4_getNotifier(conn, &notifier);
}

static RBRGen4Error setNotifierLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Notifier notifier = {0};
    TEST_COPY_LABEL(notifier.label, label);
    return RBRGen4_setNotifier(conn, &notifier);
}

static RBRGen4Error setNotifierReference(RBRGen4 *conn, const char *reference)
{
    RBRGen4Notifier notifier = {
        .label = "n_1",
    };
    TEST_COPY_LABEL(notifier.reference, reference);
    return RBRGen4_setNotifier(conn, &notifier);
}

static RBRGen4Error setNotifierMessage(RBRGen4 *conn, const char *message)
{
    RBRGen4Notifier notifier = {
        .label = "n_1",
    };
    TEST_COPY_LABEL(notifier.message, message);
    return RBRGen4_setNotifier(conn, &notifier);
}

/* A notifier's label is checked before the command, by the getter and by the
 * setter, and so are the reference and the message the setter sends: a space,
 * a carriage return or a line feed in either would split the command. */
TEST_LOGGER4(notifierRefusesNonLabels)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, getNotifierLabel));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, setNotifierLabel));
    TEST_ASSERT(TestLabel_acceptsValid(conn, buffers, getNotifierLabel, "notifier"));
    TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, setNotifierReference));
    TEST_ASSERT(TestValue_refusesNonTokens(conn, buffers, setNotifierMessage));
    TEST_ASSERT(
        TestValue_sendsTokens(conn,
                              buffers,
                              setNotifierReference,
                              "notifier n_1 reference=%s operator=gte value=0 trigger=edge"));
    TEST_ASSERT(TestValue_sendsTokens(conn,
                                      buffers,
                                      setNotifierMessage,
                                      "notifier n_1 operator=gte value=0 message=%s trigger=edge"));

    return true;
}

/* A new notifier: its reference, value and message are not set, and they
 * read as such whatever an earlier read left. */
/* An empty value, here a reference, followed by a pair after a space reads
 * as empty: the next pair is not taken for its value. */
TEST_LOGGER4(notifierEmptyValue)
{
    RBRGen4Notifier actual = {
        .label = "n_1",
    };

    TestIOBuffers_init(buffers,
                       "notifier n_1 reference= operator=gt value=1 message=going_down "
                       "trigger=edge" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getNotifier(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", actual.reference);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_NOTIFIER_OPERATOR_GT, actual.notifierOperator, RBRGen4NotifierOperator);
    TEST_ASSERT_FLOAT_EQ(1.0f, actual.value, 0.0f);

    return true;
}

TEST_LOGGER4(notifierNew)
{
    RBRGen4Notifier actual = {
        .label = "n_1",
        .reference = "dir_ref.temperature_00",
        .value = 5.0f,
        .message = "going_down",
        .notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_LT,
        .trigger = RBRGEN4_NOTIFIER_TRIGGER_LEVEL,
    };

    TestIOBuffers_init(buffers,
                       "notifier n_1 reference=null operator=gte value=na message=null "
                       "trigger=edge" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getNotifier(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("notifier n_1" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_STR_EQ("n_1", actual.label);
    TEST_ASSERT_STR_EQ("", actual.reference);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_NOTIFIER_OPERATOR_GTE, actual.notifierOperator, RBRGen4NotifierOperator);
    TEST_ASSERT(isnan(actual.value));
    TEST_ASSERT_STR_EQ("", actual.message);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_NOTIFIER_TRIGGER_EDGE, actual.trigger, RBRGen4NotifierTrigger);

    return true;
}

/* A notifier watching an aggregate channel of a reference schedule, as in the
 * sub-schedule page's direction-dependent sampling, on every sample. */
TEST_LOGGER4(notifierAggregateReference)
{
    RBRGen4Notifier actual = {
        .label = "n_1",
    };

    TestIOBuffers_init(buffers,
                       "notifier n_1 reference=dir_ref.slope_f32(pressure_00) operator=gt "
                       "value=1 message=going_down trigger=level" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getNotifier(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("notifier n_1" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_STR_EQ("dir_ref.slope_f32(pressure_00)", actual.reference);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_NOTIFIER_OPERATOR_GT, actual.notifierOperator, RBRGen4NotifierOperator);
    TEST_ASSERT_FLOAT_EQ(1.0f, actual.value, 0.0f);
    TEST_ASSERT_STR_EQ("going_down", actual.message);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_NOTIFIER_TRIGGER_LEVEL, actual.trigger, RBRGen4NotifierTrigger);

    return true;
}

/* Every operator the API names reads as its own value. */
TEST_LOGGER4(notifierOperators)
{
    const struct {
        const char *name;
        RBRGen4NotifierOperator expected;
    } cases[] = {
        {.name = "gte", .expected = RBRGEN4_NOTIFIER_OPERATOR_GTE},
        {.name = "gt", .expected = RBRGEN4_NOTIFIER_OPERATOR_GT},
        {.name = "lt", .expected = RBRGEN4_NOTIFIER_OPERATOR_LT},
        {.name = "lte", .expected = RBRGEN4_NOTIFIER_OPERATOR_LTE},
        {.name = "eq", .expected = RBRGEN4_NOTIFIER_OPERATOR_EQ},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        RBRGen4Notifier actual = {
            .label = "n_1",
        };
        char response[COMMAND_RESPONSE_SIZE];
        snprintf(response,
                 sizeof(response),
                 "notifier n_1 reference=dir_ref.slope_f32(pressure_00) operator=%s value=1 "
                 "message=going_down trigger=edge" RESPONSE_TERMINATOR,
                 cases[i].name);
        TestIOBuffers_init(buffers, response, 0);

        RBRGen4Error err = RBRGen4_getNotifier(conn, &actual);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT_ENUM_EQ(cases[i].expected, actual.notifierOperator, RBRGen4NotifierOperator);
        TEST_ASSERT_STR_EQ(cases[i].name, RBRGen4NotifierOperator_name(actual.notifierOperator));
    }

    return true;
}

/* A reference too long for its field keeps what fits, and the rest of the
 * reply is still read. */
TEST_LOGGER4(notifierReferenceTooLong)
{
    RBRGen4Notifier actual = {
        .label = "n_1",
    };
    /* A schedule label of 32 characters, one more than a label holds. */
    const char *reference = "s_012345678901234567890123456789.median_f32(l_01234567890123456789"
                            "012345678)";

    char response[COMMAND_RESPONSE_SIZE];
    snprintf(response,
             sizeof(response),
             "notifier n_1 reference=%s operator=lte value=200 message=going_up "
             "trigger=edge" RESPONSE_TERMINATOR,
             reference);
    TestIOBuffers_init(buffers, response, 0);

    RBRGen4Error err = RBRGen4_getNotifier(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(RBRGEN4_SCHEDULE_CHANNEL_REFERENCE_MAX + 1, (int) strlen(reference), "%d");
    TEST_ASSERT_EQ(RBRGEN4_SCHEDULE_CHANNEL_REFERENCE_MAX, (int) strlen(actual.reference), "%d");
    TEST_ASSERT(strncmp(reference, actual.reference, RBRGEN4_SCHEDULE_CHANNEL_REFERENCE_MAX) == 0);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_NOTIFIER_OPERATOR_LTE, actual.notifierOperator, RBRGen4NotifierOperator);
    TEST_ASSERT_FLOAT_EQ(200.0f, actual.value, 0.0f);
    TEST_ASSERT_STR_EQ("going_up", actual.message);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_NOTIFIER_TRIGGER_EDGE, actual.trigger, RBRGen4NotifierTrigger);

    return true;
}

/* A message label too long for its field keeps what fits, and the rest of
 * the reply is still read. */
TEST_LOGGER4(notifierMessageTooLong)
{
    RBRGen4Notifier actual = {
        .label = "n_1",
    };

    TestIOBuffers_init(buffers,
                       "notifier n_1 reference=sch_1.temperature_00 operator=gte value=-1000 "
                       "message=m_012345678901234567890123456789 trigger=level" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getNotifier(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("sch_1.temperature_00", actual.reference);
    TEST_ASSERT_FLOAT_EQ(-1000.0f, actual.value, 0.0f);
    TEST_ASSERT_STR_EQ("m_01234567890123456789012345678", actual.message);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_NOTIFIER_TRIGGER_LEVEL, actual.trigger, RBRGen4NotifierTrigger);

    return true;
}

TEST_LOGGER4(notifierWithUnknownValues)
{
    RBRGen4Notifier actual = {
        .label = "n_1",
    };

    TestIOBuffers_init(buffers,
                       "notifier n_1 reference=null operator=ne value=na message=null "
                       "trigger=sometimes" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getNotifier(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_UNKNOWN_NOTIFIER_OPERATOR, actual.notifierOperator, RBRGen4NotifierOperator);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_NOTIFIER_TRIGGER, actual.trigger, RBRGen4NotifierTrigger);

    return true;
}

TEST_LOGGER4(notifierFailed)
{
    RBRGen4Notifier actual = {
        .label = "nosuch",
        .reference = "dir_ref.temperature_00",
        .value = 5.0f,
        .message = "going_down",
        .notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_LT,
        .trigger = RBRGEN4_NOTIFIER_TRIGGER_LEVEL,
    };

    TestIOBuffers_init(buffers, "ERR-117 'nosuch' is not a known qualifier" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getNotifier(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR_UNKNOWN_QUALIFIER,
                        RBRGen4_getLastHardwareError(conn),
                        RBRGen4HardwareError);
    TEST_ASSERT_STR_EQ("nosuch", actual.label);
    TEST_ASSERT_STR_EQ("", actual.reference);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_UNKNOWN_NOTIFIER_OPERATOR, actual.notifierOperator, RBRGen4NotifierOperator);
    TEST_ASSERT(isnan(actual.value));
    TEST_ASSERT_STR_EQ("", actual.message);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_NOTIFIER_TRIGGER, actual.trigger, RBRGen4NotifierTrigger);

    return true;
}

TEST_LOGGER4(notifierEmptyLabel)
{
    /* An empty label is refused before the command. */
    RBRGen4Notifier notifier = {
        .label = "",
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_getNotifier(conn, &notifier);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/**
 * \brief Write a notifier and check the command sent, the instrument echoing
 * it.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] buffers the test I/O buffers
 * \param [in] notifier the notifier to write
 * \param [in] command the command expected, without its terminator
 * \return whether the command was accepted and is the one expected
 */
static bool test_setNotifier(RBRGen4 *conn, TestIOBuffers *buffers, const RBRGen4Notifier *notifier,
                             const char *command)
{
    char response[COMMAND_RESPONSE_SIZE];
    char expected[COMMAND_RESPONSE_SIZE];
    rbr_prepareCommandResponse(command, expected, response);
    TestIOBuffers_init(buffers, response, 0);

    RBRGen4Error err = RBRGen4_setNotifier(conn, notifier);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ(expected, buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(notifierSet)
{
    const RBRGen4Notifier notifier = {
        .label = "n_1",
        .reference = "dir_ref.slope_f32(pressure_00)",
        .value = 1.0f,
        .message = "going_down",
        .notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_GT,
        .trigger = RBRGEN4_NOTIFIER_TRIGGER_EDGE,
    };

    return test_setNotifier(conn,
                            buffers,
                            &notifier,
                            "notifier n_1 reference=dir_ref.slope_f32(pressure_00) operator=gt "
                            "value=1 message=going_down trigger=edge");
}

/* A reference, value or message not set is not sent, and the instrument keeps
 * its own: it refuses `na` (ERR-115), and `null` would clear it. The operator
 * and trigger are always sent. */
TEST_LOGGER4(notifierSetNotSet)
{
    const RBRGen4Notifier notifier = {
        .label = "n_1",
        .reference = "",
        .value = NAN,
        .message = "",
        .notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_GTE,
        .trigger = RBRGEN4_NOTIFIER_TRIGGER_EDGE,
    };

    return test_setNotifier(conn, buffers, &notifier, "notifier n_1 operator=gte trigger=edge");
}

/* Every operator and trigger is sent by its API name. */
TEST_LOGGER4(notifierSetOperatorsAndTriggers)
{
    const struct {
        RBRGen4NotifierOperator notifierOperator;
        RBRGen4NotifierTrigger trigger;
        const char *command;
    } cases[] = {
        {
            .notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_GTE,
            .trigger = RBRGEN4_NOTIFIER_TRIGGER_LEVEL,
            .command = "notifier n_1 operator=gte value=1 trigger=level",
        },
        {
            .notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_GT,
            .trigger = RBRGEN4_NOTIFIER_TRIGGER_EDGE,
            .command = "notifier n_1 operator=gt value=1 trigger=edge",
        },
        {
            .notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_LT,
            .trigger = RBRGEN4_NOTIFIER_TRIGGER_LEVEL,
            .command = "notifier n_1 operator=lt value=1 trigger=level",
        },
        {
            .notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_LTE,
            .trigger = RBRGEN4_NOTIFIER_TRIGGER_EDGE,
            .command = "notifier n_1 operator=lte value=1 trigger=edge",
        },
        {
            .notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_EQ,
            .trigger = RBRGEN4_NOTIFIER_TRIGGER_LEVEL,
            .command = "notifier n_1 operator=eq value=1 trigger=level",
        },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const RBRGen4Notifier notifier = {
            .label = "n_1",
            .value = 1.0f,
            .notifierOperator = cases[i].notifierOperator,
            .trigger = cases[i].trigger,
        };

        if (!test_setNotifier(conn, buffers, &notifier, cases[i].command)) {
            return false;
        }
    }

    return true;
}

/* A notifier read back is written back unchanged. */
TEST_LOGGER4(notifierSetAsRead)
{
    RBRGen4Notifier notifier = {
        .label = "n_2",
    };

    TestIOBuffers_init(buffers,
                       "notifier n_2 reference=dir_ref.slope_f32(pressure_00) operator=lt "
                       "value=0.600000024 message=going_up trigger=edge" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_getNotifier(conn, &notifier);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_FLOAT_EQ(0.6f, notifier.value, 0.0f);

    return test_setNotifier(conn,
                            buffers,
                            &notifier,
                            "notifier n_2 reference=dir_ref.slope_f32(pressure_00) operator=lt "
                            "value=0.600000024 message=going_up trigger=edge");
}

/* Reals which are not binary fractions travel in the instrument's own form,
 * `%.9g`, exponent included: the firmware reads both forms back as it was
 * sent them. */
TEST_LOGGER4(notifierRealForms)
{
    RBRGen4Notifier notifier = {
        .label = "n_1",
    };

    TestIOBuffers_init(buffers,
                       "notifier n_1 reference=dir_ref.slope_f32(pressure_00) operator=lte "
                       "value=-9.99999975e-05 message=going_down trigger=level" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_getNotifier(conn, &notifier);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_FLOAT_EQ(-1e-4f, notifier.value, 0.0f);

    return test_setNotifier(conn,
                            buffers,
                            &notifier,
                            "notifier n_1 reference=dir_ref.slope_f32(pressure_00) operator=lte "
                            "value=-9.99999975e-05 message=going_down trigger=level");
}

/* The longest command a notifier makes fits the default command buffer: 215
 * characters and the terminator. */
TEST_LOGGER4(notifierSetLongest)
{
    RBRGen4Notifier notifier = {
        .notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_GTE,
        .trigger = RBRGEN4_NOTIFIER_TRIGGER_LEVEL,
        /* `%.9g` writes no float in more than 15 characters. */
        .value = -1.17549435e-38f,
    };
    memset(notifier.label, 'n', RBRGEN4_LABEL_NAME_MAX);
    memset(notifier.message, 'm', RBRGEN4_LABEL_NAME_MAX);
    /* `<schedule>.median_f32(<channel>)`, each label as long as a label gets. */
    snprintf(notifier.reference,
             sizeof(notifier.reference),
             "%.31s.median_f32(%.31s)",
             "sssssssssssssssssssssssssssssssssssss",
             "ccccccccccccccccccccccccccccccccccccc");
    TEST_ASSERT_EQ(RBRGEN4_SCHEDULE_CHANNEL_REFERENCE_MAX, (int) strlen(notifier.reference), "%d");

    /* The instrument's reply is not checked here: it only has to end the
     * exchange, which it does by echoing the notifier's label. */
    TestIOBuffers_init(buffers, "notifier nnnnnnnnnnnnnnnnnnnnnnnnnnnnnnn" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_setNotifier(conn, &notifier);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(215 + 1, (int) strlen(buffers->writeBuffer), "%d");
    TEST_ASSERT(strstr(buffers->writeBuffer, " value=-1.17549435e-38 ") != NULL);
    TEST_ASSERT(strstr(buffers->writeBuffer, " trigger=level" COMMAND_TERMINATOR) != NULL);

    return true;
}

/* An unknown operator or trigger is refused before anything is sent. */
TEST_LOGGER4(notifierSetUnknownValues)
{
    const struct {
        RBRGen4NotifierOperator notifierOperator;
        RBRGen4NotifierTrigger trigger;
    } cases[] = {
        {
            .notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_COUNT,
            .trigger = RBRGEN4_NOTIFIER_TRIGGER_EDGE,
        },
        {
            .notifierOperator = RBRGEN4_UNKNOWN_NOTIFIER_OPERATOR,
            .trigger = RBRGEN4_NOTIFIER_TRIGGER_EDGE,
        },
        {
            .notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_GTE,
            .trigger = RBRGEN4_NOTIFIER_TRIGGER_COUNT,
        },
        {
            .notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_GTE,
            .trigger = RBRGEN4_UNKNOWN_NOTIFIER_TRIGGER,
        },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const RBRGen4Notifier notifier = {
            .label = "n_1",
            .reference = "dir_ref.slope_f32(pressure_00)",
            .value = 1.0f,
            .message = "going_down",
            .notifierOperator = cases[i].notifierOperator,
            .trigger = cases[i].trigger,
        };

        TestIOBuffers_init(buffers, "", 0);

        RBRGen4Error err = RBRGen4_setNotifier(conn, &notifier);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("", buffers->writeBuffer);
    }

    return true;
}

TEST_LOGGER4(notifierSetEmptyLabel)
{
    const RBRGen4Notifier notifier = {
        .label = "",
    };

    TestIOBuffers_init(buffers, "", 0);

    RBRGen4Error err = RBRGen4_setNotifier(conn, &notifier);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/* The instrument refuses a message which does not exist. */
TEST_LOGGER4(notifierSetUnknownMessage)
{
    const RBRGen4Notifier notifier = {
        .label = "n_1",
        .value = NAN,
        .message = "nosuch",
    };

    TestIOBuffers_init(buffers, "ERR-117 'nosuch' is not a known qualifier" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_setNotifier(conn, &notifier);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("notifier n_1 operator=gte message=nosuch trigger=edge" COMMAND_TERMINATOR,
                       buffers->writeBuffer);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR_UNKNOWN_QUALIFIER,
                        RBRGen4_getLastHardwareError(conn),
                        RBRGen4HardwareError);

    return true;
}

/* A notifier is read-only while a deployment is enabled. */
TEST_LOGGER4(notifierSetWhileEnabled)
{
    const RBRGen4Notifier notifier = {
        .label = "n_2",
        .reference = "sch_1.temperature_00",
        .value = -1000.0f,
        .message = "going_up",
        .notifierOperator = RBRGEN4_NOTIFIER_OPERATOR_LT,
        .trigger = RBRGEN4_NOTIFIER_TRIGGER_LEVEL,
    };

    TestIOBuffers_init(buffers, "ERR-105 command prohibited while logging" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_setNotifier(conn, &notifier);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("notifier n_2 reference=sch_1.temperature_00 operator=lt value=-1000 "
                       "message=going_up trigger=level" COMMAND_TERMINATOR,
                       buffers->writeBuffer);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR_COMMAND_PROHIBITED_WHILE_LOGGING,
                        RBRGen4_getLastHardwareError(conn),
                        RBRGen4HardwareError);

    return true;
}
