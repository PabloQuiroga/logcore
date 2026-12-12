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

if(LOGCORE_ENABLE_STRICT_WARNINGS)
  if(MSVC)
    target_compile_options(logcore_bench PRIVATE /W4)
    if(LOGCORE_WARNINGS_AS_ERRORS)
      target_compile_options(logcore_bench PRIVATE /WX)
    endif()
  else()
    target_compile_options(logcore_bench PRIVATE -Wall -Wextra -Wpedantic)
    if(LOGCORE_WARNINGS_AS_ERRORS)
      target_compile_options(logcore_bench PRIVATE -Werror)
    endif()
  endif()
endif()
