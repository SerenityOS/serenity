/*
 * Copyright (c) 2023, Sönke Holz <soenke.holz@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/NeverDestroyed.h>
#include <Kernel/Arch/riscv64/InterruptManagement.h>
#include <Kernel/Arch/riscv64/Interrupts/PLIC.h>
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

    Optional<::ACPI::Structures::MADTEntries::RISCVInterruptController> boot_hart_interrupt_controller_entry;
    Optional<::ACPI::Structures::MADTEntries::RISCVPlatformLevelInterruptController> plic_entry;
    bool have_aplic_entry = false; // FIXME: Support APLICs.

    auto current_entry_vaddr = VirtualAddress { madt->entries };
    while (entry_array_size > 0) {
        auto const* entry_header = reinterpret_cast<::ACPI::Structures::MADTEntryHeader const*>(current_entry_vaddr.as_ptr());

        switch (entry_header->type) {
            using enum ::ACPI::Structures::MADTEntryType;

        case RISCV_Hart_Local_Interrupt_Controller: {
            auto const* entry = reinterpret_cast<::ACPI::Structures::MADTEntries::RISCVInterruptController const*>(entry_header);

            if (entry->hart_id == g_boot_info.arch_specific.boot_hart_id)
                boot_hart_interrupt_controller_entry = *entry;

            break;
        }

        case RISCV_Platform_Level_Interrupt_Controller: {
            auto const* entry = reinterpret_cast<::ACPI::Structures::MADTEntries::RISCVPlatformLevelInterruptController const*>(entry_header);

            if (plic_entry.has_value()) {
                dbgln("ACPI: FIXME: MADT table has multiple PLICs; this is currently not supported");
            } else {
                plic_entry = *entry;
            }

            break;
        }

        default:
            dbgln("ACPI: Unsupported RISC-V MADT table entry type: {:#x}", to_underlying(entry_header->type));

            if (entry_header->type == RISCV_Advanced_Platform_Level_Interrupt_Controller)
                have_aplic_entry = true;

            break;
        }

        current_entry_vaddr = current_entry_vaddr.offset(entry_header->length);
        entry_array_size -= entry_header->length;
    }

    // https://uefi.org/specs/ACPI/6.6/05_ACPI_Software_Programming_Model.html#risc-v-interrupt-controller-rintc-structure
    // "Each hart in the system is required to have a RINTC record in the MADT, and a processor
    //  device object in the DSDT."
    if (!boot_hart_interrupt_controller_entry.has_value()) {
        dmesgln("ACPI: No RISC-V Hart Local Interrupt Controller MADT entry for the boot hart");
        return EINVAL;
    }

    if (!has_flag(boot_hart_interrupt_controller_entry->flags, ::ACPI::Structures::MADTEntries::RISCVInterruptController::Flags::Enabled)) {
        dmesgln("ACPI: RISC-V Hart Local Interrupt Controller MADT entry for the boot hart is not enabled");
        return EINVAL;
    }

    if (plic_entry.has_value() && have_aplic_entry) {
        dmesgln("ACPI: MADT table has both an APLIC and a PLIC entry; this is not supported");
        return EINVAL;
    }

    if (plic_entry.has_value()) {
        // FIXME: Properly support GSIs on RISC-V.
        VERIFY(plic_entry->global_system_interrupt_base == 0);

        auto boot_hart_supervisor_mode_context_id = boot_hart_interrupt_controller_entry->external_interrupt_controller_id.plic.s_mode_context_id;

        auto plic_registers_paddr = PhysicalAddress { plic_entry->plic_address };
        auto plic_interrupt_count = plic_entry->total_external_interrupt_sources_supported;

        auto registers_mapping = TRY(Memory::map_typed_writable<PLIC::RegisterMap volatile>(plic_registers_paddr));
        auto plic = TRY(adopt_nonnull_lock_ref_or_enomem(new (nothrow) PLIC(move(registers_mapping), plic_interrupt_count, boot_hart_supervisor_mode_context_id)));
        TRY(s_interrupt_controllers->try_append(move(plic)));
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

InterruptNumber InterruptManagement::acquire_mapped_interrupt_number(InterruptNumber original_irq)
{
    return original_irq;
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
    for (size_t i = 0; i < GENERIC_INTERRUPT_HANDLERS_COUNT; i++) {
        auto& handler = m_interrupt_handlers[i];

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
        for (;;) {
            auto maybe_interrupt_number = interrupt_controller->pending_interrupt();
            if (!maybe_interrupt_number.has_value())
                break;
            auto interrupt_number = maybe_interrupt_number.release_value();

            m_interrupt_handlers[interrupt_number.value()].handlers.with([interrupt_number](auto& handlers) {
                if (handlers.list.is_empty())
                    PANIC("Interrupts: Unhandled interrupt: {}", interrupt_number);

                for (auto& handler : handlers.list) {
                    if (handler.handle_interrupt()) {
                        handler.increment_call_count();
                    }
                }
            });

            auto interrupt_controller = InterruptManagement::the().get_responsible_irq_controller(interrupt_number);
            interrupt_controller->eoi(interrupt_number);
        }
    }
}

// Sets the reserved flag on `number_of_irqs` if it finds unused interrupt handler on
// a contiguous range.
ErrorOr<InterruptNumber> InterruptManagement::reserve_interrupt_handlers(size_t)
{
    TODO_RISCV64();
}

// FIXME: Share the code below with Arch/{x86_64,aarch64}/InterruptManagement.cpp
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

// FIXME: Share the code below with Arch/{x86_64,aarch64}/InterruptManagement.cpp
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
