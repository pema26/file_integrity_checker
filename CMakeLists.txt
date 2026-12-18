cmake_minimum_required(VERSION 3.20)

project(file_integrity_checker VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenSSL 3 REQUIRED COMPONENTS Crypto)

add_library(file_hasher STATIC src/FileHasher.cpp)
target_include_directories(file_hasher PUBLIC include)
target_link_libraries(file_hasher PRIVATE OpenSSL::Crypto)

add_library(file_scanner STATIC src/FileScanner.cpp)
target_include_directories(file_scanner PUBLIC include)

add_library(snapshot_manager STATIC src/SnapshotManager.cpp)
target_include_directories(snapshot_manager PUBLIC include)
target_link_libraries(snapshot_manager PRIVATE file_hasher file_scanner)

add_executable(file_integrity_checker src/main.cpp)
target_link_libraries(file_integrity_checker PRIVATE file_hasher file_scanner snapshot_manager)
target_compile_definitions(file_integrity_checker PRIVATE "FILE_INTEGRITY_CHECKER_VERSION=\"${PROJECT_VERSION}\"")
if(MINGW)
    target_link_options(file_integrity_checker PRIVATE -municode)
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(GTest CONFIG REQUIRED)
    add_executable(file_hasher_tests tests/FileHasherTests.cpp)
    target_link_libraries(file_hasher_tests PRIVATE file_hasher GTest::gtest_main)

    add_executable(file_scanner_tests tests/FileScannerTests.cpp)
    target_link_libraries(file_scanner_tests PRIVATE file_scanner GTest::gtest_main)

    add_executable(snapshot_manager_tests tests/SnapshotManagerTests.cpp)
    target_link_libraries(snapshot_manager_tests PRIVATE snapshot_manager GTest::gtest_main)

    include(GoogleTest)
    gtest_discover_tests(file_hasher_tests DISCOVERY_MODE PRE_TEST)
    gtest_discover_tests(file_scanner_tests DISCOVERY_MODE PRE_TEST)
    gtest_discover_tests(snapshot_manager_tests DISCOVERY_MODE PRE_TEST)

    add_test(NAME CliSnapshotAndVerify
        COMMAND ${CMAKE_COMMAND}
            "-DCHECKER=$<TARGET_FILE:file_integrity_checker>"
            "-DVERSION=${PROJECT_VERSION}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/CliSnapshotAndVerify.cmake")

    if(WIN32)
        add_test(NAME CliUnicodePaths
            COMMAND ${CMAKE_COMMAND}
                "-DCHECKER=$<TARGET_FILE:file_integrity_checker>"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/CliUnicodePaths.cmake")
    endif()
endif()
