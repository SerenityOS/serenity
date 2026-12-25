/*
 * Copyright (c) 2026, the SerenityOS developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibTest/TestCase.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

static bool has_nonblock_flag(int fd)
{
    int flags = fcntl(fd, F_GETFL);
    VERIFY(flags >= 0);
    return flags & O_NONBLOCK;
}

TEST_CASE(sock_nonblock_shows_in_f_getfl)
{
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
    EXPECT(fd >= 0);
    EXPECT(has_nonblock_flag(fd));

    // Passing the flags back, as programs do to change some other flag, must keep the socket non-blocking.
    int flags = fcntl(fd, F_GETFL);
    EXPECT_EQ(fcntl(fd, F_SETFL, flags), 0);
    EXPECT(has_nonblock_flag(fd));
    close(fd);

    fd = socket(AF_INET, SOCK_STREAM, 0);
    EXPECT(fd >= 0);
    EXPECT(!has_nonblock_flag(fd));
    close(fd);
}

TEST_CASE(pipe2_nonblock_shows_in_f_getfl)
{
    int fds[2];
    EXPECT_EQ(pipe2(fds, O_NONBLOCK), 0);
    EXPECT(has_nonblock_flag(fds[0]));
    EXPECT(has_nonblock_flag(fds[1]));
    close(fds[0]);
    close(fds[1]);
}

TEST_CASE(fionbio_shows_in_f_getfl)
{
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    EXPECT(fd >= 0);
    int on = 1;
    EXPECT_EQ(ioctl(fd, FIONBIO, &on), 0);
    EXPECT(has_nonblock_flag(fd));
    int off = 0;
    EXPECT_EQ(ioctl(fd, FIONBIO, &off), 0);
    EXPECT(!has_nonblock_flag(fd));
    close(fd);
}
