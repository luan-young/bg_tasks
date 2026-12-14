# The tasks under test, in a program of their own as a user's would be. The tests start it.
add_executable(bg_task_test_tasks test_tasks.cpp)
target_link_libraries(bg_task_test_tasks PRIVATE bg_tasks::task bg_tasks::warnings)

add_executable(bg_task_tests
  create_endpoint_test.cpp
  data_exchange_test.cpp
  failure_test.cpp
  health_test.cpp
  job_end_test.cpp
  lifecycle_test.cpp
  task_monitor_test.cpp)
target_link_libraries(bg_task_tests PRIVATE
  bg_tasks::job
  bg_tasks::testing
  bg_tasks::warnings
  GTest::gmock_main)
target_compile_definitions(bg_task_tests PRIVATE
  TEST_TASKS_PROGRAM="$<TARGET_FILE:bg_task_test_tasks>")
add_dependencies(bg_task_tests bg_task_test_tasks)
gtest_discover_tests(bg_task_tests PROPERTIES TIMEOUT 30)
