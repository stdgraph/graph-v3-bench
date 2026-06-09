#pragma once

#include <numeric>
#include <iostream>
#include <ranges>
#include <set>
#include <unordered_set>
#include <execution>

#include <fast_matrix_market/fast_matrix_market.hpp>
#include "load.hpp"
namespace graphbench {

template <class EIdxType, class triplet_matrix_t>
void write_binary(triplet_matrix_t& matrix, std::string &filename) {
  using id_type   = decltype(matrix.rows)::value_type;
  using val_type = decltype(matrix.vals)::value_type;
  std::ofstream fout(filename, std::ios::out | std::ios::binary);
  EIdxType size = matrix.rows.size();

  fout.write((char*)&size, sizeof(size));
  fout.write((char*)&matrix.rows[0], matrix.rows.size() * sizeof(id_type));
  fout.write((char*)&matrix.cols[0], matrix.cols.size() * sizeof(id_type));
  fout.write((char*)&matrix.vals[0], matrix.vals.size() * sizeof(val_type));
  fout.close();
}

template <class EIdxType, class triplet_matrix_t>
auto read_binary(triplet_matrix_t& matrix, std::string &filename) {
  using id_type  = decltype(matrix.rows)::value_type;
  using val_type = decltype(matrix.vals)::value_type;

  std::ifstream fin(filename, std::ios::binary);
  EIdxType size;
  fin.read(reinterpret_cast<char*>(&size), sizeof(size));
  matrix.rows.resize(size);
  matrix.cols.resize(size);
  matrix.vals.resize(size);
  fin.read(reinterpret_cast<char*>(matrix.rows.data()), size * sizeof(id_type));
  fin.read(reinterpret_cast<char*>(matrix.cols.data()), size * sizeof(id_type));
  fin.read(reinterpret_cast<char*>(matrix.vals.data()), size * sizeof(val_type));

  id_type max_id = *std::max_element(matrix.rows.begin(), matrix.rows.end());
  id_type max_col = *std::max_element(matrix.cols.begin(), matrix.cols.end());
  return std::max(max_id, max_col);
}

template <class EIdxType, class triplet_matrix_t>
void make_symmetric(triplet_matrix_t& matrix) {
  using id_type  = decltype(matrix.rows)::value_type;
  using val_type = decltype(matrix.vals)::value_type;

  EIdxType original_size = static_cast<EIdxType>(matrix.rows.size());

  // Append the reverse of each non-self-loop edge
  matrix.rows.reserve(original_size * 2);
  matrix.cols.reserve(original_size * 2);
  matrix.vals.reserve(original_size * 2);
  for (EIdxType i = 0; i < original_size; ++i) {
    if (matrix.rows[i] != matrix.cols[i]) {
      matrix.rows.push_back(matrix.cols[i]);
      matrix.cols.push_back(matrix.rows[i]);
      matrix.vals.push_back(matrix.vals[i]);
    }
  }

  // Sort by (row, col)
  EIdxType total = static_cast<EIdxType>(matrix.rows.size());
  std::vector<EIdxType> order(total);
  std::iota(order.begin(), order.end(), EIdxType(0));
  std::sort(std::execution::par_unseq, order.begin(), order.end(), [&](EIdxType a, EIdxType b) {
    return matrix.rows[a] != matrix.rows[b] ? matrix.rows[a] < matrix.rows[b]
                                            : matrix.cols[a] < matrix.cols[b];
  });

  // Apply permutation and deduplicate in one pass
  std::vector<id_type>  new_rows, new_cols;
  std::vector<val_type> new_vals;
  new_rows.reserve(total);
  new_cols.reserve(total);
  new_vals.reserve(total);

  id_type prev_r = std::numeric_limits<id_type>::max();
  id_type prev_c = std::numeric_limits<id_type>::max();
  for (EIdxType i : order) {
    id_type r = matrix.rows[i], c = matrix.cols[i];
    if (r == prev_r && c == prev_c) continue;
    new_rows.push_back(r);
    new_cols.push_back(c);
    new_vals.push_back(matrix.vals[i]);
    prev_r = r;
    prev_c = c;
  }

  matrix.rows = std::move(new_rows);
  matrix.cols = std::move(new_cols);
  matrix.vals = std::move(new_vals);
}

template <class EIdxType, class triplet_matrix_t>
auto sort_edges(triplet_matrix_t& matrix, int permute = 0) {
  using id_type   = decltype(matrix.rows)::value_type;
  using vals_type = decltype(matrix.vals);
  using val_type   = std::ranges::range_value_t<vals_type>;

  std::vector<id_type> vertices;
  id_type max_id;
    bool zeroFound = false;
    max_id         = 0;
    for (auto& idx : matrix.rows) {
      if (idx == 0) {
        zeroFound = true;
      }
      if (idx > max_id) {
        max_id = idx;
      }
    }
    for (auto& idx : matrix.cols) {
      if (idx == 0) {
        zeroFound = true;
      }
      if (idx > max_id) {
        max_id = idx;
      }
    }

    if (permute) {
      std::vector<EIdxType> count(max_id + 1, 0);
      for (auto&& entry : std::views::zip(matrix.rows, matrix.cols)){
        ++count[std::get<0>(entry)];
        ++count[std::get<1>(entry)];
      }
      std::vector<id_type> indices(max_id + 1);
      std::iota(indices.begin(), indices.end(), 0);
      if (permute > 0) {
        std::sort(std::execution::par_unseq, indices.begin(), indices.end(), [&](auto& a, auto& b) { return count[a] < count[b]; });
      } else {
        std::sort(std::execution::par_unseq, indices.begin(), indices.end(), [&](auto& a, auto& b) { return count[a] > count[b]; });
      }
      std::vector<id_type> perm(max_id+1);

      for(id_type i = 0; i < max_id+1; ++i) {
        perm[indices[i]] = i;
      }
      
      for (auto&& entry : std::views::zip(matrix.rows, matrix.cols, matrix.vals)){
        std::get<0>(entry) = perm[std::get<0>(entry)];
        std::get<1>(entry) = perm[std::get<1>(entry)];
	      std::get<2>(entry) = perm[std::get<2>(entry)];
      }
    }

    // Sort the matrix by (row, col) using counting sort on the row dimension
    // followed by per-row sorts on the col dimension. This avoids allocating a
    // full-size index array and reduces comparisons from O(M log M) to
    // O(M + N + M*log(avg_degree)).
    {
      EIdxType M = static_cast<EIdxType>(matrix.rows.size());

      // Phase 1: count edges per source row, build prefix-sum offsets
      std::vector<EIdxType> offsets(static_cast<size_t>(max_id) + 2, 0);
      for (EIdxType i = 0; i < M; ++i) ++offsets[matrix.rows[i] + 1];
      for (size_t i = 1; i < offsets.size(); ++i) offsets[i] += offsets[i - 1];

      // Phase 2: scatter into row-grouped order
      std::vector<id_type>  sr(M), sc(M);
      vals_type             sv(M);
      {
        std::vector<EIdxType> cur(offsets.begin(), offsets.end() - 1);
        for (EIdxType i = 0; i < M; ++i) {
          EIdxType p = cur[matrix.rows[i]]++;
          sr[p] = matrix.rows[i];
          sc[p] = matrix.cols[i];
          sv[p] = matrix.vals[i];
        }
      }

      // Phase 3: sort within each row by destination (rows are small on average)
      std::vector<std::pair<id_type, val_type>> row_buf;
      for (id_type u = 0; u <= max_id; ++u) {
        EIdxType s = offsets[u], e = offsets[u + 1];
        if (e - s <= 1) continue;
        row_buf.resize(e - s);
        for (EIdxType i = 0; i < e - s; ++i) row_buf[i] = {sc[s + i], sv[s + i]};
        std::sort(row_buf.begin(), row_buf.end());
        for (EIdxType i = 0; i < e - s; ++i) { sc[s + i] = row_buf[i].first; sv[s + i] = row_buf[i].second; }
      }

      matrix.rows = std::move(sr);
      matrix.cols = std::move(sc);
      matrix.vals = std::move(sv);
    }

    id_type last_idx = 0;
    for (auto& idx : matrix.rows) {
      if (last_idx > idx) {
        std::cout << "Error: not sorted by source" << std::endl;
        throw;
      }
      last_idx = idx;
    }
    
    return max_id;
}

} // namespace graphbench
