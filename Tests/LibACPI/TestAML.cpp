/*
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/ByteReader.h>
#include <LibACPI/Interpreter.h>
#include <LibACPI/NameString.h>
#include <LibACPI/Object.h>
#include <LibCore/MappedFile.h>
#include <LibTest/Macros.h>
#include <LibTest/TestCase.h>

#ifdef AK_OS_SERENITY
#    define TEST_INPUT(x) ("/usr/Tests/LibACPI/test-inputs/" x)
#else
#    define TEST_INPUT(x) ("test-inputs/" x)
#endif

static ErrorOr<NonnullOwnPtr<ACPI::AML::Interpreter>> load_test_table(StringView name)
{
    auto file = TRY(Core::MappedFile::map(ByteString::formatted("{}{}", TEST_INPUT(""sv), name)));

    auto interpreter = TRY(ACPI::AML::Interpreter::create());
    TRY(interpreter->load(file->bytes()));
    return interpreter;
}

TEST_CASE(scope_and_name)
{
    auto interpreter = TRY_OR_FAIL(load_test_table("scope_and_name.aml"sv));

    auto num1 = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.NUM1"sv));
    EXPECT(num1.is<u64>());
    EXPECT_EQ(MUST(num1.release_as<u64>()), 0x1234ul);

    auto num2 = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.NUM2"sv));
    EXPECT(num2.is<u64>());
    EXPECT_EQ(MUST(num2.release_as<u64>()), 42ul);
}

TEST_CASE(data_objects_and_named_objects)
{
    auto interpreter = TRY_OR_FAIL(load_test_table("data_objects_and_named_objects.aml"sv));

    auto string = TRY_OR_FAIL(interpreter->evaluate("\\STR0"sv));
    EXPECT(string.is<ACPI::AML::String>());
    auto string_data = MUST(string.release_as<ACPI::AML::String>());
    EXPECT_EQ(StringView(string_data.buffer()), "hello"sv);

    auto buffer = TRY_OR_FAIL(interpreter->evaluate("\\BUF0"sv));
    EXPECT(buffer.is<ACPI::AML::Buffer>());
    auto buffer_data = MUST(buffer.release_as<ACPI::AML::Buffer>());
    EXPECT_EQ(buffer_data.buffer().size(), 8u);
    EXPECT_EQ(buffer_data.buffer()[0], 0x12u);
    EXPECT_EQ(buffer_data.buffer()[3], 0x78u);
    EXPECT_EQ(buffer_data.buffer()[4], 0u);

    auto package = TRY_OR_FAIL(interpreter->evaluate("\\PKG0"sv));
    EXPECT(package.is<ACPI::AML::Package>());
    auto package_data = MUST(package.release_as<ACPI::AML::Package>());
    EXPECT_EQ(package_data.package().size(), 4u);

    EXPECT(package_data.package()[0].is<u64>());
    EXPECT_EQ(MUST(package_data.package()[0].as<u64>()), 0ul);

    EXPECT(package_data.package()[1].is<u64>());
    EXPECT_EQ(MUST(package_data.package()[1].as<u64>()), 1ul);

    EXPECT(package_data.package()[2].is<u64>());
    EXPECT_EQ(MUST(package_data.package()[2].as<u64>()), 42ul);

    EXPECT(package_data.package()[3].is_empty());

    auto var_package = TRY_OR_FAIL(interpreter->evaluate("\\VPK1"sv));
    EXPECT(var_package.is<ACPI::AML::Package>());
    auto var_package_data = MUST(var_package.release_as<ACPI::AML::Package>());
    EXPECT_EQ(var_package_data.package().size(), 512u);

    EXPECT(var_package_data.package()[0].is<u64>());
    EXPECT_EQ(MUST(var_package_data.package()[0].as<u64>()), 0ul);

    EXPECT(var_package_data.package()[1].is<ACPI::AML::String>());
    auto var_package_string = MUST(var_package_data.package()[1].as_pointer<ACPI::AML::String>());
    EXPECT_EQ(StringView(StringView(var_package_string->buffer())), "hello"sv);

    EXPECT(var_package_data.package()[511].is_empty());

    auto device_value = TRY_OR_FAIL(interpreter->evaluate("\\DEV0.VAL0"sv));
    EXPECT_EQ(MUST(device_value.as<u64>()), 0x1234ul);

    auto processor_value = TRY_OR_FAIL(interpreter->evaluate("\\CPU0.VAL1"sv));
    EXPECT_EQ(MUST(processor_value.as<u64>()), 0x5678ul);
}

TEST_CASE(empty_field)
{
    auto interpreter = TRY_OR_FAIL(load_test_table("empty_field.aml"sv));
}

TEST_CASE(predefined_objects)
{
    auto interpreter = TRY_OR_FAIL(ACPI::AML::Interpreter::create());

    auto revision = TRY_OR_FAIL(interpreter->evaluate("\\_REV"sv));
    EXPECT_EQ(MUST(revision.as<u64>()), 2ul);

    auto os_name = TRY_OR_FAIL(interpreter->evaluate("\\_OS_"sv));
    EXPECT(os_name.is<ACPI::AML::String>());
    auto os_name_data = MUST(os_name.release_as<ACPI::AML::String>());
    EXPECT_EQ(StringView(os_name_data.buffer()), "Microsoft Windows NT"sv);
}

TEST_CASE(methods)
{
    auto interpreter = TRY_OR_FAIL(load_test_table("methods.aml"sv));

    Vector<ACPI::AML::Object> call_arguments;
    MUST(call_arguments.try_append(ACPI::AML::Object(u64(2))));
    MUST(call_arguments.try_append(ACPI::AML::Object(u64(3))));

    auto result = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.ADD2"sv, call_arguments));
    EXPECT_EQ(MUST(result.as<u64>()), 5ul);

    result = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.CALC"sv, call_arguments));
    EXPECT_EQ(MUST(result.as<u64>()), 15ul);
}

TEST_CASE(binary_operations)
{
    auto interpreter = TRY_OR_FAIL(load_test_table("binary_operations.aml"sv));

    auto const test_function = [&interpreter](StringView name, u64 lhs, u64 rhs, u64 expected) {
        Vector<ACPI::AML::Object> call_arguments;
        MUST(call_arguments.try_append(ACPI::AML::Object(u64(lhs))));
        MUST(call_arguments.try_append(ACPI::AML::Object(u64(rhs))));
        auto result = TRY_OR_FAIL(interpreter->evaluate(name, call_arguments));
        EXPECT_EQ(MUST(result.as<u64>()), expected);
    };

    test_function("\\TADD"sv, 2, 3, 5);
    test_function("\\TSUB"sv, 5, 3, 2);
    test_function("\\TMUL"sv, 2, 3, 6);
    test_function("\\TSHL"sv, 2, 3, 16);
    test_function("\\TSHR"sv, 16, 3, 2);
    test_function("\\TAND"sv, 0xF0F0, 0x0FF0, 0x00F0);
    test_function("\\TNAN"sv, 0xF0F0, 0x0FF0, 0xFFFFFF0F);
    test_function("\\TOR_"sv, 0xF0F0, 0x0FF0, 0xFFF0);
    test_function("\\TNOR"sv, 0xF0F0, 0x0FF0, 0xFFFF000F);
    test_function("\\TXOR"sv, 0xF0F0, 0x0FF0, 0xFF00);
}

TEST_CASE(empty_methods)
{
    auto interpreter = TRY_OR_FAIL(load_test_table("empty_method.aml"sv));

    auto result = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.EMPT"sv));
    EXPECT(result.is_empty());
}

TEST_CASE(method_call)
{
    auto interpreter = TRY_OR_FAIL(load_test_table("method_call.aml"sv));

    Vector<ACPI::AML::Object> arguments;
    MUST(arguments.try_append(ACPI::AML::Object(u64(1000))));
    MUST(arguments.try_append(ACPI::AML::Object(u64(337))));

    auto result = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.CALC"sv, arguments));
    EXPECT_EQ(MUST(result.as<u64>()), 1337ul);
}

TEST_CASE(if_else)
{
    auto interpreter = TRY_OR_FAIL(load_test_table("if_else.aml"sv));

    Vector<ACPI::AML::Object> arguments;
    MUST(arguments.try_append(ACPI::AML::Object(u64(1))));

    auto result = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.TIF1"sv, arguments));
    EXPECT_EQ(MUST(result.as<u64>()), 0x1ul);

    arguments.clear();
    MUST(arguments.try_append(ACPI::AML::Object(u64(2))));

    result = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.TIF1"sv, arguments));
    EXPECT_EQ(MUST(result.as<u64>()), 0x2ul);

    result = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.TIF2"sv, arguments));
    EXPECT_EQ(MUST(result.as<u64>()), 0x1ul);

    result = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.TIF3"sv, arguments));
    EXPECT_EQ(MUST(result.as<u64>()), 0x2ul);

    result = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.TIF4"sv, arguments));
    EXPECT_EQ(MUST(result.as<u64>()), 0x2ul);

    result = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.TIF5"sv, arguments));
    EXPECT_EQ(MUST(result.as<u64>()), 0x1ul);

    result = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.TIF6"sv, arguments));
    EXPECT_EQ(MUST(result.as<u64>()), 0x2ul);

    arguments.clear();
    MUST(arguments.try_append(ACPI::AML::Object(u64(1))));
    MUST(arguments.try_append(ACPI::AML::Object(u64(0))));

    result = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.TIF7"sv, arguments));
    EXPECT_EQ(MUST(result.as<u64>()), 0x1ul);
}

TEST_CASE(alias)
{
    auto interpreter = TRY_OR_FAIL(load_test_table("alias.aml"sv));

    auto result = TRY_OR_FAIL(interpreter->evaluate("\\_SB_.TST0"sv));
    EXPECT_EQ(MUST(result.as<u64>()), 0x1234ul);
}

TEST_CASE(event_and_thermal_zone)
{
    auto interpreter = TRY_OR_FAIL(load_test_table("event_and_thermal_zone.aml"sv));

    auto event_path = TRY_OR_FAIL(ACPI::AML::NameString::from_string_view("\\EVT0"sv));
    auto event = TRY_OR_FAIL(interpreter->find_node_in_root(event_path));
    EXPECT(event->type() == ACPI::AML::NodeType::Event);

    auto zone_path = TRY_OR_FAIL(ACPI::AML::NameString::from_string_view("\\THM0"sv));
    auto zone = TRY_OR_FAIL(interpreter->find_node_in_root(zone_path));
    EXPECT(zone->type() == ACPI::AML::NodeType::ThermalZone);

    auto nested_event = TRY_OR_FAIL(zone->find_child("EVT1"sv));
    EXPECT(nested_event->type() == ACPI::AML::NodeType::Event);

    auto nested_value = TRY_OR_FAIL(interpreter->evaluate("\\THM0.VAL0"sv));
    EXPECT_EQ(MUST(nested_value.as<u64>()), 0x1234ul);
    auto sibling_value = TRY_OR_FAIL(interpreter->evaluate("\\VAL1"sv));
    EXPECT_EQ(MUST(sibling_value.as<u64>()), 0x5678ul);
}

TEST_CASE(namestring_target)
{
    auto interpreter = TRY_OR_FAIL(load_test_table("namestring_target.aml"sv));

    Vector<ACPI::AML::Object> arguments;
    MUST(arguments.try_append(ACPI::AML::Object(u64(0x42))));
    auto result = TRY_OR_FAIL(interpreter->evaluate("\\TEST"sv, arguments));
    EXPECT_EQ(MUST(result.as<u64>()), 0x45ul);
}

TEST_CASE(conditional_reference)
{
    auto interpreter = TRY_OR_FAIL(load_test_table("conditional_reference.aml"sv));

    auto present = TRY_OR_FAIL(interpreter->evaluate("\\PRES"sv));
    EXPECT_EQ(MUST(present.as<u64>()), 1ul);

    auto referenced_value = TRY_OR_FAIL(interpreter->evaluate("\\PREF"sv));
    EXPECT_EQ(MUST(referenced_value.as<u64>()), 0x43ul);

    auto missing = TRY_OR_FAIL(interpreter->evaluate("\\MISS"sv));
    EXPECT_EQ(MUST(missing.as<u64>()), 0ul);

    auto unchanged = TRY_OR_FAIL(interpreter->evaluate("\\MPRV"sv));
    EXPECT_EQ(MUST(unchanged.as<u64>()), 0x55ul);
}

TEST_CASE(table_shorter_than_its_header_is_rejected)
{
    // A header's worth of length, but only eight bytes of table.
    Array<u8, 8> const table { 'D', 'S', 'D', 'T', sizeof(ACPI::Structures::SDTHeader), 0, 0, 0 };

    auto interpreter = TRY_OR_FAIL(ACPI::AML::Interpreter::create());
    EXPECT(interpreter->load(table).is_error());
}

TEST_CASE(table_longer_than_its_data_is_rejected)
{
    auto file = TRY_OR_FAIL(Core::MappedFile::map(TEST_INPUT("scope_and_name.aml"sv)));
    auto table = TRY_OR_FAIL(ByteBuffer::copy(file->bytes()));

    // Claim the table is a page longer than the data we actually have.
    ByteReader::store(table.data() + offsetof(ACPI::Structures::SDTHeader, length), static_cast<u32>(table.size() + 0x1000));

    auto interpreter = TRY_OR_FAIL(ACPI::AML::Interpreter::create());
    EXPECT(interpreter->load(table).is_error());
}
