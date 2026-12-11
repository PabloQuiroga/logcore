add_executable(logcore_bench bench_logcore.c)
target_link_libraries(logcore_bench PRIVATE LogCore::LogCore)
set_target_properties(logcore_bench PROPERTIES
  C_STANDARD 17
  C_STANDARD_REQUIRED ON
  C_EXTENSIONS OFF
)

if(NOT WIN32)
  find_package(Threads REQUIRED)
  target_link_libraries(logcore_bench PRIVATE Threads::Threads)
endif()
