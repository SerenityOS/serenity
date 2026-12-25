/*
 * Copyright (c) 2023, Pankaj R <dev@pankajraghav.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <Kernel/Arch/InterruptManagement.h>
#include <Kernel/Arch/PCIMSI.h>
#include <Kernel/Debug.h>
#include <Kernel/Interrupts/PCIIRQHandler.h>

namespace Kernel::PCI {

IRQHandler::IRQHandler(PCI::Device& device, InterruptNumber irq)
    : GenericInterruptHandler(irq)
    , device(device)
{
    auto type = device.get_interrupt_type();

    if (type == PCI::InterruptType::PIN)
        m_responsible_irq_controller = InterruptManagement::the().get_responsible_irq_controller(irq).release_nonnull();

    if (is_registered())
        disable_irq();
}

bool IRQHandler::eoi()
{
    dbgln_if(IRQ_DEBUG, "EOI IRQ {}", interrupt_number());
    if (m_shared_with_others)
        return false;
    if (!m_responsible_irq_controller.is_null())
        m_responsible_irq_controller->eoi(interrupt_number());
    else
        msi_signal_eoi();
    return true;
}

void IRQHandler::enable_irq()
{
    dbgln_if(IRQ_DEBUG, "Enable IRQ {}", interrupt_number());
    if (!is_registered())
        register_interrupt_handler();
    m_enabled = true;
    if (m_shared_with_others)
        return;
    if (device.get_interrupt_type() == PCI::InterruptType::PIN)
        InterruptManagement::the().set_interrupt_enabled(interrupt_number(), true);
    else
        device.enable_interrupt(interrupt_number());
}

void IRQHandler::disable_irq()
{
    dbgln_if(IRQ_DEBUG, "Disable IRQ {}", interrupt_number());
    m_enabled = false;

    if (m_shared_with_others)
        return;
    if (device.get_interrupt_type() == PCI::InterruptType::PIN)
        InterruptManagement::the().set_interrupt_enabled(interrupt_number(), false);
    else
        device.disable_interrupt(interrupt_number());
}

bool IRQHandler::handle_interrupt()
{
    return handle_irq();
}

}
