/*
 * Copyright (c) 2026 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-configure.h
 *
 * \brief What the examples which enable a deployment share: preparing the
 * instrument, and building a configuration.
 *
 * A deployment runs one configuration, which is built from the bottom up:
 *
 *     group          which channels to measure
 *     sub-schedule   when to measure
 *     schedule       measures its groups when its sub-schedules say, and streams
 *                    or stores the samples
 *     configuration  the schedules to run together
 *
 * Each create...() function makes one of these on the instrument and fills it
 * in. On failure, each function here prints why and returns the error.
 */

#ifndef LIBRBR_POSIXGEN4_POSIX_CONFIGURE_H
#define LIBRBR_POSIXGEN4_POSIX_CONFIGURE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "RBRGen4.h"
#include "RBRGen4Commands.h"

/** \brief Print an error as printError() does: "Failed to <verb> <label>". */
RBRGen4Error printObjectError(const RBRGen4 *conn, RBRGen4Error err, const char *verb,
                              const char *label);

/**
 * \brief Read the arguments of an example which needs an empty instrument:
 * `<device> [--erase]`.
 *
 * \param [in] argc from main()
 * \param [in] argv from main()
 * \param [out] erase whether --erase was given
 * \return whether the arguments are right; prints the usage when they are not
 */
bool readArguments(int argc, char *argv[], bool *erase);

/**
 * \brief Check, before anything is changed, that a deployment can work: the
 * instrument speaks the right API, has these channels, and its clock shows this
 * computer's UTC time.
 */
RBRGen4Error checkInstrument(RBRGen4 *conn, RBRGen4ChannelReference channels[],
                             int32_t channelCount);

/** \brief Check that the instrument has these channels. */
RBRGen4Error requireChannels(RBRGen4 *conn, RBRGen4ChannelReference channels[],
                             int32_t channelCount);

/**
 * \brief Check that the instrument holds no recorded data and no
 * configuration, and say what it holds otherwise.
 */
RBRGen4Error requireEmpty(RBRGen4 *conn);

/**
 * \brief Stop any deployment, then delete every dataset (all the recorded
 * data), configuration, schedule, sub-schedule and group.
 */
RBRGen4Error eraseInstrument(RBRGen4 *conn);

/** \brief Create a group of channels. */
RBRGen4Error createGroup(RBRGen4 *conn, const char *label, RBRGen4ChannelReference channels[],
                         int32_t channelCount);

/**
 * \brief Create a sub-schedule which measures every \a period milliseconds,
 * from the start of the deployment to its end.
 */
RBRGen4Error createContinuousSubschedule(RBRGen4 *conn, const char *label, RBRGen4Period period);

/**
 * \brief Create a schedule which measures one group as one sub-schedule says.
 *
 * \param [in] conn the instrument
 * \param [in] label the schedule's label
 * \param [in] groupLabel what to measure
 * \param [in] subscheduleLabel when to measure
 * \param [in] stream the link to stream the samples over, if any
 * \param [in] storage whether to store the samples; ignored by an instrument which cannot
 */
RBRGen4Error createSchedule(RBRGen4 *conn, const char *label, const char *groupLabel,
                            const char *subscheduleLabel, RBRGen4ScheduleStream stream,
                            RBRGen4ScheduleStorage storage);

/** \brief Create a configuration which runs one schedule. */
RBRGen4Error createConfig(RBRGen4 *conn, const char *label, const char *scheduleLabel);

/** \brief Set the channels of a group which exists already. */
RBRGen4Error setGroup(RBRGen4 *conn, const char *label, RBRGen4ChannelReference channels[],
                      int32_t channelCount);

/** \brief Set the schedules of a configuration which exists already. */
RBRGen4Error setConfig(RBRGen4 *conn, const char *label, RBRGen4Label schedules[],
                       int32_t scheduleCount);

/** \brief Have the next deployment start sampling as soon as it is enabled. */
RBRGen4Error startWhenEnabled(RBRGen4 *conn);

/**
 * \brief Check, without starting anything, that a configuration can be enabled.
 *
 * \param [in] conn the instrument
 * \param [in] configLabel the configuration to check
 * \param [in] datasetLabel the label its dataset would get
 */
RBRGen4Error verifyConfiguration(RBRGen4 *conn, const char *configLabel, const char *datasetLabel);

/**
 * \brief Start a deployment.
 *
 * \param [in] conn the instrument
 * \param [in] configLabel the configuration to run
 * \param [in] datasetLabel a label for the data it records, which no dataset
 *             on the instrument has yet; ignored by an instrument which stores nothing
 */
RBRGen4Error enableInstrument(RBRGen4 *conn, const char *configLabel, const char *datasetLabel);

#ifdef __cplusplus
}
#endif

#endif /* LIBRBR_POSIXGEN4_POSIX_CONFIGURE_H */
