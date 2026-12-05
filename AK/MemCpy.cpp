/*
 * Copyright (c) 2026, Sönke Holz <soenke.holz@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/MemCpy.h>

namespace AK {

static void* memcpy_bytewise(void* dest_ptr, void const* src_ptr, size_t n)
{
    u8* pd = (u8*)dest_ptr;
    u8 const* ps = (u8 const*)src_ptr;
    for (; n--;)
        *pd++ = *ps++;
    return dest_ptr;
}

void* memcpy(void* dest_ptr, void const* src_ptr, size_t n)
{
    auto* dest = static_cast<u8*>(dest_ptr);
    auto const* src = static_cast<u8 const*>(src_ptr);

    auto dest_addr = reinterpret_cast<FlatPtr>(dest);
    auto src_addr = reinterpret_cast<FlatPtr>(src);

    // We can only copy in word-sized chunks if incrementing both pointers at once
    // will cause them both to be aligned properly. This is the case if they have the same misalignment.
    if (dest_addr % sizeof(FlatPtr) != src_addr % sizeof(FlatPtr))
        return memcpy_bytewise(dest_ptr, src_ptr, n);

    auto is_word_aligned = [](auto ptr) {
        return reinterpret_cast<FlatPtr>(ptr) % sizeof(FlatPtr) == 0;
    };

    // Copy bytewise until both pointers are word-aligned.
    while (n > 0 && !is_word_aligned(dest)) {
        *dest++ = *src++;
        n--;
    }

    // src should also be word-aligned now.
    // But we shouldn't VERIFY() this, as we can't be sure that VERIFY does not cause a call to memcpy().

    auto* dest_word = reinterpret_cast<FlatPtr*>(dest);
    auto const* src_word = reinterpret_cast<FlatPtr const*>(src);

    // Copy in word-sized chunks.
#pragma GCC unroll 8
    while (n >= sizeof(FlatPtr)) {
        *dest_word++ = *src_word++;
        n -= sizeof(FlatPtr);
    }

    dest = reinterpret_cast<u8*>(dest_word);
    src = reinterpret_cast<u8 const*>(src_word);

    // Copy remaining tail bytes.
    while (n > 0) {
        *dest++ = *src++;
        n--;
    }

    return dest_ptr;
}

}
