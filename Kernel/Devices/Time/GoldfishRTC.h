/*
 * Copyright (c) 2026, Sönke Holz <soenke.holz@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <Kernel/Memory/TypedMapping.h>
#include <Kernel/Time/RealTimeClock.h>

namespace Kernel {

class GoldfishRTC : public RealTimeClock {
public:
    struct Registers;

    GoldfishRTC(Memory::TypedMapping<Registers volatile>);

    virtual UnixDateTime boot_time() const override { return m_boot_time; }
    UnixDateTime current_time() const;

private:
    Memory::TypedMapping<Registers volatile> m_registers;
    UnixDateTime m_boot_time;
};

}
