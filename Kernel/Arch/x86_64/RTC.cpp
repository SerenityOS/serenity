/*
 * Copyright (c) 2018-2020, Andreas Kling <kling@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/Format.h>
#include <AK/NonnullOwnPtr.h>
#include <AK/Time.h>
#include <Kernel/Arch/Delay.h>
#include <Kernel/Arch/x86_64/CMOS.h>
#include <Kernel/Arch/x86_64/RTC.h>
#include <Kernel/Library/LockRefPtr.h>
#include <Kernel/Time/TimeManagement.h>

namespace Kernel {

ErrorOr<void> RTC::initialize()
{
    auto check_registers_against_preloaded_values = [](RTCRegisters const& other) -> ErrorOr<bool> {
        auto registers = TRY(RTC::read_registers());
        return registers == other;
    };

    RTCRegisters registers {};
    for (size_t attempt = 0; attempt < 5; attempt++) {
        registers = TRY(RTC::read_registers());

        if (TRY(check_registers_against_preloaded_values(registers)))
            break;

        if (attempt == 4) {
            dmesgln("RTC: Failed to read consistent registers after 5 attempts");
            return EIO;
        }
    }

    dmesgln("RTC: Year: {}, month: {}, day: {}, hour: {}, minute: {}, second: {}", registers.year, registers.month, registers.day, registers.hour, registers.minute, registers.second);

    auto days = days_since_epoch(registers.year, registers.month, registers.day);
    auto boot_time = ((days * 24 + registers.hour) * 60 + registers.minute) * 60 + registers.second;

    auto rtc = TRY(adopt_nonnull_own_or_enomem(new (nothrow) RTC(UnixDateTime::from_seconds_since_epoch(boot_time))));
    TRY(TimeManagement::the().register_rtc(move(rtc)));

    return {};
}

UnixDateTime RTC::boot_time() const
{
    return m_boot_time;
}

static bool update_in_progress()
{
    return CMOS::read(0x0a) & 0x80;
}

static u8 bcd_to_binary(u8 bcd)
{
    return (bcd & 0x0F) + ((bcd >> 4) * 10);
}

ErrorOr<RTC::RTCRegisters> RTC::read_registers()
{
    // NOTE: Let's wait 0.1 seconds until we stop trying to query the RTC CMOS
    size_t time_passed_in_milliseconds = 0;
    while (time_passed_in_milliseconds < 100) {
        if (!update_in_progress())
            break;

        time_passed_in_milliseconds++;
        if (time_passed_in_milliseconds == 100)
            return EIO;

        microseconds_delay(1000);
    }

    u8 status_b = CMOS::read(0x0B);

    u32 second = CMOS::read(0x00);
    u32 minute = CMOS::read(0x02);
    u32 hour = CMOS::read(0x04);
    u32 day = CMOS::read(0x07);
    u32 month = CMOS::read(0x08);
    u32 year = CMOS::read(0x09);

    bool is_pm = hour & 0x80;

    if (!(status_b & 0x04)) {
        second = bcd_to_binary(second);
        minute = bcd_to_binary(minute);
        hour = bcd_to_binary(hour & 0x7F);
        day = bcd_to_binary(day);
        month = bcd_to_binary(month);
        year = bcd_to_binary(year);
    }

    if (!(status_b & 0x02)) {
        // In the 12 hour clock, midnight and noon are 12, not 0. Map it to 0.
        hour %= 12;
        if (is_pm)
            hour += 12;
    }

    year += 2000;
    return RTCRegisters { second, minute, hour, day, month, year };
}
}
