# CMakeList.txt : Top-level CMake project file, do global configuration
# and include sub-projects here.
#
cmake_minimum_required (VERSION 3.20)

# Set the project name to your project name, my project isn't very descriptive
set(GRAPH_BENCH_VERSION 0.2.0)
project("graph-bench" 
    VERSION 0.2.0
    LANGUAGES CXX
    DESCRIPTION "Benchmarking utility for graph-v2"
    HOMEPAGE_URL "https://github.com/stdgraph/graph-v2-bench"
)

include(cmake/StandardProjectSettings.cmake)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Fetch External Projects
include(${PROJECT_SOURCE_DIR}/cmake/FetchFastMTX.cmake)
include(${PROJECT_SOURCE_DIR}/cmake/FetchGraphv2.cmake)
include(${PROJECT_SOURCE_DIR}/cmake/FetchCXXOPTS.cmake)
include(${PROJECT_SOURCE_DIR}/cmake/FetchFMT.cmake)

option(ENABLE_NWGRAPH "Enable NWGraph benchmarks" OFF)
if(ENABLE_NWGRAPH)
    include(${PROJECT_SOURCE_DIR}/cmake/FetchNWGraph.cmake)
endif()

option(ENABLE_GRAPHV3 "Enable graph-v3 benchmarks" OFF)
if(ENABLE_GRAPHV3)
    include(${PROJECT_SOURCE_DIR}/cmake/FetchGraphv3.cmake)
endif()

add_library(${CMAKE_PROJECT_NAME} INTERFACE)
target_link_libraries(${CMAKE_PROJECT_NAME} INTERFACE fmt::fmt)

target_include_directories(${CMAKE_PROJECT_NAME}
    INTERFACE ${PROJECT_SOURCE_DIR}/include/
    INTERFACE ${CXXOPTS_INCLUDE_DIR}
    INTERFACE ${FAST_MTX_INCLUDE_DIR}
    INTERFACE ${GRAPHV2_INCLUDE_DIR}
    INTERFACE ${FMT_INCLUDE_DIR}/include/
    if(ENABLE_BGL)
        INTERFACE ${BGL_INCLUDE_DIR}
    endif()
)
if(ENABLE_NWGRAPH)
    target_include_directories(${CMAKE_PROJECT_NAME} INTERFACE ${NWGRAPH_INCLUDE_DIR})
endif()

add_subdirectory(benchmarks)
