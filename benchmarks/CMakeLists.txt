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

if (ENABLE_NWGRAPH)
  message("enabling nwgraph")
  add_compile_definitions(ENABLE_NWGRAPH)
endif()

foreach(SOURCE IN LISTS SOURCES)
  get_filename_component(BENCHMARK "${SOURCE}" NAME_WLE)
  add_executable(${BENCHMARK} "${SOURCE}")
  target_link_libraries(${BENCHMARK} PRIVATE graph-bench)
  if (ENABLE_NWGRAPH)
    target_link_libraries(${BENCHMARK} PUBLIC tbb)
  endif()
  message(STATUS "Benchmark Added: ${BENCHMARK}")
endforeach()

# Per-benchmark extra source files (library-specific translation units)
target_sources(bfs  PRIVATE bfs_graphv2.cpp)
target_sources(cc   PRIVATE cc_graphv2.cpp)
target_sources(sssp PRIVATE sssp_graphv2.cpp)
target_sources(tc   PRIVATE tc_graphv2.cpp)

# graph-v3: compiled as a separate OBJECT library so its include path is
# isolated from graph-v2 (both use namespace graph::, so they must not share
# a compilation unit or appear in the same include search path).
if (ENABLE_GRAPHV3)
  message(STATUS "Enabling graph-v3 benchmarks")
  add_compile_definitions(ENABLE_GRAPHV3)

  foreach(BENCH bfs tc cc sssp)
    add_library(${BENCH}_graphv3_obj OBJECT ${BENCH}_graphv3.cpp)
    target_compile_definitions(${BENCH}_graphv3_obj PRIVATE ENABLE_GRAPHV3)
    target_include_directories(${BENCH}_graphv3_obj PRIVATE
      ${PROJECT_SOURCE_DIR}/include/
      ${CXXOPTS_INCLUDE_DIR}
      ${FAST_MTX_INCLUDE_DIR}
      ${FMT_INCLUDE_DIR}/include/
      ${GRAPHV3_INCLUDE_DIR}
      ${GRAPHV3_TL_EXPECTED_INCLUDE_DIR}
    )
    target_link_libraries(${BENCH}_graphv3_obj PRIVATE fmt::fmt)
    target_sources(${BENCH} PRIVATE $<TARGET_OBJECTS:${BENCH}_graphv3_obj>)
  endforeach()
endif()
