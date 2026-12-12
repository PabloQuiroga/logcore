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
option(LOGCORE_BUILD_BENCHMARKS "Build LogCore benchmarks (not run in CI)" OFF)
option(LOGCORE_ENABLE_STRICT_WARNINGS "Enable strict compiler warnings for LogCore targets" ON)
option(LOGCORE_WARNINGS_AS_ERRORS "Treat warnings as errors for LogCore targets" OFF)
set(LOGCORE_SANITIZERS "" CACHE STRING "Semicolon/comma-separated sanitizers: address, undefined, thread")
set_property(CACHE LOGCORE_SANITIZERS PROPERTY STRINGS "" "address" "undefined" "address;undefined" "thread")
option(LOGCORE_ENABLE_COVERAGE "Enable code coverage instrumentation (GCC/Clang)" OFF)

if(LOGCORE_SANITIZERS)
  string(REPLACE "," ";" _logcore_sanitizers "${LOGCORE_SANITIZERS}")
  set(_logcore_sanitizer_flags "")
  set(_logcore_has_thread OFF)
  set(_logcore_has_other OFF)
  foreach(_san IN LISTS _logcore_sanitizers)
    if(_san STREQUAL "address")
      list(APPEND _logcore_sanitizer_flags "address")
      set(_logcore_has_other ON)
    elseif(_san STREQUAL "undefined")
      list(APPEND _logcore_sanitizer_flags "undefined")
      set(_logcore_has_other ON)
    elseif(_san STREQUAL "thread")
      list(APPEND _logcore_sanitizer_flags "thread")
      set(_logcore_has_thread ON)
    elseif(NOT _san STREQUAL "")
      message(FATAL_ERROR "Unsupported LOGCORE_SANITIZERS value: '${_san}'. Supported: address, undefined, thread")
    endif()
  endforeach()
  if(_logcore_has_thread AND _logcore_has_other)
    message(FATAL_ERROR "LOGCORE_SANITIZERS=thread cannot be combined with address/undefined")
  endif()
  list(REMOVE_DUPLICATES _logcore_sanitizer_flags)
  string(REPLACE ";" "," _logcore_sanitizer_list "${_logcore_sanitizer_flags}")
  if(MSVC)
    message(FATAL_ERROR "LOGCORE_SANITIZERS is not supported with MSVC in this build configuration")
  elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
    add_compile_options(-fsanitize=${_logcore_sanitizer_list} -fno-omit-frame-pointer)
    add_link_options(-fsanitize=${_logcore_sanitizer_list})
  else()
    message(FATAL_ERROR "LOGCORE_SANITIZERS is not supported for compiler: ${CMAKE_C_COMPILER_ID}")
  endif()
endif()

if(LOGCORE_ENABLE_COVERAGE)
  if(LOGCORE_SANITIZERS)
    message(FATAL_ERROR "LOGCORE_ENABLE_COVERAGE cannot be combined with LOGCORE_SANITIZERS in this configuration")
  endif()
  if(MSVC)
    message(FATAL_ERROR "LOGCORE_ENABLE_COVERAGE is not supported with MSVC in this build configuration")
  elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
    add_compile_options(-O0 -g --coverage)
    add_link_options(--coverage)
  else()
    message(FATAL_ERROR "LOGCORE_ENABLE_COVERAGE is not supported for compiler: ${CMAKE_C_COMPILER_ID}")
  endif()
endif()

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

if(MSVC)
  target_compile_definitions(logcore PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

if(LOGCORE_ENABLE_STRICT_WARNINGS)
  if(MSVC)
    target_compile_options(logcore PRIVATE /W4)
    if(LOGCORE_WARNINGS_AS_ERRORS)
      target_compile_options(logcore PRIVATE /WX)
    endif()
  else()
    target_compile_options(logcore PRIVATE -Wall -Wextra -Wpedantic)
    if(LOGCORE_WARNINGS_AS_ERRORS)
      target_compile_options(logcore PRIVATE -Werror)
    endif()
  endif()
endif()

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

if(LOGCORE_BUILD_BENCHMARKS)
  add_subdirectory(tests/bench)
endif()
