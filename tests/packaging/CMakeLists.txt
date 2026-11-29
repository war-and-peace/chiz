cmake_minimum_required(VERSION 4.5)

project(chiz_consumer_smoke LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(chiz 0.1 REQUIRED)

add_executable(chiz_consumer consumer_main.cpp)
target_link_libraries(chiz_consumer PRIVATE chiz::chiz)
set_target_properties(chiz_consumer PROPERTIES CXX_SCAN_FOR_MODULES ON)
