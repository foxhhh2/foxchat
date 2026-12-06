cmake_minimum_required(VERSION 4.0.0)
project(ChatServer2)
set(CMAKE_CXX_STANDARD 20)

set(CMAKE_PREFIX_PATH /home/fox/code/cppsoft/grpc)
find_package(protobuf CONFIG REQUIRED)
find_package(gRPC CONFIG REQUIRED)

include_directories(./)

file(GLOB LIB_SRC ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.cc)
list(REMOVE_ITEM LIB_SRC ${CMAKE_CURRENT_SOURCE_DIR}/ChatServer2.cpp)

set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/lib)
add_library(chat_server2 SHARED ${LIB_SRC})
target_link_libraries(chat_server2
    gRPC::grpc++_unsecure
    gRPC::grpc_unsecure
    jsoncpp
    mysqlcppconn
    redis++
    hiredis
)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/bin)
add_executable(ChatServer2 ChatServer2.cpp)
target_link_libraries(ChatServer2 chat_server2)
