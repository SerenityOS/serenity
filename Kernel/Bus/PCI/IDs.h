/*
 * Copyright (c) 2021, Gunnar Beutner <gbeutner@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

namespace Kernel::PCI {

enum VendorID {
    VirtIO = 0x1af4,
    Intel = 0x8086,
    WCH = 0x1c00,
    RedHat = 0x1b36,
    Realtek = 0x10ec,
    QEMUOld = 0x1234,
    VirtualBox = 0x80ee,
    VMWare = 0x15ad,
    Tdfx = 0x121a,
    RaspberryPi = 0x1de4,
};

enum DeviceID {
    VirtIONetAdapter = 0x1000,
    VirtIOBlockDevice = 0x1001,
    VirtIOConsole = 0x1003,
    VirtIOEntropy = 0x1005,
    VirtIONetAdapterModern = 0x1041,
    VirtIOBlockDeviceModern = 0x1042,
    VirtIOConsoleModern = 0x1043,
    VirtIOEntropyModern = 0x1044,
    VirtIOGPU = 0x1050,
    VirtIOInput = 0x1052,

    RaspberryPiRP1 = 0x0001,
};

}
