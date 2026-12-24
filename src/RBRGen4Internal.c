/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file RBRGen4Internal.c
 *
 * \brief Library implementation.
 */

/* Required for isspace. */
#include <ctype.h>
/* Required for localeconv. */
#include <locale.h>
/* Required for INFINITY, NAN, fabs, isinf, isnan, signbit. */
#include <math.h>
/* Required for vsnprintf, va_list, va_start, va_end. */
#include <stdarg.h>
/* Required for strtod, strtol, strtoll. */
#include <stdlib.h>
/* Required for memcmp, memcpy, memmove, memset, strcpy, strlen, strstr. */
#include <string.h>
/* Required for snprintf, sscanf. */
#include <stdio.h>
/* Required for gmtime, struct tm, mktime. */
#include <time.h>

#include "RBRGen4.h"
#include "RBRGen4Internal.h"
#include "RBRGen4Memory.h"
#include "RBRGen4Realtime.h"

/** \brief 10-second command timeout. */
#define COMMAND_TIMEOUT (10 * 1000)

/**
 * \brief The character sequence to send to wake the instrument.
 *
 * The command reference recommends a lone carriage return (`\r`).
 */
#define WAKE_COMMAND      RBRGEN4_SEND_COMMAND_TERMINATOR
/** \brief The length of the wake sequence. */
#define WAKE_COMMAND_LEN  RBRGEN4_SEND_COMMAND_TERMINATOR_LEN
/**
 * \brief How long to wait after the wake sequence.
 *
 * 50ms is far longer than it will take to generate any regular command, so
 * this should be enough margin for any transport which transmits based only on
 * idle time.
 */
#define WAKE_COMMAND_WAIT 50

#define COMMAND_PROMPT     "ready: "
#define COMMAND_PROMPT_LEN 7

/**
 * \brief The first character of a busy indicator line.
 *
 * While `settings busyindicator` is on, a command running longer than a
 * second is preceded by lines holding a period alone. No response or sample
 * starts with a period, so every line which does is skipped, whatever the
 * setting.
 */
#define BUSY_INDICATOR '.'

#define ARRAY_SEPARATOR_L4           '|'
#define PARAMETER_SEPARATOR_L4       ' '
#define PARAMETER_VALUE_SEPARATOR_L4 '='

#define OFFSET_UNINITIALIZED (-1)

#define ERROR_PARAMETER     "ERR-"
#define ERROR_PARAMETER_LEN ((long) (sizeof(ERROR_PARAMETER) - 1))
#define ERROR_NUMBER_LEN    3

#define WARNING_PARAMETER     "WRN-"
#define WARNING_PARAMETER_LEN ((long) (sizeof(WARNING_PARAMETER) - 1))
#define WARNING_NUMBER_LEN    3

#define SAMPLE_NAN              "nan"
#define SAMPLE_INF              "inf"
#define SAMPLE_NINF             "-inf"
#define SAMPLE_ERROR_PREFIX     "Error-"
#define SAMPLE_ERROR_PREFIX_LEN ((long) (sizeof(SAMPLE_ERROR_PREFIX) - 1))

static const char *RBRGen4DateTime_sampleScanFormat = "%04d-%02d-%02d %02d:%02d:%02d.%03d%n";

static const char *RBRGen4DateTime_scheduleFormat = "%04d%02d%02d%02d%02d%02d";

static const char *RBRGen4DateTime_scheduleScanFormat = "%04d%02d%02d%02d%02d%02d%n";

static RBRGen4DateTime localTimeOffset = OFFSET_UNINITIALIZED;

/**
 * \brief Like strstr, but for memory.
 *
 * Static: the Gen3 sources define an identical helper of the same name, and
 * both generations can be linked into one image.
 */
static void *rbr_memmem(void *ptr1, size_t num1, const void *ptr2, size_t num2)
{
    if (num2 > num1) {
        return NULL;
    }

    for (size_t offset = 0; offset <= num1 - num2; ++offset) {
        if (memcmp((uint8_t *) ptr1 + offset, ptr2, num2) == 0) {
            return (uint8_t *) ptr1 + offset;
        }
    }

    return NULL;
}

/**
 * \brief Wake the instrument from sleep, if necessary.
 *
 * \param [in] conn the instrument connection
 * \return #RBRGEN4_SUCCESS when the instrument has been woken
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 */
static RBRGen4Error RBRGen4_wake(const RBRGen4 *conn)
{
    RBRGen4DateTime now;
    RBR_TRY(conn->environment.time(conn, &now));

    if (conn->lastActivityTime >= 0 && now - conn->lastActivityTime < COMMAND_TIMEOUT) {
        return RBRGEN4_SUCCESS;
    }

    /* Send the wake sequence twice to make sure it gets noticed. */
    for (int pass = 0; pass < 2; ++pass) {
        RBR_TRY(conn->environment.write(conn, WAKE_COMMAND, WAKE_COMMAND_LEN));
        RBR_TRY(conn->environment.sleep(conn, WAKE_COMMAND_WAIT));
    }

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_sendBuffer(RBRGen4 *conn)
{
    /*
     * The command builders accumulate snprintf()'s return value, which is the
     * number of characters it would have written given unlimited room, not
     * the number it actually wrote, and snprintf() always spends one byte of
     * the buffer on a terminating null. A length at or beyond the capacity
     * therefore means some snprintf() call ran out of room and the buffer
     * holds an incomplete command with a null where its last character should
     * be. Refuse it before anything, including the wake sequence, goes out.
     */
    if (conn->commandBufferLength >= conn->environment.commandCapacity) {
        return RBRGEN4_COMMAND_TOO_LONG;
    }

    /* Wake the instrument if necessary. */
    RBR_TRY(RBRGen4_wake(conn));

    /* Send the command to the instrument. */
    RBR_TRY(conn->environment.write(conn, conn->environment.command, conn->commandBufferLength));
    RBR_TRY(conn->environment.time(conn, &conn->lastActivityTime));
    return RBRGEN4_SUCCESS;
}

static RBRGen4Error RBRGen4_vAppendCommand(RBRGen4 *conn, const char *command, va_list format)
{
    /* The remaining space is only meaningful while the length is still within
     * the buffer. */
    if (conn->commandBufferLength < 0 ||
        conn->commandBufferLength >= conn->environment.commandCapacity) {
        return RBRGEN4_COMMAND_TOO_LONG;
    }

    int32_t written =
        vsnprintf((char *) conn->environment.command + conn->commandBufferLength,
                  (size_t) (conn->environment.commandCapacity - conn->commandBufferLength),
                  command,
                  format);

    /* Make sure we're within buffer bounds. This is a greater-or-equal check,
     * not just a greater-than check, because vsnprintf doesn't include the
     * null terminator in its return value. The longest value vsnprintf can
     * write is commandBufferCapacity - 1 bytes. */
    if (written < 0 || conn->commandBufferLength + written >= conn->environment.commandCapacity) {
        conn->commandBufferLength = conn->environment.commandCapacity;
        return RBRGEN4_COMMAND_TOO_LONG;
    }

    conn->commandBufferLength += written;
    return RBRGEN4_SUCCESS;
}

void RBRGen4_beginCommand(RBRGen4 *conn)
{
    conn->commandBufferLength = 0;
}

RBRGen4Error RBRGen4_appendCommand(RBRGen4 *conn, const char *command, ...)
{
    RBRGen4Error err;
    va_list format;
    va_start(format, command);
    err = RBRGen4_vAppendCommand(conn, command, format);
    va_end(format);
    return err;
}

/**
 * \brief Format a list of strings as a pipe-separated parameter value.
 *
 * The implementation shared by the label list and the channel reference list:
 * the list is an array of \a size entries of \a entrySize bytes, the first
 * \a len of which are used. An empty list is written as `none`.
 *
 * \param [out] value the buffer to write the list into
 * \param [in] valueSize the size of \a value
 * \param [in] entries the list's array
 * \param [in] entrySize the size of one entry of \a entries
 * \param [in] len the number of entries used
 * \param [in] size the number of entries \a entries holds
 * \return #RBRGEN4_SUCCESS when the list is formatted
 * \return #RBRGEN4_COMMAND_TOO_LONG when the list does not fit
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a len does not fit the array, \a entries is `NULL`
 *         while \a len is not zero, or an entry is not a token (RBRGen4_isToken())
 */
static RBRGen4Error RBRGen4_formatList(char *value, int32_t valueSize, const char *entries,
                                       int32_t entrySize, int32_t len, int32_t size)
{
    if (len < 0 || len > size || (len > 0 && entries == NULL)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    int32_t length = 0;

    if (len == 0) {
        length = snprintf(value, valueSize, RBRGEN4_EMPTY_LIST);
        return length > 0 && length < valueSize ? RBRGEN4_SUCCESS : RBRGEN4_COMMAND_TOO_LONG;
    }

    for (int32_t i = 0; i < len; ++i) {
        const char *entry = entries + (size_t) i * (size_t) entrySize;
        if (!RBRGen4_isToken(entry)) {
            return RBRGEN4_INVALID_PARAMETER_VALUE;
        }

        int32_t written =
            snprintf(value + length, valueSize - length, "%s%s", i == 0 ? "" : "|", entry);

        if (written < 0 || length + written >= valueSize) {
            return RBRGEN4_COMMAND_TOO_LONG;
        }

        length += written;
    }

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_appendList(RBRGen4 *conn, const char *entries, int32_t entrySize, int32_t len,
                                int32_t size)
{
    if (conn->commandBufferLength < 0 ||
        conn->commandBufferLength >= conn->environment.commandCapacity) {
        return RBRGEN4_COMMAND_TOO_LONG;
    }

    char *value = (char *) conn->environment.command + conn->commandBufferLength;
    RBRGen4Error err =
        RBRGen4_formatList(value,
                           conn->environment.commandCapacity - conn->commandBufferLength,
                           entries,
                           entrySize,
                           len,
                           size);
    if (err != RBRGEN4_SUCCESS) {
        /* Entries may already have been written past the length. Poison the
         * length as RBRGen4_appendCommand() does so RBRGen4_sendBuffer()
         * refuses the partial command. */
        conn->commandBufferLength = conn->environment.commandCapacity;
        return err;
    }
    conn->commandBufferLength += (int32_t) strlen(value);
    return RBRGEN4_SUCCESS;
}

/**
 * \brief Make sure the command in the buffer carries the send terminator.
 *
 * \param [in] conn the instrument connection
 * \return #RBRGEN4_SUCCESS when the command is terminated
 * \return #RBRGEN4_COMMAND_TOO_LONG when there is no room for the terminator
 */
static RBRGen4Error RBRGen4_terminateCommand(RBRGen4 *conn)
{
    if (conn->commandBufferLength >= RBRGEN4_SEND_COMMAND_TERMINATOR_LEN &&
        memcmp(conn->environment.command + conn->commandBufferLength -
                   RBRGEN4_SEND_COMMAND_TERMINATOR_LEN,
               RBRGEN4_SEND_COMMAND_TERMINATOR,
               RBRGEN4_SEND_COMMAND_TERMINATOR_LEN) == 0) {
        return RBRGEN4_SUCCESS;
    }

    return RBRGen4_appendCommand(conn, RBRGEN4_SEND_COMMAND_TERMINATOR);
}

RBRGen4Error RBRGen4_sendCommand(RBRGen4 *conn, const char *command, ...)
{
    RBRGen4Error err;
    va_list format;
    va_start(format, command);
    RBRGen4_beginCommand(conn);
    err = RBRGen4_vAppendCommand(conn, command, format);
    va_end(format);
    if (err != RBRGEN4_SUCCESS) {
        return err;
    }

    RBR_TRY(RBRGen4_terminateCommand(conn));
    return RBRGen4_sendBuffer(conn);
}

/**
 * \brief Remove the last response from of the response buffer.
 *
 * \param [in] conn the instrument connection
 */
static void RBRGen4_removeLastResponse(RBRGen4 *conn)
{
    if (conn->lastResponseLength <= 0 || conn->responseBufferLength == conn->lastResponseLength) {
        conn->responseBufferLength = 0;
        conn->lastResponseLength = 0;
        return;
    }

    memmove(conn->environment.response,
            conn->environment.response + conn->lastResponseLength,
            conn->responseBufferLength - conn->lastResponseLength);
    conn->responseBufferLength -= conn->lastResponseLength;
    conn->lastResponseLength = 0;
}

/**
 * \brief Read data until we find the command termination sequence or the callback indicates a
 * timeout.
 *
 * \param [in] conn the instrument connection
 * \param [in] startTime when we started trying to read the command response
 * \param [in] timeout the longest to wait, in milliseconds, from \a startTime
 * \param [out] end the end of the response within the response buffer
 * \return #RBRGEN4_SUCCESS when data is successfully read
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when the response exceeds the buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 */
static RBRGen4Error RBRGen4_readSingleResponse(RBRGen4 *conn, RBRGen4DateTime startTime,
                                               RBRGen4DateTime timeout, char **end)
{
    /*
    fprintf(stdout, "In RBRGen4_readSingleResponse:\n");
    */
    RBRGen4DateTime now;
    int32_t readLength;
    RBRGen4Error err = RBRGEN4_SUCCESS;
    /* Whether the line being read has already overflowed the buffer. */
    bool overflowed = false;
    while ((*end = (char *) rbr_memmem(conn->environment.response,
                                       conn->responseBufferLength,
                                       RBRGEN4_RESPONSE_TERMINATOR,
                                       RBRGEN4_RESPONSE_TERMINATOR_LEN)) == NULL) {
        /*
         * The buffer is full and the response still hasn't ended, so it is
         * longer than the buffer the caller gave us. Throw out what we have
         * and keep reading: we'll try to flush the rest of the response here,
         * so the next interaction with the instrument doesn't have to.
         */
        if (conn->responseBufferLength == conn->environment.responseCapacity) {
            /* The terminator may straddle the reset, so keep its possible
             * first bytes at the front where the next read continues it. */
            int32_t kept = RBRGEN4_RESPONSE_TERMINATOR_LEN - 1;
            memmove(conn->environment.response,
                    conn->environment.response + conn->responseBufferLength - kept,
                    kept);
            overflowed = true;
            conn->responseBufferLength = kept;
        }

        /*
         * If we're not seeing any response at all then the read callback
         * should return a character-level timeout. But if we're reading
         * characters, then we could also hit the timeout if:
         *
         * - We're not seeing the command terminator. This could happen if our
         *   connection to the instrument isn't direct and there's some
         *   improper CR-LF translation happening, or if we're not talking to
         *   an RBR instrument.
         * - We've seen the command terminator, but the only accompanying
         *   responses have been samples. If the command got lost en-route and
         *   the instrument is streaming then we'll keep seeing complete
         *   responses, but none of them will be for the command. Because the
         *   start time is supplied by the caller of RBRGen4_readResponse(),
         *   we have context for the total amount of time spent attempting to
         *   read a command response, not just how long has been spent on
         *   _this_ response. The exception is a busy indicator line, on which
         *   RBRGen4_readResponse() restarts that time: a continuous stream of
         *   busy indicator lines holds the call for as long as it lasts.
         *
         * In either of these cases, we want to give up and indicate a timeout
         * to the caller.
         */
        if ((err = conn->environment.time(conn, &now)) != RBRGEN4_SUCCESS) {
            break;
        }

        if (now - startTime > timeout) {
            err = RBRGEN4_TIMEOUT;
            break;
        }

        /* calculate the remaining space in the responseBuffer. */
        readLength = conn->environment.responseCapacity - conn->responseBufferLength;

        /* read from the instrument and update responseBuffer length. */
        if ((err = conn->environment.read(conn,
                                          conn->environment.response + conn->responseBufferLength,
                                          &readLength)) != RBRGEN4_SUCCESS) {
            break;
        }

        conn->responseBufferLength += readLength;
    }

    if (err != RBRGEN4_SUCCESS) {
        if (overflowed && err == RBRGEN4_TIMEOUT) {
            /*
             * We hit a timeout while flushing the link after the response
             * buffer overflowed. We can't know whether the link is broken or
             * if the response is just taking a really long time to get here.
             * If it's the latter case, the next call to this function will read
             * the tail end of this response -- it's up to the caller to verify
             * that the response starts with the expected command so they can
             * discard it.
             */
            return RBRGEN4_RESPONSE_TOO_LONG;
        }
        return err;
    }

    if (overflowed) {
        /*
         * The response buffer overflowed, but we received a response terminator
         * after flushing it. Mark the tail of the oversized response,
         * terminator included, as the last response: the next read slides it
         * off and keeps whatever arrived behind it, exactly as it would for a
         * response which fit.
         */
        conn->lastResponseLength = (int32_t) ((uint8_t *) *end + RBRGEN4_RESPONSE_TERMINATOR_LEN -
                                              conn->environment.response);
        return RBRGEN4_RESPONSE_TOO_LONG;
    }

    return RBRGEN4_SUCCESS;
}

/**
 * \brief Find the beginning of a response and null-terminate the end.
 *
 * \param [in] conn the instrument connection
 * \param [out] beginning the beginning of the response
 * \param [in] end the end of the response
 */
static void RBRGen4_terminateResponse(RBRGen4 *conn, char **beginning, char *end)
{
    /*
     * Put a null terminator over the “\r” in the line terminator, but let
     * the length of the response include both characters of the
     * terminator. So if buffer looks like this:
     *
     * - --+---+---+---+---+----+----+---+---+---+---+---+---+---+
     * ... | = |   | o | n | \r | \n | R | e | a | d | y | : |   |
     * - --+---+---+---+---+----+----+---+---+---+---+---+---+---+
     *                        ^      ^
     *                        |      |
     *                        a      b
     *
     * ...then the null terminator will be set at index “a” (replacing the
     * “\r”), and lastResponseLength will be set to length “b” – one more
     * than what strlen() would return. This accurate reflection of the end
     * of the original terminating characters lets us easily get rid of the
     * entire old response in RBRGen4_removeLastResponse() without
     * leaving a trailing linefeed character in the buffer.
     */

    *beginning = (char *) conn->environment.response;
    *end = '\0';
    conn->lastResponseLength = end + RBRGEN4_RESPONSE_TERMINATOR_LEN - *beginning;

    /* Fast-forward leftover line termination characters. This shouldn't happen
     * in the middle of a standing conversation with an instrument, but it
     * might happen when initially establishing communication with a streaming
     * instrument: we'll be intruding on the data stream at who knows what
     * point and might encounter anything.
     *
     * In summary, it trims leading whitespace. */
    while (isspace((unsigned char) **beginning) && **beginning != '\0') {
        ++*beginning;
    }

    /* Trim leading “Ready: ” prompts in the buffer, if any. */
    while (end - *beginning >= COMMAND_PROMPT_LEN &&
           memcmp(*beginning, COMMAND_PROMPT, COMMAND_PROMPT_LEN) == 0) {
        *beginning += COMMAND_PROMPT_LEN;
    }
}

/**
 * \brief Search a string for the first byte after the next delimiter or consecutive delimiters.
 *
 * \param [in] str the null-terminated string to parse
 * \param [in] delimiter the delimiter to search for
 * \return the first byte after the next delimiter or consecutive delimiters
 * \return NULL if no such byte exists
 */
static char *seek(const char *str, char delimiter)
{
    char *token = (char *) str;
    if (token == NULL || *token == '\0') {
        return NULL;
    }

    while (*token != delimiter && *token != '\0') {
        ++token;
    }
    if (*token == '\0') {
        return NULL;
    }

    while (*token == delimiter && *token != '\0') {
        ++token;
    }
    if (*token == '\0') {
        return NULL;
    }
    return token;
}

/**
 * \brief Attempt to parse a sample from a response.
 *
 * \param [in,out] sample the sample; RBRGen4Sample.readings and RBRGen4Sample.size must be set by
 *                        the caller
 * \param [in] outputFormat the format of the response to parse
 * \param [in] response the response to parse
 * \return #RBRGEN4_SUCCESS when the response is a sample
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the response does not follow the specified output
 *         format, such as one without the CRC the format has
 * \return #RBRGEN4_CHECKSUM_ERROR when the CRC does not match
 */
static RBRGen4Error RBRGen4Sample_parse(RBRGen4Sample *sample, RBRGen4OutputFormat *outputFormat,
                                        char *response)
{
    /* Keep what the caller provides, the readings' storage and the
     * reserved fields, while the readings and the rest of the sample are
     * zeroed. The reserved fields are not read, and the byte buffer is
     * neither read nor written; its byte count is zeroed with the rest. */
    int32_t size = sample->size;
    double *readings = sample->readings;
    const RBRGen4DataType *dataTypes = sample->dataTypes;
    uint8_t *bytes = sample->bytes;
    int32_t bytesSize = sample->bytesSize;
    memset(readings, 0, (size_t) size * sizeof(*readings));
    memset(sample, 0, sizeof(RBRGen4Sample));

    sample->readings = readings;
    sample->size = size;
    sample->dataTypes = dataTypes;
    sample->bytes = bytes;
    sample->bytesSize = bytesSize;

    double reading;
    sample->channelCount = 0;
    char *token = response;
    /* Serial numbers are expected to be of the form 'RBR [0-9]+' */
    if (outputFormat->sn) {
        if (memcmp(token, "RBR", 3) != 0) {
            return RBRGEN4_INVALID_PARAMETER_VALUE;
        }
        /* Explicitly check for a ' ', not PARAMETER_SEPARATOR_L4 */
        if ((token = seek(token, ' ')) == NULL) {
            return RBRGEN4_INVALID_PARAMETER_VALUE;
        }
        /* Assume the serial number is valid if it starts with a digit */
        if (!isdigit((unsigned char) *token)) {
            return RBRGEN4_INVALID_PARAMETER_VALUE;
        }
        if ((token = seek(token, PARAMETER_SEPARATOR_L4)) == NULL) {
            return RBRGEN4_INVALID_PARAMETER_VALUE;
        }
    }

    /* Labels' naming constraints are enforced by the instrument, not here. */
    if (outputFormat->scheduleLabel) {
        char *labelEnd = token;
        while (*labelEnd != PARAMETER_SEPARATOR_L4 && *labelEnd != '\0') {
            ++labelEnd;
        }
        size_t labelLen = (size_t) (labelEnd - token);
        if (labelLen > RBRGEN4_LABEL_NAME_MAX) {
            labelLen = RBRGEN4_LABEL_NAME_MAX;
        }
        memcpy(sample->scheduleLabel, token, labelLen);
        sample->scheduleLabel[labelLen] = '\0';

        if ((token = seek(token, PARAMETER_SEPARATOR_L4)) == NULL) {
            return RBRGEN4_INVALID_PARAMETER_VALUE;
        }
    }

    /* The timestamp is either a date/time or a bare millisecond count. */
    if (outputFormat->dateTime) {
        char *timestampEnd;
        RBR_TRY(RBRGen4DateTime_parseSampleTime(token, &sample->timestamp, &timestampEnd));
        if ((token = seek(timestampEnd, PARAMETER_SEPARATOR_L4)) == NULL) {
            return RBRGEN4_INVALID_PARAMETER_VALUE;
        }
    }

    while (token != NULL) {
        char *readingEnd = token;
        if (memcmp(token, SAMPLE_NAN, 3) == 0) {
            reading = (double) NAN;
        } else if (memcmp(token, SAMPLE_INF, 3) == 0) {
            reading = (double) INFINITY;
        } else if (memcmp(token, SAMPLE_NINF, 4) == 0) {
            reading = -(double) INFINITY;
        } else if (memcmp(token, SAMPLE_ERROR_PREFIX, SAMPLE_ERROR_PREFIX_LEN) == 0) {
            /* Uh-oh. We'll encode the error in a NaN. Filtering, etc. will
             * ignore the value and the sample formatter will output it just as
             * we received it. */
            reading = RBRGen4Reading_setError(strtol(token + SAMPLE_ERROR_PREFIX_LEN, NULL, 10));
        } else if (memcmp(token, "0x", 2) == 0) {
            if (outputFormat->crc) {
                /* Calculate the CRC. The CRC includes all characters already
                 * sent on this line, starting with the first, up to
                 * and including the last space character before the <CRC>. */
                uint16_t realCrc = strtol(token, &readingEnd, 16);
                if (readingEnd <= token + 2) {
                    /* No value was parsed. */
                    return RBRGEN4_INVALID_PARAMETER_VALUE;
                }
                uint16_t calCrc;
                calCrc = RBRGen4_calculateCrc(response, token - response);
                if (calCrc != realCrc) {
                    return RBRGEN4_CHECKSUM_ERROR;
                }
                return RBRGEN4_SUCCESS;
            } else {
                return RBRGEN4_INVALID_PARAMETER_VALUE;
            }
        } else {
            reading = RBRGen4_parseDouble(token, &readingEnd);
            /* A value must be a number up to the separator. A bytes128
             * channel's hexadecimal digits are not one (`0A4F` would read as
             * 0): the line is refused rather than read as a wrong sample. */
            if (readingEnd == token ||
                (*readingEnd != PARAMETER_SEPARATOR_L4 && *readingEnd != '\0')) {
                return RBRGEN4_INVALID_PARAMETER_VALUE;
            }
        }

        /* Readings past the caller's storage are dropped and flagged. */
        if (sample->channelCount < sample->size) {
            sample->readings[sample->channelCount++] = reading;
        } else {
            sample->readingsDropped = true;
        }
        token = seek(token, PARAMETER_SEPARATOR_L4);
    }

    /* The CRC ends the line, so a line which has one has returned above. */
    return outputFormat->crc ? RBRGEN4_INVALID_PARAMETER_VALUE : RBRGEN4_SUCCESS;
}

/**
 * \brief Check for errors or warnings in an instrument response.
 *
 * Updates RBRGen4.response as appropriate.
 *
 * \param [in] conn the instrument connection
 * \param [in] beginning the beginning of the textual response
 * \param [in] end the end of the textual response
 * \return #RBRGEN4_SUCCESS when the response is neither a warning nor an error
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error or a warning
 */
RBRGen4Error RBRGen4_errorCheckResponse(RBRGen4 *conn, char *beginning, char *end)
{
    /*
     * In Gen4, errors and warnings are found at the beginning of commands and
     * are followed by a message. E.g.,
     *
     * >> enable config=pH_cal dataset=d_pHcal_20240402 rawmode=on
     * << ERR-436 instrument was already enabled with different settings
     *
     * >> disable
     * << WRN-435 instrument state is already disabled
     */
    if (end - beginning >= (ERROR_PARAMETER_LEN + ERROR_NUMBER_LEN) &&
        memcmp(beginning, ERROR_PARAMETER, ERROR_PARAMETER_LEN) == 0) {
        conn->response.type = RBRGEN4_RESPONSE_ERROR;
        conn->response.error = strtol(beginning + ERROR_PARAMETER_LEN, NULL, 10);
        /* Make sure we actually have a message to go along with the error.
         * There should be one, but it's best to play safe. A space separates
         * it from the number. */
        if (end - beginning > (ERROR_PARAMETER_LEN + ERROR_NUMBER_LEN)) {
            conn->response.response = beginning + ERROR_PARAMETER_LEN + ERROR_NUMBER_LEN + 1;
        } else {
            conn->response.response = NULL;
        }
        return RBRGEN4_HARDWARE_ERROR;
    } else if (end - beginning >= (WARNING_PARAMETER_LEN + WARNING_NUMBER_LEN) &&
               memcmp(beginning, WARNING_PARAMETER, WARNING_PARAMETER_LEN) == 0) {
        conn->response.type = RBRGEN4_RESPONSE_WARNING;
        conn->response.error = strtol(beginning + WARNING_PARAMETER_LEN, NULL, 10);
        if (end - beginning > (WARNING_PARAMETER_LEN + WARNING_NUMBER_LEN)) {
            conn->response.response = beginning + WARNING_PARAMETER_LEN + WARNING_NUMBER_LEN + 1;
        } else {
            conn->response.response = NULL;
        }
        return RBRGEN4_HARDWARE_ERROR;
    }

    conn->response.type = RBRGEN4_RESPONSE_INFO;
    conn->response.error = RBRGEN4_HARDWARE_ERROR_NONE;
    conn->response.response = beginning;

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_readResponse(RBRGen4 *conn, bool breakOnSample, RBRGen4Sample *sample,
                                  RBRGen4DateTime *startTime, RBRGen4DateTime timeout)
{
    /* Reset the response state. */
    conn->response.type = RBRGEN4_RESPONSE_UNKNOWN_TYPE;
    conn->response.error = RBRGEN4_HARDWARE_ERROR_NONE;
    conn->response.response = NULL;

    RBRGen4Sample *sampleTarget;
    if (sample == NULL) {
        sampleTarget = conn->environment.sampleBuffer;
    } else {
        sampleTarget = sample;
    }

    /* Skip over streaming samples until we find a real command response, or
     * until we exceed the timeout. */
    while (true) {
        RBRGen4_removeLastResponse(conn);
        char *beginning;
        char *end;
        RBR_TRY(RBRGen4_readSingleResponse(conn, *startTime, timeout, &end));

        RBRGen4_terminateResponse(conn, &beginning, end);

        /* The command is still running: wait for it afresh. */
        if (*beginning == BUSY_INDICATOR) {
            RBR_TRY(conn->environment.time(conn, startTime));
            continue;
        }

        if (sampleTarget != NULL &&
            RBRGen4Sample_parse(sampleTarget, &conn->outputFormat, beginning) == RBRGEN4_SUCCESS) {
            if (conn->environment.sample != NULL && sample == NULL) {
                RBR_TRY(conn->environment.sample(conn, sampleTarget));
            }
            if (breakOnSample) {
                return RBRGEN4_SAMPLE;
            }
        } else {
            return RBRGen4_errorCheckResponse(conn, beginning, end);
        }
    }
}

/**
 * \brief Whether \a token starts a key: a word followed by `=`, with or
 * without spaces before the `=`.
 *
 * \param [in] token the start of a token in a response
 * \return whether \a token is a key, such as `period=1000` or `period = 1000`
 */
static bool RBRGen4_isKey(const char *token)
{
    while (*token != PARAMETER_SEPARATOR_L4 && *token != PARAMETER_VALUE_SEPARATOR_L4 &&
           *token != '\0') {
        ++token;
    }
    while (*token == PARAMETER_SEPARATOR_L4) {
        ++token;
    }
    return *token == PARAMETER_VALUE_SEPARATOR_L4;
}

void RBRGen4_parseResponse(RBRGen4 *conn, char **command, RBRGen4ResponseParameter *parameter)
{
    /*
     * If this has not been run, the command string is null, so the command end
     * seeks forward from the start of the response until finding the parameter
     * separator (' ') or the end of the string.
     */
    if (*command == NULL) {
        memset(parameter, 0, sizeof(RBRGen4ResponseParameter));

        *command = conn->response.response;
        char *commandEnd = *command;

        while (true) {
            switch (*commandEnd) {
            case '\0':
                parameter->key = NULL;
                parameter->value = NULL;
                parameter->nextKey = NULL;
                return;
            case PARAMETER_SEPARATOR_L4:
                goto foundCommandEnd;
            default:
                ++commandEnd;
            }
        }
    foundCommandEnd:
        /*
         * Finding the parameter separator (' ') indicates the start of a key.
         * Move the next key past the command_end pointer.
         */
        *commandEnd = '\0';
        parameter->nextKey = commandEnd + 1;
    }

    if (parameter->nextKey == NULL) {
        parameter->key = NULL;
        parameter->value = NULL;
        parameter->nextKey = NULL;
        return;
    }

    /*
     * Some commands (e.g., channel, regime) take an index parameter and return
     * it with the response. E.g.,
     *
     *     >> channel conductivity_00
     *     << channel conductivity_00 type=cond00 address=32 settlingtime=50 readtime=260
     * guardtime=20 userunits=mS/cm derived=off grouplist=none sensor=none
     *
     * This gets parsed into:
     *
     *     << channel\0conductivity_00\0type\0cond00\0address=32 settlingtime=50 readtime=260
     * guardtime=20 userunits=mS/cm derived=off grouplist=none sensor=none\0 ^command ^indexValue
     * ^key  ^value  ^nextKey ^instrument->response.response
     *
     * Next, the value seeks forward from the key pointer until finding the
     * value separator ('='), saving the position of the rightmost parameter
     * separator (' '), which separates the end of the index parameter from the
     * beginning of the parameter key. Because this can theoretically happen both
     * after the initial command word and after the array member separator,
     * we'll check for this each time we parse a parameter.
     */
    parameter->key = parameter->nextKey;
    char *previousSpace = NULL;
    parameter->value = parameter->key;

    while (true) {
        if (*parameter->value == '\0') {
            /*
             * Nothing left to do if value reaches the end without finding the
             * value separator.
             */
            parameter->nextKey = NULL;
            return;
        } else if (*parameter->value == PARAMETER_VALUE_SEPARATOR_L4) {
            /* Null-terminate the value if found. */
            *parameter->value = '\0';
            ++parameter->value;
            break;
        } else if (*parameter->value == PARAMETER_SEPARATOR_L4) {
            /* Whitespace on either side of `=` is accepted: spaces followed
             * by `=` end the key, rather than separate an index from it. */
            char *next = parameter->value;
            while (*next == PARAMETER_SEPARATOR_L4) {
                ++next;
            }
            if (*next == PARAMETER_VALUE_SEPARATOR_L4) {
                *parameter->value = '\0';
                parameter->value = next + 1;
                break;
            }
            previousSpace = next - 1;
            parameter->value = next;
            continue;
        }
        ++parameter->value;
    }
    /* Spaces after `=` are skipped too, unless the next pair follows them:
     * then the value is empty, as in `reference= operator=gt`. */
    char *value = parameter->value;
    while (*value == PARAMETER_SEPARATOR_L4) {
        ++value;
    }
    if (!RBRGen4_isKey(value)) {
        parameter->value = value;
    }

    /*
     * Finding the parameter separator between the key and the value indicates
     * an index value.
     * Set the index value to the current key and move the key past the separator.
     */
    if (previousSpace != NULL) {
        *previousSpace = '\0';
        ++parameter->index;
        parameter->indexValue = parameter->key;
        parameter->key = previousSpace + 1;
    }

    /*
     * L4 uses the pipe character as the separator for parameters returning
     * lists. E.g.,
     *
     *     >> channel
     *     << channel count=2 list=temperature_00|pressure_00
     *
     * The whole pipe-joined string is a single value; parsing the list
     * parameter gets to:
     *     << channel\0count\02\0list\0temperature_00|pressure_00\0
     *        ^command           ^key  ^value
     *
     * RBRGen4_splitListValue() then walks the values within it.
     *
     * At last, the next key seeks forward from the value until the parameter
     * separator (' ') or the end of the string.
     */
    parameter->nextKey = parameter->value;
    while (true) {
        if (*parameter->nextKey == '\0') {
            /*
             * Nothing left to do if next key reaches the end without finding
             * the parameter separator.
             */
            parameter->nextKey = NULL;
            return;
        } else if (*parameter->nextKey == PARAMETER_SEPARATOR_L4) {
            /* Null-terminate the next key. */
            *parameter->nextKey = '\0';
            ++parameter->nextKey;
            break;
        }
        ++parameter->nextKey;
    }
}

/**
 * \brief Whether \a response echoes the first \a length characters of
 * \a command, without regard to case, up to a word boundary.
 *
 * A label is reported in the case it was created with, which may differ from
 * the case it was sent in. The case is folded in ASCII, which tolower() would
 * bring in from the C library.
 *
 * \param [in] response the response
 * \param [in] command the command sent
 * \param [in] length how much of \a command the response must repeat: its path and label, which
 *                   hold no `=`
 * \return whether \a response repeats that much of \a command, followed by its
 *         end or by a key
 */
static bool RBRGen4_isEcho(const char *response, const char *command, int32_t length)
{
    for (int32_t i = 0; i < length; ++i) {
        char c = command[i];
        char r = *response++;
        if (r >= 'A' && r <= 'Z') {
            r = (char) (r - 'A' + 'a');
        }
        if (c >= 'A' && c <= 'Z') {
            c = (char) (c - 'A' + 'a');
        }
        if (r != c) {
            return false;
        }
    }

    /* The echo ends at a word boundary, and what follows it is the end of
     * the reply or a key (or `=`, when the command named a key, as
     * `schedule count` does): a reply whose path goes on, such as
     * `instrument outputformat ...` for `instrument`, answers another
     * command. */
    if (*response != '\0' && *response != PARAMETER_SEPARATOR_L4 &&
        *response != PARAMETER_VALUE_SEPARATOR_L4) {
        return false;
    }
    while (*response == PARAMETER_SEPARATOR_L4) {
        ++response;
    }
    return *response == '\0' || RBRGen4_isKey(response);
}

RBRGen4Error RBRGen4_converse(RBRGen4 *conn, const char *command, ...)
{
    RBRGen4Error err;
    va_list format;
    va_start(format, command);
    RBRGen4_beginCommand(conn);
    err = RBRGen4_vAppendCommand(conn, command, format);
    va_end(format);
    if (err != RBRGEN4_SUCCESS) {
        return err;
    }

    return RBRGen4_converseBuffer(conn);
}

RBRGen4Error RBRGen4_converseBuffer(RBRGen4 *conn)
{
    return RBRGen4_converseBufferWithin(conn, conn->commandTimeout);
}

RBRGen4Error RBRGen4_converseBufferWithin(RBRGen4 *conn, RBRGen4DateTime timeout)
{
    RBR_TRY(RBRGen4_terminateCommand(conn));

    RBRGen4DateTime startTime;
    return RBRGen4_awaitReply(conn, true, &startTime, timeout);
}

RBRGen4Error RBRGen4_awaitReply(RBRGen4 *conn, bool send, RBRGen4DateTime *startTime,
                                RBRGen4DateTime timeout)
{
    RBRGen4Error err;

    /*
     * The reply echoes the command: its path and label, then the keys it
     * reports, in any order. It is recognised by every token of the command
     * before the first key, such as `group g_1` or `subschedule create s_a`,
     * so that a late reply to another command with the same command word,
     * such as one which timed out, is not taken for this one's. The keys are
     * not compared: the instrument rebuilds them, re-formats their values, and
     * leaves out those it cannot read back, such as a warmup's list.
     */
    const char *sent = (const char *) conn->environment.command;
    int32_t echoLength = conn->commandBufferLength - RBRGEN4_SEND_COMMAND_TERMINATOR_LEN;
    for (int32_t i = 0; sent[i] != PARAMETER_VALUE_SEPARATOR_L4; ++i) {
        if (sent[i] == PARAMETER_SEPARATOR_L4 || sent[i] == '\r' || sent[i] == '\0') {
            echoLength = i;
            if (sent[i] != PARAMETER_SEPARATOR_L4) {
                break;
            }
        }
    }

    /* Keep firing off the command and looking for a response until we find one
     * which matches. */
    bool retry = send;
    /* Whether a line too long for the response buffer was met while waiting
     * for the reply. */
    bool responseTooLong = false;
    do {
        responseTooLong = false;

        if (retry) {
            /* The reads touch only the response buffer, so the command buffer
             * still holds the command when it has to be sent again. */
            err = RBRGen4_sendBuffer(conn);
            if (err != RBRGEN4_SUCCESS) {
                break;
            }

            /* The timeout bounds the wait for the reply, however many
             * unrelated lines are skipped on the way. Each busy indicator line
             * restarts it, so a continuous stream of them holds the call. */
            err = conn->environment.time(conn, startTime);
            if (err != RBRGEN4_SUCCESS) {
                break;
            }
        }

        /* The retry flag might be set on by the “ERR-102 invalid command” error
         * handling below. It needs to be reset every time we send the command
         * so that we don't accidentally retry infinitely. */
        retry = false;

        /* The “ERR-102 invalid command” handling below compares the first
         * word of the command. */
        int32_t commandLength = 0;
        while (!isspace(conn->environment.command[commandLength]) &&
               conn->environment.command[commandLength] != '\0') {
            ++commandLength;
        }

        do {
            err = RBRGen4_readResponse(conn, false, NULL, startTime, timeout);
            if (err == RBRGEN4_RESPONSE_TOO_LONG) {
                /* The oversized line may have been a streamed sample rather
                 * than the reply, so keep waiting. If the reply never comes
                 * the oversized line most likely was it, and that is what
                 * gets reported. */
                responseTooLong = true;
                continue;
            }
            /*
             * There are a few reasons the instrument might generate an “ERR-102
             * invalid command” error, and we can make the user's life a bit
             * easier by handling it.
             *
             * - If the command in the error message matches the command we
             *   sent, then the error message is legitimate and should be
             *   forwarded to the user. This shouldn't happen for any commands
             *   generated by library functions, but it could happen if the
             *   user invokes RBRGen4_converse() directly.
             * - If the command in the error message ends with the command we
             *   sent, then there was likely garbage sitting in the
             *   instrument's receive buffer when we sent the command. This can
             *   happen as serial cables are connected/disconnected, or if
             *   we're not the only thing talking to the instrument and it
             *   leaves garbage behind, or for any other number of reasons. In
             *   this case, we'll resend our command.
             * - Otherwise, the error message wasn't related to this command at
             *   all and should be ignored.
             */
            if (err == RBRGEN4_HARDWARE_ERROR &&
                (conn->response.error == RBRGEN4_HARDWARE_ERROR_INVALID_COMMAND)) {
                /* We have no message to inspect, so we can only assume the
                 * error is legitimate and pass it along to the user. */
                if (conn->response.response == NULL) {
                    break;
                }

                /* The error message indicates what the invalid command was.
                 * It's enclosed in single quotes, so we can look for those to
                 * find its bounds. */
                char *invalidCommand = strchr(conn->response.response, '\'');
                if (invalidCommand == NULL) {
                    break;
                }
                ++invalidCommand;

                char *invalidCommandEnd = strchr(invalidCommand, '\'');
                if (invalidCommandEnd == NULL) {
                    break;
                }

                int32_t invalidCommandLength = invalidCommandEnd - invalidCommand;

                /* The command was actually invalid. Whoops. */
                if (invalidCommandLength == commandLength &&
                    memcmp(invalidCommand, conn->environment.command, commandLength) == 0) {
                    break;
                }
                /* We were on the right track, but there was garbage in the
                 * buffer. Retry. */
                else if (invalidCommandLength > commandLength &&
                         memcmp(invalidCommand + invalidCommandLength - commandLength,
                                conn->environment.command,
                                commandLength) == 0) {
                    retry = true;
                    break;
                }
                /* Not our garbage, not our problem. We won't retry, but we'll
                 * keep trying to read a response. */
                else {
                    continue;
                }
            } else if (err != RBRGEN4_SUCCESS) {
                break;
            }
        } while (conn->response.response == NULL ||
                 !RBRGen4_isEcho(conn->response.response, sent, echoLength));
        if (err == RBRGEN4_TIMEOUT && responseTooLong) {
            err = RBRGEN4_RESPONSE_TOO_LONG;
        }
    } while (retry);

    return err;
}

RBRGen4Error RBRGen4_getBool(RBRGen4 *conn, const char *command, const char *parameter, bool *value)
{
    *value = false;

    RBR_TRY(RBRGen4_converse(conn, "%s %s", command, parameter));

    char *responseCommand = NULL;
    RBRGen4ResponseParameter responseParameter;
    do {
        RBRGen4_parseResponse(conn, &responseCommand, &responseParameter);

        if (responseParameter.key == NULL) {
            break;
        } else if (strcmp(responseParameter.key, parameter) != 0) {
            continue;
        }

        *value = (strcmp(responseParameter.value, "on") == 0);
    } while (true);

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_getInt(RBRGen4 *conn, const char *command, const char *parameter,
                            int32_t *value)
{
    *value = 0;

    RBR_TRY(RBRGen4_converse(conn, "%s %s", command, parameter));

    char *responseCommand = NULL;
    RBRGen4ResponseParameter responseParameter;
    while (true) {
        RBRGen4_parseResponse(conn, &responseCommand, &responseParameter);

        if (responseParameter.key == NULL || responseParameter.value == NULL) {
            break;
        } else if (strcmp(responseParameter.key, parameter) != 0) {
            continue;
        }

        *value = strtol(responseParameter.value, NULL, 10);
    }

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_getPool(RBRGen4 *conn, const char *command, char *pool, int32_t entrySize,
                             int32_t size, int32_t *len)
{
    if (pool == NULL || size <= 0) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }
    *len = 0;
    memset(pool, 0, (size_t) size * (size_t) entrySize);

    RBR_TRY(RBRGen4_converse(conn, "%s", command));

    RBRGen4Error err = RBRGEN4_SUCCESS;
    char *responseCommand = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &responseCommand, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "list") == 0) {
            /* An empty pool reports `none`. */
            if (strcmp(parameter.value, RBRGEN4_EMPTY_LIST) == 0) {
                continue;
            }

            /* Labels past the pool's capacity are discarded. */
            *len = 0;
            char *value = parameter.value;
            while (value != NULL) {
                if (*len >= size) {
                    err = RBRGEN4_TRUNCATED;
                    break;
                }

                char *nextValue = RBRGen4_splitListValue(value);

                /* Each element starts with its label; one too long for it
                 * keeps what fits, and the rest are still read. */
                char *label = pool + (size_t) *len * (size_t) entrySize;
                int32_t length = snprintf(label, sizeof(RBRGen4Label), "%s", value);
                if (length < 0 || length >= (int32_t) sizeof(RBRGen4Label)) {
                    err = RBRGEN4_TRUNCATED;
                }
                ++*len;

                value = nextValue;
            }
        }
    }

    return err;
}

RBRGen4Error RBRGen4_getResetPool(RBRGen4 *conn, const char *command, char *pool, int32_t entrySize,
                                  int32_t size, int32_t *len, void (*reset)(void *entry))
{
    RBRGen4Error err = RBRGen4_getPool(conn, command, pool, entrySize, size, len);

    /* A pool without storage is refused before its length is set. */
    if (err != RBRGEN4_INVALID_PARAMETER_VALUE) {
        for (int32_t i = 0; i < *len; ++i) {
            reset(pool + (size_t) i * (size_t) entrySize);
        }
    }

    return err;
}

bool RBRGen4_isLabel(const char *label)
{
    /* The case is folded in ASCII, which tolower() would bring in from the
     * C library; the chain for `all` stops at the label's terminator. */
    if (label == NULL || label[0] == '\0' ||
        ((label[0] | 0x20) == 'a' && (label[1] | 0x20) == 'l' && (label[2] | 0x20) == 'l' &&
         label[3] == '\0')) {
        return false;
    }
    for (; *label != '\0'; ++label) {
        char letter = (char) (*label | 0x20);
        if (!((letter >= 'a' && letter <= 'z') || (*label >= '0' && *label <= '9') ||
              *label == '_' || *label == '-')) {
            return false;
        }
    }
    return true;
}

bool RBRGen4_isToken(const char *value)
{
    if (value[0] == '\0') {
        return false;
    }
    for (; *value != '\0'; ++value) {
        /* Offset so that `!` is 0, every character but `!` to `~` is past
         * their range, whether `char` is signed or not. */
        if ((unsigned char) (*value - '!') > '~' - '!') {
            return false;
        }
    }
    return true;
}

RBRGen4Error RBRGen4_poolAction(RBRGen4 *conn, const char *command, const char *action,
                                const char *label)
{
    if (!RBRGen4_isLabel(label)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    return RBRGen4_converse(conn, "%s %s %s", command, action, label);
}

RBRGen4Error RBRGen4_poolDeleteAll(RBRGen4 *conn, const char *command)
{
    return RBRGen4_converse(conn, "%s delete all", command);
}

/** \brief Ensure localTimeOffset is initialized. */
static inline void RBRGen4DateTime_initializeOffset(void)
{
    if (localTimeOffset == OFFSET_UNINITIALIZED) {
        struct tm instrumentMinTimestamp = {
            .tm_year = 100,
            .tm_mon = 0,
            .tm_mday = 1,
            .tm_hour = 0,
            .tm_min = 0,
            .tm_sec = 0,
        };
        localTimeOffset =
            RBRGEN4_DATETIME_MIN - ((RBRGen4DateTime) mktime(&instrumentMinTimestamp) * 1000);
    }
}

/**
 * \brief Parse a broken-down time into a millisecond timestamp.
 *
 * Any millisecond value should already be present in \a timestamp.
 *
 * \param [in] split the broken-down time
 * \param [in,out] timestamp the timestamp
 * \return #RBRGEN4_SUCCESS when the timestamp is successfully parsed
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the time is invalid
 */
static RBRGen4Error RBRGen4DateTime_parse(struct tm *split, RBRGen4DateTime *timestamp)
{
    /* struct tm/mktime() expects years to be counted from 1900... */
    split->tm_year -= 1900;
    /* ...and months to be 0-based. */
    split->tm_mon -= 1;

    /* Sanity check. */
    if (split->tm_year < 100 || split->tm_year >= 200 || split->tm_mon > 11 ||
        split->tm_mday > 31 || split->tm_hour > 23 || split->tm_min > 59 ||
        split->tm_sec > 59 /* Instrument doesn't know about leap seconds. */
        || *timestamp > 999) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBRGen4DateTime_initializeOffset();

    *timestamp += (((RBRGen4DateTime) mktime(split)) * 1000) + localTimeOffset;

    if (*timestamp < RBRGEN4_DATETIME_MIN || *timestamp > RBRGEN4_DATETIME_MAX) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4DateTime_parseSampleTime(const char *s, RBRGen4DateTime *timestamp, char **end)
{
    *timestamp = 0;
    if (end != NULL) {
        *end = NULL;
    }

    int32_t timestampLength = 0;
    struct tm split = {0};
    int milliseconds;

    if (sscanf(s,
               RBRGen4DateTime_sampleScanFormat,
               &split.tm_year,
               &split.tm_mon,
               &split.tm_mday,
               &split.tm_hour,
               &split.tm_min,
               &split.tm_sec,
               &milliseconds,
               &timestampLength) == 7) {
        *timestamp = milliseconds;
        RBR_TRY(RBRGen4DateTime_parse(&split, timestamp));
    }
    /* A bare count of milliseconds must make up the whole token so that a
     * reading is never mistaken for one. The sscanf() of some embedded C
     * libraries, newlib-nano's among them, reads no 64-bit integer. */
    else {
        char *elapsedEnd;
        int64_t elapsed = strtoll(s, &elapsedEnd, 10);
        if (elapsedEnd == s || (*elapsedEnd != PARAMETER_SEPARATOR_L4 && *elapsedEnd != '\0')) {
            return RBRGEN4_INVALID_PARAMETER_VALUE;
        }
        *timestamp = elapsed;
        timestampLength = (int32_t) (elapsedEnd - s);
    }

    if (end != NULL) {
        *end = (char *) s + timestampLength;
    }

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4DateTime_parseScheduleTime(const char *s, RBRGen4DateTime *timestamp,
                                               char **end)
{
    *timestamp = 0;
    if (end != NULL) {
        *end = NULL;
    }

    int32_t timestampLength;
    struct tm split = {0};
    if (sscanf(s,
               RBRGen4DateTime_scheduleScanFormat,
               &split.tm_year,
               &split.tm_mon,
               &split.tm_mday,
               &split.tm_hour,
               &split.tm_min,
               &split.tm_sec,
               &timestampLength) < 6) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBR_TRY(RBRGen4DateTime_parse(&split, timestamp));
    if (end != NULL) {
        *end = (char *) s + timestampLength;
    }

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_appendDateTime(RBRGen4 *conn, RBRGen4DateTime timestamp)
{
    time_t t = timestamp / 1000;
    struct tm *split = gmtime(&t);
    return RBRGen4_appendCommand(conn,
                                 RBRGen4DateTime_scheduleFormat,
                                 split->tm_year + 1900,
                                 split->tm_mon + 1,
                                 split->tm_mday,
                                 split->tm_hour,
                                 split->tm_min,
                                 split->tm_sec);
}

char *RBRGen4_splitListValue(char *value)
{
    char *nextValue = strchr(value, ARRAY_SEPARATOR_L4);

    if (nextValue != NULL) {
        *nextValue = '\0';
        ++nextValue;
    }

    return nextValue;
}

RBRGen4Error RBRGen4_copyList(char *entries, int32_t entrySize, int32_t size, int32_t *len,
                              char *value)
{
    RBRGen4Error err = RBRGEN4_SUCCESS;
    *len = 0;

    if (strcmp(value, RBRGEN4_EMPTY_LIST) == 0) {
        return RBRGEN4_SUCCESS;
    }

    while (value != NULL) {
        if (*len >= size) {
            return RBRGEN4_TRUNCATED;
        }

        char *nextValue = RBRGen4_splitListValue(value);

        int32_t length =
            snprintf(entries + (size_t) *len * (size_t) entrySize, (size_t) entrySize, "%s", value);
        if (length < 0 || length >= entrySize) {
            err = RBRGEN4_TRUNCATED;
        }
        ++*len;

        value = nextValue;
    }

    return err;
}

int64_t RBRGen4_parseInteger(const char *value)
{
    if (strcmp(value, RBRGEN4_NOT_SET_NUMBER) == 0) {
        return RBRGEN4_NOT_SET;
    }

    return strtoll(value, NULL, 10);
}

float RBRGen4_parseReal(const char *value)
{
    if (strcmp(value, RBRGEN4_NOT_SET_NUMBER) == 0) {
        return NAN;
    }

    return (float) RBRGen4_parseDouble(value, NULL);
}

double RBRGen4_parseDoubleInLocale(const char *value, char **end)
{
    const char *point = localeconv()->decimal_point;
    int32_t pointLength = (int32_t) strlen(point);
    char copy[40];
    int32_t length = 0;
    for (const char *c = value; *c != '\0' && *c != PARAMETER_SEPARATOR_L4; ++c) {
        int32_t needed = *c == '.' ? pointLength : 1;
        if (needed < 1 || length + needed >= (int32_t) sizeof(copy)) {
            break;
        }
        if (*c == '.') {
            memcpy(copy + length, point, (size_t) needed);
        } else {
            copy[length] = *c;
        }
        length += needed;
    }
    copy[length] = '\0';

    char *copyEnd;
    double result = strtod(copy, &copyEnd);

    /* Map where the parse stopped in the copy back to the number. */
    const char *stop = value;
    for (int32_t at = 0; at < copyEnd - copy; ++stop) {
        at += *stop == '.' ? pointLength : 1;
    }
    *end = (char *) stop;
    return result;
}

double RBRGen4_parseDouble(const char *value, char **end)
{
    char *stop;
    double result = strtod(value, &stop);
    if (*stop == '.') {
        result = RBRGen4_parseDoubleInLocale(value, &stop);
    }
    if (end != NULL) {
        *end = stop;
    }
    return result;
}

RBRGen4Error RBRGen4_appendInteger(RBRGen4 *conn, const char *key, int64_t value)
{
    /* The longest is INT64_MIN: 19 digits and a sign. */
    char text[21];
    char *start = text + sizeof(text) - 1;
    /* Negated as unsigned, which INT64_MIN does not overflow. */
    uint64_t rest = value < 0 ? 0 - (uint64_t) value : (uint64_t) value;

    *start = '\0';
    do {
        *--start = (char) ('0' + rest % 10);
        rest /= 10;
    } while (rest != 0);
    if (value < 0) {
        *--start = '-';
    }

    return RBRGen4_appendCommand(conn, " %s=%s", key, start);
}

/** \brief The significant digits a real is sent with: enough to tell any two floats apart. */
#define REAL_DIGITS     9
/** \brief The smallest integer of REAL_DIGITS digits. */
#define REAL_DIGITS_MIN 100000000
/** \brief The size of the longest real before its exponent, `-0.000123456789`, terminated. */
#define REAL_TEXT_SIZE  16

/**
 * \brief Round a real to REAL_DIGITS significant digits.
 *
 * A double carries far more digits than are kept, so the error of scaling it
 * is too small to turn the digits into those of another float.
 *
 * \param [in] magnitude the real; finite, and more than zero
 * \param [out] exponent the power of ten of the first digit
 * \return the digits, as an integer
 */
static uint32_t RBRGen4_roundReal(double magnitude, int32_t *exponent)
{
    *exponent = REAL_DIGITS - 1;
    while (magnitude >= REAL_DIGITS_MIN * 10.0) {
        magnitude /= 10;
        ++*exponent;
    }
    while (magnitude < REAL_DIGITS_MIN) {
        magnitude *= 10;
        --*exponent;
    }

    uint32_t digits = (uint32_t) (magnitude + 0.5);
    if (digits == REAL_DIGITS_MIN * 10U) {
        /* Rounding up carried into another digit. */
        digits = REAL_DIGITS_MIN;
        ++*exponent;
    }

    return digits;
}

RBRGen4Error RBRGen4_appendReal(RBRGen4 *conn, const char *key, float value)
{
    char text[REAL_TEXT_SIZE];
    char *end = text;

    /* The sign of a negative zero is written too. */
    if (signbit(value)) {
        *end++ = '-';
    }
    if (isnan(value) || isinf(value)) {
        strcpy(end, isnan(value) ? SAMPLE_NAN : SAMPLE_INF);
        return RBRGen4_appendCommand(conn, " %s=%s", key, text);
    }

    int32_t exponent = 0;
    uint32_t rest = 0;
    if (value != 0) {
        rest = RBRGen4_roundReal(fabs((double) value), &exponent);
    }

    char digits[REAL_DIGITS];
    int32_t last = 0;
    for (int32_t i = REAL_DIGITS - 1; i >= 0; --i) {
        digits[i] = (char) ('0' + rest % 10);
        rest /= 10;
        if (last == 0 && digits[i] != '0') {
            last = i;
        }
    }

    /* The digit before the period: the units, unless an exponent moves it to
     * the first digit. Below 1 it is a zero before the first digit. */
    bool scientific = exponent < -4 || exponent >= REAL_DIGITS;
    int32_t units = scientific ? 0 : exponent;
    for (int32_t i = units < 0 ? units : 0; i <= units || i <= last; ++i) {
        *end++ = i < 0 ? '0' : digits[i];
        if (i == units && i < last) {
            *end++ = '.';
        }
    }
    *end = '\0';

    RBR_TRY(RBRGen4_appendCommand(conn, " %s=%s", key, text));
    return scientific ? RBRGen4_appendCommand(conn, "e%+03d", (int) exponent) : RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_copyNullable(char *destination, int32_t size, const char *value)
{
    if (strcmp(value, RBRGEN4_NOT_SET_LABEL) == 0) {
        value = "";
    }

    int32_t length = snprintf(destination, (size_t) size, "%s", value);
    return length < size ? RBRGEN4_SUCCESS : RBRGEN4_TRUNCATED;
}
