/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file deployment.c
 *
 * \brief Tests for instrument deployment commands.
 */

/* Required for INFINITY, isnan, NAN. */
#include <math.h>

#include "tests.h"
#include "RBRGen4Deployment.h"
#include "RBRGen4Configuration.h"
#include "RBRGen4Instrument.h"

typedef struct GetClockTest {
    const char *response;
    RBRGen4Error expectedError;
    RBRGen4Clock expected;
} GetClockTest;

TEST_LOGGER4(getClock)
{
    GetClockTest tests[] = {
        /* A bare query reports both parameters. */
        {
            .response = "clock datetime=20260824120000 offsetfromutc=0.00" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = 0.0f,
                },
        },
        /* The instrument never signs a positive offset. */
        {
            .response = "clock datetime=20260824120130 offsetfromutc=5.50" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .dateTime = 1787572890000LL,
                    .offsetFromUtc = 5.5f,
                },
        },
        {
            .response = "clock datetime=20260824120000 offsetfromutc=-4.50" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = -4.5f,
                },
        },
        /*
         * The response echoes the parameters in the order they were asked
         * for, so the getter must not depend on their position.
         */
        {
            .response = "clock offsetfromutc=14.00 datetime=20260824120000" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = 14.0f,
                },
        },
        /* An unreported parameter keeps its unset value. */
        {
            .response = "clock datetime=20260824120000" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = NAN,
                },
        },
        {
            .response = "clock" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .dateTime = 0,
                    .offsetFromUtc = NAN,
                },
        },
        /* Keys the library does not model are ignored. */
        {
            .response =
                "clock datetime=20260824120000 offsetfromutc=0.00 bogus=1" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = 0.0f,
                },
        },
        {
            .response = "ERR-105 command prohibited while logging" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expected =
                {
                    .dateTime = 0,
                    .offsetFromUtc = NAN,
                },
        },
        {0},
    };

    RBRGen4Error err;
    RBRGen4Clock actual;

    for (int i = 0; tests[i].response != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getClock(conn, &actual);
        TEST_ASSERT_STR_EQ("clock" COMMAND_TERMINATOR, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        if (err != RBRGEN4_SUCCESS) {
            continue;
        }
        TEST_ASSERT_EQ(tests[i].expected.dateTime, actual.dateTime, "%" PRIi64);
        if (isnan(tests[i].expected.offsetFromUtc)) {
            TEST_ASSERT(isnan(actual.offsetFromUtc));
        } else {
            TEST_ASSERT_FLOAT_EQ(tests[i].expected.offsetFromUtc, actual.offsetFromUtc, 0.005f);
        }
    }

    return true;
}

typedef struct SetClockTest {
    RBRGen4Clock clock;
    const char *command;
    const char *response;
    RBRGen4Error expectedError;
} SetClockTest;

TEST_LOGGER4(setClock)
{
    SetClockTest tests[] = {
        /* Both parameters are always sent. */
        {
            .clock =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = 0.0f,
                },
            .command = "clock datetime=20260824120000 offsetfromutc=0.00" COMMAND_TERMINATOR,
            .response = "clock datetime=20260824120000 offsetfromutc=0.00" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        {
            .clock =
                {
                    .dateTime = 1787572890000LL,
                    .offsetFromUtc = 5.5f,
                },
            .command = "clock datetime=20260824120130 offsetfromutc=5.50" COMMAND_TERMINATOR,
            .response = "clock datetime=20260824120130 offsetfromutc=5.50" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        {
            .clock =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = -12.0f,
                },
            .command = "clock datetime=20260824120000 offsetfromutc=-12.00" COMMAND_TERMINATOR,
            .response = "clock datetime=20260824120000 offsetfromutc=-12.00" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        /* Two digits after the period, rounded half to even. */
        {
            .clock =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = 0.125f,
                },
            .command = "clock datetime=20260824120000 offsetfromutc=0.12" COMMAND_TERMINATOR,
            .response = "clock datetime=20260824120000 offsetfromutc=0.12" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        {
            .clock =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = -9.375f,
                },
            .command = "clock datetime=20260824120000 offsetfromutc=-9.38" COMMAND_TERMINATOR,
            .response = "clock datetime=20260824120000 offsetfromutc=-9.38" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        {
            .clock =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = 5.996f,
                },
            .command = "clock datetime=20260824120000 offsetfromutc=6.00" COMMAND_TERMINATOR,
            .response = "clock datetime=20260824120000 offsetfromutc=6.00" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        {
            .clock =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = -0.001f,
                },
            .command = "clock datetime=20260824120000 offsetfromutc=-0.00" COMMAND_TERMINATOR,
            .response = "clock datetime=20260824120000 offsetfromutc=-0.00" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        /*
         * The offset is not range-checked: an offset the instrument will not
         * accept is sent and refused there.
         */
        {
            .clock =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = 99.0f,
                },
            .command = "clock datetime=20260824120000 offsetfromutc=99.00" COMMAND_TERMINATOR,
            .response = "ERR-108 invalid argument to command: '99.00'" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
        },
        {
            .clock =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = -INFINITY,
                },
            .command = "clock datetime=20260824120000 offsetfromutc=-inf" COMMAND_TERMINATOR,
            .response = "ERR-108 invalid argument to command: '-inf'" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
        },
        /* `NAN` would emit "nan", so it is refused before the command. */
        {
            .clock =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = NAN,
                },
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
        },
        {
            .clock =
                {
                    .dateTime = RBRGEN4_DATETIME_MIN - 1,
                    .offsetFromUtc = 0.0f,
                },
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
        },
        {
            .clock =
                {
                    .dateTime = RBRGEN4_DATETIME_MAX + 1,
                    .offsetFromUtc = 0.0f,
                },
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
        },
        {
            .clock =
                {
                    .dateTime = 1787572800000LL,
                    .offsetFromUtc = 0.0f,
                },
            .command = "clock datetime=20260824120000 offsetfromutc=0.00" COMMAND_TERMINATOR,
            .response = "ERR-105 command prohibited while logging" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
        },
        {.clock = {0}},
    };

    RBRGen4Error err;

    for (int i = 0; tests[i].command != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_setClock(conn, &tests[i].clock);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
    }

    return true;
}

typedef struct GetDeploymentTest {
    const char *response;
    RBRGen4Error expectedError;
    RBRGen4Deployment expected;
} GetDeploymentTest;

TEST_LOGGER4(getDeployment)
{
    GetDeploymentTest tests[] = {
        /*
         * No gating condition, so no start time is reported. `rawmode` is not
         * modelled and is ignored.
         */
        {
            .response = "deployment status=inactive rawmode=off gate=off" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .startTime = 0,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_OFF,
                },
        },
        /* Time gating adds the start time, ahead of the other parameters. */
        {
            .response = "deployment starttime=20300101000000 status=inactive rawmode=off "
                        "gate=time" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .startTime = 1893456000000LL,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_TIME,
                },
        },
        {
            .response = "deployment status=active rawmode=off gate=off" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .startTime = 0,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_ACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_OFF,
                },
        },
        {
            .response = "deployment status=paused rawmode=off gate=off" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .startTime = 0,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_PAUSED,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_OFF,
                },
        },
        {
            .response = "deployment starttime=20300101000000 status=gated rawmode=off "
                        "gate=time" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .startTime = 1893456000000LL,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_GATED,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_TIME,
                },
        },
        /* Every schedule has completed, and the deployment is still enabled. */
        {
            .response = "deployment status=completed rawmode=off gate=off" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .startTime = 0,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_COMPLETED,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_OFF,
                },
        },
        {
            .response =
                "deployment status=inactive rawmode=off gate=twistactivation" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .startTime = 0,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_TWISTACTIVATION,
                },
        },
        {
            .response = "deployment status=inactive rawmode=off gate=wetswitch" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .startTime = 0,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_WETSWITCH,
                },
        },
        /*
         * A value the library does not model reads as unknown rather than as
         * the first member.
         */
        {
            .response = "deployment status=bogus rawmode=off gate=bogus" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .startTime = 0,
                    .status = RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS,
                    .gate = RBRGEN4_UNKNOWN_DEPLOYMENT_GATE,
                },
        },
        /* So do the values API 2.1 used for `active` and `off`. */
        {
            .response = "deployment status=sampling gate=none simulation=off" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .startTime = 0,
                    .status = RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS,
                    .gate = RBRGEN4_UNKNOWN_DEPLOYMENT_GATE,
                },
        },
        /* An unreported parameter is left unknown, not zero. */
        {
            .response = "deployment" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .startTime = 0,
                    .status = RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS,
                    .gate = RBRGEN4_UNKNOWN_DEPLOYMENT_GATE,
                },
        },
        /* Keys the library does not model are ignored. */
        {
            .response =
                "deployment status=inactive rawmode=off gate=off bogus=1" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .startTime = 0,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_OFF,
                },
        },
        {0},
    };

    RBRGen4Error err;
    RBRGen4Deployment actual;

    for (int i = 0; tests[i].response != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getDeployment(conn, &actual);
        TEST_ASSERT_STR_EQ("deployment" COMMAND_TERMINATOR, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_EQ(tests[i].expected.startTime, actual.startTime, "%" PRIi64);
        TEST_ASSERT_ENUM_EQ(tests[i].expected.status, actual.status, RBRGen4DeploymentStatus);
        TEST_ASSERT_ENUM_EQ(tests[i].expected.gate, actual.gate, RBRGen4DeploymentGate);
    }

    return true;
}

typedef struct SetDeploymentTest {
    RBRGen4Deployment deployment;
    const char *command;
    const char *response;
    RBRGen4Error expectedError;
} SetDeploymentTest;

TEST_LOGGER4(setDeployment)
{
    SetDeploymentTest tests[] = {
        /*
         * Without time gating only `gate` is sent: the instrument answers
         * `ERR-108` for `starttime` under any other condition.
         */
        {
            .deployment =
                {
                    .startTime = 0,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_OFF,
                },
            .command = "deployment gate=off" COMMAND_TERMINATOR,
            .response = "deployment gate=off" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        /* A start time left over from a previous read is not sent either. */
        {
            .deployment =
                {
                    .startTime = 1798761600000LL,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_WETSWITCH,
                },
            .command = "deployment gate=wetswitch" COMMAND_TERMINATOR,
            .response = "deployment gate=wetswitch" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        {
            .deployment =
                {
                    .startTime = 0,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_TWISTACTIVATION,
                },
            .command = "deployment gate=twistactivation" COMMAND_TERMINATOR,
            .response = "deployment gate=twistactivation" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        /* Time gating takes both parameters in one command. */
        {
            .deployment =
                {
                    .startTime = 1893456000000LL,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_TIME,
                },
            .command = "deployment gate=time starttime=20300101000000" COMMAND_TERMINATOR,
            .response = "deployment gate=time starttime=20300101000000" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        /*
         * A start time is range-checked only when it is going to be sent, so
         * an out-of-range value under time gating fails and the same value
         * under any other condition does not.
         */
        {
            .deployment =
                {
                    .startTime = RBRGEN4_DATETIME_MIN - 1,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_TIME,
                },
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
        },
        {
            .deployment =
                {
                    .startTime = RBRGEN4_DATETIME_MAX + 1,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_TIME,
                },
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
        },
        {
            .deployment =
                {
                    .startTime = RBRGEN4_DATETIME_MAX + 1,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_OFF,
                },
            .command = "deployment gate=off" COMMAND_TERMINATOR,
            .response = "deployment gate=off" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        /* The sentinels a getter can leave behind never reach the command. */
        {
            .deployment =
                {
                    .startTime = 0,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_UNKNOWN_DEPLOYMENT_GATE,
                },
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
        },
        {
            .deployment =
                {
                    .startTime = 0,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_COUNT,
                },
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
        },
        /* Both writable parameters are unavailable while logging. */
        {
            .deployment =
                {
                    .startTime = 0,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_ACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_OFF,
                },
            .command = "deployment gate=off" COMMAND_TERMINATOR,
            .response = "ERR-105 command prohibited while logging" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
        },
        /* A gating condition the instrument does not allow is refused. */
        {
            .deployment =
                {
                    .startTime = 0,
                    .status = RBRGEN4_DEPLOYMENT_STATUS_INACTIVE,
                    .gate = RBRGEN4_DEPLOYMENT_GATE_WETSWITCH,
                },
            .command = "deployment gate=wetswitch" COMMAND_TERMINATOR,
            .response = "ERR-109 feature not available: 'wetswitch'" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
        },
        {.deployment = {0}},
    };

    RBRGen4Error err;

    for (int i = 0; tests[i].command != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_setDeployment(conn, &tests[i].deployment);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
    }

    return true;
}

typedef struct VerifyTest {
    const RBRGen4Config config;
    const char *datasetLabel;
    const char *command;
    const char *response;
    RBRGen4Error expectedError;
    RBRGen4InstrumentState expectedState;
} VerifyTest;

TEST_LOGGER4(verify)
{
    VerifyTest tests[] = {
        {
            .config =
                {
                    .label = "cf_1",
                },
            .datasetLabel = "ds_1",
            .command = "verify config=cf_1 dataset=ds_1" COMMAND_TERMINATOR,
            .response = "verify config=cf_1 dataset=ds_1 state=enabled" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedState = RBRGEN4_INSTRUMENT_STATE_ENABLED,
        },
        {
            .config =
                {
                    .label = "profiling",
                },
            .datasetLabel = "test",
            .command = "verify config=profiling dataset=test" COMMAND_TERMINATOR,
            .response = "verify config=profiling dataset=test state=enabled" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedState = RBRGEN4_INSTRUMENT_STATE_ENABLED,
        },
        /*
         * A `NULL` dataset label leaves the parameter out, as an instrument
         * whose storage permission is denied requires.
         */
        {
            .config =
                {
                    .label = "cf_1",
                },
            .datasetLabel = NULL,
            .command = "verify config=cf_1" COMMAND_TERMINATOR,
            .response = "verify config=cf_1 state=enabled" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedState = RBRGEN4_INSTRUMENT_STATE_ENABLED,
        },
        /*
         * The response echoes the parameters in whatever order they were
         * sent, and `state` need not come last.
         */
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "d1",
            .command = "verify config=c_test dataset=d1" COMMAND_TERMINATOR,
            .response = "verify state=disabled dataset=d1 config=c_test" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedState = RBRGEN4_INSTRUMENT_STATE_DISABLED,
        },
        /* A state the library does not model reads as unknown. */
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "d1",
            .command = "verify config=c_test dataset=d1" COMMAND_TERMINATOR,
            .response = "verify config=c_test dataset=d1 state=bogus" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        /* A response with no state at all leaves it unknown. */
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "d1",
            .command = "verify config=c_test dataset=d1" COMMAND_TERMINATOR,
            .response = "verify config=c_test dataset=d1" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        /* Out-of-range parameters never reach the instrument. */
        {
            .config =
                {
                    .label = "",
                },
            .datasetLabel = "d1",
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "",
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        /* The longest label the field holds is sent. */
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "0123456789012345678901234567890",
            .command =
                "verify config=c_test dataset=0123456789012345678901234567890" COMMAND_TERMINATOR,
            .response = "verify config=c_test dataset=0123456789012345678901234567890 "
                        "state=enabled" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedState = RBRGEN4_INSTRUMENT_STATE_ENABLED,
        },
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "0123456789012345678901234567890123",
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        /* Every failing check the instrument makes. */
        {
            .config =
                {
                    .label = "nope",
                },
            .datasetLabel = "d1",
            .command = "verify config=nope dataset=d1" COMMAND_TERMINATOR,
            .response = "ERR-108 invalid argument to command: 'nope'" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        /* A label the API does not allow, which the instrument would refuse
         * (ERR-131), is refused before the command. */
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "d.1",
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "d1",
            .command = "verify config=c_test dataset=d1" COMMAND_TERMINATOR,
            .response = "ERR-120 'd1' is already in use" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "d5",
            .command = "verify config=c_test dataset=d5" COMMAND_TERMINATOR,
            .response = "ERR-431 dataset limit of '4' reached, delete dataset(s) to make "
                        "space" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "d2",
            .command = "verify config=c_test dataset=d2" COMMAND_TERMINATOR,
            .response = "ERR-436 instrument was already enabled with different "
                        "settings" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        {.config = {.label = {0}}},
    };

    RBRGen4Error err;
    RBRGen4InstrumentState actual;

    for (int i = 0; tests[i].command != NULL; i++) {
        actual = RBRGEN4_UNKNOWN_INSTRUMENT_STATE;
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_verify(conn, &tests[i].config, tests[i].datasetLabel, &actual);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedState, actual, RBRGen4InstrumentState);
    }

    return true;
}

typedef struct EnableTest {
    const RBRGen4Config config;
    const char *datasetLabel;
    const char *command;
    const char *response;
    RBRGen4Error expectedError;
    RBRGen4InstrumentState expectedState;
} EnableTest;

TEST_LOGGER4(enable)
{
    EnableTest tests[] = {
        {
            .config =
                {
                    .label = "cf_1",
                },
            .datasetLabel = "ds_1",
            .command = "enable config=cf_1 dataset=ds_1" COMMAND_TERMINATOR,
            .response = "enable config=cf_1 dataset=ds_1 state=enabled" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedState = RBRGEN4_INSTRUMENT_STATE_ENABLED,
        },
        {
            .config =
                {
                    .label = "profiling",
                },
            .datasetLabel = "test",
            .command = "enable config=profiling dataset=test" COMMAND_TERMINATOR,
            .response = "enable config=profiling dataset=test state=enabled" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedState = RBRGEN4_INSTRUMENT_STATE_ENABLED,
        },
        /*
         * A `NULL` dataset label leaves the parameter out, as an instrument
         * whose storage permission is denied requires.
         */
        {
            .config =
                {
                    .label = "cf_1",
                },
            .datasetLabel = NULL,
            .command = "enable config=cf_1" COMMAND_TERMINATOR,
            .response = "enable config=cf_1 state=enabled" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedState = RBRGEN4_INSTRUMENT_STATE_ENABLED,
        },
        /* Out-of-range parameters never reach the instrument. */
        {
            .config =
                {
                    .label = "",
                },
            .datasetLabel = "d1",
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "",
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        /* The longest label the field holds is sent. */
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "0123456789012345678901234567890",
            .command =
                "enable config=c_test dataset=0123456789012345678901234567890" COMMAND_TERMINATOR,
            .response = "enable config=c_test dataset=0123456789012345678901234567890 "
                        "state=enabled" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedState = RBRGEN4_INSTRUMENT_STATE_ENABLED,
        },
        /*
         * A label one character past the field is refused rather than
         * truncated into the instrument's 32-byte field.
         */
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "0123456789012345678901234567890123",
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        /* Every failing check the instrument makes. */
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "d1",
            .command = "enable config=c_test dataset=d1" COMMAND_TERMINATOR,
            .response = "ERR-408 instrument was already enabled" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "d2",
            .command = "enable config=c_test dataset=d2" COMMAND_TERMINATOR,
            .response = "ERR-436 instrument was already enabled with different "
                        "settings" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "d1",
            .command = "enable config=c_test dataset=d1" COMMAND_TERMINATOR,
            .response = "ERR-120 'd1' is already in use" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        {
            .config =
                {
                    .label = "c_test",
                },
            .datasetLabel = "d5",
            .command = "enable config=c_test dataset=d5" COMMAND_TERMINATOR,
            .response = "ERR-431 dataset limit of '4' reached, delete dataset(s) to make "
                        "space" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        {
            .config =
                {
                    .label = "c_empty",
                },
            .datasetLabel = "d1",
            .command = "enable config=c_empty dataset=d1" COMMAND_TERMINATOR,
            .response =
                "ERR-430 empty schedule list in configuration 'c_empty'" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        {.config = {.label = {0}}},
    };

    RBRGen4Error err;
    RBRGen4InstrumentState actual;

    for (int i = 0; tests[i].command != NULL; i++) {
        actual = RBRGEN4_UNKNOWN_INSTRUMENT_STATE;
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_enable(conn, &tests[i].config, tests[i].datasetLabel, &actual);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedState, actual, RBRGen4InstrumentState);
    }

    return true;
}

static RBRGen4Error verifyConfigLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Config config = {0};
    RBRGen4InstrumentState state;
    TEST_COPY_LABEL(config.label, label);
    return RBRGen4_verify(conn, &config, "d_1", &state);
}

static RBRGen4Error verifyDatasetLabel(RBRGen4 *conn, const char *label)
{
    const RBRGen4Config config = {
        .label = "c_1",
    };
    RBRGen4InstrumentState state;
    /* `NULL` leaves the dataset out, which is not what is tested here. */
    return RBRGen4_verify(conn, &config, label == NULL ? "" : label, &state);
}

static RBRGen4Error enableConfigLabel(RBRGen4 *conn, const char *label)
{
    RBRGen4Config config = {0};
    RBRGen4InstrumentState state;
    TEST_COPY_LABEL(config.label, label);
    return RBRGen4_enable(conn, &config, "d_1", &state);
}

static RBRGen4Error enableDatasetLabel(RBRGen4 *conn, const char *label)
{
    const RBRGen4Config config = {
        .label = "c_1",
    };
    RBRGen4InstrumentState state;
    return RBRGen4_enable(conn, &config, label == NULL ? "" : label, &state);
}

/* The configuration's label and the dataset's are checked before the
 * command: neither can be `all`, and a carriage return, a line feed, a space
 * or a `/` would split or redirect it. */
TEST_LOGGER4(deploymentRefusesNonLabels)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, verifyConfigLabel));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, verifyDatasetLabel));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, enableConfigLabel));
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, enableDatasetLabel));

    return true;
}

typedef struct DisableTest {
    const char *response;
    RBRGen4Error expectedError;
    RBRGen4ResponseType expectedType;
    RBRGen4HardwareError expectedHardwareError;
    RBRGen4InstrumentState expectedState;
} DisableTest;

TEST_LOGGER4(disable)
{
    DisableTest tests[] = {
        /* The command reports an instrument state, not a deployment status. */
        {
            .response = "disable state=disabled" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedType = RBRGEN4_RESPONSE_INFO,
            .expectedHardwareError = RBRGEN4_HARDWARE_ERROR_NONE,
            .expectedState = RBRGEN4_INSTRUMENT_STATE_DISABLED,
        },
        /*
         * Disabling an instrument that is already disabled is a warning, which
         * the library surfaces as a hardware error with the response type
         * distinguishing it.
         */
        {
            .response = "WRN-435 instrument state is already disabled" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedType = RBRGEN4_RESPONSE_WARNING,
            .expectedHardwareError = RBRGEN4_HARDWARE_ERROR_INSTRUMENT_STATE_IS_ALREADY_DISABLED,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        /* A state the library does not model reads as unknown. */
        {
            .response = "disable state=bogus" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedType = RBRGEN4_RESPONSE_INFO,
            .expectedHardwareError = RBRGEN4_HARDWARE_ERROR_NONE,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        {
            .response = "disable" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedType = RBRGEN4_RESPONSE_INFO,
            .expectedHardwareError = RBRGEN4_HARDWARE_ERROR_NONE,
            .expectedState = RBRGEN4_UNKNOWN_INSTRUMENT_STATE,
        },
        {0},
    };

    RBRGen4Error err;
    RBRGen4InstrumentState actual;

    for (int i = 0; tests[i].response != NULL; i++) {
        actual = RBRGEN4_UNKNOWN_INSTRUMENT_STATE;
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_disable(conn, &actual);
        TEST_ASSERT_STR_EQ("disable" COMMAND_TERMINATOR, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedType, conn->response.type, RBRGen4ResponseType);
        TEST_ASSERT_ENUM_EQ(
            tests[i].expectedHardwareError, conn->response.error, RBRGen4HardwareError);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedState, actual, RBRGen4InstrumentState);
    }

    return true;
}

typedef struct PauseResumeTest {
    const char *response;
    RBRGen4Error expectedError;
    RBRGen4DeploymentStatus expectedStatus;
} PauseResumeTest;

static bool test_pauseResume(RBRGen4 *conn, TestIOBuffers *buffers, const char *command,
                             RBRGen4Error (*call)(RBRGen4 *, RBRGen4DeploymentStatus *),
                             PauseResumeTest *tests)
{
    RBRGen4Error err;
    RBRGen4DeploymentStatus actual;

    for (int i = 0; tests[i].response != NULL; i++) {
        actual = RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS;
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = call(conn, &actual);
        TEST_ASSERT_STR_EQ(command, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedStatus, actual, RBRGen4DeploymentStatus);
    }

    return true;
}

TEST_LOGGER4(pause)
{
    PauseResumeTest tests[] = {
        {
            .response = "pause status=paused" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedStatus = RBRGEN4_DEPLOYMENT_STATUS_PAUSED,
        },
        {
            .response = "ERR-406 cannot pause while disabled" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedStatus = RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS,
        },
        {
            .response = "pause status=bogus" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedStatus = RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS,
        },
        {
            .response = "pause" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedStatus = RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS,
        },
        {0},
    };

    return test_pauseResume(conn, buffers, "pause" COMMAND_TERMINATOR, RBRGen4_pause, tests);
}

TEST_LOGGER4(resume)
{
    PauseResumeTest tests[] = {
        {
            .response = "resume status=active" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedStatus = RBRGEN4_DEPLOYMENT_STATUS_ACTIVE,
        },
        {
            .response = "resume status=gated" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedStatus = RBRGEN4_DEPLOYMENT_STATUS_GATED,
        },
        {
            .response = "ERR-407 cannot resume while disabled" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedStatus = RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS,
        },
        {
            .response = "resume status=bogus" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedStatus = RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS,
        },
        {
            .response = "resume" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedStatus = RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS,
        },
        {0},
    };

    return test_pauseResume(conn, buffers, "resume" COMMAND_TERMINATOR, RBRGen4_resume, tests);
}

typedef struct PauseResumeRefusedTest {
    const char *command;
    RBRGen4Error (*call)(RBRGen4 *, RBRGen4DeploymentStatus *);
    const char *response;
    RBRGen4HardwareError expected;
} PauseResumeRefusedTest;

/* A refusal is reported as the hardware error its code names. */
TEST_LOGGER4(pauseResumeRefused)
{
    PauseResumeRefusedTest tests[] = {
        {
            .command = "pause" COMMAND_TERMINATOR,
            .call = RBRGen4_pause,
            .response = "ERR-406 cannot pause while disabled" RESPONSE_TERMINATOR,
            .expected = RBRGEN4_HARDWARE_ERROR_CANNOT_PAUSE_WHILE_DISABLED,
        },
        {
            .command = "pause" COMMAND_TERMINATOR,
            .call = RBRGen4_pause,
            .response = "ERR-446 cannot pause a gated deployment" RESPONSE_TERMINATOR,
            .expected = RBRGEN4_HARDWARE_ERROR_CANNOT_PAUSE_A_GATED_DEPLOYMENT,
        },
        {
            .command = "resume" COMMAND_TERMINATOR,
            .call = RBRGen4_resume,
            .response = "ERR-407 cannot resume while disabled" RESPONSE_TERMINATOR,
            .expected = RBRGEN4_HARDWARE_ERROR_CANNOT_RESUME_WHILE_DISABLED,
        },
        {
            .command = "resume" COMMAND_TERMINATOR,
            .call = RBRGen4_resume,
            .response = "ERR-447 cannot resume a gated deployment" RESPONSE_TERMINATOR,
            .expected = RBRGEN4_HARDWARE_ERROR_CANNOT_RESUME_A_GATED_DEPLOYMENT,
        },
        {0},
    };

    RBRGen4Error err;
    RBRGen4DeploymentStatus actual;

    for (int i = 0; tests[i].command != NULL; i++) {
        actual = RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS;
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = tests[i].call(conn, &actual);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
        TEST_ASSERT_ENUM_EQ(
            tests[i].expected, RBRGen4_getLastHardwareError(conn), RBRGen4HardwareError);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS, actual, RBRGen4DeploymentStatus);
    }

    return true;
}
