/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-generation.c
 *
 * \brief Identify the instrument.
 *
 * Changes nothing on the instrument.
 *
 * Run: ./posix-generation /dev/ttyACM0
 *
 * RBRGen4_open() accepts only a Gen4 instrument, so this example never sees
 * another generation. To tell Gen3 from Gen4, see posixMultiGen/posix-detect.c.
 */

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#include "posix-shared.h"

static RBRGen4Error printIdentity(RBRGen4 *conn)
{
    RBRGen4Id4 id;
    RBRGen4Error err = RBRGen4_getId4(conn, &id);
    if (err) {
        return printError(conn, err, "identify the instrument");
    }
    printf("Generation:    %s\n", RBRCommonGeneration_name(RBRGen4_getGeneration(conn)));
    printf("Model:         %s\n", id.model);
    printf("Serial number: %06" PRId32 "\n", id.sn);
    printf("Firmware:      %s\n", id.fwVersion);
    printf("Command API:   %s\n", id.apiVersion);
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

    err = printIdentity(&instrument.conn);

    closeInstrument(&instrument);
    return err ? EXIT_FAILURE : EXIT_SUCCESS;
}
