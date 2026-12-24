/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-shared.h
 *
 * \brief Shared functions used by the libRBR POSIX examples.
 */

#ifndef LIBRBR_POSIXGEN4_POSIX_SHARED_H
#define LIBRBR_POSIXGEN4_POSIX_SHARED_H

#ifdef __cplusplus
extern "C" {
#endif

#include "../../include/RBRGen4.h"

#define INSTRUMENT_CHARACTER_TIMEOUT_MSEC 4000
#define INSTRUMENT_COMMAND_TIMEOUT_MSEC   10000

int openSerialFd(char *devicePath);

/**
 * \brief Callback to get the current time.
 * \see RBRGen4Environment
 * \see RBRGen4TimeCallback
 */
RBRGen4Error instrumentTime(const RBRGen4 *conn, RBRGen4DateTime *time);

/**
 * \brief Callback to run when the instrument goes to sleep.
 * \see RBRGen4Environment
 * \see RBRGen4TimeCallback
 */
RBRGen4Error instrumentSleep(const RBRGen4 *conn, RBRGen4DateTime time);

/**
 * \brief Callback to read from the instrument.
 * \see RBRGen4Environment
 * \see RBRGen4ReadCallback
 */
RBRGen4Error instrumentRead(const RBRGen4 *conn, void *data, int32_t *size);

/**
 * \brief Callback to write to the instrument.
 * \see RBRGen4Environment
 * \see RBRGen4WriteCallback
 */
RBRGen4Error instrumentWrite(const RBRGen4 *conn, const void *const data, int32_t size);

/**
 * \brief Check that the instrument speaks Gen4 API 3.x, which libRBR 3.0 needs.
 *
 * libRBR itself does not check the API version. An example which disables
 * the instrument or deletes anything calls this first: on an instrument with
 * an older API, it would otherwise stop a deployment and delete its datasets
 * before its first API 3.x command failed. Reads the `id4` reply which
 * RBRGen4_open() cached, so no command is sent; prints why to stderr when the
 * API is not 3.x.
 *
 * \param [in] conn the open instrument connection
 * \param [in] programName the name to print the message under
 * \return #RBRGEN4_SUCCESS when the instrument reports API 3.x
 * \return #RBRGEN4_UNSUPPORTED otherwise
 */
RBRGen4Error requireApiVersion3(const RBRGen4 *conn, const char *programName);

#ifdef __cplusplus
}
#endif

#endif /* LIBRBR_POSIXGEN4_POSIX_SHARED_H */
