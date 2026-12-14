cmake_minimum_required(VERSION 3.28)
project(bg_tasks
  VERSION 0.1.0
  DESCRIPTION "Background tasks beside a 1 kHz robot job, connected by wait-free shared memory"
  LANGUAGES CXX)

if(PROJECT_SOURCE_DIR STREQUAL PROJECT_BINARY_DIR)
  message(FATAL_ERROR "In-source builds are not supported: use a preset, e.g. cmake --preset release")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(BG_TASKS_BUILD_TESTS "Build the tests (downloads GoogleTest)" ${PROJECT_IS_TOP_LEVEL})
option(BG_TASKS_CLANG_TIDY "Run clang-tidy while compiling" OFF)

# Warnings for our own targets. Each compiled target links it PRIVATE, so they reach neither
# third-party code nor the consumers of a library.
add_library(bg_tasks_warnings INTERFACE)
add_library(bg_tasks::warnings ALIAS bg_tasks_warnings)
target_compile_options(bg_tasks_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)

if(BG_TASKS_BUILD_TESTS)
  include(FetchContent)
  set(INSTALL_GTEST OFF)
  FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    SYSTEM)
  FetchContent_MakeAvailable(googletest)

  enable_testing()
  include(GoogleTest)
endif()

# After GoogleTest, so that only our own code is checked.
if(BG_TASKS_CLANG_TIDY)
  find_program(CLANG_TIDY NAMES clang-tidy-19 clang-tidy REQUIRED)
  set(CMAKE_CXX_CLANG_TIDY ${CLANG_TIDY})
endif()

find_program(CLANG_FORMAT NAMES clang-format-19 clang-format)
if(CLANG_FORMAT)
  file(GLOB_RECURSE FORMAT_FILES CONFIGURE_DEPENDS
    shm_transport/*.[ch]pp bg_task/*.[ch]pp examples/*.[ch]pp)
  add_custom_target(format
    COMMAND ${CLANG_FORMAT} -i ${FORMAT_FILES}
    COMMENT "Formatting sources"
    VERBATIM)
  add_custom_target(format-check
    COMMAND ${CLANG_FORMAT} --dry-run --Werror ${FORMAT_FILES}
    COMMENT "Checking source formatting"
    VERBATIM)
endif()

add_subdirectory(shm_transport)
add_subdirectory(bg_task)
add_subdirectory(examples)
