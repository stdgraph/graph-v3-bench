#pragma once

#include <filesystem>
#include <fstream>
#include <iostream>
#include <numeric>

#include <fast_matrix_market/fast_matrix_market.hpp>

namespace graphbench {

template <class IdxType, class ValType>
struct triplet_matrix {
  IdxType              nrows = 0, ncols = 0;
  std::vector<IdxType> rows, cols;
  std::vector<ValType>  vals;
};

template<class ValType>
struct array_matrix {
    int64_t nrows = 0, ncols = 0;
    std::vector<ValType> vals;       // or int64_t, float, std::complex<double>, etc.
};

template <class triplet_matrix_t>
void load_mat_file(const std::filesystem::path& p, triplet_matrix_t& matrix) {
  fast_matrix_market::matrix_market_header header;
  fast_matrix_market::read_options options;
  options.parallel_ok = true;

  {
    std::ifstream f(p);
    fast_matrix_market::read_matrix_market_triplet(f, header, matrix.rows, matrix.cols, matrix.vals, options);
  }
}

template <class array_matrix_t>
void load_vec_file(const std::filesystem::path& p, array_matrix_t& matrix) {
  {
    std::ifstream f(p);
    fast_matrix_market::read_matrix_market_array(f, matrix.nrows, matrix.ncols, matrix.vals, fast_matrix_market::row_major);
    for ( auto& v : matrix.vals) {
      --v;
    }
  }
}

} // namespace graphbench
