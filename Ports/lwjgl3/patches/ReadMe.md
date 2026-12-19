# Patches for lwjgl3 on SerenityOS

## `0001-Add-support-for-selecting-a-target-platform.patch`

Add support for selecting a target platform


## `0002-Allow-STB-to-compile-on-Serenity.patch`

Allow STB to compile on Serenity


## `0003-Remove-templates-not-supported-on-SerenityOS.patch`

Remove templates not supported on SerenityOS

There's no easy way to toggle those off so let's just remove those two
outright.

## `0004-Fix-a-bug-when-some-OpenGL-functions-are-missing.patch`

Fix a bug when some OpenGL functions are missing

This would cause LWJGL to not evaulate some function lookups which
caused a single missing function from a certain version to make a bunch
of others end up also missing.

## `0005-Add-support-for-SerenityOS.patch`

Add support for SerenityOS


