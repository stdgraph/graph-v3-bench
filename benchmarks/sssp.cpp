#include <graphbench/load.hpp>
#include <graphbench/convert.hpp>
#include <graphbench/parameters.hpp>
#include <graphbench/benchmark.hpp>
#include <utility>
#include <algorithm>
#include "graph/graph.hpp"
#include "graph/container/compressed_graph.hpp"
#include "graph/algorithm/dijkstra_shortest_paths.hpp"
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
  }
  using graph_type     = graph::container::compressed_graph<ValType, IdxType, void, IdxType, EIdxType>;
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
      std::vector<vertex_id_type> source_ids;
      for (auto& source : source_vec.vals) {
        source_ids.push_back(source);
      }
      graphbench::state        bench(metrics, std::min(parameters.num_runs, source_ids.size()));
      std::vector<vertex_id_type> predecessors(max_id + 1, std::numeric_limits<vertex_id_type>::max());
      std::vector<ValType>         distance(max_id + 1, 0);
      auto source_id = source_ids.begin( );
      auto weight = [&g](graph::edge_reference_t<graph_type> uv) -> ValType { return graph::edge_value(g, uv); };
      auto                     f = [&]() -> void {
        graph::init_shortest_paths(distance, predecessors);
        graph::dijkstra_shortest_paths(g, *source_id, distance, predecessors, weight);
        ++source_id;
      };

      // Benchmark: simple interface.
      bench.execute(f);
      std::cout << "SSSP Elapsed Time: " << bench.get_elapsed_time_ms() << " (ms)" << std::endl;
    }
  } catch (const std::exception& e) {
    std::cerr << "Exception caught: " << e.what() << std::endl;
    return 1;
    }

      
  return 0;
}
