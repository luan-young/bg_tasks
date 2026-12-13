cmake_minimum_required(VERSION 3.28)
project(bg_tasks LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)
set(INSTALL_GTEST OFF)
FetchContent_Declare(googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz
  URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
  SYSTEM)
FetchContent_MakeAvailable(googletest)

enable_testing()
include(GoogleTest)

# After googletest, so it only applies to our own targets.
add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -Wconversion)

option(BG_TASKS_CLANG_TIDY "Run clang-tidy while compiling" OFF)
if(BG_TASKS_CLANG_TIDY)
  find_program(CLANG_TIDY NAMES clang-tidy clang-tidy-18 REQUIRED)
  set(CMAKE_CXX_CLANG_TIDY ${CLANG_TIDY})
endif()

find_program(CLANG_FORMAT NAMES clang-format clang-format-18)
if(CLANG_FORMAT)
  file(GLOB_RECURSE FORMAT_FILES CONFIGURE_DEPENDS
    shm_transport/*.[ch]pp bg_task/*.[ch]pp examples/*.[ch]pp)
  add_custom_target(format COMMAND ${CLANG_FORMAT} -i ${FORMAT_FILES})
  add_custom_target(format-check COMMAND ${CLANG_FORMAT} --dry-run --Werror ${FORMAT_FILES})
endif()

add_subdirectory(shm_transport)
add_subdirectory(bg_task)
add_subdirectory(examples)
