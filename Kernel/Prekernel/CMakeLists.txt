set(SOURCES
    ../../AK/StringBuilder.cpp
    ../../AK/StringUtils.cpp
    ../../AK/StringView.cpp
    ../../AK/Format.cpp
    UBSanitizer.cpp
    ../Library/MiniStdLib.cpp
    Assertions.cpp
    boot.S
    multiboot.S
    init.cpp
    DebugOutput.cpp
    kmalloc.cpp
    Runtime.cpp
    Random.cpp
    ../../Userland/Libraries/LibELF/Relocation.cpp
    )

# UBSAN handlers should not get sanitized themselves
set_source_files_properties(UBSanitizer.cpp PROPERTIES COMPILE_FLAGS "-fno-sanitize=undefined")

if ("${SERENITY_ARCH}" STREQUAL "x86_64")
    set(SOURCES
        ${SOURCES}
        ../Arch/x86_64/DebugOutput.cpp)
endif()

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -static")

add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/Kernel.o
    COMMAND ${CMAKE_OBJCOPY} -I binary -O ${KERNEL_ELF_OBJCOPY_TARGET} --rename-section .data=.Kernel_image --set-section-alignment .Kernel_image=4096 ${CMAKE_CURRENT_BINARY_DIR}/../Kernel Kernel.o
    VERBATIM
    DEPENDS Kernel
)

add_compile_definitions(PREKERNEL)

add_executable(Prekernel ${SOURCES} Kernel.o)
add_dependencies(Prekernel Kernel)
target_compile_options(Prekernel PRIVATE -no-pie -fno-pic -fno-threadsafe-statics)

target_link_options(Prekernel PRIVATE LINKER:-T ${CMAKE_CURRENT_SOURCE_DIR}/linker.ld -nostdlib LINKER:--no-pie)
set_target_properties(Prekernel PROPERTIES LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/linker.ld)

target_link_libraries(Prekernel PUBLIC GenericClangPlugin)
if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_libraries(Prekernel PRIVATE gcc)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang$")
    target_link_libraries(Prekernel PRIVATE clang_rt.builtins)
endif()

add_custom_command(
    TARGET Prekernel POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O elf32-i386 ${CMAKE_CURRENT_BINARY_DIR}/Prekernel ${CMAKE_CURRENT_BINARY_DIR}/../Kernel.multiboot
)

install(FILES "${CMAKE_CURRENT_BINARY_DIR}/../Kernel.multiboot" DESTINATION boot)

# Remove options which the Prekernel environment doesn't support.
get_target_property(PREKERNEL_TARGET_OPTIONS Prekernel COMPILE_OPTIONS)
list(REMOVE_ITEM PREKERNEL_TARGET_OPTIONS "-fsanitize-coverage=trace-pc")
list(REMOVE_ITEM PREKERNEL_TARGET_OPTIONS "-fsanitize=kernel-address")
set_target_properties(Prekernel PROPERTIES COMPILE_OPTIONS "${PREKERNEL_TARGET_OPTIONS}")

if (ENABLE_KERNEL_ADDRESS_SANITIZER)
    add_compile_definitions(KERNEL_ADDRESS_SANITIZER_ENABLED)
endif()
