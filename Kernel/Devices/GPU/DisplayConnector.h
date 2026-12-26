/*
 * Copyright (c) 2022, Liav A. <liavalb@hotmail.co.il>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Noncopyable.h>
#include <AK/Types.h>
#include <AK/WeakPtr.h>
#include <Kernel/API/Ioctl.h>
#include <Kernel/Devices/CharacterDevice.h>
#include <Kernel/Devices/GPU/Console/GenericFramebufferConsole.h>
#include <Kernel/Devices/GPU/ModeSetting.h>
#include <Kernel/Library/LockRefPtr.h>
#include <Kernel/Memory/SharedFramebufferVMObject.h>
#include <LibEDID/EDID.h>

namespace Kernel {

class GraphicsManagement;
class DisplayConnector : public CharacterDevice {
    friend class GraphicsManagement;
    friend class Device;

    AK_MAKE_NONCOPYABLE(DisplayConnector);
    AK_MAKE_NONMOVABLE(DisplayConnector);

public:
    enum class DisplayMode {
        Graphical,
        Console,
    };

    virtual ~DisplayConnector() = default;

    enum class Capabilities {
        None = 0u,

        MutableModeSettingCapable = 1u << 0,
        DoubleFramebufferingCapable = 1u << 1,
        FlushSupport = 1u << 2,
        PartialFlushSupport = 1u << 3,
        RefreshRateSupport = 1u << 4,
    };
    AK_ENUM_BITWISE_FRIEND_OPERATORS(Capabilities);

    ByteBuffer const& edid() const { return m_edid_bytes; }

    ErrorOr<void> set_mode_setting(ModeSetting const&);
    virtual ErrorOr<void> set_safe_mode_setting();
    ModeSetting current_mode_setting() const;

    virtual ErrorOr<void> set_y_offset([[maybe_unused]] size_t y) { return ENOTSUP; }
    virtual ErrorOr<void> unblank() { return ENOTSUP; }

    void set_display_mode(Badge<GraphicsManagement>, DisplayMode);

    Memory::Region const& framebuffer_region() const { return *m_framebuffer_region; }
    Capabilities capabilities() const { return m_capabilities; }

protected:
    ErrorOr<void> set_edid_bytes(ByteBuffer edid_bytes);

    DisplayConnector(PhysicalAddress framebuffer_address, size_t framebuffer_resource_size, Memory::MemoryType, Capabilities);
    DisplayConnector(size_t framebuffer_resource_size, Memory::MemoryType, Capabilities);

    void enable_console();
    void disable_console();

    virtual ErrorOr<void> perform_mode_setting_locked(ModeSetting&) = 0;

    virtual ErrorOr<void> flush_first_surface() { return ENOTSUP; }
    virtual ErrorOr<void> flush_rectangle([[maybe_unused]] size_t buffer_index, [[maybe_unused]] FBRect const& rect) { return ENOTSUP; }

    mutable Spinlock<LockRank::None> m_control_lock;
    mutable Mutex m_flushing_lock;

    Capabilities m_capabilities {};

    LockRefPtr<Graphics::GenericFramebufferConsole> m_console;

    bool m_console_mode { false };

    bool m_vertical_offsetted { false };

    mutable Spinlock<LockRank::None> m_modeset_lock;
    ModeSetting m_current_mode_setting {};

    Optional<EDID::Parser> m_edid_parser;
    ByteBuffer m_edid_bytes;

    Optional<PhysicalAddress> const m_framebuffer_address;
    size_t m_framebuffer_resource_size;

    u8* framebuffer_data() { return m_framebuffer_data; }

private:
    // ^File
    virtual bool is_seekable() const override { return true; }
    virtual bool can_read(OpenFileDescription const&, u64) const final override { return true; }
    virtual bool can_write(OpenFileDescription const&, u64) const final override { return true; }
    virtual ErrorOr<size_t> read(OpenFileDescription&, u64, UserOrKernelBuffer&, size_t) override final { return ENOTSUP; }
    virtual ErrorOr<size_t> write(OpenFileDescription&, u64, UserOrKernelBuffer const&, size_t) override final { return ENOTSUP; }
    virtual ErrorOr<VMObjectAndMemoryType> vmobject_and_memory_type_for_mmap(OpenFileDescription&, Memory::VirtualRange const&, u64&, bool) override final;
    virtual ErrorOr<void> ioctl(OpenFileDescription&, unsigned request, Userspace<void*> arg) override final;
    virtual StringView class_name() const override final { return "DisplayConnector"sv; }

    virtual void will_be_destroyed() override;
    virtual ErrorOr<void> after_inserting() override;

    ErrorOr<void> allocate_framebuffer_resources(size_t rounded_size);

    Optional<ModeSetting> preferred_mode_setting_from_edid() const;
    ErrorOr<IterationDecision> for_each_dmt_timing_in_edid(Function<IterationDecision(EDID::DMT::MonitorTiming const&)>) const;
    ErrorOr<ModeSetting> find_suitable_mode(ModeSetting const& requested_mode) const;

    ErrorOr<bool> ioctl_requires_ownership(unsigned request) const;

    OwnPtr<Memory::Region> m_framebuffer_region;
    OwnPtr<Memory::Region> m_fake_writes_framebuffer_region;
    u8* m_framebuffer_data {};

    Memory::MemoryType m_memory_type { Memory::MemoryType::NonCacheable };
    bool const m_framebuffer_at_arbitrary_physical_range { false };

    LockRefPtr<Memory::SharedFramebufferVMObject> m_shared_framebuffer_vmobject;

    SpinlockProtected<LockWeakPtr<Process>, LockRank::None> m_responsible_process;

    IntrusiveListNode<DisplayConnector, LockRefPtr<DisplayConnector>> m_list_node;
};
}
