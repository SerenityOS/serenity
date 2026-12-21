/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "Table.h"
#include <AK/BitCast.h>

namespace ACPI {

bool validate_table(ReadonlyBytes table)
{
    if (table.size() < sizeof(Structures::SDTHeader))
        return false;

    auto const& header = *reinterpret_cast<Structures::SDTHeader const*>(table.data());
    if (header.length < sizeof(Structures::SDTHeader) || header.length > table.size())
        return false;

    u8 checksum = 0;
    for (size_t i = 0; i < header.length; i++)
        checksum += table[i];

    return checksum == 0;
}

}
