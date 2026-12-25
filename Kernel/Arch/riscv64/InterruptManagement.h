/*
 * Copyright (c) 2023, Sönke Holz <soenke.holz@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Vector.h>
#include <Kernel/Arch/riscv64/IRQController.h>
#include <Kernel/Interrupts/GenericInterruptHandler.h>
#include <Kernel/Library/LockRefPtr.h>
#include <Kernel/Locking/SpinlockProtected.h>

#include <AK/Platform.h>
VALIDATE_IS_RISCV64()

namespace Kernel {

static constexpr size_t GENERIC_INTERRUPT_HANDLERS_COUNT = 256;

class InterruptManagement {
public:
    static InterruptManagement& the();
    static void initialize();
    static bool initialized();

    static ErrorOr<void> register_interrupt_controller(NonnullLockRefPtr<IRQController>);

    static InterruptNumber acquire_mapped_interrupt_number(InterruptNumber original_irq);

    Vector<NonnullLockRefPtr<IRQController>> const& controllers();
    LockRefPtr<IRQController> get_responsible_irq_controller(InterruptNumber irq_number);

    void enumerate_interrupt_handlers(Function<void(GenericInterruptHandler&)>);

    ErrorOr<InterruptNumber> reserve_interrupt_handlers(size_t number_of_irqs);
    void register_generic_interrupt_handler(InterruptNumber, GenericInterruptHandler&);
    void unregister_generic_interrupt_handler(InterruptNumber, GenericInterruptHandler&);

    void set_interrupt_enabled(InterruptNumber, bool);

    void handle_interrupt();

private:
    InterruptManagement() = default;
    void set_interrupt_enabled_impl(InterruptNumber, bool);

    struct InterruptHandler {
        struct SharedHandlerList {
            GenericInterruptHandler::List list;
            u32 share_count { 0 }; // Number of handlers that share this interrupt
        };

        // FIXME: Using a spinlock here prevents core-local interrupt handlers to run on multiple cores at once.
        SpinlockProtected<SharedHandlerList, LockRank::None> handlers;
    };

    // FIXME: Share this array with x86_64/aarch64 somehow.
    Array<InterruptHandler, GENERIC_INTERRUPT_HANDLERS_COUNT> m_interrupt_handlers {};
};

}
