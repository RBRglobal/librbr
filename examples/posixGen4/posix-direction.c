/*
 * Copyright (c) 2026 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-direction.c
 *
 * \brief Direction-dependent sampling: fast while the instrument rises, slowly
 * while it falls.
 *
 * The instrument decides by itself. Two schedules run side by side:
 *
 *     dir_ref   measures the slope of the pressure, once a second
 *                 slope above 1.0: notifier publishes message going_down
 *                 slope below 0.6: notifier publishes message going_up
 *
 *     sch_dir   measures pressure and temperature, and repeats
 *                 fast (16 Hz) until it receives going_down, then
 *                 slow  (1 Hz) until it receives going_up
 *
 * It starts with `fast`, so that nothing is missed while the slope settles.
 *
 * The example builds this, has the instrument verify it, and deletes what it
 * created and nothing else. It enables nothing, and needs a disabled
 * instrument which allows windowing and sampling at 16 Hz.
 *
 * Run: ./posix-direction /dev/ttyACM0
 */

#include <stdio.h>
#include <stdlib.h>

#include "posix-configure.h"
#include "posix-shared.h"

/* Change these labels to channels of your instrument. */
#define PRESSURE    "pressure_00"
#define TEMPERATURE "temperature_00"
static RBRGen4ChannelReference CHANNELS[] = {PRESSURE, TEMPERATURE};
#define CHANNEL_COUNT 2

/* The slope of the pressure, in dbar per second: positive on the way down. */
#define SLOPE "slope_f32(" PRESSURE ")"

/* The gap between the two keeps noise from switching back and forth. */
#define DESCENT_SLOPE 1.0f
#define ASCENT_SLOPE  0.6f

#define FAST_PERIOD_MSEC 63 /* 16 Hz */
#define SLOW_PERIOD_MSEC 1000

/* The names this example gives to what it creates. */
#define REFERENCE_GROUP       "dir"
#define REFERENCE_SUBSCHEDULE "dir_cont"
#define REFERENCE_SCHEDULE    "dir_ref"

#define DOWN_MESSAGE  "going_down"
#define DOWN_NOTIFIER "ntf_going_down"
#define UP_MESSAGE    "going_up"
#define UP_NOTIFIER   "ntf_going_up"

#define SAMPLING_GROUP    "gr_dir_pt"
#define FAST_SUBSCHEDULE  "fast"
#define SLOW_SUBSCHEDULE  "slow"
#define SAMPLING_SCHEDULE "sch_dir"

#define CONFIG  "cf_dir"
#define DATASET "ds_dir"

/* Everything the example creates, in order, and deletes in reverse order. */
static const struct {
    const char *label;
    RBRGen4Error (*create)(RBRGen4 *conn, const char *label);
    RBRGen4Error (*remove)(RBRGen4 *conn, const char *label);
} OBJECTS[] = {
    {REFERENCE_GROUP, RBRGen4_createGroup, RBRGen4_deleteGroup},
    {REFERENCE_SUBSCHEDULE, RBRGen4_createSubschedule, RBRGen4_deleteSubschedule},
    {REFERENCE_SCHEDULE, RBRGen4_createSchedule, RBRGen4_deleteSchedule},
    {DOWN_MESSAGE, RBRGen4_createMessage, RBRGen4_deleteMessage},
    {DOWN_NOTIFIER, RBRGen4_createNotifier, RBRGen4_deleteNotifier},
    {UP_MESSAGE, RBRGen4_createMessage, RBRGen4_deleteMessage},
    {UP_NOTIFIER, RBRGen4_createNotifier, RBRGen4_deleteNotifier},
    {SAMPLING_GROUP, RBRGen4_createGroup, RBRGen4_deleteGroup},
    {FAST_SUBSCHEDULE, RBRGen4_createSubschedule, RBRGen4_deleteSubschedule},
    {SLOW_SUBSCHEDULE, RBRGen4_createSubschedule, RBRGen4_deleteSubschedule},
    {SAMPLING_SCHEDULE, RBRGen4_createSchedule, RBRGen4_deleteSchedule},
    {CONFIG, RBRGen4_createConfig, RBRGen4_deleteConfig},
};
#define OBJECT_COUNT ((int) (sizeof(OBJECTS) / sizeof(OBJECTS[0])))

/* Create every object, still empty. `*created` counts them, so that
 * removeObjects() removes those and not one which was there before. */
static RBRGen4Error createObjects(RBRGen4 *conn, int *created)
{
    for (*created = 0; *created < OBJECT_COUNT; ++*created) {
        const char *label = OBJECTS[*created].label;
        RBRGen4Error err = OBJECTS[*created].create(conn, label);
        if (err) {
            return printObjectError(conn, err, "create", label);
        }
        printf("Created %s\n", label);
    }
    return RBRGEN4_SUCCESS;
}

static RBRGen4Error removeObjects(RBRGen4 *conn, int created)
{
    RBRGen4Error result = RBRGEN4_SUCCESS;
    while (created > 0) {
        --created;
        const char *label = OBJECTS[created].label;
        RBRGen4Error err = OBJECTS[created].remove(conn, label);
        if (err) {
            result = printObjectError(conn, err, "delete", label);
        } else {
            printf("Deleted %s\n", label);
        }
    }
    return result;
}

/* == Filling in the objects ==
 *
 * A new object holds the instrument's defaults. Each function reads them,
 * changes what matters, and writes the object back. */

/* Have `label` calculate its samples over the last five acquisitions, for as
 * long as the deployment runs. */
static RBRGen4Error setReferenceSubschedule(RBRGen4 *conn, const char *label)
{
    RBRGen4Subschedule subschedule;
    snprintf(subschedule.label, sizeof(subschedule.label), "%s", label);
    RBRGen4Error err = RBRGen4_getSubschedule(conn, &subschedule, NULL, NULL);
    if (err) {
        return printObjectError(conn, err, "read", label);
    }
    subschedule.period = 1000;
    subschedule.window = RBRGEN4_SUBSCHEDULE_WINDOW_SAMPLECOUNT;
    subschedule.windowSize = 5.0f;
    err = RBRGen4_setSubschedule(conn, &subschedule, NULL, NULL);
    if (err) {
        return printObjectError(conn, err, "set", label);
    }
    return RBRGEN4_SUCCESS;
}

/* Have `label` sample every `period` milliseconds until a message arrives. */
static RBRGen4Error setSamplingSubschedule(RBRGen4 *conn, const char *label, RBRGen4Period period,
                                           const char *exitMessage)
{
    RBRGen4Subschedule subschedule;
    snprintf(subschedule.label, sizeof(subschedule.label), "%s", label);
    RBRGen4Error err = RBRGen4_getSubschedule(conn, &subschedule, NULL, NULL);
    if (err) {
        return printObjectError(conn, err, "read", label);
    }
    subschedule.period = period;
    subschedule.exitCond = RBRGEN4_SUBSCHEDULE_EXIT_COND_MESSAGE;
    snprintf(subschedule.exitMsg, sizeof(subschedule.exitMsg), "%s", exitMessage);
    err = RBRGen4_setSubschedule(conn, &subschedule, NULL, NULL);
    if (err) {
        return printObjectError(conn, err, "set", label);
    }
    return RBRGEN4_SUCCESS;
}

/* Have `label` publish a message each time the slope crosses a value. */
static RBRGen4Error setNotifier(RBRGen4 *conn, const char *label,
                                RBRGen4NotifierOperator comparison, float value,
                                const char *message)
{
    RBRGen4Notifier notifier;
    snprintf(notifier.label, sizeof(notifier.label), "%s", label);
    RBRGen4Error err = RBRGen4_getNotifier(conn, &notifier);
    if (err) {
        return printObjectError(conn, err, "read", label);
    }
    /* The slope, as the reference schedule releases it. */
    snprintf(notifier.reference, sizeof(notifier.reference), "%s", REFERENCE_SCHEDULE "." SLOPE);
    notifier.notifierOperator = comparison;
    notifier.value = value;
    notifier.trigger = RBRGEN4_NOTIFIER_TRIGGER_EDGE;
    snprintf(notifier.message, sizeof(notifier.message), "%s", message);
    err = RBRGen4_setNotifier(conn, &notifier);
    if (err) {
        return printObjectError(conn, err, "set", label);
    }
    return RBRGEN4_SUCCESS;
}

/* == The two schedules == */

/* The reference measures the slope for the notifiers alone: it is neither
 * streamed nor stored. */
static RBRGen4Error configureReference(RBRGen4 *conn)
{
    RBRGen4ChannelReference channels[] = {SLOPE};
    RBRGen4Error err = setGroup(conn, REFERENCE_GROUP, channels, 1);
    if (err) {
        return err;
    }
    err = setReferenceSubschedule(conn, REFERENCE_SUBSCHEDULE);
    if (err) {
        return err;
    }

    RBRGen4Schedule schedule = {.label = REFERENCE_SCHEDULE};
    err = RBRGen4_getSchedule(conn, &schedule, NULL, NULL, NULL);
    if (err) {
        return printObjectError(conn, err, "read", REFERENCE_SCHEDULE);
    }
    if (schedule.storage != RBRGEN4_SCHEDULE_STORAGE_UNAVAILABLE) {
        schedule.storage = RBRGEN4_SCHEDULE_STORAGE_OFF;
    }
    RBRGen4Label groups[] = {REFERENCE_GROUP};
    RBRGen4Label subschedules[] = {REFERENCE_SUBSCHEDULE};
    const RBRGen4LabelList groupList = {.size = 1, .len = 1, .labels = groups};
    const RBRGen4LabelList subscheduleList = {.size = 1, .len = 1, .labels = subschedules};
    err = RBRGen4_setSchedule(conn, &schedule, &groupList, &subscheduleList, NULL);
    if (err) {
        return printObjectError(conn, err, "set", REFERENCE_SCHEDULE);
    }

    err =
        setNotifier(conn, DOWN_NOTIFIER, RBRGEN4_NOTIFIER_OPERATOR_GT, DESCENT_SLOPE, DOWN_MESSAGE);
    if (err) {
        return err;
    }
    return setNotifier(conn, UP_NOTIFIER, RBRGEN4_NOTIFIER_OPERATOR_LT, ASCENT_SLOPE, UP_MESSAGE);
}

/* The sampling schedule runs its two sub-schedules in turn, without end. */
static RBRGen4Error configureSampling(RBRGen4 *conn)
{
    RBRGen4Error err = setGroup(conn, SAMPLING_GROUP, CHANNELS, CHANNEL_COUNT);
    if (err) {
        return err;
    }
    err = setSamplingSubschedule(conn, FAST_SUBSCHEDULE, FAST_PERIOD_MSEC, DOWN_MESSAGE);
    if (err) {
        return err;
    }
    err = setSamplingSubschedule(conn, SLOW_SUBSCHEDULE, SLOW_PERIOD_MSEC, UP_MESSAGE);
    if (err) {
        return err;
    }

    RBRGen4Schedule schedule = {.label = SAMPLING_SCHEDULE};
    err = RBRGen4_getSchedule(conn, &schedule, NULL, NULL, NULL);
    if (err) {
        return printObjectError(conn, err, "read", SAMPLING_SCHEDULE);
    }
    schedule.repeat = RBRGEN4_SCHEDULE_REPEAT_INF;
    RBRGen4Label groups[] = {SAMPLING_GROUP};
    RBRGen4Label subschedules[] = {FAST_SUBSCHEDULE, SLOW_SUBSCHEDULE};
    const RBRGen4LabelList groupList = {.size = 1, .len = 1, .labels = groups};
    const RBRGen4LabelList subscheduleList = {.size = 2, .len = 2, .labels = subschedules};
    err = RBRGen4_setSchedule(conn, &schedule, &groupList, &subscheduleList, NULL);
    if (err) {
        return printObjectError(conn, err, "set", SAMPLING_SCHEDULE);
    }
    return RBRGEN4_SUCCESS;
}

static RBRGen4Error configureObjects(RBRGen4 *conn)
{
    RBRGen4Error err = configureReference(conn);
    if (err) {
        return err;
    }
    err = configureSampling(conn);
    if (err) {
        return err;
    }
    /* Both must be in the configuration: without the reference, nothing would
     * publish the messages. */
    RBRGen4Label schedules[] = {SAMPLING_SCHEDULE, REFERENCE_SCHEDULE};
    return setConfig(conn, CONFIG, schedules, 2);
}

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <device>\n", argv[0]);
        return EXIT_FAILURE;
    }

    Instrument instrument;
    RBRGen4Error err = openInstrument(&instrument, argv[1]);
    if (err) {
        return EXIT_FAILURE;
    }
    RBRGen4 *conn = &instrument.conn;

    err = requireApiVersion(conn);
    if (err) {
        goto close;
    }
    err = requireDisabled(conn);
    if (err) {
        goto close;
    }
    err = requireChannels(conn, CHANNELS, CHANNEL_COUNT);
    if (err) {
        goto close;
    }

    int created;
    RBRGen4Error removeErr;
    err = createObjects(conn, &created);
    if (err) {
        goto cleanUp;
    }
    err = configureObjects(conn);
    if (err) {
        goto cleanUp;
    }
    err = verifyConfiguration(conn, CONFIG, DATASET);

cleanUp:
    removeErr = removeObjects(conn, created);
    err = err ? err : removeErr;
close:
    closeInstrument(&instrument);
    return err ? EXIT_FAILURE : EXIT_SUCCESS;
}
