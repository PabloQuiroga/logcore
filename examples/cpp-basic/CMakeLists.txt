cmake_minimum_required(VERSION 3.20)

project(logcore_cpp_basic_example LANGUAGES CXX)

find_package(LogCore CONFIG REQUIRED)

add_executable(logcore_cpp_basic main.cpp)
target_link_libraries(logcore_cpp_basic PRIVATE LogCore::LogCore)

set_target_properties(logcore_cpp_basic PROPERTIES
  CXX_STANDARD 11
  CXX_STANDARD_REQUIRED ON
  CXX_EXTENSIONS OFF
)
