#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/convert_graphv2.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/views/incidence.hpp"
#include "graph/views/breadth_first_search.hpp"

namespace graphbench {

void run_graphv2_bfs(
    triplet_matrix<uint32_t, int32_t>& matrix,
    uint32_t& max_id,
    parameters_t& parameters,
    array_matrix<uint32_t>& source_vec,
    std::ofstream& log)
{
  using IdxType  = uint32_t;
  using EIdxType = uint32_t;
  using graph_type     = graph::container::compressed_graph<void, void, void, IdxType, EIdxType>;

  // Sort edges and convert to graph-v2 CSR
  graph_type g;
  max_id = sort_edges<EIdxType>(matrix);
  convert_csr(matrix, g);

  EIdxType M = static_cast<EIdxType>(matrix.vals.size());

  // Free the triplet — CSR is the live representation now
  std::exchange(matrix.vals, {});
  std::exchange(matrix.rows, {});
  std::exchange(matrix.cols, {});

  if (!parameters.skip_graphv2) {
    std::cout << "Starting GRAPHV2 BFS" << std::endl;
    try {
      auto source_id = source_vec.vals.begin();
      std::vector<IdxType> parents(max_id + 1, std::numeric_limits<IdxType>::max());
      auto f = [&]() -> void {
        auto bfs = graph::edges_breadth_first_search_view<graph_type, void, true>(g, *source_id);
        for (auto&& [uid, vid, uv] : bfs) {
          parents[vid] = uid;
        }
        ++source_id;
      };

      if (parameters.warmup_cache) {
        f();
      }

      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state bench(metrics, std::min(parameters.gap_trials, source_vec.vals.size()));
        source_id = source_vec.vals.begin();
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "BFS Elapsed Time: " << time << " (ms)" << std::endl;
        if (log.is_open()) {
          log << "BFS,GRAPHV2," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in GRAPHV2 BFS: " << e.what() << std::endl;
      throw;
    }
  }

  // Re-export CSR back to triplet (already sorted) so downstream libraries
  // can build their own graphs without needing graph-v2 in memory.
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

  // Free graph-v2 CSR
  g = graph_type{};
}

} // namespace graphbench
