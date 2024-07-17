#pragma once

#include <numeric>
#include <iostream>
#include <ranges>
#include <map>

#include <fast_matrix_market/fast_matrix_market.hpp>
#include <graph/graph.hpp>
#include "load.hpp"
namespace graphbench {

template <std::graph::adjacency_list G, class triplet_matrix_t>
void convert_csr(triplet_matrix_t& matrix, G&& g,
                 std::map<std::graph::vertex_id_t<G>, std::graph::vertex_id_t<G>>& id_map,
                 std::graph::vertex_id_t<G>& max_id) {
  using vertex_id_type = std::graph::vertex_id_t<G>;
  std::vector<vertex_id_type> vertices;
  {
    bool zeroFound = false;
    max_id = 0;
    for ( auto &idx : matrix.rows ) {
      if ( idx == 0 ) {
        zeroFound = true;
      }
      if ( idx > max_id ) {
        max_id = idx;
      }
    }
    for ( auto &idx : matrix.cols ) {
      if ( idx == 0 ) {
        zeroFound = true;
      }
      if ( idx > max_id ) {
        max_id = idx;
      }
    }

    std::vector<vertex_id_type> indices(matrix.rows.size());
    std::iota(indices.begin(), indices.end(), 0);
    std::sort(indices.begin(), indices.end(),[&](auto& a, auto& b){ return matrix.rows[a] < matrix.rows[b];});
    std::cout << "sort by idx vec" <<std::endl;
    std::vector<vertex_id_type> reordered(indices.size());
    for (auto&& temp : std::ranges::zip_view(reordered, indices)) {
      temp.first = matrix.rows[temp.second];
    }
    std::swap(matrix.rows, reordered);
    for (auto&& temp : std::ranges::zip_view(reordered, indices)) {
      temp.first = matrix.cols[temp.second];
    }
    std::swap(matrix.cols, reordered);
    reordered.clear();
    decltype(matrix.vals) reordered2(indices.size());
    for (auto&& temp : std::ranges::zip_view(reordered, indices)) {
      temp.first = matrix.vals[temp.second];
    }
    std::swap(matrix.vals, reordered2);
    reordered2.clear();
    indices.clear();

    std::cout << "Max original id " << max_id << std::endl;
    std::vector<bool> vtxExists( max_id + 1, false );
    vertex_id_type last_idx = 0;
    for ( auto &idx : matrix.rows ) {
      if ( last_idx > idx ) {
        std::cout << "Error: not sorted by source" << std::endl;
        throw;
      }
      vtxExists[idx] = true;
      last_idx = idx;
    }
    for ( auto &idx : matrix.cols ) {
      vtxExists[idx] = true;
    }

    
    vertices.reserve(max_id);
    vertex_id_type count = 0;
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
    vtxExists.clear();
  }

  auto   id_getter = [&vertices,&id_map](const vertex_id_type& idx) {
    using copyable_id_name = std::graph::copyable_vertex_t<vertex_id_type, vertex_id_type>;
    return copyable_id_name{idx, id_map[idx]};
  };
  std::cout << "loading vertices" << std::endl;
  g.load_vertices(vertices, id_getter);

  vertex_id_type last_vtx = matrix.rows[0];
  vertex_id_type last_id = id_map[last_vtx];

  auto eproj = [&id_map,&last_vtx,&last_id](const std::tuple<vertex_id_type&, vertex_id_type&, std::graph::edge_value_t<G>&> &elem) {
	  using edge_value_type    = std::remove_cvref_t<std::graph::edge_value_t<G>>;
		using copyable_edge_type = std::graph::copyable_edge_t<vertex_id_type, edge_value_type>;
    if (std::get<0>(elem) != last_vtx) {
      last_vtx = std::get<0>(elem);
      last_id = id_map[std::get<0>(elem)];    
    }
    auto col = std::get<1>(elem);
    auto val = std::get<2>(elem);
    
    return copyable_edge_type{
      last_id, // source_id
	    id_map[col], // target_id
	    val  // value (e.g. distance)
    };
  };
  std::cout << "loading edges" << std::endl;
  g.load_edges( std::ranges::zip_view( matrix.rows, matrix.cols, matrix.vals), eproj );
}

} // namespace graphbench
