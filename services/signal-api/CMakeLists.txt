cmake_minimum_required(VERSION 3.20)
project(signal_api VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Библиотека quant_core подключается из корня проекта как подкаталог
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../core ${CMAKE_BINARY_DIR}/core)

find_package(Threads REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(HTTPLIB REQUIRED IMPORTED_TARGET cpp-httplib)

add_executable(signal-api main.cpp)
target_link_libraries(signal-api PRIVATE quant_core PkgConfig::HTTPLIB nlohmann_json::nlohmann_json Threads::Threads)
target_compile_options(signal-api PRIVATE -Wall -Wextra)
install(TARGETS signal-api RUNTIME DESTINATION bin)
