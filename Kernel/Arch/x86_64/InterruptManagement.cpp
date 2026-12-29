/*
 * Copyright (c) 2020, Liav A. <liavalb@hotmail.co.il>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/ByteReader.h>
#include <AK/GenericShorthands.h>
#include <Kernel/API/Syscall.h>
#include <Kernel/Arch/x86_64/InterruptManagement.h>
#include <Kernel/Arch/x86_64/Interrupts/APIC.h>
#include <Kernel/Arch/x86_64/Interrupts/IOAPIC.h>
#include <Kernel/Arch/x86_64/Interrupts/PIC.h>
#include <Kernel/Boot/CommandLine.h>
#include <Kernel/Firmware/ACPI/Parser.h>
#include <Kernel/Interrupts/InterruptDisabler.h>
#include <Kernel/Library/Panic.h>
#include <Kernel/Memory/TypedMapping.h>
#include <Kernel/Sections.h>
#include <LibACPI/Definitions.h>

#define PCAT_COMPAT_FLAG 0x1

namespace Kernel {

static InterruptManagement* s_interrupt_management;

bool InterruptManagement::initialized()
{
    return (s_interrupt_management != nullptr);
}

InterruptManagement& InterruptManagement::the()
{
    VERIFY(InterruptManagement::initialized());
    return *s_interrupt_management;
}

UNMAP_AFTER_INIT void InterruptManagement::initialize()
{
    VERIFY(!InterruptManagement::initialized());
    s_interrupt_management = new InterruptManagement();
    if (kernel_command_line().is_smp_enabled_without_ioapic_enabled()) {
        dbgln("Can't enable SMP mode without IOAPIC mode being enabled");
    }
    if (!kernel_command_line().is_ioapic_enabled() && !kernel_command_line().is_smp_enabled())
        InterruptManagement::the().switch_to_pic_mode();
    else
        InterruptManagement::the().switch_to_ioapic_mode();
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

void InterruptManagement::handle_interrupt(u16 interrupt_vector)
{
    // Note: we declare interrupt service routine offset 0x20 to 0x2f as
    // reserved for when the PIC is disabled, so we can still route spurious
    // IRQs to a different interrupt handlers at different location.
    if (interrupt_vector >= pic_disabled_vector_base && interrupt_vector <= pic_disabled_vector_end) {
        InterruptNumber irq = static_cast<InterruptNumber>(interrupt_vector - pic_disabled_vector_base);

        VERIFY(first_is_one_of(irq, 7, 15));

        dbgln("PIC: Spurious interrupt! (IRQ {})", irq.value());
        PIC::spurious_eoi(irq);
        return;
    }

    VERIFY(interrupt_vector >= IRQ_VECTOR_BASE && interrupt_vector <= (IRQ_VECTOR_BASE + GENERIC_INTERRUPT_HANDLERS_COUNT));
    InterruptNumber irq = static_cast<InterruptNumber>(interrupt_vector - IRQ_VECTOR_BASE);
    m_entropy_source.add_random_event(irq);

    if (m_using_pic_mode && first_is_one_of(irq, 7, 15)) {
        if ((PIC::get_isr() & (1u << irq.value())) == 0) {
            dbgln("PIc: Spurious interrupt! (IRQ {})", irq.value());
            PIC::spurious_eoi(irq);
            return;
        }
    }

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

    if (interrupt_controller) {
        interrupt_controller->eoi(irq);
    } else {
        // APIC isn't an IRQController, so InterruptManagement doesn't have a responsible controller for APIC-local interrupts.
        // FIXME: There is probably a better way to handle this. For now, just assume all interrupts that don't have a responsible
        //        interrupt controller are local APIC interrupts (timer, IPI, MSIs, ...).
        VERIFY(!m_using_pic_mode);
        APIC::the().eoi();
    }
}

InterruptNumber InterruptManagement::acquire_mapped_interrupt_number(InterruptNumber original_irq)
{
    return InterruptManagement::the().get_mapped_interrupt_vector(original_irq);
}

InterruptNumber InterruptManagement::get_mapped_interrupt_vector(InterruptNumber original_irq)
{
    // FIXME: For SMP configuration (with IOAPICs) use a better routing scheme to make redirections more efficient.
    return original_irq;
}

LockRefPtr<IRQController> InterruptManagement::get_responsible_irq_controller(InterruptNumber interrupt_vector)
{
    if (m_interrupt_controllers.size() == 1 && m_interrupt_controllers[0]->type() == IRQControllerType::i8259) {
        return m_interrupt_controllers[0];
    }

    for (auto& irq_controller : m_interrupt_controllers) {
        if (irq_controller->is_hard_disabled())
            continue;

        auto gsi_base = irq_controller->gsi_base();
        auto gsi_end = gsi_base + irq_controller->interrupt_vectors_count();

        if (interrupt_vector >= gsi_base && interrupt_vector < gsi_end)
            return irq_controller;
    }

    return nullptr;
}

UNMAP_AFTER_INIT InterruptManagement::InterruptManagement()
{
}

UNMAP_AFTER_INIT void InterruptManagement::switch_to_pic_mode()
{
    VERIFY(m_interrupt_controllers.is_empty());
    dmesgln("Interrupts: Switch to Legacy PIC mode");
    InterruptDisabler disabler;

    m_interrupt_controllers.try_append(adopt_lock_ref(*new PIC())).release_value_but_fixme_should_propagate_errors();
    auto pic = static_ptr_cast<PIC>(m_interrupt_controllers[0]);

    dbgln("Interrupts: Detected {}", pic->model());

    m_using_pic_mode = true;
}

UNMAP_AFTER_INIT void InterruptManagement::switch_to_ioapic_mode()
{
    dmesgln("Interrupts: Switch to IOAPIC mode");
    InterruptDisabler disabler;

    auto madt_physical_address = ACPI::Parser::the()->find_table("APIC"sv);
    if (!madt_physical_address.has_value()) {
        dbgln("Interrupts: ACPI MADT is not available, reverting to PIC mode");
        switch_to_pic_mode();
        return;
    }

    dbgln("Interrupts: MADT @ {}", madt_physical_address.value());
    locate_apic_data(*madt_physical_address);
    if (m_interrupt_controllers.size() == 1) {
        if (m_interrupt_controllers[0]->type() == IRQControllerType::i8259) {
            dmesgln("Interrupts: NO IOAPIC detected, Reverting to PIC mode.");
            return;
        }
    }
    for (auto& irq_controller : m_interrupt_controllers) {
        VERIFY(irq_controller);
        if (irq_controller->type() == IRQControllerType::i8259) {
            auto pic = static_ptr_cast<PIC>(irq_controller);

            pic->hard_disable();
            dbgln("Interrupts: Detected {} - Disabled", pic->model());
        } else {
            dbgln("Interrupts: Detected {}", irq_controller->model());
        }
    }

    APIC::initialize();
    APIC::the().init_bsp();
}

UNMAP_AFTER_INIT void InterruptManagement::locate_apic_data(PhysicalAddress madt_physical_address)
{
    auto madt = Memory::map_typed<::ACPI::Structures::MADT>(madt_physical_address).release_value_but_fixme_should_propagate_errors();

    if (madt->flags & PCAT_COMPAT_FLAG)
        m_interrupt_controllers.try_append(adopt_lock_ref(*new PIC())).release_value_but_fixme_should_propagate_errors();
    size_t entry_index = 0;
    size_t entries_length = madt->h.length - sizeof(::ACPI::Structures::MADT);
    auto* madt_entry = madt->entries;
    while (entries_length > 0) {
        size_t entry_length = madt_entry->length;
        if (madt_entry->type == ::ACPI::Structures::MADTEntryType::IOAPIC) {
            auto* ioapic_entry = (::ACPI::Structures::MADTEntries::IOAPIC const*)madt_entry;
            dbgln("IOAPIC found @ MADT entry {}, MMIO Registers @ {}", entry_index, PhysicalAddress(ioapic_entry->ioapic_address));
            m_interrupt_controllers.try_append(adopt_lock_ref(*new IOAPIC(PhysicalAddress(ioapic_entry->ioapic_address), ioapic_entry->gsi_base))).release_value_but_fixme_should_propagate_errors();
        }
        if (madt_entry->type == ::ACPI::Structures::MADTEntryType::InterruptSourceOverride) {
            auto* interrupt_override_entry = (::ACPI::Structures::MADTEntries::InterruptSourceOverride const*)madt_entry;
            u32 global_system_interrupt = interrupt_override_entry->global_system_interrupt;
            u16 flags = interrupt_override_entry->flags;
            MUST(m_isa_interrupt_overrides.try_empend(
                interrupt_override_entry->bus,
                interrupt_override_entry->source,
                global_system_interrupt,
                flags));

            dbgln("Interrupts: Overriding INT {:#x} with GSI {}, for bus {:#x}",
                interrupt_override_entry->source,
                global_system_interrupt,
                interrupt_override_entry->bus);
        }
        madt_entry = (::ACPI::Structures::MADTEntryHeader*)(VirtualAddress(madt_entry).offset(entry_length).get());
        entries_length -= entry_length;
        entry_index++;
    }
}

void InterruptManagement::set_interrupt_reserved(InterruptNumber interrupt_number, bool reserved)
{
    m_interrupt_handlers[interrupt_number.value()].reserved = reserved;
}

// Sets the reserved flag on `number_of_irqs` if it finds unused interrupt handler on
// a contiguous range.
ErrorOr<InterruptNumber> InterruptManagement::reserve_interrupt_handlers(size_t number_of_irqs)
{
    if (number_of_irqs == 0 || number_of_irqs > GENERIC_INTERRUPT_HANDLERS_COUNT)
        return Error::from_errno(EINVAL);

    auto is_slot_available = [this](size_t index) {
        return m_interrupt_handlers[index].handlers.with([](auto& handlers) { return handlers.list.is_empty(); }) && !m_interrupt_handlers[index].reserved;
    };

    // Start above the 16 legacy ISA IRQs (0..15) so dynamically reserved
    // MSI/MSI-X vectors never collide with ISA devices that initialize later.
    static constexpr size_t first_dynamic_irq = 16;

    bool found_range = false;
    InterruptNumber first_irq = 0;
    SpinlockLocker locker(m_interrupt_handler_lock);
    for (size_t start_irq = first_dynamic_irq; start_irq + number_of_irqs <= GENERIC_INTERRUPT_HANDLERS_COUNT; start_irq++) {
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

void InterruptManagement::register_generic_interrupt_handler(InterruptNumber interrupt_number, GenericInterruptHandler& handler)
{
    VERIFY(interrupt_number < GENERIC_INTERRUPT_HANDLERS_COUNT);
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

}
