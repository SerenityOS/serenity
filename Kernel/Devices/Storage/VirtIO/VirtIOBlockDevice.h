/*
 * Copyright (c) 2023, Kirill Nikolaev <cyril7@gmail.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Function.h>
#include <AK/Result.h>
#include <AK/Types.h>
#include <Kernel/Bus/VirtIO/Device.h>
#include <Kernel/Devices/Storage/StorageDevice.h>
#include <Kernel/Locking/Mutex.h>

namespace Kernel {

namespace VirtIO {

// From Virtual I/O Device (VIRTIO) Version 1.2 spec:
// https://docs.oasis-open.org/virtio/virtio/v1.2/csd01/virtio-v1.2-csd01.html#x1-2740002

static constexpr u64 VIRTIO_BLK_F_BARRIER = 1ull << 0;       // Device supports request barriers.
static constexpr u64 VIRTIO_BLK_F_SIZE_MAX = 1ull << 1;      // Maximum size of any single segment is in size_max.
static constexpr u64 VIRTIO_BLK_F_SEG_MAX = 1ull << 2;       // Maximum number of segments in a request is in seg_max.
static constexpr u64 VIRTIO_BLK_F_GEOMETRY = 1ull << 4;      // Disk-style geometry specified in geometry.
static constexpr u64 VIRTIO_BLK_F_RO = 1ull << 5;            // Device is read-only.
static constexpr u64 VIRTIO_BLK_F_BLK_SIZE = 1ull << 6;      // Block size of disk is in blk_size.
static constexpr u64 VIRTIO_BLK_F_SCSI = 1ull << 7;          // Device supports scsi packet commands.
static constexpr u64 VIRTIO_BLK_F_FLUSH = 1ull << 9;         // Cache flush command support.
static constexpr u64 VIRTIO_BLK_F_TOPOLOGY = 1ull << 10;     // Device exports information on optimal I/O alignment.
static constexpr u64 VIRTIO_BLK_F_CONFIG_WCE = 1ull << 11;   // Device can toggle its cache between writeback and writethrough modes.
static constexpr u64 VIRTIO_BLK_F_DISCARD = 1ull << 13;      // Device can support discard command, maximum discard sectors size in max_discard_sectors and maximum discard segment number in max_discard_seg.
static constexpr u64 VIRTIO_BLK_F_WRITE_ZEROES = 1ull << 14; // Device can support write zeroes command, maximum write zeroes sectors size in max_write_zeroes_sectors and maximum write zeroes segment number in max_write_zeroes_seg.

enum class BlkType : u32 { // VIRTIO_BLK_T_*
    IN = 0,                // Device -> Host (read)
    OUT = 1,               // Host -> Device (write)
    FLUSH = 4,
    GET_ID = 8,
    GET_LIFETIME = 10,
    DISCARD = 11,
    WRITE_ZEROES = 13,
    SECURE_ERASE = 14,
};
enum class BlkStatus : u32 { // VIRTIO_BLK_S_*
    OK = 0,
    IOERR = 1,
    UNSUPP = 2,
};

struct [[gnu::packed]] BlkConfig {
    LittleEndian<u64> capacity;
    LittleEndian<u32> size_max;
    LittleEndian<u32> seg_max;
    struct [[gnu::packed]] BlkGeometry {
        LittleEndian<u16> cylinders;
        u8 heads;
        u8 sectors;
    } geometry;
    LittleEndian<u32> blk_size;
    struct [[gnu::packed]] BlkTopology {
        // # of logical blocks per physical block (log2)
        u8 physical_block_exp;
        // offset of first aligned logical block
        u8 alignment_offset;
        // suggested minimum I/O size in blocks
        LittleEndian<u16> min_io_size;
        // optimal (suggested maximum) I/O size in blocks
        LittleEndian<u32> opt_io_size;
    } topology;
    u8 writeback;
    u8 unused0[3];
    LittleEndian<u32> max_discard_sectors;
    LittleEndian<u32> max_discard_seg;
    LittleEndian<u32> discard_sector_alignment;
    LittleEndian<u32> max_write_zeroes_sectors;
    LittleEndian<u32> max_write_zeroes_seg;
    u8 write_zeroes_may_unmap;
    u8 unused1[3];
};

struct [[gnu::packed]] VirtIOBlkReqHeader {
    LittleEndian<BlkType> type;
    LittleEndian<u32> reserved;
    LittleEndian<u64> sector;
};

struct [[gnu::packed]] VirtIOBlkReqTrailer {
    BlkStatus status;
};

struct [[gnu::packed]] VirtIOBlkReq {
    VirtIOBlkReqHeader header;
    VirtIOBlkReqTrailer trailer;
};

}

class VirtIOBlockDevice
    : public StorageDevice
    , VirtIO::Device {
public:
    // ^StorageDevice
    virtual CommandSet command_set() const override { return CommandSet::SCSI; }

    // ^BlockDevice
    virtual void start_request(AsyncBlockDeviceRequest&) override;

protected:
    // ^VirtIO::Device
    virtual ErrorOr<void> initialize_virtio_resources() override;
    virtual void handle_queue_update(u16 queue_index) override;
    ErrorOr<void> handle_device_config_change() override;

private:
    friend class VirtIOBlockController;
    VirtIOBlockDevice(NonnullOwnPtr<VirtIO::TransportEntity> transport,
        StorageDevice::LUNAddress lun,
        u32 hardware_relative_controller_id);

    ErrorOr<void> maybe_start_request(AsyncBlockDeviceRequest&);
    void respond();

    VirtIO::VirtIOBlkReq& new_blk_request(VirtIO::VirtIOBlkReqHeader header, VirtIO::VirtIOBlkReqTrailer trailer) { return *new (m_header_buf->vaddr().as_ptr()) VirtIO::VirtIOBlkReq(header, trailer); }
    VirtIO::VirtIOBlkReq& blk_request() { return *reinterpret_cast<VirtIO::VirtIOBlkReq*>(m_header_buf->vaddr().as_ptr()); }

    OwnPtr<Memory::Region> m_header_buf;
    OwnPtr<Memory::Region> m_data_buf;

    SpinlockProtected<RefPtr<AsyncBlockDeviceRequest>, LockRank::None> m_current_request {};
};

}
