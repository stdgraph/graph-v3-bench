#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/algorithm/tc.hpp"

namespace graphbench {

void run_graphv3_tc(
    triplet_matrix<uint32_t, int32_t>& matrix,
    uint32_t max_id,
    parameters_t& parameters,
    std::ofstream& log)
{
  using IdxType  = uint32_t;
  using EIdxType = uint32_t;
  using graph_type = graph::container::compressed_graph<void, void, void, IdxType, EIdxType>;

  EIdxType M = static_cast<EIdxType>(matrix.rows.size());

  // matrix already holds the degree-permuted upper-triangular edge list from run_graphv2_tc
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
    std::cerr << "Exception caught in GRAPHV3 TC conversion: " << e.what() << std::endl;
    throw;
  }

  std::cout << "Starting GRAPHV3 TC" << std::endl;
  size_t count = 0;
  if (!parameters.skip_graphv3) {
    try {
      auto f = [&]() -> void { count = graph::triangle_count(g); };
      if (parameters.warmup_cache) f();
      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state bench(metrics, parameters.gap_trials);
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "TC Elapsed Time: " << time << " (ms), triangles: " << count << std::endl;
        if (log.is_open()) {
          log << "TC,GRAPHV3," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << "," << count << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in GRAPHV3 TC: " << e.what() << std::endl;
      throw;
    }
  }
  g = graph_type{};
}

} // namespace graphbench
