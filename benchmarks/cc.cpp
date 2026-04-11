#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include <utility>
#include <algorithm>
#include <unordered_set>
#include <cassert>

#ifdef ENABLE_BGL
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/compressed_sparse_row_graph.hpp>
#include <boost/graph/graph_traits.hpp>
#include <boost/graph/connected_components.hpp>
#endif

#ifdef ENABLE_NWGRAPH
#include "nwgraph/algorithms/connected_components.hpp"
#include "nwgraph/experimental/algorithms/connected_components.hpp"
#include "nwgraph/edge_list.hpp"
#include "nwgraph/adjacency.hpp"

template <nw::graph::adjacency_list_graph Graph, typename T>
auto nw_bfs_cc(Graph& A, std::vector<T>& component_ids) {
  size_t N = A.size();
  std::vector<bool> visited(N, false);
  T component_counter = 0;
  std::fill(component_ids.begin(), component_ids.end(), std::numeric_limits<T>::max());
  for (size_t vtx = 0; vtx < N; ++vtx) {
    if (!visited[vtx]) {
      visited[vtx] = true;
      component_ids[vtx] = component_counter;
      if (A[vtx].size() == 0) continue;
      nw::graph::bfs_edge_range3 ranges(A, vtx);
      for (auto ite = ranges.begin(); ite != ranges.end(); ++ite) {
        auto v = nw::graph::target(A, *ite);
        visited[v] = true;
        component_ids[v] = component_counter;
      }
      ++component_counter;
    }
  }
  return component_counter;
}
#endif

namespace graphbench {
void run_graphv2_cc(
    triplet_matrix<uint32_t, int32_t>& matrix,
    uint32_t& max_id,
    parameters_t& parameters,
    std::ofstream& log);

#ifdef ENABLE_GRAPHV3
void run_graphv3_cc(
    triplet_matrix<uint32_t, int32_t>& matrix,
    uint32_t max_id,
    parameters_t& parameters,
    std::ofstream& log);
#endif
}

int main(int argc, char** argv) {
  using namespace graphbench;

  parameters_t parameters(argc, argv);
  using IdxType  = uint32_t;
  using EIdxType = uint32_t;
  using ValType  = int32_t;
  triplet_matrix<IdxType, ValType> matrix;
  IdxType max_id;

  std::ofstream log;
  if (!parameters.log_filename.empty()) {
    log.open(parameters.log_filename, std::ios_base::app);
  }
  if (parameters.gap_trials == std::numeric_limits<std::size_t>::max()) {
    parameters.gap_trials = 16;
  }
  if (parameters.read_binary) {
    max_id = read_binary<EIdxType>(matrix, parameters.binary_filename);
  } else {
    std::filesystem::path graph = parameters.matrix_filename;
    std::cout << "Graph path: " << graph << std::endl;

    if (!std::filesystem::exists(graph)) {
      std::cerr << "Error: File not found at path " << graph << std::endl;
      return 1;
    }

    try {
      std::vector<std::string> metrics;
      graphbench::state bench(metrics, 1);
      auto f = [&]() -> void { load_mat_file(graph, matrix); };
      bench.execute(f);
      std::cout << "Matrix Read Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
    } catch (const std::exception& e) {
      std::cerr << "Exception caught: " << e.what() << std::endl;
      return 1;
    }
    std::cout << "Matrix loaded successfully: " << parameters.matrix_dataset << std::endl;

    if (parameters.need_undirected) {
      try {
        std::vector<std::string> metrics;
        graphbench::state bench(metrics, 1);
        auto f = [&]() -> void { make_symmetric<EIdxType>(matrix); };
        bench.execute(f);
        std::cout << "Make Symmetric Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
      } catch (const std::exception& e) {
        std::cerr << "Exception caught: " << e.what() << std::endl;
        return 1;
      }
    }
  }

  // graph-v2: sorts edges, builds CSR, runs CC, re-exports sorted triplet, frees CSR
  std::cout << "Converting to GraphV2" << std::endl;
  try {
    run_graphv2_cc(matrix, max_id, parameters, log);
  } catch (const std::exception& e) {
    std::cerr << "Exception caught in GRAPHV2 CC: " << e.what() << std::endl;
    return 1;
  }

  EIdxType M = static_cast<EIdxType>(matrix.rows.size());
  size_t components = 0;

  #ifdef ENABLE_BGL
  if (!parameters.skip_bgl) {
    std::cout << "Converting to BGL" << std::endl;
    typedef std::pair<IdxType, IdxType> Edge;
    typedef boost::compressed_sparse_row_graph<boost::directedS, boost::no_property, boost::no_property> graph_t;

    graph_t boost_g;
    try {
      std::vector<Edge> edge_list;
      edge_list.reserve(M);
      for (EIdxType i = 0; i < M; ++i) {
        edge_list.push_back({matrix.rows[i], matrix.cols[i]});
      }
      graph_t temp(boost::edges_are_sorted, edge_list.begin(), edge_list.end(), max_id + 1);
      std::exchange(edge_list, {});
      boost_g.assign(temp);
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in BGL CC: " << e.what() << std::endl;
      return 1;
    }

    try {
      std::vector<size_t> component(max_id + 1);
      auto f = [&]() -> void {
        components = boost::connected_components(boost_g, &component[0]);
      };
      if (parameters.warmup_cache) f();
      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state bench(metrics, parameters.gap_trials);
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "CC Elapsed Time: " << time << " (ms), components: " << components << std::endl;
        if (log.is_open()) {
          log << "CC,BGL," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << "," << components << std::endl;
        }
      }
      std::exchange(boost_g, {});
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in BGL CC: " << e.what() << std::endl;
      return 1;
    }
  }
  #endif

#ifdef ENABLE_GRAPHV3
  std::cout << "Converting to GraphV3" << std::endl;
  try {
    run_graphv3_cc(matrix, max_id, parameters, log);
  } catch (const std::exception& e) {
    std::cerr << "Exception caught in GRAPHV3 CC: " << e.what() << std::endl;
    return 1;
  }
#endif

#ifdef ENABLE_NWGRAPH
  if (!parameters.skip_nwgraph) {
    std::cout << "Converting to NWGraph" << std::endl;
    nw::graph::edge_list<nw::graph::directedness::undirected> nw_el;
    nw::graph::adjacency<0> nw_g(max_id + 1);
    nw::graph::adjacency<1> nw_gt;
    try {
      nw_el.reserve(M);
      nw_el.open_for_push_back();
      for (EIdxType i = 0; i < M; ++i) {
        nw_el.push_back(matrix.rows[i], matrix.cols[i]);
      }
      nw_el.close_for_push_back();
      nw::graph::push_back_fill(nw_el, nw_g);
      nw_el.clear();
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in NWGraph conversion: " << e.what() << std::endl;
      return 1;
    }

    std::cout << "Starting NWGraph Afforest_CC" << std::endl;
    try {
      auto f = [&] -> void {
        auto component = nw::graph::afforest(std::execution::seq, nw_g, nw_gt);
        std::unordered_set<IdxType> componentIds;
        for (IdxType vtx = 0; vtx < max_id + 1; ++vtx) {
          componentIds.insert(component[vtx].load());
        }
        components = componentIds.size();
      };
      if (parameters.warmup_cache) f();
      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state bench(metrics, parameters.gap_trials);
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "CC Elapsed Time: " << time << " (ms), components: " << components << std::endl;
        if (log.is_open()) {
          log << "Afforest_CC,NWGRAPH," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << "," << components << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in NWGRAPH Afforest CC: " << e.what() << std::endl;
      return 1;
    }
  }
#endif
  return 0;
}
