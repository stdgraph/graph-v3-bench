include(FetchContent)
set(FETCHCONTENT_QUIET ON)

message(STATUS "Cloning External Project: fast_matrix_market")

FetchContent_Declare(
  fast_matrix_market
    GIT_REPOSITORY https://github.com/alugowski/fast_matrix_market.git
    GIT_TAG        main
)

FetchContent_GetProperties(fast_matrix_market)
if(NOT fast_matrix_market_POPULATED)
  FetchContent_Populate(
    fast_matrix_market
  )
endif()
set(FAST_MTX_INCLUDE_DIR "${fast_matrix_market_SOURCE_DIR}/include")
message(STATUS ${FAST_MTX_INCLUDE_DIR})

# FetchContent_MakeAvailable(fast_matrix_market)
add_subdirectory(${fast_matrix_market_SOURCE_DIR})