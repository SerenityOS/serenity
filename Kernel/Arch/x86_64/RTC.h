/*
 * Copyright (c) 2018-2020, Andreas Kling <kling@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Time.h>
#include <Kernel/Library/NonnullLockRefPtr.h>
#include <Kernel/Time/RealTimeClock.h>
#include <Kernel/UnixTypes.h>

namespace Kernel {

class RTC : public RealTimeClock {
public:
    static ErrorOr<void> initialize();

    virtual UnixDateTime boot_time() const override;

private:
    RTC(UnixDateTime boot_time)
        : m_boot_time(boot_time)
    {
    }

    struct RTCRegisters {
        u32 second;
        u32 minute;
        u32 hour;
        u32 day;
        u32 month;
        u32 year;

        constexpr bool operator==(RTCRegisters const& other) const = default;
    };

    static ErrorOr<RTCRegisters> read_registers();

    UnixDateTime m_boot_time;
};

}
