/*
 * Copyright (c) 2020, Liav A. <liavalb@hotmail.co.il>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Vector.h>
#include <Kernel/Arch/aarch64/IRQController.h>
#include <Kernel/Interrupts/GenericInterruptHandler.h>
#include <Kernel/Library/LockRefPtr.h>
#include <Kernel/Locking/Spinlock.h>

namespace Kernel {

class InterruptManagement {
public:
    static InterruptManagement& the();
    static void initialize();
    static bool initialized();

    static ErrorOr<void> register_interrupt_controller(NonnullLockRefPtr<IRQController>);

    static InterruptNumber acquire_mapped_interrupt_number(InterruptNumber original_irq);

    Vector<NonnullLockRefPtr<IRQController>> const& controllers();
    NonnullLockRefPtr<IRQController> get_responsible_irq_controller(InterruptNumber interrupt_vector);

    void enumerate_interrupt_handlers(Function<void(GenericInterruptHandler&)>);

    void set_interrupt_reserved(InterruptNumber, bool);
    ErrorOr<InterruptNumber> reserve_interrupt_handlers(size_t number_of_irqs);
    void register_generic_interrupt_handler(InterruptNumber, GenericInterruptHandler&);
    void unregister_generic_interrupt_handler(InterruptNumber, GenericInterruptHandler&);

    void set_interrupt_enabled(InterruptNumber, bool);

    void handle_interrupt();

private:
    InterruptManagement() = default;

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
    // A GICv2 supports a maximum of 1020 interrupts.
    Array<InterruptHandler, 1020> m_interrupt_handlers {};
};

}
