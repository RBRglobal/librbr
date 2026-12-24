/*
 * Copyright (c) 2026 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file locale.c
 *
 * \brief Tests that numbers are read and written with a period for the
 * decimal point, whatever the caller's `LC_NUMERIC` says.
 *
 * Every number the instrument reads or reports uses a period. A host
 * application which calls `setlocale(LC_ALL, "")` on, say, a French or German
 * system has the C library read and write a comma instead. Each test switches
 * `LC_NUMERIC` to an installed locale whose decimal point is a comma, and
 * restores `"C"` before it checks anything. When no such locale is installed
 * the test says so and passes.
 */

/* Required for setlocale, LC_NUMERIC. */
#include <locale.h>
/* Required for snprintf. */
#include <stdio.h>
/* Required for strcmp. */
#include <string.h>

#include "tests.h"
#include "RBRGen4Configuration.h"
#include "RBRGen4Deployment.h"
#include "RBRGen4Instrument.h"
#include "RBRGen4Realtime.h"

/** \brief Locales which write the decimal point as a comma. */
static const char *const commaLocales[] = {
    "de_DE.UTF-8",
    "de_DE.utf8",
    "fr_FR.UTF-8",
    "fr_FR.utf8",
    "fr_CA.UTF-8",
    "fr_CA.utf8",
    "es_ES.UTF-8",
    "it_IT.UTF-8",
    "nl_NL.UTF-8",
    "pt_BR.UTF-8",
    "ru_RU.UTF-8",
    "de_DE",
    "fr_FR",
    NULL,
};

/**
 * \brief Switch `LC_NUMERIC` to an installed locale whose decimal point is a
 * comma.
 *
 * \return whether one was found; if not, `LC_NUMERIC` is `"C"` and the test is
 *         reported as skipped
 */
static bool Locale_enterComma(void)
{
    for (int i = 0; commaLocales[i] != NULL; ++i) {
        if (setlocale(LC_NUMERIC, commaLocales[i]) == NULL) {
            continue;
        }

        char half[8];
        snprintf(half, sizeof(half), "%.1f", 0.5);
        if (strcmp(half, "0,5") == 0) {
            return true;
        }
    }

    setlocale(LC_NUMERIC, "C");
    printf(" skipped: no locale with a comma for the decimal point is installed;");
    return false;
}

/** \brief Restore the `"C"` locale's `LC_NUMERIC`, which every other test assumes. */
static void Locale_leave(void)
{
    setlocale(LC_NUMERIC, "C");
}

TEST_LOGGER4(localePoll)
{
    RBRGEN4_SAMPLE_DECL(actual, TESTS_CHANNEL_MAX);

    if (!Locale_enterComma()) {
        return true;
    }
    conn->outputFormat =
        (RBRGen4OutputFormat) {.sn = false, .scheduleLabel = false, .dateTime = true, .crc = false};
    TestIOBuffers_init(
        buffers, "2024-03-10 07:01:06.000 12.3456 0.600000024 -3.5e-2" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_poll(conn, false, &actual);
    int32_t firstCount = actual.channelCount;
    double firstReadings[3] = {actual.readings[0], actual.readings[1], actual.readings[2]};

    /* A value which is not a number up to the separator still refuses its
     * line: the poll returns the next sample. */
    TestIOBuffers_init(buffers,
                       "2024-03-10 07:01:06.000 12.3456 1.5A -3.5e-2" RESPONSE_TERMINATOR
                       "2024-03-10 07:01:07.000 2.5" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error nextErr = RBRGen4_poll(conn, false, &actual);
    Locale_leave();

    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(3, firstCount, "%" PRIi32);
    TEST_ASSERT_EQ(12.3456, firstReadings[0], "%lf");
    TEST_ASSERT_EQ(0.600000024, firstReadings[1], "%lf");
    TEST_ASSERT_EQ(-3.5e-2, firstReadings[2], "%lf");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, nextErr, RBRGen4Error);
    TEST_ASSERT_EQ(1, actual.channelCount, "%" PRIi32);
    TEST_ASSERT_EQ(2.5, actual.readings[0], "%lf");

    return true;
}

TEST_LOGGER4(localeParameters)
{
    RBRGen4Parameters actual;
    const char *reply =
        "parameters altitude=0.0000 atmosphere=10.1325006 "
        "avgsoundspeed=1506.8000 density=1.0260210 pressure=10.1325006 "
        "salinity=35.0000 speccondtempco=0.0191 temperature=15.0000" RESPONSE_TERMINATOR;

    if (!Locale_enterComma()) {
        return true;
    }
    TestIOBuffers_init(buffers, reply, 0);
    RBRGen4Error getErr = RBRGen4_getParameters(conn, &actual);
    TestIOBuffers_init(buffers, reply, 0);
    RBRGen4Error setErr = RBRGen4_setParameters(conn, &actual);
    Locale_leave();

    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, getErr, RBRGen4Error);
    TEST_ASSERT_FLOAT_EQ(10.1325006f, actual.atmosphere, 0.0f);
    TEST_ASSERT_FLOAT_EQ(1.0260210f, actual.density, 0.0f);
    TEST_ASSERT_FLOAT_EQ(1506.8f, actual.avgSoundSpeed, 0.0f);
    TEST_ASSERT_FLOAT_EQ(0.0191f, actual.specCondTempCo, 0.0f);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, setErr, RBRGen4Error);
    TEST_ASSERT_STR_EQ("parameters altitude=0 atmosphere=10.1325006 "
                       "avgsoundspeed=1506.80005 density=1.026021 pressure=10.1325006 "
                       "salinity=35 speccondtempco=0.0190999992 temperature=15" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(localeClock)
{
    RBRGen4Clock actual;
    const char *reply = "clock datetime=20260824120000 offsetfromutc=-3.50" RESPONSE_TERMINATOR;

    if (!Locale_enterComma()) {
        return true;
    }
    TestIOBuffers_init(buffers, reply, 0);
    RBRGen4Error getErr = RBRGen4_getClock(conn, &actual);
    TestIOBuffers_init(buffers, reply, 0);
    RBRGen4Error setErr = RBRGen4_setClock(conn, &actual);
    Locale_leave();

    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, getErr, RBRGen4Error);
    TEST_ASSERT_FLOAT_EQ(-3.5f, actual.offsetFromUtc, 0.0f);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, setErr, RBRGen4Error);
    TEST_ASSERT_STR_EQ("clock datetime=20260824120000 offsetfromutc=-3.50" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(localeCalibration)
{
    RBRGen4Calibration actual = {
        .label = "temperature_00",
    };
    const char *reply = "calibration temperature_00 equation=temperature "
                        "datetime=20000101000000 offset=0.5 slope=1.25 a0=3.50000011e-003 "
                        "a1=-250.000012e-006" RESPONSE_TERMINATOR;

    if (!Locale_enterComma()) {
        return true;
    }
    TestIOBuffers_init(buffers, reply, 0);
    RBRGen4Error getErr = RBRGen4_getCalibration(conn, &actual);
    TestIOBuffers_init(buffers, reply, 0);
    RBRGen4Error setErr = RBRGen4_setCalibration(conn, &actual, RBRGEN4_CALIBRATION_GROUP_A);
    Locale_leave();

    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, getErr, RBRGen4Error);
    TEST_ASSERT_FLOAT_EQ(0.5f, actual.userOffset, 0.0f);
    TEST_ASSERT_FLOAT_EQ(1.25f, actual.userSlope, 0.0f);
    TEST_ASSERT_EQ(2, actual.aCount, "%" PRIi32);
    TEST_ASSERT_FLOAT_EQ(3.50000011e-003f, actual.a[0], 0.0f);
    TEST_ASSERT_FLOAT_EQ(-250.000012e-006f, actual.a[1], 0.0f);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, setErr, RBRGen4Error);
    TEST_ASSERT_STR_EQ("calibration temperature_00 datetime=20000101000000 offset=0.5 slope=1.25"
                       " a0=0.00350000011 a1=-0.000250000012" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(localePowerInternal)
{
    RBRGen4PowerInternal actual;

    if (!Locale_enterComma()) {
        return true;
    }
    TestIOBuffers_init(buffers,
                       "instrument power internal voltage=14.21 batterytype=nimh "
                       "used=100.100e+003" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_getPowerInternal(conn, &actual);
    Locale_leave();

    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_FLOAT_EQ(14.21f, actual.voltage, 0.0f);
    TEST_ASSERT_FLOAT_EQ(100100.0f, actual.used, 0.0f);

    return true;
}

TEST_LOGGER4(localeSubschedule)
{
    RBRGen4Subschedule actual = {
        .label = "deep",
    };
    const char *reply = "subschedule deep schedulelist=none entrycond=immediate exitcond=none "
                        "period=1000 downsampling=on window=reference windowsize=2.5 "
                        "windowreference=d_ref.mean_f32(pressure_00) windowalign=0.25 "
                        "bindirection=either onentry=none onexit=none" RESPONSE_TERMINATOR;

    if (!Locale_enterComma()) {
        return true;
    }
    TestIOBuffers_init(buffers, reply, 0);
    RBRGen4Error getErr = RBRGen4_getSubschedule(conn, &actual, NULL, NULL);
    TestIOBuffers_init(buffers, reply, 0);
    RBRGen4Error setErr = RBRGen4_setSubschedule(conn, &actual, NULL, NULL);
    Locale_leave();

    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, getErr, RBRGen4Error);
    TEST_ASSERT_FLOAT_EQ(2.5f, actual.windowSize, 0.0f);
    TEST_ASSERT_FLOAT_EQ(0.25f, actual.windowAlign, 0.0f);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, setErr, RBRGen4Error);
    TEST_ASSERT_STR_EQ("subschedule deep entrycond=immediate exitcond=none period=1000 "
                       "downsampling=on window=reference windowsize=2.5 "
                       "windowreference=d_ref.mean_f32(pressure_00) windowalign=0.25 "
                       "bindirection=either" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(localeMessage)
{
    RBRGen4Message actual = {
        .label = "valve_atm",
    };
    const char *reply =
        "message valve_atm class=valued storage=on channellist=none value=0.5" RESPONSE_TERMINATOR;

    if (!Locale_enterComma()) {
        return true;
    }
    TestIOBuffers_init(buffers, reply, 0);
    RBRGen4Error getErr = RBRGen4_getMessage(conn, &actual, NULL);
    TestIOBuffers_init(buffers, reply, 0);
    RBRGen4Error setErr = RBRGen4_setMessage(conn, &actual);
    Locale_leave();

    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, getErr, RBRGen4Error);
    TEST_ASSERT_FLOAT_EQ(0.5f, actual.value, 0.0f);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, setErr, RBRGen4Error);
    TEST_ASSERT_STR_EQ("message valve_atm class=valued storage=on value=0.5" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(localeNotifier)
{
    RBRGen4Notifier actual = {
        .label = "n_1",
    };
    const char *reply = "notifier n_1 reference=ref.pressure_00 operator=gt value=0.600000024 "
                        "message=going_down trigger=edge" RESPONSE_TERMINATOR;

    if (!Locale_enterComma()) {
        return true;
    }
    TestIOBuffers_init(buffers, reply, 0);
    RBRGen4Error getErr = RBRGen4_getNotifier(conn, &actual);
    float valueRead = actual.value;
    actual.value = 0.5f;
    TestIOBuffers_init(buffers,
                       "notifier n_1 reference=ref.pressure_00 operator=gt value=0.5 "
                       "message=going_down trigger=edge" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error setErr = RBRGen4_setNotifier(conn, &actual);
    Locale_leave();

    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, getErr, RBRGen4Error);
    TEST_ASSERT_FLOAT_EQ(0.600000024f, valueRead, 0.0f);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, setErr, RBRGen4Error);
    TEST_ASSERT_STR_EQ("notifier n_1 reference=ref.pressure_00 operator=gt value=0.5 "
                       "message=going_down trigger=edge" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}
