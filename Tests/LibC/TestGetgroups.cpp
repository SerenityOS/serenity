/*
 * Copyright (c) 2026, the SerenityOS developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibTest/TestCase.h>
#include <errno.h>
#include <grp.h>
#include <sys/wait.h>
#include <unistd.h>

TEST_CASE(getgroups_accepts_a_larger_buffer)
{
    int count = getgroups(0, nullptr);
    EXPECT(count >= 0);

    gid_t groups[64];
    EXPECT_EQ(getgroups(64, groups), count);
    EXPECT_EQ(getgroups(count, groups), count);

    if (count > 0) {
        errno = 0;
        EXPECT_EQ(getgroups(count - 1, groups), -1);
        EXPECT_EQ(errno, EINVAL);
    }
}

TEST_CASE(getgroups_with_no_supplementary_groups)
{
    if (geteuid() != 0)
        return;

    pid_t pid = fork();
    VERIFY(pid >= 0);
    if (pid == 0) {
        if (setgroups(0, nullptr) < 0)
            _exit(1);
        gid_t groups[4];
        _exit(getgroups(4, groups) == 0 ? 0 : 2);
    }
    int status = 0;
    EXPECT_EQ(waitpid(pid, &status, 0), pid);
    EXPECT(WIFEXITED(status));
    EXPECT_EQ(WEXITSTATUS(status), 0);
}
