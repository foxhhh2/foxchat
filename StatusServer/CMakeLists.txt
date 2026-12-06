cmake_minimum_required(VERSION 4.0.0)
project(StatusServer)
set(CMAKE_CXX_STANDARD 20)

set(CMAKE_PREFIX_PATH /home/fox/code/cppsoft/grpc)
find_package(protobuf CONFIG REQUIRED)
find_package(gRPC CONFIG REQUIRED)

include_directories(./)

file(GLOB LIB_SRC ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.cc)
list(REMOVE_ITEM LIB_SRC ${PROJECT_SOURCE_DIR}/StatusServer.cpp)

set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/lib)
add_library(status_server SHARED ${LIB_SRC})
target_link_libraries(status_server
    gRPC::grpc++_unsecure
    gRPC::grpc_unsecure
    jsoncpp
    mysqlcppconn
    redis++
    hiredis
)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/bin)
add_executable(StatusServer ${PROJECT_SOURCE_DIR}/StatusServer.cpp)
target_link_libraries(StatusServer status_server)
