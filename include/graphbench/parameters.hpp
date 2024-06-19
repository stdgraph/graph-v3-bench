#pragma once

#include <cxxopts.hpp>
#include <iostream>

#include <graphbench/filepath.hpp>

namespace graphbench {

struct parameters_t {
  std::string      filename;
  std::string      dataset;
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
          ("n,num_runs", "Number of iterations to benchmark for.",
           cxxopts::value<std::size_t>()->default_value(std::to_string(num_runs))); // num_runs

    // Parse command line arguments
    auto result = options.parse(argc, argv);

    if (result.count("help") || (result.count("market") == 0)) {
      std::cout << options.help({""}) << std::endl;
      std::exit(0);
    }

    if (result.count("market") == 1) {
      filename = result["market"].as<std::string>();
      if (!(is_market(filename))) {
        std::cout << options.help({""}) << std::endl;
        std::exit(0);
      }
      dataset = extract_dataset(extract_filename(filename));
    } else {
      std::cout << options.help({""}) << std::endl;
      std::exit(0);
    }

    if (result.count("num_runs") == 1) {
      num_runs = result["num_runs"].as<std::size_t>();
    }
  }
};

} // namespace graphbench