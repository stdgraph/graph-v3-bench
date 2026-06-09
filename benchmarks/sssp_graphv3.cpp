#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/algorithm/dijkstra_shortest_paths.hpp"

using distance_t = std::uint64_t;

namespace graphbench {

void run_graphv3_sssp(
    triplet_matrix<uint32_t, int>& matrix,
    uint32_t max_id,
    parameters_t& parameters,
    array_matrix<uint32_t>& source_vec,
    std::ofstream& log)
{
  using IdxType  = uint32_t;
  using EIdxType = uint32_t;
  using ValType  = int;
  using graph_type = graph::container::compressed_graph<ValType, void, void, IdxType, EIdxType>;

  EIdxType M = static_cast<EIdxType>(matrix.rows.size());

  graph_type g;
  try {
    auto zip_view = std::views::zip(matrix.rows, matrix.cols, matrix.vals);
    using zip_value = std::ranges::range_value_t<decltype(zip_view)>;
    using edge_desc = graph::copyable_edge_t<IdxType, ValType>;
    auto edge_proj  = [](const zip_value& val) -> edge_desc {
      return edge_desc{std::get<0>(val), std::get<1>(val), std::get<2>(val)};
    };
    g.load_edges(zip_view, edge_proj, max_id + 1, M);
  } catch (const std::exception& e) {
    std::cerr << "Exception caught in GRAPHV3 SSSP conversion: " << e.what() << std::endl;
    throw;
  }

  auto weight = [](const auto& g, const auto& uv) -> distance_t {
    return static_cast<distance_t>(graph::edge_value(g, uv));
  };

  std::cout << "Starting GRAPHV3 SSSP_Dijkstra" << std::endl;
  if (!parameters.skip_graphv3) {
    try {
      auto source_id = source_vec.vals.begin();
      std::vector<distance_t> distances(max_id + 1);
      auto distance_fn = graph::container_value_fn(distances);
      auto f = [&]() -> void {
        graph::init_shortest_paths(g, distances);
        graph::dijkstra_shortest_distances(g, *source_id, distance_fn, weight);
        ++source_id;
      };

      if (parameters.warmup_cache) {
        for (size_t i = 0; i < parameters.gap_trials; ++i) f();
      }

      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state bench(metrics, std::min(parameters.gap_trials, source_vec.vals.size()));
        source_id = source_vec.vals.begin();
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "SSSP_Dijkstra Elapsed Time: " << time << " (ms)" << std::endl;
        if (log.is_open()) {
          log << "SSSP_Dijkstra,GRAPHV3," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in GRAPHV3 SSSP_Dijkstra: " << e.what() << std::endl;
      throw;
    }
  }
  g = graph_type{};
}

} // namespace graphbench
