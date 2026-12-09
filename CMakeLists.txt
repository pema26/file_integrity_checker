cmake_minimum_required(VERSION 3.20)

project(file_integrity_checker LANGUAGES CXX)

add_executable(file_integrity_checker src/main.cpp)
set_target_properties(file_integrity_checker PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
)
