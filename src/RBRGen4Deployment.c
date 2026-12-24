/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file RBRGen4Deployment.c
 *
 * \brief Library implementation.
 */

/* Required for PRId32. */
#include <inttypes.h>
/* Required for fabs, isnan, NAN, signbit. */
#include <math.h>
/* Required for memset, strcmp, strlen. */
#include <string.h>
/* Required for snprintf. */
#include <stdio.h>

#include "RBRGen4.h"
#include "RBRGen4Internal.h"
#include "RBRGen4Deployment.h"
#include "RBRGen4Configuration.h"
#include "RBRGen4Instrument.h"

RBRGen4Error RBRGen4_getClock(RBRGen4 *conn, RBRGen4Clock *clock)
{
    clock->dateTime = 0;
    clock->offsetFromUtc = NAN;

    RBR_TRY(RBRGen4_converse(conn, "clock"));

    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "datetime") == 0) {
            RBR_TRY(RBRGen4DateTime_parseScheduleTime(parameter.value, &clock->dateTime, NULL));
        } else if (strcmp(parameter.key, "offsetfromutc") == 0) {
            clock->offsetFromUtc = RBRGen4_parseReal(parameter.value);
        }
    }

    return RBRGEN4_SUCCESS;
}

/**
 * \brief Append ` offsetfromutc=<hours>` to the command, with two digits after
 * the period, rounded half to even.
 *
 * \param [in] conn the instrument connection
 * \param [in] hours the offset; not NaN
 * \return as RBRGen4_appendCommand()
 */
static RBRGen4Error RBRGen4_appendOffsetFromUtc(RBRGen4 *conn, float hours)
{
    /* A double holds a hundred times a float exactly. */
    double hundredths = fabs((double) hours) * 100;
    /* The offset is not range-checked: one which the integer cannot hold goes
     * to the instrument as any real, to be refused there. */
    if (hundredths >= (double) INT32_MAX) {
        return RBRGen4_appendReal(conn, "offsetfromutc", hours);
    }

    int32_t rounded = (int32_t) hundredths;
    double rest = hundredths - rounded;
    if (rest > 0.5 || (rest == 0.5 && rounded % 2 != 0)) {
        ++rounded;
    }

    return RBRGen4_appendCommand(conn,
                                 " offsetfromutc=%s%" PRId32 ".%02" PRId32,
                                 signbit(hours) ? "-" : "",
                                 rounded / 100,
                                 rounded % 100);
}

RBRGen4Error RBRGen4_setClock(RBRGen4 *conn, const RBRGen4Clock *clock)
{
    if (clock->dateTime < RBRGEN4_DATETIME_MIN || clock->dateTime > RBRGEN4_DATETIME_MAX) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    if (isnan(clock->offsetFromUtc)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn, "clock datetime="));
    RBR_TRY(RBRGen4_appendDateTime(conn, clock->dateTime));
    RBR_TRY(RBRGen4_appendOffsetFromUtc(conn, clock->offsetFromUtc));
    return RBRGen4_converseBuffer(conn);
}

const char *RBRGen4DeploymentStatus_name(RBRGen4DeploymentStatus status)
{
    switch (status) {
    case RBRGEN4_DEPLOYMENT_STATUS_ACTIVE:
        return "active";
    case RBRGEN4_DEPLOYMENT_STATUS_GATED:
        return "gated";
    case RBRGEN4_DEPLOYMENT_STATUS_PAUSED:
        return "paused";
    case RBRGEN4_DEPLOYMENT_STATUS_INACTIVE:
        return "inactive";
    case RBRGEN4_DEPLOYMENT_STATUS_COMPLETED:
        return "completed";
    case RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS:
    default:
        return "unknown";
    }
}

/**
 * \brief Find the deployment status a response value names.
 *
 * \param [in] value the response value
 * \return the status, or #RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS
 */
static RBRGen4DeploymentStatus RBRGen4DeploymentStatus_parse(const char *value)
{
    for (int i = 0; i < RBRGEN4_DEPLOYMENT_STATUS_COUNT; i++) {
        if (strcmp(RBRGen4DeploymentStatus_name(i), value) == 0) {
            return i;
        }
    }

    return RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS;
}

const char *RBRGen4DeploymentGate_name(RBRGen4DeploymentGate gate)
{
    switch (gate) {
    case RBRGEN4_DEPLOYMENT_GATE_OFF:
        return "off";
    case RBRGEN4_DEPLOYMENT_GATE_TIME:
        return "time";
    case RBRGEN4_DEPLOYMENT_GATE_TWISTACTIVATION:
        return "twistactivation";
    case RBRGEN4_DEPLOYMENT_GATE_WETSWITCH:
        return "wetswitch";
    case RBRGEN4_UNKNOWN_DEPLOYMENT_GATE:
    default:
        return "unknown";
    }
}

/**
 * \brief Find the gating condition a response value names.
 *
 * \param [in] value the response value
 * \return the condition, or #RBRGEN4_UNKNOWN_DEPLOYMENT_GATE
 */
static RBRGen4DeploymentGate RBRGen4DeploymentGate_parse(const char *value)
{
    for (int i = 0; i < RBRGEN4_DEPLOYMENT_GATE_COUNT; i++) {
        if (strcmp(RBRGen4DeploymentGate_name(i), value) == 0) {
            return i;
        }
    }

    return RBRGEN4_UNKNOWN_DEPLOYMENT_GATE;
}

RBRGen4Error RBRGen4_getDeployment(RBRGen4 *conn, RBRGen4Deployment *deployment)
{
    memset(deployment, 0, sizeof(RBRGen4Deployment));

    deployment->status = RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS;
    deployment->gate = RBRGEN4_UNKNOWN_DEPLOYMENT_GATE;

    RBR_TRY(RBRGen4_converse(conn, "deployment"));

    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "starttime") == 0) {
            RBR_TRY(
                RBRGen4DateTime_parseScheduleTime(parameter.value, &deployment->startTime, NULL));
        } else if (strcmp(parameter.key, "status") == 0) {
            deployment->status = RBRGen4DeploymentStatus_parse(parameter.value);
        } else if (strcmp(parameter.key, "gate") == 0) {
            deployment->gate = RBRGen4DeploymentGate_parse(parameter.value);
        }
    }

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_setDeployment(RBRGen4 *conn, const RBRGen4Deployment *deployment)
{
    if (deployment->gate >= RBRGEN4_DEPLOYMENT_GATE_COUNT) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    /* `starttime` is only available under time gating. */
    if (deployment->gate != RBRGEN4_DEPLOYMENT_GATE_TIME) {
        return RBRGen4_converse(
            conn, "deployment gate=%s", RBRGen4DeploymentGate_name(deployment->gate));
    }

    if (deployment->startTime < RBRGEN4_DATETIME_MIN ||
        deployment->startTime > RBRGEN4_DATETIME_MAX) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(
        conn, "deployment gate=%s starttime=", RBRGen4DeploymentGate_name(deployment->gate)));
    RBR_TRY(RBRGen4_appendDateTime(conn, deployment->startTime));
    return RBRGen4_converseBuffer(conn);
}

/**
 * \brief Read the deployment status a `pause` or `resume` response reports.
 *
 * \param [in] conn the instrument connection
 * \param [out] status the reported status
 */
static void RBRGen4_parseDeploymentStatus(RBRGen4 *conn, RBRGen4DeploymentStatus *status)
{
    *status = RBRGEN4_UNKNOWN_DEPLOYMENT_STATUS;

    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "status") == 0) {
            *status = RBRGen4DeploymentStatus_parse(parameter.value);
            break;
        }
    }
}

RBRGen4Error RBRGen4_pause(RBRGen4 *conn, RBRGen4DeploymentStatus *status)
{
    RBR_TRY(RBRGen4_converse(conn, "pause"));

    RBRGen4_parseDeploymentStatus(conn, status);

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_resume(RBRGen4 *conn, RBRGen4DeploymentStatus *status)
{
    RBR_TRY(RBRGen4_converse(conn, "resume"));

    RBRGen4_parseDeploymentStatus(conn, status);

    return RBRGEN4_SUCCESS;
}

/**
 * \brief Read the instrument state a deployment response reports.
 *
 * Every other parameter of the response is an echo of what was sent.
 *
 * \param [in] conn the instrument connection
 * \param [out] state the reported state
 */
static void RBRGen4_parseInstrumentState(RBRGen4 *conn, RBRGen4InstrumentState *state)
{
    *state = RBRGEN4_UNKNOWN_INSTRUMENT_STATE;

    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "state") != 0) {
            continue;
        }

        for (int i = 0; i < RBRGEN4_INSTRUMENT_STATE_COUNT; i++) {
            if (strcmp(RBRGen4InstrumentState_name(i), parameter.value) == 0) {
                *state = i;
                break;
            }
        }

        break;
    }
}

/**
 * \brief Check the parameters `verify` and `enable` share, and build the
 * command they have in common: `<command> config=<label>[ dataset=<label>]`.
 *
 * \param [in] conn the instrument connection
 * \param [in] command the command word
 * \param [in] config the configuration to deploy
 * \param [in] datasetLabel the label for the deployment's dataset, or `NULL` to leave the parameter
 *                          out
 * \return #RBRGEN4_SUCCESS when the command is built
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when a parameter is out of range, or a label is not one
 *         (RBRGen4_isLabel())
 */
static RBRGen4Error RBRGen4_buildDeploymentCommand(RBRGen4 *conn, const char *command,
                                                   const RBRGen4Config *config,
                                                   const char *datasetLabel)
{
    if (config == NULL || !RBRGen4_isLabel(config->label) ||
        (datasetLabel != NULL &&
         (!RBRGen4_isLabel(datasetLabel) || strlen(datasetLabel) > RBRGEN4_LABEL_NAME_MAX))) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn, "%s config=%s", command, config->label));
    if (datasetLabel != NULL) {
        RBR_TRY(RBRGen4_appendCommand(conn, " dataset=%s", datasetLabel));
    }
    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_verify(RBRGen4 *conn, const RBRGen4Config *config, const char *datasetLabel,
                            RBRGen4InstrumentState *state)
{
    RBR_TRY(RBRGen4_buildDeploymentCommand(conn, "verify", config, datasetLabel));
    RBR_TRY(RBRGen4_converseBuffer(conn));

    RBRGen4_parseInstrumentState(conn, state);

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_enable(RBRGen4 *conn, const RBRGen4Config *config, const char *datasetLabel,
                            RBRGen4InstrumentState *state)
{
    RBR_TRY(RBRGen4_buildDeploymentCommand(conn, "enable", config, datasetLabel));
    RBR_TRY(RBRGen4_converseBuffer(conn));

    RBRGen4_parseInstrumentState(conn, state);

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_disable(RBRGen4 *conn, RBRGen4InstrumentState *state)
{
    RBR_TRY(RBRGen4_converse(conn, "disable"));

    RBRGen4_parseInstrumentState(conn, state);

    return RBRGEN4_SUCCESS;
}
