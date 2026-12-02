/*
 * Copyright (c) 2026, Sönke Holz <soenke.holz@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/IntrusiveRedBlackTree.h>
#include <AK/NonnullOwnPtr.h>
#include <Kernel/Arch/aarch64/RPi/V3D/GPUVirtualAddress.h>
#include <Kernel/Memory/RegionTree.h>

namespace Kernel::RPi::V3D {

class GPUMemoryRegion {
    template<typename Region, size_t PageSize>
    friend class Memory::RegionTree;

public:
    static ErrorOr<NonnullOwnPtr<GPUMemoryRegion>> create_unplaced(Memory::AnonymousVMObject& vmobject)
    {
        return adopt_nonnull_own_or_enomem(new (nothrow) GPUMemoryRegion({ GPUVirtualAddress { 0u }, 0 }, vmobject));
    }

    GPUVirtualAddress vaddr() const { return m_range.base(); }
    GPUVirtualRange range() const { return m_range; }

    [[nodiscard]] bool contains(GPUVirtualAddress vaddr) const
    {
        return m_range.contains(vaddr);
    }

    [[nodiscard]] bool contains(GPUVirtualRange const& range) const
    {
        return m_range.contains(range);
    }

    Memory::AnonymousVMObject& vmobject() { return m_vmobject; }

private:
    GPUMemoryRegion(GPUVirtualRange range, Memory::AnonymousVMObject& vmobject)
        : m_range(range)
        , m_vmobject(vmobject)
    {
    }

    GPUVirtualRange m_range;
    NonnullRefPtr<Memory::AnonymousVMObject> m_vmobject;

    IntrusiveRedBlackTreeNode<GPUVirtualAddress::UnderlyingType, GPUMemoryRegion, RawPtr<GPUMemoryRegion>> m_tree_node;
};

}
