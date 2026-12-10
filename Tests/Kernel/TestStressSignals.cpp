/*
 * Copyright (c) 2026, Lucas Chollet <lucas.chollet@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibCore/System.h>
#include <LibTest/TestCase.h>
#include <syscall.h>

TEST_CASE(test_stress_signals)
{
    TRY_OR_FAIL(Core::System::signal(SIGUSR1, [](int) { }));

    auto pid = TRY_OR_FAIL(Core::System::fork());

    if (pid == 0) {
        for (;;) {
            if (Core::System::kill(getppid(), SIGUSR1).is_error())
                return;
            sched_yield();
        }
    }

    // The goal of this loop is to spend a maximum of time in the
    // syscall plumbing code. getpid() is one of the simplest and
    // fastest syscalls.
    for (u32 i = 0; i < 100'000; ++i) {
        syscall(SC_getpid);
    }
}
