# Patches for jemalloc on SerenityOS

## `0001-Skip-Including-sys-syscall.h-on-Serenity.patch`

Skip Including sys/syscall.h on Serenity

Serenity is POSIX style, not linux style, therefore it doesn't ship
linux comaptible syscall abi.

## `0002-Stub-Missing-RTLD_NEXT-Constant.patch`

Stub Missing `RTLD_NEXT` Constant

In the linux, this constant instructs the dlsym to look for the symbol
name in the defined search order, starting after the object that
contains the call, and skipping that object itself.

Here in the serenity 0 value is mapped to RTLD_DEFAULT, which will
includes the current object in the search order.

This approach is also used in the OpenJDK Serenity Port.

## `0003-Remove-nothrow-Attribute-on-System-Allocator-Declara.patch`

Remove `nothrow` Attribute on System Allocator Declarations

Malloc family in the Serenity doesn't provide throw attributes, and
jemalloc is trying to redeclare causing conflicts in the signature.

