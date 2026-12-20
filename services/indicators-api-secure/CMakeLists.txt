cmake_minimum_required(VERSION 3.20)
project(indicators_api_secure VERSION 2.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../core ${CMAKE_BINARY_DIR}/core)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../security ${CMAKE_BINARY_DIR}/security)

find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(HTTPLIB REQUIRED IMPORTED_TARGET cpp-httplib)

add_executable(indicators-api main.cpp)
target_link_libraries(indicators-api PRIVATE quant_core quant_security PkgConfig::HTTPLIB Threads::Threads)
target_compile_options(indicators-api PRIVATE -Wall -Wextra)
