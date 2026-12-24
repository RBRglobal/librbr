/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file memory.c
 *
 * \brief Tests for instrument memory commands.
 */

/* Required for PRId64. */
#include <inttypes.h>

#include "tests.h"
#include "RBRGen4Memory.h"

typedef struct GetStorageTest {
    const char *response;
    RBRGen4Error expectedError;
    RBRGen4Storage expected;
} GetStorageTest;

TEST_LOGGER4(getStorage)
{
    GetStorageTest tests[] = {
        /* A bare query reports all four parameters. */
        {
            .response = "storage used=15372 remaining=61016097780 size=61016113152"
                        " access=instrument" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .used = 15372LL,
                    .remaining = 61016097780LL,
                    .size = 61016113152LL,
                    .access = RBRGEN4_STORAGE_ACCESS_INSTRUMENT,
                },
        },
        {
            .response = "storage used=1528 remaining=134216192 size=134217728"
                        " access=usbhost" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .used = 1528LL,
                    .remaining = 134216192LL,
                    .size = 134217728LL,
                    .access = RBRGEN4_STORAGE_ACCESS_USBHOST,
                },
        },
        /* An unreported parameter keeps its unset value. */
        {
            .response = "storage used=15372" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .used = 15372LL,
                    .remaining = 0LL,
                    .size = 0LL,
                    .access = RBRGEN4_UNKNOWN_STORAGE_ACCESS,
                },
        },
        /* An unrecognized access location parses to the unknown member. */
        {
            .response = "storage used=15372 remaining=61016097780 size=61016113152"
                        " access=cloud" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .used = 15372LL,
                    .remaining = 61016097780LL,
                    .size = 61016113152LL,
                    .access = RBRGEN4_UNKNOWN_STORAGE_ACCESS,
                },
        },
        /* Keys the library does not model are ignored. */
        {
            .response = "storage used=15372 remaining=61016097780 size=61016113152"
                        " access=instrument bogus=1" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .used = 15372LL,
                    .remaining = 61016097780LL,
                    .size = 61016113152LL,
                    .access = RBRGEN4_STORAGE_ACCESS_INSTRUMENT,
                },
        },
        {0},
    };

    RBRGen4Error err;
    RBRGen4Storage actual;

    for (int i = 0; tests[i].response != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getStorage(conn, &actual);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("storage" COMMAND_TERMINATOR, buffers->writeBuffer);
        TEST_ASSERT_EQ(tests[i].expected.used, actual.used, "%" PRId64);
        TEST_ASSERT_EQ(tests[i].expected.remaining, actual.remaining, "%" PRId64);
        TEST_ASSERT_EQ(tests[i].expected.size, actual.size, "%" PRId64);
        TEST_ASSERT_ENUM_EQ(tests[i].expected.access, actual.access, RBRGen4StorageAccess);
    }

    return true;
}

typedef struct SetStorageTest {
    RBRGen4StorageAccess access;
    const char *command;
    const char *response;
    RBRGen4Error expectedError;
} SetStorageTest;

TEST_LOGGER4(setStorage)
{
    SetStorageTest tests[] = {
        {
            .access = RBRGEN4_STORAGE_ACCESS_INSTRUMENT,
            .command = "storage access=instrument" COMMAND_TERMINATOR,
            .response = "storage access=instrument" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        {
            .access = RBRGEN4_STORAGE_ACCESS_USBHOST,
            .command = "storage access=usbhost" COMMAND_TERMINATOR,
            .response = "storage access=usbhost" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        /*
         * Selecting the location already in use is a warning, which the
         * library surfaces as a hardware error with the response type
         * distinguishing it.
         */
        {
            .access = RBRGEN4_STORAGE_ACCESS_INSTRUMENT,
            .command = "storage access=instrument" COMMAND_TERMINATOR,
            .response = "WRN-305 storage access already at selected location" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
        },
        /* Sentinel members are refused before the command. */
        {
            .access = RBRGEN4_STORAGE_ACCESS_COUNT,
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
        },
        {
            .access = RBRGEN4_UNKNOWN_STORAGE_ACCESS,
            .command = "",
            .response = "",
            .expectedError = RBRGEN4_INVALID_PARAMETER_VALUE,
        },
        {0},
    };

    RBRGen4Error err;

    for (int i = 0; tests[i].command != NULL; i++) {
        RBRGen4Storage storage = {
            .access = tests[i].access,
        };
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_setStorage(conn, &storage);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
    }

    return true;
}

typedef struct GetDatasetPoolTest {
    const char *response;
    RBRGen4Error expectedError;
    int32_t expectedLen;
    const char *expectedLabels[3];
} GetDatasetPoolTest;

TEST_LOGGER4(getDatasetPool)
{
    GetDatasetPoolTest tests[] = {
        {
            .response = "dataset count=3 maxcount=4 list=d1|d2|d5" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedLen = 3,
            .expectedLabels = {"d1", "d2", "d5"},
        },
        {
            .response = "dataset count=1 maxcount=20 list=DeepCove" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedLen = 1,
            .expectedLabels = {"DeepCove"},
        },
        /* An empty pool reports `none`. */
        {
            .response = "dataset count=0 maxcount=4 list=none" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedLen = 0,
            .expectedLabels = {NULL},
        },
        /* Keys the library does not model are ignored. */
        {
            .response = "dataset count=1 maxcount=4 list=d1 bogus=1" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedLen = 1,
            .expectedLabels = {"d1"},
        },
        {0},
    };

    RBRGen4Error err;
    RBRGEN4_DATASET_POOL_DECL(actual, 3);

    for (int i = 0; tests[i].response != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getDatasetPool(conn, &actual);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("dataset" COMMAND_TERMINATOR, buffers->writeBuffer);
        TEST_ASSERT_EQ(tests[i].expectedLen, actual.len, "%" PRId32);
        for (int32_t dataset = 0; dataset < actual.len; dataset++) {
            TEST_ASSERT_STR_EQ(tests[i].expectedLabels[dataset], actual.pool[dataset].label);
            /* The pool reports labels alone: a status not read is not `open`. */
            TEST_ASSERT_ENUM_EQ(
                RBRGEN4_UNKNOWN_DATASET_STATUS, actual.pool[dataset].status, RBRGen4DatasetStatus);
        }
    }

    /* A pool which cannot hold every dataset is truncated and reported. */
    RBRGen4DatasetPool shortPool = {
        .size = 2,
        .pool = actualBuffer,
    };
    TestIOBuffers_init(buffers, "dataset count=3 maxcount=4 list=d1|d2|d5" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_getDatasetPool(conn, &shortPool);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, shortPool.len, "%" PRId32);
    TEST_ASSERT_STR_EQ("d1", shortPool.pool[0].label);
    TEST_ASSERT_STR_EQ("d2", shortPool.pool[1].label);
    TEST_ASSERT_ENUM_EQ(
        RBRGEN4_UNKNOWN_DATASET_STATUS, shortPool.pool[1].status, RBRGen4DatasetStatus);

    return true;
}

typedef struct GetDatasetTest {
    const char *response;
    RBRGen4Error expectedError;
    RBRGen4Dataset expected;
    int32_t expectedScheduleCount;
    const char *expectedScheduleList[2];
} GetDatasetTest;

/* A schedule list given without storage is refused before anything is sent. */
TEST_LOGGER4(datasetScheduleListRejectsMissingStorage)
{
    RBRGen4Label labels[1];
    RBRGen4LabelList lists[] = {
        {.size = 1, .labels = NULL},
        {.size = 0, .labels = labels},
        {.size = -1, .labels = labels},
    };

    for (int32_t i = 0; i < 3; ++i) {
        RBRGen4Dataset dataset = {.label = "d1"};
        TestIOBuffers_init(buffers, "", 0);
        RBRGen4Error err = RBRGen4_getDataset(conn, &dataset, &lists[i]);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("", buffers->writeBuffer);
    }

    return true;
}

/* A dataset pool without storage is refused before anything is sent. */
TEST_LOGGER4(datasetPoolRejectsMissingStorage)
{
    RBRGen4Dataset datasets[1];
    RBRGen4DatasetPool pools[] = {
        {.size = 1, .pool = NULL},
        {.size = 0, .pool = datasets},
        {.size = -1, .pool = datasets},
    };

    for (int32_t i = 0; i < 3; ++i) {
        TestIOBuffers_init(buffers, "", 0);
        RBRGen4Error err = RBRGen4_getDatasetPool(conn, &pools[i]);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("", buffers->writeBuffer);
    }

    return true;
}

/* A schedule label longer than an entry keeps what fits, and the rest of the
 * list is still read. */
TEST_LOGGER4(datasetScheduleLabelTooLong)
{
    RBRGen4Dataset dataset = {
        .label = "d1",
    };
    RBRGEN4_LABEL_LIST_DECL(scheduleList, 2);

    TestIOBuffers_init(buffers,
                       "dataset d1 status=closed schedulelist=s_abcdefghijklmnopqrstuvwxyz0123|s_b"
                       " bytecount=5604" RESPONSE_TERMINATOR,
                       0);

    RBRGen4Error err = RBRGen4_getDataset(conn, &dataset, &scheduleList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(2, scheduleList.len, "%" PRId32);
    TEST_ASSERT_STR_EQ("s_abcdefghijklmnopqrstuvwxyz012", scheduleList.labels[0]);
    TEST_ASSERT_STR_EQ("s_b", scheduleList.labels[1]);
    TEST_ASSERT_EQ((int64_t) 5604, dataset.byteCount, "%" PRId64);

    return true;
}

TEST_LOGGER4(getDatasetCount)
{
    int32_t count = -1;

    TestIOBuffers_init(buffers, "dataset count=3" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getDatasetCount(conn, &count);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("dataset count" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(3, count, "%" PRId32);

    return true;
}

TEST_LOGGER4(getDatasetMaxCount)
{
    int32_t maxCount = -1;

    TestIOBuffers_init(buffers, "dataset maxcount=20" RESPONSE_TERMINATOR, 0);

    RBRGen4Error err = RBRGen4_getDatasetMaxCount(conn, &maxCount);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("dataset maxcount" COMMAND_TERMINATOR, buffers->writeBuffer);
    TEST_ASSERT_EQ(20, maxCount, "%" PRId32);

    return true;
}

TEST_LOGGER4(getDataset)
{
    GetDatasetTest tests[] = {
        {
            .response =
                "dataset d1 status=open schedulelist=sch_1 bytecount=1102" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .label = "d1",
                    .status = RBRGEN4_DATASET_STATUS_OPEN,
                    .byteCount = 1102LL,
                },
            .expectedScheduleCount = 1,
            .expectedScheduleList = {"sch_1"},
        },
        {
            .response = "dataset d1 status=closed schedulelist=tides_schedule|DO_schedule"
                        " bytecount=3749498" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .label = "d1",
                    .status = RBRGEN4_DATASET_STATUS_CLOSED,
                    .byteCount = 3749498LL,
                },
            .expectedScheduleCount = 2,
            .expectedScheduleList = {"tides_schedule", "DO_schedule"},
        },
        /* A value the library does not model parses to the unknown member. */
        {
            .response =
                "dataset d1 status=bogus schedulelist=sch_1 bytecount=0" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expected =
                {
                    .label = "d1",
                    .status = RBRGEN4_UNKNOWN_DATASET_STATUS,
                    .byteCount = 0LL,
                },
            .expectedScheduleCount = 1,
            .expectedScheduleList = {"sch_1"},
        },
        /* A dataset which does not exist is a hardware error. */
        {
            .response = "ERR-304 dataset not found: 'd1'" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expected =
                {
                    .label = "d1",
                    .status = RBRGEN4_UNKNOWN_DATASET_STATUS,
                    .byteCount = 0LL,
                },
            .expectedScheduleCount = 0,
            .expectedScheduleList = {NULL},
        },
        {0},
    };

    RBRGen4Error err;

    for (int i = 0; tests[i].response != NULL; i++) {
        RBRGen4Dataset actual = {
            .label = "d1",
        };
        RBRGEN4_LABEL_LIST_DECL(scheduleList, 2);
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getDataset(conn, &actual, &scheduleList);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ("dataset d1" COMMAND_TERMINATOR, buffers->writeBuffer);
        TEST_ASSERT_ENUM_EQ(tests[i].expected.status, actual.status, RBRGen4DatasetStatus);
        TEST_ASSERT_EQ(tests[i].expectedScheduleCount, scheduleList.len, "%" PRId32);
        for (int32_t schedule = 0; schedule < tests[i].expectedScheduleCount; schedule++) {
            TEST_ASSERT_STR_EQ(tests[i].expectedScheduleList[schedule],
                               scheduleList.labels[schedule]);
        }
        TEST_ASSERT_EQ(tests[i].expected.byteCount, actual.byteCount, "%" PRId64);
    }

    /* An empty label is refused before the command. */
    RBRGen4Dataset unlabelled = {
        .label = "",
    };
    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_getDataset(conn, &unlabelled, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    /* The schedule list may be skipped. */
    RBRGen4Dataset unlisted = {
        .label = "d1",
    };
    TestIOBuffers_init(
        buffers,
        "dataset d1 status=closed schedulelist=sch_1 bytecount=1144" RESPONSE_TERMINATOR,
        0);
    err = RBRGen4_getDataset(conn, &unlisted, NULL);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_EQ((int64_t) 1144, unlisted.byteCount, "%" PRId64);

    /* A schedule list which does not fit is truncated and reported. */
    RBRGen4Dataset overfull = {
        .label = "d1",
    };
    RBRGEN4_LABEL_LIST_DECL(shortList, 1);
    TestIOBuffers_init(buffers,
                       "dataset d1 status=closed"
                       " schedulelist=tides_schedule|DO_schedule"
                       " bytecount=3749498" RESPONSE_TERMINATOR,
                       0);
    err = RBRGen4_getDataset(conn, &overfull, &shortList);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TRUNCATED, err, RBRGen4Error);
    TEST_ASSERT_EQ(1, shortList.len, "%" PRId32);
    TEST_ASSERT_STR_EQ("tides_schedule", shortList.labels[0]);

    return true;
}

typedef struct GetBlockTest {
    const char *scheduleLabel;
    const char *command;
    const char *response;
    RBRGen4Error expectedError;
    int64_t expectedByteCount;
    int64_t expectedOtherCount;
} GetBlockTest;

TEST_LOGGER4(getDatasetMetaBlock)
{
    GetBlockTest tests[] = {
        {
            .scheduleLabel = NULL,
            .command = "dataset d1/meta" COMMAND_TERMINATOR,
            .response = "dataset d1/meta bytecount=4836" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedByteCount = 4836,
            .expectedOtherCount = 0,
        },
        {
            .scheduleLabel = NULL,
            .command = "dataset d1/meta" COMMAND_TERMINATOR,
            .response = "ERR-304 dataset not found: 'd1'" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedByteCount = 0,
            .expectedOtherCount = 0,
        },
        {0},
    };

    RBRGen4Error err;
    RBRGen4Dataset dataset = {
        .label = "d1",
    };
    RBRGen4DatasetMetaBlock block;

    for (int i = 0; tests[i].command != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getDatasetMetaBlock(conn, &dataset, &block);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
        TEST_ASSERT_EQ(tests[i].expectedByteCount, block.byteCount, "%" PRId64);
    }

    return true;
}

TEST_LOGGER4(getDatasetScheduleBlock)
{
    GetBlockTest tests[] = {
        {
            .scheduleLabel = "s_cont",
            .command = "dataset d1/s_cont" COMMAND_TERMINATOR,
            .response = "dataset d1/s_cont bytecount=768" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedByteCount = 768,
            .expectedOtherCount = 0,
        },
        /*
         * A schedule the dataset does not know reports the dataset as not
         * found, naming the dataset rather than the schedule.
         */
        {
            .scheduleLabel = "nosuch",
            .command = "dataset d1/nosuch" COMMAND_TERMINATOR,
            .response = "ERR-304 dataset not found: 'd1'" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedByteCount = 0,
            .expectedOtherCount = 0,
        },
        {0},
    };

    RBRGen4Error err;
    RBRGen4Dataset dataset = {
        .label = "d1",
    };
    RBRGen4DatasetScheduleBlock block;

    for (int i = 0; tests[i].command != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getDatasetScheduleBlock(conn, &dataset, tests[i].scheduleLabel, &block);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
        TEST_ASSERT_EQ(tests[i].expectedByteCount, block.byteCount, "%" PRId64);
    }

    /* An empty schedule label is refused before the command. */
    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_getDatasetScheduleBlock(conn, &dataset, "", &block);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(getDatasetScheduleEventsBlock)
{
    GetBlockTest tests[] = {
        {
            .scheduleLabel = "s_cont",
            .command = "dataset d1/s_cont/events" COMMAND_TERMINATOR,
            .response = "dataset d1/s_cont/events bytecount=120 eventcount=5" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedByteCount = 120,
            .expectedOtherCount = 5,
        },
        /*
         * A schedule the dataset does not know reports the dataset as not
         * found, naming the dataset rather than the schedule.
         */
        {
            .scheduleLabel = "nosuch",
            .command = "dataset d1/nosuch/events" COMMAND_TERMINATOR,
            .response = "ERR-304 dataset not found: 'd1'" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedByteCount = 0,
            .expectedOtherCount = 0,
        },
        {0},
    };

    RBRGen4Error err;
    RBRGen4Dataset dataset = {
        .label = "d1",
    };
    RBRGen4DatasetEventsBlock block;

    for (int i = 0; tests[i].command != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getDatasetScheduleEventsBlock(conn, &dataset, tests[i].scheduleLabel, &block);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
        TEST_ASSERT_EQ(tests[i].expectedByteCount, block.byteCount, "%" PRId64);
        TEST_ASSERT_EQ(tests[i].expectedOtherCount, block.eventCount, "%" PRId64);
    }

    return true;
}

TEST_LOGGER4(getDatasetScheduleDataBlock)
{
    GetBlockTest tests[] = {
        {
            .scheduleLabel = "s_cont",
            .command = "dataset d1/s_cont/data" COMMAND_TERMINATOR,
            .response = "dataset d1/s_cont/data bytecount=648 samplecount=27" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedByteCount = 648,
            .expectedOtherCount = 27,
        },
        /* A schedule which never sampled reports zero counts. */
        {
            .scheduleLabel = "s_cont",
            .command = "dataset d1/s_cont/data" COMMAND_TERMINATOR,
            .response = "dataset d1/s_cont/data bytecount=0 samplecount=0" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
            .expectedByteCount = 0,
            .expectedOtherCount = 0,
        },
        {
            .scheduleLabel = "nosuch",
            .command = "dataset d1/nosuch/data" COMMAND_TERMINATOR,
            .response = "ERR-304 dataset not found: 'd1'" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
            .expectedByteCount = 0,
            .expectedOtherCount = 0,
        },
        {0},
    };

    RBRGen4Error err;
    RBRGen4Dataset dataset = {
        .label = "d1",
    };
    RBRGen4DatasetDataBlock block;

    for (int i = 0; tests[i].command != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_getDatasetScheduleDataBlock(conn, &dataset, tests[i].scheduleLabel, &block);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
        TEST_ASSERT_EQ(tests[i].expectedByteCount, block.byteCount, "%" PRId64);
        TEST_ASSERT_EQ(tests[i].expectedOtherCount, block.sampleCount, "%" PRId64);
    }

    return true;
}

typedef struct DeleteDatasetTest {
    const char *label;
    const char *command;
    const char *response;
    RBRGen4Error expectedError;
} DeleteDatasetTest;

TEST_LOGGER4(deleteDataset)
{
    DeleteDatasetTest tests[] = {
        {
            .label = "d5",
            .command = "dataset delete d5" COMMAND_TERMINATOR,
            .response = "dataset delete d5" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_SUCCESS,
        },
        {
            .label = "nosuch",
            .command = "dataset delete nosuch" COMMAND_TERMINATOR,
            .response = "ERR-304 dataset not found: 'nosuch'" RESPONSE_TERMINATOR,
            .expectedError = RBRGEN4_HARDWARE_ERROR,
        },
        {0},
    };

    RBRGen4Error err;

    for (int i = 0; tests[i].command != NULL; i++) {
        TestIOBuffers_init(buffers, tests[i].response, 0);
        err = RBRGen4_deleteDataset(conn, tests[i].label);
        TEST_ASSERT_ENUM_EQ(tests[i].expectedError, err, RBRGen4Error);
        TEST_ASSERT_STR_EQ(tests[i].command, buffers->writeBuffer);
    }

    /* An empty label is refused before the command. */
    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_deleteDataset(conn, "");
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(deleteDatasetAll)
{
    TestIOBuffers_init(buffers, "dataset delete all" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_deleteDatasetAll(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("dataset delete all" COMMAND_TERMINATOR, buffers->writeBuffer);

    return true;
}

/* `all`, in any case, names every dataset, and deleting it formats the
 * storage; a space would send several labels. Deleting one dataset refuses
 * both before the command. */
TEST_LOGGER4(deleteDatasetReservedLabel)
{
    TEST_ASSERT(TestLabel_refusesAll(conn, buffers, RBRGen4_deleteDataset));
    TEST_ASSERT(TestLabel_acceptsValid(conn, buffers, RBRGen4_deleteDataset, "dataset delete"));

    return true;
}

/* A dataset path is built from labels: a dataset or schedule label holding a
 * character a label cannot, such as a `/`, a space, or a carriage return or
 * line feed, which would end the command, is refused before anything is
 * sent, and so is `all` in any case, which names no dataset or schedule. */
TEST_LOGGER4(datasetPathRefusesNonLabels)
{
    static const char *const labels[] = {"", "d1\r", "d1\n", "d 1", "d1/s1", "all", "ALL"};
    char data[8];

    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); ++i) {
        RBRGen4Dataset dataset;
        snprintf(dataset.label, sizeof(dataset.label), "%s", labels[i]);
        RBRGen4Dataset good = {
            .label = "d1",
        };
        RBRGen4DatasetMetaBlock meta;
        RBRGen4DatasetScheduleBlock schedule;
        RBRGen4DownloadMeta downloadMeta = {
            .count = 8,
            .start = 0,
            .data = data,
            .dataSize = sizeof(data),
        };
        RBRGen4DownloadData downloadData = {
            .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES,
            .count = 8,
            .start = 0,
            .data = data,
            .dataSize = sizeof(data),
        };
        TestIOBuffers_init(buffers, "", 0);
        const RBRGen4Error errs[] = {
            RBRGen4_getDataset(conn, &dataset, NULL),
            RBRGen4_getDatasetMetaBlock(conn, &dataset, &meta),
            RBRGen4_getDatasetScheduleBlock(conn, &dataset, "s1", &schedule),
            RBRGen4_getDatasetScheduleBlock(conn, &good, labels[i], &schedule),
            RBRGen4_downloadDatasetMeta(conn, &dataset, &downloadMeta),
            RBRGen4_downloadDatasetScheduleData(conn, &good, labels[i], &downloadData),
        };

        for (size_t e = 0; e < sizeof(errs) / sizeof(errs[0]); ++e) {
            if (errs[e] != RBRGEN4_INVALID_PARAMETER_VALUE) {
                printf(" label %d, call %d: %s", (int) i, (int) e, RBRGen4Error_name(errs[e]));
                return false;
            }
        }
        TEST_ASSERT_STR_EQ("", buffers->writeBuffer);
    }

    return true;
}

TEST_LOGGER4(downloadDatasetScheduleData)
{
    RBRGen4Error err;
    RBRGen4Dataset dataset = {
        .label = "d1",
    };
    char data[16];

    /* A transfer in bytes: the payload follows the echo, then the CRC. */
    const char *response =
        "download d1/s_cont/data bytecount=8 bytestart=0" RESPONSE_TERMINATOR "AAAAAAAA\x25\x94";
    RBRGen4DownloadData download = {
        .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES,
        .count = 8,
        .start = 0,
        .data = data,
        .dataSize = sizeof(data),
    };
    TestIOBuffers_init(buffers, response, 0);
    err = RBRGen4_downloadDatasetScheduleData(conn, &dataset, "s_cont", &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("download d1/s_cont/data bytecount=8 bytestart=0" COMMAND_TERMINATOR,
                       buffers->writeBuffer);
    TEST_ASSERT_EQ(INT64_C(8), download.count, "%" PRId64);
    TEST_ASSERT_EQ(INT64_C(8), download.byteCount, "%" PRId64);
    TEST_ASSERT(memcmp(data, "AAAAAAAA", 8) == 0);

    /*
     * A transfer in samples: the echo appends the byte count, and an
     * overrunning request is clamped to what the schedule holds.
     */
    response = "download d1/s_cont/data samplecount=2 samplestart=0 bytecount=8" RESPONSE_TERMINATOR
               "AAAAAAAA\x25\x94";
    download = (RBRGen4DownloadData) {
        .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_SAMPLES,
        .count = 100,
        .start = 0,
        .data = data,
        .dataSize = sizeof(data),
    };
    TestIOBuffers_init(buffers, response, 0);
    err = RBRGen4_downloadDatasetScheduleData(conn, &dataset, "s_cont", &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("download d1/s_cont/data samplecount=100 samplestart=0" COMMAND_TERMINATOR,
                       buffers->writeBuffer);
    TEST_ASSERT_EQ(INT64_C(2), download.count, "%" PRId64);
    TEST_ASSERT_EQ(INT64_C(8), download.byteCount, "%" PRId64);

    /* A corrupted transfer fails its CRC check. */
    response =
        "download d1/s_cont/data bytecount=8 bytestart=0" RESPONSE_TERMINATOR "AAAAAAAB\x25\x94";
    download = (RBRGen4DownloadData) {
        .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES,
        .count = 8,
        .start = 0,
        .data = data,
        .dataSize = sizeof(data),
    };
    TestIOBuffers_init(buffers, response, 0);
    err = RBRGen4_downloadDatasetScheduleData(conn, &dataset, "s_cont", &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_CHECKSUM_ERROR, err, RBRGen4Error);

    /* A response larger than the buffer is refused before writing it. */
    char small[4];
    response =
        "download d1/s_cont/data bytecount=8 bytestart=0" RESPONSE_TERMINATOR "AAAAAAAA\x25\x94";
    download = (RBRGen4DownloadData) {
        .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES,
        .count = 8,
        .start = 0,
        .data = small,
        .dataSize = sizeof(small),
    };
    TestIOBuffers_init(buffers, response, 0);
    err = RBRGen4_downloadDatasetScheduleData(conn, &dataset, "s_cont", &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_BUFFER_TOO_SMALL, err, RBRGen4Error);

    /* A dataset the instrument does not know is a hardware error. */
    response = "ERR-304 dataset not found: 'd1'" RESPONSE_TERMINATOR;
    download = (RBRGen4DownloadData) {
        .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES,
        .count = 8,
        .start = 0,
        .data = data,
        .dataSize = sizeof(data),
    };
    TestIOBuffers_init(buffers, response, 0);
    err = RBRGen4_downloadDatasetScheduleData(conn, &dataset, "s_cont", &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);

    /* An invalid request is refused before the command. */
    download = (RBRGen4DownloadData) {
        .unit = RBRGEN4_UNKNOWN_DOWNLOAD_DATA_UNIT,
        .count = 8,
        .start = 0,
        .data = data,
        .dataSize = sizeof(data),
    };
    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_downloadDatasetScheduleData(conn, &dataset, "s_cont", &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/** \brief The echo downloadLargeRead() serves before its transfer. */
static const char *downloadLargeEcho;
/** \brief How much of #downloadLargeEcho downloadLargeRead() has served. */
static size_t downloadLargeEchoPos;
/** \brief How many transfer bytes downloadLargeRead() has served. */
static int64_t downloadLargeServed;

/**
 * \brief A read callback serving #downloadLargeEcho, then zero bytes for as
 * long as they are asked for, as an instrument sending a large transfer
 * would, counting them in #downloadLargeServed.
 */
static RBRGen4Error downloadLargeRead(const RBRGen4 *conn, void *data, int32_t *size)
{
    (void) conn;
    size_t echoLeft = strlen(downloadLargeEcho) - downloadLargeEchoPos;
    if (echoLeft > 0) {
        if ((size_t) *size > echoLeft) {
            *size = (int32_t) echoLeft;
        }
        memcpy(data, downloadLargeEcho + downloadLargeEchoPos, (size_t) *size);
        downloadLargeEchoPos += (size_t) *size;
        return RBRGEN4_SUCCESS;
    }

    memset(data, 0, (size_t) *size);
    downloadLargeServed += *size;
    return RBRGEN4_SUCCESS;
}

/* The echo's bytecount is an integer64: a transfer past 2 GiB is read whole,
 * whatever the width of long, so a buffer too small for it drains all of it,
 * CRC included, and leaves nothing on the link for the next command. */
TEST_LOGGER4(downloadDatasetScheduleDataPast2GiB)
{
    char data[16];
    RBRGen4Dataset dataset = {
        .label = "d1",
    };
    RBRGen4DownloadData download = {
        .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_SAMPLES,
        .count = 100000000,
        .start = 0,
        .data = data,
        .dataSize = sizeof(data),
    };

    RBRGen4ReadCallback savedRead = conn->environment.read;
    conn->environment.read = downloadLargeRead;
    downloadLargeEcho = "download d1/s_cont/data samplecount=100000000 samplestart=0 "
                        "bytecount=3000000000" RESPONSE_TERMINATOR;
    downloadLargeEchoPos = 0;
    downloadLargeServed = 0;
    TestIOBuffers_init(buffers, "", 0);
    RBRGen4Error err = RBRGen4_downloadDatasetScheduleData(conn, &dataset, "s_cont", &download);
    conn->environment.read = savedRead;

    TEST_ASSERT_ENUM_EQ(RBRGEN4_BUFFER_TOO_SMALL, err, RBRGen4Error);
    TEST_ASSERT_EQ(INT64_C(3000000000), download.byteCount, "%" PRId64);
    TEST_ASSERT_EQ(INT64_C(3000000002), downloadLargeServed, "%" PRId64);

    return true;
}

/** \brief The clock of the download timing tests, which only their read callback moves. */
static RBRGen4DateTime downloadClock;
/** \brief How long each read of the download timing tests takes. */
static RBRGen4DateTime downloadReadTime;
/** \brief How many reads downloadSlowRead() has made. */
static int32_t downloadReads;

static RBRGen4Error downloadTime(const RBRGen4 *conn, RBRGen4DateTime *time)
{
    (void) conn;
    *time = downloadClock;
    return RBRGEN4_SUCCESS;
}

/**
 * \brief A read callback over a slow link: each read takes #downloadReadTime,
 * and hands over a download's echo whole, then one byte of the transfer every
 * other read and nothing in between.
 */
static RBRGen4Error downloadSlowRead(const RBRGen4 *conn, void *data, int32_t *size)
{
    TestIOBuffers *buffers = (TestIOBuffers *) RBRGen4_getUserData(conn);
    const char *next = buffers->readBuffer + buffers->readBufferPos;

    downloadClock += downloadReadTime;
    if (strncmp(next, "download ", 9) == 0) {
        *size = (int32_t) (strstr(next, RESPONSE_TERMINATOR) - next) +
                (int32_t) strlen(RESPONSE_TERMINATOR);
    } else if (buffers->readBufferPos < buffers->readBufferSize && ++downloadReads % 2 != 0) {
        *size = 0;
        return RBRGEN4_SUCCESS;
    } else {
        *size = 1;
    }
    return TestIOBuffers_read(conn, data, size);
}

/**
 * \brief Download sample data over the slow link, with a command timeout of a
 * second.
 *
 * \param [in] readTime how long each read takes, in milliseconds
 * \param [in,out] download the download request
 */
static RBRGen4Error downloadSlowly(RBRGen4 *conn, RBRGen4DateTime readTime,
                                   RBRGen4DownloadData *download)
{
    RBRGen4Dataset dataset = {
        .label = "d1",
    };
    RBRGen4Environment saved = conn->environment;
    RBRGen4DateTime savedCommandTimeout = conn->commandTimeout;

    downloadClock = 0;
    downloadReadTime = readTime;
    downloadReads = 0;
    conn->environment.time = downloadTime;
    conn->environment.read = downloadSlowRead;
    conn->commandTimeout = 1000;

    RBRGen4Error err = RBRGen4_downloadDatasetScheduleData(conn, &dataset, "s_cont", download);

    conn->environment = saved;
    conn->commandTimeout = savedCommandTimeout;

    return err;
}

/* An echo damaged on the link may report a negative count: nothing is written
 * to the caller's buffer, and the request can be made again. */
TEST_LOGGER4(downloadNegativeByteCount)
{
    RBRGen4Dataset dataset = {.label = "d1"};
    uint8_t data[8] = {0};
    RBRGen4DownloadData download = {
        .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES,
        .count = 8,
        .start = 0,
        .data = data,
        .dataSize = sizeof(data),
    };

    TestIOBuffers_init(buffers,
                       "download d1/s_cont/data bytecount=-8 bytestart=0" RESPONSE_TERMINATOR
                       "abcdefgh",
                       0);
    RBRGen4Error err = RBRGen4_downloadDatasetScheduleData(conn, &dataset, "s_cont", &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_CHECKSUM_ERROR, err, RBRGen4Error);
    TEST_ASSERT_EQ((int64_t) 8, download.count, "%" PRIi64);
    TEST_ASSERT_EQ((int64_t) 0, download.byteCount, "%" PRIi64);
    TEST_ASSERT_EQ(0, data[0], "%d");

    /* The transfer is still in the buffer the next test would read from. */
    RBRGen4_resetResponseBuffer(conn);

    return true;
}

/* A download which stalls times out once the command timeout has passed since
 * its last byte: in the data, in the CRC, and while a transfer too large for
 * the caller's buffer is drained. */
TEST_LOGGER4(downloadStalls)
{
    static const char *const responses[] = {
        "download d1/s_cont/data bytecount=8 bytestart=0" RESPONSE_TERMINATOR,
        "download d1/s_cont/data bytecount=8 bytestart=0" RESPONSE_TERMINATOR "AAA",
        "download d1/s_cont/data bytecount=8 bytestart=0" RESPONSE_TERMINATOR "AAAAAAAA\x25",
    };
    char data[8];

    for (size_t i = 0; i < sizeof(responses) / sizeof(responses[0]); ++i) {
        for (int64_t dataSize = 4; dataSize <= 8; dataSize += 4) {
            RBRGen4DownloadData download = {
                .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES,
                .count = 8,
                .start = 0,
                .data = data,
                .dataSize = dataSize,
            };
            TestIOBuffers_init(buffers, responses[i], 0);
            buffers->idleReads = 100;
            RBRGen4Error err = downloadSlowly(conn, 100, &download);
            TEST_ASSERT_ENUM_EQ(RBRGEN4_TIMEOUT, err, RBRGen4Error);
            TEST_ASSERT_EQ(buffers->readBufferSize, buffers->readBufferPos, "%" PRId32);
            /* Eleven reads of 100ms: the first past the timeout. */
            TEST_ASSERT_EQ(100 - 11, buffers->idleReads, "%" PRId32);
        }
    }

    return true;
}

/* The timeout is on the silence, not on the transfer: a byte every 800ms is a
 * slow download, not a stalled one, though the whole takes eight times the
 * timeout. A read which returns nothing in between is not an error. */
TEST_LOGGER4(downloadSlow)
{
    const char *response =
        "download d1/s_cont/data bytecount=8 bytestart=0" RESPONSE_TERMINATOR "AAAAAAAA\x25\x94";
    char data[8];
    RBRGen4DownloadData download = {
        .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES,
        .count = 8,
        .start = 0,
        .data = data,
        .dataSize = sizeof(data),
    };

    TestIOBuffers_init(buffers, response, 0);
    RBRGen4Error err = downloadSlowly(conn, 400, &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT(memcmp(data, "AAAAAAAA", 8) == 0);
    TEST_ASSERT(downloadClock > (RBRGen4DateTime) 8 * 1000);

    download.dataSize = 4;
    TestIOBuffers_init(buffers, response, 0);
    err = downloadSlowly(conn, 400, &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_BUFFER_TOO_SMALL, err, RBRGen4Error);
    TEST_ASSERT_EQ(buffers->readBufferSize, buffers->readBufferPos, "%" PRId32);

    return true;
}

/** \brief A late reply: the data from 0, with a line's end, a null and what
 * could start a line in it, and any CRC. */
#define LATE_DOWNLOAD \
    "download d1/s_cont/data bytecount=8 bytestart=0" RESPONSE_TERMINATOR "ab\r\n\0cd\n\x01\x02"
/** \brief The reply to the request those tests make. */
#define RIGHT_DOWNLOAD \
    "download d1/s_cont/data bytecount=8 bytestart=8" RESPONSE_TERMINATOR "AAAAAAAA\x25\x94"

/**
 * \brief Request the eight bytes from 8 and check that they are what is
 * returned, that the command was sent once, and that all \a size bytes of
 * \a response were read, over a fast link and over a slow one.
 */
static bool test_downloadAfterLate(RBRGen4 *conn, TestIOBuffers *buffers, const char *response,
                                   int32_t size)
{
    /* All in one read, then as downloadSlowRead() hands them over: at 400ms a
     * read, each late transfer takes far longer than the timeout. */
    for (int32_t slow = 0; slow < 2; ++slow) {
        char data[8] = {0};
        RBRGen4DownloadData download = {
            .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES,
            .count = 8,
            .start = 8,
            .data = data,
            .dataSize = sizeof(data),
        };
        RBRGen4Dataset dataset = {
            .label = "d1",
        };
        TestIOBuffers_init(buffers, response, size);
        RBRGen4Error err =
            slow ? downloadSlowly(conn, 400, &download)
                 : RBRGen4_downloadDatasetScheduleData(conn, &dataset, "s_cont", &download);
        TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
        TEST_ASSERT(memcmp(data, "AAAAAAAA", 8) == 0);
        TEST_ASSERT_EQ(INT64_C(8), download.byteCount, "%" PRId64);
        TEST_ASSERT_EQ(size, buffers->readBufferPos, "%" PRId32);
        TEST_ASSERT_EQ(conn->responseBufferLength, conn->lastResponseLength, "%" PRId32);
        TEST_ASSERT_STR_EQ("download d1/s_cont/data bytecount=8 bytestart=8" COMMAND_TERMINATOR,
                           buffers->writeBuffer);
    }

    return true;
}

/* A download which timed out may still be answered while the next one waits,
 * with the same path. Its echo reports the offset it was for, so its data is
 * not taken for the data asked for: it is read off the link, and the reply
 * behind it is found. */
TEST_LOGGER4(downloadSkipsLateReply)
{
    static const char late[] = LATE_DOWNLOAD RIGHT_DOWNLOAD;
    TEST_ASSERT(test_downloadAfterLate(conn, buffers, late, sizeof(late) - 1));

    static const char lateTwice[] = LATE_DOWNLOAD LATE_DOWNLOAD RIGHT_DOWNLOAD;
    TEST_ASSERT(test_downloadAfterLate(conn, buffers, lateTwice, sizeof(lateTwice) - 1));

    /* An offset in another unit is not the one asked for, whatever its value. */
    static const char lateSamples[] =
        "download d1/s_cont/data bytecount=8 samplecount=1 samplestart=8" RESPONSE_TERMINATOR
        "ab\r\n\0cd\n\x01\x02" RIGHT_DOWNLOAD;
    TEST_ASSERT(test_downloadAfterLate(conn, buffers, lateSamples, sizeof(lateSamples) - 1));

    /* A late transfer longer than the response buffer. */
    static char large[RBRGEN4_RESPONSE_BUFFER_DEFAULT * 3];
    int32_t length =
        snprintf(large,
                 sizeof(large),
                 "download d1/s_cont/data bytecount=%d bytestart=0" RESPONSE_TERMINATOR,
                 RBRGEN4_RESPONSE_BUFFER_DEFAULT * 2);
    memset(large + length, 'a', RBRGEN4_RESPONSE_BUFFER_DEFAULT * 2 + 2);
    length += RBRGEN4_RESPONSE_BUFFER_DEFAULT * 2 + 2;
    strcpy(large + length, RIGHT_DOWNLOAD);
    length += (int32_t) sizeof(RIGHT_DOWNLOAD) - 1;
    TEST_ASSERT(test_downloadAfterLate(conn, buffers, large, length));

    /* An echo which reports no offset is taken for the reply, as nothing says
     * it is not. */
    static const char noStart[] =
        "download d1/s_cont/data bytecount=8" RESPONSE_TERMINATOR "AAAAAAAA\x25\x94";
    TEST_ASSERT(test_downloadAfterLate(conn, buffers, noStart, sizeof(noStart) - 1));

    return true;
}

/* Late replies do not keep the call waiting: once the right one has not come
 * within the command timeout, which the late transfers do not count towards,
 * it times out. The request is left as it was, so it can be made again. */
TEST_LOGGER4(downloadLateReplyTimeout)
{
    static const char once[] = LATE_DOWNLOAD;
    static const char many[] = LATE_DOWNLOAD LATE_DOWNLOAD LATE_DOWNLOAD LATE_DOWNLOAD LATE_DOWNLOAD
        LATE_DOWNLOAD LATE_DOWNLOAD LATE_DOWNLOAD;
    char data[8] = "unread";
    RBRGen4DownloadData download = {
        .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES,
        .count = 6,
        .start = 8,
        .data = data,
        .dataSize = sizeof(data),
    };

    TestIOBuffers_init(buffers, once, sizeof(once) - 1);
    buffers->idleReads = 100;
    RBRGen4Error err = downloadSlowly(conn, 400, &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TIMEOUT, err, RBRGen4Error);
    TEST_ASSERT_EQ(buffers->readBufferSize, buffers->readBufferPos, "%" PRId32);
    TEST_ASSERT_EQ(INT64_C(6), download.count, "%" PRId64);
    TEST_ASSERT_EQ(INT64_C(8), download.start, "%" PRId64);
    TEST_ASSERT_EQ(INT64_C(0), download.byteCount, "%" PRId64);
    TEST_ASSERT_STR_EQ("unread", data);

    TestIOBuffers_init(buffers, many, sizeof(many) - 1);
    err = downloadSlowly(conn, 400, &download);
    RBRGen4_resetResponseBuffer(conn);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_TIMEOUT, err, RBRGen4Error);
    TEST_ASSERT(buffers->readBufferPos < buffers->readBufferSize);

    return true;
}

/* The instrument refusing the request is still reported from behind a late
 * reply, and a command it met garbage in front of is still sent again: the
 * command is not lost while the late transfer is read off the link. */
TEST_LOGGER4(downloadErrorAfterLateReply)
{
    static const char refused[] =
        LATE_DOWNLOAD "ERR-304 dataset not found: 'd1'" RESPONSE_TERMINATOR;
    static const char garbage[] =
        LATE_DOWNLOAD "ERR-102 invalid command 'xdownload'" RESPONSE_TERMINATOR RIGHT_DOWNLOAD;
    RBRGen4Dataset dataset = {
        .label = "d1",
    };
    char data[8];
    RBRGen4DownloadData download = {
        .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES,
        .count = 8,
        .start = 8,
        .data = data,
        .dataSize = sizeof(data),
    };

    TestIOBuffers_init(buffers, refused, sizeof(refused) - 1);
    RBRGen4Error err = RBRGen4_downloadDatasetScheduleData(conn, &dataset, "s_cont", &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR_DATASET_NOT_FOUND,
                        RBRGen4_getLastHardwareError(conn),
                        RBRGen4HardwareError);

    TestIOBuffers_init(buffers, garbage, sizeof(garbage) - 1);
    err = RBRGen4_downloadDatasetScheduleData(conn, &dataset, "s_cont", &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT(memcmp(data, "AAAAAAAA", 8) == 0);
    TEST_ASSERT_STR_EQ("download d1/s_cont/data bytecount=8 bytestart=8" COMMAND_TERMINATOR
                       "download d1/s_cont/data bytecount=8 bytestart=8" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

/* The same holds for events and for the metadata. */
TEST_LOGGER4(downloadEventsAndMetaSkipLateReply)
{
    static const char events[] =
        "download d1/s_cont/events eventcount=1 eventstart=0 bytecount=8" RESPONSE_TERMINATOR
        "ab\r\n\0cd\n\x01\x02"
        "download d1/s_cont/events eventcount=2 eventstart=1 bytecount=16" RESPONSE_TERMINATOR
        "EVENTDATA0123456\xb8\x0d";
    static const char meta[] =
        "download d1/meta bytecount=8 bytestart=0" RESPONSE_TERMINATOR "ab\r\n\0cd\n\x01\x02"
        "download d1/meta bytecount=8 bytestart=8" RESPONSE_TERMINATOR "METAMETA\xc3\x14";
    RBRGen4Dataset dataset = {
        .label = "d1",
    };
    char data[16];
    RBRGen4DownloadEvents downloadEvents = {
        .unit = RBRGEN4_DOWNLOAD_EVENTS_UNIT_EVENTS,
        .count = 2,
        .start = 1,
        .data = data,
        .dataSize = sizeof(data),
    };
    RBRGen4DownloadMeta downloadMeta = {
        .count = 8,
        .start = 8,
        .data = data,
        .dataSize = sizeof(data),
    };

    TestIOBuffers_init(buffers, events, sizeof(events) - 1);
    RBRGen4Error err =
        RBRGen4_downloadDatasetScheduleEvents(conn, &dataset, "s_cont", &downloadEvents);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT(memcmp(data, "EVENTDATA0123456", 16) == 0);
    TEST_ASSERT_EQ(INT64_C(2), downloadEvents.count, "%" PRId64);

    TestIOBuffers_init(buffers, meta, sizeof(meta) - 1);
    err = RBRGen4_downloadDatasetMeta(conn, &dataset, &downloadMeta);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT(memcmp(data, "METAMETA", 8) == 0);

    return true;
}

TEST_LOGGER4(downloadDatasetScheduleEvents)
{
    RBRGen4Error err;
    RBRGen4Dataset dataset = {
        .label = "d1",
    };
    char data[24];

    const char *response =
        "download d1/s_cont/events eventcount=2 eventstart=0 bytecount=16" RESPONSE_TERMINATOR
        "EVENTDATA0123456\xb8\x0d";
    RBRGen4DownloadEvents download = {
        .unit = RBRGEN4_DOWNLOAD_EVENTS_UNIT_EVENTS,
        .count = 2,
        .start = 0,
        .data = data,
        .dataSize = sizeof(data),
    };
    TestIOBuffers_init(buffers, response, 0);
    err = RBRGen4_downloadDatasetScheduleEvents(conn, &dataset, "s_cont", &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("download d1/s_cont/events eventcount=2 eventstart=0" COMMAND_TERMINATOR,
                       buffers->writeBuffer);
    TEST_ASSERT_EQ(INT64_C(2), download.count, "%" PRId64);
    TEST_ASSERT_EQ(INT64_C(16), download.byteCount, "%" PRId64);
    TEST_ASSERT(memcmp(data, "EVENTDATA0123456", 16) == 0);

    /* A transfer in bytes echoes only what was sent. */
    response = "download d1/s_cont/events bytecount=16 bytestart=0" RESPONSE_TERMINATOR
               "EVENTDATA0123456\xb8\x0d";
    download = (RBRGen4DownloadEvents) {
        .unit = RBRGEN4_DOWNLOAD_EVENTS_UNIT_BYTES,
        .count = 16,
        .start = 0,
        .data = data,
        .dataSize = sizeof(data),
    };
    TestIOBuffers_init(buffers, response, 0);
    err = RBRGen4_downloadDatasetScheduleEvents(conn, &dataset, "s_cont", &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("download d1/s_cont/events bytecount=16 bytestart=0" COMMAND_TERMINATOR,
                       buffers->writeBuffer);
    TEST_ASSERT_EQ(INT64_C(16), download.count, "%" PRId64);
    TEST_ASSERT_EQ(INT64_C(16), download.byteCount, "%" PRId64);

    /* An empty schedule label or an invalid unit is refused before the command. */
    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_downloadDatasetScheduleEvents(conn, &dataset, "", &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    download.unit = RBRGEN4_UNKNOWN_DOWNLOAD_EVENTS_UNIT;
    TestIOBuffers_init(buffers, "", 0);
    err = RBRGen4_downloadDatasetScheduleEvents(conn, &dataset, "s_cont", &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_INVALID_PARAMETER_VALUE, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("", buffers->writeBuffer);

    return true;
}

/* Counts and starts are sent as 64-bit integers. */
TEST_LOGGER4(downloadDatasetSends64Bits)
{
    RBRGen4Dataset dataset = {
        .label = "d1",
    };
    char data[1];

    RBRGen4DownloadData samples = {
        .unit = RBRGEN4_DOWNLOAD_DATA_UNIT_BYTES,
        .count = INT64_C(4294967296),
        .start = INT64_C(5000000000),
        .data = data,
        .dataSize = sizeof(data),
    };
    TestIOBuffers_init(buffers, "ERR-108 invalid argument to command" RESPONSE_TERMINATOR, 0);
    RBRGen4Error err = RBRGen4_downloadDatasetScheduleData(conn, &dataset, "s_cont", &samples);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ(
        "download d1/s_cont/data bytecount=4294967296 bytestart=5000000000" COMMAND_TERMINATOR,
        buffers->writeBuffer);

    RBRGen4DownloadEvents events = {
        .unit = RBRGEN4_DOWNLOAD_EVENTS_UNIT_EVENTS,
        .count = INT64_MAX,
        .start = INT64_C(3000000000),
        .data = data,
        .dataSize = sizeof(data),
    };
    TestIOBuffers_init(buffers, "ERR-108 invalid argument to command" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_downloadDatasetScheduleEvents(conn, &dataset, "s_cont", &events);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("download d1/s_cont/events eventcount=9223372036854775807 "
                       "eventstart=3000000000" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    RBRGen4DownloadMeta meta = {
        .count = 0,
        .start = INT64_C(4294967295),
        .data = data,
        .dataSize = sizeof(data),
    };
    TestIOBuffers_init(buffers, "ERR-108 invalid argument to command" RESPONSE_TERMINATOR, 0);
    err = RBRGen4_downloadDatasetMeta(conn, &dataset, &meta);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_HARDWARE_ERROR, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("download d1/meta bytecount=0 bytestart=4294967295" COMMAND_TERMINATOR,
                       buffers->writeBuffer);

    return true;
}

TEST_LOGGER4(downloadDatasetMeta)
{
    RBRGen4Error err;
    RBRGen4Dataset dataset = {
        .label = "d1",
    };
    char data[16];

    const char *response =
        "download d1/meta bytecount=8 bytestart=0" RESPONSE_TERMINATOR "METAMETA\xc3\x14";
    RBRGen4DownloadMeta download = {
        .count = 8,
        .start = 0,
        .data = data,
        .dataSize = sizeof(data),
    };
    TestIOBuffers_init(buffers, response, 0);
    err = RBRGen4_downloadDatasetMeta(conn, &dataset, &download);
    TEST_ASSERT_ENUM_EQ(RBRGEN4_SUCCESS, err, RBRGen4Error);
    TEST_ASSERT_STR_EQ("download d1/meta bytecount=8 bytestart=0" COMMAND_TERMINATOR,
                       buffers->writeBuffer);
    TEST_ASSERT_EQ(INT64_C(8), download.count, "%" PRId64);
    TEST_ASSERT_EQ(INT64_C(8), download.byteCount, "%" PRId64);
    TEST_ASSERT(memcmp(data, "METAMETA", 8) == 0);

    return true;
}
