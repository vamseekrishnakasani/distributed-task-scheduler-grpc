cmake_minimum_required(VERSION 3.15)
project(DistributedTaskScheduler)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Set prefix path
set(CMAKE_PREFIX_PATH /opt/homebrew)

# Find only gRPC - it will find absl and protobuf as dependencies
find_package(gRPC CONFIG REQUIRED)
message(STATUS "Using gRPC ${gRPC_VERSION}")

# Proto generation
set(PROTO_PATH "${CMAKE_SOURCE_DIR}/proto")
set(GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
file(MAKE_DIRECTORY ${GENERATED_DIR})

find_program(PROTOC protoc REQUIRED HINTS /opt/homebrew/bin)
find_program(GRPC_CPP_PLUGIN grpc_cpp_plugin REQUIRED HINTS /opt/homebrew/bin)

execute_process(
    COMMAND ${PROTOC}
        --cpp_out=${GENERATED_DIR}
        --grpc_out=${GENERATED_DIR}
        --plugin=protoc-gen-grpc=${GRPC_CPP_PLUGIN}
        -I${PROTO_PATH}
        ${PROTO_PATH}/task_scheduler.proto
    RESULT_VARIABLE PROTOC_RESULT
)

if(NOT PROTOC_RESULT EQUAL 0)
    message(FATAL_ERROR "Protobuf generation failed")
endif()

include_directories(${GENERATED_DIR})

# Proto library
add_library(task_proto
    ${GENERATED_DIR}/task_scheduler.pb.cc
    ${GENERATED_DIR}/task_scheduler.grpc.pb.cc
)

# Link using CMake targets - includes all dependencies automatically
target_link_libraries(task_proto
    PUBLIC
    gRPC::grpc++
    gRPC::grpc++_reflection
)

target_include_directories(task_proto PUBLIC ${GENERATED_DIR})

# Executables
add_executable(scheduler src/scheduler_server.cpp)
target_link_libraries(scheduler PRIVATE task_proto)
target_include_directories(scheduler PRIVATE ${GENERATED_DIR})

add_executable(worker src/worker_client.cpp)
target_link_libraries(worker PRIVATE task_proto)
target_include_directories(worker PRIVATE ${GENERATED_DIR})