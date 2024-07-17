include(FetchContent)
set(FETCHCONTENT_QUIET ON)

message(STATUS "Cloning External Project: graph-v2")

FetchContent_Declare(
  graph-v2
    GIT_REPOSITORY https://github.com/stdgraph/graph-v2.git
    GIT_TAG        master
)

FetchContent_GetProperties(graph-v2)
if(NOT graph-v2_POPULATED)
  FetchContent_Populate(
    graph-v2
  )
endif()
set(GRAPHV2_INCLUDE_DIR "${graph-v2_SOURCE_DIR}/include")
message(STATUS ${GRAPHV2_INCLUDE_DIR})

FetchContent_MakeAvailable(graph-v2)