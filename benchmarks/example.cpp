#include <graphbench/load.hpp>
#include <graphbench/parameters.hpp>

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
    load_file(graph, matrix);
  } catch (const std::exception& e) {
    std::cerr << "Exception caught: " << e.what() << std::endl;
    return 1;
  }

  std::cout << "Matrix loaded successfully: " << parameters.dataset << std::endl;
  return 0;
}