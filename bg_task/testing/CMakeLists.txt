# Fakes and mocks for code that uses bg_task. Only test executables may link this.
add_library(bg_task_testing INTERFACE)
target_include_directories(bg_task_testing INTERFACE include)
target_link_libraries(bg_task_testing INTERFACE bg_task shm_transport_testing GTest::gmock)
