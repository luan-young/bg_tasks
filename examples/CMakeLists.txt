add_subdirectory(work)

add_executable(robot_job robot_job.cpp)
target_link_libraries(robot_job PRIVATE bg_task_job robot_work)

add_executable(sensor_statistics sensor_statistics_task.cpp)
target_link_libraries(sensor_statistics PRIVATE bg_task_task robot_work)

add_executable(keyboard_sensor keyboard_sensor_task.cpp)
target_link_libraries(keyboard_sensor PRIVATE bg_task_task robot_work)

add_executable(parts_recorder parts_recorder_task.cpp)
target_link_libraries(parts_recorder PRIVATE bg_task_task robot_work)

add_subdirectory(tests)
