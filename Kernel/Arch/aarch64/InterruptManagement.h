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
#include <Kernel/Locking/SpinlockProtected.h>

namespace Kernel {

class InterruptManagement {
public:
    static InterruptManagement& the();
    static void initialize();
    static bool initialized();

    static ErrorOr<void> register_interrupt_controller(NonnullLockRefPtr<IRQController>);

    static InterruptNumber acquire_mapped_interrupt_number(InterruptNumber original_irq);

    Vector<NonnullLockRefPtr<IRQController>> const& controllers();
    LockRefPtr<IRQController> get_responsible_irq_controller(InterruptNumber interrupt_vector);

    void enumerate_interrupt_handlers(Function<void(GenericInterruptHandler&)>);

    void set_interrupt_reserved(InterruptNumber, bool);
    ErrorOr<InterruptNumber> reserve_interrupt_handlers(size_t number_of_irqs);
    void register_generic_interrupt_handler(InterruptNumber, GenericInterruptHandler&);
    void unregister_generic_interrupt_handler(InterruptNumber, GenericInterruptHandler&);

    void set_interrupt_enabled(InterruptNumber, bool);

    void handle_interrupt();

private:
    InterruptManagement() = default;
    void set_interrupt_enabled_impl(InterruptNumber, bool);

    // This spinlock is used to reserve IRQs that can be later used by interrupt mechanism such as MSIx
    Spinlock<LockRank::None> m_interrupt_handler_lock;

    struct InterruptHandler {
        struct SharedHandlerList {
            GenericInterruptHandler::List list;
            u32 share_count { 0 }; // Number of handlers that share this interrupt
        };

        // FIXME: Using a spinlock here prevents core-local interrupt handlers to run on multiple cores at once.
        SpinlockProtected<SharedHandlerList, LockRank::None> handlers;
        bool reserved { false };
    };

    // A GICv2 supports a maximum of 1020 interrupts.
    Array<InterruptHandler, 1020> m_interrupt_handlers {};
};

}
