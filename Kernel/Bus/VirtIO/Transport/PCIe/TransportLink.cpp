/*
 * Copyright (c) 2023, Liav A. <liavalb@hotmail.co.il>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/Array.h>
#include <Kernel/Bus/PCI/API.h>
#include <Kernel/Bus/PCI/IDs.h>
#include <Kernel/Bus/VirtIO/Transport/PCIe/InterruptHandler.h>
#include <Kernel/Bus/VirtIO/Transport/PCIe/TransportLink.h>

namespace Kernel::VirtIO {

ErrorOr<NonnullOwnPtr<TransportEntity>> PCIeTransportLink::create(PCI::DeviceIdentifier const& pci_identifier)
{
    return TRY(adopt_nonnull_own_or_enomem(new (nothrow) PCIeTransportLink(pci_identifier)));
}

StringView PCIeTransportLink::determine_device_class_name() const
{
    if (device_identifier().revision_id().value() == 0) {
        // Note: If the device is a legacy (or transitional) device, therefore,
        // probe the subsystem ID in the PCI header and figure out the
        auto subsystem_device_id = device_identifier().subsystem_id().value();
        switch (subsystem_device_id) {
        case 1:
            return "VirtIONetAdapter"sv;
        case 2:
            return "VirtIOBlockDevice"sv;
        case 3:
            return "VirtIOConsole"sv;
        case 4:
            return "VirtIORNG"sv;
        case 18:
            return "VirtIOInput"sv;
        default:
            dbgln("VirtIO: Unknown subsystem_device_id {}", subsystem_device_id);
            VERIFY_NOT_REACHED();
        }
    }

    auto id = device_identifier().hardware_id();
    VERIFY(id.vendor_id == PCI::VendorID::VirtIO);
    switch (id.device_id) {
    case PCI::DeviceID::VirtIONetAdapter:
    case PCI::DeviceID::VirtIONetAdapterModern:
        return "VirtIONetAdapter"sv;
    case PCI::DeviceID::VirtIOBlockDevice:
    case PCI::DeviceID::VirtIOBlockDeviceModern:
        return "VirtIOBlockDevice"sv;
    case PCI::DeviceID::VirtIOConsole:
    case PCI::DeviceID::VirtIOConsoleModern:
        return "VirtIOConsole"sv;
    case PCI::DeviceID::VirtIOEntropy:
    case PCI::DeviceID::VirtIOEntropyModern:
        return "VirtIORNG"sv;
    case PCI::DeviceID::VirtIOGPU:
        return "VirtIOGPU"sv;
    case PCI::DeviceID::VirtIOInput:
        return "VirtIOInput"sv;
    default:
        dbgln("VirtIO: Unknown device_id {:#x}", id.device_id);
        VERIFY_NOT_REACHED();
    }
}

ErrorOr<PCIeTransportLink::MSIXMode> PCIeTransportLink::reserve_msix_vectors(u16 queue_count)
{
    u16 table_size = device_identifier().get_msix_table_size();
    if (table_size == 0)
        return Error::from_errno(ENOTSUP);

    struct Candidate {
        MSIXMode mode;
        size_t vectors;
    };
    Array<Candidate, 3> candidates { {
        { MSIXMode::PerQueue, static_cast<size_t>(1) + queue_count },
        { MSIXMode::TwoVectors, 2 },
        { MSIXMode::SingleShared, 1 },
    } };

    Error last_error = Error::from_errno(ENOTSUP);
    for (auto candidate : candidates) {
        if (candidate.vectors > table_size)
            continue;
        // Skip TwoVectors when PerQueue already uses at most 2 vectors.
        if (candidate.mode == MSIXMode::TwoVectors && queue_count <= 1)
            continue;
        auto result = reserve_irqs(candidate.vectors, PCI::AllowedInterruptTypes::MSIX);
        if (!result.is_error())
            return candidate.mode;
        last_error = result.release_error();
    }

    return last_error;
}

ErrorOr<void> PCIeTransportLink::setup_msix_interrupts(VirtIO::Device& parent_device, u16 queue_count)
{
    VERIFY(m_common_cfg);
    using InterruptType = PCIeTransportInterruptHandler::InterruptType;

    m_msix_mode = TRY(reserve_msix_vectors(queue_count));

    auto add_handler = [&](size_t vector_index, InterruptType type, Optional<u16> queue_index = {}) -> ErrorOr<void> {
        auto irq = TRY(allocate_irq(vector_index));
        auto handler = TRY(PCIeTransportInterruptHandler::create(*this, parent_device, irq, type, queue_index));
        return m_irq_handlers.try_append(move(handler));
    };

    switch (m_msix_mode) {
    case MSIXMode::PerQueue:
        TRY(add_handler(0, InterruptType::MSIXConfig));
        for (u16 queue_index = 0; queue_index < queue_count; ++queue_index)
            TRY(add_handler(queue_index + 1, InterruptType::MSIXQueue, queue_index));
        break;
    case MSIXMode::TwoVectors:
        TRY(add_handler(0, InterruptType::MSIXConfig));
        TRY(add_handler(1, InterruptType::MSIXAllQueues));
        break;
    case MSIXMode::SingleShared:
        TRY(add_handler(0, InterruptType::MSIXShared));
        break;
    case MSIXMode::None:
        VERIFY_NOT_REACHED();
    }

    config_write16(*m_common_cfg, COMMON_CFG_MSIX_CONFIG, 0);
    if (config_read16(*m_common_cfg, COMMON_CFG_MSIX_CONFIG) == VIRTIO_MSI_NO_VECTOR) {
        dbgln("{}: Failed to configure MSI-X config vector", device_name());
        return Error::from_errno(EIO);
    }

    return {};
}

ErrorOr<void> PCIeTransportLink::setup_interrupts(Badge<VirtIO::Device>, VirtIO::Device& parent_device, u16 queue_count)
{
    VERIFY(m_irq_handlers.is_empty());

    if (m_common_cfg && is_msix_capable()) {
        auto msix_result = setup_msix_interrupts(parent_device, queue_count);
        if (!msix_result.is_error())
            return {};
        if (device_identifier().interrupt_pin().value() == 0)
            return msix_result.release_error();
        dbgln("{}: MSI-X setup failed ({}), falling back to pin interrupts", device_name(), msix_result.error());
        m_irq_handlers.clear();
        m_msix_mode = MSIXMode::None;
        disable_extended_message_signalled_interrupts();
    }

    if (device_identifier().interrupt_pin().value() == 0)
        return Error::from_errno(ENOTSUP);

    TRY(reserve_irqs(1, PCI::AllowedInterruptTypes::Pin));
    auto irq = TRY(allocate_irq(0));
    TRY(m_irq_handlers.try_append(TRY(PCIeTransportInterruptHandler::create(*this, parent_device, irq, PCIeTransportInterruptHandler::InterruptType::LegacyPin))));
    return {};
}

ErrorOr<void> PCIeTransportLink::configure_queue_interrupt(u16 queue_index)
{
    if (m_msix_mode == MSIXMode::None)
        return {};

    VERIFY(m_common_cfg);
    u16 vector = 0;
    switch (m_msix_mode) {
    case MSIXMode::PerQueue:
        vector = queue_index + 1;
        break;
    case MSIXMode::TwoVectors:
        vector = 1;
        break;
    case MSIXMode::SingleShared:
        vector = 0;
        break;
    case MSIXMode::None:
        VERIFY_NOT_REACHED();
    }

    config_write16(*m_common_cfg, COMMON_CFG_QUEUE_MSIX_VECTOR, vector);
    if (config_read16(*m_common_cfg, COMMON_CFG_QUEUE_MSIX_VECTOR) == VIRTIO_MSI_NO_VECTOR) {
        dbgln("{}: Failed to configure MSI-X vector {} for queue {}", device_name(), vector, queue_index);
        return Error::from_errno(EIO);
    }

    return {};
}

PCIeTransportLink::PCIeTransportLink(PCI::DeviceIdentifier const& pci_identifier)
    : PCI::Device(pci_identifier)
{
    dbgln("{}: Found @ {}", determine_device_class_name(), device_identifier().address());
}

ErrorOr<void> PCIeTransportLink::locate_configurations_and_resources(Badge<VirtIO::Device>)
{
    for (auto const& capability : device_identifier().capabilities()) {
        if (capability.id().value() == PCI::Capabilities::ID::VendorSpecific) {
            // We have a virtio_pci_cap
            Configuration config {};
            auto raw_config_type = capability.read8(0x3);
            // NOTE: The VirtIO specification allows iteration of configurations
            // through a special PCI capbility structure with the VIRTIO_PCI_CAP_PCI_CFG tag:
            //
            // "Each structure can be mapped by a Base Address register (BAR) belonging to the function, or accessed via
            // the special VIRTIO_PCI_CAP_PCI_CFG field in the PCI configuration space"
            //
            // "The VIRTIO_PCI_CAP_PCI_CFG capability creates an alternative (and likely suboptimal) access method
            // to the common configuration, notification, ISR and device-specific configuration regions."
            //
            // Also, it is *very* likely to see this PCI capability as the first vendor-specific capbility of a certain PCI function,
            // but this is not guaranteed by the VirtIO specification.
            // Therefore, ignore this type of configuration as this is not needed by our implementation currently.
            if (raw_config_type == static_cast<u8>(ConfigurationType::PCICapabilitiesAccess))
                continue;
            if (raw_config_type < static_cast<u8>(ConfigurationType::Common) || raw_config_type > static_cast<u8>(ConfigurationType::PCICapabilitiesAccess)) {
                dbgln_if(VIRTIO_DEBUG, "{}: Ignoring unknown capability configuration type: {}", device_name(), raw_config_type);
                continue;
            }
            config.cfg_type = static_cast<ConfigurationType>(raw_config_type);
            auto cap_length = capability.read8(0x2);
            if (cap_length < 0x10) {
                dbgln("{}: Unexpected capability size: {}", device_name(), cap_length);
                break;
            }
            config.resource_index = capability.read8(0x4);
            if (config.resource_index > 0x5) {
                dbgln("{}: Unexpected capability BAR value: {}", device_name(), config.resource_index);
                break;
            }
            config.offset = capability.read32(0x8);
            config.length = capability.read32(0xc);
            // NOTE: Configuration length of zero is an invalid configuration, or at the very least a configuration
            // type we don't know how to handle correctly...
            // The VIRTIO_PCI_CAP_PCI_CFG configuration structure has length of 0
            // but because we ignore that type and all other types should have a length
            // greater than 0, we should ignore any other configuration in case this condition is not met.
            if (config.length == 0) {
                dbgln("{}: Found configuration {}, with invalid length of 0", device_name(), (u32)config.cfg_type);
                continue;
            }
            dbgln_if(VIRTIO_DEBUG, "{}: Found configuration {}, resource: {}, offset: {}, length: {}", device_name(), (u32)config.cfg_type, config.resource_index, config.offset, config.length);
            if (config.cfg_type == ConfigurationType::Common)
                m_use_mmio.set();
            else if (config.cfg_type == ConfigurationType::Notify)
                m_notify_multiplier = capability.read32(0x10);

            TRY(m_configs.try_append(config));
        }
    }

    if (m_use_mmio.was_set()) {
        for (auto& cfg : m_configs) {
            if (m_register_bases[cfg.resource_index])
                continue;
            auto mapping_io_window = TRY(IOWindow::create_for_pci_device_bar(device_identifier(), static_cast<PCI::HeaderType0BaseRegister>(cfg.resource_index)));
            m_register_bases[cfg.resource_index] = move(mapping_io_window);
        }
        m_common_cfg = TRY(get_config(ConfigurationType::Common, 0));
        m_notify_cfg = TRY(get_config(ConfigurationType::Notify, 0));
        m_isr_cfg = TRY(get_config(ConfigurationType::ISR, 0));
    } else {
        auto mapping_io_window = TRY(IOWindow::create_for_pci_device_bar(device_identifier(), PCI::HeaderType0BaseRegister::BAR0));
        m_register_bases[0] = move(mapping_io_window);
    }

    PCI::enable_memory_space(device_identifier());
    PCI::enable_bus_mastering(device_identifier());
    return {};
}

void PCIeTransportLink::disable_interrupts(Badge<VirtIO::Device>)
{
    if (get_interrupt_type() == PCI::InterruptType::PIN)
        disable_pin_based_interrupts();
    for (auto& handler : m_irq_handlers)
        handler->disable_irq();
}

void PCIeTransportLink::enable_interrupts(Badge<VirtIO::Device>)
{
    for (auto& handler : m_irq_handlers)
        handler->enable_irq();
    if (get_interrupt_type() == PCI::InterruptType::PIN)
        enable_pin_based_interrupts();
}

}
