/*
 * Copyright (c) 2026 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-shared.c
 *
 * \brief Connecting to an instrument with either generation's API.
 *
 * Both generations read and write through the same few functions. The
 * callbacks which follow only translate their results into each API's types.
 */

/* Required for clock_gettime, nanosleep. */
#define _POSIX_C_SOURCE 200112L

#include <errno.h>
#include <fcntl.h>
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

/* How long to wait for the serial port to deliver data.
 *
 * The two libraries differ here. When there is nothing, a Gen4 callback returns
 * after a moment with a size of 0, and libRBR calls again until the command
 * timeout. A Gen3 callback must wait itself, then return RBRGEN3_TIMEOUT: a
 * Gen3 download would ask forever for data which never comes. */
#define GEN3_READ_WAIT_MSEC 4000
#define GEN4_READ_WAIT_MSEC 100

/* == The serial port and the clock == */

int openSerialPort(const char *devicePath)
{
/* POSIX names no rate above 38400 baud, and macOS hides the higher ones from a
 * program which defines _POSIX_C_SOURCE. There, the constant is the rate. */
#ifndef B115200
#define B115200 115200
#endif
    int fd = open(devicePath, O_RDWR | O_NOCTTY);
    if (fd < 0) {
        fprintf(stderr, "Failed to open %s: %s\n", devicePath, strerror(errno));
        return -1;
    }

    struct termios settings;
    memset(&settings, 0, sizeof(settings));
    settings.c_cflag = CS8 | CLOCAL | CREAD;
    /* read() returns at once, with or without data: readPort() does the
     * waiting. */
    settings.c_cc[VMIN] = 0;
    settings.c_cc[VTIME] = 0;
    /* The Gen4 default rate. Change it to match your instrument; over USB, any
     * rate works. */
    cfsetospeed(&settings, B115200);
    /* 0 means the same rate as the output. */
    cfsetispeed(&settings, B0);
    if (tcsetattr(fd, TCSANOW, &settings) < 0) {
        fprintf(stderr, "Failed to configure %s: %s\n", devicePath, strerror(errno));
        close(fd);
        return -1;
    }
    return fd;
}

typedef enum PortStatus {
    PORT_OK,
    PORT_TIMEOUT,
    PORT_ERROR,
} PortStatus;

/* Wait until the port can be read, or written. */
static PortStatus waitForPort(int fd, bool toWrite, int32_t waitMsec)
{
    int ready;
    do {
        fd_set ports;
        FD_ZERO(&ports);
        FD_SET(fd, &ports);
        struct timeval timeout = {
            .tv_sec = waitMsec / 1000,
            .tv_usec = (waitMsec % 1000) * 1000,
        };
        ready = select(fd + 1, toWrite ? NULL : &ports, toWrite ? &ports : NULL, NULL, &timeout);
        /* A signal is not a failure of the port. */
    } while (ready < 0 && errno == EINTR);

    if (ready < 0) {
        return PORT_ERROR;
    }
    return ready == 0 ? PORT_TIMEOUT : PORT_OK;
}

/* Read up to `*size` bytes, and set `*size` to how many there were. */
static PortStatus readPort(int fd, void *data, int32_t *size, int32_t waitMsec)
{
    PortStatus status = waitForPort(fd, false, waitMsec);
    if (status != PORT_OK) {
        return status;
    }
    ssize_t count = read(fd, data, *size);
    if (count <= 0) {
        /* Ready, and yet nothing to read: the port has gone. */
        return PORT_ERROR;
    }
    *size = (int32_t) count;
    return PORT_OK;
}

/* Write all of `data`. */
static PortStatus writePort(int fd, const void *data, int32_t size)
{
    const uint8_t *next = data;
    while (size > 0) {
        PortStatus status = waitForPort(fd, true, WRITE_TIMEOUT_MSEC);
        if (status != PORT_OK) {
            return status;
        }

        ssize_t count = write(fd, next, size);
        if (count < 0 && errno == EINTR) {
            continue;
        } else if (count <= 0) {
            return PORT_ERROR;
        }
        next += count;
        size -= (int32_t) count;
    }
    return PORT_OK;
}

static int64_t nowMsec(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    /* The cast matters where time_t has 32 bits: without it, the product
     * overflows after 25 days. */
    return ((int64_t) now.tv_sec * 1000) + (now.tv_nsec / 1000000);
}

static void sleepMsec(int64_t msec)
{
    struct timespec duration = {
        .tv_sec = msec / 1000,
        .tv_nsec = (msec % 1000) * 1000000,
    };
    /* After a signal, sleep for what remains. */
    while (nanosleep(&duration, &duration) < 0 && errno == EINTR) {
    }
}

/* == Gen3 == */

static RBRGen3Error toGen3Error(PortStatus status)
{
    switch (status) {
    case PORT_OK:
        return RBRGEN3_SUCCESS;
    case PORT_TIMEOUT:
        return RBRGEN3_TIMEOUT;
    default:
        return RBRGEN3_CALLBACK_ERROR;
    }
}

static RBRGen3Error readGen3(const RBRGen3 *conn, void *data, int32_t *size)
{
    const int fd = *(int *) RBRGen3_getUserData(conn);
    return toGen3Error(readPort(fd, data, size, GEN3_READ_WAIT_MSEC));
}

static RBRGen3Error writeGen3(const RBRGen3 *conn, const void *const data, int32_t size)
{
    return toGen3Error(writePort(*(int *) RBRGen3_getUserData(conn), data, size));
}

static RBRGen3Error timeGen3(const RBRGen3 *conn, RBRGen3DateTime *time)
{
    (void) conn;
    *time = nowMsec();
    return RBRGEN3_SUCCESS;
}

static RBRGen3Error sleepGen3(const RBRGen3 *conn, RBRGen3DateTime time)
{
    (void) conn;
    sleepMsec(time);
    return RBRGEN3_SUCCESS;
}

RBRGen3Error openGen3(RBRGen3 *conn, int *fd, Buffers *buffers)
{
    const RBRGen3Environment environment = {
        .read = readGen3,
        .write = writeGen3,
        .time = timeGen3,
        .sleep = sleepGen3,
        .command = buffers->command,
        .commandCapacity = sizeof(buffers->command),
        .response = buffers->response,
        .responseCapacity = sizeof(buffers->response),
    };
    return RBRGen3_open(conn, &environment, COMMAND_TIMEOUT_MSEC, fd);
}

void printGen3Error(const RBRGen3 *conn, RBRGen3Error err, const char *action)
{
    fprintf(stderr, "Failed to %s: %s\n", action, RBRGen3Error_name(err));
    if (err == RBRGEN3_HARDWARE_ERROR) {
        const RBRGen3HardwareError number = RBRGen3_getLastHardwareError(conn);
        const char *message = RBRGen3_getLastHardwareErrorMessage(conn);
        fprintf(stderr,
                "The instrument says: %s (%d)\n",
                message != NULL ? message : RBRGen3HardwareError_name(number),
                (int) number);
    }
}

/* == Gen4 == */

static RBRGen4Error toGen4Error(PortStatus status)
{
    switch (status) {
    case PORT_OK:
        return RBRGEN4_SUCCESS;
    case PORT_TIMEOUT:
        return RBRGEN4_TIMEOUT;
    default:
        return RBRGEN4_CALLBACK_ERROR;
    }
}

static RBRGen4Error readGen4(const RBRGen4 *conn, void *data, int32_t *size)
{
    const int fd = *(int *) RBRGen4_getUserData(conn);
    PortStatus status = readPort(fd, data, size, GEN4_READ_WAIT_MSEC);
    if (status == PORT_TIMEOUT) {
        *size = 0;
        return RBRGEN4_SUCCESS;
    }
    return toGen4Error(status);
}

static RBRGen4Error writeGen4(const RBRGen4 *conn, const void *const data, int32_t size)
{
    return toGen4Error(writePort(*(int *) RBRGen4_getUserData(conn), data, size));
}

static RBRGen4Error timeGen4(const RBRGen4 *conn, RBRGen4DateTime *time)
{
    (void) conn;
    *time = nowMsec();
    return RBRGEN4_SUCCESS;
}

static RBRGen4Error sleepGen4(const RBRGen4 *conn, RBRGen4DateTime time)
{
    (void) conn;
    sleepMsec(time);
    return RBRGEN4_SUCCESS;
}

RBRGen4Error openGen4(RBRGen4 *conn, int *fd, Buffers *buffers)
{
    const RBRGen4Environment environment = {
        .read = readGen4,
        .write = writeGen4,
        .time = timeGen4,
        .sleep = sleepGen4,
        .command = buffers->command,
        .commandCapacity = sizeof(buffers->command),
        .response = buffers->response,
        .responseCapacity = sizeof(buffers->response),
    };
    return RBRGen4_open(conn, &environment, COMMAND_TIMEOUT_MSEC, fd);
}

void printGen4Error(const RBRGen4 *conn, RBRGen4Error err, const char *action)
{
    fprintf(stderr, "Failed to %s: %s\n", action, RBRGen4Error_name(err));
    if (err == RBRGEN4_HARDWARE_ERROR) {
        const RBRGen4HardwareError number = RBRGen4_getLastHardwareError(conn);
        const char *message = RBRGen4_getLastHardwareErrorMessage(conn);
        fprintf(stderr,
                "The instrument says: %s (%d)\n",
                message != NULL ? message : RBRGen4HardwareError_name(number),
                (int) number);
    }
}
