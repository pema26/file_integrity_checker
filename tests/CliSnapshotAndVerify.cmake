cmake_minimum_required(VERSION 3.20)

string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef suffix)
file(REAL_PATH "${CMAKE_CURRENT_BINARY_DIR}" buildDirectory)
set(scratch "${buildDirectory}/cli-snapshot-${suffix}")
if(EXISTS "${scratch}")
    message(FATAL_ERROR "Scratch directory already exists: ${scratch}")
endif()
file(MAKE_DIRECTORY "${scratch}")
file(REAL_PATH "${scratch}" scratch)
cmake_path(IS_PREFIX buildDirectory "${scratch}" NORMALIZE scratchIsUnderBuild)
if(NOT scratchIsUnderBuild OR scratch STREQUAL buildDirectory)
    message(FATAL_ERROR "Scratch directory is outside the build directory: ${scratch}")
endif()

function(fail reason)
    file(REMOVE_RECURSE "${scratch}")
    message(FATAL_ERROR "${reason}")
endfunction()

function(check_command expectedCode expectedOutput expectedError)
    execute_process(
        COMMAND "${CHECKER}" ${ARGN}
        WORKING_DIRECTORY "${scratch}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error
        ENCODING UTF-8
    )
    string(REPLACE "\r\n" "\n" output "${output}")
    if(NOT result STREQUAL expectedCode OR NOT output MATCHES "${expectedOutput}" OR NOT error MATCHES "${expectedError}")
        fail("Unexpected result (${result}) for ${ARGN}\n${output}${error}")
    endif()
endfunction()

set(source "source files")
set(customManifest "${source}/custom baseline.manifest")
file(WRITE "${scratch}/${source}/a.txt" "old")
file(WRITE "${scratch}/${source}/b.txt" "old")
file(WRITE "${scratch}/${source}/c.txt" "old")

check_command(0 "^Usage:.*verify <directory>" "^$" --help)
string(REPLACE "." "[.]" versionPattern "${VERSION}")
check_command(0 "^file_integrity_checker ${versionPattern}\n$" "^$" --version)
check_command(1 "^$" "Error verifying snapshot:.*file_integrity_checker[.]manifest" verify "${source}")
check_command(0 "Files recorded: 3" "^$" snapshot "${source}")
if(NOT EXISTS "${scratch}/file_integrity_checker.manifest")
    fail("The default manifest was not created in the working directory")
endif()

set(unchangedSummary "Unchanged: 3\nModified: 0\nDeleted: 0\nNew: 0\nErrors: 0\n$")
check_command(0 "${unchangedSummary}" "^$" verify "${source}")
check_command(1 "^$" "manifest already exists" snapshot "${source}")
check_command(0 "Files recorded: 3" "^$" snapshot "${source}" --manifest "${customManifest}")
file(SHA256 "${scratch}/${customManifest}" baselineHash)
check_command(0 "${unchangedSummary}" "^$" verify "${source}" --manifest "${customManifest}")

file(WRITE "${scratch}/${source}/b.txt" "new")
file(REMOVE "${scratch}/${source}/c.txt")
file(WRITE "${scratch}/${source}/d.txt" "new")
string(CONCAT changedOutput
    "^\\[UNCHANGED\\] a[.]txt\n\\[MODIFIED\\] b[.]txt\n\\[DELETED\\] c[.]txt\n\\[NEW\\] d[.]txt\n\n"
    "Unchanged: 1\nModified: 1\nDeleted: 1\nNew: 1\nErrors: 0\n$")
check_command(3 "${changedOutput}" "^$" verify "${source}" --manifest "${customManifest}")
check_command(0 "\\[MODIFIED\\] b[.]txt" "^$" --compare "${source}" "${customManifest}")
file(SHA256 "${scratch}/${customManifest}" afterVerification)
if(NOT baselineHash STREQUAL afterVerification)
    fail("Verification changed the baseline manifest")
endif()

check_command(2 "^$" "^Usage:" verify)
check_command(2 "^$" "^Usage:" snapshot "${source}" --manifest)
check_command(2 "^$" "^Usage:" verify "${source}" --unknown path)
check_command(2 "^$" "^Usage:" --version unexpected)

file(REMOVE_RECURSE "${scratch}")
