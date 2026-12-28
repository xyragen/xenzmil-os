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

find_path(LIBYAML_INCLUDE_DIR yaml.h REQUIRED)
find_library(LIBYAML_LIBRARY NAMES yaml REQUIRED)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(xenzConfig src/config/config.cpp)
target_include_directories(xenzConfig PUBLIC src)
target_compile_options(xenzConfig PRIVATE -Wall -Wextra -Wpedantic)

add_library(xenzPackagePatch src/pkg/packagePatch.cpp)
target_include_directories(xenzPackagePatch PUBLIC src)
target_compile_options(xenzPackagePatch PRIVATE -Wall -Wextra -Wpedantic)

add_library(xenzPackageConfig src/pkg/packageConfig.cpp)
target_include_directories(xenzPackageConfig PUBLIC src PRIVATE ${LIBYAML_INCLUDE_DIR})
target_link_libraries(xenzPackageConfig PUBLIC ${LIBYAML_LIBRARY})
target_compile_options(xenzPackageConfig PRIVATE -Wall -Wextra -Wpedantic)

add_library(xenzIndex src/index/packageIndex.cpp)
target_include_directories(xenzIndex PUBLIC src PRIVATE ${LIBYAML_INCLUDE_DIR})
target_link_libraries(xenzIndex PUBLIC ${LIBYAML_LIBRARY})
target_compile_options(xenzIndex PRIVATE -Wall -Wextra -Wpedantic)

add_library(xenzCli src/cli/cli.cpp)
target_include_directories(xenzCli PUBLIC src)
target_link_libraries(xenzCli PUBLIC xenzConfig xenzIndex)
target_compile_options(xenzCli PRIVATE -Wall -Wextra -Wpedantic)

add_library(xenzRepoSync src/repo/sync.cpp)
target_include_directories(xenzRepoSync PUBLIC src)
target_link_libraries(xenzRepoSync PUBLIC xenzConfig)
target_compile_options(xenzRepoSync PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(xenzCli PUBLIC xenzRepoSync)

add_executable(xenz src/cli/main.cpp)
target_link_libraries(xenz PRIVATE xenzCli)
target_compile_options(xenz PRIVATE -Wall -Wextra -Wpedantic)

include(CTest)
if(BUILD_TESTING)
    add_executable(configTest tests/configTest.cpp)
    target_link_libraries(configTest PRIVATE xenzConfig)
    target_compile_options(configTest PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME configTest COMMAND configTest)

    add_executable(packageConfigTest tests/packageConfigTest.cpp)
    target_link_libraries(packageConfigTest PRIVATE xenzPackageConfig)
    target_compile_options(packageConfigTest PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME packageConfigTest COMMAND packageConfigTest)

    add_executable(packageIndexTest tests/packageIndexTest.cpp)
    target_link_libraries(packageIndexTest PRIVATE xenzIndex)
    target_compile_options(packageIndexTest PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME packageIndexTest COMMAND packageIndexTest)

    add_executable(cliTest tests/cliTest.cpp)
    target_link_libraries(cliTest PRIVATE xenzCli)
    target_compile_options(cliTest PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME cliTest COMMAND cliTest)

    add_executable(repoSyncTest tests/repoSyncTest.cpp)
    target_link_libraries(repoSyncTest PRIVATE xenzRepoSync)
    target_compile_options(repoSyncTest PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME repoSyncTest COMMAND repoSyncTest)

    set(PACKAGEPATCH_EXECUTABLE "${CMAKE_SOURCE_DIR}/../pakpatch/bin/packagepatch")
    if(EXISTS "${PACKAGEPATCH_EXECUTABLE}")
        add_executable(packagePatchApplyTest tests/packagePatchApplyTest.cpp)
        target_link_libraries(packagePatchApplyTest PRIVATE xenzPackagePatch)
        target_compile_options(packagePatchApplyTest PRIVATE -Wall -Wextra -Wpedantic)
        add_test(NAME packagePatchApplyTest
                 COMMAND packagePatchApplyTest "${PACKAGEPATCH_EXECUTABLE}")
    endif()
endif()
