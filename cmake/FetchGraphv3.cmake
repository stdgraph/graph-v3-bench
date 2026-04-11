set(FETCHCONTENT_QUIET ON)

# Prefer a local source directory if provided via -DGRAPHV3_SOURCE_DIR=...
# Defaults to the sibling repo location.
if(NOT DEFINED GRAPHV3_SOURCE_DIR)
  set(GRAPHV3_SOURCE_DIR "/Users/kdeweese/Work/stdgraph/graph-v3")
endif()

if(EXISTS "${GRAPHV3_SOURCE_DIR}/include/graph/graph.hpp")
  message(STATUS "Using local graph-v3 at: ${GRAPHV3_SOURCE_DIR}")
  set(GRAPHV3_INCLUDE_DIR "${GRAPHV3_SOURCE_DIR}/include")
  # tl::expected is fetched by graph-v3's own build; reuse it if present
  if(EXISTS "${GRAPHV3_SOURCE_DIR}/build/_deps/expected-src/include")
    set(GRAPHV3_TL_EXPECTED_INCLUDE_DIR "${GRAPHV3_SOURCE_DIR}/build/_deps/expected-src/include")
    message(STATUS "Using tl::expected from graph-v3 build: ${GRAPHV3_TL_EXPECTED_INCLUDE_DIR}")
  else()
    set(GRAPHV3_TL_EXPECTED_INCLUDE_DIR "")
    message(WARNING "tl::expected not found in graph-v3 build dir; build graph-v3 first, or set GRAPHV3_TL_EXPECTED_INCLUDE_DIR manually")
  endif()
else()
  message(STATUS "Local graph-v3 not found at ${GRAPHV3_SOURCE_DIR}, fetching from GitHub")
  include(FetchContent)
  FetchContent_Declare(
    graph-v3
      GIT_REPOSITORY https://github.com/stdgraph/graph-v3.git
      GIT_TAG        master
  )
  FetchContent_GetProperties(graph-v3)
  if(NOT graph-v3_POPULATED)
    FetchContent_Populate(graph-v3)
  endif()
  set(GRAPHV3_INCLUDE_DIR "${graph-v3_SOURCE_DIR}/include")
endif()

message(STATUS "GRAPHV3_INCLUDE_DIR: ${GRAPHV3_INCLUDE_DIR}")
