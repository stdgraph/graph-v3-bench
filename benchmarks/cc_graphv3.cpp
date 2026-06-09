#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include <unordered_set>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/algorithm/connected_components.hpp"

namespace graphbench {

void run_graphv3_cc(
    triplet_matrix<uint32_t, int32_t>& matrix,
    uint32_t max_id,
    parameters_t& parameters,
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
    std::cerr << "Exception caught in GRAPHV3 CC conversion: " << e.what() << std::endl;
    throw;
  }

  size_t components = 0;
  if (!parameters.skip_graphv3) {
    std::cout << "Starting GRAPHV3 DFS_CC" << std::endl;
    try {
      std::vector<IdxType> component(max_id + 1);
      auto component_fn = graph::container_value_fn(component);
      auto f = [&]() -> void {
        components = graph::connected_components(g, component_fn);
      };
      if (parameters.warmup_cache) f();
      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state bench(metrics, parameters.gap_trials);
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "DFS_CC Elapsed Time: " << time << " (ms), components: " << components << std::endl;
        if (log.is_open()) {
          log << "DFS_CC,GRAPHV3," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << "," << components << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in GRAPHV3 DFS_CC: " << e.what() << std::endl;
      throw;
    }

    std::cout << "Starting GRAPHV3 Afforest_CC" << std::endl;
    try {
      std::vector<IdxType> component(max_id + 1);
      auto f = [&]() -> void {
        graph::afforest(g, component);
        std::unordered_set<IdxType> ids(component.begin(), component.end());
        components = ids.size();
      };
      if (parameters.warmup_cache) f();
      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state bench(metrics, parameters.gap_trials);
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "CC Elapsed Time: " << time << " (ms), components: " << components << std::endl;
        if (log.is_open()) {
          log << "Afforest_CC,GRAPHV3," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << "," << components << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in GRAPHV3 Afforest CC: " << e.what() << std::endl;
      throw;
    }
  }
  g = graph_type{};
}

} // namespace graphbench
