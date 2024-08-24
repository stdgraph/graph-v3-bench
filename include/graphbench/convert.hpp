#pragma once

#include <numeric>
#include <iostream>
#include <ranges>
#include <map>

#include <fast_matrix_market/fast_matrix_market.hpp>
#include <graph/graph.hpp>
#include "load.hpp"
namespace graphbench {

template <class triplet_matrix_t>
void make_symmetric(triplet_matrix_t& matrix) {
  using id_type   = decltype(matrix.rows)::value_type;
  using val_type = decltype(matrix.vals)::value_type;
  using target = std::pair<id_type, val_type>;

  std::map<id_type, target> undirected;

  for (auto&& entry : std::views::zip(matrix.rows, matrix.cols, matrix.vals)){
    if (std::get<1>(entry) < std::get<0>(entry)) {
      std::swap(std::get<0>(entry), std::get<1>(entry));
    }
    undirected.insert(std::pair(std::get<0>(entry), std::pair(std::get<1>(entry), std::get<2>(entry))));
  }

  matrix.rows.clear();
  matrix.cols.clear();
  matrix.vals.clear();

  for (auto&& entry : undirected) {
    matrix.rows.push_back( entry.first );
    matrix.cols.push_back( entry.second.first );
    matrix.vals.push_back( entry.second.second );

    matrix.cols.push_back( entry.first );
    matrix.rows.push_back( entry.second.first );
    matrix.vals.push_back( entry.second.second );
  }
}

template <std::graph::adjacency_list G, class triplet_matrix_t>
void convert_csr(triplet_matrix_t& matrix, G&& g, std::graph::vertex_id_t<G>& max_id) {
  using vertex_id_type = std::graph::vertex_id_t<G>;
  using vals_type      = decltype(matrix.vals);
  using val_type       = std::ranges::range_value_t<vals_type>;

  std::vector<vertex_id_type> vertices;
  {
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

    // Sort the matrix by source vertex, if not sorted already.
    if (!std::ranges::is_sorted(matrix.rows)) {
      std::vector<vertex_id_type> indices(matrix.rows.size());
      std::iota(indices.begin(), indices.end(), 0);
      std::sort(indices.begin(), indices.end(), [&](auto& a, auto& b) { return matrix.rows[a] < matrix.rows[b]; });
      std::cout << "sort by idx vec" << std::endl;
      std::vector<vertex_id_type> reordered(indices.size());
      for (auto&& [first, second] : std::ranges::zip_view(reordered, indices)) {
        first = matrix.rows[second];
      }
      std::swap(matrix.rows, reordered);
      for (auto&& [first, second] : std::ranges::zip_view(reordered, indices)) {
        first = matrix.cols[second];
      }
      std::swap(matrix.cols, reordered);
      reordered = std::vector<vertex_id_type>();

      vals_type reordered2(indices.size());
      for (auto&& [first, second] : std::ranges::zip_view(reordered, indices)) {
        first = matrix.vals[second];
      }
      std::swap(matrix.vals, reordered2);
      reordered2 = vals_type();
      indices    = std::vector<vertex_id_type>();
    }

    //std::vector<bool> vtxExists( max_id + 1, false );
    vertex_id_type last_idx = 0;
    for (auto& idx : matrix.rows) {
      if (last_idx > idx) {
        std::cout << "Error: not sorted by source" << std::endl;
        throw;
      }
      //vtxExists[idx] = true;
      last_idx = idx;
    }
    /*for ( auto &idx : matrix.cols ) {
      vtxExists[idx] = true;
    }*/


    //vertices.reserve(max_id);
    /*vertex_id_type count = 0;
    vertex_id_type idx = 0;
    for ( auto &&found : vtxExists ) {
      if ( found ) {
        id_map.insert(std::pair(idx, count));
        vertices.push_back(idx);
        ++count;
      }
      ++idx;
    }
    max_id = count - 1;
    vtxExists.clear();*/
  }

#if 1
  auto zip_view   = std::views::zip(matrix.rows, matrix.cols, matrix.vals);
  using zip_value = std::ranges::range_value_t<decltype(zip_view)>; // std::tuple<vertex_id_type&, vertex_id_type&, val_type&>

  using edge_desc = std::graph::edge_descriptor<vertex_id_type, true, void, val_type>;
  auto edge_proj  = [](const zip_value& val) -> edge_desc {
    return edge_desc{std::get<0>(val), std::get<1>(val), std::get<2>(val)};
  };

  g.load_edges(zip_view, edge_proj);
#else
  auto id_getter = [](const vertex_id_type& idx) {
    using copyable_id_name = std::graph::copyable_vertex_t<vertex_id_type, vertex_id_type>;
    return copyable_id_name{idx, idx};
  };
  std::cout << "loading vertices" << std::endl;
  g.load_vertices(std::ranges::iota_view{0, max_id + 1}, id_getter);

  vertex_id_type last_vtx = matrix.rows[0];

  auto eproj = [&last_vtx](const std::tuple<vertex_id_type&, vertex_id_type&, std::graph::edge_value_t<G>&>& elem) {
    using edge_value_type    = std::remove_cvref_t<std::graph::edge_value_t<G>>;
    using copyable_edge_type = std::graph::copyable_edge_t<vertex_id_type, edge_value_type>;
    if (std::get<0>(elem) != last_vtx) {
      last_vtx = std::get<0>(elem);
    }
    auto col = std::get<1>(elem);
    auto val = std::get<2>(elem);

    return copyable_edge_type{
          last_vtx, // source_id
          col,      // target_id
          val       // value (e.g. distance)
    };
  };
  std::cout << "loading edges" << std::endl;
  g.load_edges(std::ranges::zip_view(matrix.rows, matrix.cols, matrix.vals), eproj);
#endif
}

} // namespace graphbench
