#ifndef HASHTABLE_KEY_TEST_HELPER_H
#define HASHTABLE_KEY_TEST_HELPER_H

#include <cplat/hashtable/hashtable.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    typedef struct test_key_table
    {
        unsigned char mgmt[512];
        cplat_hashtable *ht;
    } test_key_table;

    extern void test_key_table_init(test_key_table *tbl, cplat_hashtable_field_type key_type, size_t capacity,
                                    size_t key_size, size_t key_storage_size);
    extern void test_key_table_set_key_type(test_key_table *tbl, cplat_hashtable_field_type key_type);
    extern char *test_key_table_entry_key(const test_key_table *tbl, size_t rec);
    extern uint32_t *test_key_table_entry_key_length(const test_key_table *tbl, size_t rec);
    extern size_t test_hashtable_hash_key(const test_key_table *tbl, const void *key, size_t key_size);
    extern int test_hashtable_key_equal(const test_key_table *tbl, size_t rec, const void *key, size_t key_size);
    extern int test_hashtable_key_fits(const test_key_table *tbl, const void *key, size_t key_size);
    extern size_t test_hashtable_field_input_size(cplat_hashtable_field_type type, size_t fixed_size,
                                                  const void *value);
    extern int test_hashtable_fixed_string_fits(cplat_hashtable_field_type type, size_t fixed_size, const void *value);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* HASHTABLE_KEY_TEST_HELPER_H */
