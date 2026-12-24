/*
 * Copyright (c) 2026 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-detect.c
 *
 * \brief Find out which generation an instrument is, and open it with the
 * matching API.
 *
 * RBRGen3_open() asks the instrument for its type before it accepts it. So try
 * Gen3 first: when it answers "unsupported", RBRGen3_getGeneration() tells what
 * it found, and a Logger4 is opened with RBRGen4_open().
 *
 * Changes nothing on the instrument.
 *
 * Run: ./posix-detect /dev/ttyACM0
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "posix-shared.h"

/* Identify the instrument on an open Gen3 connection. */
static bool printGen3Identity(RBRGen3 *conn)
{
    RBRGen3Id id;
    RBRGen3Error err = RBRGen3_getId(conn, &id);
    if (err) {
        printGen3Error(conn, err, "identify the instrument");
        return false;
    }
    printf("Opened with the Gen3 API\n");
    printf("Generation: %s\n", RBRCommonGeneration_name(RBRGen3_getGeneration(conn)));
    printf("Model:      %s\n", id.model);
    printf("Serial:     %06" PRIu32 "\n", id.serial);
    printf("Firmware:   %s\n", id.version);
    return true;
}

/* Identify the instrument on an open Gen4 connection. */
static bool printGen4Identity(RBRGen4 *conn)
{
    RBRGen4Id4 id;
    RBRGen4Error err = RBRGen4_getId4(conn, &id);
    if (err) {
        printGen4Error(conn, err, "identify the instrument");
        return false;
    }
    printf("Opened with the Gen4 API\n");
    printf("Generation: %s\n", RBRCommonGeneration_name(RBRGen4_getGeneration(conn)));
    printf("Model:      %s\n", id.model);
    printf("Serial:     %06" PRId32 "\n", id.sn);
    printf("Firmware:   %s\n", id.fwVersion);
    return true;
}

static bool useGen4(int fd, Buffers *buffers)
{
    RBRGen4 conn;
    RBRGen4Error err = openGen4(&conn, &fd, buffers);
    if (err) {
        printGen4Error(&conn, err, "open the instrument with the Gen4 API");
        return false;
    }
    bool ok = printGen4Identity(&conn);
    RBRGen4_close(&conn);
    return ok;
}

static bool detect(int fd)
{
    Buffers buffers;
    RBRGen3 conn;
    RBRGen3Error err = openGen3(&conn, &fd, &buffers);
    if (err == RBRGEN3_SUCCESS) {
        bool ok = printGen3Identity(&conn);
        RBRGen3_close(&conn);
        return ok;
    } else if (err != RBRGEN3_UNSUPPORTED) {
        printGen3Error(&conn, err, "open the instrument with the Gen3 API");
        return false;
    }

    RBRCommonGeneration generation = RBRGen3_getGeneration(&conn);
    if (generation == RBRCOMMON_LOGGER4) {
        /* The Gen3 connection is finished, so its buffers are free again. */
        return useGen4(fd, &buffers);
    } else if (generation == RBRCOMMON_UNKNOWN_GENERATION) {
        fprintf(stderr, "No RBR instrument answered\n");
    } else {
        fprintf(stderr, "libRBR does not support %s\n", RBRCommonGeneration_name(generation));
    }
    return false;
}

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <device>\n", argv[0]);
        return EXIT_FAILURE;
    }

    int fd = openSerialPort(argv[1]);
    if (fd < 0) {
        return EXIT_FAILURE;
    }
    bool ok = detect(fd);
    close(fd);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
