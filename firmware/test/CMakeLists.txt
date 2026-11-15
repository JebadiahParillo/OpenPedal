cmake_minimum_required(VERSION 3.16)
project(MacroPedalCoreTests CXX)

# The Controller core must also build with the nRF52 Arduino toolchain, which
# compiles as gnu++11, so hold the host build to (strict) C++11.
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CORE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../MacroPedal/src/core)
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS ${CORE_DIR}/*.cpp)

add_library(macropedal_core STATIC ${CORE_SOURCES})
target_include_directories(macropedal_core PUBLIC ${CORE_DIR})
target_compile_options(macropedal_core PRIVATE -Wall -Wextra -Werror -fno-exceptions -fno-rtti)

enable_testing()

# One executable per test file, so a single file can be built and run alone.
function(core_test name)
  add_executable(${name} ${name}.cpp test_main.cpp)
  target_link_libraries(${name} PRIVATE macropedal_core)
  target_compile_options(${name} PRIVATE -Wall -Wextra)
  add_test(NAME ${name} COMMAND ${name})
endfunction()

core_test(controller_test)
core_test(protocol_test)
core_test(validation_test)
core_test(persistence_test)
core_test(gesture_test)
core_test(power_test)
core_test(ble_framing_test)
core_test(sequence_test)
core_test(hold_test)
core_test(media_key_test)
core_test(profile_cycle_test)
