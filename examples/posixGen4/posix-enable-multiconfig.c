/*
 * Copyright (c) 2026 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-enable-multiconfig.c
 *
 * \brief Example of using the library to configure an instrument with several
 * schedules shared between two configurations: a fast "ascent" configuration
 * and a slow "park" configuration, as a profiling float might use.
 *
 * Both configurations are defined; the instrument is enabled with the ascent
 * configuration. Re-enabling with the park configuration only requires a
 * different label in RBRGen4_enable().
 *
 * \warning Clears all groups, schedules, sub-schedules, configs, and datasets,
 * then tries to enable the instrument.
 */

/* Required for errno. */
#include <errno.h>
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

/* Tune these labels to your instrument. This example is intended to work with
 * any instrument that has pressure and temperature channels. */
#define PRESSURE    "pressure_00"
#define TEMPERATURE "temperature_00"

#define GROUP_PT_LABEL "gr_pt"
#define GROUP_PT_CHANNELS       \
    (RBRGen4ChannelReference[]) \
    {                           \
        PRESSURE, TEMPERATURE   \
    }
#define GROUP_PT_CHANNEL_COUNT 2

#define GROUP_P_LABEL "gr_p"
#define GROUP_P_CHANNELS        \
    (RBRGen4ChannelReference[]) \
    {                           \
        PRESSURE                \
    }
#define GROUP_P_CHANNEL_COUNT 1

/* Each schedule samples one group continuously, through a sub-schedule of its
 * own. The ascent schedules sample quickly, the park schedules slowly. Periods
 * are in milliseconds. */
#define SCHEDULE_ASC_PT_LABEL     "sch_asc_pt"
#define SUBSCHEDULE_ASC_PT_LABEL  "ss_asc_pt"
#define SCHEDULE_ASC_PT_PERIOD    1000
#define SCHEDULE_ASC_P_LABEL      "sch_asc_p"
#define SUBSCHEDULE_ASC_P_LABEL   "ss_asc_p"
#define SCHEDULE_ASC_P_PERIOD     5000
#define SCHEDULE_PARK_PT_LABEL    "sch_park_pt"
#define SUBSCHEDULE_PARK_PT_LABEL "ss_park_pt"
#define SCHEDULE_PARK_PT_PERIOD   (6 * 60 * 60 * 1000)
#define SCHEDULE_PARK_P_LABEL     "sch_park_p"
#define SUBSCHEDULE_PARK_P_LABEL  "ss_park_p"
#define SCHEDULE_PARK_P_PERIOD    (12 * 60 * 60 * 1000)

#define CONFIG_ASCENT_LABEL "cf_ascent"
#define CONFIG_ASCENT_SCHEDULES                     \
    (RBRGen4Label[])                                \
    {                                               \
        SCHEDULE_ASC_PT_LABEL, SCHEDULE_ASC_P_LABEL \
    }
#define CONFIG_ASCENT_SCHEDULE_COUNT 2

#define CONFIG_PARK_LABEL "cf_park"
#define CONFIG_PARK_SCHEDULES                         \
    (RBRGen4Label[])                                  \
    {                                                 \
        SCHEDULE_PARK_PT_LABEL, SCHEDULE_PARK_P_LABEL \
    }
#define CONFIG_PARK_SCHEDULE_COUNT 2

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

/* Create a group and give it its channels. */
RBRGen4Error createGroup(RBRGen4 *conn, const char *label, RBRGen4ChannelReference channels[],
                         int32_t channelCount)
{
    RBRGen4Error err = RBRGen4_createGroup(conn, label);
    if (err) {
        logCmdError(conn, err, "Failed to create group");
        return err;
    }

    RBRGen4Group group;
    snprintf(group.label, sizeof(group.label), "%s", label);
    /* Reading the group first is unnecessary today, as its channel list is its only
     * parameter, but is done for forward compatibility: read, modify, then write. */
    err = RBRGen4_getGroup(conn, &group, NULL);
    if (err) {
        logCmdError(conn, err, "Failed to get new group");
        return err;
    }
    const RBRGen4ChannelReferenceList channelList = {
        .size = channelCount,
        .len = channelCount,
        .references = channels,
    };
    err = RBRGen4_setGroup(conn, &group, &channelList);
    if (err) {
        logCmdError(conn, err, "Failed to set new group");
    }
    return err;
}

/* Create a sub-schedule sampling at the given period from the start of the
 * deployment to its end, releasing every acquisition as a sample. */
RBRGen4Error createContinuousSubschedule(RBRGen4 *conn, const char *label, RBRGen4Period period)
{
    RBRGen4Error err = RBRGen4_createSubschedule(conn, label);
    if (err) {
        logCmdError(conn, err, "Failed to create new sub-schedule");
        return err;
    }

    /* Get default instrument sub-schedule parameters */
    RBRGen4Subschedule subschedule;
    snprintf(subschedule.label, sizeof(subschedule.label), "%s", label);
    err = RBRGen4_getSubschedule(conn, &subschedule, NULL, NULL);
    if (err) {
        logCmdError(conn, err, "Failed to get new sub-schedule");
        return err;
    }

    /* Set desired instrument sub-schedule parameters */
    subschedule.entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE;
    subschedule.exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE;
    subschedule.period = period;
    subschedule.window = RBRGEN4_SUBSCHEDULE_WINDOW_OFF;
    subschedule.downsampling = false;
    err = RBRGen4_setSubschedule(conn, &subschedule, NULL, NULL);
    if (err) {
        logCmdError(conn, err, "Failed to set new sub-schedule");
    }
    return err;
}

/* Create a continuous schedule sampling one group at the given period, through
 * a sub-schedule of its own. The remaining parameters are left at the
 * instrument's defaults. */
RBRGen4Error createContinuousSchedule(RBRGen4 *conn, const char *label,
                                      const char *subscheduleLabel, const char *groupLabel,
                                      RBRGen4Period period)
{
    RBRGen4Error err = createContinuousSubschedule(conn, subscheduleLabel, period);
    if (err) {
        return err;
    }

    err = RBRGen4_createSchedule(conn, label);
    if (err) {
        logCmdError(conn, err, "Failed to create new schedule");
        return err;
    }

    /* Get default instrument schedule parameters */
    RBRGen4Schedule schedule;
    snprintf(schedule.label, sizeof(schedule.label), "%s", label);
    err = RBRGen4_getSchedule(conn, &schedule, NULL, NULL, NULL);
    if (err) {
        logCmdError(conn, err, "Failed to get new schedule");
        return err;
    }

    /* Set desired instrument schedule parameters: run the sub-schedule once,
     * which never ends */
    schedule.repeat = RBRGEN4_SCHEDULE_REPEAT_OFF;
    /* Store the schedule's data where the instrument offers to */
    if (schedule.storage != RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE) {
        schedule.storage = RBRGEN4_SCHEDULE_STORAGE_ON;
    }
    RBRGen4Label groups[1];
    snprintf(groups[0], sizeof(groups[0]), "%s", groupLabel);
    const RBRGen4LabelList groupList = {
        .size = 1,
        .len = 1,
        .labels = groups,
    };
    RBRGen4Label subschedules[1];
    snprintf(subschedules[0], sizeof(subschedules[0]), "%s", subscheduleLabel);
    const RBRGen4LabelList subscheduleList = {
        .size = 1,
        .len = 1,
        .labels = subschedules,
    };
    err = RBRGen4_setSchedule(conn, &schedule, &groupList, &subscheduleList, NULL);
    if (err) {
        logCmdError(conn, err, "Failed to set new schedule");
    }
    return err;
}

/* Create a config and give it its schedules. */
RBRGen4Error createConfig(RBRGen4 *conn, const char *label, RBRGen4Label schedules[],
                          int32_t scheduleCount)
{
    RBRGen4Error err = RBRGen4_createConfig(conn, label);
    if (err) {
        logCmdError(conn, err, "Failed to create new config");
        return err;
    }

    RBRGen4Config config;
    snprintf(config.label, sizeof(config.label), "%s", label);
    /* Reading the config first is unnecessary today, as its schedule list is its only
     * parameter, but is done for forward compatibility: read, modify, then write. */
    err = RBRGen4_getConfig(conn, &config, NULL);
    if (err) {
        logCmdError(conn, err, "Failed to get new config");
        return err;
    }
    const RBRGen4LabelList scheduleList = {
        .size = scheduleCount,
        .len = scheduleCount,
        .labels = schedules,
    };
    err = RBRGen4_setConfig(conn, &config, &scheduleList);
    if (err) {
        logCmdError(conn, err, "Failed to set new config");
    }
    return err;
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

    /* Ensure instrument is disabled before trying to run Unsafe commands
     * (commands that cannot be run while the instrument is enabled) */
    RBRGen4InstrumentState loggingState;
    err = disableIgnoreWarning(&conn, &loggingState);
    if (err) {
        logCmdError(&conn, err, "Failed to disable instrument");
        goto instrumentCleanup;
    }

    /* Clear any existing configuration state. An instrument which does not
     * store data refuses every dataset command, which also tells us not to
     * name a dataset when enabling. */
    bool storesData = true;
    err = RBRGen4_deleteDatasetAll(&conn);
    if (err == RBRGEN4_HARDWARE_ERROR &&
        RBRGen4_getLastHardwareError(&conn) == RBRGEN4_HARDWARE_ERROR_FEATURE_NOT_AVAILABLE) {
        storesData = false;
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

    /* Create the groups */
    err = createGroup(&conn, GROUP_PT_LABEL, GROUP_PT_CHANNELS, GROUP_PT_CHANNEL_COUNT);
    if (err) {
        goto instrumentCleanup;
    }
    err = createGroup(&conn, GROUP_P_LABEL, GROUP_P_CHANNELS, GROUP_P_CHANNEL_COUNT);
    if (err) {
        goto instrumentCleanup;
    }

    /* Create the schedules: two fast for the ascent, two slow for parking */
    err = createContinuousSchedule(&conn,
                                   SCHEDULE_ASC_PT_LABEL,
                                   SUBSCHEDULE_ASC_PT_LABEL,
                                   GROUP_PT_LABEL,
                                   SCHEDULE_ASC_PT_PERIOD);
    if (err) {
        goto instrumentCleanup;
    }
    err = createContinuousSchedule(
        &conn, SCHEDULE_ASC_P_LABEL, SUBSCHEDULE_ASC_P_LABEL, GROUP_P_LABEL, SCHEDULE_ASC_P_PERIOD);
    if (err) {
        goto instrumentCleanup;
    }
    err = createContinuousSchedule(&conn,
                                   SCHEDULE_PARK_PT_LABEL,
                                   SUBSCHEDULE_PARK_PT_LABEL,
                                   GROUP_PT_LABEL,
                                   SCHEDULE_PARK_PT_PERIOD);
    if (err) {
        goto instrumentCleanup;
    }
    err = createContinuousSchedule(&conn,
                                   SCHEDULE_PARK_P_LABEL,
                                   SUBSCHEDULE_PARK_P_LABEL,
                                   GROUP_P_LABEL,
                                   SCHEDULE_PARK_P_PERIOD);
    if (err) {
        goto instrumentCleanup;
    }

    /* Create the configs */
    err = createConfig(
        &conn, CONFIG_ASCENT_LABEL, CONFIG_ASCENT_SCHEDULES, CONFIG_ASCENT_SCHEDULE_COUNT);
    if (err) {
        goto instrumentCleanup;
    }
    err = createConfig(&conn, CONFIG_PARK_LABEL, CONFIG_PARK_SCHEDULES, CONFIG_PARK_SCHEDULE_COUNT);
    if (err) {
        goto instrumentCleanup;
    }

    /* Start sampling as soon as the instrument is enabled */
    RBRGen4Deployment deployment;
    err = RBRGen4_getDeployment(&conn, &deployment);
    if (err) {
        logCmdError(&conn, err, "Failed to get deployment");
        goto instrumentCleanup;
    }
    deployment.gate = RBRGEN4_DEPLOYMENT_GATE_OFF;
    err = RBRGen4_setDeployment(&conn, &deployment);
    if (err) {
        logCmdError(&conn, err, "Failed to set deployment");
        goto instrumentCleanup;
    }

    /* Verify both configurations for enablement */
    const RBRGen4Config configAscent = {
        .label = CONFIG_ASCENT_LABEL,
    };
    const RBRGen4Config configPark = {
        .label = CONFIG_PARK_LABEL,
    };
    /* An instrument which does not store data takes no dataset label. */
    const char *datasetLabel = storesData ? NEW_DATASET_LABEL : NULL;
    err = RBRGen4_verify(&conn, &configAscent, datasetLabel, &loggingState);
    if (err) {
        logCmdError(&conn, err, "Failed to verify ascent configuration");
        goto instrumentCleanup;
    }
    err = RBRGen4_verify(&conn, &configPark, datasetLabel, &loggingState);
    if (err) {
        logCmdError(&conn, err, "Failed to verify park configuration");
        goto instrumentCleanup;
    }
    printf("%s: Both instrument configurations verified\n", programName);

    /* Enable the instrument with the ascent configuration */
    err = RBRGen4_enable(&conn, &configAscent, datasetLabel, &loggingState);
    if (err) {
        logCmdError(&conn, err, "Failed to enable instrument");
        goto instrumentCleanup;
    }
    printf("%s: Instrument enablement state is: %s\n",
           programName,
           RBRGen4InstrumentState_name(loggingState));

instrumentCleanup:
    RBRGen4_close(&conn);

fileCleanup:
    close(instrumentFd);

    return (err == RBRGEN4_SUCCESS) ? EXIT_SUCCESS : EXIT_FAILURE;
}
