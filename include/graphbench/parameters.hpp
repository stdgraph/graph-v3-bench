#pragma once

#include <cxxopts.hpp>
#include <iostream>

#include <graphbench/filepath.hpp>

namespace graphbench {

struct parameters_t {
  std::string      matrix_filename;
  std::string      sources_filename;
  std::string      binary_filename;
  std::string      matrix_dataset;
  std::string      sources_dataset;
  bool             need_undirected = false;
  bool             write_binary = false;
  bool             read_binary = false;
  std::size_t      num_runs = 1;
  cxxopts::Options options;

  /**
   * @brief Construct a new parameters object and parse command line arguments.
   *
   * @param argc Number of command line arguments.
   * @param argv Command line arguments.
   */
  parameters_t(int argc, char** argv) : options(argv[0], "Benchmarking Utility") {
    // Add command line options
    options.add_options()("h,help", "Print help")                    // help
          ("m,market", "Matrix file", cxxopts::value<std::string>()) // mtx
          ("s,sources", "Sources file", cxxopts::value<std::string>()) // array
          ("i,binary_in", "Binary matrix file in", cxxopts::value<std::string>()) // preprocessed mtx 
          ("o,binary_out", "Binary matrix file out", cxxopts::value<std::string>()) // output binary
          ("u,undirected", "Make undirected")
          ("n,num_runs", "Number of iterations to benchmark for.",
           cxxopts::value<std::size_t>()->default_value(std::to_string(num_runs))); // num_runs

    // Parse command line arguments
    auto result = options.parse(argc, argv);

    if (result.count("help") || ((result.count("market") == 0) && (result.count("binary_in") == 0))) {
      std::cout << options.help({""}) << std::endl;
      std::exit(0);
    }

    if (result.count("market") == 1) {
      matrix_filename = result["market"].as<std::string>();
      if (!(is_market(matrix_filename))) {
        std::cout << options.help({""}) << std::endl;
        std::exit(0);
      }
      matrix_dataset = extract_dataset(extract_filename(matrix_filename));
    }

    if (result.count("binary_in") == 1) {
      binary_filename = result["binary_in"].as<std::string>();
      read_binary = true;
    } else if (result.count("binary_out") == 1) {
      binary_filename = result["binary_out"].as<std::string>();
      write_binary = true;
    }

    if (result.count("sources") == 1) {
      sources_filename = result["sources"].as<std::string>();
      if (!(is_market(sources_filename))) {
        std::cout << options.help({""}) << std::endl;
        std::exit(0);
      }
      sources_dataset = extract_dataset(extract_filename(sources_filename));
    }

    if (result.count("undirected") == 1) {
      need_undirected = true;
    }

    if (result.count("num_runs") == 1) {
      num_runs = result["num_runs"].as<std::size_t>();
    }
  }
};

} // namespace graphbench