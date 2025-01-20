#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include <utility>
#include <algorithm>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/algorithm/dijkstra_shortest_paths.hpp"
#include <cassert>
#include <map>

using distance_t = std::uint64_t;
/// Basic sequential sssp (Dijkstra) copied from GAP benchmark suite.                                                                                                                  
template <graph::index_adjacency_list Graph, class Weight>
static auto dijkstra_verifier(Graph&& graph, graph::vertex_id_t<Graph> N, graph::vertex_id_t<Graph> source, Weight&& weight ) {
  using vertex_id_type = graph::vertex_id_t<Graph>;

  // Distances                                                                                                                                                                         
  std::vector<distance_t> dist(N, std::numeric_limits<distance_t>::max());
  auto qcompare = [&dist](vertex_id_type a, vertex_id_type b) {
    return dist[static_cast<size_t>(a)] > dist[static_cast<size_t>(b)];
  };
  using Queue = std::priority_queue<vertex_id_type, std::vector<vertex_id_type>, decltype(qcompare)>;
  Queue mq(qcompare);
  mq.emplace( source );

  dist[source] = 0;
  while (!mq.empty()) {
    vertex_id_type uid = mq.top();                                                                                                                    
    mq.pop();
    for (auto&& [vid, uv, w] : graph::views::incidence(graph, uid, weight)) {                                                                                                                                                     
      auto tw = dist[uid] + w;
      if (tw < dist[vid]) {
        dist[vid] = tw;
        mq.emplace(vid);
      }
    }
  }
  return dist;
}

template <graph::index_adjacency_list Graph, class Dist, class Weight>
static bool SSSPVerifier(Graph&& graph, graph::vertex_id_t<Graph> source, Dist&& dist, bool verbose,
Weight weight, int trial ) {

  auto oracle = dijkstra_verifier(graph, dist.size( ), source, weight);
  if (std::equal(dist.begin(), dist.end(), oracle.begin())) {
    return true;
  }

  std::cerr << "graph-v2: verification failed " << trial << "\n";

  if (verbose) {
    if (dist.size() != oracle.size()) {
      std::cerr << "graph-v2: verification found different graph sizes\n";
    }

    int maxPrint = 10;
    int count = 0;
    for (std::size_t i = 0, e = dist.size(); i != e && count < maxPrint; ++i) {
      if (dist[i] != oracle[i]) {
        std::cout << "failed: " << i << " " << dist[i] << " " << oracle[i] << "\n";
        ++count;
      }
    }
  }
  return false;
}

int main(int argc, char** argv) {
  using namespace graphbench;

  // ... I/O parameters, mtx, etc.
  parameters_t parameters(argc, argv);
  using IdxType = size_t;
  using EIdxType = size_t;
  using ValType = int;
  triplet_matrix<IdxType, ValType> matrix;
  IdxType max_id;

  if (parameters.read_binary) {
    max_id = read_binary<EIdxType>(matrix, parameters.binary_filename);
  }
  else {
    std::filesystem::path graph = parameters.matrix_filename;
    std::cout << "Graph path: " << graph << std::endl;

    if (!std::filesystem::exists(graph)) {
      std::cerr << "Error: File not found at path " << graph << std::endl;
      return 1;
    }

    try {
      {
        std::vector<std::string> metrics;
        graphbench::state        bench(metrics, 1);
        auto                     f = [&]() -> void { load_mat_file(graph, matrix); };

        // Benchmark: simple interface.
        bench.execute(f);
        std::cout << "Matrix Read Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught: " << e.what() << std::endl;
      return 1;
    }
    std::cout << "Matrix loaded successfully: " << parameters.matrix_dataset << std::endl;

    if (parameters.write_binary) {
      write_binary<EIdxType>(matrix, parameters.binary_filename);
    }
  }

  std::cout << "Finished matrix processing" << std::endl;

  using graph_type     = graph::container::compressed_graph<ValType, void, void, IdxType, EIdxType>;
  using vertex_id_type = graph::vertex_id_t<graph_type>;

  graph_type g;
  try {
    {
      std::vector<std::string> metrics;
      graphbench::state        bench(metrics, 1);
      auto                     f = [&]() -> void { max_id = sort_edges<EIdxType>(matrix); convert_csr(matrix, g); };

      // Benchmark: simple interface.
      bench.execute(f);
      std::cout << "CSR Convert Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
    }
  } catch (const std::exception& e) {
    std::cerr << "Exception caught: " << e.what() << std::endl;
    return 1;
  }

  std::cout << "CSR converted successfully" << std::endl;
  
  std::filesystem::path sources = parameters.sources_filename;
  array_matrix<vertex_id_type> source_vec;
  if (std::filesystem::exists(sources)) {
    std::cout << "Sources path: " << sources << std::endl;
    try {
        load_vec_file(sources, source_vec);
    } catch (const std::exception& e) {
      std::cerr << "Exception caught: " << e.what() << std::endl;
      return 1;
    }
  }
  else {
    source_vec.vals.push_back(0);
  }

  bool verifier = false;

  try {
    {
      std::vector<std::string> metrics;
      std::vector<vertex_id_type> source_ids;
      for (auto& source : source_vec.vals) {
        source_ids.push_back(source);
      }
      graphbench::state        bench(metrics, std::min(parameters.num_runs, source_ids.size()));
      std::vector<distance_t>  distance(max_id + 1, 0);
      auto source_id = source_ids.begin( );
      auto weight = [&g](graph::edge_reference_t<graph_type> uv) -> ValType { return graph::edge_value(g, uv); };
      int trial = 1;
      auto                     f = [&]() -> void {
        graph::init_shortest_paths(distance);
        graph::dijkstra_shortest_distances(g, *source_id, distance, weight);
        if ( verifier ) {
          SSSPVerifier(g, *source_id, std::forward<decltype(distance)>(distance), false, weight, trial++ );
        }
        ++source_id;
      };

      // Benchmark: simple interface.
      bench.execute(f);
      std::cout << "SSSP Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
    }
  } catch (const std::exception& e) {
    std::cerr << "Exception caught: " << e.what() << std::endl;
    return 1;
    }

      
  return 0;
}
