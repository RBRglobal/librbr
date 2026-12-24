/*
 * Copyright (c) 2026 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-shared-buffers.c
 *
 * \brief Talk to a Gen3 and a Gen4 instrument in turn, with one set of buffers
 * between them to save memory.
 *
 * There are two rules:
 *
 * - The buffers must be large enough for both: see Buffers in posix-shared.h.
 * - Each connection keeps count of what it left unread in the response buffer.
 *   Once the other has used the buffer, that count is wrong, so reset it before
 *   the next command.
 *
 * The reset discards samples which a streaming instrument has sent and the
 * program has not received yet: give such a connection a response buffer of
 * its own.
 *
 * Changes nothing on either instrument.
 *
 * Run: ./posix-shared-buffers /dev/ttyACM0 /dev/ttyACM1
 */

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "posix-shared.h"

/* How many times to talk to each instrument. */
#define ROUND_COUNT 3

static RBRGen3Error askGen3(RBRGen3 *conn)
{
    /* The Gen4 connection has used the buffer meanwhile. */
    RBRGen3_resetResponseBuffer(conn);

    RBRGen3Id id;
    RBRGen3Error err = RBRGen3_getId(conn, &id);
    if (err) {
        printGen3Error(conn, err, "identify the Gen3 instrument");
        return err;
    }
    printf("Gen3: %s %06" PRIu32 " firmware %s\n", id.model, id.serial, id.version);
    return RBRGEN3_SUCCESS;
}

static RBRGen4Error askGen4(RBRGen4 *conn)
{
    /* The Gen3 connection has used the buffer meanwhile. */
    RBRGen4_resetResponseBuffer(conn);

    RBRGen4Id4 id;
    RBRGen4Error err = RBRGen4_getId4(conn, &id);
    if (err) {
        printGen4Error(conn, err, "identify the Gen4 instrument");
        return err;
    }
    printf("Gen4: %s %06" PRId32 " firmware %s\n", id.model, id.sn, id.fwVersion);
    return RBRGEN4_SUCCESS;
}

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <gen3-device> <gen4-device>\n", argv[0]);
        return EXIT_FAILURE;
    }

    int status = EXIT_FAILURE;
    int gen4Fd = -1;
    int gen3Fd = openSerialPort(argv[1]);
    if (gen3Fd < 0) {
        goto closePorts;
    }
    gen4Fd = openSerialPort(argv[2]);
    if (gen4Fd < 0) {
        goto closePorts;
    }

    /* One set of buffers, given to both connections. */
    Buffers buffers;
    RBRGen3 gen3;
    RBRGen3Error err3 = openGen3(&gen3, &gen3Fd, &buffers);
    if (err3) {
        printGen3Error(&gen3, err3, "open the Gen3 instrument");
        goto closePorts;
    }
    RBRGen4 gen4;
    RBRGen4Error err4 = openGen4(&gen4, &gen4Fd, &buffers);
    if (err4) {
        printGen4Error(&gen4, err4, "open the Gen4 instrument");
        goto closeGen3;
    }

    status = EXIT_SUCCESS;
    for (int i = 0; i < ROUND_COUNT && status == EXIT_SUCCESS; i++) {
        if (askGen3(&gen3) || askGen4(&gen4)) {
            status = EXIT_FAILURE;
        }
    }

    RBRGen4_close(&gen4);
closeGen3:
    RBRGen3_close(&gen3);
closePorts:
    if (gen4Fd >= 0) {
        close(gen4Fd);
    }
    if (gen3Fd >= 0) {
        close(gen3Fd);
    }
    return status;
}
