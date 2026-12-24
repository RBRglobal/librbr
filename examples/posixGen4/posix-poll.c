/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-poll.c
 *
 * \brief Ask the instrument for samples: of every channel, then of pressure
 * and temperature only.
 *
 * This is the first example to read. main() opens the instrument, polls it and
 * closes it. For how openInstrument() connects libRBR to the serial port, see
 * posix-shared.c.
 *
 * Changes nothing on the instrument, and works during a deployment too.
 *
 * Run: ./posix-poll /dev/ttyACM0
 */

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#include "posix-shared.h"

/* Change these labels to channels of your instrument. */
static RBRGen4ChannelReference PRESSURE_AND_TEMPERATURE[] = {"pressure_00", "temperature_00"};

/* Enough for most instruments. */
#define CHANNEL_MAX 32

/* How many times to poll each way. */
#define POLL_COUNT 5

/* Print the instrument's channels, and copy their labels, in the order a poll
 * reports them. Say whether every one of them measures a number. */
static RBRGen4Error listChannels(RBRGen4 *conn, RBRGen4ChannelReference labels[], int32_t *count,
                                 bool *allNumbers)
{
    RBRGen4Channel channels[CHANNEL_MAX];
    RBRGen4ChannelPool pool = {.size = CHANNEL_MAX, .pool = channels};
    RBRGen4Error err = RBRGen4_getChannelPool(conn, &pool);
    if (err == RBRGEN4_TRUNCATED) {
        printf("The instrument has more than %" PRId32 " channels: the others are not shown\n",
               pool.len);
    } else if (err) {
        return printError(conn, err, "list the channels");
    }

    *count = pool.len;
    *allNumbers = true;
    for (int32_t i = 0; i < pool.len; i++) {
        snprintf(labels[i], sizeof(labels[i]), "%s", channels[i].label);
        /* The pool holds labels only: read the rest of the channel. */
        err = RBRGen4_getChannel(conn, &channels[i]);
        if (err) {
            return printError(conn, err, "read a channel");
        }
        printf("Channel %s: %s\n", labels[i], RBRGen4DataType_name(channels[i].dataType));
        if (channels[i].dataType == RBRGEN4_DATA_TYPE_BYTES128) {
            *allNumbers = false;
        }
    }
    return RBRGEN4_SUCCESS;
}

/* Power the sensors up and let them settle, so that the polls which follow are
 * answered at once. This is optional: without it, the first poll waits. */
static RBRGen4Error warmUp(RBRGen4 *conn)
{
    RBRGen4Error err = RBRGen4_warmup(conn);
    if (err == RBRGEN4_HARDWARE_ERROR) {
        printf("This instrument cannot warm its sensors up; the first poll will take longer\n");
    } else if (err) {
        return printError(conn, err, "warm the sensors up");
    }
    return RBRGEN4_SUCCESS;
}

static RBRGen4Error pollEveryChannel(RBRGen4 *conn, const RBRGen4OutputFormat *format)
{
    RBRGen4ChannelReference labels[CHANNEL_MAX];
    int32_t count;
    bool allNumbers;
    RBRGen4Error err = listChannels(conn, labels, &count, &allNumbers);
    if (err) {
        return err;
    }
    if (!allNumbers) {
        /* libRBR reads numbers only. It would wait for a sample made of
         * numbers until it times out. */
        printf("Not polling every channel: one of them measures bytes128, not a number\n");
        return RBRGEN4_SUCCESS;
    }

    double readings[CHANNEL_MAX];
    RBRGen4Sample sample = {.size = CHANNEL_MAX, .readings = readings};
    printSampleHeader(format, labels, count);
    for (int i = 0; i < POLL_COUNT; i++) {
        /* A polled sample is labelled `polling`, which tells it from one the
         * instrument streams meanwhile. libRBR checks the label if the output
         * format has it. */
        err = RBRGen4_poll(conn, format->scheduleLabel, &sample);
        if (err == RBRGEN4_TIMEOUT && count == CHANNEL_MAX) {
            printf("No sample: a channel which is not shown may measure bytes128\n");
            return resynchronise(conn);
        }
        /* Truncated: the readings which had room are good. */
        if (err && err != RBRGEN4_TRUNCATED) {
            return printError(conn, err, "poll every channel");
        }
        printSample(format, &sample);
    }
    return RBRGEN4_SUCCESS;
}

static RBRGen4Error pollPressureAndTemperature(RBRGen4 *conn, const RBRGen4OutputFormat *format)
{
    const RBRGen4ChannelReferenceList channels = {
        .size = 2,
        .len = 2,
        .references = PRESSURE_AND_TEMPERATURE,
    };
    double readings[2];
    RBRGen4Sample sample = {.size = 2, .readings = readings};
    printSampleHeader(format, PRESSURE_AND_TEMPERATURE, 2);
    for (int i = 0; i < POLL_COUNT; i++) {
        RBRGen4Error err = RBRGen4_pollChannels(conn, format->scheduleLabel, &channels, &sample);
        if (err) {
            return printError(conn, err, "poll pressure and temperature");
        }
        printSample(format, &sample);
    }
    return RBRGEN4_SUCCESS;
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

    /* The output format says what each sample carries beside its readings. */
    RBRGen4OutputFormat format;
    err = RBRGen4_getOutputFormat(conn, &format);
    if (err) {
        printError(conn, err, "read the output format");
        goto close;
    }
    err = warmUp(conn);
    if (err) {
        goto close;
    }
    err = pollEveryChannel(conn, &format);
    if (err) {
        goto close;
    }
    err = pollPressureAndTemperature(conn, &format);

close:
    closeInstrument(&instrument);
    return err ? EXIT_FAILURE : EXIT_SUCCESS;
}
