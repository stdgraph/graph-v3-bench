#pragma once

#include <cxxopts.hpp>
#include <iostream>

#include <graphbench/filepath.hpp>

namespace graphbench {

struct parameters_t {
  std::string      matrix_filename;
  std::string      sources_filename;
  std::string      binary_filename;
  std::string      log_filename = "";
  std::string      matrix_dataset;
  std::string      sources_dataset;
  std::string      run_title = "";
  bool             need_undirected = false;
  bool             warmup_cache = false;
  bool             write_binary = false;
  bool             read_binary = false;
  std::size_t      gap_trials = std::numeric_limits<std::size_t>::max();
  std::size_t      num_runs = 1;
  std::size_t      delta = 2;
  bool             skip_graphv2 = false;
  bool             skip_graphv3 = false;
  bool             skip_bgl = false;
  bool             skip_nwgraph = false;
  bool             verify = false;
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
          ("l,log", "Logfile", cxxopts::value<std::string>()) // output log
          ("u,undirected", "Make undirected") // make undirected
          ("w,warmup", "Warmup cache") // warm cache
          ("t,title", "Logfile run title", cxxopts::value<std::string>()) // title
          ("g,gap_trials", "Gap trials",
           cxxopts::value<std::size_t>()->default_value(std::to_string(gap_trials))) // modify gap trials
          ("n,num_runs", "Number of iterations to benchmark for.",
           cxxopts::value<std::size_t>()->default_value(std::to_string(num_runs))) // num_runs
          ("delta", "Delta stepping parameter",
           cxxopts::value<std::size_t>()->default_value(std::to_string(delta))) // delta stepping parameter
          ("skipgraphv2", "Skip GraphV2") // skip graphv2
          ("skipgraphv3", "Skip GraphV3") // skip graphv3
          ("skipbgl", "Skip BGL") // skip bgl
          ("skipnwgraph", "Skip NWGraph") // skip nwgraph;
          ("v,verify", "Verifier"); // GAP verifier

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

    if (result.count("log") == 1) {
      log_filename = result["log"].as<std::string>();
    }

    if (result.count("undirected") == 1) {
      need_undirected = true;
    }

    if (result.count("warmup") == 1) {
      warmup_cache = true;
    }

    if (result.count("title") == 1) {
      run_title = result["title"].as<std::string>();
    }

    if (result.count("gap_trials") == 1) {
      gap_trials = result["gap_trials"].as<std::size_t>();
      std::cout << "Warning, changing the set number of trials specified in GAP benchmark.\n" <<
      "default (BFS: 64), (CC: 16), (SSSP: 64), (TC: 3)\n" <<
      "This should only be used for debugging and not for collection of any GAP performance timing\n" <<
      "To change the number of runs for a benchmark use -n (num_runs)" << std::endl;
    }

    if (result.count("num_runs") == 1) {
      num_runs = result["num_runs"].as<std::size_t>();
    }

    if (result.count("delta") == 1) {
      delta = result["delta"].as<std::size_t>();
    }

    if (result.count("skipgraphv2") == 1) {
      skip_graphv2 = true;
    }
    if (result.count("skipgraphv3") == 1) {
      skip_graphv3 = true;
    }
    if (result.count("skipbgl") == 1) {
      skip_bgl = true;
    }
    if (result.count("skipnwgraph") == 1) {
      skip_nwgraph = true;
    }
    if (result.count("verifier") == 1) {
      verify = true;
    }
  }
};

} // namespace graphbench