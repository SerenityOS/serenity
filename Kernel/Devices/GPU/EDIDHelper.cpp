/*
 * Copyright (c) 2022, Liav A. <liavalb@hotmail.co.il>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <Kernel/Devices/GPU/EDIDHelper.h>

namespace Kernel {

ErrorOr<ByteBuffer> generate_edid_for_generic_monitor(Optional<Array<u8, 3>> possible_manufacturer_id_string)
{
    u8 raw_manufacturer_id[2] = { 0x0, 0x0 };
    if (possible_manufacturer_id_string.has_value()) {
        Array<u8, 3> manufacturer_id_string = possible_manufacturer_id_string.release_value();
        u8 byte1 = (((static_cast<u8>(manufacturer_id_string[0]) - '@') & 0x1f) << 2) | (((static_cast<u8>(manufacturer_id_string[1]) - '@') >> 3) & 3);
        u8 byte2 = ((static_cast<u8>(manufacturer_id_string[2]) - '@') & 0x1f) | (((static_cast<u8>(manufacturer_id_string[1]) - '@') << 5) & 0xe0);
        Array<u8, 2> manufacturer_id_string_packed_bytes = { byte1, byte2 };
        raw_manufacturer_id[0] = manufacturer_id_string_packed_bytes[1];
        raw_manufacturer_id[1] = manufacturer_id_string_packed_bytes[0];
    }

    // https://en.wikipedia.org/wiki/Extended_Display_Identification_Data#EDID_1.4_data_format
    Array<u8, 128> virtual_monitor_edid = {
        0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00,             // Header
        raw_manufacturer_id[1], raw_manufacturer_id[0],             // Manufacturer ID
        0x00, 0x00,                                                 // Manufacturer product code
        0x00, 0x00, 0x00, 0x00,                                     // Serial number
        0x01,                                                       // Week of manufacture
        0x00,                                                       // Year of manufacture
        0x01, 0x03,                                                 // EDID version: 1.3
        0x80,                                                       // Video input parameters bitmap: digital, undefined bit depth, undefined video interface
        0x00,                                                       // Horizontal screen size, in centimeters
        0x00,                                                       // Vertical screen size, in centimeters
        0x78,                                                       // Display gamma: 2.2
        0xEE,                                                       // Supported features bitmap: DPMS standby, DPMS suspend, DPMS active-off, RGB 4:4:4 + YCrCb 4:4:4, sRGB color space, preferred timing mode specified in descriptor block 1
        0xEE, 0x91, 0xA3, 0x54, 0x4C, 0x99, 0x26, 0x0F, 0x50, 0x54, // Chromaticity coordinates for sRGB
        0x21, 0x08, 0x00,                                           // Established timing bitmap: 640x480@60, 800x600@60, 1024x768@60
        0xd1, 0xc0,                                                 // Standard timing: 1920x1080 @ 60 Hz
        0xb3, 0x00,                                                 // Standard timing: 1680x1050 @ 60 Hz
        0xa9, 0xc0,                                                 // Standard timing: 1600x900 @ 60 Hz
        0x95, 0x00,                                                 // Standard timing: 1440x900 @ 60 Hz
        0x8b, 0xc0,                                                 // Standard timing: 1360x768 @ 60 Hz
        0x81, 0x80,                                                 // Standard timing: 1280x1024 @ 60 Hz
        0x81, 0x40,                                                 // Standard timing: 1280x960 @ 60 Hz
        0x81, 0xc0,                                                 // Standard timing: 1280x720 @ 60 Hz

        // Preferred timing descriptor: 1024x768 @ 60 Hz, timings based on http://www.tinyvga.com/vga-timing/1024x768@60Hz
        0x64, 0x19, 0x00, 0x40, 0x41, 0x00, 0x26, 0x30, 0x18, 0x88, 0x36, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x18,

        // Descriptor 2: Display Range Limits: 0-200Hz vertical, 0-200KHz horizontal, 1000MHz pixel clock
        0x00, 0x00, 0x00, 0xFD, 0x00,
        0x00, 0xC8, 0x00, 0xC8, 0x64, 0x00, 0x0A, 0x20, 0x20, 0x20,
        0x20, 0x20,
        0x20,

        // Descriptor 3: Monitor Desciptor (Monitor name)
        0x00, 0x00, 0x00, 0xFC, 0x00,
        'G', 'e', 'n', 'e', 'r', 'i', 'c', 'S', 'c', 'r', 'e', 'e', 'n',

        // Descriptor 4: Monitor Desciptor (Dummy identifier)
        0x00, 0x00, 0x00, 0x10, 0x00,
        0x0A, 0x20, 0x20, 0x20, 0x20, 0x20,
        0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
        0x20,

        0x00, // Number of extensions to follow: 0
        0x00  // Checksum
    };

    // Note: Fix checksum to avoid warnings about checksum mismatch.
    size_t checksum = 0;
    // Note: Read all 127 bytes to add them to the checksum. Byte 128 is zeroed so
    // we could technically add it to the sum result, but it could lead to an error if it contained
    // a non-zero value, so we are not using it.
    for (size_t index = 0; index < sizeof(virtual_monitor_edid) - 1; index++)
        checksum += virtual_monitor_edid[index];
    virtual_monitor_edid[127] = 0x100 - checksum;

    return ByteBuffer::copy(virtual_monitor_edid);
}

}
