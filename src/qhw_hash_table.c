#include <qhw_datastructures/qhw_hash_table.h>

#include <string.h>

#define QHW_HASH_MAX_LOAD_DEN 4U
#define QHW_HASH_MIN_BUCKET_COUNT 8U

static size_t qhw_hash_index(uint64_t key, size_t bucket_count)
{
	key ^= key >> 33;
	key *= UINT64_C(0xff51afd7ed558ccd);
	key ^= key >> 33;
	key *= UINT64_C(0xc4ceb9fe1a85ec53);
	key ^= key >> 33;
	return (size_t)(key % bucket_count);
}

static size_t qhw_hash_load_limit(size_t bucket_count)
{
	size_t slack = bucket_count / QHW_HASH_MAX_LOAD_DEN;

	if (slack == 0 && bucket_count > 1) {
		slack = 1;
	}

	return bucket_count - slack;
}

static int qhw_hash_bucket_count_for_entries(
	size_t current_bucket_count,
	size_t entry_count,
	size_t *out_bucket_count)
{
	size_t bucket_count = current_bucket_count;

	if (bucket_count < QHW_HASH_MIN_BUCKET_COUNT) {
		bucket_count = QHW_HASH_MIN_BUCKET_COUNT;
	}

	while (qhw_hash_load_limit(bucket_count) < entry_count) {
		if (bucket_count > SIZE_MAX / 2) {
			return -1;
		}
		bucket_count *= 2;
	}

	*out_bucket_count = bucket_count;
	return 0;
}

static int qhw_hash_table_alloc_buckets(
	struct qhw_hash_table *table,
	size_t bucket_count,
	struct qhw_hash_entry ***out_buckets)
{
	size_t bytes;
	struct qhw_hash_entry **buckets;

	if (bucket_count == 0 ||
		bucket_count > SIZE_MAX / sizeof(*buckets)) {
		return -1;
	}

	bytes = bucket_count * sizeof(*buckets);
	buckets = table->alloc_fn(bytes, table->user_data);
	if (buckets == NULL) {
		return -1;
	}

	memset(buckets, 0, bytes);
	*out_buckets = buckets;
	return 0;
}

int qhw_hash_table_init(
	struct qhw_hash_table *table,
	size_t bucket_count,
	qhw_util_alloc_fn alloc_fn,
	qhw_util_free_fn free_fn,
	void *user_data)
{
	struct qhw_hash_entry **buckets;

	if (table == NULL || bucket_count == 0 ||
		alloc_fn == NULL || free_fn == NULL) {
		return -1;
	}

	memset(table, 0, sizeof(*table));
	table->alloc_fn = alloc_fn;
	table->free_fn = free_fn;
	table->user_data = user_data;
	if (qhw_hash_table_alloc_buckets(table, bucket_count,
					 &buckets) != 0) {
		memset(table, 0, sizeof(*table));
		return -1;
	}

	table->buckets = buckets;
	table->bucket_count = bucket_count;
	table->count = 0;
	return 0;
}

void qhw_hash_table_fini(
	struct qhw_hash_table *table,
	void (*free_value)(void *value, void *user_data),
	void *free_value_data)
{
	size_t i;

	if (table == NULL || table->buckets == NULL) {
		return;
	}

	for (i = 0; i < table->bucket_count; i++) {
		struct qhw_hash_entry *entry = table->buckets[i];

		while (entry != NULL) {
			struct qhw_hash_entry *next = entry->next;

			if (free_value != NULL) {
				free_value(entry->value, free_value_data);
			}
			table->free_fn(entry, table->user_data);
			entry = next;
		}
	}

	table->free_fn(table->buckets, table->user_data);
	memset(table, 0, sizeof(*table));
}

int qhw_hash_table_reserve(
	struct qhw_hash_table *table,
	size_t min_entry_count)
{
	struct qhw_hash_entry **buckets;
	struct qhw_hash_entry **old_buckets;
	size_t new_bucket_count;
	size_t old_bucket_count;
	size_t i;

	if (table == NULL || table->buckets == NULL) {
		return -1;
	}

	if (min_entry_count <= qhw_hash_load_limit(table->bucket_count)) {
		return 0;
	}

	if (qhw_hash_bucket_count_for_entries(table->bucket_count,
					      min_entry_count,
					      &new_bucket_count) != 0) {
		return -1;
	}

	if (qhw_hash_table_alloc_buckets(table, new_bucket_count,
					 &buckets) != 0) {
		return -1;
	}

	old_buckets = table->buckets;
	old_bucket_count = table->bucket_count;
	for (i = 0; i < old_bucket_count; i++) {
		struct qhw_hash_entry *entry = old_buckets[i];

		while (entry != NULL) {
			struct qhw_hash_entry *next = entry->next;
			size_t index = qhw_hash_index(entry->key,
						      new_bucket_count);

			entry->next = buckets[index];
			buckets[index] = entry;
			entry = next;
		}
	}

	table->buckets = buckets;
	table->bucket_count = new_bucket_count;
	table->free_fn(old_buckets, table->user_data);
	return 0;
}

static int qhw_hash_table_grow_for_insert(struct qhw_hash_table *table)
{
	size_t required_entries;

	if (table->count == SIZE_MAX) {
		return -1;
	}

	if (table->count + 1 <= qhw_hash_load_limit(table->bucket_count)) {
		return 0;
	}

	required_entries = table->count + 1;
	return qhw_hash_table_reserve(table, required_entries);
}

int qhw_hash_table_insert(
	struct qhw_hash_table *table,
	uint64_t key,
	void *value)
{
	size_t index;
	struct qhw_hash_entry *entry;

	if (table == NULL || table->buckets == NULL || value == NULL) {
		return -1;
	}

	index = qhw_hash_index(key, table->bucket_count);
	entry = table->buckets[index];
	while (entry != NULL) {
		if (entry->key == key) {
			return -1;
		}
		entry = entry->next;
	}

	if (qhw_hash_table_grow_for_insert(table) != 0) {
		return -1;
	}

	entry = table->alloc_fn(sizeof(*entry), table->user_data);
	if (entry == NULL) {
		return -1;
	}

	index = qhw_hash_index(key, table->bucket_count);
	entry->key = key;
	entry->value = value;
	entry->next = table->buckets[index];
	table->buckets[index] = entry;
	table->count++;
	return 0;
}

void *qhw_hash_table_find(
	struct qhw_hash_table *table,
	uint64_t key)
{
	size_t index;
	struct qhw_hash_entry *entry;

	if (table == NULL || table->buckets == NULL) {
		return NULL;
	}

	index = qhw_hash_index(key, table->bucket_count);
	entry = table->buckets[index];
	while (entry != NULL) {
		if (entry->key == key) {
			return entry->value;
		}
		entry = entry->next;
	}

	return NULL;
}

void *qhw_hash_table_remove(
	struct qhw_hash_table *table,
	uint64_t key)
{
	size_t index;
	struct qhw_hash_entry **cursor;

	if (table == NULL || table->buckets == NULL) {
		return NULL;
	}

	index = qhw_hash_index(key, table->bucket_count);
	cursor = &table->buckets[index];
	while (*cursor != NULL) {
		struct qhw_hash_entry *entry = *cursor;

		if (entry->key == key) {
			void *value = entry->value;

			*cursor = entry->next;
			table->free_fn(entry, table->user_data);
			table->count--;
			return value;
		}
		cursor = &entry->next;
	}

	return NULL;
}
