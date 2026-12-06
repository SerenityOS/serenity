/*
 * Copyright (c) 2026, Lucas Chollet <lucas.chollet@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <LibCore/System.h>
#include <LibFileSystem/TempFile.h>
#include <LibTest/TestCase.h>
#include <Tests/LibSSH/SFTP/Shared.h>

namespace {

ErrorOr<ByteBuffer> make_packet(SSH::SFTP::FXPMessageID type, u32 request_id, StringView path_or_handle)
{
    AllocatingMemoryStream inner;
    TRY(inner.write_value(type));
    TRY(inner.write_value(NetworkOrdered(request_id)));
    TRY(SSH::encode_string(inner, path_or_handle));

    auto payload = TRY(inner.read_until_eof());
    return make_packet_from_payload(payload);
}

ErrorOr<void> run_dir_test(StringView path, u32 expected_children)
{
    ByteString s { path };
    auto* dir = opendir(s.characters());

    Optional<ByteBuffer> handle;
    u32 request_id = get_random<u32>();
    bool received_eof = false;
    u32 received_entries = 0;
    auto callback = [&](Message message) -> ErrorOr<void> {
        FixedMemoryStream stream { message.payload };
        if (!handle.has_value()) {
            EXPECT_EQ(message.type, SSH::SFTP::FXPMessageID::HANDLE);
            EXPECT_EQ(request_id, TRY(stream.read_value<NetworkOrdered<u32>>()));

            handle = TRY(SSH::decode_string(stream));
            return {};
        }

        auto next_entry = [&] {
            errno = 0;
            auto res = readdir(dir);
            EXPECT(!errno);
            return res;
        };

        if (message.type == SSH::SFTP::FXPMessageID::STATUS) {
            auto entry = next_entry();
            EXPECT(!entry);
            received_eof = true;
            return check_status_message(message, SSH::SFTP::FXStatus::FX_EOF, request_id);
        }

        EXPECT_EQ(message.type, SSH::SFTP::FXPMessageID::NAME);
        EXPECT_EQ(request_id, TRY(stream.read_value<NetworkOrdered<u32>>()));
        auto count = TRY(stream.read_value<NetworkOrdered<u32>>());

        received_entries += count;
        for (u32 i = 0; i < count; ++i) {
            auto short_name = TRY(SSH::decode_string(stream));
            auto long_name = TRY(SSH::decode_string(stream));
            auto attribute = TRY(SSH::SFTP::Attributes::from_stream(stream));

            // FIXME: Test this when we start generating a proper value.
            EXPECT(long_name.is_empty());

            auto entry = next_entry();

            EXPECT_EQ(StringView(short_name), entry->d_name);
            auto st = TRY(Core::System::lstat(ByteString::formatted("{}/{}"sv, path, entry->d_name)));
            EXPECT_EQ(SSH::SFTP::Attributes::from_stat(st), attribute);
        }

        return {};
    };
    auto server = make_initialized_server(move(callback));

    auto open_packet = TRY(make_packet(SSH::SFTP::FXPMessageID::OPENDIR, request_id, path));
    TRY(server_process_data(server, open_packet));

    if (!handle.has_value())
        return Error::from_string_literal("The handle should have been received");

    while (!received_eof) {
        request_id++;
        auto read_packet = TRY(make_packet(SSH::SFTP::FXPMessageID::READDIR, request_id, *handle));
        TRY(server_process_data(server, read_packet));
    }

    // The server includes both '.' and '..' entries in directories.
    EXPECT_EQ(received_entries - 2, expected_children);

    closedir(dir);

    return {};
}

}

TEST_CASE(basic)
{
    auto temp_dir = TRY_OR_FAIL(FileSystem::TempFile::create_temp_directory());
    TRY_OR_FAIL(run_dir_test(temp_dir->path(), 0));

    for (u32 i = 0; i < 5; ++i) {
        auto path = ByteString::formatted("{}/child_{}", temp_dir->path(), i);
        int fd = TRY_OR_FAIL(Core::System::open(path, O_WRONLY | O_CREAT | O_TRUNC));
        EXPECT(!ftruncate(fd, 1024 * i));
        fchmod(fd, (S_IWGRP | S_IXGRP | S_IRWXO) >> i);
        close(fd);
    }

    TRY_OR_FAIL(run_dir_test(temp_dir->path(), 5));
}

TEST_CASE(report_failure)
{
    auto server = make_initialized_server([](Message message) -> ErrorOr<void> {
        return check_status_message(message, SSH::SFTP::FXStatus::NO_SUCH_FILE);
    });

    auto open_packet = TRY_OR_FAIL(make_packet(SSH::SFTP::FXPMessageID::OPENDIR, 42, "/tmp/i_do_not_exist"sv));
    TRY_OR_FAIL(server_process_data(server, open_packet));
}
