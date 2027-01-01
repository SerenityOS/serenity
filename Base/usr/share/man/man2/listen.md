## Name

listen - listen for incoming connections on a socket

## Synopsis

```**c++
#include <sys/socket.h>

int listen(int sockfd, int backlog);
```

## Description

`listen()` marks the socket referred to by `sockfd` as ready to accept incoming connections using `accept()`.

The `backlog` argument specifies the maximum number of pending connections that can wait to be accepted. A value less than or equal to zero is treated as 1. For local sockets, incoming connections are refused with `ECONNREFUSED` when the queue is full.

If a TCP socket is not already bound, it is bound before listening begins.

This function requires the `inet` pledge promise for IPv4 and IPv6 sockets, or the `unix` promise for local sockets.

## Return value

Returns 0 on success. On failure, returns -1 and sets `errno` accordingly.

## Errors

-   `EBADF`: `sockfd` is not a valid file descriptor.
-   `ENOTSOCK`: `sockfd` does not refer to a socket.
-   `EINVAL`: The socket is already connected.
-   `EOPNOTSUPP`: The local socket is not of type `SOCK_STREAM`.

## See also

-   [`accept`(2)](help://man/2/accept)
-   [`pledge`(2)](help://man/2/pledge)
