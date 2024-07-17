#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include <utility>
#include <algorithm>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/views/breadth_first_search.hpp"
#include <cassert>
#include <map>

int main(int argc, char** argv) {
  using namespace graphbench;

  // ... I/O parameters, mtx, etc.
  parameters_t parameters(argc, argv);

  std::filesystem::path graph = parameters.matrix_filename;
  std::cout << "Graph path: " << graph << std::endl;

  if (!std::filesystem::exists(graph)) {
    std::cerr << "Error: File not found at path " << graph << std::endl;
    return 1;
  }

  using IdxType = int64_t;
  using ValType = int;
  triplet_matrix<IdxType, ValType> matrix;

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
  
  using graph_type     = std::graph::container::compressed_graph<ValType, IdxType, void, IdxType>;
  using vertex_id_type = std::graph::vertex_id_t<graph_type>;

  graph_type g;
  vertex_id_type max_id;
  std::map<vertex_id_type,vertex_id_type> id_map;
  try {
    {
      std::vector<std::string> metrics;
      graphbench::state        bench(metrics, 1);
      auto                     f = [&]() -> void { convert_csr(matrix, g, id_map, max_id); };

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
  
  try {
    {
      std::vector<std::string> metrics;
      graphbench::state        bench(metrics, parameters.num_runs);
      std::vector<vertex_id_type> source_ids;
      for (auto& source : source_vec.vals) {
        source_ids.push_back(id_map[source]);
      }
      std::vector<vertex_id_type> parents(max_id + 1, std::numeric_limits<vertex_id_type>::max());
      auto                     f = [&]() -> void {
        for (auto& source_id : source_ids) {
          //std::cout << "start from " << source_id << std::endl;
          auto bfs = std::graph::edges_breadth_first_search_view<graph_type,void,true>(g, source_id);
          for (auto&& [uid, vid, uv] : bfs) {
            parents[vid] = uid;
          }
        }
      };

      // Benchmark: simple interface.
      bench.execute(f);
      std::cout << "BFS Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
    }
  } catch (const std::exception& e) {
    std::cerr << "Exception caught: " << e.what() << std::endl;
    return 1;
  }

      
  return 0;
}
