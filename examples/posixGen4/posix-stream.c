/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-stream.c
 *
 * \brief Stream pressure and temperature once a second, and print each sample
 * as it arrives, until Ctrl-C.
 *
 * libRBR calls onSample() with every sample. main() gives it to
 * openStreamingInstrument(), then only has to keep reading.
 *
 * Needs an empty instrument. With --erase, it first stops any deployment and
 * deletes every dataset (all the recorded data), configuration, schedule,
 * sub-schedule and group.
 *
 * Leaves the instrument disabled, however the example ends, with this
 * example's configuration on it.
 *
 * Run posix-prepare once, for the clock, then:
 * ./posix-stream /dev/ttyACM0 [--erase]
 */

/* Required for sigaction. */
#define _POSIX_C_SOURCE 200112L

#include <signal.h>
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
#define SUBSCHEDULE "ss_stream_pt"
#define SCHEDULE    "sch_stream_pt"
#define CONFIG      "cf_stream"
#define DATASET     "ds_stream"

/* Set by Ctrl-C. */
static volatile sig_atomic_t stop = 0;

/* What each sample carries beside its readings. */
static RBRGen4OutputFormat outputFormat;

static void onSignal(int signal)
{
    (void) signal;
    stop = 1;
}

static void catchSignals(void)
{
    struct sigaction action = {.sa_handler = onSignal};
    sigemptyset(&action.sa_mask);
    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);
}

static RBRGen4Error onSample(const RBRGen4 *conn, const RBRGen4Sample *const sample)
{
    (void) conn;
    printSample(&outputFormat, sample);
    return RBRGEN4_SUCCESS;
}

/* Stream over the link this program is connected by. */
static RBRGen4Error chooseStream(RBRGen4 *conn, RBRGen4ScheduleStream *stream)
{
    RBRGen4Link link;
    RBRGen4Error err = RBRGen4_getLink(conn, &link);
    if (err) {
        return printError(conn, err, "read the link");
    }
    switch (link.type) {
    case RBRGEN4_LINK_TYPE_USB:
        *stream = RBRGEN4_SCHEDULE_STREAM_USB;
        return RBRGEN4_SUCCESS;
    case RBRGEN4_LINK_TYPE_SERIAL:
        *stream = RBRGEN4_SCHEDULE_STREAM_SERIAL;
        return RBRGEN4_SUCCESS;
    default:
        fprintf(stderr, "This example streams over USB or serial only\n");
        return RBRGEN4_UNSUPPORTED;
    }
}

static RBRGen4Error createConfiguration(RBRGen4 *conn, RBRGen4ScheduleStream stream)
{
    RBRGen4Error err = createGroup(conn, GROUP, CHANNELS, CHANNEL_COUNT);
    if (err) {
        return err;
    }
    err = createContinuousSubschedule(conn, SUBSCHEDULE, PERIOD_MSEC);
    if (err) {
        return err;
    }
    err = createSchedule(conn, SCHEDULE, GROUP, SUBSCHEDULE, stream, RBRGEN4_SCHEDULE_STORAGE_OFF);
    if (err) {
        return err;
    }
    return createConfig(conn, CONFIG, SCHEDULE);
}

static RBRGen4Error printSamplesUntilStopped(RBRGen4 *conn)
{
    printf("Streaming; press Ctrl-C to stop\n");
    printSampleHeader(&outputFormat, CHANNELS, CHANNEL_COUNT);
    while (!stop) {
        /* This calls onSample(). */
        RBRGen4Error err = RBRGen4_readSample(conn);
        /* No sample for a while is not a failure: keep waiting. */
        if (err && err != RBRGEN4_TIMEOUT) {
            return printError(conn, err, "read a sample");
        }
    }
    return RBRGEN4_SUCCESS;
}

/* Stream until Ctrl-C, and disable the instrument whatever happens. */
static RBRGen4Error streamUntilStopped(RBRGen4 *conn)
{
    /* Before enabling, so that Ctrl-C cannot leave the instrument running. */
    catchSignals();

    RBRGen4Error err = enableInstrument(conn, CONFIG, DATASET);
    if (err) {
        /* After a timeout, it may be enabled all the same. */
        resynchronise(conn);
    } else {
        /* A read notices Ctrl-C when a sample or the command timeout comes. */
        const RBRGen4DateTime timeout = RBRGen4_getCommandTimeout(conn);
        RBRGen4_setCommandTimeout(conn, 2 * PERIOD_MSEC);
        err = printSamplesUntilStopped(conn);
        RBRGen4_setCommandTimeout(conn, timeout);
    }

    printf("Disabling the instrument\n");
    RBRGen4Error disableErr = disableInstrument(conn);
    return err ? err : disableErr;
}

int main(int argc, char *argv[])
{
    bool erase;
    if (!readArguments(argc, argv, &erase)) {
        return EXIT_FAILURE;
    }

    double readings[CHANNEL_COUNT];
    RBRGen4Sample sampleBuffer = {.size = CHANNEL_COUNT, .readings = readings};
    Instrument instrument;
    RBRGen4Error err = openStreamingInstrument(&instrument, argv[1], onSample, &sampleBuffer);
    if (err) {
        return EXIT_FAILURE;
    }
    RBRGen4 *conn = &instrument.conn;

    err = checkInstrument(conn, CHANNELS, CHANNEL_COUNT);
    if (err) {
        goto close;
    }
    err = RBRGen4_getOutputFormat(conn, &outputFormat);
    if (err) {
        printError(conn, err, "read the output format");
        goto close;
    }
    RBRGen4ScheduleStream stream;
    err = chooseStream(conn, &stream);
    if (err) {
        goto close;
    }
    err = erase ? eraseInstrument(conn) : requireEmpty(conn);
    if (err) {
        goto close;
    }
    err = createConfiguration(conn, stream);
    if (err) {
        goto close;
    }
    err = startWhenEnabled(conn);
    if (err) {
        goto close;
    }
    err = streamUntilStopped(conn);

close:
    closeInstrument(&instrument);
    return err ? EXIT_FAILURE : EXIT_SUCCESS;
}
