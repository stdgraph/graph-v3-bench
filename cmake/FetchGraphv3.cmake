include(FetchContent)
set(FETCHCONTENT_QUIET ON)

message(STATUS "Cloning External Project: graph-v3")

FetchContent_Declare(
  graph-v3
    GIT_REPOSITORY https://github.com/stdgraph/graph-v3.git
    GIT_TAG        main
)

FetchContent_GetProperties(graph-v3)
if(NOT graph-v3_POPULATED)
  FetchContent_Populate(graph-v3)

  # ---------------------------------------------------------------------------
  # Patch compressed_graph.hpp: edges() and num_edges() call u.vertex_id()
  # unconditionally, but graph algorithms (triangle_count, connected_components)
  # call them with plain vertex IDs (VId), not vertex descriptors.
  # Fix: use if constexpr to dispatch on whether u has .vertex_id().
  # ---------------------------------------------------------------------------
  set(_CG "${graph-v3_SOURCE_DIR}/include/graph/container/compressed_graph.hpp")
  file(READ "${_CG}" _CG_CONTENT)

  string(REPLACE
    "    auto vid = static_cast<std::size_t>(u.vertex_id());"
    "    auto vid = [&]() -> std::size_t {\n\
      if constexpr (requires { u.vertex_id(); })\n\
        return static_cast<std::size_t>(u.vertex_id());\n\
      else\n\
        return static_cast<std::size_t>(u);\n\
    }();"
    _CG_CONTENT "${_CG_CONTENT}"
  )

  string(REPLACE
    "    auto vid = static_cast<vertex_id_type>(u.vertex_id());"
    "    auto vid = [&]() -> vertex_id_type {\n\
      if constexpr (requires { u.vertex_id(); })\n\
        return static_cast<vertex_id_type>(u.vertex_id());\n\
      else\n\
        return static_cast<vertex_id_type>(u);\n\
    }();"
    _CG_CONTENT "${_CG_CONTENT}"
  )

  file(WRITE "${_CG}" "${_CG_CONTENT}")
  message(STATUS "graph-v3: patched compressed_graph.hpp for plain vertex ID support")

endif()

set(GRAPHV3_INCLUDE_DIR "${graph-v3_SOURCE_DIR}/include")
message(STATUS "GRAPHV3_INCLUDE_DIR: ${GRAPHV3_INCLUDE_DIR}")

# ---------------------------------------------------------------------------
# tl::expected is required by graph/views/adaptors.hpp -> topological_sort.hpp
# ---------------------------------------------------------------------------
FetchContent_Declare(
  tl_expected
    GIT_REPOSITORY https://github.com/TartanLlama/expected.git
    GIT_TAG        master
)

FetchContent_GetProperties(tl_expected)
if(NOT tl_expected_POPULATED)
  FetchContent_Populate(tl_expected)
endif()

set(GRAPHV3_TL_EXPECTED_INCLUDE_DIR "${tl_expected_SOURCE_DIR}/include")
