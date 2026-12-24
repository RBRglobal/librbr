/*
 * Copyright (c) 2026 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-configure.c
 *
 * \brief Preparing an instrument for a deployment, and building its
 * configuration.
 *
 * The functions which build a configuration follow the same steps: create the
 * object, read it for the instrument's defaults, change what matters, write it
 * back. A structure filled with zeros would not do: zero is a value, not a
 * default.
 */

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "posix-configure.h"
#include "posix-shared.h"

RBRGen4Error printObjectError(const RBRGen4 *conn, RBRGen4Error err, const char *verb,
                              const char *label)
{
    char action[64];
    snprintf(action, sizeof(action), "%s %s", verb, label);
    return printError(conn, err, action);
}

/* == Preparing the instrument == */

/* The instrument's clock counts whole seconds, and drifts a little. */
#define CLOCK_TOLERANCE_MSEC 10000

/* Deleting every dataset formats the storage, which can take many seconds. */
#define ERASE_TIMEOUT_MSEC 120000

bool readArguments(int argc, char *argv[], bool *erase)
{
    *erase = argc == 3 && strcmp(argv[2], "--erase") == 0;
    if (argc == 2 || *erase) {
        return true;
    }
    fprintf(stderr,
            "Usage: %s <device> [--erase]\n"
            "  --erase  first stop any deployment, and delete every dataset (all the recorded\n"
            "           data), configuration, schedule, sub-schedule and group\n",
            argv[0]);
    return false;
}

RBRGen4Error requireChannels(RBRGen4 *conn, RBRGen4ChannelReference channels[],
                             int32_t channelCount)
{
    for (int32_t i = 0; i < channelCount; i++) {
        RBRGen4Channel channel;
        snprintf(channel.label, sizeof(channel.label), "%s", channels[i]);
        RBRGen4Error err = RBRGen4_getChannel(conn, &channel);
        if (err) {
            printObjectError(conn, err, "find channel", channels[i]);
            fprintf(stderr, "Change the channels at the top of the example to your instrument's\n");
            return err;
        }
    }
    return RBRGEN4_SUCCESS;
}

/* Every sample carries the time of the instrument's clock. */
static RBRGen4Error requireRightClock(RBRGen4 *conn)
{
    RBRGen4Clock clock;
    RBRGen4Error err = RBRGen4_getClock(conn, &clock);
    if (err) {
        return printError(conn, err, "read the clock");
    }
    const RBRGen4DateTime error = clock.dateTime - (RBRGen4DateTime) time(NULL) * 1000;
    if (error < -CLOCK_TOLERANCE_MSEC || error > CLOCK_TOLERANCE_MSEC) {
        fprintf(stderr,
                "The instrument's clock is %" PRId64 " s away from this computer's UTC time: "
                "run posix-prepare first\n",
                error / 1000);
        return RBRGEN4_UNSUPPORTED;
    }
    return RBRGEN4_SUCCESS;
}

RBRGen4Error checkInstrument(RBRGen4 *conn, RBRGen4ChannelReference channels[],
                             int32_t channelCount)
{
    RBRGen4Error err = requireApiVersion(conn);
    if (err) {
        return err;
    }
    err = requireChannels(conn, channels, channelCount);
    if (err) {
        return err;
    }
    return requireRightClock(conn);
}

/* What an instrument holds, in the order to delete it. */
static const struct {
    const char *name;
    RBRGen4Error (*getCount)(RBRGen4 *conn, int32_t *count);
    RBRGen4Error (*deleteAll)(RBRGen4 *conn);
} CONTENTS[] = {
    {"datasets", RBRGen4_getDatasetCount, RBRGen4_deleteDatasetAll},
    {"configurations", RBRGen4_getConfigCount, RBRGen4_deleteConfigAll},
    {"schedules", RBRGen4_getScheduleCount, RBRGen4_deleteScheduleAll},
    {"sub-schedules", RBRGen4_getSubscheduleCount, RBRGen4_deleteSubscheduleAll},
    {"groups", RBRGen4_getGroupCount, RBRGen4_deleteGroupAll},
};
#define CONTENTS_COUNT (sizeof(CONTENTS) / sizeof(CONTENTS[0]))

/* An instrument which only streams refuses every dataset command. */
static bool isNotAvailable(const RBRGen4 *conn, RBRGen4Error err)
{
    return err == RBRGEN4_HARDWARE_ERROR &&
           RBRGen4_getLastHardwareError(conn) == RBRGEN4_HARDWARE_ERROR_FEATURE_NOT_AVAILABLE;
}

RBRGen4Error requireEmpty(RBRGen4 *conn)
{
    bool empty = true;
    for (size_t i = 0; i < CONTENTS_COUNT; i++) {
        int32_t count;
        RBRGen4Error err = CONTENTS[i].getCount(conn, &count);
        if (isNotAvailable(conn, err)) {
            continue;
        } else if (err) {
            return printObjectError(conn, err, "count the", CONTENTS[i].name);
        }
        if (count > 0) {
            fprintf(stderr, "The instrument holds %s: %" PRId32 "\n", CONTENTS[i].name, count);
            empty = false;
        }
    }
    if (!empty) {
        fprintf(stderr,
                "This example needs an empty instrument, and has changed nothing. Download the "
                "data you want to keep, then run it again with --erase to delete all of this.\n");
        return RBRGEN4_UNSUPPORTED;
    }
    return RBRGEN4_SUCCESS;
}

/* Delete everything in CONTENTS. */
static RBRGen4Error deleteContents(RBRGen4 *conn)
{
    for (size_t i = 0; i < CONTENTS_COUNT; i++) {
        RBRGen4Error err = CONTENTS[i].deleteAll(conn);
        if (err && !isNotAvailable(conn, err)) {
            return printObjectError(conn, err, "delete the", CONTENTS[i].name);
        }
    }
    return RBRGEN4_SUCCESS;
}

RBRGen4Error eraseInstrument(RBRGen4 *conn)
{
    /* Nothing can be deleted during a deployment. */
    RBRGen4Error err = disableInstrument(conn);
    if (err) {
        return err;
    }
    printf("Erasing the instrument\n");
    const RBRGen4DateTime timeout = RBRGen4_getCommandTimeout(conn);
    RBRGen4_setCommandTimeout(conn, ERASE_TIMEOUT_MSEC);
    err = deleteContents(conn);
    RBRGen4_setCommandTimeout(conn, timeout);
    return err;
}

/* == Building a configuration == */

RBRGen4Error createGroup(RBRGen4 *conn, const char *label, RBRGen4ChannelReference channels[],
                         int32_t channelCount)
{
    RBRGen4Error err = RBRGen4_createGroup(conn, label);
    if (err) {
        return printObjectError(conn, err, "create", label);
    }
    return setGroup(conn, label, channels, channelCount);
}

RBRGen4Error setGroup(RBRGen4 *conn, const char *label, RBRGen4ChannelReference channels[],
                      int32_t channelCount)
{
    RBRGen4Group group;
    snprintf(group.label, sizeof(group.label), "%s", label);
    RBRGen4Error err = RBRGen4_getGroup(conn, &group, NULL);
    if (err) {
        return printObjectError(conn, err, "read", label);
    }

    const RBRGen4ChannelReferenceList channelList = {
        .size = channelCount,
        .len = channelCount,
        .references = channels,
    };
    err = RBRGen4_setGroup(conn, &group, &channelList);
    if (err) {
        return printObjectError(conn, err, "set the channels of", label);
    }
    return RBRGEN4_SUCCESS;
}

RBRGen4Error createContinuousSubschedule(RBRGen4 *conn, const char *label, RBRGen4Period period)
{
    RBRGen4Error err = RBRGen4_createSubschedule(conn, label);
    if (err) {
        return printObjectError(conn, err, "create", label);
    }

    RBRGen4Subschedule subschedule;
    snprintf(subschedule.label, sizeof(subschedule.label), "%s", label);
    err = RBRGen4_getSubschedule(conn, &subschedule, NULL, NULL);
    if (err) {
        return printObjectError(conn, err, "read", label);
    }

    subschedule.period = period;
    subschedule.entryCond = RBRGEN4_SUBSCHEDULE_ENTRY_COND_IMMEDIATE;
    subschedule.exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_NONE;
    err = RBRGen4_setSubschedule(conn, &subschedule, NULL, NULL);
    if (err) {
        return printObjectError(conn, err, "set", label);
    }
    return RBRGEN4_SUCCESS;
}

RBRGen4Error createSchedule(RBRGen4 *conn, const char *label, const char *groupLabel,
                            const char *subscheduleLabel, RBRGen4ScheduleStream stream,
                            RBRGen4ScheduleStorage storage)
{
    RBRGen4Error err = RBRGen4_createSchedule(conn, label);
    if (err) {
        return printObjectError(conn, err, "create", label);
    }

    RBRGen4Schedule schedule;
    snprintf(schedule.label, sizeof(schedule.label), "%s", label);
    err = RBRGen4_getSchedule(conn, &schedule, NULL, NULL, NULL);
    if (err) {
        return printObjectError(conn, err, "read", label);
    }

    schedule.stream = stream;
    /* An instrument which only streams has no such setting, and refuses it. */
    if (schedule.storage != RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE) {
        schedule.storage = storage;
    }

    /* A schedule takes lists, here of one label each. */
    RBRGen4Label group;
    snprintf(group, sizeof(group), "%s", groupLabel);
    const RBRGen4LabelList groupList = {.size = 1, .len = 1, .labels = &group};

    RBRGen4Label subschedule;
    snprintf(subschedule, sizeof(subschedule), "%s", subscheduleLabel);
    const RBRGen4LabelList subscheduleList = {.size = 1, .len = 1, .labels = &subschedule};

    err = RBRGen4_setSchedule(conn, &schedule, &groupList, &subscheduleList, NULL);
    if (err) {
        return printObjectError(conn, err, "set", label);
    }
    return RBRGEN4_SUCCESS;
}

RBRGen4Error createConfig(RBRGen4 *conn, const char *label, const char *scheduleLabel)
{
    RBRGen4Error err = RBRGen4_createConfig(conn, label);
    if (err) {
        return printObjectError(conn, err, "create", label);
    }
    RBRGen4Label schedule;
    snprintf(schedule, sizeof(schedule), "%s", scheduleLabel);
    return setConfig(conn, label, &schedule, 1);
}

RBRGen4Error setConfig(RBRGen4 *conn, const char *label, RBRGen4Label schedules[],
                       int32_t scheduleCount)
{
    RBRGen4Config config;
    snprintf(config.label, sizeof(config.label), "%s", label);
    RBRGen4Error err = RBRGen4_getConfig(conn, &config, NULL);
    if (err) {
        return printObjectError(conn, err, "read", label);
    }

    const RBRGen4LabelList scheduleList = {
        .size = scheduleCount,
        .len = scheduleCount,
        .labels = schedules,
    };
    err = RBRGen4_setConfig(conn, &config, &scheduleList);
    if (err) {
        return printObjectError(conn, err, "set the schedules of", label);
    }
    return RBRGEN4_SUCCESS;
}

RBRGen4Error startWhenEnabled(RBRGen4 *conn)
{
    RBRGen4Deployment deployment;
    RBRGen4Error err = RBRGen4_getDeployment(conn, &deployment);
    if (err) {
        return printError(conn, err, "read the deployment settings");
    }
    /* A gate would hold the sampling back until a given time, for example. */
    deployment.gate = RBRGEN4_DEPLOYMENT_GATE_OFF;
    err = RBRGen4_setDeployment(conn, &deployment);
    if (err) {
        return printError(conn, err, "set the deployment settings");
    }
    return RBRGEN4_SUCCESS;
}

/* == Enabling == */

/* Enabling takes a dataset label on an instrument which stores data, and none
 * on one which only streams. Set `*label` to NULL on the latter. */
static RBRGen4Error dropLabelWithoutStorage(RBRGen4 *conn, const char **label)
{
    int32_t datasetCount;
    RBRGen4Error err = RBRGen4_getDatasetCount(conn, &datasetCount);
    if (isNotAvailable(conn, err)) {
        *label = NULL;
        return RBRGEN4_SUCCESS;
    }
    if (err) {
        return printError(conn, err, "count the datasets");
    }
    return RBRGEN4_SUCCESS;
}

RBRGen4Error verifyConfiguration(RBRGen4 *conn, const char *configLabel, const char *datasetLabel)
{
    RBRGen4Error err = dropLabelWithoutStorage(conn, &datasetLabel);
    if (err) {
        return err;
    }
    RBRGen4Config config;
    snprintf(config.label, sizeof(config.label), "%s", configLabel);
    RBRGen4InstrumentState state;
    err = RBRGen4_verify(conn, &config, datasetLabel, &state);
    if (err) {
        return printObjectError(conn, err, "verify", configLabel);
    }
    printf("Configuration %s is ready to be enabled\n", configLabel);
    return RBRGEN4_SUCCESS;
}

RBRGen4Error enableInstrument(RBRGen4 *conn, const char *configLabel, const char *datasetLabel)
{
    RBRGen4Error err = dropLabelWithoutStorage(conn, &datasetLabel);
    if (err) {
        return err;
    }
    RBRGen4Config config;
    snprintf(config.label, sizeof(config.label), "%s", configLabel);
    RBRGen4InstrumentState state;
    err = RBRGen4_enable(conn, &config, datasetLabel, &state);
    if (err) {
        return printError(conn, err, "enable the instrument");
    }
    printf("The instrument is %s with configuration %s\n",
           RBRGen4InstrumentState_name(state),
           configLabel);
    return RBRGEN4_SUCCESS;
}
