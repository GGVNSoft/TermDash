cmake_minimum_required(VERSION 3.10)
project(TermDash VERSION 1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Включаем поддержку UTF-8 (ncursesw)
set(CURSES_NEED_WIDE TRUE)
find_package(Curses REQUIRED)
include_directories(${CURSES_INCLUDE_DIR})

add_executable(termdash
    src/main.cpp
    src/sysinfo.cpp
)

target_link_libraries(termdash ${CURSES_LIBRARIES})
target_compile_options(termdash PRIVATE -Wall -Wextra -O2)
