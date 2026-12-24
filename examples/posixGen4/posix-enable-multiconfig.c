/*
 * Copyright (c) 2026 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-enable-multiconfig.c
 *
 * \brief Store two configurations on the instrument and switch between them,
 * as a profiling float might: a fast one for the ascent, and a slow one for
 * parking.
 *
 * Read posix-enable.c first: this example does the same twice.
 *
 * Needs an empty instrument. With --erase, it first stops any deployment and
 * deletes every dataset (all the recorded data), configuration, schedule,
 * sub-schedule and group.
 *
 * Leaves the instrument enabled with the parking configuration: posix-disable
 * stops it.
 *
 * Run posix-prepare once, for the clock, then:
 * ./posix-enable-multiconfig /dev/ttyACM0 [--erase]
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "posix-configure.h"
#include "posix-shared.h"

/* Change these labels to channels of your instrument. */
static RBRGen4ChannelReference CHANNELS[] = {"pressure_00", "temperature_00"};
#define CHANNEL_COUNT 2

/* The names this example gives to what it creates. Both configurations measure
 * the same group. */
#define GROUP "gr_pt"

#define ASCENT_PERIOD_MSEC 1000
#define ASCENT_SUBSCHEDULE "ss_asc_pt"
#define ASCENT_SCHEDULE    "sch_asc_pt"
#define ASCENT_CONFIG      "cf_ascent"
#define ASCENT_DATASET     "ds_ascent"

#define PARK_PERIOD_MSEC 60000
#define PARK_SUBSCHEDULE "ss_park_pt"
#define PARK_SCHEDULE    "sch_park_pt"
#define PARK_CONFIG      "cf_park"
#define PARK_DATASET     "ds_park"

/* How long this example pretends to ascend. */
#define ASCENT_SECONDS 10

/* Create a configuration which samples the group every `period` milliseconds. */
static RBRGen4Error createConfiguration(RBRGen4 *conn, const char *config, const char *schedule,
                                        const char *subschedule, RBRGen4Period period)
{
    RBRGen4Error err = createContinuousSubschedule(conn, subschedule, period);
    if (err) {
        return err;
    }
    err = createSchedule(conn,
                         schedule,
                         GROUP,
                         subschedule,
                         RBRGEN4_SCHEDULE_STREAM_OFF,
                         RBRGEN4_SCHEDULE_STORAGE_ON);
    if (err) {
        return err;
    }
    return createConfig(conn, config, schedule);
}

static RBRGen4Error createConfigurations(RBRGen4 *conn)
{
    RBRGen4Error err = createGroup(conn, GROUP, CHANNELS, CHANNEL_COUNT);
    if (err) {
        return err;
    }
    err = createConfiguration(
        conn, ASCENT_CONFIG, ASCENT_SCHEDULE, ASCENT_SUBSCHEDULE, ASCENT_PERIOD_MSEC);
    if (err) {
        return err;
    }
    return createConfiguration(
        conn, PARK_CONFIG, PARK_SCHEDULE, PARK_SUBSCHEDULE, PARK_PERIOD_MSEC);
}

/* An instrument which is enabled refuses to be enabled with other settings. So
 * end the deployment, then start another. Each records into a dataset of its
 * own, whose label must be new. */
static RBRGen4Error switchTo(RBRGen4 *conn, const char *config, const char *dataset)
{
    RBRGen4Error err = disableInstrument(conn);
    if (err) {
        return err;
    }
    return enableInstrument(conn, config, dataset);
}

int main(int argc, char *argv[])
{
    bool erase;
    if (!readArguments(argc, argv, &erase)) {
        return EXIT_FAILURE;
    }

    Instrument instrument;
    RBRGen4Error err = openInstrument(&instrument, argv[1]);
    if (err) {
        return EXIT_FAILURE;
    }
    RBRGen4 *conn = &instrument.conn;

    err = checkInstrument(conn, CHANNELS, CHANNEL_COUNT);
    if (err) {
        goto close;
    }
    err = erase ? eraseInstrument(conn) : requireEmpty(conn);
    if (err) {
        goto close;
    }
    err = createConfigurations(conn);
    if (err) {
        goto close;
    }
    err = startWhenEnabled(conn);
    if (err) {
        goto close;
    }
    /* Verify both now: during a mission is a bad time to find a mistake. */
    err = verifyConfiguration(conn, ASCENT_CONFIG, ASCENT_DATASET);
    if (err) {
        goto close;
    }
    err = verifyConfiguration(conn, PARK_CONFIG, PARK_DATASET);
    if (err) {
        goto close;
    }

    err = enableInstrument(conn, ASCENT_CONFIG, ASCENT_DATASET);
    if (err) {
        goto close;
    }
    sleep(ASCENT_SECONDS);
    err = switchTo(conn, PARK_CONFIG, PARK_DATASET);

close:
    closeInstrument(&instrument);
    return err ? EXIT_FAILURE : EXIT_SUCCESS;
}
