#pragma once

#include <numeric>
#include <iostream>
#include <ranges>
#include <set>
#include <unordered_set>

#include <fast_matrix_market/fast_matrix_market.hpp>
#include <graph/graph.hpp>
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
  using id_type   = decltype(matrix.rows)::value_type;
  using val_type = decltype(matrix.vals)::value_type;

  std::ifstream fin(filename, std::ios::binary);
  id_type buf;
  EIdxType size;
  val_type val;
  id_type max_id = 0;
  fin.read(reinterpret_cast<char *>(&size), sizeof(size));
  matrix.rows.resize(size);
  matrix.cols.resize(size);
  matrix.vals.resize(size);
  for (EIdxType idx = 0; idx < size; ++idx) {
    fin.read(reinterpret_cast<char *>(&buf), sizeof(id_type));
    matrix.rows[idx] = buf;
    if (buf > max_id) {
      max_id = buf;
    }
  }
  for (EIdxType idx = 0; idx < size; ++idx) {
    fin.read(reinterpret_cast<char *>(&buf), sizeof(id_type));
    matrix.cols[idx] = buf;
    if (buf > max_id) {
      max_id = buf;
    }
  }

  for (EIdxType idx = 0; idx < size; ++idx) {
    fin.read(reinterpret_cast<char *>(&val), sizeof(val_type));
    matrix.vals[idx] = val;
  }
  return max_id;
}

template <class EIdxType, class triplet_matrix_t>
void make_symmetric(triplet_matrix_t& matrix) {
  using id_type   = decltype(matrix.rows)::value_type;
  using val_type = decltype(matrix.vals)::value_type;
  using target = std::pair<id_type, val_type>;

  id_type max_id = 0;
  for (auto&& entry : std::views::zip(matrix.rows, matrix.cols)){
    if ( std::get<0>(entry) > max_id ) {
      max_id = std::get<0>(entry);
    }
    if ( std::get<1>(entry) > max_id ) {
      max_id = std::get<1>(entry);
    }
  }

  auto cmp = [](auto&& a, auto&& b) {return a.first == b.first;};
  struct Hash {
   size_t operator() (const target &t ) const {
     return hasher(t.first);
   }
   std::hash<id_type> hasher;
  };

  using targetset = std::unordered_set<target,Hash,decltype(cmp)>;
  std::vector<targetset> undirected(max_id+1);
  EIdxType size = 0;
  for (auto&& entry : std::views::zip(matrix.rows, matrix.cols, matrix.vals)){
    if (std::get<1>(entry) < std::get<0>(entry)) {
      std::swap(std::get<0>(entry), std::get<1>(entry));
    }

    auto ret = undirected[std::get<0>(entry)].insert(std::pair(std::get<1>(entry), std::get<2>(entry)));
    if (ret.second) {
      ++size;
    }
  }
  
  matrix.rows = decltype(matrix.rows)();
  matrix.cols = decltype(matrix.cols)();
  matrix.vals = decltype(matrix.vals)();
  matrix.rows.reserve(size*2);
  matrix.cols.reserve(size*2);
  matrix.vals.reserve(size*2);

  id_type idx = 0;
  for (auto&& row : undirected) {
    for (auto&& col : row) {
      matrix.rows.push_back( idx );
      matrix.cols.push_back( col.first );
      matrix.vals.push_back( col.second );

      matrix.rows.push_back( col.first );
      matrix.cols.push_back( idx );
      matrix.vals.push_back( col.second );
    }
    targetset temp;
    std::swap(temp, row);
    ++idx;
  }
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
        std::sort(indices.begin(), indices.end(), [&](auto& a, auto& b) { return count[a] < count[b]; });
      } else {
        std::sort(indices.begin(), indices.end(), [&](auto& a, auto& b) { return count[a] > count[b]; });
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

    // Sort the matrix by source vertex, if not sorted already.
    if (!std::ranges::is_sorted(matrix.rows)) {
      std::vector<EIdxType> indices(matrix.rows.size());
      for ( EIdxType i = 0; i < indices.size(); ++i ) { //iota not working?
        indices[i] = i;
      }
      std::sort(indices.begin(), indices.end(), [&](auto& a, auto& b) {
        if ( matrix.rows[a] != matrix.rows[b] ) { return matrix.rows[a] < matrix.rows[b]; }
        return matrix.cols[a] < matrix.cols[b];} );
      std::vector<id_type> reordered(indices.size());
      for (auto&& [first, second] : std::ranges::zip_view(reordered, indices)) {
        first = matrix.rows[second];
      }
      std::swap(matrix.rows, reordered);
      for (auto&& [first, second] : std::ranges::zip_view(reordered, indices)) {
        first = matrix.cols[second];
      }
      std::swap(matrix.cols, reordered);
      reordered = std::vector<id_type>();

      vals_type reordered2(indices.size());
      for (auto&& [first, second] : std::ranges::zip_view(reordered2, indices)) {
        first = matrix.vals[second];
      }
      std::swap(matrix.vals, reordered2);
      reordered2 = vals_type();
      indices    = decltype(indices)();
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

template <graph::adjacency_list G, class triplet_matrix_t>
void convert_csr(triplet_matrix_t& matrix, G&& g, int successors = 0) {
  using vertex_id_type = graph::vertex_id_t<G>;
  using vals_type = decltype(matrix.vals);
  using val_type   = std::ranges::range_value_t<vals_type>;

  auto zip_view   = std::views::zip(matrix.rows, matrix.cols, matrix.vals);
  using zip_value = std::ranges::range_value_t<decltype(zip_view)>; // std::tuple<vertex_id_type&, vertex_id_type&, val_type&>

  zip_value prev = {matrix.rows.back(), matrix.cols.back(), matrix.vals.back()};
  auto uniq_filter = [&](const zip_value& val) {
		       if ( std::get<0>(val) == std::get<0>(prev) && std::get<1>(val) == std::get<1>(prev) ) { return false; } else { std::get<0>(prev) = std::get<0>(val); std::get<1>(prev) = std::get<1>(val); return true; } 
  };
  using edge_desc = graph::edge_info<vertex_id_type, true, void, val_type>;
  auto edge_proj  = [](const zip_value& val) -> edge_desc {
    return edge_desc{std::get<0>(val), std::get<1>(val), std::get<2>(val)};
  };

  if (successors > 0) {
    auto successor_filter = [](const zip_value& val) {
      return std::get<0>(val) < std::get<1>(val);
    };
    
    g.load_edges(zip_view | std::views::filter(successor_filter) | std::views::filter(uniq_filter), edge_proj );
  }
  else if (successors < 0) {
    auto predecessor_filter = [](const zip_value& val) {
      return std::get<0>(val) > std::get<1>(val);
    };
    
    g.load_edges(zip_view | std::views::filter(predecessor_filter) | std::views::filter(uniq_filter), edge_proj );
  }
  else {
    g.load_edges(zip_view, edge_proj);
  }
}
} // namespace graphbench
