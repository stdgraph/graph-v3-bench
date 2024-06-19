# graph-v2-bench
Benchmarking utility for graph-v2.

## Quick Start Guide
Requires cmake installed, fetches all other dependencies automatically using cmake.

```bash
git clone https://github.com/stdgraph/graph-v2-bench.git
cd graph-v2-bench
mkdir build && cd build
cmake ..
make -j32
./benchmarks/example -m ../datasets/chesapeake.mtx
```