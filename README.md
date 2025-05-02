# graph-v2-bench
Benchmarking utility for graph-v2.

## Quick Start Guide
Requires cmake installed, fetches all other dependencies except BGL
automatically using cmake.

```bash
git clone https://github.com/stdgraph/graph-v2-bench.git
cd graph-v2-bench
mkdir build && cd build
cmake ..
make -j32
./benchmarks/example -m ../datasets/chesapeake.mtx
```

hyak build
module load cmake/3.25.1;module load gcc/13.2.0; module load intel/oneAPI/2023.2.1
git clone https://github.com/stdgraph/graph-v2-bench.git
cd graph-v2-bench
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -D"CMAKE_CXX_FLAGS_RELEASE=-Wall -Wno-unused-variable  -Ofast -march=native -DNDEBUG  -pthread -Wno-deprecated-declarations -std=gnu++23 -ltbb" -D"BGL_INCLUDE_DIR=/gscratch/niac/tony/boost" -DENABLE_BGL=1
make -j


Example
./benchmarks/bfs -n 5 -w -m /path/to/GAP-road.mtx -s /path/to/GAP-road_sources.mtx -l /path/to/bfs_log.txt -t road
./benchmarks/tc -n 5 -w -m /path/to/GAP-web.mtx -u -l /path/to/tc_log.txt -t web
