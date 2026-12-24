/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file RBRGen4Memory.c
 *
 * \brief Library implementation.
 */

/* Required for memcpy, memset, strcmp. */
#include <string.h>
/* Required for snprintf. */
#include <stdio.h>
/* Required for strtoll. */
#include <stdlib.h>

#include "RBRGen4.h"
#include "RBRGen4Internal.h"
#include "RBRGen4Memory.h"

const char *RBRGen4StorageAccess_name(RBRGen4StorageAccess access)
{
    switch (access) {
    case RBRGEN4_STORAGE_ACCESS_INSTRUMENT:
        return "instrument";
    case RBRGEN4_STORAGE_ACCESS_USBHOST:
        return "usbhost";
    case RBRGEN4_UNKNOWN_STORAGE_ACCESS:
    default:
        return "unknown";
    }
}

RBRGen4Error RBRGen4_getStorage(RBRGen4 *conn, RBRGen4Storage *storage)
{
    memset(storage, 0, sizeof(RBRGen4Storage));
    storage->access = RBRGEN4_UNKNOWN_STORAGE_ACCESS;

    RBR_TRY(RBRGen4_converse(conn, "storage"));

    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "used") == 0) {
            storage->used = strtoll(parameter.value, NULL, 10);
        } else if (strcmp(parameter.key, "remaining") == 0) {
            storage->remaining = strtoll(parameter.value, NULL, 10);
        } else if (strcmp(parameter.key, "size") == 0) {
            storage->size = strtoll(parameter.value, NULL, 10);
        } else if (strcmp(parameter.key, "access") == 0) {
            for (int i = 0; i < RBRGEN4_STORAGE_ACCESS_COUNT; i++) {
                if (strcmp(parameter.value, RBRGen4StorageAccess_name(i)) == 0) {
                    storage->access = i;
                    break;
                }
            }
        }
    }

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_setStorage(RBRGen4 *conn, const RBRGen4Storage *storage)
{
    if (storage->access >= RBRGEN4_STORAGE_ACCESS_COUNT) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    return RBRGen4_converse(conn, "storage access=%s", RBRGen4StorageAccess_name(storage->access));
}

const char *RBRGen4DatasetStatus_name(RBRGen4DatasetStatus status)
{
    switch (status) {
    case RBRGEN4_DATASET_STATUS_OPEN:
        return "open";
    case RBRGEN4_DATASET_STATUS_CLOSED:
        return "closed";
    case RBRGEN4_UNKNOWN_DATASET_STATUS:
    default:
        return "unknown";
    }
}

/**
 * \brief Set every member of a dataset but its label to what it reads as when
 * the instrument does not report it.
 *
 * \param [in,out] entry the RBRGen4Dataset
 */
static void RBRGen4Dataset_reset(void *entry)
{
    RBRGen4Dataset *dataset = entry;

    RBR_RESET_EXCEPT(dataset, label);
    dataset->status = RBRGEN4_UNKNOWN_DATASET_STATUS;
}

RBR_ASSERT_LABEL_FIRST(RBRGen4Dataset);

RBRGen4Error RBRGen4_getDatasetPool(RBRGen4 *conn, RBRGen4DatasetPool *datasetPool)
{
    return RBRGen4_getResetPool(conn,
                                "dataset",
                                (char *) datasetPool->pool,
                                (int32_t) sizeof(*datasetPool->pool),
                                datasetPool->size,
                                &datasetPool->len,
                                RBRGen4Dataset_reset);
}

RBRGen4Error RBRGen4_getDatasetCount(RBRGen4 *conn, int32_t *count)
{
    return RBRGen4_getInt(conn, "dataset", "count", count);
}

RBRGen4Error RBRGen4_getDatasetMaxCount(RBRGen4 *conn, int32_t *maxCount)
{
    return RBRGen4_getInt(conn, "dataset", "maxcount", maxCount);
}

RBRGen4Error RBRGen4_getDataset(RBRGen4 *conn, RBRGen4Dataset *dataset,
                                RBRGen4LabelList *scheduleList)
{
    if (!RBRGen4_isLabel(dataset->label) ||
        (scheduleList != NULL && (scheduleList->labels == NULL || scheduleList->size <= 0))) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    RBRGen4Dataset_reset(dataset);
    if (scheduleList != NULL) {
        scheduleList->len = 0;
    }

    RBR_TRY(RBRGen4_converse(conn, "dataset %s", dataset->label));

    RBRGen4Error err = RBRGEN4_SUCCESS;
    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "status") == 0) {
            for (int i = 0; i < RBRGEN4_DATASET_STATUS_COUNT; i++) {
                if (strcmp(parameter.value, RBRGen4DatasetStatus_name(i)) == 0) {
                    dataset->status = i;
                    break;
                }
            }
        } else if (strcmp(parameter.key, "schedulelist") == 0 && scheduleList != NULL) {
            err = RBRGen4_copyLabelList(scheduleList, parameter.value);
        } else if (strcmp(parameter.key, "bytecount") == 0) {
            dataset->byteCount = strtoll(parameter.value, NULL, 10);
        }
    }

    return err;
}

/**
 * \brief Parse the counts out of a `dataset` block query response.
 *
 * A count the caller does not expect for the block type is passed as NULL
 * and left unparsed.
 */
static void RBRGen4_parseDatasetBlockResponse(RBRGen4 *conn, int64_t *byteCount,
                                              int64_t *sampleCount, int64_t *eventCount)
{
    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (byteCount != NULL && strcmp(parameter.key, "bytecount") == 0) {
            *byteCount = strtoll(parameter.value, NULL, 10);
        } else if (sampleCount != NULL && strcmp(parameter.key, "samplecount") == 0) {
            *sampleCount = strtoll(parameter.value, NULL, 10);
        } else if (eventCount != NULL && strcmp(parameter.key, "eventcount") == 0) {
            *eventCount = strtoll(parameter.value, NULL, 10);
        }
    }
}

RBRGen4Error RBRGen4_getDatasetMetaBlock(RBRGen4 *conn, const RBRGen4Dataset *dataset,
                                         RBRGen4DatasetMetaBlock *block)
{
    if (!RBRGen4_isLabel(dataset->label)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    memset(block, 0, sizeof(RBRGen4DatasetMetaBlock));

    RBR_TRY(RBRGen4_converse(conn, "dataset %s/meta", dataset->label));

    RBRGen4_parseDatasetBlockResponse(conn, &block->byteCount, NULL, NULL);

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_getDatasetScheduleBlock(RBRGen4 *conn, const RBRGen4Dataset *dataset,
                                             const char *scheduleLabel,
                                             RBRGen4DatasetScheduleBlock *block)
{
    if (!RBRGen4_isLabel(dataset->label) || !RBRGen4_isLabel(scheduleLabel)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    memset(block, 0, sizeof(RBRGen4DatasetScheduleBlock));

    RBR_TRY(RBRGen4_converse(conn, "dataset %s/%s", dataset->label, scheduleLabel));

    RBRGen4_parseDatasetBlockResponse(conn, &block->byteCount, NULL, NULL);

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_getDatasetScheduleEventsBlock(RBRGen4 *conn, const RBRGen4Dataset *dataset,
                                                   const char *scheduleLabel,
                                                   RBRGen4DatasetEventsBlock *block)
{
    if (!RBRGen4_isLabel(dataset->label) || !RBRGen4_isLabel(scheduleLabel)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    memset(block, 0, sizeof(RBRGen4DatasetEventsBlock));

    RBR_TRY(RBRGen4_converse(conn, "dataset %s/%s/events", dataset->label, scheduleLabel));

    RBRGen4_parseDatasetBlockResponse(conn, &block->byteCount, NULL, &block->eventCount);

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_getDatasetScheduleDataBlock(RBRGen4 *conn, const RBRGen4Dataset *dataset,
                                                 const char *scheduleLabel,
                                                 RBRGen4DatasetDataBlock *block)
{
    if (!RBRGen4_isLabel(dataset->label) || !RBRGen4_isLabel(scheduleLabel)) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    memset(block, 0, sizeof(RBRGen4DatasetDataBlock));

    RBR_TRY(RBRGen4_converse(conn, "dataset %s/%s/data", dataset->label, scheduleLabel));

    RBRGen4_parseDatasetBlockResponse(conn, &block->byteCount, &block->sampleCount, NULL);

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_deleteDataset(RBRGen4 *conn, const char *label)
{
    return RBRGen4_poolAction(conn, "dataset", "delete", label);
}

RBRGen4Error RBRGen4_deleteDatasetAll(RBRGen4 *conn)
{
    return RBRGen4_poolDeleteAll(conn, "dataset");
}

const char *RBRGen4DownloadDataUnit_name(RBRGen4DownloadDataUnit unit)
{
    switch (unit) {
    case RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES:
        return "bytes";
    case RBRGEN4_DOWNLOAD_DATA_UNIT_SAMPLES:
        return "samples";
    case RBRGEN4_UNKNOWN_DOWNLOAD_DATA_UNIT:
    default:
        return "unknown";
    }
}

const char *RBRGen4DownloadEventsUnit_name(RBRGen4DownloadEventsUnit unit)
{
    switch (unit) {
    case RBRGEN4_DOWNLOAD_EVENTS_UNIT_BYTES:
        return "bytes";
    case RBRGEN4_DOWNLOAD_EVENTS_UNIT_EVENTS:
        return "events";
    case RBRGEN4_UNKNOWN_DOWNLOAD_EVENTS_UNIT:
    default:
        return "unknown";
    }
}

/**
 * \brief Keep retrying reads until we retrieve a fixed amount of data.
 *
 * This function first drains data out of RBRGen4Environment.response,
 * then begins to read from the instrument. As a result, \a data must not be
 * RBRGen4Environment.response, unless that holds nothing!
 *
 * \param [in] conn the instrument connection
 * \param [out] data the buffer to write into
 * \param [in] size the amount of data to write into the buffer
 * \return #RBRGEN4_SUCCESS when \a size bytes have been read
 * \return #RBRGEN4_TIMEOUT when nothing arrives for RBRGen4.commandTimeout
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 */
static RBRGen4Error RBRGen4_fixedRead(RBRGen4 *conn, void *data, int64_t size)
{
    int64_t bufferLength = 0;
    int32_t readLength;

    /* Can we steal from the response buffer? */
    if (conn->lastResponseLength < conn->responseBufferLength) {
        readLength = conn->responseBufferLength - conn->lastResponseLength;
        if (readLength > size) {
            readLength = (int32_t) size;
        }

        memcpy(
            data, ((uint8_t *) conn->environment.response) + conn->lastResponseLength, readLength);

        bufferLength = readLength;
        conn->lastResponseLength += readLength;
    }

    /* Now poll the instrument. A large transfer takes far longer than any
     * timeout, so only the time since its last byte counts. */
    RBRGen4DateTime lastByteTime;
    RBR_TRY(conn->environment.time(conn, &lastByteTime));
    while (bufferLength < size) {
        readLength = size - bufferLength > INT32_MAX ? INT32_MAX : (int32_t) (size - bufferLength);

        RBR_TRY(conn->environment.read(conn, ((uint8_t *) data) + bufferLength, &readLength));

        RBRGen4DateTime now;
        RBR_TRY(conn->environment.time(conn, &now));
        if (readLength > 0) {
            bufferLength += readLength;
            lastByteTime = now;
        } else if (now - lastByteTime > conn->commandTimeout) {
            return RBRGEN4_TIMEOUT;
        }
    }

    return RBRGEN4_SUCCESS;
}

/**
 * \brief Read data off the link and discard it.
 *
 * The data goes through RBRGen4Environment.response, whose last response is
 * lost once the data goes past what the buffer holds. The command buffer is
 * left alone: it still holds the command whose reply is awaited.
 *
 * \param [in] conn the instrument connection
 * \param [in] size the amount of data to discard
 * \return as RBRGen4_fixedRead()
 */
static RBRGen4Error RBRGen4_drain(RBRGen4 *conn, int64_t size)
{
    int32_t buffered = conn->responseBufferLength - conn->lastResponseLength;
    if (size < buffered) {
        /* What follows the data stays, for the next response. */
        conn->lastResponseLength += size > 0 ? (int32_t) size : 0;
        return RBRGEN4_SUCCESS;
    }

    size -= buffered;
    RBRGen4_resetResponseBuffer(conn);
    while (size > 0) {
        int64_t chunk =
            size > conn->environment.responseCapacity ? conn->environment.responseCapacity : size;
        RBR_TRY(RBRGen4_fixedRead(conn, conn->environment.response, chunk));
        size -= chunk;
    }

    return RBRGEN4_SUCCESS;
}

/**
 * \brief Parse a download's echo.
 *
 * The echo always reports `bytecount`; when \a countKey is not `bytecount`,
 * the count in the requested unit is reported under \a countKey as well. It
 * repeats the start offset as it was sent.
 *
 * \param [in] conn the instrument connection
 * \param [in] countKey the count key sent with the command
 * \param [in] startKey the start key sent with the command
 * \param [in] start the offset sent with the command
 * \param [in,out] count the count reported under \a countKey, if it is
 * \param [in,out] byteCount the byte count reported
 * \return whether the echo answers the request: false when it reports another
 *         offset, or one in another unit, as the late reply to an earlier
 *         download does
 */
static bool RBRGen4_parseDownloadEcho(RBRGen4 *conn, const char *countKey, const char *startKey,
                                      int64_t start, int64_t *count, int64_t *byteCount)
{
    static const char *const startKeys[] = {"bytestart", "samplestart", "eventstart"};

    bool matches = true;
    char *command = NULL;
    RBRGen4ResponseParameter parameter;
    while (true) {
        RBRGen4_parseResponse(conn, &command, &parameter);

        if (parameter.key == NULL || parameter.value == NULL) {
            break;
        } else if (strcmp(parameter.key, "bytecount") == 0) {
            *byteCount = strtoll(parameter.value, NULL, 10);
        }

        if (strcmp(parameter.key, countKey) == 0) {
            *count = strtoll(parameter.value, NULL, 10);
        }

        for (size_t i = 0; i < sizeof(startKeys) / sizeof(startKeys[0]); ++i) {
            if (strcmp(parameter.key, startKeys[i]) == 0) {
                matches = strcmp(parameter.key, startKey) == 0 &&
                          strtoll(parameter.value, NULL, 10) == start;
            }
        }
    }

    return matches;
}

/**
 * \brief Perform a download once its command has been answered: parse the
 * echo, read the binary transfer, and verify its trailing CRC.
 *
 * The reply to an earlier download of the same path, one which timed out, has
 * the same echo but for its start offset. Its transfer is read off the link,
 * and the reply to this one is awaited for RBRGen4.commandTimeout more.
 *
 * \param [in] conn the instrument connection
 * \param [in] countKey the count key sent with the command
 * \param [in,out] count the requested amount; updated to the amount reported
 * \param [in] startKey the start key sent with the command
 * \param [in] start the offset sent with the command
 * \param [out] byteCount the byte count reported
 * \param [out] data the buffer receiving the transfer
 * \param [in] dataSize the capacity of \a data in bytes
 * \return #RBRGEN4_SUCCESS when the transfer is read and its CRC matches
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a line met after a late reply does not fit the response
 *         buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error after a late reply
 * \return #RBRGEN4_BUFFER_TOO_SMALL when the response byte count exceeds \a dataSize
 * \return #RBRGEN4_CHECKSUM_ERROR when the transfer fails its CRC check, or the echo reports a
 *         negative byte count
 */
static RBRGen4Error RBRGen4_downloadDatasetCommon(RBRGen4 *conn, const char *countKey,
                                                  int64_t *count, const char *startKey,
                                                  int64_t start, int64_t *byteCount, void *data,
                                                  int64_t dataSize)
{
    /* The caller's request is updated only by its own reply, so that it can be
     * made again if that never comes. */
    int64_t reportedCount = *count;
    int64_t reportedByteCount = *byteCount;

    RBRGen4DateTime waitStart;
    RBR_TRY(conn->environment.time(conn, &waitStart));
    while (!RBRGen4_parseDownloadEcho(
        conn, countKey, startKey, start, &reportedCount, &reportedByteCount)) {
        /* A long transfer must not use up the wait for the reply behind it,
         * and an endless stream of them must not hold the call: only the time
         * outside the transfers counts. */
        RBRGen4DateTime drainStart;
        RBRGen4DateTime drainEnd;
        RBR_TRY(conn->environment.time(conn, &drainStart));
        RBR_TRY(RBRGen4_drain(conn, reportedByteCount + (int64_t) sizeof(uint16_t)));
        RBR_TRY(conn->environment.time(conn, &drainEnd));
        waitStart += drainEnd - drainStart;

        reportedCount = *count;
        reportedByteCount = *byteCount;
        RBR_TRY(RBRGen4_awaitReply(conn, false, &waitStart, conn->commandTimeout));
    }
    if (reportedByteCount < 0) {
        /* The echo has no CRC of its own: this one was damaged on the link. */
        return RBRGEN4_CHECKSUM_ERROR;
    }
    *count = reportedCount;
    *byteCount = reportedByteCount;

    if (*byteCount > dataSize) {
        /*
         * We requested more data than we have room for, so we need to drain
         * all data buffered on the link, CRC included, before we can return an
         * error. Otherwise, the next conversation with the instrument would
         * read it.
         */
        RBR_TRY(RBRGen4_drain(conn, *byteCount + (int64_t) sizeof(uint16_t)));
        return RBRGEN4_BUFFER_TOO_SMALL;
    }

    RBR_TRY(RBRGen4_fixedRead(conn, data, *byteCount));

    /* The instrument transmits the 16-bit CRC most significant byte first. */
    uint8_t crc[2];
    RBR_TRY(RBRGen4_fixedRead(conn, crc, 2));

    uint16_t reportedCrc = (uint16_t) ((crc[0] << 8) | crc[1]);
    if (RBRGen4_calculateCrc(data, *byteCount) != reportedCrc) {
        return RBRGEN4_CHECKSUM_ERROR;
    }

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_downloadDatasetScheduleData(RBRGen4 *conn, const RBRGen4Dataset *dataset,
                                                 const char *scheduleLabel,
                                                 RBRGen4DownloadData *download)
{
    if (!RBRGen4_isLabel(dataset->label) || !RBRGen4_isLabel(scheduleLabel) ||
        (download->unit != RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES &&
         download->unit != RBRGEN4_DOWNLOAD_DATA_UNIT_SAMPLES) ||
        download->count < 0 || download->start < 0 || download->data == NULL) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    bool bytes = download->unit == RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES;
    const char *countKey = bytes ? "bytecount" : "samplecount";

    download->byteCount = 0;

    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn, "download %s/%s/data", dataset->label, scheduleLabel));
    RBR_TRY(RBRGen4_appendInteger(conn, countKey, download->count));
    RBR_TRY(RBRGen4_appendInteger(conn, bytes ? "bytestart" : "samplestart", download->start));
    RBR_TRY(RBRGen4_converseBuffer(conn));

    RBR_TRY(RBRGen4_downloadDatasetCommon(conn,
                                          countKey,
                                          &download->count,
                                          bytes ? "bytestart" : "samplestart",
                                          download->start,
                                          &download->byteCount,
                                          download->data,
                                          download->dataSize));

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_downloadDatasetScheduleEvents(RBRGen4 *conn, const RBRGen4Dataset *dataset,
                                                   const char *scheduleLabel,
                                                   RBRGen4DownloadEvents *download)
{
    if (!RBRGen4_isLabel(dataset->label) || !RBRGen4_isLabel(scheduleLabel) ||
        (download->unit != RBRGEN4_DOWNLOAD_EVENTS_UNIT_BYTES &&
         download->unit != RBRGEN4_DOWNLOAD_EVENTS_UNIT_EVENTS) ||
        download->count < 0 || download->start < 0 || download->data == NULL) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    bool bytes = download->unit == RBRGEN4_DOWNLOAD_EVENTS_UNIT_BYTES;
    const char *countKey = bytes ? "bytecount" : "eventcount";

    download->byteCount = 0;

    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn, "download %s/%s/events", dataset->label, scheduleLabel));
    RBR_TRY(RBRGen4_appendInteger(conn, countKey, download->count));
    RBR_TRY(RBRGen4_appendInteger(conn, bytes ? "bytestart" : "eventstart", download->start));
    RBR_TRY(RBRGen4_converseBuffer(conn));

    RBR_TRY(RBRGen4_downloadDatasetCommon(conn,
                                          countKey,
                                          &download->count,
                                          bytes ? "bytestart" : "eventstart",
                                          download->start,
                                          &download->byteCount,
                                          download->data,
                                          download->dataSize));

    return RBRGEN4_SUCCESS;
}

RBRGen4Error RBRGen4_downloadDatasetMeta(RBRGen4 *conn, const RBRGen4Dataset *dataset,
                                         RBRGen4DownloadMeta *download)
{
    if (!RBRGen4_isLabel(dataset->label) || download->count < 0 || download->start < 0 ||
        download->data == NULL) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }

    download->byteCount = 0;

    RBRGen4_beginCommand(conn);
    RBR_TRY(RBRGen4_appendCommand(conn, "download %s/meta", dataset->label));
    RBR_TRY(RBRGen4_appendInteger(conn, "bytecount", download->count));
    RBR_TRY(RBRGen4_appendInteger(conn, "bytestart", download->start));
    RBR_TRY(RBRGen4_converseBuffer(conn));

    RBR_TRY(RBRGen4_downloadDatasetCommon(conn,
                                          "bytecount",
                                          &download->count,
                                          "bytestart",
                                          download->start,
                                          &download->byteCount,
                                          download->data,
                                          download->dataSize));

    return RBRGEN4_SUCCESS;
}

/* CRC-CCITT */
uint16_t RBRGen4_calculateCrc(const void *data, int64_t size)
{
#define CRC_POLYNOMIAL 0x1021

    uint16_t crc = 0xFFFF;

    for (int64_t i = 0; i < size; i++) {
        uint8_t b = ((uint8_t *) data)[i];

        for (int_fast8_t j = 0; j < 8; j++) {
            uint8_t bit = ((b >> (7 - j) & 1) == 1);
            uint8_t c15 = ((crc >> 15 & 1) == 1);

            crc <<= 1;

            if (c15 ^ bit) {
                crc ^= CRC_POLYNOMIAL;
            }
        }
    }

    return crc;
}
