# What the example job and tasks actually do, as plain C++. It must not link bg_task or
# shm_transport: the programs in examples/ connect this work to the framework.
add_library(robot_work STATIC
  src/keyboard.cpp
  src/parts_recorder.cpp
  src/production_line.cpp
  src/reference_file.cpp)
target_include_directories(robot_work PUBLIC include)

add_subdirectory(testing)
add_subdirectory(tests)
