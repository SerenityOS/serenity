/*
 * Copyright (c) 2026, Leon Albrecht <leon.a@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Format.h>
#include <AK/StringView.h>
#include <AK/Types.h>

namespace AK {

// FIXME: Clang does not like designated initializers with ranges
// clang-format off
constexpr u32 UTF8_DFA[256] = {
    /* 00-7f = */ 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 0xcae2ab8a, 
    /* 80-8f = */ 0xaaf05f22, 0xaaf05f22, 0xaaf05f22, 0xaaf05f22, 0xaaf05f22, 0xaaf05f22, 0xaaf05f22, 0xaaf05f22, 0xaaf05f22, 0xaaf05f22, 0xaaf05f22, 0xaaf05f22, 0xaaf05f22, 0xaaf05f22, 0xaaf05f22, 0xaaf05f22, 
    /* 90-9f = */ 0xbff05f22, 0xbff05f22, 0xbff05f22, 0xbff05f22, 0xbff05f22, 0xbff05f22, 0xbff05f22, 0xbff05f22, 0xbff05f22, 0xbff05f22, 0xbff05f22, 0xbff05f22, 0xbff05f22, 0xbff05f22, 0xbff05f22, 0xbff05f22, 
    /* a0-bf = */ 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 0xbf905f22, 
    /* c0-c1 = */ 0xcb8cb918, 0xcb8cb918, 
    /* c2-df = */ 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 0xcb8dc637, 
    /* e0 =    */ 0xcb965dd8,
    /* e1-ec = */ 0xc8c7771c, 0xc8c7771c, 0xc8c7771c, 0xc8c7771c, 0xc8c7771c, 0xc8c7771c, 0xc8c7771c, 0xc8c7771c, 0xc8c7771c, 0xc8c7771c, 0xc8c7771c, 0xc8c7771c, 
    /* ed =    */ 0xc63318cc,
    /* ee-ef = */ 0xc8c7771c, 0xc8c7771c, 
    /* f0 =    */ 0xcabaeeea,
    /* f1-f3 = */ 0xc8c95725, 0xc8c95725, 0xc8c95725, 
    /* f4 =    */ 0xc6546551,
    /* f5-ff = */ 0xcb8cb918, 0xcb8cb918, 0xcb8cb918, 0xcb8cb918, 0xcb8cb918, 0xcb8cb918, 0xcb8cb918, 0xcb8cb918, 0xcb8cb918, 0xcb8cb918, 0xcb8cb918, 
};

constexpr u32 WTF8_DFA[256] = {
    /* 00-7f = */ 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 0xfcb003c3, 
    /* 80-8f = */ 0xcb0c390b, 0xcb0c390b, 0xcb0c390b, 0xcb0c390b, 0xcb0c390b, 0xcb0c390b, 0xcb0c390b, 0xcb0c390b, 0xcb0c390b, 0xcb0c390b, 0xcb0c390b, 0xcb0c390b, 0xcb0c390b, 0xcb0c390b, 0xcb0c390b, 0xcb0c390b, 
    /* 90-9f = */ 0x30c390b, 0x30c390b, 0x30c390b, 0x30c390b, 0x30c390b, 0x30c390b, 0x30c390b, 0x30c390b, 0x30c390b, 0x30c390b, 0x30c390b, 0x30c390b, 0x30c390b, 0x30c390b, 0x30c390b, 0x30c390b, 
    /* a0-bf = */ 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 0x730c390b, 
    /* c0-c1 = */ 0x7e5ad679, 0x7e5ad679, 
    /* c2-df = */ 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 0x3cb4f2d2, 
    /* e0 =    */ 0x1e5b2d6c,
    /* e1-ef = */ 0xf96acf2b, 0xf96acf2b, 0xf96acf2b, 0xf96acf2b, 0xf96acf2b, 0xf96acf2b, 0xf96acf2b, 0xf96acf2b, 0xf96acf2b, 0xf96acf2b, 0xf96acf2b, 0xf96acf2b, 0xf96acf2b, 0xf96acf2b, 0xf96acf2b, 
    /* f0 =    */ 0xf97cb5f,
    /* f1-f3 = */ 0xfcb1e7c7, 0xfcb1e7c7, 0xfcb1e7c7, 
    /* f4 =    */ 0xf9fd67f5,
    /* f5-ff = */ 0x7e5ad679, 0x7e5ad679, 0x7e5ad679, 0x7e5ad679, 0x7e5ad679, 0x7e5ad679, 0x7e5ad679, 0x7e5ad679, 0x7e5ad679, 0x7e5ad679, 0x7e5ad679, 
};

// clang-format on

constexpr size_t validate_utf8(StringView str)
{
    // This rejects surrogates, and just checks if something looks like valid utf-8
    // returning the index of the first invalid byte, or the StringViews length if the string is valid
    size_t i = 0;

    u8 const* buf = (u8 const*)str.characters_without_null_termination();
    // ASCII fast path:
    while (i < str.length() && buf[i] < 0x80) {
        ++i;
    }

    if (i == str.length())
        return i;

    // Slow Path: Shift-DFA
    // courtesy of https://orlp.net/blog/utf8-dfa/
    // Underlying transition table:
    // STATES = ["ACC", "SYNC", "1/2", "1/3", "2/3", "1/4", "2/4", "3/4", "E0", "ED", "F0", "F4"]
    // CONT = {'SYNC': 'SYNC', '1/2': 'ACC', '1/3': '2/3', '2/3': 'ACC', '1/4': '2/4', '2/4': '3/4', '3/4': 'ACC'}
    // CLASSES = {
    //     '00-7f': {'ACC': 'ACC', 'SYNC': 'ACC'},
    //     '80-8f': {**CONT, 'ED': '2/3', 'F4': '2/4'},
    //     '90-9f': {**CONT, 'ED': '2/3', 'F0': '2/4'},
    //     'a0-bf': {**CONT, 'E0': '2/3', 'F0': '2/4'},
    //     'c0-c1 f5-ff': {},
    //     'c2-df': {'ACC': '1/2', 'SYNC': '1/2'},
    //     'e0': {'ACC': 'E0', 'SYNC': 'E0'},
    //     'e1-ec ee-ef': {'ACC': '1/3', 'SYNC': '1/3'},
    //     'ed': {'ACC': 'ED', 'SYNC': 'ED'},
    //     'f0': {'ACC': 'F0', 'SYNC': 'F0'},
    //     'f1-f3': {'ACC': '1/4', 'SYNC': '1/4'},
    //     'f4': {'ACC': 'F4', 'SYNC': 'F4'},
    // }

    // Magic numbers:
    // Set of valid states
    // Technically only 5 bits
    // All non listed ones are "invalid"
    enum State : u32 { // Partial:
        _3_OUT_4 = 0,  // 3
        ACCEPT = 2,    // 0
        _1_OUT_3 = 7,  // 1
        _1_OUT_4 = 9,  // 1
        _1_OUT_2 = 13, // 1
        _2_OUT_4 = 15, // 2
        SYNC = 16,     // 1
        _ED = 19,      // 1
        _F4 = 20,      // 1
        _E0 = 22,      // 1
        _F0 = 26,      // 1
        _2_OUT_3 = 30, // 2
    };

    // Computed by: sum(1<<s for s in State)
    constexpr u32 valid_states_bit_map = 0b1000100010110011010001010000101;
    // Calculated by checking for which bias we can `or` together the map of lengths, such that
    // the `partial` function gets the correct solutions, or acquired with the solver, as mentioned below
    constexpr u32 backtrack_map = 0x9228'3845;
    constexpr u32 backtrack_rotation = 12;

    // State transition
    auto step = [](State s, u8 b) constexpr -> State { return State(UTF8_DFA[b] >> (s & 31)); };
    // Check if the state is valid
    auto is_error = [&](State s) constexpr { return !((valid_states_bit_map >> (s & 31)) & 1); };
    // Return number of bytes consumed by a partial trailing codepoint
    auto partial = [&](State s) constexpr { return (backtrack_map >> ((s + backtrack_rotation) & 31)) & 3; };

    State state = ACCEPT;
    // Check blocks of 32 bytes at a time
    for (; i + 32 <= str.length(); i += 32) {
        State s1 = state;
        State s2 = SYNC;
        // By slicing it in not quite half and checking both slices in parallel
        // The "sync" state absorbs any possibly preceding continuation bytes
        // and the possible missed error is caught by the slight overlap
        for (int j = 0; j < 18; j++) {
            s1 = step(s1, buf[i + j]);
            s2 = step(s2, buf[i + j + 14]);
        }

        if (is_error(s1) || is_error(s2))
            break;
        // Only if both slices are error free can we bump the state
        // Note: This means we repeat a bit of work in the unhappy path
        state = s2;
    }

    for (; i < str.length(); i++) {
        State temp = step(state, buf[i]);
        if (is_error(temp))
            break;
        state = temp;
    }

    return i - partial(state);
}

constexpr size_t validate_wtf8(StringView str)
{
    // This allows surrogates, but does not check if they are paired
    // returning the index of the first invalid byte, or the StringViews length if the string is valid
    size_t i = 0;

    u8 const* buf = (u8 const*)str.characters_without_null_termination();
    // ASCII fast path:
    while (i < str.length() && buf[i] < 0x80)
        ++i;

    if (i == str.length())
        return i;

    // Slow Path: Shift-DFA
    // courtesy of https://orlp.net/blog/utf8-dfa/
    // Underlying transition table:
    // Changes:
    //  * Removed special casing of ED, to allow surrogates
    //  * Added a section to the solver that forces a 32 bit solution for the backtrack_map
    // STATES = ["ACC", "SYNC", "1/2", "1/3", "2/3", "1/4", "2/4", "3/4", "E0", "F0", "F4"]
    // CONT = {'SYNC': 'SYNC', '1/2': 'ACC', '1/3': '2/3', '2/3': 'ACC', '1/4': '2/4', '2/4': '3/4', '3/4': 'ACC'}
    // CLASSES = {
    //     '00-7f': {'ACC': 'ACC', 'SYNC': 'ACC'},
    //     '80-8f': {**CONT, 'F4': '2/4'},
    //     '90-9f': {**CONT, 'F0': '2/4'},
    //     'a0-bf': {**CONT, 'E0': '2/3', 'F0': '2/4'},
    //     'c0-c1 f5-ff': {},
    //     'c2-df': {'ACC': '1/2', 'SYNC': '1/2'},
    //     'e0': {'ACC': 'E0', 'SYNC': 'E0'},
    //     'e1-ef': {'ACC': '1/3', 'SYNC': '1/3'},
    //     'f0': {'ACC': 'F0', 'SYNC': 'F0'},
    //     'f1-f3': {'ACC': '1/4', 'SYNC': '1/4'},
    //     'f4': {'ACC': 'F4', 'SYNC': 'F4'},
    // }

    // Magic numbers:
    enum State : u32 { // Partial
        SYNC = 2,      // 0
        _3_OUT_4 = 4,  // 3
        _2_OUT_4 = 6,  // 2
        _1_OUT_3 = 10, // 1
        _2_OUT_3 = 14, // 2
        ACCEPT = 16,   // 0
        _1_OUT_4 = 17, // 1
        _1_OUT_2 = 20, // 1
        _F0 = 23,      // 0
        _E0 = 27,      // 0
        _F4 = 29,      // 0
    };
    constexpr u32 valid_states_bit_map = 0b101000100100110100010001010100;
    // FIXME: Is there a different solution where this stays in 32 bits?
    constexpr u32 backtrack_map = 0x52595769;
    constexpr u32 backtrack_rotation = 15;

    // State transition
    auto step = [](State s, u8 b) constexpr { return State(WTF8_DFA[b] >> (s & 31)); };
    // Check if the state is valid
    auto is_error = [&](State s) constexpr { return !((valid_states_bit_map >> (s & 31)) & 1); };
    // Return number of bytes consumed by a partial trailing codepoint
    auto partial = [&](State s) constexpr { return (backtrack_map >> ((s + backtrack_rotation) & 31)) & 3; };

    State state = ACCEPT;
    // Check blocks of 32 bytes at a time
    for (; i + 32 <= str.length(); i += 32) {
        State s1 = state;
        State s2 = SYNC;
        // By slicing it in not quite half and checking both slices in parallel
        // The "sync" state absorbs any possibly preceding continuation bytes
        // and the possible missed error is caught by the slight overlap
        for (int j = 0; j < 18; j++) {
            s1 = step(s1, buf[i + j]);
            s2 = step(s2, buf[i + j + 14]);
        }

        if (is_error(s1) || is_error(s2))
            break;
        // Only if both slices are error free can we bump the state
        // Note: This means we repeat a bit of work in the unhappy path
        state = s2;
    }

    for (; i < str.length(); ++i) {
        State temp = step(state, buf[i]);
        if (is_error(temp))
            break;
        state = temp;
    }

    return i - partial(state);
}

}
