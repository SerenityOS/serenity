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
