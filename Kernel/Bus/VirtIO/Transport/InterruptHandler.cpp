/*
 * Copyright (c) 2023, Liav A. <liavalb@hotmail.co.il>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <Kernel/Bus/VirtIO/Device.h>
#include <Kernel/Bus/VirtIO/Transport/InterruptHandler.h>

namespace Kernel::VirtIO {

TransportInterruptHandler::TransportInterruptHandler(VirtIO::Device& parent_device)
    : m_parent_device(parent_device)
{
}

bool TransportInterruptHandler::notify_parent_device_on_interrupt()
{
    return m_parent_device.handle_irq({});
}

bool TransportInterruptHandler::notify_parent_device_on_config_interrupt()
{
    return m_parent_device.handle_config_irq({});
}

bool TransportInterruptHandler::notify_parent_device_on_queue_interrupt(Optional<u16> queue_index)
{
    return m_parent_device.handle_queue_irq({}, queue_index);
}

bool TransportInterruptHandler::notify_parent_device_on_shared_msix_interrupt()
{
    return m_parent_device.handle_shared_msix_irq({});
}

}
