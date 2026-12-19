#include "hashtable_key_test_helper.h"

#include "hashtable.h"

#include <string.h>

static cplat_hashtable s_key_ht;

void test_key_table_init(test_key_table *tbl, cplat_hashtable_field_type key_type, size_t capacity, size_t key_size,
                         size_t key_storage_size)
{
    struct hashtable_persist_header *hdr;

    memset(tbl->mgmt, 0, sizeof(tbl->mgmt));
    memset(&s_key_ht, 0, sizeof(s_key_ht));

    hdr = (struct hashtable_persist_header *)tbl->mgmt;
    hdr->config.capacity = capacity;
    hdr->config.key_type = key_type;
    hdr->config.key_size = key_size;
    hdr->config.key_storage_size = key_storage_size;
    hdr->config.timestamp_scope = CPLAT_HASHTABLE_TIMESTAMP_SCOPE_TABLE;

    s_key_ht.hdr = hdr;
    s_key_ht.off_entries = (sizeof(*hdr) + 7U) & ~(size_t)7U;
    s_key_ht.key_offset = ENTRY_BINARY_KEY_OFFSET;
    s_key_ht.entry_stride = 48U;
    s_key_ht.key_is_variable = (key_type == CPLAT_HASHTABLE_FIELD_VARIABLE_STRING) ? 1U : 0U;
    tbl->ht = &s_key_ht;
}

void test_key_table_set_key_type(test_key_table *tbl, cplat_hashtable_field_type key_type)
{
    tbl->ht->hdr->config.key_type = key_type;
    tbl->ht->key_is_variable = (key_type == CPLAT_HASHTABLE_FIELD_VARIABLE_STRING) ? 1U : 0U;
}

char *test_key_table_entry_key(const test_key_table *tbl, size_t rec)
{
    return hashtable_entry_key(tbl->ht, rec);
}

uint32_t *test_key_table_entry_key_length(const test_key_table *tbl, size_t rec)
{
    return hashtable_entry_key_length(tbl->ht, rec);
}

size_t test_hashtable_hash_key(const test_key_table *tbl, const void *key, size_t key_size)
{
    return hashtable_hash_key(tbl->ht, key, key_size);
}

int test_hashtable_key_equal(const test_key_table *tbl, size_t rec, const void *key, size_t key_size)
{
    return hashtable_key_equal(tbl->ht, rec, key, key_size);
}

int test_hashtable_key_fits(const test_key_table *tbl, const void *key, size_t key_size)
{
    return hashtable_key_fits(tbl->ht, key, key_size);
}

size_t test_hashtable_field_input_size(cplat_hashtable_field_type type, size_t fixed_size, const void *value)
{
    return hashtable_field_input_size(type, fixed_size, value);
}

int test_hashtable_fixed_string_fits(cplat_hashtable_field_type type, size_t fixed_size, const void *value)
{
    return hashtable_fixed_string_fits(type, fixed_size, value);
}
