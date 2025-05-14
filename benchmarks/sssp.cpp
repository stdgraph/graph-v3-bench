#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include <utility>
#include <algorithm>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/views/incidence.hpp"
#include "graph/algorithm/dijkstra_shortest_paths.hpp"
#include <cassert>
#include <map>

#ifdef ENABLE_BGL
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/compressed_sparse_row_graph.hpp>
#include <boost/graph/graph_traits.hpp>
#include <boost/graph/dijkstra_shortest_paths.hpp>
#endif

#include "nwgraph/algorithms/dijkstra.hpp"
#include "nwgraph/algorithms/delta_stepping.hpp"
#include "nwgraph/edge_list.hpp"
#include "nwgraph/adjacency.hpp"
#include "nwgraph/util/make_priority_queue.hpp"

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
    std::cout << "graph-v2: verification passed " << trial << "\n";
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

/// Basic sequential sssp (Dijkstra) copied from GAP benchmark suite.                                                                                                                      
template <typename distance_t, nw::graph::adjacency_list_graph Graph, class Weight>
static auto nwgraph_dijkstra(const Graph& graph, nw::graph::vertex_id_t<Graph> source,
  Weight weight = [](auto& e) -> auto& { return std::get<1>(e); }) {
  using vertex_id_type = nw::graph::vertex_id_t<Graph>;


  // Distances                                                                                                                                                                             
  std::vector<distance_t> dist(nw::graph::num_vertices(graph), std::numeric_limits<distance_t>::max());
  
  // Workqueue                                                                                                                                                                             
  //  using WN = std::tuple<vertex_id_type, distance_t>;                                                                                                                                   
  //  auto mq  = nw::graph::make_priority_queue<WN>([](const WN& a, const WN& b) { return std::get<1>(a) > std::get<1>(b); });                                                             
  auto mq  = nw::graph::make_priority_queue<vertex_id_type>([&dist](const vertex_id_type& a, vertex_id_type& b) {
                                                              return dist[a] > dist[b];
                                                            });
  mq.emplace(source);
  dist[source] = 0;

  while (!mq.empty()) {
    auto u = mq.top();    // don't capture auto&& references here                                                                                                                          
    mq.pop();
    for (auto&& elt : graph[u]) {
      auto&& v = nw::graph::target(graph, elt);
      auto&& w = weight(elt);
      //assert(w > 0);                                                                                                                                                                     
      //assert(td < td + w);                                                                                                                                                               
      auto tw = dist[u] + w;
      if (tw < dist[v]) {
        dist[v] = tw;
        mq.emplace(v);
      }
    }
  }
  return dist;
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

  bool verify_verbose = false;
  
  std::ofstream log;
  if (!parameters.log_filename.empty()) {
    log.open(parameters.log_filename, std::ios_base::app);
  }
  if (parameters.gap_trials == std::numeric_limits<std::size_t>::max()) {
    parameters.gap_trials = 64;
  }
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
      std::cerr << "Exception caught in matrix read: " << e.what() << std::endl;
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
    std::cerr << "Exception caught in CSR conversion: " << e.what() << std::endl;
    return 1;
  }

  std::cout << "CSR converted successfully" << std::endl;
  EIdxType M = matrix.vals.size();
  std::exchange(matrix.vals, {});
  std::exchange(matrix.rows, {});
  std::exchange(matrix.cols, {});

  std::filesystem::path sources = parameters.sources_filename;
  array_matrix<vertex_id_type> source_vec;
  if (std::filesystem::exists(sources)) {
    std::cout << "Sources path: " << sources << std::endl;
    try {
        load_vec_file(sources, source_vec);
    } catch (const std::exception& e) {
      std::cerr << "Exception caught reading sources: " << e.what() << std::endl;
      return 1;
    }
  }
  else {
    source_vec.vals.push_back(0);
  }

  auto weight = [&g](graph::edge_reference_t<graph_type> uv) -> ValType { return graph::edge_value(g, uv); };
  if (!parameters.skip_graphv2) {
  try {
    auto source_id = source_vec.vals.begin();
    std::vector<distance_t> distance(max_id + 1, 0);
    int source_num = 1;
      
    auto f = [&]() -> void {
      graph::init_shortest_paths(distance);
      graph::dijkstra_shortest_distances(g, *source_id, distance, weight);
      if ( parameters.verify ) {
        SSSPVerifier(g, *source_id, std::forward<decltype(distance)>(distance), verify_verbose, weight, source_num++ );
      }
      ++source_id;
    };

    if (parameters.warmup_cache) {
      f();
    }

    for (size_t i = 0; i < parameters.num_runs; ++i) {
      std::vector<std::string> metrics;
      graphbench::state        bench(metrics, std::min(parameters.gap_trials, source_vec.vals.size()));
      
      source_id = source_vec.vals.begin();
      source_num = 1;

      // Benchmark: simple interface.
      bench.execute(f);
      auto time = bench.get_elapsed_time_ms();
      std::cout << "SSSP_Dijkstra Elapsed Time: " << time << " (ms)" << std::endl;
      if ( log.is_open() ) {
          log << "SSSP_Dijkstra,GRAPHV2," << (parameters.run_title.empty() ? "" : parameters.run_title)
          << ","<< parameters.gap_trials << "," << time << std::endl;
        }
    }
  } catch (const std::exception& e) {
    std::cerr << "Exception caught in GRAPHV2 SSSP: " << e.what() << std::endl;
    return 1;
  }
  }

  #ifdef ENABLE_BGL
  if (!parameters.skip_bgl) {
  std::cout << "BGL was enabled" << std::endl;
  typedef std::pair<IdxType, IdxType> Edge;
  typedef boost::compressed_sparse_row_graph<boost::directedS, boost::no_property, boost::property<boost::edge_weight_t, distance_t>> graph_t;
  typedef boost::graph_traits<graph_t>::vertex_descriptor Vertex;

  graph_t boost_g;
  std::vector<Edge> edge_list;
  std::vector<distance_t> weights;
  std::cout << "Reserving" << std::endl;
  edge_list.reserve(M);
  std::cout << "reserved edge_list" << std::endl;
  weights.reserve(M);
  std::cout << "reserved weight" << std::endl;

  try {
    for (IdxType uid = 0; uid <= max_id; ++uid) {
      for (auto&& [vid, uv] : graph::views::incidence(g, uid)) {
        edge_list.push_back(std::make_pair(uid, vid));
        weights.push_back(weight(uv));
      }
    }
    std::cout << "done push back" << std::endl;
    if (!parameters.verify && parameters.skip_nwgraph) {
      //g.clear();
      std::cout << "try to clear memory of g" << std::endl;
      std::exchange(g, {});
    }
    graph_t temp(boost::edges_are_sorted, edge_list.begin(), edge_list.end(), &weights[0], max_id + 1);
    std::cout << "created temp" << std::endl;
    std::exchange(edge_list, {});
    boost_g.assign(temp);
  } catch (const std::exception& e) {
      std::cerr << "Exception caught in BGL conversion: " << e.what() << std::endl;
      return 1;
  }
    
    std::cout << "created boost graph" << std::endl;
    
    std::vector<distance_t> d(boost::num_vertices(boost_g));
    
    try {
      auto source_id = source_vec.vals.begin();
      int source_num = 1;

      auto f = [&]() -> void {
        //std::fill(d.begin(), d.end(), 0);
        Vertex s = boost::vertex(*source_id, boost_g);

        boost::dijkstra_shortest_paths(boost_g, s,
                                      boost::distance_map(
                                      boost::make_iterator_property_map(d.begin(),
                                      get(boost::vertex_index, boost_g))).weight_map(
                                        boost::make_iterator_property_map(weights.begin(),
                                      get(boost::edge_index, boost_g)))
                                      );
                                      //get(boost::vertex_index, boost_g))).weight_map(weightmap));
        if ( parameters.verify ) {
          SSSPVerifier(g, *source_id, std::forward<decltype(d)>(d), verify_verbose, weight, source_num++ );
        }
        ++source_id;
      };

      if (parameters.warmup_cache) {
        for (size_t i = 0; i < parameters.gap_trials; ++i) {
          f();
        }
      }

      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state        bench(metrics, std::min(parameters.gap_trials, source_vec.vals.size()));
        
        source_id = source_vec.vals.begin();

        // Benchmark: simple interface.
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "SSSP_Dijkstra Elapsed Time: " << time << " (ms)" << std::endl;
        if ( log.is_open() ) {
          log << "SSSP_Dijkstra,BGL," << (parameters.run_title.empty() ? "" : parameters.run_title)
          << ","<< parameters.gap_trials << "," << time << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in BGL SSSP_Dijkstra: " << e.what() << std::endl;
      return 1;
    }
    std::exchange(boost_g, {});
  }
  #endif

  if (!parameters.skip_nwgraph) {
    std::cout << "Converting to NWGraph" << std::endl;
    nw::graph::edge_list<nw::graph::directedness::directed, distance_t> nw_el;
    nw::graph::adjacency<0, distance_t> nw_g(max_id+1);
    try {
      nw_el.reserve(M);
      nw_el.open_for_push_back();
    
      for (IdxType uid = 0; uid <= max_id; ++uid) {
        for (auto&& [vid, uv] : graph::views::incidence(g, uid)) {
          nw_el.push_back(uid, vid, weight(uv));
        }
      }
      nw_el.close_for_push_back();
      //auto temp = nw::graph::adjacency<0, distance_t>(nw_el);
      nw::graph::push_back_fill(nw_el, nw_g);
      nw_el.clear();
      std::exchange(nw_el, {});
      //nw_g = temp;
    } catch (const std::exception& e) {
        std::cerr << "Exception caught in NWGraph conversion: " << e.what() << std::endl;
        return 1;
    }
  
    std::cout << "Starting NWGraph SSSP_Dijkstra" << std::endl;
    try {
      auto nw_weight = [](auto& e) -> auto& { return std::get<1>(e); };
      auto source_id = source_vec.vals.begin();
      int source_num = 1;
      
      auto f = [&] -> void {
        auto distance = nwgraph_dijkstra<distance_t,decltype(nw_g),decltype(nw_weight)>(nw_g, *source_id, nw_weight);
        if ( parameters.verify ) {
          SSSPVerifier(g, *source_id, std::forward<decltype(distance)>(distance), verify_verbose, weight, source_num++ );
        }
        ++source_id;
      };
  
      if (parameters.warmup_cache) {
        for (size_t i = 0; i < parameters.gap_trials; ++i) {
          f();
        }
      }
  
      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state        bench(metrics, std::min(parameters.gap_trials, source_vec.vals.size()));
        
        source_id = source_vec.vals.begin();
  
        // Benchmark: simple interface.
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "SSSP_Dijkstra Elapsed Time: " << time << " (ms)" << std::endl;
        if ( log.is_open() ) {
          log << "SSSP_Dijkstra,NWGRAPH," << (parameters.run_title.empty() ? "" : parameters.run_title)
          << ","<< parameters.gap_trials << "," << time << std::endl;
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
      int source_num = 1;
      
      auto f = [&] -> void {
        auto distance = nw::graph::delta_stepping<distance_t>(nw_g, *source_id, parameters.delta, nw_weight);
        if ( parameters.verify ) {
          SSSPVerifier(g, *source_id, std::forward<decltype(distance)>(distance), verify_verbose, weight, source_num++ );
        }
        ++source_id;
      };
  
      if (parameters.warmup_cache) {
        for (size_t i = 0; i < parameters.gap_trials; ++i) {
          f();
        }
      }
  
      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state        bench(metrics, std::min(parameters.gap_trials, source_vec.vals.size()));
        
        source_id = source_vec.vals.begin();
  
        // Benchmark: simple interface.
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "SSSP_Dijkstra Elapsed Time: " << time << " (ms)" << std::endl;
        if ( log.is_open() ) {
          log << "SSSP_DeltaStep,NWGRAPH," << (parameters.run_title.empty() ? "" : parameters.run_title)
          << ","<< parameters.gap_trials << "," << time << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in NWGRAPH SSSP_DeltaStep: " << e.what() << std::endl;
        return 1;
    }
  }
  return 0;
}
