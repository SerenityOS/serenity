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
    NonnullLockRefPtr<IRQController> get_responsible_irq_controller(InterruptNumber irq_number);

    void enumerate_interrupt_handlers(Function<void(GenericInterruptHandler&)>);

    ErrorOr<InterruptNumber> reserve_interrupt_handlers(size_t number_of_irqs);
    void register_generic_interrupt_handler(InterruptNumber, GenericInterruptHandler&);
    void unregister_generic_interrupt_handler(InterruptNumber, GenericInterruptHandler&);

    void set_interrupt_enabled(InterruptNumber, bool);

    void handle_interrupt();

private:
    InterruptManagement() = default;

    struct InterruptHandler {
        // FIXME: Consider if this really needs to use raw pointers and not OwnPtrs
        GenericInterruptHandler* handler { nullptr };
    };

    // FIXME: There is a possible race here on SMP systems. When we modify/set the interrupt handler for a specific interrupt,
    //        that change isn't immediately visible for other cores, so if that interrupt happens on another core before this
    //        change is visible, it will call the incorrect handler. Maybe some lock for each handler would be enough.
    //        But we shouldn't use a lock for CPU-local interrupts. Otherwise, that CPU-local interrupt can only happen on one
    //        core at a time. So we might need a different solution for those or possibly altogether.
    // FIXME: Share this array with x86_64/aarch64 somehow.
    Array<InterruptHandler, GENERIC_INTERRUPT_HANDLERS_COUNT> m_interrupt_handlers {};
};

}
