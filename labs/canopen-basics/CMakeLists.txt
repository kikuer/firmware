cmake_minimum_required(VERSION 3.10)
project(canopen_basics LANGUAGES C CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "This CANopen lab requires Linux or WSL2 SocketCAN")
endif()

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(canopen_vendor ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/canopen)
set(canopen_node ${canopen_vendor}/CANopenNode)
set(canopen_linux ${canopen_vendor}/CANopenLinux)

# 协议栈使用 C，教学应用使用 C++11；全部依赖已下载，不在构建时联网。
add_library(canopen_stack STATIC
    ${canopen_linux}/CO_driver.c
    ${canopen_linux}/CO_error.c
    ${canopen_linux}/CO_epoll_interface.c
    ${canopen_node}/CANopen.c
    ${canopen_node}/example/OD.c
    ${canopen_node}/301/CO_ODinterface.c
    ${canopen_node}/301/CO_NMT_Heartbeat.c
    ${canopen_node}/301/CO_Emergency.c
    ${canopen_node}/301/CO_SDOserver.c
    ${canopen_node}/301/CO_SYNC.c
    ${canopen_node}/301/CO_PDO.c
    ${canopen_node}/301/crc16-ccitt.c
    ${canopen_node}/303/CO_LEDs.c
)
target_include_directories(canopen_stack PUBLIC ${canopen_linux} ${canopen_node} ${canopen_node}/example)
target_compile_definitions(canopen_stack PUBLIC
    CO_SINGLE_THREAD
    CO_CONFIG_GTW=0
    CO_CONFIG_LSS=0
    CO_CONFIG_STORAGE=0
    CO_CONFIG_TRACE=0
    CO_CONFIG_SRDO=0
    CO_CONFIG_GFC=0
    CO_CONFIG_TIME=0
    CO_CONFIG_HB_CONS=0
    CO_CONFIG_SDO_CLI=0
)

add_executable(canopen_node canopen_node.cpp canopen_runtime.cpp demo_od.cpp)
target_link_libraries(canopen_node PRIVATE canopen_stack)
target_compile_options(canopen_node PRIVATE -Wall -Wextra -Wpedantic)

include(CTest)
if(BUILD_TESTING)
    add_test(NAME canopen_vcan COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/verify_canopen.sh $<TARGET_FILE:canopen_node>)
    set_tests_properties(canopen_vcan PROPERTIES TIMEOUT 45 RUN_SERIAL TRUE)
endif()
