#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include <utility>
#include <algorithm>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include <cassert>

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

  if (parameters.need_undirected) {
    try {
      std::vector<std::string> metrics;
      graphbench::state        bench(metrics, 1);
      auto                     f = [&]() -> void { make_symmetric(matrix); };

      bench.execute(f);
      std::cout << "Make Symmetric Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
    } catch (const std::exception& e) {
      std::cerr << "Exception caught: " << e.what() << std::endl;
      return 1;
    }
  }

  using graph_type     = std::graph::container::compressed_graph<ValType, IdxType, void, IdxType, IdxType>;
  using vertex_id_type = std::graph::vertex_id_t<graph_type>;

  graph_type g;
  vertex_id_type max_id;
  try {
    {
      std::vector<std::string> metrics;
      graphbench::state        bench(metrics, 1);
      auto                     f = [&]() -> void { convert_csr(matrix, g, max_id); };

      // Benchmark: simple interface.
      bench.execute(f);
      std::cout << "CSR Convert Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
    }
  } catch (const std::exception& e) {
    std::cerr << "Exception caught: " << e.what() << std::endl;
    return 1;
  }

  std::cout << "CSR converted successfully" << std::endl;

  return 0;
}