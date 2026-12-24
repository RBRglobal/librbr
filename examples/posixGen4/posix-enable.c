/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-enable.c
 *
 * \brief Start a deployment which records pressure and temperature once a
 * second.
 *
 * The functions which build the configuration are in posix-configure.c, and
 * posix-configure.h says how its parts fit together.
 *
 * Needs an empty instrument. With --erase, it first stops any deployment and
 * deletes every dataset (all the recorded data), configuration, schedule,
 * sub-schedule and group.
 *
 * Leaves the instrument enabled and sampling: posix-disable stops it, and
 * posix-download fetches the data.
 *
 * Run posix-prepare once, for the clock, then:
 * ./posix-enable /dev/ttyACM0 [--erase]
 */

#include <stdio.h>
#include <stdlib.h>

#include "posix-configure.h"
#include "posix-shared.h"

/* Change these labels to channels of your instrument. */
static RBRGen4ChannelReference CHANNELS[] = {"pressure_00", "temperature_00"};
#define CHANNEL_COUNT 2

#define PERIOD_MSEC 1000

/* The names this example gives to what it creates. */
#define GROUP       "gr_pt"
#define SUBSCHEDULE "ss_asc_pt"
#define SCHEDULE    "sch_asc_pt"
#define CONFIG      "cf_ascent"
#define DATASET     "ds_ascent"

static RBRGen4Error createConfiguration(RBRGen4 *conn)
{
    RBRGen4Error err = createGroup(conn, GROUP, CHANNELS, CHANNEL_COUNT);
    if (err) {
        return err;
    }
    err = createContinuousSubschedule(conn, SUBSCHEDULE, PERIOD_MSEC);
    if (err) {
        return err;
    }
    err = createSchedule(conn,
                         SCHEDULE,
                         GROUP,
                         SUBSCHEDULE,
                         RBRGEN4_SCHEDULE_STREAM_OFF,
                         RBRGEN4_SCHEDULE_STORAGE_ON);
    if (err) {
        return err;
    }
    return createConfig(conn, CONFIG, SCHEDULE);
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
    err = createConfiguration(conn);
    if (err) {
        goto close;
    }
    err = startWhenEnabled(conn);
    if (err) {
        goto close;
    }
    err = verifyConfiguration(conn, CONFIG, DATASET);
    if (err) {
        goto close;
    }
    err = enableInstrument(conn, CONFIG, DATASET);

close:
    closeInstrument(&instrument);
    return err ? EXIT_FAILURE : EXIT_SUCCESS;
}
