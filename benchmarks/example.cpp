#include <graphbench/load.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>

int main(int argc, char** argv) {
  using namespace graphbench;

  // ... I/O parameters, mtx, etc.
  parameters_t parameters(argc, argv);

  std::filesystem::path graph = parameters.filename;
  std::cout << "Graph path: " << graph << std::endl;

  if (!std::filesystem::exists(graph)) {
    std::cerr << "Error: File not found at path " << graph << std::endl;
    return 1;
  }

  triplet_matrix_t matrix;
  try {
    {
      std::vector<std::string> metrics;
      graphbench::state        bench(metrics, parameters.num_runs);
      auto                     f = [&]() -> void { load_file(graph, matrix); };

      // Benchmark: simple interface.
      bench.execute(f);
      std::cout << "Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
    }
  } catch (const std::exception& e) {
    std::cerr << "Exception caught: " << e.what() << std::endl;
    return 1;
  }

  std::cout << "Matrix loaded successfully: " << parameters.dataset << std::endl;
  return 0;
}