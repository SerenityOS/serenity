/*
 * Copyright (c) 2026, Lucas Chollet <lucas.chollet@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "TSC.h"
#include <AK/Singleton.h>
#include <Kernel/Arch/Processor.h>
#include <Kernel/Arch/x86_64/CPUID.h>
#include <Kernel/Library/LockRefPtr.h>

namespace Kernel {

ErrorOr<NonnullLockRefPtr<TSC>> TSC::create(TimeSource& calibration_reference)
{
    if (auto frequency = query_frequency_from_cpuid(); frequency.has_value())
        return adopt_nonnull_lock_ref_or_enomem(new (nothrow) TSC(frequency.value()));
    return adopt_nonnull_lock_ref_or_enomem(new (nothrow) TSC(calibration_reference));
}

ErrorOr<NonnullLockRefPtr<TSC>> TSC::create_from_cpuid()
{
    auto frequency = query_frequency_from_cpuid();
    if (!frequency.has_value())
        return Error::from_errno(ENOTSUP);
    return adopt_nonnull_lock_ref_or_enomem(new (nothrow) TSC(frequency.value()));
}

Optional<u64> TSC::query_frequency_from_cpuid()
{
    // Check the standard hypervisor timing leaf (0x40000010) first.
    // KVM, AWS Nitro, Cloud Hypervisor, QEMU, and VMware report TSC kHz in EAX.
    if (Processor::current().has_feature(CPUFeature::HYPERVISOR)) {
        u32 max_hypervisor_leaf = CPUID(0x40000000).eax();
        if (max_hypervisor_leaf >= 0x40000010) {
            u32 tsc_khz = CPUID(0x40000010).eax();
            if (tsc_khz != 0)
                return static_cast<u64>(tsc_khz) * 1000ULL;
        }
    }

    // Check architectural Intel CPUID leaf 0x15 (TSC / Core Crystal Clock Ratio).
    u32 max_leaf = CPUID(0).eax();
    if (max_leaf >= 0x15) {
        CPUID tsc_info(0x15);
        u32 denominator = tsc_info.eax();
        u32 numerator = tsc_info.ebx();
        u32 crystal_hz = tsc_info.ecx();
        if (denominator != 0 && numerator != 0 && crystal_hz != 0)
            return (static_cast<u64>(crystal_hz) * numerator) / denominator;
    }

    return {};
}

bool TSC::is_supported_and_invariant()
{
    // FIXME: This only checks the current processor and assumes that the
    //        other have the same features.
    bool has_sufficient_tsc = Processor::current().has_feature(CPUFeature::TSC)
        && Processor::current().has_feature(CPUFeature::CONSTANT_TSC)
        && Processor::current().has_feature(CPUFeature::NONSTOP_TSC);

    if (!has_sufficient_tsc)
        dmesgln("TSC: TSC is unsupported or not invariant");

    return has_sufficient_tsc;
}

TSC::TSC(TimeSource& calibration_reference)
    : TimeSource(TimeSource::CounterSize::Bits64)
{
    m_frequency = measure_frequency(calibration_reference, [this] { return read_counter(); }, CounterDirection::Up);
}

TSC::TSC(u64 frequency)
    : TimeSource(TimeSource::CounterSize::Bits64)
    , m_frequency(frequency)
{
    dmesgln("TSC: Frequency from CPUID: {} MHz", (m_frequency + 500'000) / 1'000'000);
}

u64 TSC::read_counter_raw() const
{
    return read_tsc();
}

}
