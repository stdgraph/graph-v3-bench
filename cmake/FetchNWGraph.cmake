include(FetchContent)
set(FETCHCONTENT_QUIET ON)

message(STATUS "Cloning External Project: NWGraph")

FetchContent_Declare(
  nwgraph
    GIT_REPOSITORY https://github.com/pnnl/NWGraph.git
    GIT_TAG        master
)

FetchContent_GetProperties(nwgraph)
if(NOT nwgraph_POPULATED)
  FetchContent_Populate(
    nwgraph
  )
endif()
set(NWGRAPH_INCLUDE_DIR "${nwgraph_SOURCE_DIR}/include")
message(STATUS ${NWGRAPH_INCLUDE_DIR})

FetchContent_MakeAvailable(nwgraph)
