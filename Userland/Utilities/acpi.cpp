/*
 * Copyright (c) 2025, RatcheT2497 <ratchetnumbers@proton.me>
 * Copyright (c) 2026, Undefine <undefine@undefine.pl>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/MemoryStream.h>
#include <LibACPI/Interpreter.h>
#include <LibACPI/TableStream.h>
#include <LibCore/ArgsParser.h>
#include <LibCore/MappedFile.h>
#include <LibCore/System.h>
#include <LibFileSystem/FileSystem.h>
#include <LibLine/Editor.h>
#include <LibMain/Main.h>

ErrorOr<int> serenity_main(Main::Arguments arguments)
{
    Vector<StringView> input_files;

    Core::ArgsParser args_parser;
    args_parser.set_general_help("ACPI management utility.");
    args_parser.add_positional_argument(input_files, "Files containing AML table bytecode to load.", "input");
    args_parser.parse(arguments);

    if (input_files.is_empty())
        return Error::from_string_literal("Input file is required, use '-' to read from standard input");

    TRY(Core::System::pledge("stdio rpath"sv));

    for (auto input : input_files)
        TRY(Core::System::unveil(TRY(FileSystem::absolute_path(input)), "r"sv));
    TRY(Core::System::unveil(nullptr, nullptr));

    auto interpreter = TRY(ACPI::AML::Interpreter::create());
    for (auto input : input_files) {
        auto maybe_input_file = Core::MappedFile::map(input);
        if (maybe_input_file.is_error()) {
            warnln("Failed to open {}: {}", input, maybe_input_file.release_error());
            return 1;
        }

        auto input_file = maybe_input_file.release_value();
        TRY(interpreter->load(input_file->bytes()));
    }

    auto line_editor = Line::Editor::construct();
    for (;;) {
        auto result = line_editor->get_line("> ");
        if (result.is_error())
            exit(0);

        auto line = result.release_value();
        auto args = line.split_view(' ');

        if (args.size() == 0)
            continue;

        line_editor->add_to_history(line);

        auto command = args[0];

        if (command.is_one_of("h", "help")) {
            warnln("Commands:");
            warnln("- [q]uit: Quit this program");
            warnln("- [n]amespace: Print namespace");
            warnln("- [e]valuate <path> [arguments...]: Evaluate object or method at <path>");
        } else if (command.is_one_of("q", "quit")) {
            exit(0);
        } else if (command.is_one_of("n", "namespace")) {
            auto result = interpreter->print_namespace();
            if (result.is_error())
                warnln("Error while printing namespace: {}", result.release_error());
        } else if (command.is_one_of("e", "evaluate")) {
            if (args.size() < 2) {
                warnln("Usage: [e]valuate <path> [arguments...]");
                continue;
            }

            auto path = args[1];
            auto argument_count = args.size() - 2;

            bool argument_parsing_failed = false;

            Vector<ACPI::AML::Object> arguments;
            arguments.resize(argument_count);
            for (size_t i = 0; i < argument_count; i++) {
                auto raw_argument = args[i + 2];
                if (auto number = raw_argument.to_number<u64>(); number.has_value()) {
                    arguments[i] = ACPI::AML::Object { number.release_value() };
                } else {
                    // FIXME: Support parsing other argument types.
                    warnln("Unknown argument type: \"{}\"", raw_argument);
                    argument_parsing_failed = true;
                    break;
                }
            }

            if (argument_parsing_failed)
                continue;

            auto result = interpreter->evaluate(path, arguments);
            if (result.is_error())
                warnln("Error while evaluating \"{}\": {}", path, result.release_error());
            else
                warnln("Return value: {}", result.release_value());
        } else {
            warnln("Unknown command: \"{}\"", command);
        }
    }

    return 0;
}
