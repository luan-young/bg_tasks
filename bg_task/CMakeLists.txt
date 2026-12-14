# Three libraries, so that each program sees only its own side. All keep their headers under
# bg_task/ and their code in namespace bg_task.

# What the job and its tasks share: channel names and the task's health.
add_library(bg_task_common INTERFACE)
add_library(bg_tasks::common ALIAS bg_task_common)
target_include_directories(bg_task_common INTERFACE common/include)
target_link_libraries(bg_task_common INTERFACE bg_tasks::shm_transport)

# For the job: creating channels and watching tasks. Nothing here blocks in the cycle.
add_library(bg_task_job STATIC job/src/task_monitor.cpp)
add_library(bg_tasks::job ALIAS bg_task_job)
target_include_directories(bg_task_job PUBLIC job/include)
target_link_libraries(bg_task_job
  PUBLIC bg_tasks::common
  PRIVATE bg_tasks::warnings)

# For a task's program: the Task interface and the loop that runs it.
add_library(bg_task_task STATIC task/src/context.cpp task/src/run.cpp)
add_library(bg_tasks::task ALIAS bg_task_task)
target_include_directories(bg_task_task PUBLIC task/include)
target_link_libraries(bg_task_task
  PUBLIC bg_tasks::common
  PRIVATE bg_tasks::warnings)

if(BG_TASKS_BUILD_TESTS)
  add_subdirectory(testing)
  add_subdirectory(tests)
endif()
