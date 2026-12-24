/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file RBRGen4Realtime.c
 *
 * \brief Library implementation.
 */

/* Required for snprintf. */
#include <stdio.h>
/* Required for strcmp. */
#include <string.h>

#include "RBRGen4.h"
#include "RBRGen4Internal.h"
#include "RBRGen4Realtime.h"

/**
 * \brief The bits of an error reading of code 0: a negative, quiet NaN.
 *
 * An error is the float32 value the instrument stores (0xFFC00000 with the
 * code in its low bits) converted to double, which moves the code 29 bits up.
 */
#define READING_ERROR             UINT64_C(0xFFF8000000000000)
/** \brief How far up the code is in the bits of an error reading. */
#define READING_ERROR_CODE_OFFSET 29
/** \brief The bits a float32 NaN has for the code: all but the quiet bit,
 * which does not identify an error. */
#define READING_ERROR_CODE_MASK   UINT32_C(0x003FFFFF)
/** \brief The bits of the negative infinity: those of every negative NaN,
 * and of nothing else, are above. */
#define READING_NEGATIVE_INFINITY UINT64_C(0xFFF0000000000000)

/** \brief The schedule label reported with a polled (as opposed to
 * streamed) sample. */
#define RBRGEN4_POLL_SCHEDULE_LABEL "polling"

/** \brief The bits of a reading. */
static inline uint64_t RBRGen4Reading_bits(double reading)
{
    union {
        double reading;
        uint64_t raw;
    } alias;
    alias.reading = reading;

    return alias.raw;
}

bool RBRGen4Reading_isError(double reading)
{
    return RBRGen4Reading_bits(reading) > READING_NEGATIVE_INFINITY;
}

RBRGen4ReadingError RBRGen4Reading_getError(double reading)
{
    if (!RBRGen4Reading_isError(reading)) {
        return 0;
    }

    uint32_t code = (uint32_t) (RBRGen4Reading_bits(reading) >> READING_ERROR_CODE_OFFSET) &
                    READING_ERROR_CODE_MASK;
    /* The enum may be a single byte (-fshort-enums), and a code cut to fit it
     * would read as another error. */
    return code <= UINT8_MAX ? (RBRGen4ReadingError) code : RBRGEN4_UNKNOWN_READING_ERROR;
}

double RBRGen4Reading_setError(RBRGen4ReadingError error)
{
    union {
        double reading;
        uint64_t raw;
    } alias;
    alias.raw = READING_ERROR | ((uint64_t) ((uint32_t) error & READING_ERROR_CODE_MASK)
                                 << READING_ERROR_CODE_OFFSET);

    return alias.reading;
}

RBRGen4Error RBRGen4_readSample(RBRGen4 *conn)
{
    if (conn->environment.sample == NULL) {
        return RBRGEN4_MISSING_CALLBACK;
    }

    /* Taken once, so that the timeout bounds the whole call, however many
     * lines are skipped. A busy indicator line restarts it, as for any wait. */
    RBRGen4DateTime start;
    RBR_TRY(conn->environment.time(conn, &start));

    RBRGen4Error err;
    /* RBRGen4_readResponse() returns #RBRGEN4_SAMPLE when a sample
     * is read to the given sample pointer; a return of #RBRGEN4_SUCCESS
     * means that it found some other command response instead, so we'll loop
     * until we get a “failure” value (which we hope is SAMPLE). */
    do {
        err = RBRGen4_readResponse(conn, true, NULL, &start, conn->commandTimeout);
    } while (err == RBRGEN4_SUCCESS);
    /* SAMPLE is what we were hoping for, so we'll translate to SUCCESS. Any
     * other errors can really be errors. */
    if (err == RBRGEN4_SAMPLE) {
        err = RBRGEN4_SUCCESS;
    }

    return err;
}

/**
 * \brief Copy a sample into another with its own readings storage.
 *
 * Readings which do not fit the destination are dropped and flagged. The
 * destination keeps its own storage and reserved fields
 * (RBRGen4Sample.dataTypes, RBRGen4Sample.bytes, RBRGen4Sample.bytesSize),
 * which are the caller's; its byte count is 0.
 */
static void RBRGen4Sample_copy(RBRGen4Sample *to, const RBRGen4Sample *from)
{
    to->timestamp = from->timestamp;
    memcpy(to->scheduleLabel, from->scheduleLabel, sizeof(to->scheduleLabel));
    to->channelCount = from->channelCount < to->size ? from->channelCount : to->size;
    to->readingsDropped = from->readingsDropped || to->channelCount < from->channelCount;
    memcpy(to->readings, from->readings, (size_t) to->channelCount * sizeof(*to->readings));
    memset(to->readings + to->channelCount,
           0,
           (size_t) (to->size - to->channelCount) * sizeof(*to->readings));
    to->bytesLen = 0;
}

/**
 * \brief Start, in RBRGen4Environment.command, a command which acts on every
 * channel or on those of one list: `<command>`, or
 * `<command> <parameter>=<list>`.
 *
 * Such a command has no equivalent of the `none` an empty list is otherwise
 * sent as, so an empty list is refused.
 *
 * \param [in] conn the instrument connection
 * \param [in] command the command word
 * \param [in] parameter the list parameter, or `NULL` to name no list
 * \param [in] entries the list's array
 * \param [in] entrySize the size of one entry of \a entries
 * \param [in] len the number of entries used
 * \param [in] size the number of entries \a entries holds
 * \return #RBRGEN4_SUCCESS when the command is started
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the list is empty or invalid
 */
static RBRGen4Error RBRGen4_beginChannelCommand(RBRGen4 *conn, const char *command,
                                                const char *parameter, const char *entries,
                                                int32_t entrySize, int32_t len, int32_t size)
{
    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn, "%s", command));
    if (parameter == NULL) {
        return RBRGEN4_SUCCESS;
    }

    if (len == 0) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }
    RBR_TRY(RBRGen4_appendCommand(conn, " %s=", parameter));
    return RBRGen4_appendList(conn, entries, entrySize, len, size);
}

/**
 * \brief Send a poll command and read the resulting sample.
 *
 * The implementation shared by RBRGen4_poll(), RBRGen4_pollChannels() and
 * RBRGen4_pollGroups().
 *
 * \param [in] conn the instrument connection
 * \param [in] requireLabel whether to require and wait for a sample labelled
 *                          #RBRGEN4_POLL_SCHEDULE_LABEL
 * \param [in] parameter the list parameter, or `NULL` to poll every channel
 * \param [in] entries the list's array
 * \param [in] entrySize the size of one entry of \a entries
 * \param [in] len the number of entries used
 * \param [in] size the number of entries \a entries holds
 * \param [in,out] sample the polled sample; RBRGen4Sample.readings and RBRGen4Sample.size must be
 *                        set by the caller
 * \return #RBRGEN4_SUCCESS when the sample is polled
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \return #RBRGEN4_TRUNCATED when \a sample cannot hold every reading
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a sample has no readings storage, or the list is
 *         empty or invalid
 * \return #RBRGEN4_UNSUPPORTED when \a requireLabel is true but the output format has no schedule
 *         label
 */
static RBRGen4Error RBRGen4_sendPoll(RBRGen4 *conn, bool requireLabel, const char *parameter,
                                     const char *entries, int32_t entrySize, int32_t len,
                                     int32_t size, RBRGen4Sample *sample)
{
    if (sample->readings == NULL || sample->size <= 0) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }
    if (requireLabel && !conn->outputFormat.scheduleLabel) {
        return RBRGEN4_UNSUPPORTED;
    }

    RBR_TRY(RBRGen4_beginChannelCommand(conn, "poll", parameter, entries, entrySize, len, size));
    RBR_TRY(RBRGen4_appendCommand(conn, RBRGEN4_SEND_COMMAND_TERMINATOR));

    RBRGen4DateTime start;
    RBR_TRY(conn->environment.time(conn, &start));

    RBR_TRY(RBRGen4_sendBuffer(conn));

    RBRGen4Error err;
    /* RBRGen4_readResponse() returns #RBRGEN4_SAMPLE when
     * a sample is read to the given sample pointer; a return of
     * #RBRGEN4_SUCCESS means that it found some other command
     * response instead, so we'll loop until we get a “failure” value (which
     * we hope is SAMPLE). */
    /* Streamed samples met while waiting are forwarded to the sample
     * callback. Parse into whichever of the two samples has the larger
     * readings storage, then copy into the other, so that neither loses
     * readings the other had room for. */
    RBRGen4Sample *callbackSample = conn->environment.sampleBuffer;
    RBRGen4Sample *target = sample;
    if (conn->environment.sample != NULL && callbackSample->size > sample->size) {
        target = callbackSample;
    }
    do {
        err = RBRGen4_readResponse(conn, true, target, &start, conn->pollTimeout);
        if (err != RBRGEN4_SAMPLE) {
            continue;
        }
        if (requireLabel && 0 != strcmp(target->scheduleLabel, RBRGEN4_POLL_SCHEDULE_LABEL)) {
            /* This is a streamed sample, not the polled one we're waiting
             * for. Forward it to the sample callback, if any, and keep
             * looking. */
            if (conn->environment.sample != NULL) {
                if (target != callbackSample) {
                    RBRGen4Sample_copy(callbackSample, target);
                }
                RBR_TRY(conn->environment.sample(conn, callbackSample));
            }
            err = RBRGEN4_SUCCESS;
        } else if (target != sample) {
            RBRGen4Sample_copy(sample, target);
        }
    } while (err == RBRGEN4_SUCCESS);
    /* SAMPLE is what we were hoping for, so we'll translate to SUCCESS, or to
     * TRUNCATED when the caller's storage did not hold it all. Any other
     * errors can really be errors. */
    if (err == RBRGEN4_SAMPLE) {
        err = sample->readingsDropped ? RBRGEN4_TRUNCATED : RBRGEN4_SUCCESS;
    }

    return err;
}

RBRGen4Error RBRGen4_poll(RBRGen4 *conn, bool requireLabel, RBRGen4Sample *sample)
{
    return RBRGen4_sendPoll(conn, requireLabel, NULL, NULL, 0, 0, 0, sample);
}

RBRGen4Error RBRGen4_pollChannels(RBRGen4 *conn, bool requireLabel,
                                  const RBRGen4ChannelReferenceList *channelList,
                                  RBRGen4Sample *sample)
{
    if (channelList == NULL) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    return RBRGen4_sendPoll(conn,
                            requireLabel,
                            "channellist",
                            (const char *) channelList->references,
                            (int32_t) sizeof(*channelList->references),
                            channelList->len,
                            channelList->size,
                            sample);
}

RBRGen4Error RBRGen4_pollGroups(RBRGen4 *conn, bool requireLabel, const RBRGen4LabelList *groupList,
                                RBRGen4Sample *sample)
{
    if (groupList == NULL) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    return RBRGen4_sendPoll(conn,
                            requireLabel,
                            "grouplist",
                            (const char *) groupList->labels,
                            (int32_t) sizeof(*groupList->labels),
                            groupList->len,
                            groupList->size,
                            sample);
}

/**
 * \brief Send a warmup command and await its echo.
 *
 * The implementation shared by RBRGen4_warmup(), RBRGen4_warmupChannels() and
 * RBRGen4_warmupGroups(). The reply echoes the command's path, `warmup`, with
 * or without the list, and is awaited as any other command's but for
 * RBRGen4.pollTimeout: it comes once the channels have settled, as a polled
 * sample does.
 *
 * \param [in] conn the instrument connection
 * \param [in] parameter the list parameter, or `NULL` to ready every channel
 * \param [in] entries the list's array
 * \param [in] entrySize the size of one entry of \a entries
 * \param [in] len the number of entries used
 * \param [in] size the number of entries \a entries holds
 * \return as RBRGen4_warmupChannels()
 */
static RBRGen4Error RBRGen4_sendWarmup(RBRGen4 *conn, const char *parameter, const char *entries,
                                       int32_t entrySize, int32_t len, int32_t size)
{
    RBR_TRY(RBRGen4_beginChannelCommand(conn, "warmup", parameter, entries, entrySize, len, size));

    /* The instrument may leave the list, which it cannot read back, out of
     * the reply: only the path tells a warmup's reply. */
    return RBRGen4_converseBufferWithin(conn, conn->pollTimeout);
}

RBRGen4Error RBRGen4_warmup(RBRGen4 *conn)
{
    return RBRGen4_sendWarmup(conn, NULL, NULL, 0, 0, 0);
}

RBRGen4Error RBRGen4_warmupChannels(RBRGen4 *conn, const RBRGen4ChannelReferenceList *channelList)
{
    if (channelList == NULL) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    return RBRGen4_sendWarmup(conn,
                              "channellist",
                              (const char *) channelList->references,
                              (int32_t) sizeof(*channelList->references),
                              channelList->len,
                              channelList->size);
}

RBRGen4Error RBRGen4_warmupGroups(RBRGen4 *conn, const RBRGen4LabelList *groupList)
{
    if (groupList == NULL) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    return RBRGen4_sendWarmup(conn,
                              "grouplist",
                              (const char *) groupList->labels,
                              (int32_t) sizeof(*groupList->labels),
                              groupList->len,
                              groupList->size);
}
