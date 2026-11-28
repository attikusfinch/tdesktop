# This file is part of Telegram Desktop,
# the official desktop application for the Telegram messaging service.
#
# For license and copyright information please follow this link:
# https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

function(iv_grid_run)
    execute_process(COMMAND ${ARGV} WORKING_DIRECTORY "${IV_GRID_ROOT}" RESULT_VARIABLE result)
    if (NOT result STREQUAL "0")
        message(FATAL_ERROR "iv_table_grid command failed (${result}): ${ARGV}")
    endif()
endfunction()

file(MAKE_DIRECTORY "${IV_GRID_OUT}")
string(REPLACE "," ";" targets "${IV_GRID_TARGETS}")
string(REPLACE "|" ";" environment "${IV_GRID_ENVIRONMENT}")
set(profile debug)
set(profile_option)
if (NOT IV_GRID_DEBUG)
    set(profile release)
    set(profile_option --release)
endif()

set(std_options)
if (IV_GRID_BUILD_STD)
    list(APPEND environment RUSTC_BOOTSTRAP=1)
    set(std_options -Z build-std=std,panic_abort)
endif()

# Preserve the build's Rust flags while making the archive use the selected MSVC CRT.
set(crt_option)
if (IV_GRID_CRT)
    if (DEFINED ENV{CARGO_ENCODED_RUSTFLAGS})
        string(ASCII 31 separator)
        set(flags "$ENV{CARGO_ENCODED_RUSTFLAGS}")
        if (NOT flags STREQUAL "")
            string(APPEND flags "${separator}")
        endif()
        set(ENV{CARGO_ENCODED_RUSTFLAGS} "${flags}-C${separator}target-feature=${IV_GRID_CRT}")
    elseif (DEFINED ENV{RUSTFLAGS})
        set(ENV{RUSTFLAGS} "$ENV{RUSTFLAGS} -C target-feature=${IV_GRID_CRT}")
    else()
        set(crt_option --config "build.rustflags=['-C','target-feature=${IV_GRID_CRT}']")
    endif()
endif()

set(archives)
foreach (target IN LISTS targets)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env ${environment}
            "${IV_GRID_CARGO}" build --locked --lib
            --manifest-path "${IV_GRID_ROOT}/Cargo.toml"
            --target-dir "${IV_GRID_OUT}/cargo"
            --target "${target}" ${profile_option} ${std_options} ${crt_option}
        WORKING_DIRECTORY "${IV_GRID_ROOT}"
        RESULT_VARIABLE result
    )
    if (NOT result STREQUAL "0")
        if (IV_GRID_BUILD_STD)
            set(hint "Use the prepared Rust toolchain with rust-src, or install rust-src for the selected Cargo toolchain.")
        else()
            set(hint "Install the target standard library for the selected toolchain (rustup target add ${target}).")
        endif()
        message(FATAL_ERROR "Cargo failed for iv_table_grid (${target}, ${profile}). ${hint}")
    endif()
    list(APPEND archives "${IV_GRID_OUT}/cargo/${target}/${profile}/${IV_GRID_FILENAME}")
endforeach()

if (IV_GRID_LIPO)
    set(archive "${IV_GRID_OUT}/${IV_GRID_FILENAME}.new")
    iv_grid_run("${IV_GRID_LIPO}" -create ${archives} -output "${archive}")
else()
    list(GET archives 0 archive)
endif()

# Cargo tracks source/configuration changes and this avoids relinking unchanged consumers.
iv_grid_run("${CMAKE_COMMAND}" -E copy_if_different "${archive}" "${IV_GRID_OUT}/${IV_GRID_FILENAME}")
