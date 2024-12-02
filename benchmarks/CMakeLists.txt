set(SOURCES
  example.cpp
  csr_conversion.cpp
  bfs.cpp
  cc.cpp
  sssp.cpp
  tc.cpp
)

foreach(SOURCE IN LISTS SOURCES)
  get_filename_component(BENCHMARK "${SOURCE}" NAME_WLE)
  add_executable(${BENCHMARK} "${SOURCE}")
  target_link_libraries(${BENCHMARK} PRIVATE graph-bench)
  message(STATUS "Benchmark Added: ${BENCHMARK}")
endforeach()
