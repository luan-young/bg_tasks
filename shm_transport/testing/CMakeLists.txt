# Fakes and mocks for code that uses shm_transport. Only test executables may link this.
add_library(shm_transport_testing INTERFACE)
add_library(bg_tasks::shm_transport_testing ALIAS shm_transport_testing)
target_include_directories(shm_transport_testing INTERFACE include)
target_link_libraries(shm_transport_testing INTERFACE bg_tasks::shm_transport)
