set(SOURCES
  example.cpp
  csr_conversion.cpp
  bfs.cpp
  cc.cpp
  sssp.cpp
  tc.cpp
)


if (ENABLE_BGL)
  message("enabling bgl")
  add_compile_definitions(ENABLE_BGL)
endif()

foreach(SOURCE IN LISTS SOURCES)
  get_filename_component(BENCHMARK "${SOURCE}" NAME_WLE)
  add_executable(${BENCHMARK} "${SOURCE}")
  target_link_libraries(${BENCHMARK} PRIVATE graph-bench)
  target_link_libraries(${BENCHMARK} PUBLIC tbb)
  message(STATUS "Benchmark Added: ${BENCHMARK}")
endforeach()
