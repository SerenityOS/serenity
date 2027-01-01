/*
 * Copyright (c) 2026, the SerenityOS developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/ByteString.h>
#include <AK/StringImpl.h>
#include <LibTest/TestCase.h>
#include <LibThreading/Thread.h>

// Each thread only uses its own ByteStrings. Moving a ByteString makes the moved-from
// string refer to the shared empty StringImpl, so both threads change its reference count.
TEST_CASE(byte_string_moves_in_two_threads)
{
    auto reference_count_before = StringImpl::the_empty_stringimpl().ref_count();

    {
        auto make_work = [] {
            return []() -> intptr_t {
                for (size_t i = 0; i < 1'000'000; ++i) {
                    ByteString string = "x"sv;
                    ByteString moved_to = move(string);
                }
                return 0;
            };
        };

        auto first_thread = Threading::Thread::construct(make_work());
        auto second_thread = Threading::Thread::construct(make_work());
        first_thread->start();
        second_thread->start();
        (void)first_thread->join();
        (void)second_thread->join();
    }

    EXPECT_EQ(StringImpl::the_empty_stringimpl().ref_count(), reference_count_before);
}
