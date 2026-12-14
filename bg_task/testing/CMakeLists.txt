# Fakes and mocks for code that uses bg_task. Only test executables may link this.
add_library(bg_task_testing INTERFACE)
add_library(bg_tasks::testing ALIAS bg_task_testing)
target_include_directories(bg_task_testing INTERFACE include)
target_link_libraries(bg_task_testing INTERFACE bg_tasks::shm_transport_testing)
