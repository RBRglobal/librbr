/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-shared.c
 *
 * \brief How a program connects libRBR to an instrument.
 *
 * libRBR knows the instrument's commands, but nothing of serial ports, clocks
 * or memory. The application gives it:
 *
 * - four callbacks: read, write, time and sleep, just below;
 * - two buffers: one for the command being sent, one for what the instrument
 *   answers. They are in the Instrument structure of posix-shared.h.
 *
 * openStreamingInstrument() puts them together and calls RBRGen4_open(). To
 * port the examples to another platform, rewrite the callbacks and
 * openSerialPort(); nothing else changes.
 */

/* Required for clock_gettime, gmtime_r, nanosleep. */
#define _POSIX_C_SOURCE 200112L

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include "posix-shared.h"

/* The longest wait for the instrument's reply to a command. */
#define COMMAND_TIMEOUT_MSEC 10000

/* The longest wait for the serial port to accept data. */
#define WRITE_TIMEOUT_MSEC 4000

/* How many times to ask the instrument whether it is back, after a timeout. */
#define RESYNCHRONISE_ATTEMPTS 5

/* == The callbacks == */

/* The library hands back the pointer given to RBRGen4_open(): here, the serial
 * port. */
static int getSerialPort(const RBRGen4 *conn)
{
    return *(const int *) RBRGen4_getUserData(conn);
}

/* Read what the instrument has sent, up to `*size` bytes.
 *
 * When there is nothing, wait only a moment (openSerialPort() says how long)
 * and return success with a size of 0. libRBR then calls again, until its own
 * timeout has passed: that one can be changed for a slow command, with
 * RBRGen4_setCommandTimeout(). To return RBRGEN4_TIMEOUT here would end the
 * wait at once. */
static RBRGen4Error readCallback(const RBRGen4 *conn, void *data, int32_t *size)
{
    ssize_t count = read(getSerialPort(conn), data, *size);
    if (count < 0 && errno == EINTR) {
        /* A signal, such as Ctrl-C, is not a failure of the port. */
        count = 0;
    }
    if (count < 0) {
        return RBRGEN4_CALLBACK_ERROR;
    }
    *size = (int32_t) count;
    return RBRGEN4_SUCCESS;
}

/* Send all of `data` to the instrument. */
static RBRGen4Error writeCallback(const RBRGen4 *conn, const void *const data, int32_t size)
{
    const int fd = getSerialPort(conn);
    const uint8_t *next = data;
    while (size > 0) {
        /* Wait until the port can take more data. */
        fd_set writable;
        FD_ZERO(&writable);
        FD_SET(fd, &writable);
        struct timeval timeout = {
            .tv_sec = WRITE_TIMEOUT_MSEC / 1000,
            .tv_usec = (WRITE_TIMEOUT_MSEC % 1000) * 1000,
        };
        int ready = select(fd + 1, NULL, &writable, NULL, &timeout);
        if (ready < 0 && errno == EINTR) {
            continue;
        } else if (ready < 0) {
            return RBRGEN4_CALLBACK_ERROR;
        } else if (ready == 0) {
            return RBRGEN4_TIMEOUT;
        }

        ssize_t count = write(fd, next, size);
        if (count < 0 && errno == EINTR) {
            continue;
        } else if (count <= 0) {
            return RBRGEN4_CALLBACK_ERROR;
        }
        next += count;
        size -= (int32_t) count;
    }
    return RBRGEN4_SUCCESS;
}

/* Milliseconds from any starting point. The clock must never step back, so not
 * the time of day. */
static RBRGen4Error timeCallback(const RBRGen4 *conn, RBRGen4DateTime *time)
{
    (void) conn;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    /* The cast matters where time_t has 32 bits: without it, the product
     * overflows after 25 days. */
    *time = ((int64_t) now.tv_sec * 1000) + (now.tv_nsec / 1000000);
    return RBRGEN4_SUCCESS;
}

/* Wait `time` milliseconds, which the library does while the instrument wakes. */
static RBRGen4Error sleepCallback(const RBRGen4 *conn, RBRGen4DateTime time)
{
    (void) conn;
    struct timespec duration = {
        .tv_sec = time / 1000,
        .tv_nsec = (time % 1000) * 1000000,
    };
    /* After a signal, sleep for what remains. */
    while (nanosleep(&duration, &duration) < 0 && errno == EINTR) {
    }
    return RBRGEN4_SUCCESS;
}

/* == Opening and closing == */

/* Open a serial port in raw mode. */
static int openSerialPort(const char *devicePath)
{
/* POSIX names no rate above 38400 baud, and macOS hides the higher ones from a
 * program which defines _POSIX_C_SOURCE. There, the constant is the rate. */
#ifndef B115200
#define B115200 115200
#endif
    int fd = open(devicePath, O_RDWR | O_NOCTTY);
    if (fd < 0) {
        return -1;
    }

    struct termios settings;
    memset(&settings, 0, sizeof(settings));
    settings.c_cflag = CS8 | CLOCAL | CREAD;
    /* read() returns as soon as there is data, or without any after VTIME
     * tenths of a second. */
    settings.c_cc[VMIN] = 0;
    settings.c_cc[VTIME] = 1;
    /* The instrument's default rate. Change it if yours is configured for
     * another; over USB, any rate works. */
    cfsetospeed(&settings, B115200);
    /* 0 means the same rate as the output. */
    cfsetispeed(&settings, B0);
    if (tcsetattr(fd, TCSANOW, &settings) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

RBRGen4Error openInstrument(Instrument *instrument, const char *devicePath)
{
    return openStreamingInstrument(instrument, devicePath, NULL, NULL);
}

RBRGen4Error openStreamingInstrument(Instrument *instrument, const char *devicePath,
                                     RBRGen4SampleCallback onSample, RBRGen4Sample *sampleBuffer)
{
    fprintf(stderr, "Using %s v%s.\n", RBRGEN4_LIB_NAME, RBRGEN4_LIB_VERSION);

    instrument->fd = openSerialPort(devicePath);
    if (instrument->fd < 0) {
        fprintf(stderr, "Failed to open %s: %s\n", devicePath, strerror(errno));
        return RBRGEN4_CALLBACK_ERROR;
    }

    const RBRGen4Environment environment = {
        .read = readCallback,
        .write = writeCallback,
        .time = timeCallback,
        .sleep = sleepCallback,
        /* Both are NULL in a program which receives no streamed samples. */
        .sample = onSample,
        .sampleBuffer = sampleBuffer,
        .command = instrument->commandBuffer,
        .commandCapacity = sizeof(instrument->commandBuffer),
        .response = instrument->responseBuffer,
        .responseCapacity = sizeof(instrument->responseBuffer),
    };
    RBRGen4Error err =
        RBRGen4_open(&instrument->conn, &environment, COMMAND_TIMEOUT_MSEC, &instrument->fd);
    if (err) {
        printError(&instrument->conn, err, "open the instrument");
        if (err == RBRGEN4_UNSUPPORTED) {
            fprintf(stderr,
                    "Either nothing answered on %s, or it is not a Gen4 instrument: "
                    "posixMultiGen/posix-detect tells which.\n",
                    devicePath);
        }
        close(instrument->fd);
    }
    return err;
}

void closeInstrument(Instrument *instrument)
{
    RBRGen4_close(&instrument->conn);
    close(instrument->fd);
}

/* == Errors == */

RBRGen4Error printError(const RBRGen4 *conn, RBRGen4Error err, const char *action)
{
    fprintf(stderr, "Failed to %s: %s\n", action, RBRGen4Error_name(err));
    if (err == RBRGEN4_HARDWARE_ERROR) {
        /* The instrument refused, and says why. A warning has a number only. */
        const RBRGen4HardwareError number = RBRGen4_getLastHardwareError(conn);
        const char *message = RBRGen4_getLastHardwareErrorMessage(conn);
        fprintf(stderr,
                "The instrument says: %s (%d)\n",
                message != NULL ? message : RBRGen4HardwareError_name(number),
                (int) number);
    }
    return err;
}

/* == Steps several examples share == */

RBRGen4Error requireApiVersion(const RBRGen4 *conn)
{
    /* RBRGen4_open() has read it already. */
    const char *version = conn->id.apiVersion;
    int major = 0;
    int minor = 0;
    sscanf(version, "%d.%d", &major, &minor);
    if (major == 3 && minor >= 2) {
        return RBRGEN4_SUCCESS;
    }
    fprintf(
        stderr,
        "This example needs an instrument with command API 3.2 or later, and this one reports %s. "
        "Nothing was changed on it.\n",
        version[0] != '\0' ? version : "none");
    return RBRGEN4_UNSUPPORTED;
}

RBRGen4Error requireDisabled(RBRGen4 *conn)
{
    RBRGen4Deployment deployment;
    RBRGen4Error err = RBRGen4_getDeployment(conn, &deployment);
    if (err) {
        return printError(conn, err, "read the deployment status");
    }
    if (deployment.status != RBRGEN4_DEPLOYMENT_STATUS_INACTIVE) {
        fprintf(
            stderr,
            "A deployment is %s: run posix-disable first. Nothing was changed on the instrument.\n",
            RBRGen4DeploymentStatus_name(deployment.status));
        return RBRGEN4_UNSUPPORTED;
    }
    return RBRGEN4_SUCCESS;
}

RBRGen4Error disableInstrument(RBRGen4 *conn)
{
    RBRGen4InstrumentState state;
    RBRGen4Error err = RBRGen4_disable(conn, &state);
    /* An instrument which is already disabled answers with a warning. */
    if (err == RBRGEN4_HARDWARE_ERROR &&
        RBRGen4_getLastHardwareError(conn) ==
            RBRGEN4_HARDWARE_ERROR_INSTRUMENT_STATE_IS_ALREADY_DISABLED) {
        return RBRGEN4_SUCCESS;
    }
    if (err) {
        return printError(conn, err, "disable the instrument");
    }
    return RBRGEN4_SUCCESS;
}

RBRGen4Error resynchronise(RBRGen4 *conn)
{
    RBRGen4Id4 id;
    RBRGen4Error err = RBRGEN4_TIMEOUT;
    for (int i = 0; i < RESYNCHRONISE_ATTEMPTS && err; i++) {
        err = RBRGen4_getId4(conn, &id);
    }
    if (err) {
        return printError(conn, err, "reach the instrument again");
    }
    return RBRGEN4_SUCCESS;
}

/* == Printing samples == */

void printSampleHeader(const RBRGen4OutputFormat *format, RBRGen4ChannelReference channels[],
                       int32_t channelCount)
{
    if (format->scheduleLabel) {
        printf("schedule, ");
    }
    if (format->dateTime) {
        printf("timestamp, ");
    }
    for (int32_t i = 0; i < channelCount; i++) {
        printf("%s%s", i > 0 ? ", " : "", channels[i]);
    }
    printf("\n");
}

static void printTimestamp(RBRGen4DateTime timestamp)
{
    /* Some sensors have no calendar, and stream the milliseconds since the
     * deployment started. */
    if (timestamp < RBRGEN4_DATETIME_MIN) {
        printf("%" PRId64, timestamp);
        return;
    }

    const time_t seconds = (time_t) (timestamp / 1000);
    struct tm utc;
    char text[32];
    gmtime_r(&seconds, &utc);
    strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", &utc);
    printf("%s.%03" PRId64, text, timestamp % 1000);
}

void printSample(const RBRGen4OutputFormat *format, const RBRGen4Sample *sample)
{
    if (format->scheduleLabel) {
        printf("%s, ", sample->scheduleLabel);
    }
    if (format->dateTime) {
        printTimestamp(sample->timestamp);
        printf(", ");
    }
    for (int32_t i = 0; i < sample->channelCount; i++) {
        const double reading = sample->readings[i];
        printf("%s", i > 0 ? ", " : "");
        /* A channel which could not be read has an error code in place of a
         * value. */
        if (RBRGen4Reading_isError(reading)) {
            printf("error %d", (int) RBRGen4Reading_getError(reading));
        } else {
            printf("%f", reading);
        }
    }
    printf("\n");
}
