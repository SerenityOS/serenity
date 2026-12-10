/*
 * Copyright (c) 2026, Lucas Chollet <lucas.chollet@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "Server.h"
#include <AK/Debug.h>
#include <AK/Endian.h>
#include <LibCore/System.h>
#include <LibFileSystem/FileSystem.h>
#include <LibSSH/DataTypes.h>
#include <LibSSH/Session.h>

namespace SSH::SFTP {

Coroutine<ErrorOr<BehaviorControl>> Server::handle_channel_data(Session& session)
{
    // FIXME: For the moment everything is done sequentially, but we should
    //        probably make most IO related syscall asynchronous.

    FixedMemoryStream stream { session.channel_data.data() };
    ScopeGuard commit_read_bytes { [&] { session.channel_data.dequeue(stream.offset()); } };

    if (m_state == State::Constructed) {
        CO_TRY(handle_init_message(stream));
        co_return BehaviorControl::ContinueExecution;
    }

    VERIFY(m_state == State::Initialized);
    while (stream.remaining() > 0) {
        if (!is_buffer_containing_a_full_packet(session.channel_data.data().slice(stream.offset())))
            co_return BehaviorControl::WaitForMoreData;

        CO_TRY(handle_packet(stream));
    }

    if (session.has_received_eof)
        m_is_ready_to_be_closed = true;

    co_return BehaviorControl::ContinueExecution;
}

void Server::handle_channel_eof(Session const& session)
{
    if (session.channel_data.is_empty())
        m_is_ready_to_be_closed = true;
}

// 4. Protocol Initialization
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-4
ErrorOr<void> Server::handle_init_message(FixedMemoryStream& stream)
{
    TRY(read_header(stream));
    u32 version = TRY(stream.read_value<NetworkOrdered<u32>>());

    if (version != 3)
        return Error::from_string_literal("Invalid SFTP version");

    // FIXME: Read extension data.

    TRY(send_version_message());

    m_state = State::Initialized;

    return {};
}

// 4. Protocol Initialization
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-4
ErrorOr<void> Server::send_version_message()
{
    AllocatingMemoryStream stream;
    TRY(stream.write_value(FXPMessageID::VERSION));
    // Protocol version
    TRY(stream.write_value<NetworkOrdered<u32>>(3));

    // Extensions

    // https://www.sftp.net/spec/openssh-sftp-extensions.txt
    TRY(encode_string(stream, "statvfs@openssh.com"sv));
    TRY(encode_string(stream, "2"sv));

    auto packet = TRY(stream.read_until_eof());

    TRY(write_packet(packet));
    return {};
}

ErrorOr<void> Server::handle_packet(FixedMemoryStream& stream)
{
    auto type = TRY(read_header(stream));

    switch (type) {
    case FXPMessageID::OPEN:
        return handle_open(stream);
    case FXPMessageID::OPENDIR:
        return handle_open_dir(stream);
    case FXPMessageID::READ:
        return handle_read(stream);
    case FXPMessageID::STAT:
        return handle_stat(stream, StatType::Normal);
    case FXPMessageID::LSTAT:
        return handle_stat(stream, StatType::LStat);
    case FXPMessageID::FSTAT:
        return handle_stat(stream, StatType::FStat);
    case FXPMessageID::WRITE:
        return handle_write(stream);
    case FXPMessageID::SETSTAT:
        return handle_setstat(stream, StatType::Normal);
    case FXPMessageID::FSETSTAT:
        return handle_setstat(stream, StatType::FStat);
    case FXPMessageID::CLOSE:
        return handle_close(stream);
    case FXPMessageID::READDIR:
        return handle_read_dir(stream);
    case FXPMessageID::MKDIR:
        return handle_mkdir(stream);
    case FXPMessageID::RMDIR:
        return handle_rmdir(stream);
    case FXPMessageID::REALPATH:
        return handle_real_path(stream);
    case FXPMessageID::READLINK:
        return handle_read_link(stream);
    case FXPMessageID::REMOVE:
        return handle_remove(stream);
    case FXPMessageID::RENAME:
        return handle_rename(stream);
    case FXPMessageID::SYMLINK:
        return handle_symlink(stream);
    case FXPMessageID::EXTENDED:
        return handle_extended(stream);
    default:
        dbgln_if(SSH_DEBUG, "Received packet with type: {}", to_underlying(type));
        return Error::from_string_literal("Unknown packet type");
    }
}

// 6.8 Retrieving File Attributes
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-6.8
ErrorOr<void> Server::handle_stat(FixedMemoryStream& stream, StatType type)
{
    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto path_or_handle = TRY(decode_string(stream));

    // "The server responds to this request with either SSH_FXP_ATTRS or SSH_FXP_STATUS."
    auto maybe_stat = [&] -> ErrorOr<struct stat> {
        switch (type) {
        case StatType::LStat:
            return Core::System::lstat(path_or_handle);
        case StatType::FStat: {
            auto fd = TRY(find_file(path_or_handle))->file()->fd();
            return Core::System::fstat(fd);
        }
        case StatType::Normal:
            return Core::System::stat(path_or_handle);
        }
        VERIFY_NOT_REACHED();
    }();

    if (maybe_stat.is_error()) {
        TRY(send_status_message(id, maybe_stat.error()));
        return {};
    }

    auto stat = maybe_stat.release_value();
    TRY(send_file_attribute_message(id, stat));
    return {};
}

// 7. Responses from the Server to the Client
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-7
ErrorOr<void> Server::send_file_attribute_message(u32 id, struct stat const& s)
{
    AllocatingMemoryStream stream;
    TRY(stream.write_value(FXPMessageID::ATTRS));
    TRY(stream.write_value<NetworkOrdered<u32>>(id));
    TRY(Attributes::from_stat(s).encode(stream));

    auto packet = TRY(stream.read_until_eof());
    TRY(write_packet(packet));
    return {};
}

// 6.9 Setting File Attributes
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-6.9
ErrorOr<void> Server::handle_setstat(FixedMemoryStream& stream, StatType type)
{
    VERIFY(type != StatType::LStat);

    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto path_or_handle = TRY(decode_string(stream));
    auto attr = TRY(Attributes::from_stream(stream));

    Optional<int> maybe_fd {};
    if (type == StatType::FStat)
        maybe_fd = TRY(find_file(path_or_handle))->file()->fd();

    auto maybe_error = [&] -> ErrorOr<void> {
        if (attr.size.has_value()) {
            if (type == StatType::FStat)
                TRY(Core::System::ftruncate(*maybe_fd, *attr.size));
            else
                TRY(Core::System::truncate(path_or_handle, *attr.size));
        }
        if (attr.uid.has_value() || attr.gid.has_value()) {
            if (type == StatType::FStat)
                TRY(Core::System::fchown(*maybe_fd, attr.uid.value_or(-1), attr.gid.value_or(-1)));
            else
                TRY(Core::System::chown(path_or_handle, attr.uid.value_or(-1), attr.gid.value_or(-1)));
        }
        if (attr.mode.has_value()) {
            if (type == StatType::FStat)
                TRY(Core::System::fchmod(*maybe_fd, *attr.mode));
            else
                TRY(Core::System::chmod(path_or_handle, *attr.mode));
        }
        if (attr.atim.has_value()) {
            VERIFY(attr.mtim.has_value());
            if (type == StatType::FStat)
                dbgln("FIXME: FSETSTAT should set atim/mtim"); // Serenity lacks futimens or equivalent.
            else
                TRY(Core::System::utime(path_or_handle, utimbuf { *attr.atim, *attr.mtim }));
        }
        return {};
    }();

    if (maybe_error.is_error())
        return send_status_message(id, maybe_error.error());

    TRY(send_status_message(id, FXStatus::OK));
    return {};
}

// 6.3 Opening, Creating, and Closing Files
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-6.3

enum class PFlag : u8 {
    None = 0, // This is AD-HOC.
    READ = 0x01,
    WRITE = 0x02,
    APPEND = 0x04,
    CREAT = 0x08,
    TRUNC = 0x10,
    EXCL = 0x20,
};

AK_ENUM_BITWISE_OPERATORS(PFlag)

struct CoreAndPosixFlags {
    Core::File::OpenMode open_mode {};
    int posix_flags {};
};

static ErrorOr<CoreAndPosixFlags> convert_pflags(PFlag& pflags)
{
    int open_flags {};
    Core::File::OpenMode open_mode {};
    auto consume = [](PFlag& flags, PFlag mask) {
        bool had_flag = has_flag(flags, mask);
        flags &= ~mask;
        return had_flag;
    };

    if (has_flag(pflags, PFlag::READ) && has_flag(pflags, PFlag::WRITE)) {
        open_flags |= O_RDWR;
        open_mode = Core::File::OpenMode::ReadWrite;
        consume(pflags, PFlag::READ);
        consume(pflags, PFlag::WRITE);
    } else if (consume(pflags, PFlag::WRITE)) {
        open_flags |= O_WRONLY;
        open_mode = Core::File::OpenMode::Write;
    } else if (consume(pflags, PFlag::READ)) {
        open_flags |= O_RDONLY;
        open_mode = Core::File::OpenMode::Read;
    }
    if (consume(pflags, PFlag::APPEND))
        open_flags |= O_APPEND;
    if (consume(pflags, PFlag::CREAT))
        open_flags |= O_CREAT;
    if (consume(pflags, PFlag::TRUNC))
        open_flags |= O_TRUNC;
    if (consume(pflags, PFlag::EXCL))
        open_flags |= O_EXCL;

    if (pflags != PFlag::None) {
        dbgln("Unsupported PFlag: {}", to_underlying(pflags));
        return Error::from_string_literal("Unsupported pflags");
    }

    return CoreAndPosixFlags { open_mode, open_flags };
}

ErrorOr<void> Server::handle_open(FixedMemoryStream& stream)
{
    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto filename = TRY(decode_string(stream));
    u32 raw_pflags = TRY(stream.read_value<NetworkOrdered<u32>>());
    PFlag pflags = static_cast<PFlag>(raw_pflags);
    auto attrs = TRY(Attributes::from_stream(stream));

    if (attrs.size.has_value() || attrs.uid.has_value() || attrs.gid.has_value()
        || attrs.atim.has_value() || attrs.mtim.has_value())
        return Error::from_string_literal("Unsupported file attribute");

    // SSH flags maps one-to-one to POSIX flags, so use that and call open
    // directly. This allows the SFTP server to be as transparent as possible.
    // We still need to map these flags to a  Core::File::OpenMode so we can
    // let Core::File adopt the fd later on (note that only read and write
    // matters when adopting).
    auto [open_mode, open_flags] = TRY(convert_pflags(pflags));

    auto maybe_fd = Core::System::open(StringView { filename.bytes() }, open_flags, attrs.mode.value_or(0644));

    // "The response to this message will be either SSH_FXP_HANDLE (if the
    //   operation is successful) or SSH_FXP_STATUS (if the operation fails)."
    if (maybe_fd.is_error()) {
        TRY(send_status_message(id, maybe_fd.error()));
        return {};
    }

    m_open_files.empend(TRY(Core::File::adopt_fd(maybe_fd.value(), open_mode)),
        Crypto::Hash::MD5::hash(filename));

    TRY(send_file_handle(id, m_open_files.last()));

    return {};
}

// 6.7 Scanning Directories
ErrorOr<void> Server::handle_open_dir(FixedMemoryStream& stream)
{
    // "The SSH_FXP_OPENDIR opens a directory for reading."
    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto path = TRY(decode_string(stream));

    auto maybe_error = [&] -> ErrorOr<void> {
        // "This will return an error if the path does not specify a directory or if
        // the directory is not readable."

        auto fd = TRY(Core::System::open(StringView { path.bytes() }, O_RDONLY));
        ArmedScopeGuard close_fd = [&] { close(fd); };
        auto* dir = TRY(Core::System::fdopendir(fd));

        m_open_files.empend(
            TRY(Core::File::adopt_fd(fd, Core::File::OpenMode::Read, Core::File::ShouldCloseFileDescriptor::No)),
            Crypto::Hash::MD5::hash(path),
            ByteString { path.bytes() },
            dir);
        close_fd.disarm();

        return {};
    }();

    // "The server will respond to this request with either a SSH_FXP_HANDLE or
    // a SSH_FXP_STATUS message."
    if (maybe_error.is_error()) {
        TRY(send_status_message(id, maybe_error.error()));
        return {};
    }

    TRY(send_file_handle(id, m_open_files.last()));
    return {};
}

namespace {

// 7. Responses from the Server to the Client
struct NameEntry {
    ByteString filename;
    ByteString longname;
    Attributes attrs;
};

ErrorOr<ByteBuffer> make_fxp_name_packet(u32 id, Vector<NameEntry>& entries)
{
    AllocatingMemoryStream stream;

    TRY(stream.write_value(FXPMessageID::NAME));
    TRY(stream.write_value<NetworkOrdered<u32>>(id));
    TRY(stream.write_value<NetworkOrdered<u32>>(entries.size()));
    for (auto const& entry : entries) {
        TRY(encode_string(stream, entry.filename));
        TRY(encode_string(stream, entry.longname));
        TRY(entry.attrs.encode(stream));
    }

    return TRY(stream.read_until_eof());
}

}

// 6.7 Scanning Directories
ErrorOr<void> Server::handle_read_dir(FixedMemoryStream& stream)
{
    // "Once the directory has been successfully opened, files (and
    // directories) contained in it can be listed using SSH_FXP_READDIR
    // requests."
    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto handle = TRY(decode_string(stream));

    auto file = TRY(find_file(handle));

    // "It is a protocol error to attempt to use an ordinary file handle returned by SSH_FXP_OPEN."
    if (!file->dir_entry() || file->path().is_empty())
        return Error::from_errno(ENOTDIR);

    // "One or more names may be returned at a time."
    Vector<NameEntry> files;
    static constexpr u32 TOTAL_RETURNED_ENTRIES = 20;
    for (u32 i = 0; i < TOTAL_RETURNED_ENTRIES; ++i) {
        auto* entry = readdir(file->dir_entry());

        if (!entry)
            break;

        auto realpath = ByteString::formatted("{}/{}", file->path(), entry->d_name);

        struct stat st {};
        auto maybe_stat = Core::System::lstat(realpath);
        if (!maybe_stat.is_error())
            st = maybe_stat.release_value();

        files.empend(NameEntry { .filename = ByteString { entry->d_name },
            .longname = ByteString {},
            .attrs = Attributes::from_stat(st) });
    }

    if (!files.is_empty()) {
        auto name_packet = TRY(make_fxp_name_packet(id, files));
        TRY(write_packet(name_packet));
    } else {
        // "[...] SSH_FX_EOF if there are no more files in the directory."
        TRY(send_status_message(id, FXStatus::FX_EOF));
    }

    return {};
}

// 6.6 Creating and Deleting Directories
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-6.6
ErrorOr<void> Server::handle_mkdir(FixedMemoryStream& stream)
{
    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto path = TRY(decode_string(stream));
    auto attributes = TRY(Attributes::from_stream(stream));

    if (attributes.size.has_value() || attributes.uid.has_value() || attributes.gid.has_value() || attributes.atim.has_value() || attributes.mtim.has_value()) {
        // FIXME: Handle these options.
        return Error::from_string_literal("Received mkdir request with attributes.");
    }

    if (auto maybe_error = Core::System::mkdir(path, attributes.mode.value_or(0755)); maybe_error.is_error())
        return send_status_message(id, maybe_error.release_error());
    return send_status_message(id, FXStatus::OK);
}

// 6.6 Creating and Deleting Directories
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-6.6
ErrorOr<void> Server::handle_rmdir(FixedMemoryStream& stream)
{
    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto path = TRY(decode_string(stream));

    if (auto maybe_error = Core::System::rmdir(path); maybe_error.is_error())
        return send_status_message(id, maybe_error.release_error());
    return send_status_message(id, FXStatus::OK);
}

ErrorOr<void> Server::read_path_and_reply_fxp_name(FixedMemoryStream& stream, Function<ErrorOr<ByteString>(StringView)> syscall)
{
    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto path = TRY(decode_string(stream));

    auto packet_or_error = [&] -> ErrorOr<ByteBuffer> {
        auto absolute_path = TRY(syscall(StringView { path }));

        // "The server will respond with a SSH_FXP_NAME packet containing
        // only one name and a dummy attributes value."
        Vector<NameEntry> entry;
        entry.empend(NameEntry {
            .filename = move(absolute_path),
            .longname = ByteString {},
            .attrs = {},
        });

        return make_fxp_name_packet(id, entry);
    }();

    if (packet_or_error.is_error()) {
        TRY(send_status_message(id, packet_or_error.release_error()));
        return {};
    }

    TRY(write_packet(packet_or_error.release_value()));

    return {};
}

// 6.10 Dealing with Symbolic links
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-6.10
ErrorOr<void> Server::handle_read_link(FixedMemoryStream& stream)
{
    return read_path_and_reply_fxp_name(stream, [](StringView path) { return FileSystem::read_link(path); });
}

// 6.11 Canonicalizing the Server-Side Path Name
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-6.11
ErrorOr<void> Server::handle_real_path(FixedMemoryStream& stream)
{
    return read_path_and_reply_fxp_name(stream, [](StringView path) { return FileSystem::real_path(path); });
}

// 6.5 Removing and Renaming Files
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-6.5
ErrorOr<void> Server::handle_remove(FixedMemoryStream& stream)
{
    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto path = TRY(decode_string(stream));

    if (auto maybe_error = Core::System::unlink(path); maybe_error.is_error())
        return send_status_message(id, maybe_error.release_error());
    return send_status_message(id, FXStatus::OK);
}

// 6.5 Removing and Renaming Files
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-6.5
ErrorOr<void> Server::handle_rename(FixedMemoryStream& stream)
{
    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto oldpath = TRY(decode_string(stream));
    auto newpath = TRY(decode_string(stream));

    auto maybe_error = [&] -> ErrorOr<void> {
        // "It is an error if there already exists a file
        //  with the name specified by newpath."
        if (FileSystem::exists(newpath))
            return Error::from_errno(EEXIST);
        TRY(Core::System::rename(oldpath, newpath));
        return {};
    }();

    if (maybe_error.is_error())
        return send_status_message(id, maybe_error.release_error());
    return send_status_message(id, FXStatus::OK);
}

// 6.10 Dealing with Symbolic links
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-6.10
ErrorOr<void> Server::handle_symlink(FixedMemoryStream& stream)
{
    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto spec_linkpath = TRY(decode_string(stream));
    auto spec_targetpath = TRY(decode_string(stream));

    // SHENANIGANS: Some implementations (e.g. OpenSSH) got the argument order wrong,
    //              to be compatible with them, we also invert the arguments.
    auto& targetpath = spec_linkpath;
    auto& linkpath = spec_targetpath;

    if (auto maybe_error = Core::System::symlink(targetpath, linkpath); maybe_error.is_error())
        return send_status_message(id, maybe_error.release_error());
    return send_status_message(id, FXStatus::OK);
}

// 7. Responses from the Server to the Client
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-7
ErrorOr<void> Server::send_file_handle(u32 id, File const& file)
{
    AllocatingMemoryStream stream;
    TRY(stream.write_value(FXPMessageID::HANDLE));
    TRY(stream.write_value<NetworkOrdered<u32>>(id));
    TRY(encode_string(stream, file.handle().bytes()));

    auto packet = TRY(stream.read_until_eof());
    TRY(write_packet(packet));
    return {};
}

ErrorOr<void> Server::handle_close(FixedMemoryStream& stream)
{
    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto handle = TRY(decode_string(stream));

    if (m_open_files.remove_first_matching([&](auto const& file) { return file.handle().bytes() == handle; }))
        return send_status_message(id, FXStatus::OK);

    return send_status_message(id, FXStatus::FAILURE);
}

ErrorOr<Server::File*> Server::find_file(ReadonlyBytes handle)
{
    auto maybe_file = m_open_files.first_matching([&](auto const& file) {
        return file.handle().bytes() == handle;
    });

    if (maybe_file.has_value())
        return &maybe_file.value();

    return Error::from_string_literal("Unable to find file for given handle");
}

// 6.4 Reading and Writing
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-6.4
ErrorOr<void> Server::handle_read(FixedMemoryStream& stream)
{
    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto handle = TRY(decode_string(stream));
    u64 offset = TRY(stream.read_value<NetworkOrdered<u64>>());
    u32 len = TRY(stream.read_value<NetworkOrdered<u32>>());

    auto& file = *TRY(find_file(handle));

    // "If an error occurs or EOF is encountered before reading any
    //   data, the server will respond with SSH_FXP_STATUS."
    ByteBuffer buffer;
    bool should_send_eof { false };
    auto operation_result = [&]() -> ErrorOr<void> {
        // FIXME: Ensure len is somewhat reasonable.
        TRY(buffer.try_resize(len));

        Optional<u64> last_read;
        u64 read {};
        while (!last_read.has_value() || last_read.value() != 0) {
            if (read == buffer.size())
                break;
            last_read = TRY(Core::System::pread(file.file()->fd(), buffer.bytes().slice(read), offset + read));
            read += *last_read;
        }

        if (last_read == 0u) {
            buffer.trim(read, false);
            if (buffer.size() == 0)
                should_send_eof = true;
        }

        return {};
    }();

    if (operation_result.is_error()) {
        TRY(send_status_message(id, operation_result.error()));
        return {};
    }

    if (should_send_eof)
        TRY(send_status_message(id, FXStatus::FX_EOF));
    else
        TRY(send_data(id, buffer));

    return {};
}

// 6.4 Reading and Writing
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-6.4
ErrorOr<void> Server::handle_write(FixedMemoryStream& stream)
{
    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto handle = TRY(decode_string(stream));
    u64 offset = TRY(stream.read_value<NetworkOrdered<u64>>());
    auto data = TRY(decode_string(stream));

    auto& file = *TRY(find_file(handle));

    u64 written = 0;
    while (written < data.size()) {
        written += TRY(Core::System::pwrite(file.file()->fd(), data.bytes().slice(written), offset + written));
    }

    TRY(send_status_message(id, FXStatus::OK));

    return {};
}

// 8. Vendor-Specific Extensions
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-8
ErrorOr<void> Server::handle_extended(FixedMemoryStream& stream)
{
    u32 id = TRY(stream.read_value<NetworkOrdered<u32>>());
    auto extended_request = TRY(decode_string(stream));
    auto request_view = StringView { extended_request };

    if (request_view == "statvfs@openssh.com"sv)
        return handle_extended_statvfs(stream, id);

    return send_status_message(id, FXStatus::FAILURE);
}

// 3.4. sftp: Extension requests "statvfs@openssh.com" and "fstatvfs@openssh.com"
// https://www.sftp.net/spec/openssh-sftp-extensions.txt
static ErrorOr<ByteBuffer> make_extended_reply_statvfs_packet(u32 id, struct statvfs const& st)
{
    AllocatingMemoryStream inner;
    TRY(inner.write_value(FXPMessageID::EXTENDED_REPLY));
    TRY(inner.write_value<NetworkOrdered<u32>>(id));
    TRY(inner.write_value<NetworkOrdered<u64>>(st.f_bsize));
    TRY(inner.write_value<NetworkOrdered<u64>>(st.f_frsize));
    TRY(inner.write_value<NetworkOrdered<u64>>(st.f_blocks));
    TRY(inner.write_value<NetworkOrdered<u64>>(st.f_bfree));
    TRY(inner.write_value<NetworkOrdered<u64>>(st.f_bavail));
    TRY(inner.write_value<NetworkOrdered<u64>>(st.f_files));
    TRY(inner.write_value<NetworkOrdered<u64>>(st.f_ffree));
    TRY(inner.write_value<NetworkOrdered<u64>>(st.f_favail));
    TRY(inner.write_value<NetworkOrdered<u64>>(st.f_fsid));
    // "#define SSH_FXE_STATVFS_ST_RDONLY	0x1	/* read-only */
    //  #define SSH_FXE_STATVFS_ST_NOSUID	0x2	/* no setuid */"
    u64 ssh_flag = (st.f_flag & ST_RDONLY ? 0x1u : 0u) | (st.f_flag & ST_NOSUID ? 0x2u : 0u);
    TRY(inner.write_value<NetworkOrdered<u64>>(ssh_flag));
    TRY(inner.write_value<NetworkOrdered<u64>>(st.f_namemax));

    return inner.read_until_eof();
}

// 3.4. sftp: Extension requests "statvfs@openssh.com" and "fstatvfs@openssh.com"
// https://www.sftp.net/spec/openssh-sftp-extensions.txt
ErrorOr<void> Server::handle_extended_statvfs(FixedMemoryStream& stream, u32 id)
{
    // "These requests correspond to the statvfs and fstatvfs POSIX system interfaces."
    auto path = TRY(decode_string(stream));

    auto result_or_error = Core::System::statvfs(path);

    if (result_or_error.is_error())
        return send_status_message(id, result_or_error.error());

    auto packet = TRY(make_extended_reply_statvfs_packet(id, result_or_error.value()));
    TRY(write_packet(packet));
    return {};
}

ErrorOr<void> Server::send_data(u32 id, ReadonlyBytes data)
{
    AllocatingMemoryStream stream;
    TRY(stream.write_value(FXPMessageID::DATA));
    TRY(stream.write_value<NetworkOrdered<u32>>(id));
    TRY(encode_string(stream, data));

    auto packet = TRY(stream.read_until_eof());
    TRY(write_packet(packet));
    return {};
}

// 7. Responses from the Server to the Client
// https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02#section-7

ErrorOr<void> Server::send_status_message(u32 id, FXStatus status)
{
    AllocatingMemoryStream stream;
    TRY(stream.write_value(FXPMessageID::STATUS));
    TRY(stream.write_value<NetworkOrdered<u32>>(id));
    TRY(stream.write_value<NetworkOrdered<u32>>(to_underlying(status)));

    // error message and language tag
    TRY(encode_string(stream, ""sv));
    TRY(encode_string(stream, ""sv));

    auto packet = TRY(stream.read_until_eof());
    TRY(write_packet(packet));
    return {};
}

ErrorOr<void> Server::send_status_message(u32 id, Error const& error)
{
    VERIFY(error.is_errno());
    if (error.code() == ENOENT)
        TRY(send_status_message(id, FXStatus::NO_SUCH_FILE));
    else if (error.code() == EACCES)
        TRY(send_status_message(id, FXStatus::PERMISSION_DENIED));
    else
        TRY(send_status_message(id, FXStatus::FAILURE));
    return {};
}

} // SSH::SFTP
