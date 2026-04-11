#pragma once

#include <ranges>
#include <graph/graph.hpp>
#include "load.hpp"

namespace graphbench {

template <graph::adjacency_list G, class triplet_matrix_t>
void convert_csr(triplet_matrix_t& matrix, G&& g, int successors = 0) {
  using vertex_id_type = graph::vertex_id_t<G>;
  using vals_type = decltype(matrix.vals);
  using val_type   = std::ranges::range_value_t<vals_type>;

  auto zip_view   = std::views::zip(matrix.rows, matrix.cols, matrix.vals);
  using zip_value = std::ranges::range_value_t<decltype(zip_view)>;

  zip_value prev = {matrix.rows.back(), matrix.cols.back(), matrix.vals.back()};
  auto uniq_filter = [&](const zip_value& val) {
    if ( std::get<0>(val) == std::get<0>(prev) && std::get<1>(val) == std::get<1>(prev) ) {
      return false;
    } else {
      std::get<0>(prev) = std::get<0>(val);
      std::get<1>(prev) = std::get<1>(val);
      return true;
    }
  };
  using edge_desc = graph::edge_info<vertex_id_type, true, void, val_type>;
  auto edge_proj  = [](const zip_value& val) -> edge_desc {
    return edge_desc{std::get<0>(val), std::get<1>(val), std::get<2>(val)};
  };

  if (successors > 0) {
    auto successor_filter = [](const zip_value& val) {
      return std::get<0>(val) < std::get<1>(val);
    };
    g.load_edges(zip_view | std::views::filter(successor_filter) | std::views::filter(uniq_filter), edge_proj);
  } else if (successors < 0) {
    auto predecessor_filter = [](const zip_value& val) {
      return std::get<0>(val) > std::get<1>(val);
    };
    g.load_edges(zip_view | std::views::filter(predecessor_filter) | std::views::filter(uniq_filter), edge_proj);
  } else {
    g.load_edges(zip_view, edge_proj);
  }
}

} // namespace graphbench
