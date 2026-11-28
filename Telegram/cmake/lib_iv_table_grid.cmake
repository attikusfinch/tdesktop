# This file is part of Telegram Desktop,
# the official desktop application for the Telegram messaging service.
#
# For license and copyright information please follow this link:
# https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

set(iv_grid_root "${CMAKE_CURRENT_LIST_DIR}/../rust/desktop_algorithms")
if (NOT EXISTS "${iv_grid_root}/Cargo.toml" OR NOT EXISTS "${iv_grid_root}/Cargo.lock")
    message(FATAL_ERROR "Place the desktop_algorithms crate with its Cargo.toml and Cargo.lock in Telegram/rust/desktop_algorithms.")
endif()

if (WIN32 AND NOT DESKTOP_APP_USE_PACKAGED AND TARGET desktop-app::external_tdesktop_rust)
    # prepare.py includes the grid crate in the native archive. A second
    # staticlib would also carry the Rust runtime and cause duplicate symbols.
    add_library(iv_table_grid_rust INTERFACE)
    add_library(tdesktop::iv_table_grid_rust ALIAS iv_table_grid_rust)
    target_link_libraries(iv_table_grid_rust INTERFACE desktop-app::external_tdesktop_rust)
    return()
endif()

if (WIN32)
    set(iv_grid_toolchain "${CMAKE_SOURCE_DIR}/../ThirdParty/rust")
else()
    set(iv_grid_toolchain "${libs_loc}/../ThirdParty/rust")
endif()
find_program(TDESKTOP_CARGO cargo PATHS "${iv_grid_toolchain}/cargo/bin" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
find_program(TDESKTOP_CARGO cargo NO_CMAKE_FIND_ROOT_PATH)
if (NOT TDESKTOP_CARGO)
    message(FATAL_ERROR "iv_table_grid needs Cargo. Run Telegram/build/prepare/prepare.py, install Rust, or set TDESKTOP_CARGO to the host Cargo executable.")
endif()
get_filename_component(iv_grid_cargo_bin "${TDESKTOP_CARGO}" DIRECTORY)
file(REAL_PATH "${iv_grid_cargo_bin}" iv_grid_cargo_bin)
get_filename_component(iv_grid_prepared_bin "${iv_grid_toolchain}/cargo/bin" REALPATH)
set(iv_grid_environment)
if (iv_grid_cargo_bin STREQUAL iv_grid_prepared_bin)
    list(APPEND iv_grid_environment
        "CARGO_HOME=${iv_grid_toolchain}/cargo"
        "RUSTUP_HOME=${iv_grid_toolchain}/rustup")
endif()

set(iv_grid_build_std OFF)
set(iv_grid_crt)
set(iv_grid_lipo)
set(iv_grid_platform_libraries)
if (WIN32 AND MSVC)
    string(TOLOWER "${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}" iv_grid_arch)
    if (iv_grid_arch STREQUAL "arm64")
        set(iv_grid_arch aarch64)
    elseif (iv_grid_arch STREQUAL "x64")
        set(iv_grid_arch x86_64)
    elseif (iv_grid_arch STREQUAL "x86")
        set(iv_grid_arch i686)
    else()
        message(FATAL_ERROR "iv_table_grid supports MSVC x86, x64 and ARM64. Select one with the generator platform or MSVC toolchain environment (detected '${iv_grid_arch}').")
    endif()
    set(iv_grid_targets "${iv_grid_arch}-pc-windows-msvc")
    if (NOT iv_grid_arch STREQUAL "aarch64"
        AND (NOT DESKTOP_APP_USE_PACKAGED OR DESKTOP_APP_WIN7_PROBE))
        # Match the targets used by prepare.py for tdesktop_rust.
        set(iv_grid_targets "${iv_grid_arch}-win7-windows-msvc")
        list(APPEND iv_grid_platform_libraries advapi32)
        set(iv_grid_build_std ON)
    elseif (iv_grid_environment AND iv_grid_arch STREQUAL "aarch64")
        # prepare.py installs rust-src and can use an x64-hosted compiler.
        set(iv_grid_build_std ON)
    endif()
    set(iv_grid_filename desktop_algorithms.lib)
    list(APPEND iv_grid_platform_libraries kernel32 ntdll userenv ws2_32 dbghelp)
    set(iv_grid_runtime "${CMAKE_MSVC_RUNTIME_LIBRARY}")
    if (NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
        set(iv_grid_runtime "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
    endif()
    set(iv_grid_crt "$<IF:$<IN_LIST:$<GENEX_EVAL:${iv_grid_runtime}>,MultiThreadedDLL;MultiThreadedDebugDLL>,-crt-static,+crt-static>")
elseif (APPLE AND CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(iv_grid_archs "${CMAKE_OSX_ARCHITECTURES}")
    if (DESKTOP_APP_MAC_ARCH)
        set(iv_grid_archs "${DESKTOP_APP_MAC_ARCH}")
    elseif (NOT iv_grid_archs)
        if (CMAKE_CROSSCOMPILING OR CMAKE_CXX_COMPILER_TARGET)
            message(FATAL_ERROR "Set CMAKE_OSX_ARCHITECTURES to the macOS target architecture(s) for iv_table_grid.")
        endif()
        execute_process(COMMAND "${CMAKE_CXX_COMPILER}" -dumpmachine
            OUTPUT_VARIABLE iv_grid_machine OUTPUT_STRIP_TRAILING_WHITESPACE)
        string(REGEX REPLACE "-.*$" "" iv_grid_archs "${iv_grid_machine}")
    endif()
    set(iv_grid_targets)
    foreach (iv_grid_arch IN LISTS iv_grid_archs)
        if (iv_grid_arch MATCHES "^(arm64|aarch64)$")
            list(APPEND iv_grid_targets aarch64-apple-darwin)
        elseif (iv_grid_arch STREQUAL "x86_64")
            list(APPEND iv_grid_targets x86_64-apple-darwin)
        else()
            message(FATAL_ERROR "Unsupported macOS architecture '${iv_grid_arch}' for iv_table_grid. Set CMAKE_OSX_ARCHITECTURES to arm64, x86_64, or both.")
        endif()
    endforeach()
    if (NOT iv_grid_targets)
        message(FATAL_ERROR "Could not determine the macOS architecture for iv_table_grid. Set CMAKE_OSX_ARCHITECTURES.")
    endif()
    list(REMOVE_DUPLICATES iv_grid_targets)
    list(LENGTH iv_grid_targets iv_grid_slices)
    if (iv_grid_slices GREATER 1)
        set(iv_grid_lipo "${CMAKE_LIPO}")
        if (NOT iv_grid_lipo)
            find_program(iv_grid_lipo_program lipo NO_CMAKE_FIND_ROOT_PATH REQUIRED)
            set(iv_grid_lipo "${iv_grid_lipo_program}")
        endif()
    endif()
    set(iv_grid_filename libdesktop_algorithms.a)
    if (CMAKE_OSX_DEPLOYMENT_TARGET)
        list(APPEND iv_grid_environment "MACOSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}")
    endif()
    list(APPEND iv_grid_platform_libraries iconv resolv)
elseif (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(TDESKTOP_IV_GRID_LINUX_TARGET "" CACHE STRING "Rust target triple matching the Linux C++ toolchain's architecture and ABI")
    include(CheckCXXSymbolExists)
    check_cxx_symbol_exists(__GLIBC__ "features.h" iv_grid_glibc)
    if (NOT iv_grid_glibc)
        message(FATAL_ERROR "iv_table_grid requires GNU libc on Linux. Use a glibc-based C++ toolchain and sysroot.")
    endif()
    if (TDESKTOP_IV_GRID_LINUX_TARGET)
        set(iv_grid_targets "${TDESKTOP_IV_GRID_LINUX_TARGET}")
    else()
        string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" iv_grid_arch)
        if (CMAKE_CROSSCOMPILING OR CMAKE_CXX_COMPILER_TARGET)
            message(FATAL_ERROR "Set TDESKTOP_IV_GRID_LINUX_TARGET to the Rust target triple matching your Linux toolchain's architecture and libc.")
        elseif (iv_grid_arch MATCHES "^i[3-6]86$" AND CMAKE_SIZEOF_VOID_P EQUAL 4)
            set(iv_grid_targets i686-unknown-linux-gnu)
        elseif (iv_grid_arch MATCHES "^(x86_64|amd64)$" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
            set(iv_grid_targets x86_64-unknown-linux-gnu)
        elseif (iv_grid_arch MATCHES "^(aarch64|arm64)$" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
            set(iv_grid_targets aarch64-unknown-linux-gnu)
        else()
            message(FATAL_ERROR "Set TDESKTOP_IV_GRID_LINUX_TARGET to the Rust target triple matching Linux architecture '${iv_grid_arch}'.")
        endif()
    endif()
    if (NOT iv_grid_targets MATCHES "^[a-zA-Z0-9_]+(-[a-zA-Z0-9_]+)*-linux-gnu[a-zA-Z0-9_]*$")
        message(FATAL_ERROR "iv_table_grid requires a GNU libc Rust target on Linux. Set TDESKTOP_IV_GRID_LINUX_TARGET to a matching *-linux-gnu triple.")
    endif()
    set(iv_grid_filename libdesktop_algorithms.a)
    set(THREADS_PREFER_PTHREAD_FLAG ON)
    find_package(Threads REQUIRED)
    list(APPEND iv_grid_platform_libraries Threads::Threads ${CMAKE_DL_LIBS} gcc_s m rt util)
else()
    message(FATAL_ERROR "iv_table_grid supports Windows with the MSVC ABI, macOS, and GNU libc Linux.")
endif()

# Keep each CMake configuration separate, even when two use Cargo's release profile.
set(iv_grid_out "${CMAKE_CURRENT_BINARY_DIR}/iv_table_grid/$<CONFIG>")
string(REPLACE ";" "," iv_grid_target_arg "${iv_grid_targets}")
string(REPLACE ";" "|" iv_grid_environment_arg "${iv_grid_environment}")
add_custom_target(iv_table_grid_rust_build
    COMMAND "${CMAKE_COMMAND}"
        "-DIV_GRID_CARGO=${TDESKTOP_CARGO}"
        "-DIV_GRID_ROOT=${iv_grid_root}"
        "-DIV_GRID_OUT=${iv_grid_out}"
        "-DIV_GRID_FILENAME=${iv_grid_filename}"
        "-DIV_GRID_TARGETS=${iv_grid_target_arg}"
        "-DIV_GRID_ENVIRONMENT=${iv_grid_environment_arg}"
        "-DIV_GRID_CRT=${iv_grid_crt}"
        "-DIV_GRID_BUILD_STD=${iv_grid_build_std}"
        "-DIV_GRID_LIPO=${iv_grid_lipo}"
        "-DIV_GRID_DEBUG=$<CONFIG:Debug>"
        -P "${CMAKE_CURRENT_LIST_DIR}/build_iv_table_grid.cmake"
    BYPRODUCTS "${iv_grid_out}/${iv_grid_filename}"
    COMMENT "Building desktop_algorithms with Cargo"
    VERBATIM
)
set_target_properties(iv_table_grid_rust_build PROPERTIES FOLDER "(external)")

add_library(iv_table_grid_rust INTERFACE)
add_library(tdesktop::iv_table_grid_rust ALIAS iv_table_grid_rust)
add_dependencies(iv_table_grid_rust iv_table_grid_rust_build)
target_link_libraries(iv_table_grid_rust INTERFACE
    "${iv_grid_out}/${iv_grid_filename}"
    ${iv_grid_platform_libraries}
)
