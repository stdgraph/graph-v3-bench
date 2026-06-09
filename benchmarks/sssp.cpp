#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include <utility>
#include <algorithm>
#include <cassert>

#ifdef ENABLE_BGL
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/compressed_sparse_row_graph.hpp>
#include <boost/graph/graph_traits.hpp>
#include <boost/graph/dijkstra_shortest_paths.hpp>
#endif

#ifdef ENABLE_NWGRAPH
#include "nwgraph/algorithms/dijkstra.hpp"
#include "nwgraph/algorithms/delta_stepping.hpp"
#include "nwgraph/edge_list.hpp"
#include "nwgraph/adjacency.hpp"
#include "nwgraph/util/make_priority_queue.hpp"

using distance_t = std::uint64_t;

template <typename distance_t, nw::graph::adjacency_list_graph Graph, class Weight>
static auto nwgraph_dijkstra(const Graph& graph, nw::graph::vertex_id_t<Graph> source,
  Weight weight = [](auto& e) -> auto& { return std::get<1>(e); }) {
  using vertex_id_type = nw::graph::vertex_id_t<Graph>;
  std::vector<distance_t> dist(nw::graph::num_vertices(graph), std::numeric_limits<distance_t>::max());
  auto mq = nw::graph::make_priority_queue<vertex_id_type>([&dist](const vertex_id_type& a, vertex_id_type& b) {
    return dist[a] > dist[b];
  });
  mq.emplace(source);
  dist[source] = 0;
  while (!mq.empty()) {
    auto u = mq.top();
    mq.pop();
    for (auto&& elt : graph[u]) {
      auto&& v = nw::graph::target(graph, elt);
      auto&& w = weight(elt);
      auto tw = dist[u] + w;
      if (tw < dist[v]) { dist[v] = tw; mq.emplace(v); }
    }
  }
  return dist;
}
#else
using distance_t = std::uint64_t;
#endif

namespace graphbench {
void run_graphv2_sssp(
    triplet_matrix<uint32_t, int>& matrix,
    uint32_t& max_id,
    parameters_t& parameters,
    array_matrix<uint32_t>& source_vec,
    std::ofstream& log);

#ifdef ENABLE_GRAPHV3
void run_graphv3_sssp(
    triplet_matrix<uint32_t, int>& matrix,
    uint32_t max_id,
    parameters_t& parameters,
    array_matrix<uint32_t>& source_vec,
    std::ofstream& log);
#endif
}

int main(int argc, char** argv) {
  using namespace graphbench;

  parameters_t parameters(argc, argv);
  using IdxType  = uint32_t;
  using EIdxType = uint32_t;
  using ValType  = int;
  triplet_matrix<IdxType, ValType> matrix;
  IdxType max_id;

  std::ofstream log;
  if (!parameters.log_filename.empty()) {
    log.open(parameters.log_filename, std::ios_base::app);
  }
  if (parameters.gap_trials == std::numeric_limits<std::size_t>::max()) {
    parameters.gap_trials = 64;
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
      std::cerr << "Exception caught in matrix read: " << e.what() << std::endl;
      return 1;
    }
    std::cout << "Matrix loaded successfully: " << parameters.matrix_dataset << std::endl;

    if (parameters.write_binary) {
      write_binary<EIdxType>(matrix, parameters.binary_filename);
    }
  }

  std::cout << "Finished matrix processing" << std::endl;

  std::filesystem::path sources = parameters.sources_filename;
  array_matrix<IdxType> source_vec;
  if (std::filesystem::exists(sources)) {
    std::cout << "Sources path: " << sources << std::endl;
    try {
      load_vec_file(sources, source_vec);
    } catch (const std::exception& e) {
      std::cerr << "Exception caught reading sources: " << e.what() << std::endl;
      return 1;
    }
  } else {
    source_vec.vals.push_back(0);
  }

  // graph-v2: sorts, builds CSR, runs Dijkstra, re-exports with weights, frees CSR
  std::cout << "Converting to GraphV2" << std::endl;
  try {
    run_graphv2_sssp(matrix, max_id, parameters, source_vec, log);
  } catch (const std::exception& e) {
    std::cerr << "Exception caught in GRAPHV2 SSSP: " << e.what() << std::endl;
    return 1;
  }

  // matrix.rows/cols/vals now hold the sorted edge list with edge weights
  EIdxType M = static_cast<EIdxType>(matrix.rows.size());

  #ifdef ENABLE_BGL
  if (!parameters.skip_bgl) {
    std::cout << "Converting to BGL" << std::endl;
    typedef std::pair<IdxType, IdxType> Edge;
    typedef boost::compressed_sparse_row_graph<boost::directedS, boost::no_property, boost::property<boost::edge_weight_t, distance_t>> graph_t;
    typedef boost::graph_traits<graph_t>::vertex_descriptor Vertex;

    graph_t boost_g;
    std::vector<Edge> edge_list;
    std::vector<distance_t> weights;
    edge_list.reserve(M);
    weights.reserve(M);

    try {
      for (EIdxType i = 0; i < M; ++i) {
        edge_list.push_back({matrix.rows[i], matrix.cols[i]});
        weights.push_back(static_cast<distance_t>(matrix.vals[i]));
      }
      graph_t temp(boost::edges_are_sorted, edge_list.begin(), edge_list.end(), &weights[0], max_id + 1);
      std::exchange(edge_list, {});
      boost_g.assign(temp);
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in BGL conversion: " << e.what() << std::endl;
      return 1;
    }

    std::cout << "Converting to BGL graph" << std::endl;
    std::vector<distance_t> d(boost::num_vertices(boost_g));

    try {
      auto source_id = source_vec.vals.begin();
      auto f = [&]() -> void {
        Vertex s = boost::vertex(*source_id, boost_g);
        boost::dijkstra_shortest_paths(boost_g, s,
          boost::distance_map(
            boost::make_iterator_property_map(d.begin(), get(boost::vertex_index, boost_g)))
          .weight_map(
            boost::make_iterator_property_map(weights.begin(), get(boost::edge_index, boost_g))));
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
          log << "SSSP_Dijkstra,BGL," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in BGL SSSP_Dijkstra: " << e.what() << std::endl;
      return 1;
    }
    std::exchange(boost_g, {});
  }
  #endif

#ifdef ENABLE_GRAPHV3
  std::cout << "Converting to GraphV3" << std::endl;
  try {
    run_graphv3_sssp(matrix, max_id, parameters, source_vec, log);
  } catch (const std::exception& e) {
    std::cerr << "Exception caught in GRAPHV3 SSSP: " << e.what() << std::endl;
    return 1;
  }
#endif

#ifdef ENABLE_NWGRAPH
  if (!parameters.skip_nwgraph) {
    std::cout << "Converting to NWGraph" << std::endl;
    nw::graph::edge_list<nw::graph::directedness::directed, distance_t> nw_el;
    nw::graph::adjacency<0, distance_t> nw_g(max_id + 1);
    try {
      nw_el.reserve(M);
      nw_el.open_for_push_back();
      for (EIdxType i = 0; i < M; ++i) {
        nw_el.push_back(matrix.rows[i], matrix.cols[i], static_cast<distance_t>(matrix.vals[i]));
      }
      nw_el.close_for_push_back();
      nw::graph::push_back_fill(nw_el, nw_g);
      nw_el.clear();
      std::exchange(nw_el, {});
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in NWGraph conversion: " << e.what() << std::endl;
      return 1;
    }

    std::cout << "Starting NWGraph SSSP_Dijkstra" << std::endl;
    try {
      auto nw_weight = [](auto& e) -> auto& { return std::get<1>(e); };
      auto source_id = source_vec.vals.begin();
      auto f = [&] -> void {
        auto distance = nwgraph_dijkstra<distance_t, decltype(nw_g), decltype(nw_weight)>(nw_g, *source_id, nw_weight);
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
          log << "SSSP_Dijkstra,NWGRAPH," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in NWGRAPH SSSP_Dijkstra: " << e.what() << std::endl;
      return 1;
    }

    std::cout << "Starting NWGraph SSSP_DeltaStep" << std::endl;
    try {
      auto nw_weight = [](auto& e) -> auto& { return std::get<1>(e); };
      auto source_id = source_vec.vals.begin();
      auto f = [&] -> void {
        auto distance = nw::graph::delta_stepping<distance_t>(nw_g, *source_id, parameters.delta, nw_weight);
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
        std::cout << "SSSP_DeltaStep Elapsed Time: " << time << " (ms)" << std::endl;
        if (log.is_open()) {
          log << "SSSP_DeltaStep,NWGRAPH," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in NWGRAPH SSSP_DeltaStep: " << e.what() << std::endl;
      return 1;
    }
  }
#endif
  return 0;
}
