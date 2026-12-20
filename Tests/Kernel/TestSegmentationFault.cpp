/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/Fences.h>
#include <LibTest/TestCase.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>

static sigjmp_buf s_recovery_point;
static int s_signal_code = -1;
static FlatPtr s_fault_address;

TEST_CASE(map_error_segmentation_fault)
{
    struct sigaction action {};
    action.sa_sigaction = [](int, siginfo_t* info, void*) {
        s_signal_code = info->si_code;
        s_fault_address = (FlatPtr)info->si_addr;
        siglongjmp(s_recovery_point, 1);
    };
    action.sa_flags = SA_SIGINFO;

    sigemptyset(&action.sa_mask);
    sigaction(SIGSEGV, &action, NULL);

    if (sigsetjmp(s_recovery_point, 1) == 0) {
        u32 volatile* v = (u32 volatile*)0x1234;
        *v = 0x42;

        FAIL("Expected SIGSEGV");
    }

    EXPECT(s_signal_code == SEGV_MAPERR);
    EXPECT(s_fault_address == 0x1234);
}

TEST_CASE(access_error_segmentation_fault)
{
    struct sigaction action {};
    action.sa_sigaction = [](int, siginfo_t* info, void*) {
        s_signal_code = info->si_code;
        s_fault_address = (FlatPtr)info->si_addr;
        siglongjmp(s_recovery_point, 1);
    };
    action.sa_flags = SA_SIGINFO;

    sigemptyset(&action.sa_mask);
    sigaction(SIGSEGV, &action, NULL);

    u32 volatile* read_only = (u32*)mmap(nullptr, 4096, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (read_only == MAP_FAILED)
        FAIL("mmap failed");

    if (sigsetjmp(s_recovery_point, 1) == 0) {
        *read_only = 0x42;

        FAIL("Expected SIGSEGV");
    }

    EXPECT(s_signal_code == SEGV_ACCERR);
    EXPECT(s_fault_address == (FlatPtr)read_only);
}
