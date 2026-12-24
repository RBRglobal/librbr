/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-download.c
 *
 * \brief Download what posix-enable recorded, to two files in the current
 * directory:
 *
 * - <serial number>_ds_ascent_sch_asc_pt.bin, the samples of its schedule;
 * - <serial number>_ds_ascent_meta.bin, the metadata of the dataset: the
 *   channels, their order and their datatypes. Without it, the samples are
 *   bytes which mean nothing, so keep the two together.
 *
 * Changes nothing on the instrument, and overwrites no file.
 *
 * Run: ./posix-download /dev/ttyACM0
 */

/* Required for fdopen. */
#define _POSIX_C_SOURCE 200112L

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "posix-shared.h"

/* What to download: the labels posix-enable gives. */
#define DATASET  "ds_ascent"
#define SCHEDULE "sch_asc_pt"

/* A download is made in chunks, so that an error on the link costs one chunk
 * and not the whole file. */
#define CHUNK_SIZE     4096
#define CHUNK_ATTEMPTS 3

/* The two parts of the dataset this example downloads. */
typedef enum Part {
    METADATA,
    SAMPLES,
} Part;

static const RBRGen4Dataset dataset = {.label = DATASET};

static RBRGen4Error getSize(RBRGen4 *conn, Part part, int64_t *size)
{
    RBRGen4Error err;
    if (part == METADATA) {
        RBRGen4DatasetMetaBlock block;
        err = RBRGen4_getDatasetMetaBlock(conn, &dataset, &block);
        *size = block.byteCount;
    } else {
        RBRGen4DatasetDataBlock block;
        err = RBRGen4_getDatasetScheduleDataBlock(conn, &dataset, SCHEDULE, &block);
        *size = block.byteCount;
    }
    if (err) {
        return printError(conn, err, "read the size of the data");
    }
    return RBRGEN4_SUCCESS;
}

/* Ask for CHUNK_SIZE bytes from the offset `start`. The instrument sends fewer
 * at the end: `*received` is how many. */
static RBRGen4Error downloadChunk(RBRGen4 *conn, Part part, int64_t start, uint8_t *chunk,
                                  int64_t *received)
{
    RBRGen4Error err;
    if (part == METADATA) {
        RBRGen4DownloadMeta download = {
            .start = start,
            .count = CHUNK_SIZE,
            .data = chunk,
            .dataSize = CHUNK_SIZE,
        };
        err = RBRGen4_downloadDatasetMeta(conn, &dataset, &download);
        *received = download.byteCount;
    } else {
        RBRGen4DownloadData download = {
            .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES,
            .start = start,
            .count = CHUNK_SIZE,
            .data = chunk,
            .dataSize = CHUNK_SIZE,
        };
        err = RBRGen4_downloadDatasetScheduleData(conn, &dataset, SCHEDULE, &download);
        *received = download.byteCount;
    }
    return err;
}

/* Download one chunk, and try again when the link fails. */
static RBRGen4Error downloadWithRetries(RBRGen4 *conn, Part part, int64_t start, uint8_t *chunk,
                                        int64_t *received)
{
    RBRGen4Error err = RBRGEN4_TIMEOUT;
    for (int i = 0; i < CHUNK_ATTEMPTS; i++) {
        err = downloadChunk(conn, part, start, chunk, received);
        if (err != RBRGEN4_TIMEOUT && err != RBRGEN4_CHECKSUM_ERROR) {
            break;
        }
        fprintf(stderr, "\nByte %" PRId64 ": %s\n", start, RBRGen4Error_name(err));
        /* The rest of this chunk may still be on its way: let it pass before
         * asking again. */
        RBRGen4Error linkErr = resynchronise(conn);
        if (linkErr) {
            return linkErr;
        }
    }
    if (err) {
        return printError(conn, err, "download");
    }
    if (*received == 0) {
        fprintf(stderr, "\nByte %" PRId64 ": the instrument sent no data\n", start);
        return RBRGEN4_UNKNOWN_ERROR;
    }
    return RBRGEN4_SUCCESS;
}

static RBRGen4Error downloadToFile(RBRGen4 *conn, Part part, FILE *file)
{
    int64_t size;
    RBRGen4Error err = getSize(conn, part, &size);
    if (err) {
        return err;
    }

    static uint8_t chunk[CHUNK_SIZE];
    int64_t done = 0;
    while (done < size) {
        int64_t received;
        err = downloadWithRetries(conn, part, done, chunk, &received);
        if (err) {
            return err;
        }
        if (fwrite(chunk, 1, (size_t) received, file) != (size_t) received) {
            fprintf(stderr, "\nFailed to write the file: %s\n", strerror(errno));
            return RBRGEN4_CALLBACK_ERROR;
        }
        done += received;
        printf("\r%" PRId64 " of %" PRId64 " bytes", done, size);
        fflush(stdout);
    }
    printf("\n");
    return RBRGEN4_SUCCESS;
}

/* Download one part to a new file. No file is left if it fails. */
static RBRGen4Error savePart(RBRGen4 *conn, Part part, const char *filename)
{
    /* O_EXCL refuses a file which exists. */
    int fd = open(filename, O_WRONLY | O_CREAT | O_EXCL, 0644);
    FILE *file = fd < 0 ? NULL : fdopen(fd, "wb");
    if (file == NULL) {
        fprintf(stderr, "Failed to create %s: %s\n", filename, strerror(errno));
        return RBRGEN4_CALLBACK_ERROR;
    }

    printf("Downloading to %s\n", filename);
    RBRGen4Error err = downloadToFile(conn, part, file);
    if (fclose(file) != 0 && !err) {
        fprintf(stderr, "Failed to write %s: %s\n", filename, strerror(errno));
        err = RBRGEN4_CALLBACK_ERROR;
    }
    if (err) {
        remove(filename);
    }
    return err;
}

/* Save the metadata and the samples: both, or neither. */
static RBRGen4Error saveDataset(RBRGen4 *conn)
{
    /* RBRGen4_open() has read the serial number already. */
    const int32_t sn = conn->id.sn;
    char metadataFile[64];
    char samplesFile[64];
    snprintf(metadataFile, sizeof(metadataFile), "%06" PRId32 "_%s_meta.bin", sn, DATASET);
    snprintf(samplesFile, sizeof(samplesFile), "%06" PRId32 "_%s_%s.bin", sn, DATASET, SCHEDULE);

    RBRGen4Error err = savePart(conn, METADATA, metadataFile);
    if (err) {
        return err;
    }
    err = savePart(conn, SAMPLES, samplesFile);
    if (err) {
        remove(metadataFile);
    }
    return err;
}

static RBRGen4Error requireDataset(RBRGen4 *conn)
{
    RBRGen4Dataset found = dataset;
    RBRGen4Error err = RBRGen4_getDataset(conn, &found, NULL);
    if (err == RBRGEN4_HARDWARE_ERROR &&
        RBRGen4_getLastHardwareError(conn) == RBRGEN4_HARDWARE_ERROR_DATASET_NOT_FOUND) {
        fprintf(stderr, "The instrument has no dataset %s: run posix-enable first\n", DATASET);
        return err;
    }
    if (err) {
        return printError(conn, err, "read dataset " DATASET);
    }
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

    err = requireDataset(conn);
    if (err) {
        goto close;
    }
    err = saveDataset(conn);

close:
    closeInstrument(&instrument);
    return err ? EXIT_FAILURE : EXIT_SUCCESS;
}
