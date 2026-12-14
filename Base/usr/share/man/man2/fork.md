## Name

fork - create a child process

## Synopsis

```**c++
#include <unistd.h>

pid_t fork();
```

## Description

`fork()` creates a new child process by duplicating the calling process.

The child inherits copies of the parent's memory, file descriptors, credentials, umask, process group, signal mask, alternate signal stack, pledge promises and unveil state.

Memory mapped with `MAP_SHARED` is not copied. The parent and child share it.

If the calling process has multiple threads, only the calling thread is present in the child. Handlers registered with `pthread_atfork()` are executed at the appropriate stages of the call.

`vfork()` behaves identically to `fork()` on SerenityOS.

This function requires the `proc` pledge promise.

## Return value

On success, returns the child's process ID to the parent and 0 to the child. On failure, returns -1 and sets `errno` accordingly.

## See also

-   [`pledge`(2)](help://man/2/pledge)
-   [`pipe`(2)](help://man/2/pipe)
