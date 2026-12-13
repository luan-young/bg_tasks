add_library(shm_transport STATIC src/shared_memory.cpp)
target_include_directories(shm_transport PUBLIC include)

add_subdirectory(testing)
add_subdirectory(tests)
