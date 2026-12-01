#include <cstl/typed.h>
#include "tinytest.h"

static stl_status int_btree_put(btree_t *tree, int key, long value) {
    return btree_put(tree, &key, &value);
}

static stl_status int_bplus_put(bplus_tree_t *tree, int key, long value) {
    return bplus_tree_put(tree, &key, &value);
}

suite("CSTL tree benchmarks") {
    bench("path-local tree replacement") {
        BTree(int, long, btree);
        BPlusTree(int, long, bplus);
        enum { BENCH_ENTRY_COUNT = 256 };
        int key;
        long value = 1L;

        check_equal(btree_init_with_order(&btree, 4u, BENCH_ENTRY_COUNT),
                    STL_OK);
        check_equal(bplus_tree_init_with_order(&bplus, 4u,
                                               BENCH_ENTRY_COUNT),
                    STL_OK);
        for (key = 0; key < BENCH_ENTRY_COUNT; ++key) {
            check_equal(int_btree_put(&btree, key, (long)key), STL_OK);
            check_equal(int_bplus_put(&bplus, key, (long)key),
                        STL_OK);
        }
        key = BENCH_ENTRY_COUNT / 2;
        benchmark_ops("replace one BTree and one BPlusTree entry", 64, 2) {
            (void)int_btree_put(&btree, key, value);
            (void)int_bplus_put(&bplus, key, value);
            ++value;
        }
        bplus_tree_destroy(&bplus);
        btree_destroy(&btree);
    }
}
