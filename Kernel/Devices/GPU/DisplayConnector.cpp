/*
 * Copyright (c) 2022, Liav A. <liavalb@hotmail.co.il>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/IterationDecision.h>
#include <Kernel/API/Ioctl.h>
#include <Kernel/API/MajorNumberAllocation.h>
#include <Kernel/Devices/GPU/DisplayConnector.h>
#include <Kernel/Devices/GPU/Management.h>
#include <Kernel/FileSystem/SysFS/Subsystems/DeviceIdentifiers/CharacterDevicesDirectory.h>
#include <Kernel/FileSystem/SysFS/Subsystems/Devices/Graphics/DisplayConnector/DeviceDirectory.h>
#include <Kernel/FileSystem/SysFS/Subsystems/Devices/Graphics/DisplayConnector/Directory.h>
#include <Kernel/Memory/MemoryManager.h>

namespace Kernel {

DisplayConnector::DisplayConnector(PhysicalAddress framebuffer_address, size_t framebuffer_resource_size, Memory::MemoryType memory_type, Capabilities capabilities)
    : CharacterDevice(MajorAllocation::CharacterDeviceFamily::GPU, GraphicsManagement::the().allocate_minor_device_number())
    , m_capabilities(capabilities)
    , m_framebuffer_address(framebuffer_address)
    , m_framebuffer_resource_size(framebuffer_resource_size)
    , m_memory_type(memory_type)
    , m_framebuffer_at_arbitrary_physical_range(false)
{
}

DisplayConnector::DisplayConnector(size_t framebuffer_resource_size, Memory::MemoryType memory_type, Capabilities capabilities)
    : CharacterDevice(MajorAllocation::CharacterDeviceFamily::GPU, GraphicsManagement::the().allocate_minor_device_number())
    , m_capabilities(capabilities)
    , m_framebuffer_address({})
    , m_framebuffer_resource_size(framebuffer_resource_size)
    , m_memory_type(memory_type)
    , m_framebuffer_at_arbitrary_physical_range(true)
{
}

ErrorOr<File::VMObjectAndMemoryType> DisplayConnector::vmobject_and_memory_type_for_mmap(OpenFileDescription&, Memory::VirtualRange const&, u64& offset, bool)
{
    VERIFY(m_shared_framebuffer_vmobject);
    if (offset != 0)
        return ENOTSUP;

    return VMObjectAndMemoryType {
        .vmobject = *m_shared_framebuffer_vmobject,
        .memory_type = m_framebuffer_region->memory_type(),
    };
}

void DisplayConnector::will_be_destroyed()
{
    GraphicsManagement::the().detach_display_connector({}, *this);

    // NOTE: We check if m_symlink_sysfs_component is not null, because if we failed
    // at some point in DisplayConnector::after_inserting(), then that method will tear down
    // the object internal members safely, so we don't want to do it again here.
    if (m_symlink_sysfs_component) {
        before_will_be_destroyed_remove_symlink_from_device_identifier_directory();
        m_symlink_sysfs_component.clear();
    }

    // NOTE: We check if m_sysfs_device_directory is not null, because if we failed
    // at some point in DisplayConnector::after_inserting(), then that method will tear down
    // the object internal members safely, so we don't want to do it again here.
    if (m_sysfs_device_directory) {
        SysFSDisplayConnectorsDirectory::the().unplug({}, *m_sysfs_device_directory);
        m_sysfs_device_directory.clear();
    }

    before_will_be_destroyed_remove_from_device_management();
}

ErrorOr<void> DisplayConnector::allocate_framebuffer_resources(size_t rounded_size)
{
    VERIFY((rounded_size % PAGE_SIZE) == 0);
    if (!m_framebuffer_at_arbitrary_physical_range) {
        VERIFY(m_framebuffer_address.value().page_base() == m_framebuffer_address.value());
        m_shared_framebuffer_vmobject = TRY(Memory::SharedFramebufferVMObject::try_create_for_physical_range(m_framebuffer_address.value(), rounded_size));
        m_framebuffer_region = TRY(MM.allocate_mmio_kernel_region(m_framebuffer_address.value().page_base(), rounded_size, "Framebuffer"sv, Memory::Region::Access::ReadWrite, m_memory_type));
    } else {
        m_shared_framebuffer_vmobject = TRY(Memory::SharedFramebufferVMObject::try_create_at_arbitrary_physical_range(rounded_size));
        m_framebuffer_region = TRY(MM.allocate_kernel_region_with_vmobject(m_shared_framebuffer_vmobject->real_writes_framebuffer_vmobject(), rounded_size, "Framebuffer"sv, Memory::Region::Access::ReadWrite, m_memory_type));
    }

    m_framebuffer_data = m_framebuffer_region->vaddr().as_ptr();
    m_fake_writes_framebuffer_region = TRY(MM.allocate_kernel_region_with_vmobject(m_shared_framebuffer_vmobject->fake_writes_framebuffer_vmobject(), rounded_size, "Fake Writes Framebuffer"sv, Memory::Region::Access::ReadWrite));
    return {};
}

ErrorOr<void> DisplayConnector::after_inserting()
{
    ArmedScopeGuard clean_from_device_management([&] {
        before_will_be_destroyed_remove_from_device_management();
    });

    auto sysfs_display_connector_device_directory = DisplayConnectorSysFSDirectory::create(SysFSDisplayConnectorsDirectory::the(), *this);
    m_sysfs_device_directory = sysfs_display_connector_device_directory;
    SysFSDisplayConnectorsDirectory::the().plug({}, *sysfs_display_connector_device_directory);
    ArmedScopeGuard clean_from_sysfs_display_connector_device_directory([&] {
        SysFSDisplayConnectorsDirectory::the().unplug({}, *m_sysfs_device_directory);
        m_sysfs_device_directory.clear();
    });

    VERIFY(!m_symlink_sysfs_component);
    auto sys_fs_component = TRY(SysFSSymbolicLinkDeviceComponent::try_create(SysFSCharacterDevicesDirectory::the(), *this, *m_sysfs_device_directory));
    m_symlink_sysfs_component = sys_fs_component;
    after_inserting_add_symlink_to_device_identifier_directory();

    ArmedScopeGuard clean_symlink_to_device_identifier_directory([&] {
        VERIFY(m_symlink_sysfs_component);
        before_will_be_destroyed_remove_symlink_from_device_identifier_directory();
        m_symlink_sysfs_component.clear();
    });

    if (auto result_or_error = Memory::page_round_up(m_framebuffer_resource_size); result_or_error.is_error()) {
        // NOTE: The amount of framebuffer resource being specified is erroneous, then default to 16 MiB.
        TRY(allocate_framebuffer_resources(16 * MiB));
        m_framebuffer_resource_size = 16 * MiB;
    } else {
        if (auto allocation_result = allocate_framebuffer_resources(result_or_error.release_value()); allocation_result.is_error()) {
            // NOTE: The amount of framebuffer resource being specified is too big, use 16 MiB just to get going.
            TRY(allocate_framebuffer_resources(16 * MiB));
            m_framebuffer_resource_size = 16 * MiB;
        }
    }

    clean_from_device_management.disarm();
    clean_from_sysfs_display_connector_device_directory.disarm();
    clean_symlink_to_device_identifier_directory.disarm();

    GraphicsManagement::the().attach_new_display_connector({}, *this);
    after_inserting_add_to_device_management();
    return {};
}

void DisplayConnector::enable_console()
{
    VERIFY(m_control_lock.is_locked());
    VERIFY(m_console);
    m_console->enable();
}

void DisplayConnector::disable_console()
{
    VERIFY(m_control_lock.is_locked());
    VERIFY(m_console);
    m_console->disable();
}

void DisplayConnector::set_display_mode(Badge<GraphicsManagement>, DisplayMode mode)
{
    SpinlockLocker locker(m_control_lock);

    {
        SpinlockLocker locker(m_modeset_lock);
        [[maybe_unused]] auto result = set_y_offset(0);
    }

    m_console_mode = mode == DisplayMode::Console ? true : false;
    if (m_console_mode) {
        VERIFY(m_framebuffer_region->size() == m_fake_writes_framebuffer_region->size());
        memcpy(m_fake_writes_framebuffer_region->vaddr().as_ptr(), m_framebuffer_region->vaddr().as_ptr(), m_framebuffer_region->size());
        m_shared_framebuffer_vmobject->switch_to_fake_sink_framebuffer_writes({});
        enable_console();
    } else {
        disable_console();
        m_shared_framebuffer_vmobject->switch_to_real_framebuffer_writes({});
        VERIFY(m_framebuffer_region->size() == m_fake_writes_framebuffer_region->size());
        memcpy(m_framebuffer_region->vaddr().as_ptr(), m_fake_writes_framebuffer_region->vaddr().as_ptr(), m_framebuffer_region->size());
    }
}

ErrorOr<void> DisplayConnector::set_edid_bytes(ByteBuffer edid_bytes)
{
    m_edid_bytes = move(edid_bytes);

    if (auto parsed_edid = EDID::Parser::from_bytes(TRY(m_edid_bytes.clone())); !parsed_edid.is_error()) {
        m_edid_parser = parsed_edid.release_value();
    } else {
        dmesgln("DisplayConnector: Print offending EDID");
        for (size_t x = 0; x < 128; x = x + 16) {
            dmesgln("{:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x} {:02x}",
                m_edid_bytes[x], m_edid_bytes[x + 1], m_edid_bytes[x + 2], m_edid_bytes[x + 3],
                m_edid_bytes[x + 4], m_edid_bytes[x + 5], m_edid_bytes[x + 6], m_edid_bytes[x + 7],
                m_edid_bytes[x + 8], m_edid_bytes[x + 9], m_edid_bytes[x + 10], m_edid_bytes[x + 11],
                m_edid_bytes[x + 12], m_edid_bytes[x + 13], m_edid_bytes[x + 14], m_edid_bytes[x + 15]);
        }
        dmesgln("DisplayConnector: Parsing EDID failed: {}", parsed_edid.error());
    }

    return {};
}

Optional<ModeSetting> DisplayConnector::preferred_mode_setting_from_edid() const
{
    if (!m_edid_parser.has_value())
        return {};

    auto timing = m_edid_parser->detailed_timing(0);
    // FIXME: Pick one of the standard timings if the EDID doesn't have any detailed timings
    if (!timing.has_value() || timing->pixel_clock_khz() == 0 || timing->is_interlaced())
        return {};

    size_t width = timing->horizontal_addressable_pixels();
    size_t height = timing->vertical_addressable_lines();
    if (width == 0 || height == 0)
        return {};

    size_t buffer_count = has_flag(m_capabilities, Capabilities::DoubleFramebufferingCapable) ? 2 : 1;
    if (width * height * sizeof(u32) * buffer_count > m_framebuffer_resource_size)
        return {};

    return ModeSetting {
        .horizontal_stride = width * sizeof(u32),
        .pixel_clock_in_khz = timing->pixel_clock_khz(),
        .horizontal_active = width,
        .horizontal_front_porch_pixels = timing->horizontal_front_porch_pixels(),
        .horizontal_sync_time_pixels = timing->horizontal_sync_pulse_width_pixels(),
        .horizontal_blank_pixels = timing->horizontal_blanking_pixels(),
        .vertical_active = height,
        .vertical_front_porch_lines = timing->vertical_front_porch_lines(),
        .vertical_sync_time_lines = timing->vertical_sync_pulse_width_lines(),
        .vertical_blank_lines = timing->vertical_blanking_lines(),
    };
}

ErrorOr<IterationDecision> DisplayConnector::for_each_dmt_timing_in_edid(Function<IterationDecision(EDID::DMT::MonitorTiming const&)> callback) const
{
    auto decision = TRY(m_edid_parser->for_each_standard_timing([&](auto& standard_timing) {
        auto timing = EDID::DMT::find_timing_by_dmt_id(standard_timing.dmt_id());
        if (!timing)
            return IterationDecision::Continue;

        return callback(*timing);
    }));

    if (decision == IterationDecision::Break)
        return decision;

    decision = TRY(m_edid_parser->for_each_established_timing([&](auto& established_timing) {
        auto timing = EDID::DMT::find_timing_by_dmt_id(established_timing.dmt_id());
        if (!timing)
            return IterationDecision::Continue;

        return callback(*timing);
    }));

    return decision;
}

ErrorOr<ModeSetting> DisplayConnector::find_suitable_mode(ModeSetting const& requested_mode) const
{
    if (requested_mode.pixel_clock_in_khz != 0)
        return requested_mode;

    if (!m_edid_parser.has_value())
        return ENOENT;

    auto width = requested_mode.horizontal_active;
    auto height = requested_mode.vertical_active;
    ModeSetting result = requested_mode;

    auto detailed_timing_result = TRY(m_edid_parser->for_each_detailed_timing([&](auto& timing, unsigned) {
        if (timing.pixel_clock_khz() == 0 || timing.is_interlaced() || timing.horizontal_addressable_pixels() != width || timing.vertical_addressable_lines() != height)
            return IterationDecision::Continue;

        result.pixel_clock_in_khz = timing.pixel_clock_khz();
        result.horizontal_front_porch_pixels = timing.horizontal_front_porch_pixels();
        result.horizontal_sync_time_pixels = timing.horizontal_sync_pulse_width_pixels();
        result.horizontal_blank_pixels = timing.horizontal_blanking_pixels();
        result.vertical_front_porch_lines = timing.vertical_front_porch_lines();
        result.vertical_sync_time_lines = timing.vertical_sync_pulse_width_lines();
        result.vertical_blank_lines = timing.vertical_blanking_lines();
        return IterationDecision::Break;
    }));

    if (detailed_timing_result == IterationDecision::Break)
        return result;

    auto dmt_timing_result = TRY(for_each_dmt_timing_in_edid([&](auto& timing) {
        if (timing.scan_type != EDID::DMT::MonitorTiming::ScanType::NonInterlaced || timing.horizontal_pixels != width || timing.vertical_lines != height)
            return IterationDecision::Continue;

        result.pixel_clock_in_khz = timing.pixel_clock_khz;
        result.horizontal_front_porch_pixels = timing.horizontal_front_porch_pixels;
        result.horizontal_sync_time_pixels = timing.horizontal_sync_time_pixels;
        result.horizontal_blank_pixels = timing.horizontal_blank_pixels;
        result.vertical_front_porch_lines = timing.vertical_front_porch_lines;
        result.vertical_sync_time_lines = timing.vertical_sync_time_lines;
        result.vertical_blank_lines = timing.vertical_blank_lines;
        return IterationDecision::Break;
    }));

    if (dmt_timing_result == IterationDecision::Break)
        return result;

    dmesgln("DisplayConnector: Couldn't find a timing for {}x{}", requested_mode.horizontal_active, requested_mode.vertical_active);
    return ENOENT;
}

ErrorOr<void> DisplayConnector::set_mode_setting(ModeSetting const& requested_mode_setting)
{
    if (requested_mode_setting.horizontal_stride != requested_mode_setting.horizontal_active * sizeof(u32))
        return EINVAL;

    auto mode_setting = TRY(find_suitable_mode(requested_mode_setting));

    SpinlockLocker locker(m_modeset_lock);
    TRY(perform_mode_setting_locked(mode_setting));

    m_current_mode_setting = mode_setting;
    if (m_console)
        m_console->set_resolution(mode_setting.horizontal_active, mode_setting.vertical_active, mode_setting.horizontal_stride);

    return {};
}

ErrorOr<void> DisplayConnector::set_safe_mode_setting()
{
    if (auto preferred_mode_setting = preferred_mode_setting_from_edid(); preferred_mode_setting.has_value()) {
        auto result = set_mode_setting(*preferred_mode_setting);
        if (!result.is_error())
            return {};
        dbgln("DisplayConnector: Failed to set preferred EDID mode {}x{}: {}, falling back to 1024x768", preferred_mode_setting->horizontal_active, preferred_mode_setting->vertical_active, result.error());
    }

    // If there is no usable preferred mode, fall back to 1024x768 @ 60 Hz and assume that it's safe.
    ModeSetting fallback_mode_setting {
        .horizontal_stride = 1024 * sizeof(u32),
        .pixel_clock_in_khz = 65000,
        .horizontal_active = 1024,
        .horizontal_front_porch_pixels = 24,
        .horizontal_sync_time_pixels = 136,
        .horizontal_blank_pixels = 320,
        .vertical_active = 768,
        .vertical_front_porch_lines = 3,
        .vertical_sync_time_lines = 6,
        .vertical_blank_lines = 38,
    };
    return set_mode_setting(fallback_mode_setting);
}

ModeSetting DisplayConnector::current_mode_setting() const
{
    SpinlockLocker locker(m_modeset_lock);
    return m_current_mode_setting;
}

struct GraphicsIOCtlChecker {
    unsigned ioctl_number;
    StringView name;
    bool requires_ownership { false };
};

static constexpr GraphicsIOCtlChecker s_checkers[] = {
    { GRAPHICS_IOCTL_GET_PROPERTIES, "GRAPHICS_IOCTL_GET_PROPERTIES"sv, false },
    { GRAPHICS_IOCTL_SET_HEAD_VERTICAL_OFFSET_BUFFER, "GRAPHICS_IOCTL_SET_HEAD_VERTICAL_OFFSET_BUFFER"sv, true },
    { GRAPHICS_IOCTL_GET_HEAD_VERTICAL_OFFSET_BUFFER, "GRAPHICS_IOCTL_GET_HEAD_VERTICAL_OFFSET_BUFFER"sv, false },
    { GRAPHICS_IOCTL_FLUSH_HEAD_BUFFERS, "GRAPHICS_IOCTL_FLUSH_HEAD_BUFFERS"sv, true },
    { GRAPHICS_IOCTL_FLUSH_HEAD, "GRAPHICS_IOCTL_FLUSH_HEAD"sv, true },
    { GRAPHICS_IOCTL_SET_HEAD_MODE_SETTING, "GRAPHICS_IOCTL_SET_HEAD_MODE_SETTING"sv, true },
    { GRAPHICS_IOCTL_GET_HEAD_MODE_SETTING, "GRAPHICS_IOCTL_GET_HEAD_MODE_SETTING"sv, false },
    { GRAPHICS_IOCTL_SET_SAFE_HEAD_MODE_SETTING, "GRAPHICS_IOCTL_SET_SAFE_HEAD_MODE_SETTING"sv, true },
    { GRAPHICS_IOCTL_SET_RESPONSIBLE, "GRAPHICS_IOCTL_SET_RESPONSIBLE"sv, false },
    { GRAPHICS_IOCTL_UNSET_RESPONSIBLE, "GRAPHICS_IOCTL_UNSET_RESPONSIBLE"sv, true },
};

static StringView ioctl_to_stringview(unsigned request)
{
    for (auto& checker : s_checkers) {
        if (checker.ioctl_number == request)
            return checker.name;
    }
    return "unknown"sv;
}

ErrorOr<bool> DisplayConnector::ioctl_requires_ownership(unsigned request) const
{
    for (auto& checker : s_checkers) {
        if (checker.ioctl_number == request)
            return checker.requires_ownership;
    }
    // Note: In case of unknown ioctl, return EINVAL.
    return EINVAL;
}

ErrorOr<void> DisplayConnector::ioctl(OpenFileDescription&, unsigned request, Userspace<void*> arg)
{
    TRY(Process::current().require_promise(Pledge::video));

    // NOTE: We only allow to set responsibility on a DisplayConnector,
    // get the current ModeSetting or the hardware framebuffer properties without the
    // need of having an established responsibility on a DisplayConnector.
    if (TRY(ioctl_requires_ownership(request))) {
        TRY(m_responsible_process.with([request](LockWeakPtr<Process>& process) -> ErrorOr<void> {
            if (process.is_null() || process.strong_ref() != &Process::current()) {
                dbgln("DisplayConnector::ioctl: {} requires ownership over the device", ioctl_to_stringview(request));
                return EPERM;
            }

            return {};
        }));
    }

    switch (request) {
    case GRAPHICS_IOCTL_SET_RESPONSIBLE:
        TRY(m_responsible_process.with([](LockWeakPtr<Process>& process) -> ErrorOr<void> {
            // NOTE: If there's already a process being responsible, just return an error.
            // We could technically return 0 if the requesting process was already
            // set to be responsible for this DisplayConnector, but it services
            // no good purpose and should be considered a bug if this happens anyway.
            if (!process.is_null())
                return EPERM;

            process = Process::current();
            return {};
        }));

        return {};

    case GRAPHICS_IOCTL_UNSET_RESPONSIBLE:
        TRY(m_responsible_process.with([](LockWeakPtr<Process>& process) -> ErrorOr<void> {
            if (auto responsible_process = process.strong_ref(); responsible_process) {
                if (responsible_process != &Process::current())
                    return EPERM;
                process.clear();
                return {};
            }

            return ESRCH;
        }));

        return {};

    case GRAPHICS_IOCTL_GET_PROPERTIES: {
        VERIFY(m_shared_framebuffer_vmobject);
        auto user_properties = static_ptr_cast<GraphicsConnectorProperties*>(arg);
        GraphicsConnectorProperties properties {};
        properties.flushing_support = has_flag(m_capabilities, Capabilities::FlushSupport);
        properties.doublebuffer_support = has_flag(m_capabilities, Capabilities::DoubleFramebufferingCapable);
        properties.partial_flushing_support = has_flag(m_capabilities, Capabilities::PartialFlushSupport);
        properties.refresh_rate_support = has_flag(m_capabilities, Capabilities::RefreshRateSupport);
        properties.max_buffer_bytes = m_shared_framebuffer_vmobject->size();

        return copy_to_user(user_properties, &properties);
    }
    case GRAPHICS_IOCTL_GET_HEAD_MODE_SETTING: {
        auto user_head_mode_setting = static_ptr_cast<GraphicsHeadModeSetting*>(arg);
        GraphicsHeadModeSetting head_mode_setting {};
        TRY(copy_from_user(&head_mode_setting, user_head_mode_setting));
        {
            SpinlockLocker control_locker(m_control_lock);
            head_mode_setting.horizontal_stride = m_current_mode_setting.horizontal_stride;
            head_mode_setting.horizontal_active = m_current_mode_setting.horizontal_active;
            head_mode_setting.vertical_active = m_current_mode_setting.vertical_active;
        }
        return copy_to_user(user_head_mode_setting, &head_mode_setting);
    }
    case GRAPHICS_IOCTL_SET_HEAD_MODE_SETTING: {
        auto user_mode_setting = static_ptr_cast<GraphicsHeadModeSetting const*>(arg);
        auto head_mode_setting = TRY(copy_typed_from_user(user_mode_setting));

        if (head_mode_setting.horizontal_stride < 0)
            return EINVAL;
        if (head_mode_setting.horizontal_active < 0)
            return EINVAL;
        if (head_mode_setting.vertical_active < 0)
            return EINVAL;

        ModeSetting requested_mode_setting {};
        requested_mode_setting.horizontal_stride = head_mode_setting.horizontal_stride;
        requested_mode_setting.horizontal_active = head_mode_setting.horizontal_active;
        requested_mode_setting.vertical_active = head_mode_setting.vertical_active;

        {
            SpinlockLocker control_locker(m_control_lock);
            TRY(set_mode_setting(requested_mode_setting));
        }
        return {};
    }

    case GRAPHICS_IOCTL_SET_SAFE_HEAD_MODE_SETTING: {
        SpinlockLocker control_locker(m_control_lock);
        TRY(set_safe_mode_setting());
        return {};
    }

    case GRAPHICS_IOCTL_SET_HEAD_VERTICAL_OFFSET_BUFFER: {
        // FIXME: We silently ignore the request if we are in console mode.
        // WindowServer is not ready yet to handle errors such as EBUSY currently.
        auto user_head_vertical_buffer_offset = static_ptr_cast<GraphicsHeadVerticalOffset const*>(arg);
        auto head_vertical_buffer_offset = TRY(copy_typed_from_user(user_head_vertical_buffer_offset));
        if (head_vertical_buffer_offset.offsetted < 0 || head_vertical_buffer_offset.offsetted > 1)
            return EINVAL;

        SpinlockLocker control_locker(m_control_lock);
        if (m_console_mode)
            return {};

        SpinlockLocker modeset_locker(m_modeset_lock);
        TRY(set_y_offset(head_vertical_buffer_offset.offsetted == 0 ? 0 : m_current_mode_setting.vertical_active));
        if (head_vertical_buffer_offset.offsetted == 0)
            m_vertical_offsetted = false;
        else
            m_vertical_offsetted = true;
        return {};
    }
    case GRAPHICS_IOCTL_GET_HEAD_VERTICAL_OFFSET_BUFFER: {
        auto user_head_vertical_buffer_offset = static_ptr_cast<GraphicsHeadVerticalOffset*>(arg);
        GraphicsHeadVerticalOffset head_vertical_buffer_offset {};
        TRY(copy_from_user(&head_vertical_buffer_offset, user_head_vertical_buffer_offset));

        head_vertical_buffer_offset.offsetted = m_vertical_offsetted;
        return copy_to_user(user_head_vertical_buffer_offset, &head_vertical_buffer_offset);
    }
    case GRAPHICS_IOCTL_FLUSH_HEAD_BUFFERS: {
        if (!has_flag(m_capabilities, Capabilities::PartialFlushSupport))
            return ENOTSUP;

        auto user_flush_rects = static_ptr_cast<FBFlushRects const*>(arg);
        auto flush_rects = TRY(copy_typed_from_user(user_flush_rects));
        if (Checked<unsigned>::multiplication_would_overflow(flush_rects.count, sizeof(FBRect)))
            return EFAULT;

        MutexLocker locker(m_flushing_lock);
        SpinlockLocker control_locker(m_control_lock);
        if (m_console_mode)
            return {};

        if (flush_rects.count > 0) {
            for (unsigned i = 0; i < flush_rects.count; i++) {
                FBRect user_dirty_rect;
                TRY(copy_from_user(&user_dirty_rect, &flush_rects.rects[i]));
                {
                    if (m_console_mode)
                        return {};

                    TRY(flush_rectangle(flush_rects.buffer_index, user_dirty_rect));
                }
            }
        }
        return {};
    };
    case GRAPHICS_IOCTL_FLUSH_HEAD: {
        // FIXME: We silently ignore the request if we are in console mode.
        // WindowServer is not ready yet to handle errors such as EBUSY currently.
        if (!has_flag(m_capabilities, Capabilities::FlushSupport))
            return ENOTSUP;

        MutexLocker locker(m_flushing_lock);
        SpinlockLocker control_locker(m_control_lock);
        if (m_console_mode)
            return {};

        TRY(flush_first_surface());
        return {};
    }
    }
    // Note: We already verify that the IOCTL is supported and not unknown in
    // the call to the ioctl_requires_ownership method, so if we reached this
    // section of the code, this is bug.
    VERIFY_NOT_REACHED();
}

}
