/*
 * Copyright (c) 2026, Lucas Chollet <lucas.chollet@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Atomic.h>
#include <AK/Types.h>
#include <Kernel/Locking/Spinlock.h>

namespace Kernel {

template<typename T, LockRank Rank>
class SequenceCounterProtected {
public:
    template<typename F>
    decltype(auto) read(F f) const
    {
        while (true) {
            u32 before = m_counter.load();

            if constexpr (SameAs<void, InvokeResult<F, T const&>>) {
                f(m_value);

                u32 after = m_counter.load();
                if (before % 2 == 0 && before == after)
                    return;
            } else {
                auto return_value = f(m_value);

                u32 after = m_counter.load();
                if (before % 2 == 0 && before == after)
                    return return_value;
            }
        }
    }

    template<CallableAs<void, T&> F>
    void write(F f)
    {
        SpinlockLocker locker { m_write_lock };
        m_counter.fetch_add(1);

        f(m_value);

        m_counter.fetch_add(1);
    }

private:
    Atomic<u32> m_counter { 0 };
    Spinlock<Rank> m_write_lock {};
    T m_value;
};

}
