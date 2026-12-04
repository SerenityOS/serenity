/*
 * Copyright (c) 2025, the SerenityOS developers
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/Array.h>
#include <AK/NeverDestroyed.h>
#include <AK/Optional.h>
#include <AK/Time.h>
#include <Kernel/Arch/aarch64/Time/PL031.h>
#include <Kernel/Firmware/DeviceTree/Driver.h>
#include <Kernel/Firmware/DeviceTree/Management.h>

namespace Kernel {

PL031::PL031(Memory::TypedMapping<RTCRegisters volatile> rtc_registers)
    : m_rtc_registers(move(rtc_registers))
{
    m_boot_time = UnixDateTime::from_seconds_since_epoch(m_rtc_registers->data);
}

static constinit Array const compatibles_array = {
    "arm,pl031"sv,
};

EARLY_DEVICETREE_DRIVER(PL031Driver, compatibles_array);

// https://www.kernel.org/doc/Documentation/devicetree/bindings/rtc/arm,pl031.yaml
ErrorOr<void> PL031Driver::probe(DeviceTree::Device const& device, StringView) const
{
    auto rtc_registers_resource = TRY(device.get_resource(0));
    if (rtc_registers_resource.size < sizeof(PL031::RTCRegisters))
        return EINVAL;

    auto rtc_registers = TRY(Memory::map_typed_writable<PL031::RTCRegisters volatile>(rtc_registers_resource.paddr));
    auto rtc = TRY(adopt_nonnull_own_or_enomem(new (nothrow) PL031(move(rtc_registers))));
    TRY(TimeManagement::the().register_rtc(move(rtc)));

    return {};
}

}
