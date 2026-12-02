cmake_minimum_required(VERSION 3.24)

project(DeadlockedCpp VERSION 1.4.1 LANGUAGES CXX)

option(DEADLOCKED_BUILD_TESTS "Build C++ core tests" ON)

add_library(deadlocked_shared
    src/shared.cpp
)
target_include_directories(deadlocked_shared PUBLIC include)
target_compile_features(deadlocked_shared PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(deadlocked_shared PRIVATE /W4 /permissive- /EHsc)
else()
    target_compile_options(deadlocked_shared PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(deadlocked_cpp src/main.cpp)
target_link_libraries(deadlocked_cpp PRIVATE deadlocked_shared)

if(DEADLOCKED_BUILD_TESTS)
    include(CTest)
    add_executable(deadlocked_shared_tests tests/shared_tests.cpp)
    target_link_libraries(deadlocked_shared_tests PRIVATE deadlocked_shared)
    add_test(NAME deadlocked_shared_tests COMMAND deadlocked_shared_tests)
endif()
