# Copyright (C) 2026 Xyragen
# Proprietary Software
# All Rights Reserved.
#
# Use of this software is permitted only as authorized
# under an applicable license agreement.
#
# Unauthorized copying, modification, or redistribution
# of the source code is prohibited.

cmake_minimum_required(VERSION 3.20)
project(xenzmil LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(xenzConfig src/config/config.cpp)
target_include_directories(xenzConfig PUBLIC src)
target_compile_options(xenzConfig PRIVATE -Wall -Wextra -Wpedantic)

include(CTest)
if(BUILD_TESTING)
    add_executable(configTest tests/configTest.cpp)
    target_link_libraries(configTest PRIVATE xenzConfig)
    target_compile_options(configTest PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME configTest COMMAND configTest)
endif()
