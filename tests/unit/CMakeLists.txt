set(UNITY_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/unity)

add_library(unity STATIC ${UNITY_SOURCE_DIR}/src/unity.c)
target_include_directories(unity PUBLIC ${UNITY_SOURCE_DIR}/src)
set_target_properties(unity PROPERTIES
  C_STANDARD 17
  C_STANDARD_REQUIRED ON
  C_EXTENSIONS OFF
)

add_executable(logcore_unit_smoke test_unit_smoke.c)
# Infrastructure-only smoke test: it does not use LogCore.
# Product tests must link against LogCore::LogCore.
target_link_libraries(logcore_unit_smoke PRIVATE unity)

add_test(NAME unit_smoke COMMAND logcore_unit_smoke)
set_tests_properties(unit_smoke PROPERTIES LABELS "unit;infrastructure")

add_executable(logcore_unit_internal_test_hooks test_internal_test_hooks.c)
target_link_libraries(logcore_unit_internal_test_hooks PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_internal_test_hooks PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME internal_test_hooks COMMAND logcore_unit_internal_test_hooks)
set_tests_properties(internal_test_hooks PROPERTIES LABELS "unit;infrastructure;test-support")

add_executable(logcore_unit_logger_create test_logger_create.c)
target_link_libraries(logcore_unit_logger_create PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_logger_create PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME logger_create COMMAND logcore_unit_logger_create)
set_tests_properties(logger_create PROPERTIES LABELS "unit;RF-001")

add_executable(logcore_unit_logger_level test_logger_level.c)
target_link_libraries(logcore_unit_logger_level PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_logger_level PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME logger_level COMMAND logcore_unit_logger_level)
set_tests_properties(logger_level PROPERTIES LABELS "unit;concurrency;RF-002")

add_executable(logcore_unit_logger_log_filter test_logger_log_filter.c)
target_link_libraries(logcore_unit_logger_log_filter PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_logger_log_filter PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME logger_log_filter COMMAND logcore_unit_logger_log_filter)
set_tests_properties(logger_log_filter PROPERTIES LABELS "unit;RF-003")

add_executable(logcore_unit_logger_name test_logger_name.c)
target_link_libraries(logcore_unit_logger_name PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_logger_name PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME logger_name COMMAND logcore_unit_logger_name)
set_tests_properties(logger_name PROPERTIES LABELS "unit;concurrency;RF-004")

add_executable(logcore_unit_custom_sink test_custom_sink.c)
target_link_libraries(logcore_unit_custom_sink PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_custom_sink PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME custom_sink COMMAND logcore_unit_custom_sink)
set_tests_properties(custom_sink PROPERTIES LABELS "unit;RF-008")

add_executable(logcore_unit_logger_sinks test_logger_sinks.c)
target_link_libraries(logcore_unit_logger_sinks PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_logger_sinks PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME logger_sinks COMMAND logcore_unit_logger_sinks)
set_tests_properties(logger_sinks PROPERTIES LABELS "unit;RF-005")

add_executable(logcore_unit_escape test_escape.c)
target_link_libraries(logcore_unit_escape PRIVATE unity LogCore::LogCore)
target_include_directories(logcore_unit_escape PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME escape COMMAND logcore_unit_escape)
set_tests_properties(escape PROPERTIES LABELS "unit;RF-010")

add_executable(logcore_unit_timestamp test_timestamp.c)
target_link_libraries(logcore_unit_timestamp PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_timestamp PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME timestamp COMMAND logcore_unit_timestamp)
set_tests_properties(timestamp PROPERTIES LABELS "unit;RF-009")

add_executable(logcore_unit_record_format test_record_format.c)
target_link_libraries(logcore_unit_record_format PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_record_format PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME record_format COMMAND logcore_unit_record_format)
set_tests_properties(record_format PROPERTIES LABELS "unit;RF-009")

add_executable(logcore_unit_logger_dispatch test_logger_dispatch.c)
target_link_libraries(logcore_unit_logger_dispatch PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_logger_dispatch PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME logger_dispatch COMMAND logcore_unit_logger_dispatch)
set_tests_properties(logger_dispatch PROPERTIES LABELS "unit;RF-003;RF-009;RF-013")

add_executable(logcore_unit_console_sink test_console_sink.c)
target_link_libraries(logcore_unit_console_sink PRIVATE unity LogCore::LogCore)
target_include_directories(logcore_unit_console_sink PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME console_sink COMMAND logcore_unit_console_sink)
set_tests_properties(console_sink PROPERTIES LABELS "unit;RF-006")

add_executable(logcore_unit_file_sink test_file_sink.c)
target_link_libraries(logcore_unit_file_sink PRIVATE unity LogCore::LogCore)
target_include_directories(logcore_unit_file_sink PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME file_sink COMMAND logcore_unit_file_sink)
set_tests_properties(file_sink PROPERTIES LABELS "unit;RF-007")

add_executable(logcore_unit_format_printf test_format_printf.c)
target_link_libraries(logcore_unit_format_printf PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_format_printf PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME format_printf COMMAND logcore_unit_format_printf)
set_tests_properties(format_printf PROPERTIES LABELS "unit;RF-011")

add_executable(logcore_unit_message_size test_message_size.c)
target_link_libraries(logcore_unit_message_size PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_message_size PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME message_size COMMAND logcore_unit_message_size)
set_tests_properties(message_size PROPERTIES LABELS "unit;RF-012")

add_executable(logcore_unit_macros test_macros.c)
target_link_libraries(logcore_unit_macros PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_macros PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME macros COMMAND logcore_unit_macros)
set_tests_properties(macros PROPERTIES LABELS "unit;RF-016")

add_executable(logcore_unit_macros_disabled test_macros_disabled.c)
target_link_libraries(logcore_unit_macros_disabled PRIVATE unity LogCore::LogCore)
target_compile_definitions(logcore_unit_macros_disabled PRIVATE LOGCORE_DISABLE_INFO)

add_test(NAME macros_disabled COMMAND logcore_unit_macros_disabled)
set_tests_properties(macros_disabled PROPERTIES LABELS "unit;RF-016")

add_executable(logcore_unit_concurrency_logger_log test_concurrency.c)
target_link_libraries(logcore_unit_concurrency_logger_log PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_concurrency_logger_log PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME concurrency_logger_log COMMAND logcore_unit_concurrency_logger_log)
set_tests_properties(concurrency_logger_log PROPERTIES LABELS "unit;concurrency;RNF-015")

add_executable(logcore_unit_stress_logger_log test_stress.c)
target_link_libraries(logcore_unit_stress_logger_log PRIVATE unity LogCore::LogCore logcore_test_support)
target_include_directories(logcore_unit_stress_logger_log PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

add_test(NAME stress_logger_log COMMAND logcore_unit_stress_logger_log)
set_tests_properties(stress_logger_log PROPERTIES LABELS "unit;stress;RNF-016")
