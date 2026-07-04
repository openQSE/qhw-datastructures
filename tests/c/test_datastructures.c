#include <qhw_datastructures/qhw_hash_table.h>
#include <qhw_datastructures/qhw_heap.h>
#include <qhw_datastructures/qhw_list.h>
#include <qhw_datastructures/qhw_rb_tree.h>
#include <qhw_datastructures/qhw_ring.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { \
	if (!(expr)) { \
		fprintf(stderr, "check failed: %s:%d: %s\n", \
			__FILE__, __LINE__, #expr); \
		return -1; \
	} \
} while (0)

struct list_item {
	int value;
	struct qhw_list_node node;
};

struct indexed_heap_item {
	int value;
	size_t index;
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

static int int_compare(const void *left, const void *right)
{
	const int *left_value = left;
	const int *right_value = right;

	if (*left_value < *right_value) {
		return -1;
	}
	if (*left_value > *right_value) {
		return 1;
	}
	return 0;
}

static int indexed_heap_compare(const void *left, const void *right)
{
	const struct indexed_heap_item *left_item = left;
	const struct indexed_heap_item *right_item = right;

	if (left_item->value < right_item->value) {
		return -1;
	}
	if (left_item->value > right_item->value) {
		return 1;
	}
	return 0;
}

static void update_heap_index(
	void *item,
	size_t index,
	void *user_data)
{
	struct indexed_heap_item *heap_item = item;

	(void)user_data;
	heap_item->index = index;
}

static int test_hash_table(void)
{
	struct qhw_hash_table table;
	size_t overflow_buckets = (SIZE_MAX / sizeof(table.buckets[0])) + 1;
	int values[128];
	int one = 1;
	int two = 2;
	size_t reserved_buckets;
	size_t i;

	CHECK(qhw_hash_table_init(&table, overflow_buckets,
				  test_alloc, test_free, NULL) != 0);

	CHECK(qhw_hash_table_init(&table, 8, test_alloc,
				  test_free, NULL) == 0);
	CHECK(qhw_hash_table_insert(&table, 10, &one) == 0);
	CHECK(qhw_hash_table_insert(&table, 20, &two) == 0);
	CHECK(qhw_hash_table_find(&table, 10) == &one);
	CHECK(qhw_hash_table_find(&table, 20) == &two);
	CHECK(qhw_hash_table_insert(&table, 10, &two) != 0);
	CHECK(qhw_hash_table_remove(&table, 10) == &one);
	CHECK(qhw_hash_table_find(&table, 10) == NULL);
	CHECK(table.count == 1);
	qhw_hash_table_fini(&table, NULL, NULL);

	CHECK(qhw_hash_table_init(&table, 1, test_alloc,
				  test_free, NULL) == 0);
	CHECK(qhw_hash_table_reserve(&table, 16) == 0);
	reserved_buckets = table.bucket_count;
	for (i = 0; i < 16; i++) {
		values[i] = (int)i;
		CHECK(qhw_hash_table_insert(&table, (uint64_t)i + 1000,
					    &values[i]) == 0);
	}
	CHECK(table.bucket_count == reserved_buckets);
	qhw_hash_table_fini(&table, NULL, NULL);

	CHECK(qhw_hash_table_init(&table, 1, test_alloc,
				  test_free, NULL) == 0);
	for (i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
		values[i] = (int)i;
		CHECK(qhw_hash_table_insert(&table, (uint64_t)i + 1,
					    &values[i]) == 0);
	}
	CHECK(table.bucket_count > 1);
	for (i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
		CHECK(qhw_hash_table_find(&table, (uint64_t)i + 1) ==
			&values[i]);
	}
	qhw_hash_table_fini(&table, NULL, NULL);
	return 0;
}

static int test_heap(void)
{
	struct qhw_heap heap;
	struct indexed_heap_item indexed[] = {
		{ .value = 4, .index = QHW_HEAP_INVALID_INDEX },
		{ .value = 2, .index = QHW_HEAP_INVALID_INDEX },
		{ .value = 6, .index = QHW_HEAP_INVALID_INDEX },
	};
	int values[] = { 7, 3, 9, 1, 5 };
	int expected[] = { 1, 3, 5, 7, 9 };
	size_t i;
	struct indexed_heap_item *removed;

	CHECK(qhw_heap_init(&heap, int_compare, NULL, NULL,
			    test_realloc, test_free, NULL) == 0);
	for (i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
		CHECK(qhw_heap_push(&heap, &values[i]) == 0);
	}
	for (i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
		int *value = qhw_heap_pop(&heap);

		CHECK(value != NULL);
		CHECK(*value == expected[i]);
	}
	CHECK(qhw_heap_pop(&heap) == NULL);
	qhw_heap_fini(&heap);

	CHECK(qhw_heap_init(&heap, indexed_heap_compare, update_heap_index,
			    NULL, test_realloc, test_free, NULL) == 0);
	for (i = 0; i < sizeof(indexed) / sizeof(indexed[0]); i++) {
		CHECK(qhw_heap_push(&heap, &indexed[i]) == 0);
		CHECK(indexed[i].index != QHW_HEAP_INVALID_INDEX);
	}
	removed = qhw_heap_remove_at(&heap, indexed[1].index);
	CHECK(removed == &indexed[1]);
	CHECK(removed->index == QHW_HEAP_INVALID_INDEX);
	removed = qhw_heap_pop(&heap);
	CHECK(removed != NULL);
	CHECK(removed->index == QHW_HEAP_INVALID_INDEX);
	qhw_heap_fini(&heap);
	return 0;
}

static int test_list(void)
{
	struct qhw_list_node head;
	struct list_item first = { .value = 1 };
	struct list_item second = { .value = 2 };
	struct qhw_list_node *node;

	qhw_list_init(&head);
	CHECK(qhw_list_empty(&head));
	qhw_list_push_back(&head, &first.node);
	qhw_list_push_back(&head, &second.node);
	CHECK(!qhw_list_empty(&head));

	node = qhw_list_pop_front(&head);
	CHECK(qhw_container_of(node, struct list_item, node) == &first);
	node = qhw_list_pop_front(&head);
	CHECK(qhw_container_of(node, struct list_item, node) == &second);
	CHECK(qhw_list_pop_front(&head) == NULL);
	return 0;
}

static int test_rb_tree(void)
{
	struct qhw_rb_tree tree;
	struct qhw_rb_node nodes[3];
	uint64_t keys[] = { 30, 10, 20 };
	size_t i;
	struct qhw_rb_node *node;

	qhw_rb_tree_init(&tree);
	for (i = 0; i < 3; i++) {
		nodes[i].key = keys[i];
		nodes[i].value = &keys[i];
		CHECK(qhw_rb_tree_insert(&tree, &nodes[i]) == 0);
	}
	CHECK(qhw_rb_tree_find(&tree, 20) != NULL);
	CHECK(qhw_rb_tree_find(&tree, 99) == NULL);
	CHECK(qhw_rb_tree_insert(&tree, &nodes[0]) != 0);

	node = qhw_rb_tree_first(&tree);
	CHECK(node != NULL && node->key == 10);
	node = qhw_rb_tree_next(node);
	CHECK(node != NULL && node->key == 20);
	node = qhw_rb_tree_next(node);
	CHECK(node != NULL && node->key == 30);
	CHECK(qhw_rb_tree_next(node) == NULL);
	return 0;
}

static int test_ring(void)
{
	struct qhw_ring ring;
	void *items[2];
	int one = 1;
	int two = 2;
	int three = 3;

	qhw_ring_init(&ring, items, 2);
	CHECK(qhw_ring_empty(&ring));
	CHECK(qhw_ring_push(&ring, NULL) != 0);
	CHECK(qhw_ring_push(&ring, &one) == 0);
	CHECK(qhw_ring_push(&ring, &two) == 0);
	CHECK(qhw_ring_push(&ring, &three) != 0);
	CHECK(qhw_ring_pop(&ring) == &one);
	CHECK(qhw_ring_push(&ring, &three) == 0);
	CHECK(qhw_ring_pop(&ring) == &two);
	CHECK(qhw_ring_pop(&ring) == &three);
	CHECK(qhw_ring_pop(&ring) == NULL);
	return 0;
}

int main(void)
{
	CHECK(test_hash_table() == 0);
	CHECK(test_heap() == 0);
	CHECK(test_list() == 0);
	CHECK(test_rb_tree() == 0);
	CHECK(test_ring() == 0);
	printf("qhw-datastructures smoke test passed\n");
	return 0;
}
