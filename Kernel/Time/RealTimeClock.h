/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/AtomicRefCounted.h>
#include <AK/Forward.h>

namespace Kernel {

class RealTimeClock {
public:
    virtual ~RealTimeClock() = default;

    virtual UnixDateTime boot_time() const = 0;
};

}
