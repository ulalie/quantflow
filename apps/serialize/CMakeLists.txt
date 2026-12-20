find_package(Protobuf REQUIRED)
find_package(nlohmann_json REQUIRED)

# Генерация tick.pb.h / tick.pb.cc из описания формата на этапе сборки
protobuf_generate_cpp(TICK_SRCS TICK_HDRS ${PROJECT_SOURCE_DIR}/schemas/tick.proto)

add_executable(serialize-bench main.cpp ${TICK_SRCS} ${TICK_HDRS})
target_include_directories(serialize-bench PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(serialize-bench PRIVATE quant_core protobuf::libprotobuf nlohmann_json::nlohmann_json)
