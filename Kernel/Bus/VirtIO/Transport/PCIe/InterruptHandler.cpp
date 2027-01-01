/*
 * Copyright (c) 2021-2022, Liav A. <liavalb@hotmail.co.il>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <Kernel/Bus/VirtIO/Transport/PCIe/InterruptHandler.h>

namespace Kernel::VirtIO {

ErrorOr<NonnullOwnPtr<PCIeTransportInterruptHandler>> PCIeTransportInterruptHandler::create(PCIeTransportLink& transport_link, VirtIO::Device& parent_device, InterruptNumber irq, InterruptType interrupt_type, Optional<u16> queue_index)
{
    return TRY(adopt_nonnull_own_or_enomem(new (nothrow) PCIeTransportInterruptHandler(transport_link, parent_device, irq, interrupt_type, queue_index)));
}

PCIeTransportInterruptHandler::PCIeTransportInterruptHandler(PCIeTransportLink& transport_link, VirtIO::Device& parent_device, InterruptNumber irq, InterruptType interrupt_type, Optional<u16> queue_index)
    : TransportInterruptHandler(parent_device)
    , PCI::IRQHandler(transport_link, irq)
    , m_interrupt_type(interrupt_type)
    , m_queue_index(queue_index)
{
}

bool PCIeTransportInterruptHandler::handle_irq()
{
    switch (m_interrupt_type) {
    case InterruptType::LegacyPin:
        return notify_parent_device_on_interrupt();
    case InterruptType::MSIXConfig:
        return notify_parent_device_on_config_interrupt();
    case InterruptType::MSIXQueue:
        return notify_parent_device_on_queue_interrupt(m_queue_index);
    case InterruptType::MSIXAllQueues:
        return notify_parent_device_on_queue_interrupt({});
    case InterruptType::MSIXShared:
        return notify_parent_device_on_shared_msix_interrupt();
    }
    VERIFY_NOT_REACHED();
}

}
