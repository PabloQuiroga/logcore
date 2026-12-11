enable_language(CXX)

add_executable(logcore_smoke_c smoke_c.c)
target_link_libraries(logcore_smoke_c PRIVATE LogCore::LogCore)
set_target_properties(logcore_smoke_c PROPERTIES
  C_STANDARD 17
  C_STANDARD_REQUIRED ON
  C_EXTENSIONS OFF
)
add_test(NAME smoke_c COMMAND logcore_smoke_c)
set_tests_properties(smoke_c PROPERTIES LABELS "unit;smoke;RNF-003")

add_executable(logcore_smoke_cpp smoke_cpp.cpp)
target_link_libraries(logcore_smoke_cpp PRIVATE LogCore::LogCore)
set_target_properties(logcore_smoke_cpp PROPERTIES
  CXX_STANDARD 17
  CXX_STANDARD_REQUIRED ON
  CXX_EXTENSIONS OFF
)
add_test(NAME smoke_cpp COMMAND logcore_smoke_cpp)
set_tests_properties(smoke_cpp PROPERTIES LABELS "unit;smoke;RNF-003")
