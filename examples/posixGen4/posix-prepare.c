/*
 * Copyright (c) 2026 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-prepare.c
 *
 * \brief Prepare an instrument for a deployment. Run it once before
 * posix-enable, posix-enable-multiconfig or posix-stream.
 *
 * Changes two things on the instrument, and deletes nothing:
 *
 * - its clock is set to this computer's time, in UTC, and its offset from UTC
 *   to 0. Every sample carries the time of this clock;
 * - its busy indicator is turned on. While a command takes long, the instrument
 *   then says every second that it is still working, and libRBR keeps waiting
 *   instead of timing out.
 *
 * Needs a disabled instrument.
 *
 * Run: ./posix-prepare /dev/ttyACM0
 */

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "posix-shared.h"

static RBRGen4Error setClock(RBRGen4 *conn)
{
    const RBRGen4Clock clock = {
        .dateTime = (RBRGen4DateTime) time(NULL) * 1000,
        .offsetFromUtc = 0.0f,
    };
    RBRGen4Error err = RBRGen4_setClock(conn, &clock);
    if (err) {
        return printError(conn, err, "set the clock");
    }
    printf("The clock is set to this computer's time, in UTC\n");
    return RBRGEN4_SUCCESS;
}

static RBRGen4Error turnOnBusyIndicator(RBRGen4 *conn)
{
    /* RBRGen4_setSettings() writes every setting. Read them first, so that the
     * others stay as they are. */
    RBRGen4Settings settings;
    RBRGen4Error err = RBRGen4_getSettings(conn, &settings);
    if (err) {
        return printError(conn, err, "read the settings");
    }
    settings.busyIndicator = RBRGEN4_SETTINGS_STATE_ON;
    err = RBRGen4_setSettings(conn, &settings);
    if (err) {
        return printError(conn, err, "turn the busy indicator on");
    }
    printf("The busy indicator is on\n");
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

    err = requireApiVersion(conn);
    if (err) {
        goto close;
    }
    /* The clock cannot be set during a deployment. */
    err = requireDisabled(conn);
    if (err) {
        goto close;
    }
    err = setClock(conn);
    if (err) {
        goto close;
    }
    err = turnOnBusyIndicator(conn);

close:
    closeInstrument(&instrument);
    return err ? EXIT_FAILURE : EXIT_SUCCESS;
}
