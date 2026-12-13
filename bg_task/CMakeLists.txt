add_library(bg_task STATIC src/context.cpp src/run.cpp src/task_monitor.cpp)
target_include_directories(bg_task PUBLIC include)
target_link_libraries(bg_task PUBLIC shm_transport)

add_subdirectory(testing)
add_subdirectory(tests)
