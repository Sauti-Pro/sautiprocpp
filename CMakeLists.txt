cmake_minimum_required(VERSION 3.16)
project(sautipro VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(CURL REQUIRED)

include(FetchContent)
find_package(nlohmann_json 3.11 QUIET)
if(NOT nlohmann_json_FOUND)
  FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz)
  FetchContent_MakeAvailable(json)
endif()

add_library(sautipro src/client.cpp)
add_library(sautipro::sautipro ALIAS sautipro)
target_include_directories(sautipro PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>)
target_link_libraries(sautipro PUBLIC CURL::libcurl nlohmann_json::nlohmann_json)

option(SAUTIPRO_BUILD_EXAMPLES "Build the example" OFF)
if(SAUTIPRO_BUILD_EXAMPLES)
  add_executable(sautipro_example examples/send_sms.cpp)
  target_link_libraries(sautipro_example PRIVATE sautipro::sautipro)
endif()
