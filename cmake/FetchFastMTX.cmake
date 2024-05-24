include(FetchContent)
set(FETCHCONTENT_QUIET ON)

message(STATUS "Cloning External Project: fast_matrix_market")

FetchContent_Declare(
  fast_matrix_market
    GIT_REPOSITORY https://github.com/alugowski/fast_matrix_market.git
    GIT_TAG        master
)

FetchContent_GetProperties(fast_matrix_market)
if(NOT fast_matrix_market_POPULATED)
  FetchContent_Populate(
    fast_matrix_market
  )
endif()
set(FAST_MTX_INCLUDE_DIR "${fast_matrix_market_SOURCE_DIR}/single_include")

FetchContent_MakeAvailable(fast_matrix_market)