# Test helpers for the example work and the programs that use it. Only test executables may link
# this.
add_library(robot_work_testing INTERFACE)
target_include_directories(robot_work_testing INTERFACE include)
target_link_libraries(robot_work_testing INTERFACE GTest::gtest)
