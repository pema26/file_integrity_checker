cmake_minimum_required(VERSION 3.20)

string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef suffix)
file(REAL_PATH "${CMAKE_CURRENT_BINARY_DIR}" buildDirectory)
set(scratch "${buildDirectory}/cli-unicode-${suffix}")
if(EXISTS "${scratch}")
    message(FATAL_ERROR "Scratch directory already exists: ${scratch}")
endif()

set(source "${scratch}/資料 files")
set(input "${source}/資料.txt")
set(manifest "${scratch}/資料 baseline.manifest")
file(WRITE "${input}" "abc")

file(REAL_PATH "${scratch}" scratch)
cmake_path(IS_PREFIX buildDirectory "${scratch}" NORMALIZE scratchIsUnderBuild)
if(NOT scratchIsUnderBuild OR scratch STREQUAL buildDirectory)
    message(FATAL_ERROR "Scratch directory is outside the build directory: ${scratch}")
endif()

function(fail reason)
    file(REMOVE_RECURSE "${scratch}")
    message(FATAL_ERROR "${reason}")
endfunction()

function(check_command expectedOutput)
    execute_process(
        COMMAND "${CHECKER}" ${ARGN}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error
        ENCODING UTF-8
    )
    if(NOT result STREQUAL "0" OR NOT output MATCHES "${expectedOutput}" OR NOT error STREQUAL "")
        fail("Command failed (${result}) with arguments ${ARGN}\n${output}${error}")
    endif()
endfunction()

set(digest "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
check_command("SHA-256: ${digest}" "${input}")
check_command("資料[.]txt" --list "${source}")
check_command("Files recorded: 1" --snapshot "${source}" "${manifest}")
check_command("Files recorded: 1" --load-snapshot "${manifest}")
check_command("UNCHANGED.*資料[.]txt" --compare "${source}" "${manifest}")
set(cliManifest "${scratch}/資料 verify.manifest")
check_command("Files recorded: 1" snapshot "${source}" --manifest "${cliManifest}")
check_command("UNCHANGED.*資料[.]txt" verify "${source}" --manifest "${cliManifest}")

if(NOT EXISTS "${manifest}")
    fail("Manifest was not created at ${manifest}")
endif()
file(READ "${manifest}" contents)
set(expected "file-integrity-checker-manifest-v1\n${digest}\t%E8%B3%87%E6%96%99.txt\n")
if(NOT contents STREQUAL expected)
    fail("Unexpected manifest contents:\n${contents}")
endif()

file(REMOVE_RECURSE "${scratch}")
