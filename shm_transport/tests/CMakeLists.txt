add_executable(shm_transport_tests latest_test.cpp queue_test.cpp shared_memory_test.cpp)
target_link_libraries(shm_transport_tests PRIVATE
  bg_tasks::shm_transport
  bg_tasks::shm_transport_testing
  bg_tasks::warnings
  GTest::gmock_main)
gtest_discover_tests(shm_transport_tests PROPERTIES TIMEOUT 30)
