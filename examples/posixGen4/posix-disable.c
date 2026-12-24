/*
 * Copyright (c) 2026 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-disable.c
 *
 * \brief Stop the deployment, and report the instrument's state.
 *
 * Leaves the instrument disabled. The recorded data and the configuration stay
 * on it.
 *
 * Run: ./posix-disable /dev/ttyACM0
 */

#include <stdio.h>
#include <stdlib.h>

#include "posix-shared.h"

static RBRGen4Error printState(RBRGen4 *conn)
{
    RBRGen4Instrument instrument;
    RBRGen4Error err = RBRGen4_getInstrument(conn, &instrument);
    if (err) {
        return printError(conn, err, "read the instrument's state");
    }
    printf("The instrument is %s\n", RBRGen4InstrumentState_name(instrument.state));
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
    err = disableInstrument(conn);
    if (err) {
        goto close;
    }
    err = printState(conn);

close:
    closeInstrument(&instrument);
    return err ? EXIT_FAILURE : EXIT_SUCCESS;
}
