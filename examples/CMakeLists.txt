add_subdirectory(work)

add_executable(robot_job robot_job.cpp)
target_link_libraries(robot_job PRIVATE bg_tasks::job robot_work bg_tasks::warnings)

add_executable(sensor_statistics sensor_statistics_task.cpp)
target_link_libraries(sensor_statistics PRIVATE bg_tasks::task robot_work bg_tasks::warnings)

add_executable(keyboard_sensor keyboard_sensor_task.cpp)
target_link_libraries(keyboard_sensor PRIVATE bg_tasks::task robot_work bg_tasks::warnings)

add_executable(parts_recorder parts_recorder_task.cpp)
target_link_libraries(parts_recorder PRIVATE bg_tasks::task robot_work bg_tasks::warnings)

if(BG_TASKS_BUILD_TESTS)
  add_subdirectory(tests)
endif()
