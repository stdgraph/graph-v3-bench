#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include <utility>
#include <algorithm>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/algorithm/tc.hpp"
#include <cassert>
#include <map>

int main(int argc, char** argv) {
  using namespace graphbench;

  // ... I/O parameters, mtx, etc.
  parameters_t parameters(argc, argv);
  using IdxType = uint32_t;
  using EIdxType = uint32_t;
  using ValType = int32_t;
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
  size_t count = 0;
  try {
    {
      std::vector<std::string> metrics;
      graphbench::state        bench(metrics, parameters.num_runs);
      auto                     f = [&]() -> void {
        count = graph::triangle_count(g);
      };

      // Benchmark: simple interface.
      bench.execute(f);
      std::cout << "TC Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
    }
    std::cout << count << " triangles" << std::endl;
  } catch (const std::exception& e) {
    std::cerr << "Exception caught: " << e.what() << std::endl;
    return 1;
  }
    
  return 0;
}
