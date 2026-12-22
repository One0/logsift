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

add_executable(logsift src/main.cpp)

target_include_directories(logsift PRIVATE include)

if(MSVC)
    target_compile_options(logsift PRIVATE /W4 /WX)
else()
    target_compile_options(logsift PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
