/*
 * Copyright (c) 2020, Liav A. <liavalb@hotmail.co.il>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Function.h>
#include <AK/NonnullOwnPtr.h>
#include <AK/OwnPtr.h>
#include <AK/Types.h>
#include <Kernel/Arch/x86_64/IRQController.h>
#include <Kernel/Arch/x86_64/Interrupts/IOAPIC.h>
#include <Kernel/Interrupts/GenericInterruptHandler.h>
#include <Kernel/Library/LockRefPtr.h>

namespace Kernel {

class ISAInterruptOverrideMetadata {
public:
    ISAInterruptOverrideMetadata(u8 bus, u8 source, u32 global_system_interrupt, u16 flags)
        : m_bus(bus)
        , m_source(source)
        , m_global_system_interrupt(global_system_interrupt)
        , m_flags(flags)
    {
    }

    u8 bus() const { return m_bus; }
    u8 source() const { return m_source; }
    u32 gsi() const { return m_global_system_interrupt; }
    u16 flags() const { return m_flags; }

private:
    u8 const m_bus;
    u8 const m_source;
    u32 const m_global_system_interrupt;
    u16 const m_flags;
};

class InterruptManagement {
public:
    static InterruptManagement& the();
    static void initialize();
    static bool initialized();
    static InterruptNumber acquire_mapped_interrupt_number(InterruptNumber original_irq);

    void switch_to_pic_mode();
    void switch_to_ioapic_mode();

    NonnullLockRefPtr<IRQController> get_responsible_irq_controller(InterruptNumber interrupt_vector);

    Vector<ISAInterruptOverrideMetadata> const& isa_overrides() const { return m_isa_interrupt_overrides; }

    InterruptNumber get_mapped_interrupt_vector(InterruptNumber original_irq);
    InterruptNumber get_irq_vector(InterruptNumber mapped_interrupt_vector);

    void enumerate_interrupt_handlers(Function<void(GenericInterruptHandler&)>);

    void set_interrupt_reserved(InterruptNumber, bool);
    ErrorOr<InterruptNumber> reserve_interrupt_handlers(size_t number_of_irqs);
    void register_generic_interrupt_handler(InterruptNumber, GenericInterruptHandler&);
    void unregister_generic_interrupt_handler(InterruptNumber, GenericInterruptHandler&);

    void set_interrupt_enabled(InterruptNumber, bool);

    void handle_interrupt(u16 interrupt_vector);

private:
    InterruptManagement();
    void locate_apic_data(PhysicalAddress madt_physical_address);
    Vector<NonnullLockRefPtr<IRQController>> m_interrupt_controllers;
    Vector<ISAInterruptOverrideMetadata> m_isa_interrupt_overrides;

    bool m_using_pic_mode { false };

    // This spinlock is used to reserve IRQs that can be later used by interrupt mechanism such as MSIx
    Spinlock<LockRank::None> m_interrupt_handler_lock;

    struct InterruptHandler {
        GenericInterruptHandler* handler { nullptr };
        bool reserved { false };
    };

    // FIXME: There is a possible race here on SMP systems. When we modify/set the interrupt handler for a specific interrupt,
    //        that change isn't immediately visible for other cores, so if that interrupt happens on another core before this
    //        change is visible, it will call the incorrect handler. Maybe some lock for each handler would be enough.
    //        But we shouldn't use a lock for CPU-local interrupts. Otherwise, that CPU-local interrupt can only happen on one
    //        core at a time. So we might need a different solution for those or possibly altogether.
    Array<InterruptHandler, GENERIC_INTERRUPT_HANDLERS_COUNT> m_interrupt_handlers {};

    EntropySource m_entropy_source { EntropySource::Static::Interrupts };
};

}
