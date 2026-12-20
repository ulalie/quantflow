cmake_minimum_required(VERSION 3.20)
project(quant_security VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenSSL REQUIRED)            # libssl-dev: OpenSSL 3.x
find_package(nlohmann_json REQUIRED)

add_library(quant_security src/crypto.cpp src/jwt.cpp src/sigv4.cpp)
target_include_directories(quant_security PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(quant_security PUBLIC OpenSSL::Crypto nlohmann_json::nlohmann_json)
target_compile_options(quant_security PRIVATE -Wall -Wextra)

add_executable(sigv4-demo apps/sigv4_demo.cpp)
target_link_libraries(sigv4-demo PRIVATE quant_security)
add_executable(jwt-tool apps/jwt_tool.cpp)
target_link_libraries(jwt-tool PRIVATE quant_security)
add_executable(aes-gcm apps/aes_gcm.cpp)
target_link_libraries(aes-gcm PRIVATE quant_security)

enable_testing()
add_executable(test_security apps/test_security.cpp)
target_link_libraries(test_security PRIVATE quant_security)
add_test(NAME security_tests COMMAND test_security)
