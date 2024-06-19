#pragma once

#include <filesystem>
#include <fstream>
#include <iostream>
#include <numeric>

#include <fast_matrix_market/fast_matrix_market.hpp>

namespace graphbench {

struct triplet_matrix_t {
  int64_t              nrows = 0, ncols = 0;
  std::vector<int64_t> rows, cols;
  std::vector<double>  vals;
};

void load_file(const std::filesystem::path& p, triplet_matrix_t& matrix) {
  fast_matrix_market::matrix_market_header header;
  // fast_matrix_market::read_options options;
  // options.generalize_symmetry = false;

  {
    std::ifstream f(p);
    fast_matrix_market::read_matrix_market_triplet(f, header, matrix.rows, matrix.cols, matrix.vals);
  }
}

} // namespace graphbench