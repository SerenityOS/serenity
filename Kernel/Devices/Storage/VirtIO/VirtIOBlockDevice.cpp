/*
 * Copyright (c) 2023, Kirill Nikolaev <cyril7@gmail.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <Kernel/Devices/Storage/VirtIO/VirtIOBlockDevice.h>
#include <Kernel/Memory/MemoryManager.h>
#include <Kernel/Tasks/WorkQueue.h>

namespace Kernel {

using namespace VirtIO;

static constexpr u16 REQUESTQ = 0;
static constexpr u64 SECTOR_SIZE = 512;
static constexpr u64 INFLIGHT_BUFFER_SIZE = PAGE_SIZE * 16; // 128 blocks
static constexpr u64 MAX_ADDRESSABLE_BLOCK = 1ull << 32;    // FIXME: Supply effective device size.

UNMAP_AFTER_INIT VirtIOBlockDevice::VirtIOBlockDevice(
    NonnullOwnPtr<VirtIO::TransportEntity> transport,
    StorageDevice::LUNAddress lun,
    u32 hardware_relative_controller_id)
    : StorageDevice(lun, hardware_relative_controller_id, SECTOR_SIZE, MAX_ADDRESSABLE_BLOCK)
    , VirtIO::Device(move(transport))
{
}

UNMAP_AFTER_INIT ErrorOr<void> VirtIOBlockDevice::initialize_virtio_resources()
{
    dbgln_if(VIRTIO_DEBUG, "VirtIOBlockDevice::initialize_virtio_resources");
    TRY(VirtIO::Device::initialize_virtio_resources());

    m_header_buf = TRY(MM.allocate_contiguous_kernel_region(
        PAGE_SIZE, "VirtIOBlockDevice header_buf"sv, Memory::Region::Access::Read | Memory::Region::Access::Write));
    m_data_buf = TRY(MM.allocate_contiguous_kernel_region(
        INFLIGHT_BUFFER_SIZE, "VirtIOBlockDevice data_buf"sv, Memory::Region::Access::Read | Memory::Region::Access::Write));

    TRY(negotiate_features([&](u64) {
        return 0; // We rely on the basic feature set.
    }));
    TRY(setup_queues(1)); // REQUESTQ
    finish_init();
    return {};
}

ErrorOr<void> VirtIOBlockDevice::handle_device_config_change()
{
    dbgln_if(VIRTIO_DEBUG, "VirtIOBlockDevice::handle_device_config_change");
    return {};
}

void VirtIOBlockDevice::start_request(AsyncBlockDeviceRequest& request)
{
    dbgln_if(VIRTIO_DEBUG, "VirtIOBlockDevice::start_request type={}", (int)request.request_type());

    m_current_request.with([&](auto& current_request) {
        VERIFY(current_request.is_null());
        current_request = request;
    });

    if (maybe_start_request(request).is_error()) {
        m_current_request.with([&](auto& current_request) {
            VERIFY(current_request == request);
            current_request.clear();
        });
        request.complete(AsyncDeviceRequest::Failure);
    }
}

ErrorOr<void> VirtIOBlockDevice::maybe_start_request(AsyncBlockDeviceRequest& request)
{
    auto& queue = get_queue(REQUESTQ);
    SpinlockLocker queue_lock(queue.lock());
    VirtIO::QueueChain chain(queue);

    u64 data_size = block_size() * request.block_count();
    if (request.buffer_size() < data_size) {
        dmesgln("VirtIOBlockDevice: not enough space in the request buffer.");
        return Error::from_errno(EINVAL);
    }
    if (m_data_buf->size() < data_size + sizeof(VirtIOBlkReqTrailer)) {
        // TODO: Supply the provider buffer instead to avoid copies.
        dmesgln("VirtIOBlockDevice: not enough space in the internal buffer.");
        return Error::from_errno(ENOMEM);
    }

    // m_header_buf contains VirtIOBlkReqHeader and VirtIOBlkReqTrailer contiguously
    // When adding to chain we insert the parts of m_header_buf (as device-readable)
    // and the data buffer in between (as device-writable if needed).
    new_blk_request(
        VirtIOBlkReqHeader {
            .type = (request.request_type() == AsyncBlockDeviceRequest::Read)
                ? BlkType::IN
                : BlkType::OUT,
            .reserved = 0,
            .sector = request.block_index(),
        },
        VirtIOBlkReqTrailer {
            .status = BlkStatus::OK,
        });

    BufferType buffer_type;
    if (request.request_type() == AsyncBlockDeviceRequest::Read) {
        buffer_type = BufferType::DeviceWritable;
    } else if (request.request_type() == AsyncBlockDeviceRequest::Write) {
        buffer_type = BufferType::DeviceReadable;
        TRY(request.read_from_buffer(request.buffer(), m_data_buf->vaddr().as_ptr(), data_size));
    } else {
        return Error::from_errno(EINVAL);
    }

    chain.add_buffer_to_chain(m_header_buf->physical_page(0)->paddr(), sizeof(VirtIOBlkReqHeader), BufferType::DeviceReadable);
    chain.add_buffer_to_chain(m_data_buf->physical_page(0)->paddr(), data_size, buffer_type);
    chain.add_buffer_to_chain(m_header_buf->physical_page(0)->paddr().offset(sizeof(VirtIOBlkReqHeader)), sizeof(VirtIOBlkReqTrailer), BufferType::DeviceWritable);
    supply_chain_and_notify(REQUESTQ, chain);
    return {};
}

void VirtIOBlockDevice::handle_queue_update(u16 queue_index)
{
    dbgln_if(VIRTIO_DEBUG, "VirtIOBlockDevice::handle_queue_update {}", queue_index);

    if (queue_index == REQUESTQ) {
        auto& queue = get_queue(REQUESTQ);
        SpinlockLocker queue_lock(queue.lock());

        size_t used;
        VirtIO::QueueChain popped_chain = queue.pop_used_buffer_chain(used);
        // Exactly one request is completed.
        VERIFY(popped_chain.length() == 3);
        VERIFY(!queue.new_data_available());

        auto work_res = g_io_work->try_queue([this]() {
            respond();
        });
        if (work_res.is_error()) {
            dmesgln("VirtIOBlockDevice::handle_queue_update error starting response: {}", work_res.error());
        }
        popped_chain.release_buffer_slots_to_queue();
    } else {
        dmesgln("VirtIOBlockDevice::handle_queue_update unexpected update for queue {}", queue_index);
    }
}

void VirtIOBlockDevice::respond()
{
    auto request = m_current_request.with([&](auto& current_request) { return adopt_ref(*current_request); });

    u64 data_size = block_size() * request->block_count();
    VirtIOBlkReq& device_req = blk_request();

    // The order is important:
    // * first we finish reading up the data buf;
    // * then we unblock new requests by clearing m_current_request (thus new requests will be free to use the data buf)
    // * then unblock the caller (who may immediately come with another request and need m_current_request cleared).

    if (device_req.trailer.status == BlkStatus::OK && request->request_type() == AsyncBlockDeviceRequest::Read) {
        if (auto res = request->write_to_buffer(request->buffer(), m_data_buf->vaddr().as_ptr(), data_size); res.is_error()) {
            dmesgln("VirtIOBlockDevice::respond failed to read buffer: {}", res.error());
        }
    }

    m_current_request.with([](auto& current_request) { current_request.clear(); });

    request->complete(device_req.trailer.status == BlkStatus::OK
            ? AsyncDeviceRequest::Success
            : AsyncDeviceRequest::Failure);
}

}
