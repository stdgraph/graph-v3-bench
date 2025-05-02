#pragma once
#include <vector>
#include <string>
#include <chrono>

namespace graphbench {
class state {
public:
  state(std::vector<std::string>& metrics, const std::size_t num_runs = 1) : m_metrics(metrics), m_num_runs(num_runs) {}

  template <typename func_t>
  void execute(func_t& f) {
    start();
    for (size_t i = 0; i < m_num_runs; ++i)
      f();
    stop();
  }

  double get_elapsed_time_ms() const { return m_elapsed_time_ms; }

private:
  void start() { m_start_time = std::chrono::high_resolution_clock::now(); }

  void stop() {
    m_end_time                                        = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double, std::milli> elapsed = m_end_time - m_start_time;
    m_elapsed_time_ms                                 = elapsed.count() / m_num_runs;
  }

  std::vector<std::string>                       m_metrics;
  std::size_t                                    m_num_runs;
  std::chrono::high_resolution_clock::time_point m_start_time;
  std::chrono::high_resolution_clock::time_point m_end_time;
  double                                         m_elapsed_time_ms;
};
} // namespace graphbench
