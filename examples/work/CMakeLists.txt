# What the example job and tasks actually do, as plain C++. It must not link bg_task or
# shm_transport: the programs in examples/ connect this work to the framework.
add_library(robot_work STATIC
  src/keyboard.cpp
  src/parts_recorder.cpp
  src/production_line.cpp
  src/reference_file.cpp)
target_include_directories(robot_work PUBLIC include)
target_compile_features(robot_work PUBLIC cxx_std_23)
target_link_libraries(robot_work PRIVATE bg_tasks::warnings)

if(BG_TASKS_BUILD_TESTS)
  add_subdirectory(testing)
  add_subdirectory(tests)
endif()
