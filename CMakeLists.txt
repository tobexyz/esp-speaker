# Tests on the computer for the plain C++ parts of the speaker (lib/speaker_core). The firmware itself is built with PlatformIO (see README.md).
#   cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure
# The core library (esp-sendspin-core) comes from a folder next to this one, from -DESP_SENDSPIN_CORE_DIR=..., or is fetched from GitHub.
cmake_minimum_required(VERSION 3.16)
project(esp_speaker_tests CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall -Wextra -Wno-unused-parameter)

set(ESP_SENDSPIN_CORE_DIR "" CACHE PATH "A checkout of esp-sendspin-core")
set(ESP_SENDSPIN_CORE_TAG "feat/roles-and-player" CACHE STRING "The branch or tag fetched when there is no checkout")
if(NOT ESP_SENDSPIN_CORE_DIR AND EXISTS ${CMAKE_SOURCE_DIR}/../esp-sendspin-core/src/json.h)
  set(ESP_SENDSPIN_CORE_DIR ${CMAKE_SOURCE_DIR}/../esp-sendspin-core)
endif()
if(NOT ESP_SENDSPIN_CORE_DIR)
  include(FetchContent)
  FetchContent_Declare(core GIT_REPOSITORY https://github.com/tobexyz/esp-sendspin-core.git GIT_TAG ${ESP_SENDSPIN_CORE_TAG})
  FetchContent_Populate(core)
  set(ESP_SENDSPIN_CORE_DIR ${core_SOURCE_DIR})
endif()

file(GLOB CORE_SRC ${ESP_SENDSPIN_CORE_DIR}/src/*.cpp)
add_library(sendspin_core STATIC ${CORE_SRC})
target_include_directories(sendspin_core PUBLIC ${ESP_SENDSPIN_CORE_DIR}/src)

file(GLOB SPEAKER_SRC ${CMAKE_SOURCE_DIR}/lib/speaker_core/src/*.cpp)
add_library(speaker_core STATIC ${SPEAKER_SRC})
target_include_directories(speaker_core PUBLIC ${CMAKE_SOURCE_DIR}/lib/speaker_core/src)
target_link_libraries(speaker_core PUBLIC sendspin_core)

file(GLOB TEST_SRC ${CMAKE_SOURCE_DIR}/test/*.cpp)
add_executable(unit_tests ${TEST_SRC})
target_link_libraries(unit_tests speaker_core)
target_include_directories(unit_tests PRIVATE ${CMAKE_SOURCE_DIR}/test)

enable_testing()
add_test(NAME unit_tests COMMAND unit_tests)
