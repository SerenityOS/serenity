/*
 * Copyright (c) 2025-2026, Sönke Holz <soenke.holz@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <Kernel/API/Ioctl.h>
#include <Kernel/Arch/aarch64/RPi/V3D/DeviceNode.h>

namespace Kernel::RPi::V3D {

ErrorOr<NonnullRefPtr<DeviceNode>> DeviceNode::create(V3D& v3d)
{
    return TRY(Device::try_create_device<DeviceNode>(v3d));
}

ErrorOr<void> DeviceNode::attach(OpenFileDescription& description)
{
    auto page_table = TRY(PageTable::create());

    auto* context = new (nothrow) Context { description, move(page_table) };
    if (context == nullptr)
        return ENOMEM;

    m_context_list.with([&context](auto& context_list) {
        context_list.append(*context);
    });

    return CharacterDevice::attach(description);
}

void DeviceNode::detach(OpenFileDescription& description)
{
    auto& context = context_for_description(description);

    while (!context.region_tree.regions().is_empty()) {
        auto region_gpu_vaddr = context.region_tree.regions().begin()->vaddr();

        // Use MUST() because the region_gpu_vaddr should always be valid.
        MUST(free_buffer(context, region_gpu_vaddr));
    }

    m_context_list.with([&context](auto& context_list) {
        context_list.remove(context);
    });

    delete &context;

    CharacterDevice::detach(description);
}

ErrorOr<void> DeviceNode::ioctl(OpenFileDescription& description, unsigned request, Userspace<void*> arg)
{
    auto& context = context_for_description(description);
    MutexLocker locker { context.mutex };

    switch (request) {
    case V3D_ALLOCATE_BUFFER: {
        auto buffer_allocation_info = TRY(copy_typed_from_user(static_ptr_cast<V3DBuffer const*>(arg)));

        auto gpu_vaddr = TRY(allocate_buffer(context, buffer_allocation_info.size));

        buffer_allocation_info.gpu_virtual_address = gpu_vaddr.get();
        TRY(copy_to_user(static_ptr_cast<V3DBuffer*>(arg), &buffer_allocation_info));

        return {};
    }

    case V3D_FREE_BUFFER: {
        auto buffer_gpu_vaddr = arg.ptr();
        return free_buffer(context, GPUVirtualAddress { static_cast<u32>(buffer_gpu_vaddr) });
    }

    case V3D_SUBMIT_JOB: {
        auto job = TRY(copy_typed_from_user(static_ptr_cast<V3DJob const*>(arg)));
        return m_v3d->submit_job(context.page_table, job);
    }
    }

    return EINVAL;
}

ErrorOr<File::VMObjectAndMemoryType> DeviceNode::vmobject_and_memory_type_for_mmap(OpenFileDescription& description, Memory::VirtualRange const&, u64& offset, bool)
{
    if ((offset % V3D_PAGE_SIZE) != 0)
        return EINVAL;

    auto& context = context_for_description(description);
    MutexLocker locker { context.mutex };

    auto gpu_vaddr = GPUVirtualAddress { static_cast<u32>(offset) };

    auto* region = context.region_tree.find_region_containing(gpu_vaddr);
    if (region == nullptr || region->vaddr() != gpu_vaddr)
        return EFAULT;

    offset = 0;

    return VMObjectAndMemoryType {
        .vmobject = region->vmobject(),
        .memory_type = Memory::MemoryType::NonCacheable,
    };
}

DeviceNode::DeviceNode(V3D& v3d)
    : CharacterDevice(MajorAllocation::CharacterDeviceFamily::GPURender, 0) // FIXME: Don't hardcode the minor number.
    , m_v3d(v3d)
{
}

ErrorOr<GPUVirtualAddress> DeviceNode::allocate_buffer(Context& context, size_t size)
{
    if ((size % V3D_PAGE_SIZE) != 0)
        return EINVAL;

    // We need to use AllocateNow since we don't want to (and can't even) lazily page in data for the GPU.
    // Page faults don't seem to be recoverable on the V3D.
    auto vmobject = TRY(Memory::AnonymousVMObject::try_create_with_size(size, AllocationStrategy::AllocateNow));

    auto region = TRY(GPUMemoryRegion::create_unplaced(vmobject));

    TRY(context.region_tree.place_anywhere(*region, Memory::RandomizeVirtualAddress::Yes, size, V3D_PAGE_SIZE));

    auto gpu_vaddr = region->vaddr();

    // Only map the buffer after we are sure that this function can't fail anymore
    // so that we don't need to revert all previous changes.
    m_v3d->map_buffer(context.page_table, gpu_vaddr, vmobject);

    // Region deallocation will be done manually in free_buffer().
    (void)region.leak_ptr();

    return gpu_vaddr;
}

ErrorOr<void> DeviceNode::free_buffer(Context& context, GPUVirtualAddress buffer_gpu_vaddr)
{
    // NOTE: This code doesn't check if the buffer is still mmap'ed.
    //       This means if userspace frees a buffer but still has it mmap'ed, the VMObject will stay alive
    //       because the mmap Region will keep a reference to VMObject.

    auto* region = context.region_tree.find_region_containing(buffer_gpu_vaddr);
    if (region == nullptr || region->vaddr() != buffer_gpu_vaddr)
        return EINVAL;

    m_v3d->unmap_buffer(context.page_table, region->vaddr(), region->vmobject());

    bool did_remove = context.region_tree.remove(*region);
    VERIFY(did_remove);

    delete region;

    return {};
}

}
