cmake_minimum_required(VERSION 3.24)

project(DeadlockedCpp VERSION 1.4.1 LANGUAGES CXX)

option(DEADLOCKED_BUILD_TESTS "Build C++ core tests" ON)
option(DEADLOCKED_READ_ONLY "Disable writes to another process" OFF)

add_library(deadlocked_shared
    src/shared.cpp
    src/math.cpp
    src/config.cpp
    src/app_preferences.cpp
)
target_include_directories(deadlocked_shared PUBLIC include)
target_compile_features(deadlocked_shared PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(deadlocked_shared PRIVATE /W4 /permissive- /EHsc)
else()
    target_compile_options(deadlocked_shared PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(WIN32)
    add_library(deadlocked_windows_platform
        src/windows_process.cpp
        src/windows_input.cpp
        src/schema.cpp
        src/offsets.cpp
        src/game.cpp
    )
    target_include_directories(deadlocked_windows_platform PUBLIC include)
    target_compile_features(deadlocked_windows_platform PUBLIC cxx_std_20)
    target_compile_definitions(deadlocked_windows_platform PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(deadlocked_windows_platform PUBLIC deadlocked_shared PRIVATE user32 kernel32)

    if(DEADLOCKED_READ_ONLY)
        target_compile_definitions(deadlocked_windows_platform PUBLIC DEADLOCKED_READ_ONLY)
    endif()

    if(MSVC)
        target_compile_options(deadlocked_windows_platform PRIVATE /W4 /permissive- /EHsc)
    else()
        target_compile_options(deadlocked_windows_platform PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_executable(deadlocked_desktop WIN32 src/windows_app.cpp)
    target_link_libraries(deadlocked_desktop PRIVATE deadlocked_shared deadlocked_windows_platform user32 gdi32 comdlg32 shell32)
    target_compile_features(deadlocked_desktop PRIVATE cxx_std_20)
    target_compile_definitions(deadlocked_desktop PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)

    if(MSVC)
        target_compile_options(deadlocked_desktop PRIVATE /W4 /permissive- /EHsc)
    endif()
endif()

add_executable(deadlocked_cpp src/main.cpp)
target_link_libraries(deadlocked_cpp PRIVATE deadlocked_shared)

if(WIN32)
    target_link_libraries(deadlocked_cpp PRIVATE deadlocked_windows_platform)
endif()

if(DEADLOCKED_BUILD_TESTS)
    include(CTest)
    add_executable(deadlocked_shared_tests tests/shared_tests.cpp)
    target_link_libraries(deadlocked_shared_tests PRIVATE deadlocked_shared)
    if(MSVC)
        target_compile_options(deadlocked_shared_tests PRIVATE /UNDEBUG)
    else()
        target_compile_options(deadlocked_shared_tests PRIVATE -UNDEBUG)
    endif()
    add_test(NAME deadlocked_shared_tests COMMAND deadlocked_shared_tests)
endif()
