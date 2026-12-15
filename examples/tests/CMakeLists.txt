add_executable(examples_tests
  example_test.cpp
  keyboard_sensor_task_test.cpp
  parts_recorder_task_test.cpp
  sensor_statistics_task_test.cpp)
target_include_directories(examples_tests PRIVATE ..)
target_link_libraries(examples_tests PRIVATE
  bg_tasks::job
  bg_tasks::testing
  robot_work
  robot_work_testing
  bg_tasks::warnings
  GTest::gmock_main)
target_compile_definitions(examples_tests PRIVATE
  PROGRAM_DIRECTORY="$<TARGET_FILE_DIR:robot_job>"
  LAUNCHER="${CMAKE_CURRENT_SOURCE_DIR}/../run_example.sh"
  FROZEN_LAUNCHER="${CMAKE_CURRENT_SOURCE_DIR}/../run_frozen_example.sh")
add_dependencies(examples_tests robot_job sensor_statistics keyboard_sensor parts_recorder)
# The example programs use fixed channel names, so only one test may run at a time.
gtest_discover_tests(examples_tests PROPERTIES TIMEOUT 30 RESOURCE_LOCK robot_channels)
