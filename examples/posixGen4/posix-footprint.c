/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file posix-footprint.c
 *
 * \brief Print how much memory the library's structures take.
 *
 * The library allocates nothing: this is memory your application provides.
 * Build this example with your own compiler for the sizes on your platform.
 *
 * Needs no instrument.
 *
 * Run: ./posix-footprint
 */

#include <stdio.h>
#include <stdlib.h>

#include "RBRGen4.h"
#include "RBRGen4Commands.h"

#define PRINT_SIZE(type) printf("  %-32s %4zu bytes\n", #type, sizeof(type))

int main(void)
{
    /* The connection points to its buffers, and does not include them. Their
     * sizes are yours to choose: see RBRGen4Environment. */
    printf("One per connection, whose buffers come on top:\n");
    PRINT_SIZE(RBRGen4);
    printf("  %-32s %4d bytes\n", "command buffer, by default", RBRGEN4_COMMAND_BUFFER_DEFAULT);
    printf("  %-32s %4d bytes\n", "response buffer, by default", RBRGEN4_RESPONSE_BUFFER_DEFAULT);

    printf("One per entry of a pool or list:\n");
    PRINT_SIZE(RBRGen4Channel);
    PRINT_SIZE(RBRGen4Group);
    PRINT_SIZE(RBRGen4Schedule);
    PRINT_SIZE(RBRGen4Subschedule);
    PRINT_SIZE(RBRGen4Message);
    PRINT_SIZE(RBRGen4Notifier);
    PRINT_SIZE(RBRGen4Config);
    PRINT_SIZE(RBRGen4Dataset);
    PRINT_SIZE(RBRGen4Label);
    PRINT_SIZE(RBRGen4ChannelReference);
    PRINT_SIZE(RBRGen4ScheduleChannelReference);

    /* A pool or a list points to its entries, and does not include them. */
    printf("One per pool or list, whose entries come on top:\n");
    PRINT_SIZE(RBRGen4SubschedulePool);
    PRINT_SIZE(RBRGen4MessagePool);
    PRINT_SIZE(RBRGen4NotifierPool);
    PRINT_SIZE(RBRGen4LabelList);
    PRINT_SIZE(RBRGen4ChannelReferenceList);

    printf("Read one at a time:\n");
    PRINT_SIZE(RBRGen4Calibration);
    PRINT_SIZE(RBRGen4CastDetectionSettings);
    PRINT_SIZE(RBRGen4Sample);

    return EXIT_SUCCESS;
}
