#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include <utility>
#include <algorithm>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/views/incidence.hpp"
#include "graph/views/breadth_first_search.hpp"
#include <cassert>
#include <map>

#ifdef ENABLE_BGL
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/compressed_sparse_row_graph.hpp>
#include <boost/graph/graph_traits.hpp>
#include <boost/graph/breadth_first_search.hpp>
#endif

#include "nwgraph/algorithms/bfs.hpp"
#include "nwgraph/edge_list.hpp"
#include "nwgraph/adjacency.hpp"

int main(int argc, char** argv) {
  using namespace graphbench;

  // ... I/O parameters, mtx, etc.
  parameters_t parameters(argc, argv);
  using IdxType = uint32_t;
  using EIdxType = uint32_t;
  using ValType = int32_t;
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
  }
  
  using graph_type     = graph::container::compressed_graph<void, void, void, IdxType, EIdxType>;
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
  
  if (!parameters.skip_graphv2) {
  std::cout << "Starting GRAPHV2 BFS" << std::endl;
  try {
    auto source_id = source_vec.vals.begin();
    std::vector<std::string> metrics;

    std::vector<vertex_id_type> parents(max_id + 1, std::numeric_limits<vertex_id_type>::max());
    auto                     f = [&]() -> void {
      auto bfs = graph::edges_breadth_first_search_view<graph_type,void,true>(g, *source_id);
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
      graphbench::state        bench(metrics, std::min(parameters.gap_trials, source_vec.vals.size()));
      
      source_id = source_vec.vals.begin();

      // Benchmark: simple interface.
      bench.execute(f);
      auto time = bench.get_elapsed_time_ms();
      std::cout << "BFS Elapsed Time: " << time << " (ms)" << std::endl;
      if ( log.is_open() ) {
          log << "BFS,GRAPHV2," << (parameters.run_title.empty() ? "" : parameters.run_title)
          << ","<< parameters.gap_trials << "," << time << std::endl;
        }
    }
  } catch (const std::exception& e) {
    std::cerr << "Exception caught in GRAPHV2 BFS: " << e.what() << std::endl;
    return 1;
  }
  }
  
  #ifdef ENABLE_BGL
  if (!parameters.skip_bgl) {
  std::cout << "BGL was enabled" << std::endl;
  typedef std::pair<IdxType, IdxType> Edge;
  typedef boost::compressed_sparse_row_graph<boost::directedS, boost::no_property, boost::no_property> graph_t;
  typedef boost::graph_traits<graph_t>::vertex_descriptor Vertex;

  std::vector<Edge> edge_list;
  graph_t boost_g;
  try {
    for (IdxType uid = 0; uid <= max_id; ++uid) {
      for (auto&& [vid, uv] : graph::views::incidence(g, uid)) {
        edge_list.push_back(std::make_pair(uid, vid));
      }
    }

    graph_t temp(boost::edges_are_unsorted, edge_list.begin(), edge_list.end(), max_id + 1);
    //std::vector<Edge> dummy_el;
    std::exchange(edge_list, {});
    boost_g.assign(temp);  
  } catch (const std::exception& e) {
      std::cerr << "Exception caught in BGL conversion: " << e.what() << std::endl;
      return 1;
  }

  std::cout << "Starting BGL BFS" << std::endl;
  std::vector<Vertex> parents(boost::num_vertices(boost_g));
  try {
    auto source_id = source_vec.vals.begin();
    auto vis = boost::make_bfs_visitor(boost::record_predecessors(parents.data(), boost::on_tree_edge{}));
    auto f = [&] -> void {
      Vertex s = boost::vertex(*source_id, boost_g);
      boost::breadth_first_search(boost_g, s, boost::visitor(vis));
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
      std::cout << "BFS Elapsed Time: " << time << " (ms)" << std::endl;
      if ( log.is_open() ) {
        log << "BFS,BGL," << (parameters.run_title.empty() ? "" : parameters.run_title)
        << ","<< parameters.gap_trials << "," << time << std::endl;
      }
    }
  } catch (const std::exception& e) {
    std::cerr << "Exception caught in BGL BFS: " << e.what() << std::endl;
      return 1;
  }
  graph_t empty;
  boost_g.assign(empty);
  }
  #endif

  if (!parameters.skip_nwgraph) {
  std::cout << "Converting to NWGraph" << std::endl;
  nw::graph::edge_list<nw::graph::directedness::directed> nw_el;
  nw::graph::adjacency<1> nw_g;
  try {
    nw_el.reserve(M);
    nw_el.open_for_push_back();
  
    for (IdxType uid = 0; uid <= max_id; ++uid) {
      for (auto&& [vid, uv] : graph::views::incidence(g, uid)) {
        nw_el.push_back(uid, vid);
      }
    }
    nw_el.close_for_push_back();
    auto temp = nw::graph::adjacency<1>(nw_el);
    nw_el.clear();
    nw_g = temp;
  } catch (const std::exception& e) {
      std::cerr << "Exception caught in NWGraph conversion: " << e.what() << std::endl;
      return 1;
  }

  std::cout << "Starting NWGraph BFS" << std::endl;
  try {
    auto source_id = source_vec.vals.begin();
    auto f = [&] -> void {
      auto parents = nw::graph::bfs(nw_g, *source_id);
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
      std::cout << "BFS Elapsed Time: " << time << " (ms)" << std::endl;
      if ( log.is_open() ) {
        log << "BFS,NWGRAPH," << (parameters.run_title.empty() ? "" : parameters.run_title)
        << ","<< parameters.gap_trials << "," << time << std::endl;
      }
    }
  } catch (const std::exception& e) {
    std::cerr << "Exception caught in NWGRAPH BFS: " << e.what() << std::endl;
      return 1;
  }
  }
  return 0;
}
