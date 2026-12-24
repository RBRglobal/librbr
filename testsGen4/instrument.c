/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file instrument.c
 *
 * \brief Tests for instrument commands.
 */

/* Required for NAN. */
#include <math.h>

#include "tests.h"
#include "RBRGen4Communication.h"
#include "RBRGen4Configuration.h"
#include "RBRGen4Deployment.h"
#include "RBRGen4Instrument.h"
#include "RBRGen4Memory.h"

typedef struct IdTest {
    const char *response;
    RBRGen4Error expectedError;
    RBRGen4Id4 expected;
} IdTest;

TEST_LOGGER4(id4)
{
    IdTest tests[] = {
        {
            .response = "id4 model=L4 "
                        "sn=999999 "
                        "fwversion=3.0.0 "
                        "semver=3.0.0-beta.0-10-g1bb23d9c8 "
                        "fwtype=150 "
                        "apiversion=3.2" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .model = "L4",
                    .fwVersion = "3.0.0",
                    .semver = "3.0.0-beta.0-10-g1bb23d9c8",
                    .apiVersion = "3.2",
                    .sn = 999999,
                    .fwType = 150,
                },
        },
        /* A response without the parameter leaves it empty. */
        {
            .response = "id4 model=L4 "
                        "sn=999999 "
                        "fwversion=3.0.0 "
                        "semver=3.0.0-beta.0-10-g1bb23d9c8 "
                        "fwtype=150" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .model = "L4",
                    .fwVersion = "3.0.0",
                    .semver = "3.0.0-beta.0-10-g1bb23d9c8",
                    .apiVersion = "",
                    .sn = 999999,
                    .fwType = 150,
                },
        },
        /* A response carrying no parameters leaves the struct zeroed. */
        {
            .response = "id4" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .model = "",
                    .fwVersion = "",
                    .semver = "",
                    .apiVersion = "",
                    .sn = 0,
                    .fwType = 0,
                },
        },
        {0},
    };

    RBRGen4Error err;
    RBRGen4Id4 actual;

    for (int i = 0; tests[i].response != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getId4(conn, &actual);
        TEST_ASSERT_STR_EQ("id4" COMMAND_TERMINATOR, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].expected.model, actual.model);
        TEST_ASSERT_STR_EQ(tests[i].expected.fwVersion, actual.fwVersion);
        TEST_ASSERT_STR_EQ(tests[i].expected.semver, actual.semver);
        TEST_ASSERT_STR_EQ(tests[i].expected.apiVersion, actual.apiVersion);
        TEST_ASSERT_EQ(tests[i].expected.sn, actual.sn, "%" PRIi32);
        TEST_ASSERT_EQ(tests[i].expected.fwType, actual.fwType, "%" PRIi32);
    }
    return true;
}

/* The names are the API's spellings. */
typedef struct PowerTest {
    const char *response;
    RBRGen4Error expectedError;
    RBRGen4PowerSource expected;
} PowerTest;

TEST_LOGGER4(power)
{
    PowerTest tests[] = {
        {
            .response = "instrument power source=usb" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected = RBRGEN4_POWER_SOURCE_USB,
        },
        {
            .response = "instrument power source=external" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected = RBRGEN4_POWER_SOURCE_EXTERNAL,
        },
        {
            .response = "instrument power source=internal" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected = RBRGEN4_POWER_SOURCE_INTERNAL,
        },
        {0},
    };

    RBRGen4Error err;
    RBRGen4PowerSource actual;

    for (int i = 0; tests[i].response != NULL; i++) {

        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getPowerSource(conn, &actual);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_ENUM_EQ(tests[i].expected, actual, RBRGen4PowerSource);
    }

    TEST_ASSERT_STR_EQ("usb", RBRGen4PowerSource_name(RBRGEN4_POWER_SOURCE_USB));
    TEST_ASSERT_STR_EQ("internal", RBRGen4PowerSource_name(RBRGEN4_POWER_SOURCE_INTERNAL));
    TEST_ASSERT_STR_EQ("external", RBRGen4PowerSource_name(RBRGEN4_POWER_SOURCE_EXTERNAL));

    return true;
}

/*
 * After the echo of the command, a reply carries keys, not more of a path: a
 * late reply to a command whose path extends this one's, such as one which
 * timed out, is skipped rather than read as this reply with its keys unknown.
 */
TEST_LOGGER4(skipsReplyWithLongerPath)
{
    RBRGen4Instrument instrument;
    TestIOBuffers_init(buffers,
                       "instrument outputformat sn=off schedulelabel=on datetime=on "
                       "crc=off" RESPONSE_TERMINATOR
                       "instrument sn=123456 model=L4" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_getInstrument(conn, &instrument);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ(123456, instrument.sn, "%" PRIi32);
    TEST_ASSERT_STR_EQ("L4", instrument.model);
    TEST_ASSERT_EQ(buffers->readBufferSize, buffers->readBufferPos, "%" PRIi32);

    RBRGen4PowerSource source;
    TestIOBuffers_init(buffers,
                       "instrument power internal voltage=14.21 batterytype=nimh "
                       "used=100" RESPONSE_TERMINATOR
                       "instrument power source=usb" RESPONSE_TERMINATOR,
                       0);
    err = RBRGen4_getPowerSource(conn, &source);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_POWER_SOURCE_USB, source, RBRGen4PowerSource);

    return true;
}

TEST_LOGGER4(powerinternal)
{
    RBRGen4PowerInternal expected = {
        .voltage = 14.21,
        .batteryType = RBRGEN4_INTERNAL_BATTERY_NIMH,
        .used = 100100,
    };
    RBRGen4PowerInternal actual;

    TestIOBuffers_init(buffers,
                       "instrument power internal voltage=14.21 batterytype=nimh "
                       "used=100.100e+003" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_getPowerInternal(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_FLOAT_EQ(expected.voltage, actual.voltage, 0.001f);
    TEST_ASSERT_ENUM_EQ(expected.batteryType, actual.batteryType, RBRGen4InternalBatteryType);
    TEST_ASSERT_FLOAT_EQ(expected.used, actual.used, 0.01f);

    TestIOBuffers_init(buffers,
                       "instrument power internal voltage=14.21 batterytype=other "
                       "used=100.100e+003" RESPONSE_TERMINATOR,
                       0);
    err = RBRGen4_getPowerInternal(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_INTERNAL_BATTERY_OTHER, actual.batteryType, RBRGen4InternalBatteryType);
    TEST_ASSERT_STR_EQ("other", RBRGen4InternalBatteryType_displayName(actual.batteryType));

    return true;
}

typedef struct PowerInternalBatteryTypeTest {
    const char *command;
    const char *response;
    RBRGen4Error expectedError;
    RBRGen4InternalBatteryType batteryType;
} PowerInternalBatteryTypeTest;

TEST_LOGGER4(setPowerInternalBatteryType)
{
    PowerInternalBatteryTypeTest tests[] = {
        {
            .command = "instrument power internal batterytype=lisocl2" COMMAND_TERMINATOR,
            .response = "instrument power internal batterytype=lisocl2" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_INTERNAL_BATTERY_LISOCL2,
        },
        {
            .command = "instrument power internal batterytype=lifes2" COMMAND_TERMINATOR,
            .response = "instrument power internal batterytype=lifes2" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_INTERNAL_BATTERY_LIFES2,
        },
        {
            .command = "instrument power internal batterytype=znmno2" COMMAND_TERMINATOR,
            .response = "instrument power internal batterytype=znmno2" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_INTERNAL_BATTERY_ZNMNO2,
        },
        {
            .command = "instrument power internal batterytype=linimnco" COMMAND_TERMINATOR,
            .response = "instrument power internal batterytype=linimnco" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_INTERNAL_BATTERY_LINIMNCO,
        },
        {
            .command = "instrument power internal batterytype=nimh" COMMAND_TERMINATOR,
            .response = "instrument power internal batterytype=nimh" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_INTERNAL_BATTERY_NIMH,
        },
        {
            .command = "instrument power internal batterytype=other" COMMAND_TERMINATOR,
            .response = "instrument power internal batterytype=other" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_INTERNAL_BATTERY_OTHER,
        },
        {
            .command = "instrument power internal batterytype=none" COMMAND_TERMINATOR,
            .response = "instrument power internal batterytype=none" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_INTERNAL_BATTERY_NONE,
        },
        {0},
    };

    RBRGen4Error err;
    for (int i = 0; tests[i].command != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_setPowerInternalBatteryType(conn, tests[i].batteryType);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
    }
    return true;
}

TEST_LOGGER4(resetPowerInternalUsed)
{
    TestIOBuffers_init(buffers, "instrument power internal used=0.000e+000" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_resetPowerInternalUsed(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("instrument power internal used=0" COMMAND_TERMINATOR, buffers->writeBuffer);
    return true;
}

TEST_LOGGER4(powerexternal)
{
    RBRGen4PowerExternal expected = {
        .voltage = 14.21,
        .batteryType = RBRGEN4_EXTERNAL_BATTERY_FERMATA_LISOCL2,
        .used = 100100,
    };
    RBRGen4PowerExternal actual;

    TestIOBuffers_init(buffers,
                       "instrument power external voltage=14.21 "
                       "batterytype=fermata_lisocl2 used=100.100e+003" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_getPowerExternal(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_FLOAT_EQ(expected.voltage, actual.voltage, 0.001f);
    TEST_ASSERT_ENUM_EQ(expected.batteryType, actual.batteryType, RBRGen4ExternalBatteryType);
    TEST_ASSERT_FLOAT_EQ(expected.used, actual.used, 0.01f);

    return true;
}

typedef struct PowerExternalBatteryTypeTest {
    const char *command;
    const char *response;
    RBRGen4Error expectedError;
    RBRGen4ExternalBatteryType batteryType;
} PowerExternalBatteryTypeTest;

TEST_LOGGER4(setPowerExternalBatteryType)
{
    PowerExternalBatteryTypeTest tests[] = {
        {
            .command = "instrument power external batterytype=fermata_lisocl2" COMMAND_TERMINATOR,
            .response = "instrument power external batterytype=fermata_lisocl2" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_EXTERNAL_BATTERY_FERMATA_LISOCL2,
        },
        {
            .command = "instrument power external batterytype=fermata_znmno2" COMMAND_TERMINATOR,
            .response = "instrument power external batterytype=fermata_znmno2" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_EXTERNAL_BATTERY_FERMATA_ZNMNO2,
        },
        {
            .command = "instrument power external batterytype=fermette_limno2" COMMAND_TERMINATOR,
            .response = "instrument power external batterytype=fermette_limno2" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_EXTERNAL_BATTERY_FERMETTE_LIMNO2,
        },
        {
            .command = "instrument power external batterytype=fermette3_lisocl2" COMMAND_TERMINATOR,
            .response =
                "instrument power external batterytype=fermette3_lisocl2" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_EXTERNAL_BATTERY_FERMETTE3_LISOCL2,
        },
        {
            .command = "instrument power external batterytype=fermette3_lifes2" COMMAND_TERMINATOR,
            .response =
                "instrument power external batterytype=fermette3_lifes2" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_EXTERNAL_BATTERY_FERMETTE3_LIFES2,
        },
        {
            .command = "instrument power external batterytype=fermette3_znmno2" COMMAND_TERMINATOR,
            .response =
                "instrument power external batterytype=fermette3_znmno2" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_EXTERNAL_BATTERY_FERMETTE3_ZNMNO2,
        },
        {
            .command =
                "instrument power external batterytype=fermette3_linimnco" COMMAND_TERMINATOR,
            .response =
                "instrument power external batterytype=fermette3_linimnco" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_EXTERNAL_BATTERY_FERMETTE3_LINIMNCO,
        },
        {
            .command = "instrument power external batterytype=fermette3_nimh" COMMAND_TERMINATOR,
            .response = "instrument power external batterytype=fermette3_nimh" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_EXTERNAL_BATTERY_FERMETTE3_NIMH,
        },
        {
            .command = "instrument power external batterytype=fermata_nimh" COMMAND_TERMINATOR,
            .response = "instrument power external batterytype=fermata_nimh" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_EXTERNAL_BATTERY_FERMATA_NIMH,
        },
        {
            .command = "instrument power external batterytype=other" COMMAND_TERMINATOR,
            .response = "instrument power external batterytype=other" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_EXTERNAL_BATTERY_OTHER,
        },
        {
            .command = "instrument power external batterytype=none" COMMAND_TERMINATOR,
            .response = "instrument power external batterytype=none" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .batteryType = RBRGEN4_EXTERNAL_BATTERY_NONE,
        },
        {0},
    };

    RBRGen4Error err;
    for (int i = 0; tests[i].command != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_setPowerExternalBatteryType(conn, tests[i].batteryType);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
    }
    return true;
}

TEST_LOGGER4(resetPowerExternalUsed)
{
    TestIOBuffers_init(buffers, "instrument power external used=0.000e+000" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_resetPowerExternalUsed(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("instrument power external used=0" COMMAND_TERMINATOR, buffers->writeBuffer);
    return true;
}

typedef struct InstrumentCommandTest {
    const char *response;
    RBRGen4Error expectedError;
    RBRGen4Instrument expected;
} InstrumentCommandTest;

TEST_LOGGER4(conn)
{
    InstrumentCommandTest tests[] = {
        /* A developer build reports its semver; a released one does not. */
        {
            .response = "instrument state=disabled sn=999999 model=L4 pn=9999999revA "
                        "fwversion=3.0.0 semver=3.0.0-beta.0-10-g1bb23d9c8 fwtype=150 "
                        "fwlock=off name=L4 apiversion=3.2" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .state = RBRGEN4_INSTRUMENT_STATE_DISABLED,
                    .sn = 999999,
                    .model = "L4",
                    .pn = "9999999revA",
                    .fwVersion = "3.0.0",
                    .semver = "3.0.0-beta.0-10-g1bb23d9c8",
                    .fwType = 150,
                    .fwLock = false,
                    .name = "L4",
                    .apiVersion = "3.2",
                },
        },
        /* `busversion`, reported while unlocked, is not modelled. */
        {
            .response = "instrument state=enabled sn=999999 model=L4 pn=9999999revA "
                        "fwversion=3.0.0 semver=3.0.0-beta.0-10-g1bb23d9c8 fwtype=150 "
                        "fwlock=off name=L4 busversion=9 apiversion=3.2" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .state = RBRGEN4_INSTRUMENT_STATE_ENABLED,
                    .sn = 999999,
                    .model = "L4",
                    .pn = "9999999revA",
                    .fwVersion = "3.0.0",
                    .semver = "3.0.0-beta.0-10-g1bb23d9c8",
                    .fwType = 150,
                    .fwLock = false,
                    .name = "L4",
                    .apiVersion = "3.2",
                },
        },
        /* The extended name, with its punctuation. */
        {
            .response = "instrument state=enabled sn=210000 model=RBRsolo4 pn=0123456revA "
                        "fwversion=3.0.0 fwtype=130 fwlock=off name=RBRsolo^4_T.D!fast32 "
                        "apiversion=3.0" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .state = RBRGEN4_INSTRUMENT_STATE_ENABLED,
                    .sn = 210000,
                    .model = "RBRsolo4",
                    .pn = "0123456revA",
                    .fwVersion = "3.0.0",
                    .semver = "",
                    .fwType = 130,
                    .fwLock = false,
                    .name = "RBRsolo^4_T.D!fast32",
                    .apiVersion = "3.0",
                },
        },
        /* Firmware locked to its version, and no extended name. */
        {
            .response = "instrument state=disabled sn=210000 model=RBRsolo4 pn=0123456revA "
                        "fwversion=3.0.0 fwtype=130 fwlock=on apiversion=3.0" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .state = RBRGEN4_INSTRUMENT_STATE_DISABLED,
                    .sn = 210000,
                    .model = "RBRsolo4",
                    .pn = "0123456revA",
                    .fwVersion = "3.0.0",
                    .semver = "",
                    .fwType = 130,
                    .fwLock = true,
                    .name = "",
                    .apiVersion = "3.0",
                },
        },
        {0},
    };
    RBRGen4Error err;
    RBRGen4Instrument actual;

    for (int i = 0; tests[i].response != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getInstrument(conn, &actual);
        TEST_ASSERT_STR_EQ("instrument" COMMAND_TERMINATOR, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_ENUM_EQ(tests[i].expected.state, actual.state, RBRGen4InstrumentState);
        TEST_ASSERT_EQ(tests[i].expected.sn, actual.sn, "%" PRIi32);
        TEST_ASSERT_STR_EQ(tests[i].expected.model, actual.model);
        TEST_ASSERT_STR_EQ(tests[i].expected.pn, actual.pn);
        TEST_ASSERT_STR_EQ(tests[i].expected.fwVersion, actual.fwVersion);
        TEST_ASSERT_STR_EQ(tests[i].expected.semver, actual.semver);
        TEST_ASSERT_EQ(tests[i].expected.fwType, actual.fwType, "%" PRIi32);
        TEST_ASSERT_ENUM_EQ(tests[i].expected.fwLock, actual.fwLock, bool);
        TEST_ASSERT_STR_EQ(tests[i].expected.name, actual.name);
        TEST_ASSERT_STR_EQ(tests[i].expected.apiVersion, actual.apiVersion);
    }
    return true;
}

/* The connection's buffers are supplied by the caller, so a missing or empty
 * buffer has to be refused before any instrument communication happens, both
 * when the connection is opened and when the buffers are replaced later. */
TEST_LOGGER4(openRejectsInvalidBuffers)
{
    uint8_t commandBuffer[RBRGEN4_COMMAND_BUFFER_DEFAULT];
    uint8_t responseBuffer[RBRGEN4_RESPONSE_BUFFER_DEFAULT];

    struct {
        uint8_t *command;
        int32_t commandCapacity;
        uint8_t *response;
        int32_t responseCapacity;
    } tests[] = {
        {
            .command = NULL,
            .commandCapacity = sizeof(commandBuffer),
            .response = responseBuffer,
            .responseCapacity = sizeof(responseBuffer),
        },
        {
            .command = commandBuffer,
            .commandCapacity = 0,
            .response = responseBuffer,
            .responseCapacity = sizeof(responseBuffer),
        },
        {
            .command = commandBuffer,
            .commandCapacity = sizeof(commandBuffer),
            .response = NULL,
            .responseCapacity = sizeof(responseBuffer),
        },
        {
            .command = commandBuffer,
            .commandCapacity = sizeof(commandBuffer),
            .response = responseBuffer,
            .responseCapacity = 0,
        },
        {
            .command = commandBuffer,
            .commandCapacity = sizeof(commandBuffer),
            .response = responseBuffer,
            .responseCapacity = -1,
        },
        /* Room for a line terminator and nothing else can never hold a
         * response. */
        {
            .command = commandBuffer,
            .commandCapacity = sizeof(commandBuffer),
            .response = responseBuffer,
            .responseCapacity = 2,
        },
    };

    RBRGen4 unopened;
    RBRGen4Error err;

    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_open(&unopened, NULL, 0, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_MISSING_CALLBACK, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    const RBRGen4Environment before = conn->environment;

    /* A sample callback whose sample has no readings storage is refused too. */
    RBRGen4Sample noStorage = {.size = 4, .readings = NULL};
    RBRGen4Environment noStorageEnvironment = conn->environment;
    noStorageEnvironment.sampleBuffer = &noStorage;
    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_open(&unopened, &noStorageEnvironment, 0, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i) {
        RBRGen4Environment environment = conn->environment;
        environment.command = tests[i].command;
        environment.commandCapacity = tests[i].commandCapacity;
        environment.response = tests[i].response;
        environment.responseCapacity = tests[i].responseCapacity;

        TestIOBuffers_init(buffers, "", 0);
        err = RBRGen4_open(&unopened, &environment, 0, NULL);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("", buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(
            RBRCOMMON_UNKNOWN_GENERATION, RBRGen4_getGeneration(&unopened), RBRCommonGeneration);

        /* A refused replacement leaves the connection on its current
         * buffer. Exactly one of the two buffers is bad in each case, and
         * only its setter is tried, so the good one never displaces the
         * shared connection's own. */
        if (tests[i].command == NULL || tests[i].commandCapacity <= 0) {
            err = RBRGen4_setCommandBuffer(conn, tests[i].command, tests[i].commandCapacity);
        } else {
            err = RBRGen4_setResponseBuffer(conn, tests[i].response, tests[i].responseCapacity);
        }
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        TEST_ASSERT(conn->environment.command == before.command);
        TEST_ASSERT(conn->environment.commandCapacity == before.commandCapacity);
        TEST_ASSERT(conn->environment.response == before.response);
        TEST_ASSERT(conn->environment.responseCapacity == before.responseCapacity);
    }

    return true;
}

/* Every Gen4 firmware type opens: the RBRsolo and RBRduet, the L4 and the OpH
 * sensor. A Gen3 sensor, and a type no instrument has, do not. */
TEST_LOGGER4(openFirmwareTypes)
{
    uint8_t commandBuffer[RBRGEN4_COMMAND_BUFFER_DEFAULT];
    uint8_t responseBuffer[RBRGEN4_RESPONSE_BUFFER_DEFAULT];
    RBRGen4Environment environment = conn->environment;
    environment.command = commandBuffer;
    environment.commandCapacity = sizeof(commandBuffer);
    environment.response = responseBuffer;
    environment.responseCapacity = sizeof(responseBuffer);

    const struct {
        int32_t fwType;
        RBRGen4Error error;
        RBRCommonGeneration generation;
    } cases[] = {
        {130, RBRGEN4_SUCCESS, RBRCOMMON_LOGGER4},
        {131, RBRGEN4_SUCCESS, RBRCOMMON_LOGGER4},
        {150, RBRGEN4_SUCCESS, RBRCOMMON_LOGGER4},
        {206, RBRGEN4_SUCCESS, RBRCOMMON_LOGGER4},
        {202, RBRGEN4_UNSUPPORTED, RBRCOMMON_LOGGER3},
        {999, RBRGEN4_UNSUPPORTED, RBRCOMMON_UNKNOWN_GENERATION},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char response[256];
        snprintf(response,
                 sizeof(response),
                 "id4 model=RBR sn=1 fwversion=3.0.0 fwtype=%" PRId32
                 " apiversion=3.2" RESPONSE_TERMINATOR
                 "instrument outputformat sn=off schedulelabel=on datetime=on "
                 "crc=off" RESPONSE_TERMINATOR,
                 cases[i].fwType);
        TestIOBuffers_init(buffers, response, 0);

        RBRGen4 opened;
        RBRGen4Error err = RBRGen4_open(&opened, &environment, 0, buffers);
        TEST_ASSERT_ENUM_EQ(cases[i].error, err, RBRGen4Error);
        TEST_ASSERT_ENUM_EQ(
            cases[i].generation, RBRGen4_getGeneration(&opened), RBRCommonGeneration);
    }

    return true;
}

/* An instrument of another generation answers `id4` with an error line, and a
 * device which is not an instrument answers with nothing useful; both are
 * reported as an unsupported instrument. A failing callback is the caller's
 * problem and is reported as itself. */
TEST_LOGGER4(openUnsupportedVersusCallbackError)
{
    RBRGen4 unopened;
    RBRGen4Error err;
    uint8_t commandBuffer[RBRGEN4_COMMAND_BUFFER_DEFAULT];
    uint8_t responseBuffer[RBRGEN4_RESPONSE_BUFFER_DEFAULT];
    RBRGen4Environment environment = conn->environment;
    environment.command = commandBuffer;
    environment.commandCapacity = sizeof(commandBuffer);
    environment.response = responseBuffer;
    environment.responseCapacity = sizeof(responseBuffer);

    TestIOBuffers_init(buffers, "ERR-102 invalid command 'id4'" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_open(&unopened, &environment, 0, buffers);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_UNSUPPORTED, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(
        RBRCOMMON_UNKNOWN_GENERATION, RBRGen4_getGeneration(&unopened), RBRCommonGeneration);

    /* The harness reports a read past its scripted data as a callback
     * error. */
    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_open(&unopened, &environment, 0, buffers);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_CALLBACK_ERROR, err, RBRGen4Error);

    return true;
}

/* An error is reported as `ERR-nnn <message>` and a warning as
 * `WRN-nnn <message>` (errors.yaml): the space separates the number from the
 * message, and is not part of it. */
TEST_LOGGER4(hardwareErrorMessage)
{
    RBRGen4PowerSource actual;

    TestIOBuffers_init(buffers, "ERR-406 cannot pause while disabled" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_getPowerSource(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR_CANNOT_PAUSE_WHILE_DISABLED,
                        RBRGen4_getLastHardwareError(conn),
                        RBRGen4HardwareError);
    TEST_ASSERT_STR_EQ("cannot pause while disabled", RBRGen4_getLastHardwareErrorMessage(conn));

    TestIOBuffers_init(
        buffers, "WRN-435 instrument state is already disabled" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_getPowerSource(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_RESPONSE_WARNING, conn->response.type, RBRGen4ResponseType);
    TEST_ASSERT_STR_EQ("instrument state is already disabled", conn->response.response);

    /* A number alone has no message. */
    TestIOBuffers_init(buffers, "ERR-406" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_getPowerSource(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT(RBRGen4_getLastHardwareErrorMessage(conn) == NULL);

    return true;
}

/* Replacing the buffers carries nothing over from the old ones: the response
 * state is reset as by RBRGen4_resetResponseBuffer() when the response buffer
 * changes, and the next command goes out through the new command buffer. */
TEST_LOGGER4(setCommandAndResponseBuffers)
{
    RBRGen4Error err;
    RBRGen4PowerSource actual;
    const RBRGen4Environment before = conn->environment;
    uint8_t commandBuffer[RBRGEN4_COMMAND_BUFFER_DEFAULT];
    uint8_t responseBuffer[RBRGEN4_RESPONSE_BUFFER_DEFAULT];

    /* Leave a second response buffered behind a hardware error. */
    TestIOBuffers_init(buffers,
                       "ERR-108 invalid argument to command: 'bogus'" RESPONSE_TERMINATOR
                       "instrument power source=external" RESPONSE_TERMINATOR,
                       0);
    err = RBRGen4_getPowerSource(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT(RBRGen4_getLastHardwareErrorMessage(conn) != NULL);

    /* Replacing the command buffer leaves the response state alone. */
    err = RBRGen4_setCommandBuffer(conn, commandBuffer, sizeof(commandBuffer));
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT(conn->environment.command == commandBuffer);
    TEST_ASSERT(conn->environment.commandCapacity == sizeof(commandBuffer));
    TEST_ASSERT_EQ(0, conn->commandBufferLength, "%" PRIi32);
    TEST_ASSERT(RBRGen4_getLastHardwareErrorMessage(conn) != NULL);

    err = RBRGen4_setResponseBuffer(conn, responseBuffer, sizeof(responseBuffer));
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT(conn->environment.response == responseBuffer);
    TEST_ASSERT(conn->environment.responseCapacity == sizeof(responseBuffer));
    TEST_ASSERT_EQ(0, conn->responseBufferLength, "%" PRIi32);
    TEST_ASSERT(RBRGen4_getLastHardwareErrorMessage(conn) == NULL);

    /* The buffered second response is gone with the old buffer, so the reply
     * the instrument sends now answers this command; it was built in the new
     * command buffer. */
    TestIOBuffers_init(buffers, "instrument power source=internal" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_getPowerSource(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_POWER_SOURCE_INTERNAL, actual, RBRGen4PowerSource);
    TEST_ASSERT(memcmp(commandBuffer, "instrument power", sizeof("instrument power") - 1) == 0);

    /* Put the shared connection back on its own buffers. */
    err = RBRGen4_setCommandBuffer(conn, before.command, before.commandCapacity);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    err = RBRGen4_setResponseBuffer(conn, before.response, before.responseCapacity);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);

    return true;
}

/* A response buffer handed between connections carries whatever the previous
 * one left in it, so the reset has to discard the leftovers rather than let
 * the next command parse them as its own. */
TEST_LOGGER4(resetResponseBuffer)
{
    RBRGen4Error err;
    RBRGen4PowerSource actual;

    /* Two responses arrive together: the error satisfies the command and
     * leaves a message pointing into the buffer; the second response stays
     * buffered behind it. */
    TestIOBuffers_init(buffers,
                       "ERR-108 invalid argument to command: 'bogus'" RESPONSE_TERMINATOR
                       "instrument power source=external" RESPONSE_TERMINATOR,
                       0);
    err = RBRGen4_getPowerSource(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT(RBRGen4_getLastHardwareErrorMessage(conn) != NULL);

    RBRGen4_resetResponseBuffer(conn);

    /* The reset drops the message view along with the buffered data. */
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_HARDWARE_ERROR_NONE, RBRGen4_getLastHardwareError(conn), RBRGen4HardwareError);
    TEST_ASSERT(RBRGen4_getLastHardwareErrorMessage(conn) == NULL);

    /* Without the reset, the buffered second response would answer this
     * command instead of the one the instrument sends now. */
    TestIOBuffers_init(buffers, "instrument power source=internal" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_getPowerSource(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_POWER_SOURCE_INTERNAL, actual, RBRGen4PowerSource);

    return true;
}

/* A line longer than the buffer met while waiting for a reply is drained and
 * skipped; the reply behind it still answers the command. */
TEST_LOGGER4(responseBufferOverflow)
{
    RBRGen4Error err;
    RBRGen4PowerSource actual;

    /* One line longer than the buffer, followed by the reply. */
    static char response[RBRGEN4_RESPONSE_BUFFER_DEFAULT + 64];
    const char *rest = "instrument power source=internal" RESPONSE_TERMINATOR;
    size_t overlong = sizeof(response) - strlen(RESPONSE_TERMINATOR) - strlen(rest) - 1;
    memset(response, 'a', overlong);
    strcpy(response + overlong, RESPONSE_TERMINATOR);
    strcat(response, rest);

    TestIOBuffers_init(buffers, response, 0);
    err = RBRGen4_getPowerSource(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_POWER_SOURCE_INTERNAL, actual, RBRGen4PowerSource);

    return true;
}

/** \brief A clock which stands still until the fixture has been read, then
 * steps past the command timeout on every call. */
static RBRGen4Error overflowReplyTime(const RBRGen4 *conn, RBRGen4DateTime *time)
{
    TestIOBuffers *buffers = (TestIOBuffers *) RBRGen4_getUserData(conn);
    static RBRGen4DateTime clock;
    if (buffers->readBufferPos < buffers->readBufferSize) {
        clock = 0;
    } else {
        clock += conn->commandTimeout + 1;
    }
    *time = clock;
    return RBRGEN4_SUCCESS;
}

/* When the oversized line was the reply itself, nothing else arrives; the
 * wait ends as RESPONSE_TOO_LONG rather than a bare timeout. */
TEST_LOGGER4(responseBufferOverflowReply)
{
    RBRGen4Error err;
    RBRGen4PowerSource actual;
    RBRGen4TimeCallback savedTime = conn->environment.time;

    static char response[RBRGEN4_RESPONSE_BUFFER_DEFAULT + 64];
    memset(response, 'a', sizeof(response) - strlen(RESPONSE_TERMINATOR) - 1);
    strcpy(response + sizeof(response) - strlen(RESPONSE_TERMINATOR) - 1, RESPONSE_TERMINATOR);

    TestIOBuffers_init(buffers, response, 0);
    conn->environment.time = overflowReplyTime;
    err = RBRGen4_getPowerSource(conn, &actual);
    conn->environment.time = savedTime;
    TEST_ASSERT_ENUM_EQ(RBRGEN4_RESPONSE_TOO_LONG, err, RBRGen4Error);

    /* Nothing of the oversized line lingers. */
    TestIOBuffers_init(buffers, "instrument power source=internal" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_getPowerSource(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_POWER_SOURCE_INTERNAL, actual, RBRGen4PowerSource);

    return true;
}

/** \brief A clock which advances by a second on every call, whatever has been
 * read. */
static RBRGen4DateTime tickingClock;
static RBRGen4Error tickingTime(const RBRGen4 *conn, RBRGen4DateTime *time)
{
    (void) conn;
    tickingClock += 1000;
    *time = tickingClock;
    return RBRGEN4_SUCCESS;
}

/* The command timeout bounds the whole wait for a reply. An instrument
 * streaming lines too long for the buffer must not keep the wait alive one
 * line at a time: once the timeout has elapsed the command fails, and as an
 * oversized line was met, it fails with RESPONSE_TOO_LONG. */
TEST_LOGGER4(responseBufferOverflowStream)
{
    RBRGen4Error err;
    RBRGen4PowerSource actual;
    RBRGen4TimeCallback savedTime = conn->environment.time;

    /* Eight oversized lines, each needing several reads and clock checks, so
     * the timeout elapses long before the fixture runs dry. Relies on the
     * harness handing over at least a hundred or so bytes per read; smaller
     * reads spend the timeout before the first line overflows and the test
     * fails with TIMEOUT. */
    static char line[RBRGEN4_RESPONSE_BUFFER_DEFAULT + 16];
    memset(line, 'a', sizeof(line) - strlen(RESPONSE_TERMINATOR) - 1);
    strcpy(line + sizeof(line) - strlen(RESPONSE_TERMINATOR) - 1, RESPONSE_TERMINATOR);
    static char stream[8 * sizeof(line)];
    stream[0] = '\0';
    for (int i = 0; i < 8; i++) {
        strcat(stream, line);
    }

    /* The harness opens its connections with no command timeout; give this
     * one a few ticks' worth. */
    RBRGen4DateTime savedTimeout = RBRGen4_getCommandTimeout(conn);
    RBRGen4_setCommandTimeout(conn, 8000);
    TestIOBuffers_init(buffers, stream, 0);
    tickingClock = 0;
    conn->environment.time = tickingTime;
    err = RBRGen4_getPowerSource(conn, &actual);
    conn->environment.time = savedTime;
    RBRGen4_setCommandTimeout(conn, savedTimeout);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_RESPONSE_TOO_LONG, err, RBRGen4Error);

    return true;
}

/* An oversized line met before a retry belongs to the first attempt. When
 * the resent command times out, that is a timeout, not a buffer problem. */
TEST_LOGGER4(responseBufferOverflowRetry)
{
    RBRGen4Error err;
    RBRGen4PowerSource actual;
    RBRGen4TimeCallback savedTime = conn->environment.time;

    static char response[RBRGEN4_RESPONSE_BUFFER_DEFAULT + 64];
    memset(response, 'a', sizeof(response) - strlen(RESPONSE_TERMINATOR) - 1);
    strcpy(response + sizeof(response) - strlen(RESPONSE_TERMINATOR) - 1, RESPONSE_TERMINATOR);
    static char fixture[sizeof(response) + 64];
    /* The oversized line, then an invalid-command error which ends with our
     * command: garbage was ahead of it on the link, so it is resent. */
    snprintf(fixture,
             sizeof(fixture),
             "%sERR-102 invalid command 'xinstrument'" RESPONSE_TERMINATOR,
             response);

    TestIOBuffers_init(buffers, fixture, 0);
    conn->environment.time = overflowReplyTime;
    err = RBRGen4_getPowerSource(conn, &actual);
    conn->environment.time = savedTime;
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TIMEOUT, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("instrument power" COMMAND_TERMINATOR "instrument power" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

/* An oversized line whose body exactly fills the buffer puts the first byte
 * of its terminator in the last slot. The discard must still stop at that
 * terminator rather than run on into the reply behind it. */
TEST_LOGGER4(responseBufferOverflowAtBoundary)
{
    RBRGen4Error err;
    RBRGen4PowerSource actual;

    static char response[RBRGEN4_RESPONSE_BUFFER_DEFAULT + 64];
    const char *rest = "instrument power source=internal" RESPONSE_TERMINATOR;
    memset(response, 'a', RBRGEN4_RESPONSE_BUFFER_DEFAULT - 1);
    strcpy(response + RBRGEN4_RESPONSE_BUFFER_DEFAULT - 1, RESPONSE_TERMINATOR);
    strcat(response, rest);

    TestIOBuffers_init(buffers, response, 0);
    err = RBRGen4_getPowerSource(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_POWER_SOURCE_INTERNAL, actual, RBRGen4PowerSource);

    return true;
}

/* Losing the link part-way through an oversized line forgets the fragment
 * read so far, so a reply arriving once the link comes back is not glued to
 * it and lost. */
TEST_LOGGER4(responseBufferOverflowInterrupted)
{
    RBRGen4Error err;
    RBRGen4PowerSource actual;

    /* More than a buffer's worth of the line arrives, then the link goes
     * quiet: the read callback running dry stands in for a lost link. */
    static char head[RBRGEN4_RESPONSE_BUFFER_DEFAULT + 16];
    memset(head, 'a', sizeof(head) - 1);
    head[sizeof(head) - 1] = '\0';
    TestIOBuffers_init(buffers, head, 0);
    err = RBRGen4_getPowerSource(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_CALLBACK_ERROR, err, RBRGen4Error);

    /* Nothing of the oversized line ever follows; the next reply is whole. */
    TestIOBuffers_init(buffers, "instrument power source=internal" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_getPowerSource(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_POWER_SOURCE_INTERNAL, actual, RBRGen4PowerSource);

    return true;
}

/** \brief A clock which jumps past any command timeout as soon as anything
 * has been read, so the deadline lands right after the read which fills the
 * response buffer. */
static RBRGen4Error overflowTimeoutTime(const RBRGen4 *conn, RBRGen4DateTime *time)
{
    TestIOBuffers *buffers = (TestIOBuffers *) RBRGen4_getUserData(conn);
    *time = buffers->readBufferPos > 0 ? INT64_MAX / 2 : 0;
    return RBRGEN4_SUCCESS;
}

/* The read which fills the buffer may also be the one which crosses the
 * deadline. The buffer was too small regardless, and that is what is
 * reported, without waiting out a second timeout. Should the tail of the
 * line turn up later, it is skipped like any other unrelated line. */
TEST_LOGGER4(responseBufferOverflowTimeout)
{
    RBRGen4Error err;
    RBRGen4PowerSource actual;
    RBRGen4TimeCallback savedTime = conn->environment.time;

    /* More than a buffer's worth, so the first read fills the buffer without
     * running the fixture dry. */
    static char head[RBRGEN4_RESPONSE_BUFFER_DEFAULT + 16];
    memset(head, 'a', sizeof(head) - 1);
    head[sizeof(head) - 1] = '\0';
    TestIOBuffers_init(buffers, head, 0);
    conn->environment.time = overflowTimeoutTime;
    err = RBRGen4_getPowerSource(conn, &actual);
    conn->environment.time = savedTime;
    TEST_ASSERT_ENUM_EQ(RBRGEN4_RESPONSE_TOO_LONG, err, RBRGen4Error);

    TestIOBuffers_init(buffers,
                       "aaaaaaaa" RESPONSE_TERMINATOR
                       "instrument power source=internal" RESPONSE_TERMINATOR,
                       0);
    err = RBRGen4_getPowerSource(conn, &actual);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_POWER_SOURCE_INTERNAL, actual, RBRGen4PowerSource);

    return true;
}

typedef struct HardwareErrorTest {
    int32_t code;
    RBRGen4HardwareError error;
    const char *name;
} HardwareErrorTest;

/*
 * The codes API 3.2 adds, and those it documents which were missing, have the
 * numbers the instrument reports and the messages of the API's error table,
 * placeholders left out, as names.
 */
static const HardwareErrorTest hardwareErrorTests[] = {
    {
        .code = 128,
        .error = RBRGEN4_HARDWARE_ERROR_MISPLACED_ARGUMENT,
        .name = "misplaced argument",
    },
    {
        .code = 406,
        .error = RBRGEN4_HARDWARE_ERROR_CANNOT_PAUSE_WHILE_DISABLED,
        .name = "cannot pause while disabled",
    },
    {
        .code = 407,
        .error = RBRGEN4_HARDWARE_ERROR_CANNOT_RESUME_WHILE_DISABLED,
        .name = "cannot resume while disabled",
    },
    {
        .code = 445,
        .error = RBRGEN4_HARDWARE_ERROR_REQUIRED_NUMBER_OF_SCHEDULES_EXCEEDS_LIMIT,
        .name = "required number of schedules exceeds limit",
    },
    {
        .code = 446,
        .error = RBRGEN4_HARDWARE_ERROR_CANNOT_PAUSE_A_GATED_DEPLOYMENT,
        .name = "cannot pause a gated deployment",
    },
    {
        .code = 447,
        .error = RBRGEN4_HARDWARE_ERROR_CANNOT_RESUME_A_GATED_DEPLOYMENT,
        .name = "cannot resume a gated deployment",
    },
    {
        .code = 448,
        .error = RBRGEN4_HARDWARE_ERROR_TOO_MANY_CHANNEL_READINGS_IN_SCHEDULE,
        .name = "too many channel readings in schedule",
    },
    {
        .code = 449,
        .error = RBRGEN4_HARDWARE_ERROR_SCHEDULE_HAS_NO_SUBSCHEDULES,
        .name = "schedule has no sub-schedules",
    },
    {
        .code = 450,
        .error = RBRGEN4_HARDWARE_ERROR_SUBSCHEDULE_NEVER_EXITS_AND_IS_NOT_LAST_IN_ITS_SCHEDULE,
        .name = "sub-schedule never exits and is not last in its schedule",
    },
    {
        .code = 451,
        .error = RBRGEN4_HARDWARE_ERROR_KEY_OF_SUBSCHEDULE_IS_NOT_SET,
        .name = "key of sub-schedule is not set",
    },
    {
        .code = 452,
        .error = RBRGEN4_HARDWARE_ERROR_REPEATCOUNT_OF_SCHEDULE_IS_NOT_SET,
        .name = "repeatcount of schedule is not set",
    },
    {
        .code = 453,
        .error = RBRGEN4_HARDWARE_ERROR_KEY_OF_NOTIFIER_IS_NOT_SET,
        .name = "key of notifier is not set",
    },
    {
        .code = 454,
        .error = RBRGEN4_HARDWARE_ERROR_VALUE_OF_MESSAGE_IS_NOT_SET,
        .name = "value of message is not set",
    },
    {
        .code = 456,
        .error =
            RBRGEN4_HARDWARE_ERROR_REFERENCE_IS_NOT_RELEASED_BY_A_SCHEDULE_OF_THE_CONFIGURATION,
        .name = "reference is not released by a schedule of the configuration",
    },
    {
        .code = 457,
        .error = RBRGEN4_HARDWARE_ERROR_WINDOW_SETTINGS_OF_SUBSCHEDULE_ARE_INCONSISTENT,
        .name = "window settings of sub-schedule are inconsistent",
    },
    {
        .code = 458,
        .error =
            RBRGEN4_HARDWARE_ERROR_CHANNEL_OF_AN_AGGREGATING_SCHEDULE_IS_NOT_AN_AGGREGATE_CHANNEL,
        .name = "channel of an aggregating schedule is not an aggregate channel",
    },
    {
        .code = 459,
        .error =
            RBRGEN4_HARDWARE_ERROR_RAW_MODE_IS_NOT_AVAILABLE_WITH_A_NOTIFIER_OR_A_WINDOW_REFERENCE,
        .name = "raw mode is not available with a notifier or a window reference",
    },
    {
        .code = 460,
        .error = RBRGEN4_HARDWARE_ERROR_MESSAGE_LISTED_BY_A_CHANNEL_IS_NOT_VALUED,
        .name = "message listed by a channel is not valued",
    },
    {
        .code = 461,
        .error = RBRGEN4_HARDWARE_ERROR_CANNOT_POST_A_MESSAGE_WHILE_DISABLED,
        .name = "cannot post a message while disabled",
    },
    {
        .code = 462,
        .error =
            RBRGEN4_HARDWARE_ERROR_RAW_MODE_IS_NOT_AVAILABLE_WITH_CAST_DETECTION_OR_THE_WET_SWITCH,
        .name = "raw mode is not available with cast detection or the wet switch",
    },
    {
        .code = 463,
        .error = RBRGEN4_HARDWARE_ERROR_SUBSCHEDULE_TAKES_NO_SAMPLES_BUT_NEEDS_THEM,
        .name = "sub-schedule takes no samples but needs them",
    },
    {0},
};

TEST_LOGGER4(hardwareErrorNames)
{
    for (int i = 0; hardwareErrorTests[i].name != NULL; i++) {
        const HardwareErrorTest *test = &hardwareErrorTests[i];
        TEST_ASSERT_EQ(test->code, (int32_t) test->error, "%" PRIi32);
        TEST_ASSERT_STR_EQ(test->name,
                           RBRGen4HardwareError_name((RBRGen4HardwareError) test->code));
    }

    return true;
}

/**
 * \brief Check the name a function gives a count, an unknown value and one past
 * every enumerator.
 */
#define TEST_UNKNOWN_NAME(_name, _count, _unknown, _expected) \
    do {                                                      \
        TEST_ASSERT_STR_EQ(_expected, _name(_count));         \
        TEST_ASSERT_STR_EQ(_expected, _name(_unknown));       \
        TEST_ASSERT_STR_EQ(_expected, _name(_unknown + 1));   \
    } while (0)

/* A count and an unknown value share one name, to spare the flash a string of
 * each would take; it is never NULL, so it can be printed. */
TEST_LOGGER4(unknownNames)
{
    (void) conn;
    (void) buffers;

    TEST_UNKNOWN_NAME(
        RBRGen4Error_name, RBRGEN4_ERROR_COUNT, RBRGEN4_UNKNOWN_ERROR, "unknown error");
    TEST_UNKNOWN_NAME(
        RBRGen4DataType_name, RBRGEN4_DATA_TYPE_COUNT, RBRGEN4_UNKNOWN_DATA_TYPE, "unknown");
    TEST_UNKNOWN_NAME(RBRGen4ResponseType_name,
                      RBRGEN4_RESPONSE_TYPE_COUNT,
                      RBRGEN4_RESPONSE_UNKNOWN_TYPE,
                      "unknown");
    TEST_UNKNOWN_NAME(
        RBRGen4LinkType_name, RBRGEN4_LINK_TYPE_COUNT, RBRGEN4_UNKNOWN_LINK_TYPE, "unknown");
    TEST_UNKNOWN_NAME(RBRGen4ScheduleStream_name,
                      RBRGEN4_SCHEDULE_STREAM_COUNT,
                      RBRGEN4_UNKNOWN_SCHEDULE_STREAM,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4ScheduleRepeat_name,
                      RBRGEN4_SCHEDULE_REPEAT_COUNT,
                      RBRGEN4_UNKNOWN_SCHEDULE_REPEAT,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4ChannelNature_name,
                      RBRGEN4_CHANNEL_NATURE_COUNT,
                      RBRGEN4_UNKNOWN_CHANNEL_NATURE,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4SettingsState_name,
                      RBRGEN4_SETTINGS_STATE_COUNT,
                      RBRGEN4_UNKNOWN_SETTINGS_STATE,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4ScheduleStorage_name,
                      RBRGEN4_SCHEDULE_STORAGE_COUNT,
                      RBRGEN4_UNKNOWN_SCHEDULE_STORAGE,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4SubscheduleEntryCond_name,
                      RBRGEN4_SUBSCHEDULE_ENTRY_COND_COUNT,
                      RBRGEN4_UNKNOWN_SUBSCHEDULE_ENTRY_COND,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4SubscheduleExitCond_name,
                      RBRGEN4_SUBSCHEDULE_EXIT_COND_COUNT,
                      RBRGEN4_UNKNOWN_SUBSCHEDULE_EXIT_COND,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4SubscheduleWindow_name,
                      RBRGEN4_SUBSCHEDULE_WINDOW_COUNT,
                      RBRGEN4_UNKNOWN_SUBSCHEDULE_WINDOW,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4SubscheduleBinDirection_name,
                      RBRGEN4_SUBSCHEDULE_BIN_DIRECTION_COUNT,
                      RBRGEN4_UNKNOWN_SUBSCHEDULE_BIN_DIRECTION,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4MessageClass_name,
                      RBRGEN4_MESSAGE_CLASS_COUNT,
                      RBRGEN4_UNKNOWN_MESSAGE_CLASS,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4NotifierOperator_name,
                      RBRGEN4_NOTIFIER_OPERATOR_COUNT,
                      RBRGEN4_UNKNOWN_NOTIFIER_OPERATOR,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4NotifierTrigger_name,
                      RBRGEN4_NOTIFIER_TRIGGER_COUNT,
                      RBRGEN4_UNKNOWN_NOTIFIER_TRIGGER,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4DeploymentStatus_name,
                      RBRGEN4_DEPLOYMENT_STATUS_COUNT,
                      RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4DeploymentGate_name,
                      RBRGEN4_DEPLOYMENT_GATE_COUNT,
                      RBRGEN4_UNKNOWN_DEPLOYMENT_GATE,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4InstrumentState_name,
                      RBRGEN4_INSTRUMENT_STATE_COUNT,
                      RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4PowerSource_name,
                      RBRGEN4_POWER_SOURCE_COUNT,
                      RBRGEN4_UNKNOWN_POWER_SOURCE,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4InternalBatteryType_name,
                      RBRGEN4_INTERNAL_BATTERY_COUNT,
                      RBRGEN4_UNKNOWN_INTERNAL_BATTERY,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4InternalBatteryType_displayName,
                      RBRGEN4_INTERNAL_BATTERY_COUNT,
                      RBRGEN4_UNKNOWN_INTERNAL_BATTERY,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4ExternalBatteryType_name,
                      RBRGEN4_EXTERNAL_BATTERY_COUNT,
                      RBRGEN4_UNKNOWN_EXTERNAL_BATTERY,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4ExternalBatteryType_displayName,
                      RBRGEN4_EXTERNAL_BATTERY_COUNT,
                      RBRGEN4_UNKNOWN_EXTERNAL_BATTERY,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4StorageAccess_name,
                      RBRGEN4_STORAGE_ACCESS_COUNT,
                      RBRGEN4_UNKNOWN_STORAGE_ACCESS,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4DatasetStatus_name,
                      RBRGEN4_DATASET_STATUS_COUNT,
                      RBRGEN4_UNKNOWN_DATASET_STATUS,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4DownloadDataUnit_name,
                      RBRGEN4_DOWNLOAD_DATA_UNIT_COUNT,
                      RBRGEN4_UNKNOWN_DOWNLOAD_DATA_UNIT,
                      "unknown");
    TEST_UNKNOWN_NAME(RBRGen4DownloadEventsUnit_name,
                      RBRGEN4_DOWNLOAD_EVENTS_UNIT_COUNT,
                      RBRGEN4_UNKNOWN_DOWNLOAD_EVENTS_UNIT,
                      "unknown");

    return true;
}

typedef struct HardwareErrorNameTest {
    int32_t code;
    const char *name;
} HardwareErrorNameTest;

/*
 * The codes the library knew before API 3.2 keep their names, and a code it
 * does not know, or a value which is no code, is reported as unknown. The
 * table pairs numbers with names as they were, independently of the library's
 * own table, so that a code paired with the wrong name there fails here.
 */
TEST_LOGGER4(hardwareErrorNameLookup)
{
    HardwareErrorNameTest tests[] = {
        {.code = 0, .name = "none"},
        {.code = 101, .name = "command parser busy"},
        {.code = 102, .name = "invalid command"},
        {.code = 104, .name = "feature not yet implemented"},
        {.code = 105, .name = "command prohibited while logging"},
        {.code = 106, .name = "command prohibited during polling persistence window"},
        {.code = 107, .name = "expected argument missing"},
        {.code = 108, .name = "invalid argument to command"},
        {.code = 109, .name = "feature not available"},
        {.code = 110, .name = "buffer full"},
        {.code = 111, .name = "command failed"},
        {.code = 114, .name = "feature not supported by hardware"},
        {.code = 115, .name = "syntax error"},
        {.code = 116, .name = "parse error"},
        {.code = 117, .name = "unknown qualifier"},
        {.code = 118, .name = "invalid qualifier"},
        {.code = 119, .name = "missing qualifier"},
        {.code = 120, .name = "label is already in use"},
        {.code = 121, .name = "no qualified objects"},
        {.code = 122, .name = "value is too long"},
        {.code = 123, .name = "value is a keyword and cannot be used as a value"},
        {.code = 124, .name = "value cannot be set multiple times"},
        {.code = 125, .name = "parameter is read only"},
        {.code = 126, .name = "arguments result in ambiguous command"},
        {.code = 127, .name = "no value has been set"},
        {.code = 129, .name = "no more entries allowed in list"},
        {.code = 130, .name = "label is a keyword and cannot be used as a label"},
        {.code = 131, .name = "illegal character in label"},
        {.code = 301, .name = "memory erase not completed"},
        {.code = 302, .name = "download tracking failed, specify all parameters"},
        {.code = 303, .name = "storage access must be set to 'instrument' prior to being used"},
        {.code = 304, .name = "dataset not found"},
        {.code = 305, .name = "storage access already at selected location"},
        {.code = 306, .name = "eeprom memory error"},
        {.code = 307, .name = "storage media error"},
        {.code = 401, .name = "estimated memory usage exceeds capacity"},
        {.code = 402, .name = "memory not empty, erase first"},
        {.code = 403, .name = "end time must be after start time"},
        {.code = 404, .name = "end time must be after current time"},
        {.code = 405, .name = "failed to enable for logging"},
        {.code = 408, .name = "instrument was already enabled"},
        {.code = 410, .name = "no sampling channels active"},
        {.code = 411, .name = "period not valid for selected mode"},
        {.code = 412, .name = "burst parameters inconsistent"},
        {.code = 413, .name = "period too short for serial streaming"},
        {.code = 414, .name = "thresholding interval not valid"},
        {.code = 415, .name = "more than one gating condition is enabled"},
        {.code = 416, .name = "wrong regimes setting"},
        {.code = 417, .name = "no gating allowed with regimes mode"},
        {.code = 418, .name = "cast detection needs a pressure/depth channel"},
        {.code = 419, .name = "calibration coefficients are missing"},
        {.code = 420, .name = "required channel is turned off"},
        {.code = 421, .name = "ddsampling mode needs pressure channel"},
        {.code = 423, .name = "wrong ddsampling settings"},
        {.code = 429, .name = "unable to estimate memory usage"},
        {.code = 430, .name = "empty schedule list in configuration"},
        {.code = 431, .name = "dataset limit reached, delete dataset(s) to make space"},
        {.code = 433, .name = "no start time specified for gating by time"},
        {.code = 434, .name = "starttime accessible only if gating by time"},
        {.code = 435, .name = "instrument state is already disabled"},
        {.code = 436, .name = "instrument was already enabled with different settings"},
        {.code = 437, .name = "invalid argument, data storage is not available"},
        {.code = 438, .name = "channels on sensor split across schedules"},
        {.code = 439, .name = "no sampling groups active in schedule"},
        {.code = 440, .name = "incompatible periods for schedules with common channels"},
        {.code = 441, .name = "config has too many channels/sensors for given sampling rate(s)"},
        {.code = 442, .name = "config streaming too much data for current baud rate"},
        {.code = 443, .name = "channel is misconfigured"},
        {.code = 444, .name = "period too short for channel"},
        {.code = 501, .name = "item is not configured"},
        {.code = 505, .name = "no channels configured"},
        {.code = 508, .name = "sensor has no root channels"},
        {.code = 509, .name = "channel does not belong to a peripheral"},
        {.code = 601, .name = "no calibration for channel"},
        {.code = 701, .name = "device error"},
        {.code = 702, .name = "no devices configured"},
        {.code = 703, .name = "device schedule inconsistent"},
        {.code = 704, .name = "device is not enabled"},
        {.code = 705, .name = "multiple operations not supported"},
        {.code = 706, .name = "discovery incomplete"},
        {.code = 707, .name = "unsupported instrument"},
        {.code = 708, .name = "unsupported firmware version"},
        {.code = 709, .name = "failed to initialize peripheral"},
        {.code = 710, .name = "peripheral does not support passthrough"},
        {.code = 711, .name = "leaving passthrough"},
        /* API 3.2 has no ERR-455. */
        {.code = 455, .name = "unknown hardware error"},
        {.code = 999, .name = "unknown hardware error"},
        {.code = -1, .name = "unknown hardware error"},
        {0},
    };

    for (int i = 0; tests[i].name != NULL; i++) {
        TEST_ASSERT_STR_EQ(tests[i].name,
                           RBRGen4HardwareError_name((RBRGen4HardwareError) tests[i].code));
    }

    return true;
}

TEST_LOGGER4(reboot)
{
    TestIOBuffers_init(buffers, "", 0);
    RBRGen4Error err = RBRGen4_reboot(conn, 10000);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("instrument reboot delay=10000" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT(conn->lastActivityTime < 0);

    /* A delay of zero omits the parameter entirely; the command defines no
     * default delay of its own. */
    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_reboot(conn, 0);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ(COMMAND_TERMINATOR COMMAND_TERMINATOR "instrument reboot" COMMAND_TERMINATOR,
                       buffers->writeBuffer);
    TEST_ASSERT(conn->lastActivityTime < 0);

    return true;
}

TEST_LOGGER4(factoryReset)
{
    TestIOBuffers_init(buffers, "instrument factory reset" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_factoryReset(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("instrument factory reset" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

typedef struct OutputFormatTest {
    const char *response;
    RBRGen4OutputFormat expected;
} OutputFormatTest;

static bool test_outputformat(RBRGen4OutputFormat *expected, RBRGen4OutputFormat *actual)
{
    TEST_ASSERT_EQ(expected->sn, actual->sn, "%d");
    TEST_ASSERT_EQ(expected->scheduleLabel, actual->scheduleLabel, "%d");
    TEST_ASSERT_EQ(expected->dateTime, actual->dateTime, "%d");
    TEST_ASSERT_EQ(expected->crc, actual->crc, "%d");

    return true;
}

TEST_LOGGER4(outputformat)
{
    OutputFormatTest tests[] = {
        /* The defaults API 3.2 gives. */
        {
            .response = "instrument outputformat sn=off schedulelabel=on datetime=on "
                        "crc=off" RESPONSE_TERMINATOR,
            .expected =
                {
                    .sn = false,
                    .scheduleLabel = true,
                    .dateTime = true,
                    .crc = false,
                },
        },
        {
            .response = "instrument outputformat sn=on schedulelabel=on datetime=off "
                        "crc=on" RESPONSE_TERMINATOR,
            .expected =
                {
                    .sn = true,
                    .scheduleLabel = true,
                    .dateTime = false,
                    .crc = true,
                },
        },
        /* `datetimeformat`, reported while unlocked, is not modelled. */
        {
            .response = "instrument outputformat sn=off schedulelabel=off datetime=on "
                        "datetimeformat=standard crc=off" RESPONSE_TERMINATOR,
            .expected =
                {
                    .sn = false,
                    .scheduleLabel = false,
                    .dateTime = true,
                    .crc = false,
                },
        },
        {0},
    };

    RBRGen4Error err;
    RBRGen4OutputFormat actual;

    for (int i = 0; tests[i].response != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getOutputFormat(conn, &actual);
        TEST_ASSERT_STR_EQ("instrument outputformat" COMMAND_TERMINATOR, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        if (!test_outputformat(&tests[i].expected, &actual)) {
            return false;
        }
        /* The format is cached for the sample parser. */
        if (!test_outputformat(&tests[i].expected, &conn->outputFormat)) {
            return false;
        }
    }
    return true;
}

TEST_LOGGER4(outputformat_set)
{
    RBRGen4OutputFormat outputformat = {
        .sn = false,
        .scheduleLabel = true,
        .dateTime = true,
        .crc = false,
    };

    /* Every parameter of the command is sent. */
    TestIOBuffers_init(buffers,
                       "instrument outputformat sn=off schedulelabel=on "
                       "datetime=on crc=off" RESPONSE_TERMINATOR,
                       0);
    RBRGen4Error err = RBRGen4_setOutputFormat(conn, &outputformat);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("instrument outputformat sn=off schedulelabel=on "
                       "datetime=on crc=off" COMMAND_TERMINATOR,
                       buffers->writeBuffer);
    if (!test_outputformat(&outputformat, &conn->outputFormat)) {
        return false;
    }

    /* Changing one parameter still sends them all. */
    RBRGen4OutputFormat modified = outputformat;
    modified.crc = true;
    TestIOBuffers_init(buffers,
                       "instrument outputformat sn=off schedulelabel=on "
                       "datetime=on crc=on" RESPONSE_TERMINATOR,
                       0);
    err = RBRGen4_setOutputFormat(conn, &modified);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("instrument outputformat sn=off schedulelabel=on "
                       "datetime=on crc=on" COMMAND_TERMINATOR,
                       buffers->writeBuffer);
    if (!test_outputformat(&modified, &conn->outputFormat)) {
        return false;
    }

    /* A value the instrument rejects must not update the cached format. */
    RBRGen4OutputFormat rejected = modified;
    rejected.crc = false;
    TestIOBuffers_init(
        buffers, "ERR-108 invalid argument to command: 'bogus'" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_setOutputFormat(conn, &rejected);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    if (!test_outputformat(&modified, &conn->outputFormat)) {
        return false;
    }

    return true;
}
