/*
 * Copyright (c) 2026, Lucas Chollet <lucas.chollet@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Vector.h>
#include <LibCore/File.h>
#include <LibCrypto/Hash/MD5.h>
#include <LibSSH/BehaviorControl.h>
#include <LibSSH/Forward.h>
#include <LibSSH/SFTP/Peer.h>
#include <dirent.h>
#include <sys/stat.h>

namespace SSH::SFTP {

class Server : public Peer {
public:
    Server(Function<ErrorOr<void>(ReadonlyBytes)> send_packet)
        : Peer(move(send_packet))
    {
    }

    Coroutine<ErrorOr<BehaviorControl>> handle_channel_data(Session&);
    void handle_channel_eof(Session const&);

    bool is_ready_to_be_closed() const { return m_is_ready_to_be_closed; }

private:
    enum class State : u8 {
        Constructed,
        Initialized,
    };

    class File {
        AK_MAKE_NONCOPYABLE(File);
        AK_MAKE_DEFAULT_MOVABLE(File);

    public:
        using Digest = Crypto::Hash::Digest<128>;

        File(NonnullOwnPtr<Core::File> file, Digest const& digest)
            : m_file(move(file))
            , m_handle(digest)
        {
        }

        File(NonnullOwnPtr<Core::File> file, Digest const& handle, ByteString path, DIR* dir)
            : m_file(move(file))
            , m_handle(handle)
            , m_path(path)
            , m_dir_entry(dir)
        {
        }

        NonnullOwnPtr<Core::File> const& file() const { return m_file; }
        Digest const& handle() const { return m_handle; }

        ByteString const& path() const { return m_path; }
        DIR* dir_entry() const { return m_dir_entry; }

        ~File()
        {
            if (m_dir_entry)
                closedir(m_dir_entry);
        }

    private:
        NonnullOwnPtr<Core::File> m_file;
        Digest m_handle;
        ByteString m_path {};
        DIR* m_dir_entry {};
    };

    ErrorOr<void> handle_init_message(FixedMemoryStream& stream);
    ErrorOr<void> send_version_message();

    ErrorOr<void> handle_packet(FixedMemoryStream& stream);

    enum class StatType : u8 {
        Normal,
        LStat,
        FStat,
    };
    ErrorOr<void> handle_stat(FixedMemoryStream& stream, StatType);
    ErrorOr<void> send_file_attribute_message(u32 id, struct ::stat const&);

    ErrorOr<void> handle_setstat(FixedMemoryStream&, StatType);

    ErrorOr<void> handle_open(FixedMemoryStream& stream);
    ErrorOr<void> handle_open_dir(FixedMemoryStream& stream);
    ErrorOr<void> send_file_handle(u32, File const&);

    ErrorOr<void> handle_close(FixedMemoryStream&);

    ErrorOr<void> handle_read(FixedMemoryStream& stream);
    ErrorOr<void> handle_write(FixedMemoryStream& stream);

    ErrorOr<void> handle_read_dir(FixedMemoryStream& stream);
    ErrorOr<void> handle_mkdir(FixedMemoryStream& stream);
    ErrorOr<void> handle_rmdir(FixedMemoryStream& stream);

    ErrorOr<void> read_path_and_reply_fxp_name(FixedMemoryStream& stream, Function<ErrorOr<ByteString>(StringView)>);
    ErrorOr<void> handle_real_path(FixedMemoryStream& stream);
    ErrorOr<void> handle_read_link(FixedMemoryStream& stream);

    ErrorOr<void> handle_remove(FixedMemoryStream& stream);
    ErrorOr<void> handle_rename(FixedMemoryStream& stream);
    ErrorOr<void> handle_symlink(FixedMemoryStream& stream);

    ErrorOr<void> handle_extended(FixedMemoryStream& stream);
    ErrorOr<void> handle_extended_statvfs(FixedMemoryStream& stream, u32 id);

    ErrorOr<void> send_data(u32, ReadonlyBytes);
    ErrorOr<void> send_status_message(u32, FXStatus);
    ErrorOr<void> send_status_message(u32 id, Error const&);

    ErrorOr<File*> find_file(ReadonlyBytes handle);

    State m_state { State::Constructed };

    Vector<File> m_open_files {};
    bool m_is_ready_to_be_closed { false };
};

} // SSH::SFTP
