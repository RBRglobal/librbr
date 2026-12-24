/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-shared.h
 *
 * \brief What every Gen4 POSIX example needs: a connection to the instrument,
 * and a uniform way to report errors.
 *
 * To learn how libRBR reaches an instrument, or to port it to another
 * platform, read posix-shared.c from the top.
 */

#ifndef LIBRBR_POSIXGEN4_POSIX_SHARED_H
#define LIBRBR_POSIXGEN4_POSIX_SHARED_H

#ifdef __cplusplus
extern "C" {
#endif

#include "RBRGen4.h"
#include "RBRGen4Commands.h"

/**
 * \brief An open instrument, and the memory its connection uses.
 *
 * libRBR allocates nothing: this structure must stay where it is, neither
 * moved nor copied, until closeInstrument().
 */
typedef struct Instrument {
    /** \brief The library's context: pass its address to every RBRGen4_...() function. */
    RBRGen4 conn;
    /** \brief The serial port, which the callbacks read and write. */
    int fd;
    uint8_t commandBuffer[RBRGEN4_COMMAND_BUFFER_DEFAULT];
    uint8_t responseBuffer[RBRGEN4_RESPONSE_BUFFER_DEFAULT];
} Instrument;

/**
 * \brief Open the serial port, then the instrument on it.
 *
 * Prints what went wrong when it fails; there is then nothing to close.
 */
RBRGen4Error openInstrument(Instrument *instrument, const char *devicePath);

/**
 * \brief Open an instrument as openInstrument() does, to receive the samples
 * it streams too.
 *
 * \param [out] instrument the instrument to open
 * \param [in] devicePath the serial port
 * \param [in] onSample called with each streamed sample
 * \param [in] sampleBuffer where the library puts a sample before it calls \a onSample
 */
RBRGen4Error openStreamingInstrument(Instrument *instrument, const char *devicePath,
                                     RBRGen4SampleCallback onSample, RBRGen4Sample *sampleBuffer);

/** \brief Close the instrument, then its serial port. */
void closeInstrument(Instrument *instrument);

/**
 * \brief Print "Failed to <action>" and why, to stderr.
 *
 * \return \a err, so that a function can end with `return printError(...);`
 */
RBRGen4Error printError(const RBRGen4 *conn, RBRGen4Error err, const char *action);

/**
 * \brief Check that the instrument speaks Gen4 command API 3.2, or a later 3.x,
 * which libRBR 3.0 needs.
 *
 * The library does not check. An example which changes anything on the
 * instrument calls this first: an older instrument would accept some commands
 * and refuse others, and be left half configured.
 *
 * \return #RBRGEN4_SUCCESS when it does, #RBRGEN4_UNSUPPORTED otherwise
 */
RBRGen4Error requireApiVersion(const RBRGen4 *conn);

/**
 * \brief Check that no deployment is running. If one is, say so and leave it
 * alone.
 */
RBRGen4Error requireDisabled(RBRGen4 *conn);

/** \brief Stop the deployment, if there is one. */
RBRGen4Error disableInstrument(RBRGen4 *conn);

/**
 * \brief After a timeout, wait until the instrument answers again.
 *
 * A reply which comes late could be taken for the reply to the next command.
 * So after RBRGEN4_TIMEOUT, call this before anything else. It asks the
 * instrument to identify itself until it does, a few times at most: by then,
 * the late reply has been read and dropped.
 *
 * \return #RBRGEN4_SUCCESS when the instrument answers; otherwise, take the link for lost
 */
RBRGen4Error resynchronise(RBRGen4 *conn);

/**
 * \brief Print the names of the columns printSample() prints.
 *
 * \param [in] format the instrument's output format, which decides what a sample carries
 * \param [in] channels the channels sampled, in order
 * \param [in] channelCount the number of channels
 */
void printSampleHeader(const RBRGen4OutputFormat *format, RBRGen4ChannelReference channels[],
                       int32_t channelCount);

/** \brief Print a polled or streamed sample on one line. */
void printSample(const RBRGen4OutputFormat *format, const RBRGen4Sample *sample);

#ifdef __cplusplus
}
#endif

#endif /* LIBRBR_POSIXGEN4_POSIX_SHARED_H */
