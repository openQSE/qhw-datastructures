# qhw-datastructures Detailed Design

## Purpose

`qhw-datastructures` provides small C data structures for systems code. The
library focuses on container primitives with predictable ownership rules,
explicit allocation hooks, and simple call contracts.

## Repository Layout

| Path | Purpose |
| --- | --- |
| `include/qhw_datastructures/` | Public C headers installed for consumers. |
| `src/` | Library implementation files. |
| `tests/c/` | C smoke tests for the public interface. |
| `docs/` | Design notes and API rationale. |
| `cmake/` | CMake package configuration template. |

## Data Structures

| Data structure | Public type | Use case |
| --- | --- | --- |
| Hash table | `struct qhw_hash_table` | Fast lookup from `uint64_t` keys to caller-owned objects. |
| Binary heap | `struct qhw_heap` | Priority queue with caller-defined ordering. |
| Intrusive list | `struct qhw_list_node` | Allocation-free FIFO queues where the caller embeds list nodes in its objects. |
| Red-black tree | `struct qhw_rb_tree` | Ordered lookup and sorted iteration by `uint64_t` key. |
| Ring buffer | `struct qhw_ring` | Fixed-capacity FIFO backed by caller-provided storage. |

## API Model

The library follows a C-first model. Callers allocate the top-level structure
and pass a pointer to an initialization function. The implementation then owns
only the internal memory it allocates through caller-provided allocation hooks.
Objects stored in the containers remain caller-owned unless a finalizer accepts
an explicit value cleanup callback.

The public headers expose concrete structures. This keeps the library easy to
embed in performance-sensitive code and lets callers place structures inside
larger objects without extra allocation.

## Hash Table

The hash table maps `uint64_t` keys to non-NULL caller-owned values. Insert
rejects duplicate keys. Remove returns the stored value and removes only the
hash entry. Finalization can optionally call a value cleanup function for each
stored value.

The table grows when insertion would exceed the target load factor. Callers can
also call `qhw_hash_table_reserve()` when they know the expected entry count or
want to avoid resize work on an insertion path.

| Function | Description |
| --- | --- |
| `qhw_hash_table_init()` | Allocate and initialize the bucket array. |
| `qhw_hash_table_fini()` | Free all hash entries and the bucket array. |
| `qhw_hash_table_reserve()` | Reserve enough buckets to hold at least the requested entry count at the target load factor. |
| `qhw_hash_table_insert()` | Insert a key/value pair. |
| `qhw_hash_table_find()` | Return the value for a key, or `NULL`. |
| `qhw_hash_table_remove()` | Remove a key and return its value. |

## Binary Heap

The heap stores caller-owned item pointers and orders them through a caller
callback. The optional index callback lets callers store the current heap index
inside each item. That makes cancellation and priority updates efficient,
because a caller can call `qhw_heap_reheapify_at()` or
`qhw_heap_remove_at()` without scanning the heap. Removed items receive
`QHW_HEAP_INVALID_INDEX` through the index callback.

| Function | Description |
| --- | --- |
| `qhw_heap_init()` | Initialize a heap with comparison and allocation callbacks. |
| `qhw_heap_fini()` | Release the internal item array. |
| `qhw_heap_reserve()` | Preallocate capacity for a target item count. |
| `qhw_heap_push()` | Insert an item and restore heap order. |
| `qhw_heap_reheapify_at()` | Restore heap order after an item key changes. |
| `qhw_heap_pop()` | Remove and return the highest-priority item. |
| `qhw_heap_remove_at()` | Remove and return the item at a known heap index. |
| `qhw_heap_peek()` | Return the highest-priority item without removing it. |

## Intrusive List

The list is a circular doubly linked list. Callers embed
`struct qhw_list_node` in their own objects and recover the containing object
with `qhw_container_of()`. This avoids per-node allocation and keeps FIFO
queues cheap.

| Function | Description |
| --- | --- |
| `qhw_list_init()` | Initialize a list head. |
| `qhw_list_empty()` | Check whether the list is empty. |
| `qhw_list_push_back()` | Append a node to the tail. |
| `qhw_list_pop_front()` | Remove and return the head node. |
| `qhw_list_remove()` | Remove a node already linked in a list. |

## Red-Black Tree

The red-black tree stores caller-provided nodes keyed by `uint64_t`. The node
contains a caller-owned `value` pointer. The interface supports insertion,
lookup, and sorted iteration.

| Function | Description |
| --- | --- |
| `qhw_rb_tree_init()` | Initialize an empty tree. |
| `qhw_rb_tree_find()` | Find a node by key. |
| `qhw_rb_tree_insert()` | Insert a caller-provided node. |
| `qhw_rb_tree_first()` | Return the smallest-key node. |
| `qhw_rb_tree_next()` | Return the next node in sorted order. |

## Ring Buffer

The ring buffer stores caller-owned item pointers in a fixed-size array
provided by the caller. Push accepts non-NULL items and fails when the ring is
full. Pop returns `NULL` when the ring is empty.

| Function | Description |
| --- | --- |
| `qhw_ring_init()` | Initialize the ring over caller-provided storage. |
| `qhw_ring_push()` | Add one item to the ring. |
| `qhw_ring_pop()` | Remove and return the oldest item. |
| `qhw_ring_empty()` | Check whether the ring has no queued items. |

## Build Output

The build produces `libqhw_datastructures.so`. Installation also places public
headers under `include/qhw_datastructures/` and installs CMake package metadata
so CMake consumers can link `qhw_datastructures::qhw_datastructures`.

## Public Contract

Functions that return `int` use `0` for success and `-1` for failure. The
library does not set `errno`.

Containers are caller-synchronized. A caller that shares a container across
threads must guard all access to that container.

Stored values remain caller-owned. Hash-table finalization can call a cleanup
function supplied by the caller. The heap, list, red-black tree, and ring store
caller-owned pointers or embedded nodes.
