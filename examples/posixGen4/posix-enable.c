/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-enable.c
 *
 * \brief Example of using the library to configure an instrument with a single
 * schedule and a single configuration measuring temperature and pressure.
 *
 * \warning Clears all groups, schedules, sub-schedules, configs, and datasets,
 * then tries to enable the instrument.
 */

/* Required for errno. */
#include <errno.h>
/* Required for PRId32. */
#include <inttypes.h>
/* Required for fprintf, printf, snprintf. */
#include <stdio.h>
/* Required for EXIT_SUCCESS, etc. */
#include <stdlib.h>
/* Required for strerror. */
#include <string.h>
/* Required for close. */
#include <unistd.h>

#include "RBRGen4.h"
#include "RBRGen4Commands.h"
#include "posix-shared.h"

/* == Customer defined parameters == */

/* Tune this value to your instrument. This example is intended to work with
 * any instrument that has pressure and temperature channels, so a large
 * channel count is used to be as compatible as possible off-the-shelf. */
#define CHANNEL_COUNT 32

#define PRESSURE    "pressure_00"
#define TEMPERATURE "temperature_00"

#define GROUP_PT_LABEL "gr_pt"
#define GROUP_PT_CHANNELS       \
    (RBRGen4ChannelReference[]) \
    {                           \
        PRESSURE, TEMPERATURE   \
    }
#define GROUP_PT_CHANNEL_COUNT 2

/* The schedule samples continuously through one sub-schedule, every
 * SCHEDULE_PT_PERIOD milliseconds. */
#define SUBSCHEDULE_PT_LABEL "ss_asc_pt"
#define SCHEDULE_PT_LABEL    "sch_asc_pt"
#define SCHEDULE_PT_PERIOD   1000

#define SCHEDULE_PT_GROUPS \
    (RBRGen4Label[])       \
    {                      \
        GROUP_PT_LABEL     \
    }
#define SCHEDULE_PT_GROUP_COUNT 1

#define SCHEDULE_PT_SUBSCHEDULES \
    (RBRGen4Label[])             \
    {                            \
        SUBSCHEDULE_PT_LABEL     \
    }
#define SCHEDULE_PT_SUBSCHEDULE_COUNT 1

#define CONFIG_ASCENT_LABEL "cf_ascent"
#define CONFIG_ASCENT_SCHEDULES \
    (RBRGen4Label[])            \
    {                           \
        SCHEDULE_PT_LABEL       \
    }
#define CONFIG_ASCENT_SCHEDULE_COUNT 1

#define START_DELAY_MS ((RBRGen4DateTime) 5000)

#define NEW_DATASET_LABEL "ds_ascent"

const char *programName = "";

/* Report a failed library call. A hardware error also carries the
 * instrument's own message, which says what it objected to. */
void logCmdError(const RBRGen4 *conn, RBRGen4Error err, const char *msg)
{
    fprintf(stderr, "%s: %s (%s)\n", programName, msg, RBRGen4Error_name(err));
    if (err == RBRGEN4_HARDWARE_ERROR) {
        fprintf(stderr,
                "%s: Instrument reported: %s\n",
                programName,
                RBRGen4_getLastHardwareErrorMessage(conn));
    }
}

/* Disable the instrument and ignore the "instrument state is already disabled"
 * warning if received. */
RBRGen4Error disableIgnoreWarning(RBRGen4 *conn, RBRGen4InstrumentState *state)
{
    RBRGen4Error err = RBRGen4_disable(conn, state);
    if (err) {
        const bool isAlreadyDisabledWarning =
            (err == RBRGEN4_HARDWARE_ERROR) &&
            (RBRGen4_getLastHardwareError(conn) ==
             RBRGEN4_HARDWARE_ERROR_INSTRUMENT_STATE_IS_ALREADY_DISABLED);
        if (!isAlreadyDisabledWarning) {
            return err;
        }
    }
    return RBRGEN4_SUCCESS;
}

int main(int argc, char *argv[])
{
    programName = argv[0];

    if (argc < 2) {
        fprintf(stderr, "Usage: %s device\n", programName);
        return EXIT_FAILURE;
    }

    int instrumentFd;
    char *devicePath = argv[1];

    if ((instrumentFd = openSerialFd(devicePath)) < 0) {
        fprintf(stderr, "%s: Failed to open serial device: %s!\n", programName, strerror(errno));
        return EXIT_FAILURE;
    }

    fprintf(stderr,
            "%s: Using %s v%s (built %s).\n",
            programName,
            RBRGEN4_LIB_NAME,
            RBRGEN4_LIB_VERSION,
            RBRGEN4_LIB_BUILD_DATE);

    RBRGen4Error err = RBRGEN4_SUCCESS;
    RBRGen4 conn;
    uint8_t commandBuffer[RBRGEN4_COMMAND_BUFFER_DEFAULT];
    uint8_t responseBuffer[RBRGEN4_RESPONSE_BUFFER_DEFAULT];
    const RBRGen4Environment environment = {
        .time = instrumentTime,
        .sleep = instrumentSleep,
        .read = instrumentRead,
        .write = instrumentWrite,
        .command = commandBuffer,
        .commandCapacity = sizeof(commandBuffer),
        .response = responseBuffer,
        .responseCapacity = sizeof(responseBuffer),
    };

    err =
        RBRGen4_open(&conn, &environment, INSTRUMENT_COMMAND_TIMEOUT_MSEC, (void *) &instrumentFd);
    if (err) {
        logCmdError(&conn, err, "Failed to establish instrument connection");
        goto fileCleanup;
    }

    /* Stop before anything below disables an instrument with an older API or
     * deletes its datasets: libRBR 3.0 needs API 3.x. */
    err = requireApiVersion3(&conn, programName);
    if (err) {
        goto instrumentCleanup;
    }

    RBRGen4Link link;
    err = RBRGen4_getLink(&conn, &link);
    if (err) {
        logCmdError(&conn, err, "Failed to get link");
        goto instrumentCleanup;
    }
    printf("Connected to the instrument via %s.\n", RBRGen4LinkType_name(link.type));

    switch (link.type) {
    case RBRGEN4_LINK_TYPE_USB:
        break;
    case RBRGEN4_LINK_TYPE_SERIAL: {
        RBRGen4LinkSerial serial;
        err = RBRGen4_getLinkSerial(&conn, &serial);
        if (err) {
            logCmdError(&conn, err, "Failed to get link serial");
            goto instrumentCleanup;
        }
        printf("Connected in %s mode at %s baud.\n",
               RBRGen4LinkSerialMode_name(serial.mode),
               RBRGen4LinkSerialBaudRate_name(serial.baudRate));
        break;
    }
    default:
        fprintf(stderr, "Warning: connection method to the instrument is unclear\n");
    }

    /* Ensure instrument is disabled before trying to run Unsafe commands
     * (commands that cannot be run while the instrument is enabled) */
    RBRGen4InstrumentState loggingState;
    err = disableIgnoreWarning(&conn, &loggingState);
    if (err) {
        logCmdError(&conn, err, "Failed to disable instrument");
        goto instrumentCleanup;
    }

    /* Clear any existing configuration state. An instrument which does not
     * store data has no datasets to delete. */
    err = RBRGen4_deleteDatasetAll(&conn);
    if (err == RBRGEN4_HARDWARE_ERROR &&
        RBRGen4_getLastHardwareError(&conn) == RBRGEN4_HARDWARE_ERROR_FEATURE_NOT_AVAILABLE) {
        err = RBRGEN4_SUCCESS;
    } else if (err) {
        logCmdError(&conn, err, "Failed to delete all datasets");
        goto instrumentCleanup;
    }
    err = RBRGen4_deleteConfigAll(&conn);
    if (err) {
        logCmdError(&conn, err, "Failed to delete all configs");
        goto instrumentCleanup;
    }
    err = RBRGen4_deleteScheduleAll(&conn);
    if (err) {
        logCmdError(&conn, err, "Failed to delete all schedules");
        goto instrumentCleanup;
    }
    err = RBRGen4_deleteSubscheduleAll(&conn);
    if (err) {
        logCmdError(&conn, err, "Failed to delete all sub-schedules");
        goto instrumentCleanup;
    }
    err = RBRGen4_deleteGroupAll(&conn);
    if (err) {
        logCmdError(&conn, err, "Failed to delete all groups");
        goto instrumentCleanup;
    }

    /* Read the channel pool */
    RBRGen4Channel channelPoolBuf[CHANNEL_COUNT];
    RBRGen4ChannelPool channelPool = {
        .size = CHANNEL_COUNT,
        .pool = channelPoolBuf,
    };
    err = RBRGen4_getChannelPool(&conn, &channelPool);
    if (err == RBRGEN4_TRUNCATED) {
        int32_t count;
        err = RBRGen4_getChannelCount(&conn, &count);
        if (err != RBRGEN4_SUCCESS) {
            logCmdError(&conn, err, "Failed to get channel count");
            goto instrumentCleanup;
        }

        printf("%s: Warning: not enough space in channel pool to store all"
               " channels; only the first %" PRId32 " are stored out of the"
               " instrument's %" PRId32 " channels\n",
               programName,
               channelPool.len,
               count);
    } else if (err) {
        logCmdError(&conn, err, "Failed to get channel pool");
        goto instrumentCleanup;
    }

    /* Print the label and type of each channel */
    for (int32_t i = 0; i < channelPool.len; i++) {
        RBRGen4Channel *channel = &channelPool.pool[i];
        err = RBRGen4_getChannel(&conn, channel);
        if (err) {
            logCmdError(&conn, err, "Failed to get channel");
            goto instrumentCleanup;
        }
        printf("Channel %s has type %s\n", channel->label, channel->type);
    }

    /* Create a group with our desired pressure and temperature channels */
    RBRGen4Group groupPt = {
        .label = GROUP_PT_LABEL,
    };
    err = RBRGen4_createGroup(&conn, groupPt.label);
    if (err) {
        logCmdError(&conn, err, "Failed to create group");
        goto instrumentCleanup;
    }
    /* Reading the group first is unnecessary today, as its channel list is its only
     * parameter, but is done for forward compatibility: read, modify, then write. */
    err = RBRGen4_getGroup(&conn, &groupPt, NULL);
    if (err) {
        logCmdError(&conn, err, "Failed to get new group");
        goto instrumentCleanup;
    }
    const RBRGen4ChannelReferenceList groupPtChannelList = {
        .size = GROUP_PT_CHANNEL_COUNT,
        .len = GROUP_PT_CHANNEL_COUNT,
        .references = GROUP_PT_CHANNELS,
    };
    err = RBRGen4_setGroup(&conn, &groupPt, &groupPtChannelList);
    if (err) {
        logCmdError(&conn, err, "Failed to set new group");
        goto instrumentCleanup;
    }

    /* Create a sub-schedule which samples continuously */
    RBRGen4Subschedule subschedule = {
        .label = SUBSCHEDULE_PT_LABEL,
    };
    err = RBRGen4_createSubschedule(&conn, subschedule.label);
    if (err) {
        logCmdError(&conn, err, "Failed to create new sub-schedule");
        goto instrumentCleanup;
    }
    /* Get default instrument sub-schedule parameters */
    err = RBRGen4_getSubschedule(&conn, &subschedule, NULL, NULL);
    if (err) {
        logCmdError(&conn, err, "Failed to get new sub-schedule");
        goto instrumentCleanup;
    }
    /* Sample every SCHEDULE_PT_PERIOD ms from the start of the deployment to
     * its end, releasing every acquisition as a sample */
    subschedule.entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE;
    subschedule.exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE;
    subschedule.period = SCHEDULE_PT_PERIOD;
    subschedule.window = RBRGEN4_SUBSCHEDULE_WINDOW_OFF;
    subschedule.downsampling = false;
    err = RBRGen4_setSubschedule(&conn, &subschedule, NULL, NULL);
    if (err) {
        logCmdError(&conn, err, "Failed to set new sub-schedule");
        goto instrumentCleanup;
    }

    /* Create a schedule with our new group and sub-schedule */
    RBRGen4Schedule schedule = {
        .label = SCHEDULE_PT_LABEL,
    };
    err = RBRGen4_createSchedule(&conn, schedule.label);
    if (err) {
        logCmdError(&conn, err, "Failed to create new schedule");
        goto instrumentCleanup;
    }
    /* Get default instrument schedule parameters */
    err = RBRGen4_getSchedule(&conn, &schedule, NULL, NULL, NULL);
    if (err) {
        logCmdError(&conn, err, "Failed to get new schedule");
        goto instrumentCleanup;
    }
    /* Set desired instrument schedule parameters: run the sub-schedule once,
     * which never ends */
    schedule.repeat = RBRGEN4_SCHEDULE_REPEAT_OFF;
    /* Store the schedule's data where the instrument offers to */
    if (schedule.storage != RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE) {
        schedule.storage = RBRGEN4_SCHEDULE_STORAGE_ON;
    }
    const RBRGen4LabelList scheduleGroupList = {
        .size = SCHEDULE_PT_GROUP_COUNT,
        .len = SCHEDULE_PT_GROUP_COUNT,
        .labels = SCHEDULE_PT_GROUPS,
    };
    const RBRGen4LabelList scheduleSubscheduleList = {
        .size = SCHEDULE_PT_SUBSCHEDULE_COUNT,
        .len = SCHEDULE_PT_SUBSCHEDULE_COUNT,
        .labels = SCHEDULE_PT_SUBSCHEDULES,
    };
    err = RBRGen4_setSchedule(&conn, &schedule, &scheduleGroupList, &scheduleSubscheduleList, NULL);
    if (err) {
        logCmdError(&conn, err, "Failed to set new schedule");
        goto instrumentCleanup;
    }

    /* Create a config with our new schedule */
    RBRGen4Config config = {
        .label = CONFIG_ASCENT_LABEL,
    };
    err = RBRGen4_createConfig(&conn, config.label);
    if (err) {
        logCmdError(&conn, err, "Failed to create new config");
        goto instrumentCleanup;
    }
    /* Reading the config first is unnecessary today, as its schedule list is its only
     * parameter, but is done for forward compatibility: read, modify, then write. */
    err = RBRGen4_getConfig(&conn, &config, NULL);
    if (err) {
        logCmdError(&conn, err, "Failed to get new config");
        goto instrumentCleanup;
    }
    const RBRGen4LabelList configScheduleList = {
        .size = CONFIG_ASCENT_SCHEDULE_COUNT,
        .len = CONFIG_ASCENT_SCHEDULE_COUNT,
        .labels = CONFIG_ASCENT_SCHEDULES,
    };
    err = RBRGen4_setConfig(&conn, &config, &configScheduleList);
    if (err) {
        logCmdError(&conn, err, "Failed to set new config");
        goto instrumentCleanup;
    }

    /* Read instrument's clock */
    RBRGen4Clock clock;
    err = RBRGen4_getClock(&conn, &clock);
    if (err) {
        logCmdError(&conn, err, "Failed to get clock");
        goto instrumentCleanup;
    }

    /* Set a deployment start time */
    RBRGen4Deployment deployment;
    err = RBRGen4_getDeployment(&conn, &deployment);
    if (err) {
        logCmdError(&conn, err, "Failed to get deployment");
        goto instrumentCleanup;
    }
    deployment.gate = RBRGEN4_DEPLOYMENT_GATE_TIME;
    deployment.startTime = clock.dateTime + START_DELAY_MS;
    err = RBRGen4_setDeployment(&conn, &deployment);
    if (err) {
        logCmdError(&conn, err, "Failed to set deployment");
        goto instrumentCleanup;
    }

    /* Verify instrument configuration for enablement. An instrument which
     * does not store data takes no dataset label. */
    const char *datasetLabel =
        schedule.storage == RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE ? NULL : NEW_DATASET_LABEL;
    err = RBRGen4_verify(&conn, &config, datasetLabel, &loggingState);
    if (err) {
        logCmdError(&conn, err, "Failed to verify instrument configuration");
        goto instrumentCleanup;
    }
    printf("%s: Instrument configuration verified\n", programName);

    /* Enable the instrument */
    err = RBRGen4_enable(&conn, &config, datasetLabel, &loggingState);
    if (err) {
        logCmdError(&conn, err, "Failed to enable instrument");
        goto instrumentCleanup;
    }
    printf("%s: Instrument enablement state is: %s\n",
           programName,
           RBRGen4InstrumentState_name(loggingState));

    /* Check deployment status (depending on the value of deployment.startTime
     * set above, we expect to either be gated or active). */
    err = RBRGen4_getDeployment(&conn, &deployment);
    if (err) {
        logCmdError(&conn, err, "Failed to get deployment");
        goto instrumentCleanup;
    }
    printf(
        "%s: deployment status=%s\n", programName, RBRGen4DeploymentStatus_name(deployment.status));

instrumentCleanup:
    RBRGen4_close(&conn);

fileCleanup:
    close(instrumentFd);

    return (err == RBRGEN4_SUCCESS) ? EXIT_SUCCESS : EXIT_FAILURE;
}
