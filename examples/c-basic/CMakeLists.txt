cmake_minimum_required(VERSION 3.20)

project(logcore_c_basic_example LANGUAGES C)

find_package(LogCore CONFIG REQUIRED)

add_executable(logcore_c_basic main.c)
target_link_libraries(logcore_c_basic PRIVATE LogCore::LogCore)

set_target_properties(logcore_c_basic PROPERTIES
  C_STANDARD 17
  C_STANDARD_REQUIRED ON
  C_EXTENSIONS OFF
)
