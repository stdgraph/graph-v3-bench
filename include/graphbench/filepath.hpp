#pragma once

#include <string>

namespace graphbench {

inline std::string extract_filename(std::string path, std::string delim = "/") {
  size_t lastSlashIndex = path.find_last_of("/");
  return path.substr(lastSlashIndex + 1);
}

inline std::string extract_dataset(std::string filename) {
  size_t lastindex = filename.find_last_of(".");
  return filename.substr(0, lastindex);
}

inline bool is_market(std::string filename) {
  return ((filename.substr(filename.size() - 4) == ".mtx") || (filename.substr(filename.size() - 5) == ".mmio"));
}

} // namespace graphbench