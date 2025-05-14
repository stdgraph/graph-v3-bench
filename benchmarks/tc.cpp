#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include <utility>
#include <algorithm>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/views/incidence.hpp"
#include "graph/algorithm/tc.hpp"
#include <cassert>
#include <map>

#ifdef ENABLE_BGL
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/compressed_sparse_row_graph.hpp>
#include <boost/graph/graph_traits.hpp>
#endif

#include "nwgraph/algorithms/triangle_count.hpp"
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
    parameters.gap_trials = 3;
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
      std::cerr << "Exception caught: " << e.what() << std::endl;
      return 1;
    }
    std::cout << "Matrix loaded successfully: " << parameters.matrix_dataset << std::endl;
    
    if (parameters.need_undirected) {
      try {
        std::vector<std::string> metrics;
        graphbench::state        bench(metrics, 1);
        auto                     f = [&]() -> void { make_symmetric<EIdxType>(matrix); };

        bench.execute(f);
        std::cout << "Make Symmetric Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
      } catch (const std::exception& e) {
        std::cerr << "Exception caught: " << e.what() << std::endl;
        return 1;
      }
    }
    
    if (parameters.write_binary) {
      write_binary<EIdxType>(matrix, parameters.binary_filename);
    }
  }

  std::cout << "Finished matrix processing" << std::endl;
  
  using graph_type     = graph::container::compressed_graph<void, void, void, IdxType, EIdxType>;
  using vertex_id_type = graph::vertex_id_t<graph_type>;

  graph_type g;
  try {
    {
      std::vector<std::string> metrics;
      graphbench::state        bench(metrics, 1);
      auto                     f = [&]() -> void { max_id = sort_edges<EIdxType>(matrix, 1); convert_csr(matrix, g, 1); };

      // Benchmark: simple interface.
      bench.execute(f);
      std::cout << "CSR Convert Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
    }
  } catch (const std::exception& e) {
    std::cerr << "Exception caught: " << e.what() << std::endl;
    return 1;
  }

  std::cout << "CSR converted successfully" << std::endl;

  EIdxType M = matrix.vals.size();
  std::exchange(matrix.vals, {});
  std::exchange(matrix.cols, {});
  std::exchange(matrix.rows, {});

  size_t count = 0;
  if (!parameters.skip_graphv2) {
  try {
    {
      auto f = [&]() -> void {
        count = graph::triangle_count(g);
      };
      if (parameters.warmup_cache) {
        f();
      }

      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state        bench(metrics, parameters.gap_trials);
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "TC Elapsed Time: " << time <<
        " (ms), triangles: " << count << std::endl;
        if ( log.is_open() ) {
          log << "TC,GRAPHV2," << (parameters.run_title.empty() ? "" : parameters.run_title)
          << ","<< parameters.gap_trials << "," << time << "," << count << std::endl;
        }
      } 
    }
  } catch (const std::exception& e) {
    std::cerr << "Exception caught in GRAPHV2 TC: " << e.what() << std::endl;
    return 1;
  }
  }

  #ifdef ENABLE_BGL
    if (!parameters.skip_bgl) {
    std::cout << "BGL was enabled" << std::endl;
    typedef std::pair<IdxType, IdxType> Edge;
    typedef boost::compressed_sparse_row_graph<boost::directedS, boost::no_property, boost::no_property> graph_t;
    typedef boost::graph_traits <graph_t>::vertex_descriptor Vertex;

    graph_t boost_g;
    try {
      std::vector<Edge> edge_list;
      for (IdxType uid = 0; uid <= max_id; ++uid) {
	      for (auto&& [vid, uv] : graph::views::incidence(g, uid)) {
	        edge_list.push_back(std::make_pair(uid, vid));
	      }
      }
      
      graph_t temp(boost::edges_are_sorted, edge_list.begin(), edge_list.end(), max_id + 1);
      std::exchange(edge_list, {});
      boost_g.assign(temp);
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in BGL conversion: " << e.what() << std::endl;
      return 1;
    }
    
    auto tc = [&]() -> size_t {
    size_t triangles = 0;
    //std::cout << "start tc" << std::endl;
    for (IdxType uid = 0; uid < max_id; ++uid) {
      //std::cout << "row " << uid << std::endl;
      Vertex u = boost::vertex(uid, boost_g);
      std::pair<boost::graph_traits<graph_t>::out_edge_iterator,
                 boost::graph_traits<graph_t>::out_edge_iterator>
            u_neighbors = boost::out_edges(u, boost_g);
      
      auto i = u_neighbors.first;
      auto ie = u_neighbors.second;
      while (i < ie) {
        IdxType vid = boost::target(*i, boost_g);
        Vertex v = boost::vertex(vid, boost_g);
        std::pair<boost::graph_traits<graph_t>::out_edge_iterator,
                 boost::graph_traits<graph_t>::out_edge_iterator>
            v_neighbors = boost::out_edges(v, boost_g);
            
            /*auto u_neighbors2 = boost::out_edges(u, boost_g);
            auto i2 = u_neighbors2.first;
            i2 += (i - u_neighbors.first);*/
            auto i2 = i;
            auto j = v_neighbors.first;
            auto je = v_neighbors.second;

            while (i2 < ie && j < je) {
              IdxType wid1 = boost::target(*i2, boost_g);
              IdxType wid2 = boost::target(*j, boost_g);
              if (wid1 < wid2) {
                ++i2;
              } else if (wid2 < wid1) {
                ++j;
	      } else {
                ++triangles;
                ++i2;
                ++j;
              }
            }
            ++i;
      }
      /*for (auto it = edge_range.first; it != edge_range.second; ++it) {
          int col = boost::target(*it, boost_g);
          std::cout << col << std::endl;
      }*/
    }
    //std::cout << "finish tc" << std::endl;
    return triangles;
    };

    auto f = [&]() -> void { 
      count = tc();
    };
    if (parameters.warmup_cache) {
      f();
    }

    for (size_t i = 0; i < parameters.num_runs; ++i) {
      std::vector<std::string> metrics;
      graphbench::state        bench(metrics, parameters.gap_trials);
      bench.execute(f);
      auto time = bench.get_elapsed_time_ms();
      std::cout << "TC Elapsed Time: " << time <<
      " (ms), triangles: " << count << std::endl;
      if ( log.is_open() ) {
        log << "TC,BGL," << (parameters.run_title.empty() ? "" : parameters.run_title)
        << "," << parameters.gap_trials << "," << time << "," << count << std::endl;
      }
    }
    std::exchange(boost_g, {});
  }
  #endif
  

  if (!parameters.skip_nwgraph) {
  std::cout << "Converting to NWGraph" << std::endl;
  nw::graph::edge_list<nw::graph::directedness::undirected> nw_el;
  nw::graph::adjacency<0> nw_g(max_id+1);
  try {
    nw_el.reserve(M);
    nw_el.open_for_push_back();
  
    for (IdxType uid = 0; uid <= max_id; ++uid) {
      for (auto&& [vid, uv] : graph::views::incidence(g, uid)) {
        nw_el.push_back(uid, vid);
      }
    }
    nw_el.close_for_push_back();
    
    nw::graph::swap_to_triangular<0>(nw_el, nw::graph::succession::successor);
    nw::graph::lexical_sort_by<0>(nw_el);
    nw::graph::uniq(nw_el);
    nw::graph::remove_self_loops(nw_el);
    nw::graph::push_back_fill(nw_el, nw_g);
    nw_el.clear();
  } catch (const std::exception& e) {
      std::cerr << "Exception caught in NWGraph conversion: " << e.what() << std::endl;
      return 1;
  }

  std::cout << "Starting NWGraph TC" << std::endl;
  try {
    auto f = [&] -> void {
      count = nw::graph::triangle_count(nw_g);
    };

    if (parameters.warmup_cache) {
      f();
    }

    for (size_t i = 0; i < parameters.num_runs; ++i) {
      std::vector<std::string> metrics;
      graphbench::state        bench(metrics, parameters.gap_trials);
      
      // Benchmark: simple interface.
      bench.execute(f);
      auto time = bench.get_elapsed_time_ms();
      std::cout << "TC Elapsed Time: " << time <<
      " (ms), triangles: " << count  << std::endl;
      if ( log.is_open() ) {
        log << "TC,NWGRAPH," << (parameters.run_title.empty() ? "" : parameters.run_title)
        << ","<< parameters.gap_trials << "," << time << "," << count << std::endl;
      }
    }
  } catch (const std::exception& e) {
    std::cerr << "Exception caught in NWGRAPH TC: " << e.what() << std::endl;
      return 1;
  }
  }
  return 0;
}
