/*
 * Copyright (c) 2021, the SerenityOS developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/NonnullOwnPtr.h>
#include <AK/Types.h>
#include <AK/Vector.h>
#include <Kernel/Bus/PCI/Device.h>
#include <Kernel/Bus/VirtIO/Transport/Entity.h>
#include <Kernel/Interrupts/PCIIRQHandler.h>

namespace Kernel::VirtIO {

class PCIeTransportLink final
    : public TransportEntity
    , public PCI::Device {
public:
    static ErrorOr<NonnullOwnPtr<TransportEntity>> create(PCI::DeviceIdentifier const& pci_identifier);

    virtual StringView device_name() const override { return "VirtIOTransportLink"sv; }
    virtual StringView determine_device_class_name() const override;

private:
    explicit PCIeTransportLink(PCI::DeviceIdentifier const& pci_identifier);

    // ^TransportEntity
    virtual ErrorOr<void> locate_configurations_and_resources(Badge<VirtIO::Device>) override;
    virtual ErrorOr<void> setup_interrupts(Badge<VirtIO::Device>, VirtIO::Device&, u16 queue_count) override;
    virtual void disable_interrupts(Badge<VirtIO::Device>) override;
    virtual void enable_interrupts(Badge<VirtIO::Device>) override;
    virtual ErrorOr<void> configure_queue_interrupt(u16 queue_index) override;

    enum class MSIXMode {
        None,
        SingleShared, // 1 vector: config changes and all queues on vector 0
        TwoVectors,   // 2 vectors: config changes on 0, all queues on 1
        PerQueue,     // 1 + N vectors: config changes on 0, queue k on k + 1
    };

    ErrorOr<MSIXMode> reserve_msix_vectors(u16 queue_count);
    ErrorOr<void> setup_msix_interrupts(VirtIO::Device&, u16 queue_count);

    Vector<NonnullOwnPtr<PCI::IRQHandler>> m_irq_handlers;
    MSIXMode m_msix_mode { MSIXMode::None };
};

};
