find_package(Threads REQUIRED)
add_executable(mc-var main.cpp)
target_link_libraries(mc-var PRIVATE Threads::Threads)
