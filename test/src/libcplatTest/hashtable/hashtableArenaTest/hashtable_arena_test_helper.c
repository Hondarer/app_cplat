#include "hashtable_arena_test_helper.h"

#include "hashtable.h"

#include <string.h>

static cplat_hashtable s_arena_hts[4];
static size_t s_arena_ht_idx = 0U;

void test_arena_table_init(test_arena_table *tbl, cplat_hashtable_field_type key_type,
                           cplat_hashtable_field_type value_type, size_t key_size, size_t value_size,
                           size_t key_storage_size, size_t value_storage_size)
{
    struct hashtable_persist_header *hdr;
    cplat_hashtable *ht;
    size_t key_field_size;

    memset(tbl->mgmt, 0, sizeof(tbl->mgmt));
    memset(tbl->data, 0, sizeof(tbl->data));

    ht = &s_arena_hts[s_arena_ht_idx % 4U];
    s_arena_ht_idx++;
    memset(ht, 0, sizeof(*ht));

    hdr = (struct hashtable_persist_header *)tbl->mgmt;
    hdr->config.capacity = TEST_ARENA_CAP;
    hdr->config.key_type = key_type;
    hdr->config.value_type = value_type;
    hdr->config.key_size = key_size;
    hdr->config.value_size = value_size;
    hdr->config.key_storage_size = key_storage_size;
    hdr->config.value_storage_size = value_storage_size;
    hdr->config.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE;

    ht->hdr = hdr;
    ht->data = tbl->data;
    ht->key_is_variable = (key_type == CPLAT_HASHTABLE_FIELD_VARIABLE_STRING) ? 1U : 0U;
    ht->value_is_variable = (value_type == CPLAT_HASHTABLE_FIELD_VARIABLE_STRING) ? 1U : 0U;
    ht->off_bucket_head = (sizeof(*hdr) + 7U) & ~(size_t)7U;
    ht->off_entries = ht->off_bucket_head + (TEST_ARENA_CAP * sizeof(uint64_t));
    ht->key_offset = ENTRY_BINARY_KEY_OFFSET;
    key_field_size = (ht->key_is_variable != 0U) ? sizeof(struct hashtable_string_ref) : key_size;
    ht->entry_stride = (ht->key_offset + key_field_size + 7U) & ~(size_t)7U;
    ht->value_stride = value_size;
    ht->free_list_size = (TEST_ARENA_CAP + 1U) * sizeof(struct hashtable_free_block);
    ht->mgmt_size = ht->off_entries + (TEST_ARENA_CAP * ht->entry_stride) +
                    ((ht->key_is_variable != 0U) ? (ht->free_list_size + key_storage_size) : 0U);

    tbl->ht = ht;
    hashtable_reset_arenas(ht);
}

int test_arena_key_find_free(const test_arena_table *tbl, size_t rec, int replace, const void *key,
                             size_t *offset_out)
{
    return hashtable_key_storage_find_free(tbl->ht, rec, replace, key, offset_out);
}

int test_arena_value_find_free(const test_arena_table *tbl, size_t rec, int replace, const void *value,
                               size_t *offset_out)
{
    return hashtable_value_storage_find_free(tbl->ht, rec, replace, value, offset_out);
}

void test_arena_key_store(test_arena_table *tbl, size_t rec, const void *key, size_t key_size, size_t storage_offset)
{
    hashtable_key_store(tbl->ht, rec, key, key_size, storage_offset);
}

void test_arena_value_store(test_arena_table *tbl, size_t rec, const void *value, size_t storage_offset)
{
    hashtable_value_store(tbl->ht, rec, value, storage_offset);
}

int test_arena_value_replace(test_arena_table *tbl, size_t rec, const void *value, int *growth_requested_out,
                             size_t *value_storage_min_out)
{
    struct hashtable_growth_request growth;
    int ret;

    memset(&growth, 0, sizeof(growth));
    ret = hashtable_value_replace(tbl->ht, rec, value, &growth);
    *growth_requested_out = (growth.pressure == HASHTABLE_GROWTH_VALUE_STORAGE);
    *value_storage_min_out = growth.value_storage_min;
    return ret;
}

uint64_t test_arena_value_offset(const test_arena_table *tbl, size_t rec)
{
    return hashtable_value_ref_at(tbl->ht, rec)->offset;
}

uint64_t test_arena_value_storage_used(const test_arena_table *tbl)
{
    return tbl->ht->hdr->value_storage_used;
}

const char *test_arena_value_text(const test_arena_table *tbl, size_t rec)
{
    return (const char *)hashtable_value_storage(tbl->ht) + (size_t)hashtable_value_ref_at(tbl->ht, rec)->offset;
}

int test_arena_same_values(const test_arena_table *left, const test_arena_table *right)
{
    const struct hashtable_persist_header *l = left->ht->hdr;
    const struct hashtable_persist_header *r = right->ht->hdr;
    size_t rec;

    if ((l->value_storage_used != r->value_storage_used) || (l->value_free_count != r->value_free_count) ||
        (memcmp(hashtable_value_storage(left->ht), hashtable_value_storage(right->ht), l->config.value_storage_size) !=
         0) ||
        (memcmp(hashtable_value_free_list(left->ht), hashtable_value_free_list(right->ht),
                (size_t)l->value_free_count * sizeof(struct hashtable_free_block)) != 0))
    {
        return 0;
    }

    for (rec = 0; rec < TEST_ARENA_CAP; rec++)
    {
        if (memcmp(hashtable_value_ref_at(left->ht, rec), hashtable_value_ref_at(right->ht, rec),
                   sizeof(struct hashtable_string_ref)) != 0)
        {
            return 0;
        }
    }

    return 1;
}

void test_arena_release_key(test_arena_table *tbl, size_t rec)
{
    hashtable_release_key(tbl->ht, rec);
}

void test_arena_release_value(test_arena_table *tbl, size_t rec)
{
    hashtable_release_value(tbl->ht, rec);
}

void test_arena_compact_keys(test_arena_table *tbl)
{
    struct hashtable_arena arena;

    hashtable_key_arena(tbl->ht, &arena);
    hashtable_arena_compact(tbl->ht, &arena, hashtable_key_ref_at, tbl->ht->hdr->key_storage_used);
}

void test_arena_compact_values(test_arena_table *tbl)
{
    struct hashtable_arena arena;

    hashtable_value_arena(tbl->ht, &arena);
    hashtable_arena_compact(tbl->ht, &arena, hashtable_value_ref_at, tbl->ht->hdr->value_storage_used);
}

int test_arena_validate_keys(const test_arena_table *tbl)
{
    struct hashtable_arena arena;

    hashtable_key_arena(tbl->ht, &arena);
    return hashtable_arena_validate(&arena, tbl->ht->hdr->key_storage_used, TEST_ARENA_CAP);
}

int test_arena_validate_values(const test_arena_table *tbl)
{
    struct hashtable_arena arena;

    hashtable_value_arena(tbl->ht, &arena);
    return hashtable_arena_validate(&arena, tbl->ht->hdr->value_storage_used, TEST_ARENA_CAP);
}

uint64_t test_arena_key_free_count(const test_arena_table *tbl)
{
    return tbl->ht->hdr->key_free_count;
}

uint64_t test_arena_value_free_count(const test_arena_table *tbl)
{
    return tbl->ht->hdr->value_free_count;
}

uint64_t test_arena_key_storage_used(const test_arena_table *tbl)
{
    return tbl->ht->hdr->key_storage_used;
}

uint32_t test_arena_entry_key_size(const test_arena_table *tbl, size_t rec)
{
    return *hashtable_entry_key_size(tbl->ht, rec);
}

int test_arena_validate_free_list_case(uint64_t free_count, const uint64_t *offsets, const uint64_t *sizes,
                                       size_t storage_size, uint64_t used, size_t capacity)
{
    struct hashtable_free_block free_list[TEST_ARENA_CAP + 2U];
    unsigned char storage[64];
    struct hashtable_arena arena;
    uint64_t count = free_count;
    size_t i;

    memset(free_list, 0, sizeof(free_list));
    memset(storage, 0, sizeof(storage));
    if (offsets != NULL && sizes != NULL)
    {
        for (i = 0; i < (size_t)free_count && i < (TEST_ARENA_CAP + 2U); i++)
        {
            free_list[i].offset = offsets[i];
            free_list[i].size = sizes[i];
        }
    }

    arena.storage = storage;
    arena.free_list = free_list;
    arena.free_count = &count;
    arena.storage_size = storage_size;
    return hashtable_arena_validate(&arena, used, capacity);
}

int test_arena_validate_used_block_case(uint64_t free_count, const uint64_t *offsets, const uint64_t *sizes,
                                        size_t storage_size, uint64_t offset, uint64_t size)
{
    struct hashtable_free_block free_list[TEST_ARENA_CAP + 2U];
    unsigned char storage[64];
    struct hashtable_arena arena;
    uint64_t count = free_count;
    size_t i;

    memset(free_list, 0, sizeof(free_list));
    memset(storage, 0, sizeof(storage));
    for (i = 0; i < (size_t)free_count && i < (TEST_ARENA_CAP + 2U); i++)
    {
        free_list[i].offset = offsets[i];
        free_list[i].size = sizes[i];
    }

    arena.storage = storage;
    arena.free_list = free_list;
    arena.free_count = &count;
    arena.storage_size = storage_size;
    return hashtable_arena_validate_used_block(&arena, offset, size);
}
