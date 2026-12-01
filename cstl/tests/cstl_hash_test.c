#include <cstl.h>
#include "tinytest.h"

#include <stdlib.h>
#include <string.h>

typedef struct counted_value {
    int *value;
} counted_value;

static size_t copies;
static size_t moves;
static size_t destroys;
static size_t fail_copy_on;

static bool counted_equal(const void *left_, const void *right_) {
    const counted_value *left = (const counted_value *)left_;
    const counted_value *right = (const counted_value *)right_;
    return *left->value == *right->value;
}

static uint64_t counted_hash(const void *value_) {
    const counted_value *value = (const counted_value *)value_;
    return (uint64_t)(unsigned int)*value->value + UINT64_C(1);
}

static bool counted_copy(void *destination_, const void *source_) {
    counted_value *destination = (counted_value *)destination_;
    const counted_value *source = (const counted_value *)source_;

    if (fail_copy_on != 0u && copies + 1u == fail_copy_on)
        return false;
    destination->value = (int *)malloc(sizeof(*destination->value));
    if (destination->value == NULL)
        return false;
    *destination->value = *source->value;
    ++copies;
    return true;
}

static void counted_move(void *destination_, void *source_) {
    counted_value *destination = (counted_value *)destination_;
    counted_value *source = (counted_value *)source_;
    destination->value = source->value;
    source->value = NULL;
    ++moves;
}

static void counted_destroy(void *value_) {
    counted_value *value = (counted_value *)value_;
    free(value->value);
    value->value = NULL;
    ++destroys;
}

static const cmeta_type_traits counted_traits = {
    CMETA_TRAIT_EQUAL | CMETA_TRAIT_HASH | CMETA_TRAIT_COPY | CMETA_TRAIT_MOVE |
        CMETA_TRAIT_DESTROY,
    counted_equal, counted_hash, NULL, counted_copy, counted_move, counted_destroy
};

static const cmeta_type_desc counted_type = {
    "counted", sizeof(counted_value), _Alignof(counted_value), CMETA_T_OBJECT,
    NULL, &counted_traits
};

static const cmeta_type_desc no_hash_type = {
    "no_hash", sizeof(counted_value), _Alignof(counted_value), CMETA_T_OBJECT,
    NULL, NULL
};

static counted_value counted_make(int value) {
    counted_value result;
    result.value = (int *)malloc(sizeof(*result.value));
    *result.value = value;
    return result;
}

static void reset_counts(void) {
    copies = 0u;
    moves = 0u;
    destroys = 0u;
    fail_copy_on = 0u;
}

static size_t constant_hash(const void *key, size_t key_size, void *context) {
    (void)key;
    (void)key_size;
    (void)context;
    return 1u;
}

static int raw_int_compare_multimap(const void *left, const void *right,
                                    void *context) {
    int lhs = *(const int *)left;
    int rhs = *(const int *)right;
    (void)context;
    return (lhs > rhs) - (lhs < rhs);
}

suite("CSTL hash ownership") {
    it("keeps HashSet independent with collision and duplicate semantics") {
        hash_set_t set = {0};
        int key;
        uint64_t generation;

        check_equal(hash_set_init_bytes(
                        &set, sizeof(int), _Alignof(int), 4u,
                        constant_hash, hash_key_equal, NULL),
                    STL_OK);
        for (key = 0; key < 4; ++key)
            check_equal(hash_set_add(&set, &key), STL_OK);
        generation = hash_set_generation(&set);
        key = 2;
        check_equal(hash_set_add(&set, &key), STL_OK);
        check_equal(hash_set_generation(&set), generation);
        key = 4;
        check_equal(hash_set_add(&set, &key),
                    STL_CAPACITY_EXCEEDED);
        key = 1;
        check_equal(hash_set_remove(&set, &key), STL_OK);
        check_false(hash_set_contains(&set, &key));
        key = 3;
        check_true(hash_set_contains(&set, &key));
        hash_set_raw_destroy_storage(&set);
    }

    it("keeps collisions tombstones and rehash inside bucket arrays") {
        hash_map_t map = {0};
        int key;
        const int value = 90;
        size_t capacity;
        uint64_t generation;

        check_equal(hash_map_init_bytes(
                        &map, sizeof(int), _Alignof(int), sizeof(int),
                        _Alignof(int), 8u, constant_hash,
                        hash_key_equal, NULL), STL_OK);
        for (key = 0; key < 6; ++key)
            check_equal(hash_map_put(&map, &key, &value), STL_OK);
        check_true((uintptr_t)map.states < (uintptr_t)map.hashes);
        check_true((uintptr_t)map.hashes < (uintptr_t)map.keys);
        check_true((uintptr_t)map.keys < (uintptr_t)map.values);
        for (key = 0; key < 4; ++key)
            check_equal(hash_map_remove(&map, &key, NULL), STL_OK);
        check_equal(map.tombstones, (size_t)4u);
        capacity = hash_map_capacity(&map);
        generation = hash_map_generation(&map);
        check_equal(hash_map_reserve(&map, 2u), STL_OK);
        check_equal(hash_map_capacity(&map), capacity);
        check_equal(map.tombstones, (size_t)0u);
        check_equal(hash_map_generation(&map), generation + 1u);
        for (key = 4; key < 6; ++key)
            check_equal(*(const int *)hash_map_get_const(&map, &key),
                        value);
        for (key = 0; key < 4; ++key)
            check_equal(hash_map_get_const(&map, &key), NULL);
        hash_map_raw_destroy_storage(&map);
    }

    it("requires explicit raw callbacks and typed key traits") {
        hash_map_t map = {0};

        check_equal(hash_map_init_bytes(&map, sizeof(int), _Alignof(int),
                                              sizeof(int), _Alignof(int), 1u,
                                              NULL, hash_key_equal, NULL),
                    STL_INVALID_ARGUMENT);
        check_equal(hash_map_raw_init(&map, &no_hash_type, &counted_type, 1u),
                    STL_TRAIT_MISSING);
        check_equal(hash_map_init_bytes(&map, sizeof(int), 64u,
                                              sizeof(int), 64u, 0u,
                                              hash_bytes, hash_key_equal, NULL),
                    STL_OK);
        {
            const int key = 1;
            const int value = 1;
            uint64_t generation = hash_map_generation(&map);
            check_equal(hash_map_put(&map, &key, &value), STL_CAPACITY_EXCEEDED);
            check_equal(hash_map_generation(&map), generation);
        }
        hash_map_raw_destroy_storage(&map);
    }

    it("enforces live entry limits and honors raw alignment") {
        hash_map_t map = {0};
        const int one = 1;
        const int two = 2;
        const int value = 9;
        const void *stored_key;
        size_t slot;
        uint64_t generation;

        check_equal(hash_map_init_bytes(&map, sizeof(one), 64u, sizeof(value), 64u, 1u,
                                              hash_bytes, hash_key_equal, NULL),
                    STL_OK);
        check_equal(hash_map_reserve(&map, 2u), STL_CAPACITY_EXCEEDED);
        check_equal(hash_map_put(&map, &one, &value), STL_OK);
        stored_key = NULL;
        for (slot = 0u; slot < hash_map_capacity(&map); ++slot) {
            stored_key = hash_map_key_at(&map, slot);
            if (stored_key != NULL) break;
        }
        check_not_null(stored_key);
        check_equal((uintptr_t)stored_key % 64u, 0u);
        check_equal((uintptr_t)hash_map_get(&map, &one) % 64u, 0u);
        generation = map.generation;
        check_equal(hash_map_put(&map, &two, &value), STL_CAPACITY_EXCEEDED);
        check_equal(map.generation, generation);
        hash_map_raw_destroy_storage(&map);
    }

    it("rolls failed first hash mutations back to the exact typed zero") {
        hash_map_t map =
            SALTS_STL_HASH_MAP_INITIALIZER_WITH_TYPES(
                int, counted_value, &cmeta_type_int, &counted_type);
        hash_set_t set =
            SALTS_STL_HASH_SET_INITIALIZER_WITH_TYPE(
                counted_value, &counted_type);
        hash_map_t map_before;
        hash_set_t set_before;
        const int key = 7;
        counted_value map_value;
        counted_value set_key;

        reset_counts();
        map_value = counted_make(70);
        set_key = counted_make(9);
        map_before = map;
        set_before = set;

        fail_copy_on = 1u;
        check_equal(hash_map_put(&map, &key, &map_value), STL_OUT_OF_MEMORY);
        check_equal(memcmp(&map, &map_before, sizeof(map)), 0);
        check_false(map.initialized);
        check_null(map.states);

        reset_counts();
        fail_copy_on = 1u;
        check_equal(hash_set_add(&set, &set_key), STL_OUT_OF_MEMORY);
        check_equal(memcmp(&set, &set_before, sizeof(set)), 0);
        check_false(set.table.initialized);
        check_null(set.table.states);

        fail_copy_on = 0u;
        counted_destroy(&map_value);
        counted_destroy(&set_key);
    }

    it("rolls a failed first MultiMap put back to the exact typed zero") {
        multimap_t map =
            SALTS_STL_MULTIMAP_INITIALIZER_WITH_TYPES(
                int, counted_value, &cmeta_type_int, &counted_type);
        multimap_t before = map;
        const int key = 5;
        counted_value value;

        reset_counts();
        value = counted_make(50);
        fail_copy_on = 1u;
        check_equal(multimap_put(&map, &key, &value), STL_OUT_OF_MEMORY);
        check_equal(memcmp(&map, &before, sizeof(map)), 0);
        check_null(map.impl);

        fail_copy_on = 0u;
        counted_destroy(&value);
    }

    it("keeps replacement transactional including self aliases") {
        hash_map_t map = {0};
        counted_value key;
        counted_value first;
        counted_value second;
        counted_value *stored;
        uint64_t generation;

        reset_counts();
        key = counted_make(1);
        first = counted_make(7);
        second = counted_make(8);
        check_equal(hash_map_raw_init(&map, &counted_type, &counted_type, 2u), STL_OK);
        check_equal(hash_map_put(&map, &key, &first), STL_OK);
        generation = map.generation;
        fail_copy_on = copies + 1u;
        check_equal(hash_map_put(&map, &key, &second), STL_OUT_OF_MEMORY);
        stored = (counted_value *)hash_map_get(&map, &key);
        check_equal(*stored->value, 7);
        check_equal(map.generation, generation);
        fail_copy_on = 0u;
        check_equal(hash_map_put(&map, &key, stored), STL_OK);
        check_equal(*((counted_value *)hash_map_get(&map, &key))->value, 7);
        hash_map_raw_destroy_storage(&map);
        counted_destroy(&key);
        counted_destroy(&first);
        counted_destroy(&second);
    }

    it("moves removals without writing output for a miss and balances clear destroy") {
        hash_map_t map = {0};
        counted_value key;
        counted_value value;
        counted_value out = {0};
        counted_value unchanged = {0};
        counted_value missing;

        reset_counts();
        key = counted_make(4);
        value = counted_make(5);
        missing = counted_make(6);
        unchanged = counted_make(77);
        check_equal(hash_map_raw_init(&map, &counted_type, &counted_type, 2u), STL_OK);
        check_equal(hash_map_put(&map, &key, &value), STL_OK);
        check_equal(hash_map_remove(&map, &missing, &unchanged), STL_NOT_FOUND);
        check_equal(*unchanged.value, 77);
        check_equal(hash_map_remove(&map, &key, &out), STL_OK);
        check_equal(*out.value, 5);
        counted_destroy(&out);
        check_equal(hash_map_put(&map, &key, &value), STL_OK);
        hash_map_clear(&map);
        hash_map_raw_destroy_storage(&map);
        counted_destroy(&key);
        counted_destroy(&value);
        counted_destroy(&missing);
        counted_destroy(&unchanged);
    }

    it("keeps failed from arrays unchanged and makes duplicate set add a no-op") {
        hash_map_t map = {0};
        hash_map_t before;
        hash_set_t set = {0};
        const int keys[] = {1, 2};
        const int values[] = {3, 4};
        uint64_t generation;

        check_equal(hash_map_init_bytes(&map, sizeof(int), _Alignof(int), sizeof(int),
                                              _Alignof(int), 1u, hash_bytes,
                                              hash_key_equal, NULL), STL_OK);
        hash_map_raw_destroy_storage(&map);
        before = map;
        check_equal(hash_map_from_arrays_bytes(&map, keys, values, 2u, sizeof(int),
                                                     _Alignof(int), sizeof(int), _Alignof(int),
                                                     1u, hash_bytes,
                                                     hash_key_equal, NULL),
                    STL_CAPACITY_EXCEEDED);
        check_equal(memcmp(&map, &before, sizeof(map)), 0);
        check_equal(hash_set_init_bytes(&set, sizeof(int), _Alignof(int), 2u,
                                              hash_bytes, hash_key_equal, NULL),
                    STL_OK);
        check_equal(hash_set_add(&set, &keys[0]), STL_OK);
        generation = set.table.generation;
        check_equal(hash_set_add(&set, &keys[0]), STL_OK);
        check_equal(hash_set_size(&set), (size_t)1u);
        check_equal(set.table.generation, generation);
        hash_set_raw_destroy_storage(&set);
    }

    it("commits typed from arrays only after every copy succeeds") {
        hash_map_t map = {0};
        hash_map_t before;
        counted_value keys[2];
        counted_value values[2];

        reset_counts();
        keys[0] = counted_make(1);
        keys[1] = counted_make(2);
        values[0] = counted_make(3);
        values[1] = counted_make(4);
        check_equal(hash_map_raw_init(&map, &counted_type, &counted_type, 2u), STL_OK);
        hash_map_raw_destroy_storage(&map);
        before = map;
        fail_copy_on = 3u;
        check_equal(hash_map_raw_from_arrays(&map, keys, values, 2u, &counted_type,
                                               &counted_type, 2u), STL_OUT_OF_MEMORY);
        check_equal(memcmp(&map, &before, sizeof(map)), 0);
        counted_destroy(&keys[0]);
        counted_destroy(&keys[1]);
        counted_destroy(&values[0]);
        counted_destroy(&values[1]);
    }

    it("keeps lifecycle generations transactional around reserve and tombstones") {
        hash_map_t map = {0};
        hash_map_t before;
        const int one = 1;
        const int two = 2;
        const int value = 7;
        uint64_t generation;

        check_equal(hash_map_init_bytes(&map, sizeof(int), _Alignof(int), sizeof(int),
                                              _Alignof(int), 2u, hash_bytes,
                                              hash_key_equal, NULL), STL_OK);
        before = map;
        check_equal(hash_map_init_bytes(&map, sizeof(int), _Alignof(int), sizeof(int),
                                              _Alignof(int), 2u, hash_bytes,
                                              hash_key_equal, NULL), STL_INVALID_ARGUMENT);
        check_equal(memcmp(&map, &before, sizeof(map)), 0);
        check_equal(hash_map_put(&map, &one, &value), STL_OK);
        check_equal(hash_map_remove(&map, &one, NULL), STL_OK);
        generation = map.generation;
        check_equal(hash_map_reserve(&map, 1u), STL_OK);
        check_true(map.generation > generation);
        hash_map_raw_destroy_storage(&map);
        generation = map.generation;
        check_equal(hash_map_init_bytes(&map, sizeof(int), _Alignof(int), sizeof(int),
                                              _Alignof(int), 2u, hash_bytes,
                                              hash_key_equal, NULL), STL_OK);
        check_equal(map.generation, generation + UINT64_C(1));
        check_equal(hash_map_put(&map, &two, &value), STL_OK);
        hash_map_raw_destroy_storage(&map);
    }

    it("copies an aliased value before an insertion can rehash storage") {
        hash_map_t map = {0};
        int key;
        const int source_key = 1;
        const int alias_key = 99;
        const int value = 41;
        const int *aliased_value;

        check_equal(hash_map_init_bytes(&map, sizeof(int), _Alignof(int), sizeof(int),
                                              _Alignof(int), 12u, hash_bytes,
                                              hash_key_equal, NULL), STL_OK);
        for (key = 1; key <= 11; ++key)
            check_equal(hash_map_put(&map, &key, &value), STL_OK);
        aliased_value = (const int *)hash_map_get_const(&map, &source_key);
        check_not_null(aliased_value);
        check_equal(hash_map_put(&map, &alias_key, aliased_value), STL_OK);
        check_equal(*(const int *)hash_map_get_const(&map, &source_key), 41);
        check_equal(*(const int *)hash_map_get_const(&map, &alias_key), 41);
        hash_map_raw_destroy_storage(&map);
    }

    it("advances destroy generation exactly once for empty and live handles") {
        hash_map_t map = {0};
        hash_set_t set = {0};
        const int key = 1;
        const int value = 2;

        check_equal(hash_map_init_bytes(&map, sizeof(int), _Alignof(int), sizeof(int),
                                              _Alignof(int), 1u, hash_bytes,
                                              hash_key_equal, NULL), STL_OK);
        check_equal(hash_map_generation(&map), UINT64_C(1));
        hash_map_raw_destroy_storage(&map);
        check_equal(hash_map_generation(&map), UINT64_C(2));
        hash_map_raw_destroy_storage(&map);
        check_equal(hash_map_generation(&map), UINT64_C(2));
        check_equal(hash_map_init_bytes(&map, sizeof(int), _Alignof(int), sizeof(int),
                                              _Alignof(int), 1u, hash_bytes,
                                              hash_key_equal, NULL), STL_OK);
        check_equal(hash_map_put(&map, &key, &value), STL_OK);
        check_equal(hash_map_generation(&map), UINT64_C(4));
        hash_map_raw_destroy_storage(&map);
        check_equal(hash_map_generation(&map), UINT64_C(5));

        check_equal(hash_set_init_bytes(&set, sizeof(int), _Alignof(int), 1u,
                                              hash_bytes, hash_key_equal, NULL),
                    STL_OK);
        hash_set_raw_destroy_storage(&set);
        check_equal(hash_set_generation(&set), UINT64_C(2));
        check_equal(hash_set_init_bytes(&set, sizeof(int), _Alignof(int), 1u,
                                              hash_bytes, hash_key_equal, NULL),
                    STL_OK);
        check_equal(hash_set_add(&set, &key), STL_OK);
        hash_set_raw_destroy_storage(&set);
        check_equal(hash_set_generation(&set), UINT64_C(5));
    }

    it("keeps ordered multimap duplicates under one element limit") {
        multimap_t map = {0};
        const int one = 1;
        const int two = 2;
        const int first = 7;
        const int second = 8;
        int out = 0;

        check_equal(multimap_init_bytes(
                        &map, sizeof(int), _Alignof(int), sizeof(int),
                        _Alignof(int), 2u, raw_int_compare_multimap, NULL),
                    STL_OK);
        check_equal(multimap_put(&map, &one, &first), STL_OK);
        check_equal(multimap_put(&map, &one, &second), STL_OK);
        check_equal(multimap_count(&map, &one), (size_t)2u);
        check_equal(multimap_put(&map, &two, &first),
                    STL_CAPACITY_EXCEEDED);
        check_true(multimap_remove(&map, &one, &out));
        check_equal(out, 8);
        check_equal(multimap_erase(&map, &one), (size_t)1u);
        check_true(multimap_empty(&map));
        multimap_raw_destroy_storage(&map);
    }

    it("counts typed set ownership and accepts duplicate arrays by live entry limit") {
        hash_set_t set = {0};
        hash_map_t map = {0};
        counted_value key;
        const int keys[] = {1, 1};
        const int values[] = {3, 4};
        uint64_t generation;

        reset_counts();
        key = counted_make(1);
        check_equal(hash_set_raw_init(&set, &counted_type, 1u), STL_OK);
        check_equal(hash_set_add(&set, &key), STL_OK);
        generation = hash_set_generation(&set);
        check_equal(copies, (size_t)1u);
        check_equal(hash_set_add(&set, &key), STL_OK);
        check_equal(copies, (size_t)1u);
        check_equal(hash_set_generation(&set), generation);
        hash_set_raw_destroy_storage(&set);
        counted_destroy(&key);
        check_equal(destroys, (size_t)3u);

        check_equal(hash_map_from_arrays_bytes(&map, keys, values, 2u, sizeof(int),
                                                     _Alignof(int), sizeof(int), _Alignof(int),
                                                     1u, hash_bytes,
                                                     hash_key_equal, NULL), STL_OK);
        check_equal(hash_map_size(&map), (size_t)1u);
        check_equal(*(const int *)hash_map_get_const(&map, &keys[0]), 4);
        check_equal(hash_map_entry_limit(&map), (size_t)1u);
        hash_map_raw_destroy_storage(&map);
    }

    it("rejects reserve metadata overflow without changing a SIZE_MAX-limited map") {
        hash_map_t map = {0};
        hash_map_t before;
        const int key = 1;
        const int value = 1;

        check_equal(hash_map_init_bytes(&map, sizeof(int), _Alignof(int), sizeof(int),
                                              _Alignof(int), SIZE_MAX, hash_bytes,
                                              hash_key_equal, NULL), STL_OK);
        check_equal(hash_map_put(&map, &key, &value), STL_OK);
        before = map;
        check_equal(hash_map_reserve(&map, SIZE_MAX), STL_CAPACITY_EXCEEDED);
        check_equal(memcmp(&map, &before, sizeof(map)), 0);
        hash_map_raw_destroy_storage(&map);
    }

    it("balances typed clear and NULL removal ownership") {
        hash_map_t map = {0};
        counted_value keys[2];
        counted_value values[2];

        reset_counts();
        keys[0] = counted_make(1); keys[1] = counted_make(2);
        values[0] = counted_make(3); values[1] = counted_make(4);
        check_equal(hash_map_raw_init(&map, &counted_type, &counted_type, 2u), STL_OK);
        check_equal(hash_map_put(&map, &keys[0], &values[0]), STL_OK);
        check_equal(hash_map_put(&map, &keys[1], &values[1]), STL_OK);
        check_equal(copies, (size_t)4u);
        check_equal(moves, (size_t)4u);
        hash_map_clear(&map);
        check_equal(destroys, (size_t)8u);
        hash_map_raw_destroy_storage(&map);
        counted_destroy(&keys[0]); counted_destroy(&keys[1]);
        counted_destroy(&values[0]); counted_destroy(&values[1]);
        check_equal(destroys, (size_t)12u);

        reset_counts();
        keys[0] = counted_make(5); values[0] = counted_make(6);
        check_equal(hash_map_raw_init(&map, &counted_type, &counted_type, 1u), STL_OK);
        check_equal(hash_map_put(&map, &keys[0], &values[0]), STL_OK);
        check_equal(hash_map_remove(&map, &keys[0], NULL), STL_OK);
        check_equal(destroys, (size_t)4u);
        hash_map_raw_destroy_storage(&map);
        counted_destroy(&keys[0]); counted_destroy(&values[0]);
        check_equal(destroys, (size_t)6u);
    }

    it("moves and destroys typed entries during rehash") {
        hash_map_t map = {0};
        counted_value keys[12];
        counted_value values[12];
        size_t index;

        reset_counts();
        for (index = 0u; index < 12u; ++index) {
            keys[index] = counted_make((int)index + 1);
            values[index] = counted_make((int)index + 101);
        }
        check_equal(hash_map_raw_init(&map, &counted_type, &counted_type, 12u), STL_OK);
        for (index = 0u; index < 12u; ++index)
            check_equal(hash_map_put(&map, &keys[index], &values[index]), STL_OK);
        check_equal(copies, (size_t)24u);
        check_equal(moves, (size_t)46u);
        check_equal(destroys, (size_t)46u);
        hash_map_raw_destroy_storage(&map);
        check_equal(destroys, (size_t)70u);
        for (index = 0u; index < 12u; ++index) {
            counted_destroy(&keys[index]);
            counted_destroy(&values[index]);
        }
        check_equal(destroys, (size_t)94u);
    }

    it("preserves descriptor and supports transactional replacement on HashSet from_array") {
        static const int first_items[] = {10, 20, 10};
        static const int second_items[] = {30, 40, 50};
        HashSet(int, set);
        const cmeta_container_desc *expected_desc = set.cmeta.descriptor;

        check_not_null(expected_desc);
        check_equal(hash_set_from_array(&set, first_items, 3u, 4u), STL_OK);
        check_true(set.cmeta.descriptor == expected_desc);
        check_equal(hash_set_size(&set), (size_t)2u);

        /* Capacity failure on replacement leaves existing elements and descriptor intact. */
        check_equal(hash_set_from_array(&set, second_items, 3u, 2u),
                    STL_CAPACITY_EXCEEDED);
        check_true(set.cmeta.descriptor == expected_desc);
        check_equal(hash_set_size(&set), (size_t)2u);
        check_true(hash_set_contains(&set, &first_items[0]));

        /* Valid replacement swaps elements transactionally and preserves descriptor. */
        check_equal(hash_set_from_array(&set, second_items, 3u, 4u), STL_OK);
        check_true(set.cmeta.descriptor == expected_desc);
        check_equal(hash_set_size(&set), (size_t)3u);
        check_false(hash_set_contains(&set, &first_items[0]));
        check_true(hash_set_contains(&set, &second_items[2]));

        check_equal(hash_bytes(NULL, 4u, NULL), (size_t)1u);
        check_false(hash_key_equal(NULL, NULL, 0u, NULL));
        check_false(hash_key_equal(NULL, first_items, 4u, NULL));

        hash_set_destroy(&set);
    }
}
