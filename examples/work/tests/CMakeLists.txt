add_executable(robot_work_tests
  keyboard_test.cpp
  moving_average_test.cpp
  parts_recorder_test.cpp
  production_line_test.cpp
  reference_file_test.cpp
  simulated_sensor_test.cpp)
target_link_libraries(robot_work_tests PRIVATE
  robot_work
  robot_work_testing
  bg_tasks::warnings
  GTest::gmock_main)
gtest_discover_tests(robot_work_tests PROPERTIES TIMEOUT 30)
