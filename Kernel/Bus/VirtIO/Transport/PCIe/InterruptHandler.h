/*
 * Copyright (c) 2023, Liav A. <liavalb@hotmail.co.il>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <Kernel/Bus/VirtIO/Device.h>
#include <Kernel/Bus/VirtIO/Transport/InterruptHandler.h>
#include <Kernel/Bus/VirtIO/Transport/PCIe/TransportLink.h>
#include <Kernel/Interrupts/PCIIRQHandler.h>

namespace Kernel::VirtIO {

class PCIeTransportInterruptHandler final
    : public TransportInterruptHandler
    , public PCI::IRQHandler {
public:
    enum class InterruptType {
        LegacyPin,     // INTx via ISR status register
        MSIXConfig,    // dedicated config-change vector
        MSIXQueue,     // dedicated vector for m_queue_index
        MSIXAllQueues, // vector shared by all queues (2-vector mode)
        MSIXShared,    // single vector shared by config and all queues
    };

    static ErrorOr<NonnullOwnPtr<PCIeTransportInterruptHandler>> create(PCIeTransportLink&, VirtIO::Device&, InterruptNumber irq, InterruptType = InterruptType::LegacyPin, Optional<u16> queue_index = {});
    virtual ~PCIeTransportInterruptHandler() override = default;

    virtual StringView purpose() const override { return "VirtIO PCI IRQ Handler"sv; }

private:
    PCIeTransportInterruptHandler(PCIeTransportLink&, VirtIO::Device&, InterruptNumber irq, InterruptType, Optional<u16> queue_index);

    //^ IRQHandler
    virtual bool handle_irq() override;

    InterruptType m_interrupt_type { InterruptType::LegacyPin };
    Optional<u16> m_queue_index; // Set for MSIXQueue; empty checks all queues
};
}
