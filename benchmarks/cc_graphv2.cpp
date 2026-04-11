#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/convert_graphv2.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include <unordered_set>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/views/incidence.hpp"
#include "graph/algorithm/connected_components.hpp"

namespace graphbench {

void run_graphv2_cc(
    triplet_matrix<uint32_t, int32_t>& matrix,
    uint32_t& max_id,
    parameters_t& parameters,
    std::ofstream& log)
{
  using IdxType  = uint32_t;
  using EIdxType = uint32_t;
  using graph_type = graph::container::compressed_graph<void, void, void, IdxType, EIdxType>;

  graph_type g;
  max_id = sort_edges<EIdxType>(matrix);
  convert_csr(matrix, g);

  EIdxType M = static_cast<EIdxType>(matrix.vals.size());
  std::exchange(matrix.vals, {});
  std::exchange(matrix.rows, {});
  std::exchange(matrix.cols, {});

  size_t components = 0;
  if (!parameters.skip_graphv2) {
    try {
      std::vector<size_t> component(max_id + 1);
      auto f = [&]() -> void {
        components = graph::connected_components(g, component);
      };
      if (parameters.warmup_cache) f();
      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state bench(metrics, parameters.gap_trials);
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "DFS_CC Elapsed Time: " << time << " (ms), components: " << components << std::endl;
        if (log.is_open()) {
          log << "DFS_CC,GRAPHV2," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << "," << components << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in GRAPHV2 DFS_CC: " << e.what() << std::endl;
      throw;
    }
    try {
      std::vector<size_t> component(max_id + 1);
      auto f = [&]() -> void {
        graph::afforest(g, component);
        std::unordered_set<IdxType> componentIds;
        for (IdxType vtx = 0; vtx < max_id + 1; ++vtx) {
          componentIds.insert(component[vtx]);
        }
        components = componentIds.size();
      };
      if (parameters.warmup_cache) f();
      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state bench(metrics, parameters.gap_trials);
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "Afforest CC Elapsed Time: " << time << " (ms), components: " << components << std::endl;
        if (log.is_open()) {
          log << "Afforest_CC,GRAPHV2," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << "," << components << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in GRAPHV2 Afforest_CC: " << e.what() << std::endl;
      throw;
    }
  }

  // Re-export CSR back to triplet for downstream libraries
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
