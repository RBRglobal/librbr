/*
 * Copyright (c) 2024 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-communications.c
 *
 * \brief Report how the instrument is connected and powered, then put it to
 * sleep.
 *
 * Changes nothing on the instrument. An instrument which is asleep wakes at
 * the next command, and a deployment goes on meanwhile.
 *
 * Run: ./posix-communications /dev/ttyACM0
 */

#include <stdio.h>
#include <stdlib.h>

#include "posix-shared.h"

static RBRGen4Error printLink(RBRGen4 *conn)
{
    RBRGen4Link link;
    RBRGen4Error err = RBRGen4_getLink(conn, &link);
    if (err) {
        return printError(conn, err, "read the link");
    }
    printf("Connected over %s\n", RBRGen4LinkType_name(link.type));

    /* Only a serial link has settings. */
    if (link.type == RBRGEN4_LINK_TYPE_SERIAL) {
        RBRGen4LinkSerial serial;
        err = RBRGen4_getLinkSerial(conn, &serial);
        if (err) {
            return printError(conn, err, "read the serial settings");
        }
        printf("Serial mode %s at %s baud\n",
               RBRGen4LinkSerialMode_name(serial.mode),
               RBRGen4LinkSerialBaudRate_name(serial.baudRate));
    }
    return RBRGEN4_SUCCESS;
}

static RBRGen4Error printPower(RBRGen4 *conn)
{
    RBRGen4PowerSource source;
    RBRGen4Error err = RBRGen4_getPowerSource(conn, &source);
    if (err) {
        return printError(conn, err, "read the power source");
    }
    printf("Powered from %s\n", RBRGen4PowerSource_name(source));

    RBRGen4PowerInternal internal;
    err = RBRGen4_getPowerInternal(conn, &internal);
    if (err) {
        return printError(conn, err, "read the internal power");
    }
    printf("Internal battery: %s, %.2f V, %.0f mJ used\n",
           RBRGen4InternalBatteryType_displayName(internal.batteryType),
           (double) internal.voltage,
           (double) internal.used);

    RBRGen4PowerExternal external;
    err = RBRGen4_getPowerExternal(conn, &external);
    if (err) {
        return printError(conn, err, "read the external power");
    }
    printf("External battery: %s, %.2f V, %.0f mJ used\n",
           RBRGen4ExternalBatteryType_displayName(external.batteryType),
           (double) external.voltage,
           (double) external.used);
    return RBRGEN4_SUCCESS;
}

static RBRGen4Error sleepInstrument(RBRGen4 *conn)
{
    RBRGen4Error err = RBRGen4_sleep(conn);
    if (err) {
        return printError(conn, err, "put the instrument to sleep");
    }
    printf("The instrument is asleep\n");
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

    err = printLink(conn);
    if (err) {
        goto close;
    }
    err = printPower(conn);
    if (err) {
        goto close;
    }
    err = sleepInstrument(conn);

close:
    closeInstrument(&instrument);
    return err ? EXIT_FAILURE : EXIT_SUCCESS;
}
