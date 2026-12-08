cmake_minimum_required(VERSION 3.20)

project(LogCore
  VERSION 0.1.0
  DESCRIPTION "Synchronous, portable logging library for C"
  LANGUAGES C
)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(BUILD_SHARED_LIBS "Build LogCore as a shared library" OFF)
option(LOGCORE_BUILD_TESTS "Build LogCore tests" OFF)

# Keep runtime artifacts (DLLs/exes) in one directory so Windows shared builds
# can locate logcore.dll when running tests.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

add_library(logcore
  src/core/logcore_core.c
  src/core/logcore_sink.c
  src/platform/logcore_platform.c
  src/internal/logcore_test_hooks.c
  src/internal/logcore_escape.c
  src/internal/logcore_timestamp.c
  src/internal/logcore_record.c
)
add_library(LogCore::LogCore ALIAS logcore)

# Internal test-only support: exposes src/ headers for hook configuration.
# Hook implementations live in logcore; tests must also link LogCore::LogCore.
add_library(logcore_test_support INTERFACE)
target_include_directories(logcore_test_support INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)

set_target_properties(logcore PROPERTIES
  C_STANDARD 17
  C_STANDARD_REQUIRED ON
  C_EXTENSIONS OFF
  C_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
  EXPORT_NAME LogCore
  OUTPUT_NAME logcore
)

if(BUILD_SHARED_LIBS)
  set_target_properties(logcore PROPERTIES POSITION_INDEPENDENT_CODE ON)
  target_compile_definitions(logcore
    PUBLIC LOGCORE_BUILD_SHARED
    PRIVATE LOGCORE_EXPORTS
  )
endif()

if(LOGCORE_BUILD_TESTS)
  # Public so test executables see matching import/export decoration on Windows shared builds.
  # This build configuration is not installed (tests are off for installs).
  target_compile_definitions(logcore PUBLIC LOGCORE_TEST_HOOKS_EXPORT)
endif()

target_include_directories(logcore
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_options(logcore PRIVATE
  $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>
  $<$<C_COMPILER_ID:MSVC>:/W4>
)

install(TARGETS logcore
  EXPORT LogCoreTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(EXPORT LogCoreTargets
  NAMESPACE LogCore::
  FILE LogCoreTargets.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/LogCore
)

configure_package_config_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/cmake/LogCoreConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/LogCoreConfig.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/LogCore
)

write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/LogCoreConfigVersion.cmake
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion
)

install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/LogCoreConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/LogCoreConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/LogCore
)

if(LOGCORE_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
