#ifndef HASHTABLE_ARENA_TEST_HELPER_H
#define HASHTABLE_ARENA_TEST_HELPER_H

#include <cplat/hashtable/hashtable.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

#define TEST_ARENA_CAP 4U

    typedef struct test_arena_table
    {
        unsigned char mgmt[512];
        unsigned char data[512];
        cplat_hashtable *ht;
    } test_arena_table;

    extern void test_arena_table_init(test_arena_table *tbl, cplat_hashtable_field_type key_type,
                                      cplat_hashtable_field_type value_type, size_t key_size, size_t value_size,
                                      size_t key_storage_size, size_t value_storage_size);
    extern int test_arena_key_find_free(const test_arena_table *tbl, size_t rec, int replace, const void *key,
                                        size_t *offset_out);
    extern int test_arena_value_find_free(const test_arena_table *tbl, size_t rec, int replace, const void *value,
                                          size_t *offset_out);
    extern void test_arena_key_store(test_arena_table *tbl, size_t rec, const void *key, size_t key_size,
                                     size_t storage_offset);
    extern void test_arena_value_store(test_arena_table *tbl, size_t rec, const void *value, size_t storage_offset);
    extern int test_arena_value_replace(test_arena_table *tbl, size_t rec, const void *value, int *growth_requested_out,
                                        size_t *value_storage_min_out);
    extern void test_arena_release_key(test_arena_table *tbl, size_t rec);
    extern void test_arena_release_value(test_arena_table *tbl, size_t rec);
    extern void test_arena_compact_keys(test_arena_table *tbl);
    extern void test_arena_compact_values(test_arena_table *tbl);
    extern int test_arena_validate_keys(const test_arena_table *tbl);
    extern int test_arena_validate_values(const test_arena_table *tbl);
    extern uint64_t test_arena_key_free_count(const test_arena_table *tbl);
    extern uint64_t test_arena_value_free_count(const test_arena_table *tbl);
    extern uint64_t test_arena_value_offset(const test_arena_table *tbl, size_t rec);
    extern uint64_t test_arena_value_storage_used(const test_arena_table *tbl);
    extern const char *test_arena_value_text(const test_arena_table *tbl, size_t rec);
    extern int test_arena_same_values(const test_arena_table *left, const test_arena_table *right);
    extern uint64_t test_arena_key_storage_used(const test_arena_table *tbl);
    extern uint32_t test_arena_entry_key_length(const test_arena_table *tbl, size_t rec);
    extern int test_arena_validate_free_list_case(uint64_t free_count, const uint64_t *offsets, const uint64_t *sizes,
                                                  size_t storage_size, uint64_t used, size_t capacity);
    extern int test_arena_validate_used_block_case(uint64_t free_count, const uint64_t *offsets, const uint64_t *sizes,
                                                   size_t storage_size, uint64_t offset, uint64_t size);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* HASHTABLE_ARENA_TEST_HELPER_H */
