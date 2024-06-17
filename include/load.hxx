#include <filesystem>
#include <fstream>
#include <iostream>
#include <numeric>

#include <fast_matrix_market/fast_matrix_market.hpp>


struct triplet_matrix_t {
    int64_t nrows = 0, ncols = 0;
    std::vector<int64_t> rows, cols;
    std::vector<double> vals;
};

template <typename IT, typename VT>
void load_file(const std::filesystem::path& p) {
    std::vector<IT> rows;
    std::vector<IT> cols;
    std::vector<VT> vals;

    triplet_matrix_t mat;
    fast_matrix_market::matrix_market_header header;
    fast_matrix_market::read_options options;
    options.generalize_symmetry = false;

    {
        std::ifstream f(p);
        fast_matrix_market::read_matrix_market_triplet(
                    f, header,
                    mat.rows, mat.cols, mat.vals);
    }
}