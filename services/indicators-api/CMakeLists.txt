cmake_minimum_required(VERSION 3.20)
project(indicators_api VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Библиотека quant_core подключается из корня проекта как подкаталог
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../core ${CMAKE_BINARY_DIR}/core)

find_package(Threads REQUIRED)
find_package(nlohmann_json REQUIRED)
# В Ubuntu cpp-httplib поставляется как разделяемая библиотека: подключаем через pkg-config
find_package(PkgConfig REQUIRED)
pkg_check_modules(HTTPLIB REQUIRED IMPORTED_TARGET cpp-httplib)

add_executable(indicators-api main.cpp)
target_link_libraries(indicators-api PRIVATE quant_core PkgConfig::HTTPLIB nlohmann_json::nlohmann_json Threads::Threads)
target_compile_options(indicators-api PRIVATE -Wall -Wextra)
install(TARGETS indicators-api RUNTIME DESTINATION bin)
