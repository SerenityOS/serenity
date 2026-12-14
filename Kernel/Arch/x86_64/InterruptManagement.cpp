/*
 * Copyright (c) 2020, Liav A. <liavalb@hotmail.co.il>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/ByteReader.h>
#include <AK/GenericShorthands.h>
#include <Kernel/API/Syscall.h>
#include <Kernel/Arch/Interrupts.h>
#include <Kernel/Arch/x86_64/InterruptManagement.h>
#include <Kernel/Arch/x86_64/Interrupts/APIC.h>
#include <Kernel/Arch/x86_64/Interrupts/IOAPIC.h>
#include <Kernel/Arch/x86_64/Interrupts/PIC.h>
#include <Kernel/Boot/CommandLine.h>
#include <Kernel/Firmware/ACPI/Parser.h>
#include <Kernel/Interrupts/InterruptDisabler.h>
#include <Kernel/Interrupts/SharedIRQHandler.h>
#include <Kernel/Library/Panic.h>
#include <Kernel/Memory/TypedMapping.h>
#include <Kernel/Sections.h>
#include <LibACPI/Definitions.h>

#define PCAT_COMPAT_FLAG 0x1

namespace Kernel {

static InterruptManagement* s_interrupt_management;

// This spinlock is used to reserve IRQs that can be later used by interrupt mechanism such as MSIx
static Spinlock<LockRank::None> s_interrupt_handler_lock {};

// FIXME: There is a possible race here on SMP systems. When we modify/set the interrupt handler for a specific interrupt,
//        that change isn't immediately visible for other cores, so if that interrupt happens on another core before this
//        change is visible, it will call the incorrect handler. Maybe some lock for each handler would be enough.
//        But we shouldn't use a lock for CPU-local interrupts. Otherwise, that CPU-local interrupt can only happen on one
//        core at a time. So we might need a different solution for those or possibly altogether.
static GenericInterruptHandler* s_interrupt_handler[GENERIC_INTERRUPT_HANDLERS_COUNT];
static Array<bool, GENERIC_INTERRUPT_HANDLERS_COUNT> s_interrupt_handler_reserved;

static EntropySource s_entropy_source_interrupts { EntropySource::Static::Interrupts };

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
    for (size_t i = 0; i < GENERIC_INTERRUPT_HANDLERS_COUNT; i++) {
        auto* handler = get_interrupt_handler(i);
        if (!handler)
            continue;

        if (handler->type() == HandlerType::SharedIRQHandler)
            static_cast<SharedIRQHandler*>(handler)->enumerate_handlers(callback);
        else
            callback(*handler);
    }
}

void InterruptManagement::handle_interrupt(u16 interrupt_vector)
{
    GenericInterruptHandler* handler = nullptr;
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
    s_entropy_source_interrupts.add_random_event(irq);

    if (InterruptManagement::the().is_using_pic_mode() && first_is_one_of(irq, 7, 15)) {
        if ((PIC::get_isr() & (1u << irq.value())) == 0) {
            dbgln("PIc: Spurious interrupt! (IRQ {})", irq.value());
            PIC::spurious_eoi(irq);
            return;
        }
    }

    handler = s_interrupt_handler[irq.value()];

    if (!handler)
        PANIC("Interrupts: Unhandled interrupt vector: {}", interrupt_vector);

    handler->increment_call_count();
    handler->handle_interrupt();
    handler->eoi();
}

InterruptNumber InterruptManagement::acquire_mapped_interrupt_number(InterruptNumber original_irq)
{
    if (!InterruptManagement::initialized()) {
        // This is necessary, because we install UnhandledInterruptHandlers before we actually initialize the Interrupt Management object...
        return original_irq;
    }
    return InterruptManagement::the().get_mapped_interrupt_vector(original_irq);
}

InterruptNumber InterruptManagement::get_mapped_interrupt_vector(InterruptNumber original_irq)
{
    // FIXME: For SMP configuration (with IOAPICs) use a better routing scheme to make redirections more efficient.
    return original_irq;
}

NonnullLockRefPtr<IRQController> InterruptManagement::get_responsible_irq_controller(InterruptNumber interrupt_vector)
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

    VERIFY_NOT_REACHED();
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

void set_interrupt_reserved(InterruptNumber interrupt_number, bool reserved)
{
    s_interrupt_handler_reserved[interrupt_number.value()] = reserved;
}

GenericInterruptHandler* get_interrupt_handler(InterruptNumber interrupt_number)
{
    return s_interrupt_handler[interrupt_number.value()];
}

// Sets the reserved flag on `number_of_irqs` if it finds unused interrupt handler on
// a contiguous range.
ErrorOr<InterruptNumber> reserve_interrupt_handlers(size_t number_of_irqs)
{
    auto is_slot_available = [](size_t index) {
        return !s_interrupt_handler[index] && !s_interrupt_handler_reserved[index];
    };

    bool found_range = false;
    InterruptNumber first_irq = 0;
    SpinlockLocker locker(s_interrupt_handler_lock);
    for (int start_irq = 0; start_irq < GENERIC_INTERRUPT_HANDLERS_COUNT; start_irq++) {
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

    for (auto irq = first_irq; irq < number_of_irqs; irq++)
        set_interrupt_reserved(irq, true);

    return first_irq;
}

void register_generic_interrupt_handler(InterruptNumber interrupt_number, GenericInterruptHandler& handler)
{
    VERIFY(interrupt_number < GENERIC_INTERRUPT_HANDLERS_COUNT);
    auto*& handler_slot = s_interrupt_handler[interrupt_number.value()];
    if (handler_slot == nullptr) {
        handler_slot = &handler;
        return;
    }
    if (handler_slot->is_shared_handler()) {
        VERIFY(handler_slot->type() == HandlerType::SharedIRQHandler);
        static_cast<SharedIRQHandler*>(handler_slot)->register_handler(handler);
        return;
    }
    if (!handler_slot->is_shared_handler()) {
        VERIFY(handler_slot->type() == HandlerType::IRQHandler);
        auto& previous_handler = *handler_slot;

        auto* shared_handler = SharedIRQHandler::initialize(interrupt_number, previous_handler, handler);
        handler_slot = shared_handler;
        VERIFY(handler_slot->type() == HandlerType::SharedIRQHandler);

        return;
    }
    VERIFY_NOT_REACHED();
}

void unregister_generic_interrupt_handler(InterruptNumber interrupt_number, GenericInterruptHandler& handler)
{
    auto*& handler_slot = s_interrupt_handler[interrupt_number.value()];
    VERIFY(handler_slot != nullptr);
    if (handler_slot->is_shared_handler()) {
        VERIFY(handler_slot->type() == HandlerType::SharedIRQHandler);
        auto* shared_handler = static_cast<SharedIRQHandler*>(handler_slot);
        shared_handler->unregister_handler(handler);
        if (!shared_handler->sharing_devices_count()) {
            handler_slot = nullptr;
        }
        return;
    }
    if (!handler_slot->is_shared_handler()) {
        VERIFY(handler_slot->type() == HandlerType::IRQHandler);
        static_cast<IRQHandler*>(handler_slot)->set_shared_with_others(false);
        handler_slot = nullptr;
        return;
    }
    VERIFY_NOT_REACHED();
}

}
