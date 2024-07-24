include(FetchContent)
set(FETCHCONTENT_QUIET ON)

message(STATUS "Cloning External Project: fast_matrix_market")

FetchContent_Declare(
  fmm
    GIT_REPOSITORY https://github.com/alugowski/fast_matrix_market.git
    GIT_TAG        main
)

FetchContent_GetProperties(fmm)
if(NOT fmm_POPULATED)
  FetchContent_Populate(
    fmm
  )
endif()
set(FAST_MTX_INCLUDE_DIR "${fmm_SOURCE_DIR}/include")
message(STATUS ${FAST_MTX_INCLUDE_DIR})

FetchContent_MakeAvailable(fmm)
