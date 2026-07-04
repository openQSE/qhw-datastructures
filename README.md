# qhw-datastructures

`qhw-datastructures` is a small C library of reusable container primitives for
systems code. It provides hash tables, heaps, intrusive lists, red-black
trees, and ring buffers with caller-owned storage and explicit allocation
hooks where dynamic memory is required.

## Build

```bash
cmake -S . -B build
cmake --build build
```

## Install

```bash
cmake --install build --prefix "$PWD/install"
```

The install tree contains:

```text
install/include/qhw_datastructures/*.h
install/lib/libqhw_datastructures.so
install/lib/cmake/qhw_datastructures/
```

## Test

```bash
ctest --test-dir build --output-on-failure
```

To print the data-structure timing smoke test:

```bash
ctest --test-dir build -V -R datastructures_performance
```

## Benchmark

Use a `Release` build for benchmark runs. The default benchmark target is not
part of the pass/fail CTest suite, because timing varies by machine, compiler,
and system load.

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
./build-release/bench_datastructures \
	--count 65536 \
	--repeat 9 \
	--warmup 2
```

You can scale the run by changing the arguments:

```bash
./build-release/bench_datastructures \
	--count 1048576 \
	--repeat 15 \
	--warmup 3
```

The benchmark reports min, median, max, and median operations per second for
each measured operation. Timings are split by operation, such as hash insert,
hash find, hash remove, heap push, and heap pop. The benchmark validates
correctness while measuring, but it does not enforce timing thresholds.

## Benchmark Results

The table below is one local `Release` run on `x86_64` with GCC 11.4.0:

```bash
./build-release/bench_datastructures \
	--count 65536 \
	--repeat 9 \
	--warmup 2
```

| Operation | Operations | Median time | Median ops/sec |
| --- | ---: | ---: | ---: |
| Hash insert | 65,536 | 0.003509s | 18,676,903 |
| Hash find | 65,536 | 0.001238s | 52,933,404 |
| Hash remove | 65,536 | 0.002095s | 31,285,460 |
| Heap push | 65,536 | 0.004377s | 14,971,400 |
| Heap pop | 65,536 | 0.007896s | 8,300,384 |
| List push | 65,536 | 0.000122s | 536,037,952 |
| List pop | 65,536 | 0.000278s | 235,354,957 |
| RB tree insert | 65,536 | 0.002547s | 25,730,946 |
| RB tree find | 65,536 | 0.001762s | 37,186,247 |
| RB tree iterate | 65,536 | 0.001639s | 39,977,698 |
| Ring push | 65,536 | 0.000642s | 102,003,938 |
| Ring pop | 65,536 | 0.000562s | 116,623,513 |

Treat these numbers as a baseline from this environment. Use repeated local
runs when comparing branches or evaluating a target system.

## Public Interface

Include the headers you need:

```c
#include <qhw_datastructures/qhw_hash_table.h>
#include <qhw_datastructures/qhw_heap.h>
#include <qhw_datastructures/qhw_list.h>
#include <qhw_datastructures/qhw_rb_tree.h>
#include <qhw_datastructures/qhw_ring.h>
```

The public structures and functions are documented in
[`docs/detailed-design.md`](docs/detailed-design.md).

| Header | Main type | Purpose |
| --- | --- | --- |
| `qhw_hash_table.h` | `struct qhw_hash_table` | `uint64_t` key lookup for caller-owned values. |
| `qhw_heap.h` | `struct qhw_heap` | Callback-ordered priority queue. |
| `qhw_list.h` | `struct qhw_list_node` | Intrusive doubly linked FIFO list. |
| `qhw_rb_tree.h` | `struct qhw_rb_tree` | Ordered `uint64_t` key index. |
| `qhw_ring.h` | `struct qhw_ring` | Fixed-capacity FIFO ring buffer. |

## API Contracts

Functions that return `int` use `0` for success and `-1` for failure. The
library does not set `errno`.

Containers are not internally synchronized. A caller that shares a container
between threads must serialize access to that container.

Stored values remain caller-owned. The hash table can invoke a caller-provided
cleanup callback during finalization. The other containers only store pointers
or embedded nodes.

The red-black tree interface supports insertion, lookup, and ordered
iteration. Callers that need deletion should use the hash table, heap, list, or
ring where removal is part of the API.

## Performance

The performance CTest exercises each data structure at scale and prints
hot-path timings. It is a smoke test, not a strict benchmark. The table below
summarizes the expected operation cost.

| Data structure | Operation | Expected cost |
| --- | --- | --- |
| Hash table | `insert` | Average amortized `O(1)`, worst-case `O(n)` during resize or under heavy collisions. |
| Hash table | `find`, `remove` | Average `O(1)`, worst-case `O(n)` if many keys collide. |
| Hash table | `reserve` | `O(n + b)`, where `b` is the selected bucket count for the requested entry count. |
| Hash table | `fini` | `O(n + b)`, where `b` is the bucket count. |
| Binary heap | `push`, `pop`, `remove_at`, `reheapify_at` | `O(log n)`. |
| Binary heap | `peek` | `O(1)`. |
| Binary heap | `reserve` | `O(n)` when the item array grows, `O(1)` when capacity is already sufficient. |
| Intrusive list | `push_back`, `pop_front`, `remove`, `empty` | `O(1)`. |
| Red-black tree | `insert`, `find`, `first` | `O(log n)`. |
| Red-black tree | `next` | Worst-case `O(log n)` for one step, `O(n)` for a full traversal. |
| Ring buffer | `push`, `pop`, `empty` | `O(1)`. |

## CMake Consumer

After installation, a CMake consumer can link the library with:

```cmake
find_package(qhw_datastructures REQUIRED)

target_link_libraries(my_target
	PRIVATE
		qhw_datastructures::qhw_datastructures
)
```

## Direct C Link

For non-CMake consumers:

```bash
cc my_program.c \
	-I"$PWD/install/include" \
	-L"$PWD/install/lib" \
	-Wl,-rpath,"$PWD/install/lib" \
	-lqhw_datastructures
```
