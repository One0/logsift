cmake_minimum_required(VERSION 3.20)

project(logsift
    VERSION 0.1.0
    DESCRIPTION "Fast multithreaded log analyzer and secret masker CLI"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Threads REQUIRED)

add_library(logsift_core STATIC
    src/log_entry.cpp
    src/filter.cpp
    src/masker.cpp
    src/stats.cpp
    src/mapped_file.cpp
    src/processor.cpp
)
target_include_directories(logsift_core PUBLIC include)
target_link_libraries(logsift_core PUBLIC Threads::Threads)

if(MSVC)
    target_compile_options(logsift_core PRIVATE /W4 /WX)
else()
    target_compile_options(logsift_core PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_executable(logsift src/main.cpp)
target_link_libraries(logsift PRIVATE logsift_core)

if(MSVC)
    target_compile_options(logsift PRIVATE /W4 /WX)
else()
    target_compile_options(logsift PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

include(CTest)
if(BUILD_TESTING)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.15.2
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    add_executable(logsift_tests
        tests/log_entry_test.cpp
        tests/filter_test.cpp
        tests/masker_test.cpp
        tests/stats_test.cpp
        tests/processor_test.cpp
    )
    target_link_libraries(logsift_tests PRIVATE logsift_core GTest::gtest_main)

    if(MSVC)
        target_compile_options(logsift_tests PRIVATE /W4 /WX)
    else()
        target_compile_options(logsift_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()

    include(GoogleTest)
    gtest_discover_tests(logsift_tests)
endif()
