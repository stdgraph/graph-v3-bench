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

  # ---------------------------------------------------------------------------
  # Patch soa.hpp for gcc-14 compatibility.
  #
  # gcc-14's std::apply requires the __tuple_like concept, which uses an
  # internal __is_tuple_like_v trait that only returns true for actual
  # std::tuple/pair/array types — NOT for user-defined classes that merely
  # inherit from std::tuple or specialize std::tuple_size.
  # struct_of_arrays falls in this category and therefore fails the constraint.
  #
  # Fix: add as_base() helpers that return a reference to the std::tuple base,
  # then use soa->as_base() / as_base() instead of *soa_ / *this in every
  # std::apply call.  The tuple base satisfies __is_tuple_like_v.
  #
  # Also fix a missing std::for_each qualification and an ODR violation in
  # compressed.hpp (non-inline definitions in a header).
  # ---------------------------------------------------------------------------

  set(_SOA "${nwgraph_SOURCE_DIR}/include/nwgraph/containers/soa.hpp")
  file(READ "${_SOA}" _SOA_CONTENT)

  # Add as_base() helpers immediately after the base typedef
  string(REPLACE
    "  using base         = std::tuple<std::vector<Attributes>...>;"
    "  using base         = std::tuple<std::vector<Attributes>...>;\n\
\n\
  // gcc-14: std::apply requires __is_tuple_like_v, which only holds for\n\
  // actual std::tuple types, not derived classes.  Cast to base first.\n\
  base&       as_base()       { return *this; }\n\
  const base& as_base() const { return *this; }"
    _SOA_CONTENT "${_SOA_CONTENT}"
  )

  # soa_iterator: *soa_ -> soa_->as_base()
  string(REPLACE "}, *soa_);" "}, soa_->as_base());" _SOA_CONTENT "${_SOA_CONTENT}")

  # struct_of_arrays methods: *this -> as_base()
  string(REPLACE "}, *this);" "}, as_base());" _SOA_CONTENT "${_SOA_CONTENT}")

  # Fix unqualified for_each
  string(REPLACE
    "    for_each(l.begin(), l.end(), [&](value_type x) { push_back(x); });"
    "    std::for_each(l.begin(), l.end(), [&](value_type x) { push_back(x); });"
    _SOA_CONTENT "${_SOA_CONTENT}"
  )

  file(WRITE "${_SOA}" "${_SOA_CONTENT}")
  message(STATUS "NWGraph: patched soa.hpp for gcc-14 std::apply compatibility")

  # ---------------------------------------------------------------------------
  # Patch compressed.hpp: add inline to avoid ODR violations when the header
  # is included in multiple translation units.
  # ---------------------------------------------------------------------------

  set(_COMP "${nwgraph_SOURCE_DIR}/include/nwgraph/containers/compressed.hpp")
  file(READ "${_COMP}" _COMP_CONTENT)

  string(REPLACE "bool g_debug_compressed = false;"
                 "inline bool g_debug_compressed = false;" _COMP_CONTENT "${_COMP_CONTENT}")
  string(REPLACE "bool g_time_compressed  = false;"
                 "inline bool g_time_compressed  = false;" _COMP_CONTENT "${_COMP_CONTENT}")
  string(REPLACE "void debug_compressed(bool flag = true) {"
                 "inline void debug_compressed(bool flag = true) {" _COMP_CONTENT "${_COMP_CONTENT}")
  string(REPLACE "void time_compressed(bool flag = true) {"
                 "inline void time_compressed(bool flag = true) {" _COMP_CONTENT "${_COMP_CONTENT}")

  file(WRITE "${_COMP}" "${_COMP_CONTENT}")
  message(STATUS "NWGraph: patched compressed.hpp for ODR compliance")

  # ---------------------------------------------------------------------------
  # Patch zip.hpp for gcc-14 compatibility.
  #
  # zipped<Ranges...> has the same soa_iterator pattern as struct_of_arrays
  # and suffers the same __is_tuple_like_v failure with gcc-14's std::apply.
  # Apply the same as_base() fix.
  # ---------------------------------------------------------------------------

  set(_ZIP "${nwgraph_SOURCE_DIR}/include/nwgraph/containers/zip.hpp")
  file(READ "${_ZIP}" _ZIP_CONTENT)

  # Add as_base() helpers immediately after the base typedef
  string(REPLACE
    "  using base         = std::tuple<Ranges&...>;"
    "  using base         = std::tuple<Ranges&...>;\n\
\n\
  // gcc-14: std::apply requires __is_tuple_like_v, which only holds for\n\
  // actual std::tuple types, not derived classes.  Cast to base first.\n\
  base&       as_base()       { return *this; }\n\
  const base& as_base() const { return *this; }"
    _ZIP_CONTENT "${_ZIP_CONTENT}"
  )

  # soa_iterator: *soa_ -> soa_->as_base()
  string(REPLACE "}, *soa_);" "}, soa_->as_base());" _ZIP_CONTENT "${_ZIP_CONTENT}")

  # zipped methods: *this -> as_base()
  string(REPLACE "}, *this);" "}, as_base());" _ZIP_CONTENT "${_ZIP_CONTENT}")

  file(WRITE "${_ZIP}" "${_ZIP_CONTENT}")
  message(STATUS "NWGraph: patched zip.hpp for gcc-14 std::apply compatibility")

endif()

set(NWGRAPH_INCLUDE_DIR "${nwgraph_SOURCE_DIR}/include")
message(STATUS ${NWGRAPH_INCLUDE_DIR})

FetchContent_MakeAvailable(nwgraph)
