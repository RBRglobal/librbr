/*
 * Copyright (c) 2026 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-shared.h
 *
 * \brief Connecting to an instrument with either generation's API.
 *
 * Each function has a Gen3 and a Gen4 version, because each API has types of
 * its own. For a walk through the callbacks and buffers of one API, see
 * posixGen4/posix-shared.c.
 */

#ifndef LIBRBR_POSIXMULTIGEN_POSIX_SHARED_H
#define LIBRBR_POSIXMULTIGEN_POSIX_SHARED_H

#ifdef __cplusplus
extern "C" {
#endif

#include "RBRGen3.h"
#include "RBRGen3Commands.h"
#include "RBRGen4.h"
#include "RBRGen4Commands.h"

#define MAX(a, b) ((a) > (b) ? (a) : (b))

/** \brief A command and a response buffer, large enough for either generation. */
typedef struct Buffers {
    uint8_t command[MAX(RBRGEN3_COMMAND_BUFFER_DEFAULT, RBRGEN4_COMMAND_BUFFER_DEFAULT)];
    uint8_t response[MAX(RBRGEN3_RESPONSE_BUFFER_DEFAULT, RBRGEN4_RESPONSE_BUFFER_DEFAULT)];
} Buffers;

/**
 * \brief Open a serial port, and print why if it fails.
 *
 * \return the port's file descriptor, or -1
 */
int openSerialPort(const char *devicePath);

/**
 * \brief Open the instrument on a serial port with the Gen3 API.
 *
 * \a fd and \a buffers are used until RBRGen3_close().
 *
 * \return what RBRGen3_open() does; prints nothing
 */
RBRGen3Error openGen3(RBRGen3 *conn, int *fd, Buffers *buffers);

/** \brief Open the instrument on a serial port with the Gen4 API, as openGen3() does. */
RBRGen4Error openGen4(RBRGen4 *conn, int *fd, Buffers *buffers);

/** \brief Print "Failed to <action>" and why, to stderr. */
void printGen3Error(const RBRGen3 *conn, RBRGen3Error err, const char *action);

/** \brief Print "Failed to <action>" and why, to stderr. */
void printGen4Error(const RBRGen4 *conn, RBRGen4Error err, const char *action);

#ifdef __cplusplus
}
#endif

#endif /* LIBRBR_POSIXMULTIGEN_POSIX_SHARED_H */
