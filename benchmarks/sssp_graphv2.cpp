#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/convert_graphv2.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/views/incidence.hpp"
#include "graph/algorithm/dijkstra_shortest_paths.hpp"

using distance_t = std::uint64_t;

template <graph::index_adjacency_list Graph, class Weight>
static auto dijkstra_verifier(Graph&& graph, graph::vertex_id_t<Graph> N, graph::vertex_id_t<Graph> source, Weight&& weight) {
  using vertex_id_type = graph::vertex_id_t<Graph>;
  std::vector<distance_t> dist(N, std::numeric_limits<distance_t>::max());
  auto qcompare = [&dist](vertex_id_type a, vertex_id_type b) {
    return dist[static_cast<size_t>(a)] > dist[static_cast<size_t>(b)];
  };
  using Queue = std::priority_queue<vertex_id_type, std::vector<vertex_id_type>, decltype(qcompare)>;
  Queue mq(qcompare);
  mq.emplace(source);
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
static bool SSSPVerifier(Graph&& graph, graph::vertex_id_t<Graph> source, Dist&& dist, bool verbose, Weight weight, int trial) {
  auto oracle = dijkstra_verifier(graph, dist.size(), source, weight);
  if (std::equal(dist.begin(), dist.end(), oracle.begin())) {
    std::cout << "graph-v2: verification passed " << trial << "\n";
    return true;
  }
  std::cerr << "graph-v2: verification failed " << trial << "\n";
  if (verbose) {
    int maxPrint = 10, count = 0;
    for (std::size_t i = 0, e = dist.size(); i != e && count < maxPrint; ++i) {
      if (dist[i] != oracle[i]) {
        std::cout << "failed: " << i << " " << dist[i] << " " << oracle[i] << "\n";
        ++count;
      }
    }
  }
  return false;
}

namespace graphbench {

void run_graphv2_sssp(
    triplet_matrix<uint32_t, int>& matrix,
    uint32_t& max_id,
    parameters_t& parameters,
    array_matrix<uint32_t>& source_vec,
    std::ofstream& log)
{
  using IdxType  = uint32_t;
  using EIdxType = uint32_t;
  using ValType  = int;
  using graph_type = graph::container::compressed_graph<ValType, void, void, IdxType, EIdxType>;

  graph_type g;
  max_id = sort_edges<EIdxType>(matrix);
  convert_csr(matrix, g);

  EIdxType M = matrix.vals.size();
  std::exchange(matrix.vals, {});
  std::exchange(matrix.rows, {});
  std::exchange(matrix.cols, {});

  auto weight = [&g](graph::edge_reference_t<graph_type> uv) -> ValType { return graph::edge_value(g, uv); };

  if (!parameters.skip_graphv2) {
    try {
      auto source_id = source_vec.vals.begin();
      std::vector<distance_t> distance(max_id + 1, 0);
      int source_num = 1;
      auto f = [&]() -> void {
        graph::init_shortest_paths(distance);
        graph::dijkstra_shortest_distances(g, *source_id, distance, weight);
        if (parameters.verify) {
          SSSPVerifier(g, *source_id, std::forward<decltype(distance)>(distance), false, weight, source_num++);
        }
        ++source_id;
      };
      if (parameters.warmup_cache) f();
      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state bench(metrics, std::min(parameters.gap_trials, source_vec.vals.size()));
        source_id = source_vec.vals.begin();
        source_num = 1;
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "SSSP_Dijkstra Elapsed Time: " << time << " (ms)" << std::endl;
        if (log.is_open()) {
          log << "SSSP_Dijkstra,GRAPHV2," << (parameters.run_title.empty() ? "" : parameters.run_title)
              << "," << parameters.gap_trials << "," << time << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in GRAPHV2 SSSP: " << e.what() << std::endl;
      throw;
    }
  }

  // Re-export CSR back to triplet with edge weights for downstream libraries
  matrix.rows.reserve(M);
  matrix.cols.reserve(M);
  matrix.vals.reserve(M);
  for (IdxType uid = 0; uid <= max_id; ++uid) {
    for (auto&& [vid, uv] : graph::views::incidence(g, uid)) {
      matrix.rows.push_back(uid);
      matrix.cols.push_back(vid);
      matrix.vals.push_back(graph::edge_value(g, uv));
    }
  }
  g = graph_type{};
}

} // namespace graphbench
