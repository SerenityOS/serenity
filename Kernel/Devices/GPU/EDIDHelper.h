/*
 * Copyright (c) 2022, Liav A. <liavalb@hotmail.co.il>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Array.h>
#include <AK/ByteBuffer.h>
#include <AK/Types.h>

namespace Kernel {

ErrorOr<ByteBuffer> generate_edid_for_generic_monitor(Optional<Array<u8, 3>> possible_manufacturer_id_string);

}
