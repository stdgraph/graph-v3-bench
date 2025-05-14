#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include <utility>
#include <algorithm>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/algorithm/connected_components.hpp"
#include <cassert>
#include <map>

#ifdef ENABLE_BGL
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/compressed_sparse_row_graph.hpp>
#include <boost/graph/graph_traits.hpp>
#include <boost/graph/connected_components.hpp>
#endif

#include "nwgraph/algorithms/connected_components.hpp"
#include "nwgraph/experimental/algorithms/connected_components.hpp"
#include "nwgraph/edge_list.hpp"
#include "nwgraph/adjacency.hpp"


// NWGraph BFS-based connected component algorithm without std::for_each
// This should work but I think there is bug in bfs_edge_range3
template <nw::graph::adjacency_list_graph Graph, typename T>
auto nw_bgl_cc(Graph& A, std::vector<T>& component_ids) {
  size_t         N                        = A.size();
  std::vector<bool> visited(N, false);
  T component_counter = 0;
  std::fill(component_ids.begin(), component_ids.end(), std::numeric_limits<T>::max());
  for(size_t vtx = 0; vtx < N; ++vtx) {
    if (!visited[vtx]) {
      visited[vtx] = true;
      component_ids[vtx] = component_counter;
      if (A[vtx].size() == 0)
        continue;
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
    parameters.gap_trials = 16;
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
      std::vector<std::string> metrics;
      graphbench::state        bench(metrics, 1);
      auto                     f = [&]() -> void { load_mat_file(graph, matrix); };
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
        graphbench::state        bench(metrics, 1);
        auto                     f = [&]() -> void { make_symmetric<EIdxType>(matrix); };

        bench.execute(f);
        std::cout << "Make Symmetric Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
      } catch (const std::exception& e) {
        std::cerr << "Exception caught: " << e.what() << std::endl;
        return 1;
      }
    }
  }
  using graph_type     = graph::container::compressed_graph<void, void, void, IdxType, EIdxType>;
  using vertex_id_type = graph::vertex_id_t<graph_type>;

  graph_type g;
  //graph_type g_t;
  try {
    std::vector<std::string> metrics;
    graphbench::state        bench(metrics, 1);
    auto                     f = [&]() -> void { max_id = sort_edges<EIdxType>(matrix);
                                            convert_csr(matrix, g);
              /*std::swap(matrix.rows,matrix.cols);
              sort_edges<EIdxType>(matrix);
                          convert_csr(matrix, g_t);*/};

    bench.execute(f);
    std::cout << "CSR Convert Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
  } catch (const std::exception& e) {
    std::cerr << "Exception caught in CSR conversion: " << e.what() << std::endl;
    return 1;
  }

  std::cout << "CSR converted successfully" << std::endl;
  
  EIdxType M = matrix.vals.size();
  std::exchange(matrix.vals, {});
  std::exchange(matrix.cols, {});
  std::exchange(matrix.rows, {});

  size_t components;
  if (!parameters.skip_graphv2) {
    try {
      std::vector<size_t> component(max_id + 1);
      auto                     f = [&]() -> void {
        components = graph::connected_components(g, component);	
      };
      if (parameters.warmup_cache) {
        f();
      }

      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state        bench(metrics, parameters.gap_trials);
        
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "BFS_CC Elapsed Time: " << time <<
        " (ms), components: " << components << std::endl;
        if ( log.is_open() ) {
          log << "BFS_CC,GRAPHV2," << (parameters.run_title.empty() ? "" : parameters.run_title)
          << ","<< parameters.gap_trials << "," << time << "," << components << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in GRAPHV2 BFS_CC: " << e.what() << std::endl;
      return 1;
    }
    try {
      std::vector<size_t> component(max_id + 1);
      auto                     f = [&]() -> void {
        //components = graph::connected_components(g, component);	
	      components = graph::afforest(g, component);
        //components = graph::afforest_weak(g, g_t, component)
      };
      if (parameters.warmup_cache) {
        f();
      }

      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state        bench(metrics, parameters.gap_trials);
        
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "Afforest CC Elapsed Time: " << time <<
        " (ms), components: " << components << std::endl;
        if ( log.is_open() ) {
          log << "Afforest_CC,GRAPHV2," << (parameters.run_title.empty() ? "" : parameters.run_title)
          << ","<< parameters.gap_trials << "," << time << "," << components << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in GRAPHV2 Afforest_CC: " << e.what() << std::endl;
      return 1;
    }
  }
  
  #ifdef ENABLE_BGL
  if (!parameters.skip_bgl) {
    std::cout << "BGL was enabled" << std::endl;
    typedef std::pair<IdxType, IdxType> Edge;
    typedef boost::compressed_sparse_row_graph<boost::directedS, boost::no_property, boost::no_property> graph_t;
    typedef boost::graph_traits<graph_t>::vertex_descriptor Vertex;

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
      std::cerr << "Exception caught in BGL CC: " << e.what() << std::endl;
      return 1;
    }
    
    try {
      std::vector<size_t> component(max_id+1);
      auto f = [&]() -> void { 
        components = boost::connected_components(boost_g, &component[0]);
      };
      if (parameters.warmup_cache) {
        f();
      }

      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state        bench(metrics, parameters.gap_trials);
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "CC Elapsed Time: " << time <<
        " (ms), components: " << components << std::endl;
        if ( log.is_open() ) {
          log << "CC,BGL," << (parameters.run_title.empty() ? "" : parameters.run_title)
          << "," << parameters.gap_trials << "," << time << "," << components << std::endl;
        }
      }
      std::exchange(boost_g, {});
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in BGL conversion: " << e.what() << std::endl;
      return 1;
    }
  }
  #endif
  
  if (!parameters.skip_nwgraph) {
    std::cout << "Converting to NWGraph" << std::endl;
    nw::graph::edge_list<nw::graph::directedness::undirected> nw_el;
    nw::graph::adjacency<0> nw_g(max_id+1);
    nw::graph::adjacency<1> nw_gt; // won't actually be used with undirected graph
    try {
      nw_el.reserve(M);
      nw_el.open_for_push_back();
  
      for (IdxType uid = 0; uid <= max_id; ++uid) {
        for (auto&& [vid, uv] : graph::views::incidence(g, uid)) {
          nw_el.push_back(uid, vid);
        }
      }
      nw_el.close_for_push_back();
    
      //nw::graph::swap_to_triangular<0>(nw_el, nw::graph::succession::successor);
      //nw::graph::lexical_sort_by<0>(nw_el);
      //nw::graph::uniq(nw_el);
      //nw::graph::remove_self_loops(nw_el);
      nw::graph::push_back_fill(nw_el, nw_g);
      nw_el.clear();
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in NWGraph conversion: " << e.what() << std::endl;
      return 1;
    }

    /*std::cout << "Starting NWGraph BFS_CC" << std::endl;
    try {
      std::vector<size_t> component(max_id + 1);
      auto f = [&] -> void {
        components = nw_bgl_cc(nw_g, component);
      };

      if (parameters.warmup_cache) {
        f();
      }

      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state        bench(metrics, parameters.gap_trials);
        
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "CC Elapsed Time: " << time <<
        " (ms), components: " << components  << std::endl;
        if ( log.is_open() ) {
          log << "BFS_CC,NWGRAPH," << (parameters.run_title.empty() ? "" : parameters.run_title)
          << ","<< parameters.gap_trials << "," << time << "," << components << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in NWGRAPH BFS CC: " << e.what() << std::endl;
      return 1;
    }*/

    std::cout << "Starting NWGraph Afforest_CC" << std::endl;
    try {
      auto f = [&] -> void {
        auto component = nw::graph::afforest(std::execution::seq, nw_g, nw_gt);
        IdxType target_id = 0;
        std::map<IdxType,IdxType> reindex;
        for (IdxType vtx = 0; vtx < max_id + 1; ++vtx) {
          if(!reindex.empty()) {
            auto it = reindex.find(component[vtx].load());
            if (it != reindex.end()) {
              component[vtx].store((*it).second);
            }
          } else if (component[vtx].load() == target_id) {
            ++target_id;
          } else if(component[vtx].load() > target_id) {
            reindex.insert(std::pair(component[vtx].load(), target_id));
            component[vtx].store(target_id);
            ++target_id;
          }
        }
        components = target_id;
        //auto ret = std::max_element(component.begin(), component.end());
        //components = ret->load();
      };

      if (parameters.warmup_cache) {
        f();
      }

      for (size_t i = 0; i < parameters.num_runs; ++i) {
        std::vector<std::string> metrics;
        graphbench::state        bench(metrics, parameters.gap_trials);
        
        bench.execute(f);
        auto time = bench.get_elapsed_time_ms();
        std::cout << "CC Elapsed Time: " << time <<
        " (ms), components: " << components  << std::endl;
        if ( log.is_open() ) {
          log << "Afforest_CC,NWGRAPH," << (parameters.run_title.empty() ? "" : parameters.run_title)
          << ","<< parameters.gap_trials << "," << time << "," << components << std::endl;
        }
      }
    } catch (const std::exception& e) {
      std::cerr << "Exception caught in NWGRAPH Afforest CC: " << e.what() << std::endl;
      return 1;
    }
  }
  return 0;
}
