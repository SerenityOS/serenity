/*
 * Copyright (c) 2026, Lucas Chollet <lucas.chollet@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "Shared.h"
#include <AK/LexicalPath.h>
#include <LibCore/System.h>
#include <LibFileSystem/FileSystem.h>
#include <LibFileSystem/TempFile.h>
#include <LibSSH/DataTypes.h>
#include <LibSSH/SFTP/Peer.h>
#include <LibTest/TestCase.h>

namespace {

ErrorOr<ByteBuffer> make_request_packet(StringView path, SSH::SFTP::FXPMessageID id)
{
    AllocatingMemoryStream inner;
    TRY(inner.write_value(id));
    TRY(inner.write_value<NetworkOrdered<u32>>(42));
    TRY(SSH::encode_string(inner, path));
    auto payload = TRY(inner.read_until_eof());
    return make_packet_from_payload(payload);
}

ErrorOr<void> run_server_with_callback(auto callback, StringView input, SSH::SFTP::FXPMessageID id)
{
    auto server = make_initialized_server(move(callback));

    auto request = TRY(make_request_packet(input, id));
    return server_process_data(server, request);
}

ErrorOr<void> run_test(StringView input, StringView expected, Function<ErrorOr<ByteString>(StringView)> syscall, SSH::SFTP::FXPMessageID id)
{
    ByteBuffer handle;
    auto callback = [&](Message message) -> ErrorOr<void> {
        FixedMemoryStream stream { message.payload };

        EXPECT_EQ(message.type, SSH::SFTP::FXPMessageID::NAME);
        EXPECT_EQ(42u, TRY(stream.read_value<NetworkOrdered<u32>>()));
        EXPECT_EQ(1u, TRY(stream.read_value<NetworkOrdered<u32>>()));

        auto short_name = TRY(SSH::decode_string(stream));
        auto long_name = TRY(SSH::decode_string(stream));
        auto attribute = TRY(SSH::SFTP::Attributes::from_stream(stream));

        EXPECT_EQ(StringView { short_name }, expected);
        EXPECT_EQ(StringView { short_name }, TRY(syscall(input)));

        // FIXME: Test this when we start generating a proper value.
        EXPECT(long_name.is_empty());

        // attribute should be dummy.
        EXPECT_EQ(attribute, SSH::SFTP::Attributes {});

        return {};
    };

    return run_server_with_callback(move(callback), input, id);
}

ErrorOr<void> run_test_expecting_failure(StringView input, int error, Function<ErrorOr<ByteString>(StringView)> syscall, SSH::SFTP::FXPMessageID id)
{
    auto callback = [&](Message message) -> ErrorOr<void> {
        SSH::SFTP::FXStatus expected_status;
        switch (error) {
        case ENOENT:
            expected_status = SSH::SFTP::FXStatus::NO_SUCH_FILE;
            break;
        case EACCES:
            expected_status = SSH::SFTP::FXStatus::PERMISSION_DENIED;
            break;
        default:
            expected_status = SSH::SFTP::FXStatus::FAILURE;
        }

        TRY(check_status_message(message, expected_status));
        auto error_check = syscall(input);
        EXPECT_EQ(error_check.error().code(), error);
        return {};
    };

    return run_server_with_callback(move(callback), input, id);
}

ErrorOr<void> run_real_path_test(StringView input, StringView expected)
{
    return run_test(input, expected, [](StringView path) { return FileSystem::real_path(path); }, SSH::SFTP::FXPMessageID::REALPATH);
}

ErrorOr<void> run_real_path_test_expecting_failure(StringView input, int error)
{
    return run_test_expecting_failure(input, error, [](StringView path) { return FileSystem::real_path(path); }, SSH::SFTP::FXPMessageID::REALPATH);
}

ErrorOr<void> run_read_link_test(StringView input, StringView expected)
{
    return run_test(input, expected, [](StringView path) { return FileSystem::read_link(path); }, SSH::SFTP::FXPMessageID::READLINK);
}

ErrorOr<void> run_read_link_test_expecting_failure(StringView input, int error)
{
    return run_test_expecting_failure(input, error, [](StringView path) { return FileSystem::read_link(path); }, SSH::SFTP::FXPMessageID::READLINK);
}

ErrorOr<ByteBuffer> make_rename_packet(u32 id, StringView old_path, StringView new_path)
{
    AllocatingMemoryStream inner;
    TRY(inner.write_value(SSH::SFTP::FXPMessageID::RENAME));
    TRY(inner.write_value<NetworkOrdered<u32>>(id));
    TRY(SSH::encode_string(inner, old_path));
    TRY(SSH::encode_string(inner, new_path));
    auto payload = TRY(inner.read_until_eof());
    return make_packet_from_payload(payload);
}

ErrorOr<void> run_rename_test(StringView old_path, StringView new_path, Optional<SSH::SFTP::FXStatus> expected_status = {})
{
    if (!expected_status.has_value())
        EXPECT(FileSystem::exists(old_path));

    auto callback = [&](Message message) -> ErrorOr<void> {
        TRY(check_status_message(message, expected_status.value_or(SSH::SFTP::FXStatus::OK)));
        if (!expected_status.has_value()) {
            EXPECT(!FileSystem::exists(old_path));
            EXPECT(FileSystem::exists(new_path));
        }
        return {};
    };

    auto server = make_initialized_server(move(callback));

    auto request = TRY(make_rename_packet(42, old_path, new_path));
    return server_process_data(server, request);
}

ErrorOr<ByteBuffer> make_remove_packet(u32 id, StringView path)
{
    AllocatingMemoryStream inner;
    TRY(inner.write_value(SSH::SFTP::FXPMessageID::REMOVE));
    TRY(inner.write_value<NetworkOrdered<u32>>(id));
    TRY(SSH::encode_string(inner, path));
    auto payload = TRY(inner.read_until_eof());
    return make_packet_from_payload(payload);
}

ErrorOr<void> run_remove_test(StringView path, Optional<SSH::SFTP::FXStatus> expected_status = {})
{
    if (!expected_status.has_value())
        EXPECT(FileSystem::exists(path));

    auto callback = [&](Message message) -> ErrorOr<void> {
        TRY(check_status_message(message, expected_status.value_or(SSH::SFTP::FXStatus::OK)));
        if (!expected_status.has_value())
            EXPECT(!FileSystem::exists(path));
        return {};
    };

    auto server = make_initialized_server(move(callback));

    auto request = TRY(make_remove_packet(42, path));
    return server_process_data(server, request);
}

ErrorOr<ByteBuffer> make_symlink_packet(u32 id, StringView target_path, StringView link_path)
{
    AllocatingMemoryStream inner;
    TRY(inner.write_value(SSH::SFTP::FXPMessageID::SYMLINK));
    TRY(inner.write_value<NetworkOrdered<u32>>(id));
    TRY(SSH::encode_string(inner, target_path));
    TRY(SSH::encode_string(inner, link_path));
    auto payload = TRY(inner.read_until_eof());
    return make_packet_from_payload(payload);
}

ErrorOr<void> run_symlink_test(StringView target_path, StringView link_path, Optional<SSH::SFTP::FXStatus> expected_status = {})
{
    if (!expected_status.has_value()) {
        EXPECT(FileSystem::exists(target_path));
        EXPECT(!FileSystem::exists(link_path));
    }

    auto callback = [&](Message message) -> ErrorOr<void> {
        TRY(check_status_message(message, expected_status.value_or(SSH::SFTP::FXStatus::OK)));
        if (!expected_status.has_value()) {
            EXPECT(FileSystem::exists(link_path));
            EXPECT(FileSystem::is_link(link_path));
            EXPECT_EQ(TRY(FileSystem::read_link(link_path)), target_path);
        }
        return {};
    };

    auto server = make_initialized_server(move(callback));

    auto request = TRY(make_symlink_packet(42, target_path, link_path));
    return server_process_data(server, request);
}

ErrorOr<ByteBuffer> make_statvfs_packet(StringView path)
{
    AllocatingMemoryStream inner;
    TRY(inner.write_value(SSH::SFTP::FXPMessageID::EXTENDED));
    TRY(inner.write_value<NetworkOrdered<u32>>(42));
    TRY(SSH::encode_string(inner, "statvfs@openssh.com"sv));
    TRY(SSH::encode_string(inner, path));
    auto payload = TRY(inner.read_until_eof());
    return make_packet_from_payload(payload);
}

}

TEST_CASE(real_path)
{
    auto dir = TRY_OR_FAIL(FileSystem::TempFile::create_temp_directory());
    // /tmp itself is a symlink on macOS.
    auto absolute_dir_path = TRY_OR_FAIL(FileSystem::real_path(dir->path()));
    ByteString basename = LexicalPath { absolute_dir_path }.basename();
    TRY_OR_FAIL(Core::System::chdir("/tmp"sv));
    TRY_OR_FAIL(run_real_path_test(basename, absolute_dir_path));

    TRY_OR_FAIL(Core::System::chdir(dir->path()));
    TRY_OR_FAIL(run_real_path_test("."sv, absolute_dir_path));

    static constexpr StringView FILE_NAME = "test"sv;
    int fd = TRY_OR_FAIL(Core::System::open(FILE_NAME, O_WRONLY | O_CREAT | O_TRUNC));
    close(fd);

    TRY_OR_FAIL(run_real_path_test("test"sv, ByteString::formatted("{}/{}", absolute_dir_path, FILE_NAME)));

    TRY_OR_FAIL(run_real_path_test_expecting_failure("i_do_not_exist"sv, ENOENT));

    TRY_OR_FAIL(Core::System::mkdir("dir"sv, 0666));
    TRY_OR_FAIL(run_real_path_test_expecting_failure("dir/maybe_file"sv, EACCES));
}

TEST_CASE(read_link)
{
    auto dir = TRY_OR_FAIL(FileSystem::TempFile::create_temp_directory());
    TRY_OR_FAIL(Core::System::chdir(dir->path()));

    auto file = TRY_OR_FAIL(FileSystem::TempFile::create_temp_file());
    TRY_OR_FAIL(Core::System::symlink(file->path(), "link"sv));
    TRY_OR_FAIL(run_read_link_test("link"sv, file->path()));

    TRY_OR_FAIL(FileSystem::remove("link"sv, FileSystem::RecursionMode::Disallowed));

    auto dir2 = TRY_OR_FAIL(FileSystem::TempFile::create_temp_directory());
    TRY_OR_FAIL(Core::System::symlink(dir2->path(), "link"sv));
    TRY_OR_FAIL(run_read_link_test("link"sv, dir2->path()));

    TRY_OR_FAIL(run_read_link_test_expecting_failure("i_do_not_exist"sv, ENOENT));

    TRY_OR_FAIL(Core::System::mkdir("dir"sv, 0666));
    TRY_OR_FAIL(run_read_link_test_expecting_failure("dir/maybe_file"sv, EACCES));
}

TEST_CASE(rename)
{
    auto dir = TRY_OR_FAIL(FileSystem::TempFile::create_temp_directory());
    auto file1_path = ByteString::formatted("{}/file1"sv, dir->path());
    auto file2_path = ByteString::formatted("{}/file2"sv, dir->path());
    int fd = TRY_OR_FAIL(Core::System::open(file1_path, O_WRONLY | O_CREAT | O_TRUNC));
    close(fd);

    TRY_OR_FAIL(run_rename_test(file1_path, file2_path));
    TRY_OR_FAIL(run_rename_test(file1_path, file1_path, SSH::SFTP::FXStatus::NO_SUCH_FILE));

    // SFTP's RENAME fails if the destination exists.
    TRY_OR_FAIL(run_rename_test(file2_path, file2_path, SSH::SFTP::FXStatus::FAILURE));

    auto dir2 = TRY_OR_FAIL(FileSystem::TempFile::create_temp_directory());
    TRY_OR_FAIL(run_rename_test(dir->path(), ByteString::formatted("{}/dir"sv, dir2->path())));

    // Reverting the rename, TempFile is not confused when deleting trying to delete dir->path().
    TRY_OR_FAIL(run_rename_test(ByteString::formatted("{}/dir"sv, dir2->path()), dir->path()));
}

TEST_CASE(remove)
{
    auto dir = TRY_OR_FAIL(FileSystem::TempFile::create_temp_directory());
    auto file1_path = ByteString::formatted("{}/file1"sv, dir->path());
    int fd = TRY_OR_FAIL(Core::System::open(file1_path, O_WRONLY | O_CREAT | O_TRUNC));
    close(fd);

    TRY_OR_FAIL(run_remove_test(file1_path));
    TRY_OR_FAIL(run_remove_test(file1_path, SSH::SFTP::FXStatus::NO_SUCH_FILE));
}

TEST_CASE(symlink)
{
    auto dir = TRY_OR_FAIL(FileSystem::TempFile::create_temp_directory());
    auto file_path = ByteString::formatted("{}/file1"sv, dir->path());
    auto link_path = ByteString::formatted("{}/link"sv, dir->path());
    int fd = TRY_OR_FAIL(Core::System::open(file_path, O_WRONLY | O_CREAT | O_TRUNC));
    close(fd);

    TRY_OR_FAIL(run_symlink_test(file_path, link_path));
    TRY_OR_FAIL(run_symlink_test(file_path, link_path, SSH::SFTP::FXStatus::FAILURE));
}

TEST_CASE(extended_statvfs)
{
    {
        auto file = TRY_OR_FAIL(FileSystem::TempFile::create_temp_file());

        auto expected_stat = TRY_OR_FAIL(Core::System::statvfs(file->path()));
        auto compare_statvfs = [](struct statvfs const& expected, struct statvfs const& ssh_provided) {
            // Given that expected and ssh_provided are not made at the
            // exact same time, their content could be different.
            // We only test the most stable flags here.

            if (expected.f_bsize != ssh_provided.f_bsize)
                return false;
            if (expected.f_frsize != ssh_provided.f_frsize)
                return false;
            if (expected.f_fsid != ssh_provided.f_fsid)
                return false;
            if (expected.f_namemax != ssh_provided.f_namemax)
                return false;
            return true;
        };

        auto server = make_initialized_server([&](Message message) -> ErrorOr<void> {
            FixedMemoryStream stream { message.payload };

            EXPECT_EQ(message.type, SSH::SFTP::FXPMessageID::EXTENDED_REPLY);
            EXPECT_EQ(42u, TRY(stream.read_value<NetworkOrdered<u32>>()));

            struct statvfs stat {};
            stat.f_bsize = TRY(stream.read_value<NetworkOrdered<u64>>());
            stat.f_frsize = TRY(stream.read_value<NetworkOrdered<u64>>());
            stat.f_blocks = TRY(stream.read_value<NetworkOrdered<u64>>());
            stat.f_bfree = TRY(stream.read_value<NetworkOrdered<u64>>());
            stat.f_bavail = TRY(stream.read_value<NetworkOrdered<u64>>());
            stat.f_files = TRY(stream.read_value<NetworkOrdered<u64>>());
            stat.f_ffree = TRY(stream.read_value<NetworkOrdered<u64>>());
            stat.f_favail = TRY(stream.read_value<NetworkOrdered<u64>>());
            stat.f_fsid = TRY(stream.read_value<NetworkOrdered<u64>>());
            stat.f_flag = TRY(stream.read_value<NetworkOrdered<u64>>());
            stat.f_namemax = TRY(stream.read_value<NetworkOrdered<u64>>());

            EXPECT(compare_statvfs(expected_stat, stat));
            return {};
        });

        auto statvfs_packet = TRY_OR_FAIL(make_statvfs_packet(file->path()));
        TRY_OR_FAIL(server_process_data(server, statvfs_packet));
    }

    {
        auto server = make_initialized_server([](Message message) -> ErrorOr<void> {
            return check_status_message(message, SSH::SFTP::FXStatus::NO_SUCH_FILE);
        });

        auto statvfs_packet = TRY_OR_FAIL(make_statvfs_packet("/tmp/i_do_not_exist"sv));
        TRY_OR_FAIL(server_process_data(server, statvfs_packet));
    }
}
