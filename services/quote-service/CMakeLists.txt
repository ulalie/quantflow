cmake_minimum_required(VERSION 3.20)
project(quote_service VERSION 1.0.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../core ${CMAKE_BINARY_DIR}/core)

find_package(Protobuf REQUIRED)
find_package(gRPC CONFIG REQUIRED)
find_program(GRPC_CPP_PLUGIN grpc_cpp_plugin REQUIRED)

set(PROTO ${CMAKE_CURRENT_SOURCE_DIR}/../../schemas/quote.proto)
get_filename_component(PROTO_DIR ${PROTO} DIRECTORY)
set(GEN ${CMAKE_CURRENT_BINARY_DIR}/gen)
file(MAKE_DIRECTORY ${GEN})
set(GEN_SRCS ${GEN}/quote.pb.cc ${GEN}/quote.grpc.pb.cc)
set(GEN_HDRS ${GEN}/quote.pb.h  ${GEN}/quote.grpc.pb.h)

# protoc генерирует классы сообщений (--cpp_out) и заготовки сервиса (--grpc_out)
add_custom_command(
  OUTPUT ${GEN_SRCS} ${GEN_HDRS}
  COMMAND protobuf::protoc
  ARGS --proto_path=${PROTO_DIR} --cpp_out=${GEN} --grpc_out=${GEN}
       --plugin=protoc-gen-grpc=${GRPC_CPP_PLUGIN} ${PROTO}
  DEPENDS ${PROTO}
  COMMENT "Генерация кода gRPC из quote.proto")

add_library(quote_proto ${GEN_SRCS} ${GEN_HDRS})
target_include_directories(quote_proto PUBLIC ${GEN})
target_link_libraries(quote_proto PUBLIC gRPC::grpc++ protobuf::libprotobuf)

add_executable(quote-server server.cpp)
target_link_libraries(quote-server PRIVATE quote_proto quant_core)
add_executable(quote-client client.cpp)
target_link_libraries(quote-client PRIVATE quote_proto quant_core)
install(TARGETS quote-server quote-client RUNTIME DESTINATION bin)
