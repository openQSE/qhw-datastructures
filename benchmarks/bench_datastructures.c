#define _POSIX_C_SOURCE 200809L

#include <qhw_datastructures/qhw_hash_table.h>
#include <qhw_datastructures/qhw_heap.h>
#include <qhw_datastructures/qhw_list.h>
#include <qhw_datastructures/qhw_rb_tree.h>
#include <qhw_datastructures/qhw_ring.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define DEFAULT_COUNT 65536U
#define DEFAULT_REPEAT 9U
#define DEFAULT_WARMUP 2U

#define CHECK(expr) do { \
	if (!(expr)) { \
		fprintf(stderr, "check failed: %s:%d: %s\n", \
			__FILE__, __LINE__, #expr); \
		return -1; \
	} \
} while (0)

struct bench_options {
	size_t count;
	size_t repeat;
	size_t warmup;
};

struct heap_item {
	uint64_t key;
	size_t heap_index;
};

struct list_item {
	uint64_t key;
	struct qhw_list_node node;
};

static void *bench_alloc(size_t size, void *user_data)
{
	(void)user_data;
	return malloc(size);
}

static void *bench_realloc(void *ptr, size_t size, void *user_data)
{
	(void)user_data;
	return realloc(ptr, size);
}

static void bench_free(void *ptr, void *user_data)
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

static double elapsed_sec(uint64_t start_nsec, uint64_t end_nsec)
{
	return (double)(end_nsec - start_nsec) / 1000000000.0;
}

static uint64_t permuted_key(size_t index)
{
	uint64_t value = (uint64_t)index + 1;

	return value * UINT64_C(11400714819323198485);
}

static int compare_double(const void *left, const void *right)
{
	double left_value = *(const double *)left;
	double right_value = *(const double *)right;

	if (left_value < right_value) {
		return -1;
	}
	if (left_value > right_value) {
		return 1;
	}
	return 0;
}

static void print_stats(
	const char *name,
	size_t ops,
	double *samples,
	size_t sample_count)
{
	double min;
	double median;
	double max;
	double ops_per_sec;

	qsort(samples, sample_count, sizeof(*samples), compare_double);
	min = samples[0];
	max = samples[sample_count - 1];
	if ((sample_count % 2) == 0) {
		median = (samples[(sample_count / 2) - 1] +
			samples[sample_count / 2]) / 2.0;
	} else {
		median = samples[sample_count / 2];
	}

	ops_per_sec = median > 0.0 ? (double)ops / median : 0.0;
	printf("%-18s ops=%zu min=%.6fs median=%.6fs "
		"max=%.6fs median_ops/sec=%.0f\n",
		name, ops, min, median, max, ops_per_sec);
}

static void usage(const char *prog)
{
	printf("usage: %s [--count N] [--repeat N] [--warmup N]\n", prog);
}

static int parse_size_arg(const char *text, size_t *out)
{
	char *end = NULL;
	unsigned long value;

	value = strtoul(text, &end, 10);
	if (end == text || *end != '\0' || value == 0) {
		return -1;
	}

	*out = (size_t)value;
	return 0;
}

static int parse_options(
	int argc,
	char **argv,
	struct bench_options *opts)
{
	int i;

	opts->count = DEFAULT_COUNT;
	opts->repeat = DEFAULT_REPEAT;
	opts->warmup = DEFAULT_WARMUP;

	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--help") == 0 ||
			strcmp(argv[i], "-h") == 0) {
			usage(argv[0]);
			return 1;
		}
		if (strcmp(argv[i], "--count") == 0 && i + 1 < argc) {
			if (parse_size_arg(argv[++i], &opts->count) != 0) {
				return -1;
			}
			continue;
		}
		if (strcmp(argv[i], "--repeat") == 0 && i + 1 < argc) {
			if (parse_size_arg(argv[++i], &opts->repeat) != 0) {
				return -1;
			}
			continue;
		}
		if (strcmp(argv[i], "--warmup") == 0 && i + 1 < argc) {
			if (parse_size_arg(argv[++i], &opts->warmup) != 0) {
				return -1;
			}
			continue;
		}

		usage(argv[0]);
		return -1;
	}

	return 0;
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

static int bench_hash_once(
	size_t count,
	double *insert_sec,
	double *find_sec,
	double *remove_sec)
{
	struct qhw_hash_table table;
	uint64_t *values;
	uint64_t start;
	uint64_t end;
	size_t i;

	values = calloc(count, sizeof(*values));
	CHECK(values != NULL);
	CHECK(qhw_hash_table_init(&table, (count * 2) + 1,
				  bench_alloc, bench_free, NULL) == 0);

	start = monotonic_nsec();
	for (i = 0; i < count; i++) {
		values[i] = i + 1;
		CHECK(qhw_hash_table_insert(&table, permuted_key(i),
					    &values[i]) == 0);
	}
	end = monotonic_nsec();
	*insert_sec = elapsed_sec(start, end);

	start = monotonic_nsec();
	for (i = 0; i < count; i++) {
		CHECK(qhw_hash_table_find(&table, permuted_key(i)) ==
			&values[i]);
	}
	end = monotonic_nsec();
	*find_sec = elapsed_sec(start, end);

	start = monotonic_nsec();
	for (i = 0; i < count; i++) {
		CHECK(qhw_hash_table_remove(&table, permuted_key(i)) ==
			&values[i]);
	}
	end = monotonic_nsec();
	*remove_sec = elapsed_sec(start, end);

	qhw_hash_table_fini(&table, NULL, NULL);
	free(values);
	return 0;
}

static int bench_heap_once(
	size_t count,
	double *push_sec,
	double *pop_sec)
{
	struct qhw_heap heap;
	struct heap_item *items;
	uint64_t start;
	uint64_t end;
	size_t i;

	items = calloc(count, sizeof(*items));
	CHECK(items != NULL);
	CHECK(qhw_heap_init(&heap, heap_compare, heap_update_index, NULL,
			    bench_realloc, bench_free, NULL) == 0);
	CHECK(qhw_heap_reserve(&heap, count) == 0);

	start = monotonic_nsec();
	for (i = 0; i < count; i++) {
		items[i].key = (uint64_t)(count - i);
		CHECK(qhw_heap_push(&heap, &items[i]) == 0);
	}
	end = monotonic_nsec();
	*push_sec = elapsed_sec(start, end);

	start = monotonic_nsec();
	for (i = 0; i < count; i++) {
		struct heap_item *item = qhw_heap_pop(&heap);

		CHECK(item != NULL);
		CHECK(item->key == i + 1);
	}
	end = monotonic_nsec();
	*pop_sec = elapsed_sec(start, end);

	qhw_heap_fini(&heap);
	free(items);
	return 0;
}

static int bench_list_once(
	size_t count,
	double *push_sec,
	double *pop_sec)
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
	end = monotonic_nsec();
	*push_sec = elapsed_sec(start, end);

	start = monotonic_nsec();
	for (i = 0; i < count; i++) {
		struct qhw_list_node *node = qhw_list_pop_front(&head);
		struct list_item *item;

		CHECK(node != NULL);
		item = qhw_container_of(node, struct list_item, node);
		CHECK(item->key == i);
	}
	end = monotonic_nsec();
	*pop_sec = elapsed_sec(start, end);

	CHECK(qhw_list_empty(&head));
	free(items);
	return 0;
}

static int bench_rb_once(
	size_t count,
	double *insert_sec,
	double *find_sec,
	double *iterate_sec)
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
	end = monotonic_nsec();
	*insert_sec = elapsed_sec(start, end);

	start = monotonic_nsec();
	for (i = 0; i < count; i++) {
		CHECK(qhw_rb_tree_find(&tree, permuted_key(i)) == &nodes[i]);
	}
	end = monotonic_nsec();
	*find_sec = elapsed_sec(start, end);

	visited = 0;
	previous = 0;
	start = monotonic_nsec();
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
	*iterate_sec = elapsed_sec(start, end);

	CHECK(visited == count);
	free(nodes);
	return 0;
}

static int bench_ring_once(
	size_t count,
	double *push_sec,
	double *pop_sec)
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
	end = monotonic_nsec();
	*push_sec = elapsed_sec(start, end);

	start = monotonic_nsec();
	for (i = 0; i < count; i++) {
		CHECK(qhw_ring_pop(&ring) == &values[i]);
	}
	end = monotonic_nsec();
	*pop_sec = elapsed_sec(start, end);

	CHECK(qhw_ring_empty(&ring));
	free(values);
	free(slots);
	return 0;
}

static int bench_hash(const struct bench_options *opts)
{
	size_t total = opts->warmup + opts->repeat;
	double *insert_samples = calloc(opts->repeat, sizeof(double));
	double *find_samples = calloc(opts->repeat, sizeof(double));
	double *remove_samples = calloc(opts->repeat, sizeof(double));
	size_t i;
	size_t sample = 0;

	CHECK(insert_samples != NULL);
	CHECK(find_samples != NULL);
	CHECK(remove_samples != NULL);
	for (i = 0; i < total; i++) {
		double insert_sec;
		double find_sec;
		double remove_sec;

		CHECK(bench_hash_once(opts->count, &insert_sec,
				      &find_sec, &remove_sec) == 0);
		if (i >= opts->warmup) {
			insert_samples[sample] = insert_sec;
			find_samples[sample] = find_sec;
			remove_samples[sample] = remove_sec;
			sample++;
		}
	}

	print_stats("hash insert", opts->count,
		insert_samples, opts->repeat);
	print_stats("hash find", opts->count, find_samples, opts->repeat);
	print_stats("hash remove", opts->count,
		remove_samples, opts->repeat);
	free(remove_samples);
	free(find_samples);
	free(insert_samples);
	return 0;
}

static int bench_heap(const struct bench_options *opts)
{
	size_t total = opts->warmup + opts->repeat;
	double *push_samples = calloc(opts->repeat, sizeof(double));
	double *pop_samples = calloc(opts->repeat, sizeof(double));
	size_t i;
	size_t sample = 0;

	CHECK(push_samples != NULL);
	CHECK(pop_samples != NULL);
	for (i = 0; i < total; i++) {
		double push_sec;
		double pop_sec;

		CHECK(bench_heap_once(opts->count, &push_sec, &pop_sec) == 0);
		if (i >= opts->warmup) {
			push_samples[sample] = push_sec;
			pop_samples[sample] = pop_sec;
			sample++;
		}
	}

	print_stats("heap push", opts->count, push_samples, opts->repeat);
	print_stats("heap pop", opts->count, pop_samples, opts->repeat);
	free(pop_samples);
	free(push_samples);
	return 0;
}

static int bench_list(const struct bench_options *opts)
{
	size_t total = opts->warmup + opts->repeat;
	double *push_samples = calloc(opts->repeat, sizeof(double));
	double *pop_samples = calloc(opts->repeat, sizeof(double));
	size_t i;
	size_t sample = 0;

	CHECK(push_samples != NULL);
	CHECK(pop_samples != NULL);
	for (i = 0; i < total; i++) {
		double push_sec;
		double pop_sec;

		CHECK(bench_list_once(opts->count, &push_sec, &pop_sec) == 0);
		if (i >= opts->warmup) {
			push_samples[sample] = push_sec;
			pop_samples[sample] = pop_sec;
			sample++;
		}
	}

	print_stats("list push", opts->count, push_samples, opts->repeat);
	print_stats("list pop", opts->count, pop_samples, opts->repeat);
	free(pop_samples);
	free(push_samples);
	return 0;
}

static int bench_rb(const struct bench_options *opts)
{
	size_t total = opts->warmup + opts->repeat;
	double *insert_samples = calloc(opts->repeat, sizeof(double));
	double *find_samples = calloc(opts->repeat, sizeof(double));
	double *iterate_samples = calloc(opts->repeat, sizeof(double));
	size_t i;
	size_t sample = 0;

	CHECK(insert_samples != NULL);
	CHECK(find_samples != NULL);
	CHECK(iterate_samples != NULL);
	for (i = 0; i < total; i++) {
		double insert_sec;
		double find_sec;
		double iterate_sec;

		CHECK(bench_rb_once(opts->count, &insert_sec,
				    &find_sec, &iterate_sec) == 0);
		if (i >= opts->warmup) {
			insert_samples[sample] = insert_sec;
			find_samples[sample] = find_sec;
			iterate_samples[sample] = iterate_sec;
			sample++;
		}
	}

	print_stats("rb insert", opts->count,
		insert_samples, opts->repeat);
	print_stats("rb find", opts->count, find_samples, opts->repeat);
	print_stats("rb iterate", opts->count,
		iterate_samples, opts->repeat);
	free(iterate_samples);
	free(find_samples);
	free(insert_samples);
	return 0;
}

static int bench_ring(const struct bench_options *opts)
{
	size_t total = opts->warmup + opts->repeat;
	double *push_samples = calloc(opts->repeat, sizeof(double));
	double *pop_samples = calloc(opts->repeat, sizeof(double));
	size_t i;
	size_t sample = 0;

	CHECK(push_samples != NULL);
	CHECK(pop_samples != NULL);
	for (i = 0; i < total; i++) {
		double push_sec;
		double pop_sec;

		CHECK(bench_ring_once(opts->count, &push_sec, &pop_sec) == 0);
		if (i >= opts->warmup) {
			push_samples[sample] = push_sec;
			pop_samples[sample] = pop_sec;
			sample++;
		}
	}

	print_stats("ring push", opts->count, push_samples, opts->repeat);
	print_stats("ring pop", opts->count, pop_samples, opts->repeat);
	free(pop_samples);
	free(push_samples);
	return 0;
}

int main(int argc, char **argv)
{
	struct bench_options opts;
	int rc;

	rc = parse_options(argc, argv, &opts);
	if (rc != 0) {
		return rc > 0 ? 0 : 1;
	}

	printf("qhw-datastructures benchmark\n");
	printf("count=%zu repeat=%zu warmup=%zu\n",
		opts.count, opts.repeat, opts.warmup);
	printf("timings exclude setup except per-entry allocation performed "
		"by the data structure operation itself\n");

	CHECK(bench_hash(&opts) == 0);
	CHECK(bench_heap(&opts) == 0);
	CHECK(bench_list(&opts) == 0);
	CHECK(bench_rb(&opts) == 0);
	CHECK(bench_ring(&opts) == 0);
	return 0;
}
