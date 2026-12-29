/*
 * Copyright (c) 2020, Liav A. <liavalb@hotmail.co.il>
 * Copyright (c) 2022, Timon Kruiper <timonkruiper@gmail.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/GenericShorthands.h>
#include <AK/NeverDestroyed.h>
#include <Kernel/Arch/aarch64/InterruptManagement.h>
#include <Kernel/Arch/aarch64/Interrupts/GICv2.h>
#include <Kernel/Arch/aarch64/Interrupts/GICv3.h>
#include <Kernel/Firmware/ACPI/Parser.h>
#include <Kernel/Library/Panic.h>

namespace Kernel {

static NeverDestroyed<Vector<NonnullLockRefPtr<IRQController>>> s_interrupt_controllers;
static InterruptManagement* s_interrupt_management;

bool InterruptManagement::initialized()
{
    return s_interrupt_management != nullptr;
}

InterruptManagement& InterruptManagement::the()
{
    VERIFY(InterruptManagement::initialized());
    return *s_interrupt_management;
}

static ErrorOr<void> find_interrupt_controllers_in_acpi_madt_table(PhysicalAddress madt_table_paddr)
{
    auto madt = TRY(Memory::map_typed<::ACPI::Structures::MADT const>(madt_table_paddr));

    if (madt->h.length < sizeof(::ACPI::Structures::MADT)) {
        dmesgln("ACPI: MADT table is too small");
        return EINVAL;
    }

    auto entry_array_size = madt->h.length - offsetof(::ACPI::Structures::MADT, entries);

    Optional<::ACPI::Structures::MADTEntries::GICCPUInterface> gic_boot_cpu_interface_entry;
    Optional<::ACPI::Structures::MADTEntries::GICDistributor> gic_distributor_entry;
    Vector<::ACPI::Structures::MADTEntries::GICRedistributor> gic_redistributor_entries;

    auto boot_cpu_mpidr = Aarch64::MPIDR_EL1::read();

    auto current_entry_vaddr = VirtualAddress { madt->entries };
    while (entry_array_size > 0) {
        auto const* entry_header = reinterpret_cast<::ACPI::Structures::MADTEntryHeader const*>(current_entry_vaddr.as_ptr());

        switch (entry_header->type) {
            using enum ::ACPI::Structures::MADTEntryType;

        case GIC_CPU_Interface: {
            auto const* entry = reinterpret_cast<::ACPI::Structures::MADTEntries::GICCPUInterface const*>(entry_header);

            auto mpidr = entry->mpidr;
            if ((((mpidr >> ::ACPI::Structures::MADTEntries::GICCPUInterface::MPDIR_AFF0_OFFSET) & 0xff) == boot_cpu_mpidr.Aff0)
                && (((mpidr >> ::ACPI::Structures::MADTEntries::GICCPUInterface::MPDIR_AFF1_OFFSET) & 0xff) == boot_cpu_mpidr.Aff1)
                && (((mpidr >> ::ACPI::Structures::MADTEntries::GICCPUInterface::MPDIR_AFF2_OFFSET) & 0xff) == boot_cpu_mpidr.Aff2)
                && (((mpidr >> ::ACPI::Structures::MADTEntries::GICCPUInterface::MPDIR_AFF3_OFFSET) & 0xff) == boot_cpu_mpidr.Aff3)) {
                gic_boot_cpu_interface_entry = *entry;
            }

            break;
        }

        case GIC_Distributor: {
            auto const* entry = reinterpret_cast<::ACPI::Structures::MADTEntries::GICDistributor const*>(entry_header);

            if (gic_distributor_entry.has_value()) {
                // https://uefi.org/specs/ACPI/6.6/05_ACPI_Software_Programming_Model.html#gic-distributor-gicd-structure
                // "One, and only one, GIC distributor structure must be present in the MADT for an ARM based system."
                dmesgln("ACPI: Multiple GIC distributor structures found in the MADT table");
                return EINVAL;
            }

            gic_distributor_entry = *entry;

            break;
        }

        case GIC_Redistributor: {
            auto const* entry = reinterpret_cast<::ACPI::Structures::MADTEntries::GICRedistributor const*>(entry_header);
            TRY(gic_redistributor_entries.try_append(*entry));
            break;
        }

        default:
            dbgln("ACPI: Unsupported AArch64 MADT table entry type: {:#x}", to_underlying(entry_header->type));
            break;
        }

        current_entry_vaddr = current_entry_vaddr.offset(entry_header->length);
        entry_array_size -= entry_header->length;
    }

    // https://uefi.org/specs/ACPI/6.6/05_ACPI_Software_Programming_Model.html#gic-cpu-interface-gicc-structure
    // "In the GIC interrupt model, logical processors are required to have a Processor Device object in the DSDT,
    //  and must convey each processor’s GIC information to the OS using the GICC structure."
    if (!gic_boot_cpu_interface_entry.has_value()) {
        dmesgln("ACPI: No GIC CPU Interface MADT entry for the boot processor");
        return EINVAL;
    }

    if (!has_flag(gic_boot_cpu_interface_entry->flags, ::ACPI::Structures::MADTEntries::GICCPUInterface::Flags::Enabled)) {
        dmesgln("ACPI: GIC CPU Interface MADT entry for the boot processor is not enabled");
        return EINVAL;
    }

    // https://uefi.org/specs/ACPI/6.6/05_ACPI_Software_Programming_Model.html#gic-distributor-gicd-structure
    // "One, and only one, GIC distributor structure must be present in the MADT for an ARM based system."
    if (!gic_distributor_entry.has_value()) {
        dmesgln("ACPI: No GIC Distributor MADT entry found");
        return EINVAL;
    }

    if (gic_distributor_entry->gic_version == 0) {
        // https://uefi.org/specs/ACPI/6.6/05_ACPI_Software_Programming_Model.html#gic-distributor-gicd-structure
        // "0x00: No GIC version is specified, fall back to hardware discovery for GIC version"
        dmesgln("ACPI: FIXME: GIC Distributor MADT entry doesn't specify the GIC version; this is currently not supported");
        return ENOTSUP;
    }

    auto distributor_paddr = PhysicalAddress { gic_distributor_entry->physical_base_address };

    if (gic_distributor_entry->gic_version == 2) {
        // https://uefi.org/specs/ACPI/6.6/05_ACPI_Software_Programming_Model.html#gic-cpu-interface-gicc-structure
        // "On GICv1/v2 systems and GICv3/4 systems in GICv2 compatibility mode, this field holds the 64-bit
        //  physical address at which the processor can access this GIC CPU Interface. If provided here, the “Local
        //  Interrupt Controller Address” field in the MADT must be ignored by the OSPM."
        auto boot_cpu_interface_paddr = PhysicalAddress { gic_boot_cpu_interface_entry->physical_base_address };
        if (boot_cpu_interface_paddr.is_null())
            boot_cpu_interface_paddr = PhysicalAddress { madt->local_interrupt_controller_address };

        auto gic = TRY(GICv2::try_to_initialize(distributor_paddr, boot_cpu_interface_paddr));
        TRY(s_interrupt_controllers->try_append(move(gic)));
    } else if (first_is_one_of(gic_distributor_entry->gic_version, 3, 4)) {
        if (gic_redistributor_entries.is_empty()) {
            if (gic_boot_cpu_interface_entry->gicr_base_address != 0) {
                // This field might be used on systems that don't put all GIC Redistributors in the always-on power domain.
                dmesgln("ACPI: FIXME: Support GIC Redistributor addresses specified in the GIC CPU Interface Structures");
                return ENOTSUP;
            }

            dmesgln("ACPI: No GIC Redistributor entries found in MADT table");
        }

        Vector<GICv3::RedistributorRegion> redistributor_regions;

        for (auto const& redistributor_entry : gic_redistributor_entries)
            TRY(redistributor_regions.try_empend(PhysicalAddress { redistributor_entry.discovery_range_base_address }, redistributor_entry.discovery_range_length));

        auto gic = TRY(GICv3::try_to_initialize(distributor_paddr, redistributor_regions, {}));
        TRY(s_interrupt_controllers->try_append(move(gic)));
    } else {
        dmesgln("ACPI: Unsupported GIC Distributor version: {}", gic_distributor_entry->gic_version);
        return ENOTSUP;
    }

    return {};
}

void InterruptManagement::initialize()
{
    VERIFY(!InterruptManagement::initialized());
    s_interrupt_management = new InterruptManagement;

    if (ACPI::is_enabled()) {
        auto madt_table_paddr = ACPI::Parser::the()->find_table("APIC"sv);
        if (madt_table_paddr.has_value())
            find_interrupt_controllers_in_acpi_madt_table(madt_table_paddr.release_value()).release_value_but_fixme_should_propagate_errors();
    }

    if (s_interrupt_controllers->is_empty())
        PANIC("InterruptManagement: No supported interrupt controller was found");
}

ErrorOr<void> InterruptManagement::register_interrupt_controller(NonnullLockRefPtr<IRQController> interrupt_controller)
{
    // This function has to be called before InterruptManagement is initialized,
    // as we do not support dynamic registration of interrupt controllers.
    VERIFY(!initialized());

    return s_interrupt_controllers->try_append(move(interrupt_controller));
}

InterruptNumber InterruptManagement::acquire_mapped_interrupt_number(InterruptNumber interrupt_number)
{
    return interrupt_number;
}

Vector<NonnullLockRefPtr<IRQController>> const& InterruptManagement::controllers()
{
    return *s_interrupt_controllers;
}

LockRefPtr<IRQController> InterruptManagement::get_responsible_irq_controller(InterruptNumber)
{
    // TODO: Support more interrupt controllers
    VERIFY(s_interrupt_controllers->size() == 1);
    return (*s_interrupt_controllers)[0];
}

void InterruptManagement::enumerate_interrupt_handlers(Function<void(GenericInterruptHandler&)> callback)
{
    for (auto& handler : m_interrupt_handlers) {
        handler.handlers.with([&callback](auto& handlers) {
            for (auto& handler : handlers.list) {
                callback(handler);
            }
        });
    }
}

void InterruptManagement::handle_interrupt()
{
    for (auto& interrupt_controller : InterruptManagement::the().controllers()) {
        // TODO: Add these interrupts as a source of entropy for randomness.
        for (;;) {
            auto maybe_irq = interrupt_controller->pending_interrupt();
            if (!maybe_irq.has_value())
                break;
            auto irq = maybe_irq.release_value();

            m_interrupt_handlers[irq.value()].handlers.with([irq](auto& handlers) {
                if (handlers.list.is_empty())
                    PANIC("Interrupts: Unhandled interrupt: {}", irq);

                for (auto& handler : handlers.list) {
                    if (handler.handle_interrupt()) {
                        handler.increment_call_count();
                    }
                }
            });

            auto interrupt_controller = InterruptManagement::the().get_responsible_irq_controller(irq);
            interrupt_controller->eoi(irq);
        }
    }
}

void InterruptManagement::set_interrupt_reserved(InterruptNumber interrupt_number, bool reserved)
{
    m_interrupt_handlers[interrupt_number.value()].reserved = reserved;
}

void InterruptManagement::register_generic_interrupt_handler(InterruptNumber interrupt_number, GenericInterruptHandler& handler)
{
    m_interrupt_handlers[interrupt_number.value()].handlers.with([&handler, this, interrupt_number](auto& handlers) {
        // Shared interrupts are always enabled (see the comment in set_interrupt_enabled),
        // so when the share count increases to two, force-enable this interrupt.
        bool converting_to_shared = handlers.share_count == 1;
        if (converting_to_shared)
            set_interrupt_enabled_impl(interrupt_number, true);

        handlers.share_count++;
        handlers.list.append(handler);
    });
}

void InterruptManagement::unregister_generic_interrupt_handler(InterruptNumber interrupt_number, GenericInterruptHandler& handler)
{
    m_interrupt_handlers[interrupt_number.value()].handlers.with([&handler](auto& handlers) {
        // When the share count decreases to one, this interrupt is no longer shared.
        // FIXME: Shared interrupts are always enabled (see the comment in set_interrupt_enabled),
        //        what should we do when an interrupt is no longer shared?
        bool converting_from_shared = handlers.share_count == 2;
        (void)converting_from_shared;

        handlers.share_count--;
        handlers.list.remove(handler);
    });
}

void InterruptManagement::set_interrupt_enabled(InterruptNumber interrupt_number, bool enabled)
{
    m_interrupt_handlers[interrupt_number.value()].handlers.with([this, enabled, interrupt_number](auto& handlers) {
        // Shared interrupts are always forced to be enabled (who should otherwise decide if it's enabled or not?).
        bool is_shared = handlers.share_count >= 2;
        if (is_shared)
            return;

        set_interrupt_enabled_impl(interrupt_number, enabled);
    });
}

void InterruptManagement::set_interrupt_enabled_impl(InterruptNumber interrupt_number, bool enabled)
{
    auto interrupt_controller = get_responsible_irq_controller(interrupt_number).release_nonnull();

    if (enabled)
        interrupt_controller->enable(interrupt_number);
    else
        interrupt_controller->disable(interrupt_number);
}

// Sets the reserved flag on `number_of_irqs` if it finds unused interrupt handler on
// a contiguous range.
// FIXME: Share the code below with Arch/x86_64/InterruptManagement.cpp.
ErrorOr<InterruptNumber> InterruptManagement::reserve_interrupt_handlers(size_t number_of_irqs)
{
    if (number_of_irqs == 0 || number_of_irqs > m_interrupt_handlers.size())
        return Error::from_errno(EINVAL);

    auto is_slot_available = [this](size_t index) {
        return m_interrupt_handlers[index].handlers.with([](auto& handlers) { return handlers.list.is_empty(); }) && !m_interrupt_handlers[index].reserved;
    };

    bool found_range = false;
    InterruptNumber first_irq = 0;
    SpinlockLocker locker(m_interrupt_handler_lock);
    for (size_t start_irq = 0; start_irq + number_of_irqs <= m_interrupt_handlers.size(); start_irq++) {
        if (!is_slot_available(start_irq))
            continue;

        found_range = true;
        for (size_t off = 1; off < number_of_irqs; off++) {
            if (!is_slot_available(start_irq + off)) {
                found_range = false;
                break;
            }
        }

        if (found_range) {
            first_irq = start_irq;
            break;
        }
    }

    if (!found_range)
        return Error::from_errno(EAGAIN);

    for (size_t off = 0; off < number_of_irqs; off++)
        set_interrupt_reserved(first_irq + off, true);

    return first_irq;
}

}
