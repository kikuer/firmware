cmake_minimum_required(VERSION 3.10)
project(can_basics LANGUAGES CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "This SocketCAN demo requires Linux or WSL2")
endif()

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Wpedantic)

add_library(can_common STATIC can_common.cpp)
target_include_directories(can_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

foreach(can_target can_tx can_rx can_node can_ping)
    add_executable(${can_target} ${can_target}.cpp)
    target_link_libraries(${can_target} PRIVATE can_common)
endforeach()

include(CTest)
if(BUILD_TESTING)
    add_executable(can_payload_test tests/can_payload_test.cpp)
    target_link_libraries(can_payload_test PRIVATE can_common)
    add_test(NAME can_payload COMMAND can_payload_test)
    add_test(NAME can_vcan COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/verify_vcan.sh $<TARGET_FILE:can_tx> $<TARGET_FILE:can_rx> $<TARGET_FILE:can_node> $<TARGET_FILE:can_ping>)
    set_tests_properties(can_vcan PROPERTIES TIMEOUT 30)
endif()
