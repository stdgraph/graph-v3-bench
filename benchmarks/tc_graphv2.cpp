#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/convert_graphv2.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/views/incidence.hpp"
#include "graph/algorithm/tc.hpp"

namespace graphbench {

void run_graphv2_tc(
    triplet_matrix<uint32_t, int32_t>& matrix,
    uint32_t& max_id,
    parameters_t& parameters,
    std::ofstream& log)
{
  using IdxType  = uint32_t;
  using EIdxType = uint32_t;
  using graph_type = graph::container::compressed_graph<void, void, void, IdxType, EIdxType>;

  // sort_edges with permute=1 (degree-ascending) and convert upper-triangular only
  graph_type g;
  max_id = sort_edges<EIdxType>(matrix, 1);
  std::cout << "Sorted edges" << std::endl;
  convert_csr(matrix, g, 1);

  EIdxType M = static_cast<EIdxType>(matrix.vals.size());
  std::exchange(matrix.vals, {});
  std::exchange(matrix.rows, {});
  std::exchange(matrix.cols, {});

  size_t count = 0;
  if (!parameters.skip_graphv2) {
    try {
      auto f = [&]() -> void {
        count = graph::triangle_count(g);
      };
      if (parameters.warmup_cache) f();
      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state bench(metrics, parameters.gap_trials);
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "TC Elapsed Time: " << time << " (ms), triangles: " << count << std::endl;
        if (log.is_open()) {
          log << "TC,GRAPHV2," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << "," << count << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in GRAPHV2 TC: " << e.what() << std::endl;
      throw;
    }
  }

  // Re-export upper-triangular CSR back to triplet for downstream libraries
  matrix.rows.reserve(M);
  matrix.cols.reserve(M);
  matrix.vals.reserve(M);
  for (IdxType uid = 0; uid <= max_id; ++uid) {
    for (auto&& [vid, uv] : graph::views::incidence(g, uid)) {
      matrix.rows.push_back(uid);
      matrix.cols.push_back(vid);
      matrix.vals.push_back(0);
    }
  }
  g = graph_type{};
}

} // namespace graphbench
