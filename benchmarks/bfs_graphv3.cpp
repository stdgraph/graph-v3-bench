#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/views/bfs.hpp"

namespace graphbench {

void run_graphv3_bfs(
    triplet_matrix<uint32_t, int32_t>& matrix,
    uint32_t max_id,
    parameters_t& parameters,
    array_matrix<uint32_t>& source_vec,
    std::ofstream& log)
{
  using IdxType  = uint32_t;
  using EIdxType = uint32_t;
  using graph_type = graph::container::compressed_graph<void, void, void, IdxType, EIdxType>;

  EIdxType M = static_cast<EIdxType>(matrix.rows.size());

  graph_type g;
  try {
    auto zip_view = std::views::zip(matrix.rows, matrix.cols);
    using zip_value = std::ranges::range_value_t<decltype(zip_view)>;
    using edge_desc = graph::copyable_edge_t<IdxType, void>;
    auto edge_proj  = [](const zip_value& val) -> edge_desc {
      return edge_desc{std::get<0>(val), std::get<1>(val)};
    };
    g.load_edges(zip_view, edge_proj, static_cast<std::size_t>(max_id) + 1, M);
  } catch (const std::exception& e) {
    std::cerr << "Exception caught in GRAPHV3 BFS conversion: " << e.what() << std::endl;
    throw;
  }

  std::cout << "Starting GRAPHV3 BFS" << std::endl;
  if (!parameters.skip_graphv3) {
    try {
      auto source_id = source_vec.vals.begin();
      auto f = [&]() -> void {
        for ([[maybe_unused]] auto [v] : graph::views::vertices_bfs(g, *source_id)) {}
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
        std::cout << "BFS Elapsed Time: " << time << " (ms)" << std::endl;
        if (log.is_open()) {
          log << "BFS,GRAPHV3," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in GRAPHV3 BFS: " << e.what() << std::endl;
      throw;
    }
  }
  g = graph_type{};
}

} // namespace graphbench
