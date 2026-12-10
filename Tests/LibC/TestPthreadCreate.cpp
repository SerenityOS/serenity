/*
 * Copyright (c) 2026, the SerenityOS developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/Atomic.h>
#include <LibTest/TestCase.h>
#include <pthread.h>
#include <sched.h>

static constexpr size_t thread_count = 8;

struct ThreadData {
    size_t index { 0 };
    size_t seen_index { 0 };
    void* stack_address { nullptr };
};

static Atomic<size_t> s_started_threads { 0 };

static void* record_stack(void* argument)
{
    auto* data = static_cast<ThreadData*>(argument);
    int local = 0;
    data->stack_address = &local;
    // Keep every thread alive until all have started, so that their stacks would overlap if shared.
    s_started_threads++;
    while (s_started_threads.load() < thread_count)
        sched_yield();
    data->seen_index = data->index;
    return nullptr;
}

TEST_CASE(reused_attributes_give_each_thread_its_own_stack)
{
    pthread_attr_t attributes;
    EXPECT_EQ(pthread_attr_init(&attributes), 0);
    size_t stack_size_before = 0;
    EXPECT_EQ(pthread_attr_getstacksize(&attributes, &stack_size_before), 0);

    ThreadData data[thread_count];
    pthread_t threads[thread_count];
    for (size_t i = 0; i < thread_count; ++i) {
        data[i].index = i;
        EXPECT_EQ(pthread_create(&threads[i], &attributes, record_stack, &data[i]), 0);
    }
    for (size_t i = 0; i < thread_count; ++i)
        EXPECT_EQ(pthread_join(threads[i], nullptr), 0);

    for (size_t i = 0; i < thread_count; ++i) {
        EXPECT_EQ(data[i].seen_index, i);
        for (size_t j = i + 1; j < thread_count; ++j)
            EXPECT_NE(data[i].stack_address, data[j].stack_address);
    }

    // pthread_create() must not write back into the caller's attributes.
    size_t stack_size_after = 0;
    EXPECT_EQ(pthread_attr_getstacksize(&attributes, &stack_size_after), 0);
    EXPECT_EQ(stack_size_after, stack_size_before);
    void* stack_address = nullptr;
    size_t stack_size = 0;
    EXPECT_EQ(pthread_attr_getstack(&attributes, &stack_address, &stack_size), 0);
    EXPECT_EQ(stack_address, nullptr);

    pthread_attr_destroy(&attributes);
}
