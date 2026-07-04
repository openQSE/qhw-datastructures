#define _POSIX_C_SOURCE 200809L

#include <qhw_datastructures/qhw_hash_table.h>
#include <qhw_datastructures/qhw_heap.h>
#include <qhw_datastructures/qhw_list.h>
#include <qhw_datastructures/qhw_rb_tree.h>
#include <qhw_datastructures/qhw_ring.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define DEFAULT_ITEM_COUNT 65536U

#define CHECK(expr) do { \
	if (!(expr)) { \
		fprintf(stderr, "check failed: %s:%d: %s\n", \
			__FILE__, __LINE__, #expr); \
		return -1; \
	} \
} while (0)

struct heap_item {
	uint64_t key;
	size_t heap_index;
};

struct list_item {
	uint64_t key;
	struct qhw_list_node node;
};

static void *test_alloc(size_t size, void *user_data)
{
	(void)user_data;
	return malloc(size);
}

static void *test_realloc(void *ptr, size_t size, void *user_data)
{
	(void)user_data;
	return realloc(ptr, size);
}

static void test_free(void *ptr, void *user_data)
{
	(void)user_data;
	free(ptr);
}

static uint64_t monotonic_nsec(void)
{
	struct timespec ts;

	if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
		return 0;
	}

	return ((uint64_t)ts.tv_sec * UINT64_C(1000000000)) +
		(uint64_t)ts.tv_nsec;
}

static void print_timing(
	const char *name,
	size_t count,
	uint64_t start_nsec,
	uint64_t end_nsec)
{
	double seconds = (double)(end_nsec - start_nsec) / 1000000000.0;
	double ops = seconds > 0.0 ? (double)count / seconds : 0.0;

	printf("%-24s count=%zu time=%.6fs ops/sec=%.0f\n",
		name, count, seconds, ops);
}

static uint64_t permuted_key(size_t index)
{
	uint64_t value = (uint64_t)index + 1;

	return value * UINT64_C(11400714819323198485);
}

static int heap_compare(const void *left, const void *right)
{
	const struct heap_item *left_item = left;
	const struct heap_item *right_item = right;

	if (left_item->key < right_item->key) {
		return -1;
	}
	if (left_item->key > right_item->key) {
		return 1;
	}
	return 0;
}

static void heap_update_index(
	void *item,
	size_t index,
	void *user_data)
{
	struct heap_item *heap_item = item;

	(void)user_data;
	heap_item->heap_index = index;
}

static int run_hash_table_perf(size_t count)
{
	struct qhw_hash_table table;
	uint64_t *values;
	uint64_t start;
	uint64_t end;
	size_t i;

	values = calloc(count, sizeof(*values));
	CHECK(values != NULL);
	CHECK(qhw_hash_table_init(&table, (count * 2) + 1,
				  test_alloc, test_free, NULL) == 0);

	start = monotonic_nsec();
	for (i = 0; i < count; i++) {
		values[i] = i + 1;
		CHECK(qhw_hash_table_insert(&table, permuted_key(i),
					    &values[i]) == 0);
	}
	for (i = 0; i < count; i++) {
		CHECK(qhw_hash_table_find(&table, permuted_key(i)) ==
			&values[i]);
	}
	for (i = 0; i < count; i++) {
		CHECK(qhw_hash_table_remove(&table, permuted_key(i)) ==
			&values[i]);
	}
	end = monotonic_nsec();

	print_timing("hash insert/find/remove", count * 3, start, end);
	qhw_hash_table_fini(&table, NULL, NULL);
	free(values);
	return 0;
}

static int run_heap_perf(size_t count)
{
	struct qhw_heap heap;
	struct heap_item *items;
	uint64_t start;
	uint64_t end;
	size_t i;

	items = calloc(count, sizeof(*items));
	CHECK(items != NULL);
	CHECK(qhw_heap_init(&heap, heap_compare, heap_update_index, NULL,
			    test_realloc, test_free, NULL) == 0);

	start = monotonic_nsec();
	for (i = 0; i < count; i++) {
		items[i].key = (uint64_t)(count - i);
		CHECK(qhw_heap_push(&heap, &items[i]) == 0);
	}
	for (i = 0; i < count; i++) {
		struct heap_item *item = qhw_heap_pop(&heap);

		CHECK(item != NULL);
		CHECK(item->key == i + 1);
	}
	end = monotonic_nsec();

	print_timing("heap push/pop", count * 2, start, end);
	qhw_heap_fini(&heap);
	free(items);
	return 0;
}

static int run_list_perf(size_t count)
{
	struct qhw_list_node head;
	struct list_item *items;
	uint64_t start;
	uint64_t end;
	size_t i;

	items = calloc(count, sizeof(*items));
	CHECK(items != NULL);
	qhw_list_init(&head);

	start = monotonic_nsec();
	for (i = 0; i < count; i++) {
		items[i].key = i;
		qhw_list_push_back(&head, &items[i].node);
	}
	for (i = 0; i < count; i++) {
		struct qhw_list_node *node = qhw_list_pop_front(&head);
		struct list_item *item;

		CHECK(node != NULL);
		item = qhw_container_of(node, struct list_item, node);
		CHECK(item->key == i);
	}
	end = monotonic_nsec();

	CHECK(qhw_list_empty(&head));
	print_timing("list push/pop", count * 2, start, end);
	free(items);
	return 0;
}

static int run_rb_tree_perf(size_t count)
{
	struct qhw_rb_tree tree;
	struct qhw_rb_node *nodes;
	uint64_t start;
	uint64_t end;
	uint64_t previous;
	size_t visited;
	size_t i;
	struct qhw_rb_node *node;

	nodes = calloc(count, sizeof(*nodes));
	CHECK(nodes != NULL);
	qhw_rb_tree_init(&tree);

	start = monotonic_nsec();
	for (i = 0; i < count; i++) {
		nodes[i].key = permuted_key(i);
		nodes[i].value = &nodes[i];
		CHECK(qhw_rb_tree_insert(&tree, &nodes[i]) == 0);
	}
	for (i = 0; i < count; i++) {
		CHECK(qhw_rb_tree_find(&tree, permuted_key(i)) == &nodes[i]);
	}

	visited = 0;
	previous = 0;
	for (node = qhw_rb_tree_first(&tree);
	     node != NULL;
	     node = qhw_rb_tree_next(node)) {
		if (visited > 0) {
			CHECK(previous < node->key);
		}
		previous = node->key;
		visited++;
	}
	end = monotonic_nsec();

	CHECK(visited == count);
	print_timing("rb insert/find/iterate", (count * 2) + count,
		start, end);
	free(nodes);
	return 0;
}

static int run_ring_perf(size_t count)
{
	struct qhw_ring ring;
	void **slots;
	uint64_t *values;
	uint64_t start;
	uint64_t end;
	size_t i;

	slots = calloc(count, sizeof(*slots));
	values = calloc(count, sizeof(*values));
	CHECK(slots != NULL);
	CHECK(values != NULL);
	qhw_ring_init(&ring, slots, count);

	start = monotonic_nsec();
	for (i = 0; i < count; i++) {
		values[i] = i + 1;
		CHECK(qhw_ring_push(&ring, &values[i]) == 0);
	}
	for (i = 0; i < count; i++) {
		CHECK(qhw_ring_pop(&ring) == &values[i]);
	}
	end = monotonic_nsec();

	CHECK(qhw_ring_empty(&ring));
	print_timing("ring push/pop", count * 2, start, end);
	free(values);
	free(slots);
	return 0;
}

static size_t parse_count(int argc, char **argv)
{
	unsigned long value;

	if (argc < 2) {
		return DEFAULT_ITEM_COUNT;
	}

	value = strtoul(argv[1], NULL, 10);
	if (value == 0) {
		return DEFAULT_ITEM_COUNT;
	}

	return (size_t)value;
}

int main(int argc, char **argv)
{
	size_t count = parse_count(argc, argv);

	printf("qhw-datastructures performance smoke count=%zu\n", count);
	CHECK(run_hash_table_perf(count) == 0);
	CHECK(run_heap_perf(count) == 0);
	CHECK(run_list_perf(count) == 0);
	CHECK(run_rb_tree_perf(count) == 0);
	CHECK(run_ring_perf(count) == 0);
	return 0;
}
