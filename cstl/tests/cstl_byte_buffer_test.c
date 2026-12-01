#include <cstl.h>
#include "tinytest.h"

#include <string.h>

cmeta_type(Vec, ByteBufVec, stl_byte_buffer, &stl_byte_buffer_cmeta_type,
           &stl_byte_buffer_cmeta_data);

suite("CSTL byte buffer and CMeta traits") {
    it("supports basic init, from, resize, push/pop, and self-move safety") {
        static const unsigned char payload[] = {0x10u, 0x20u, 0x30u};
        stl_byte_buffer buf = {0};
        unsigned char popped = 0u;
        const unsigned char *view_ptr = NULL;
        size_t view_size = 0u;

        check_equal(stl_byte_buffer_from(&buf, payload, 3u, 8u), STL_OK);
        check_equal(stl_byte_buffer_size(&buf), (size_t)3u);
        check_equal(*stl_byte_buffer_at_const(&buf, 1u), (unsigned char)0x20u);
        check_equal(stl_byte_buffer_push(&buf, 0x40u), STL_OK);
        check_equal(stl_byte_buffer_pop(&buf, &popped), STL_OK);
        check_equal(popped, (unsigned char)0x40u);

        /* The storage callback preserves bytes and checked move rejects aliasing. */
        stl_byte_buffer_cmeta_buffer_ops.move(&buf, &buf);
        check_equal(cmeta_data_value_move(&stl_byte_buffer_cmeta_data, &buf, &buf),
                    CMETA_INVALID_ARGUMENT);
        check_equal(cmeta_data_buffer_read(
                        &stl_byte_buffer_cmeta_data, &buf, 8u,
                        &view_ptr, &view_size),
                    CMETA_OK);
        check_equal(view_size, (size_t)3u);
        check_equal(memcmp(view_ptr, payload, 3u), 0);

        check_equal(stl_byte_buffer_resize(&buf, 5u), STL_OK);
        check_equal(stl_byte_buffer_size(&buf), (size_t)5u);
        check_equal(*stl_byte_buffer_at_const(&buf, 4u), (unsigned char)0u);
        check_equal(stl_byte_buffer_clear(&buf), STL_OK);
        check_true(stl_byte_buffer_empty(&buf));
        stl_byte_buffer_destroy(&buf);
    }

    it("attaches canonical COPY/MOVE/DESTROY traits usable in owning CSTL containers") {
        static const unsigned char alpha[] = {'a', 'b', 'c'};
        static const unsigned char beta[] = {'x', 'y'};
        ByteBufVec vec = {0};
        ByteBufVec cloned = {0};
        stl_byte_buffer item = {0};

        check_true(cmeta_type_desc_valid(&stl_byte_buffer_cmeta_type));
        check_equal(cmeta_type_require_traits(
                        &stl_byte_buffer_cmeta_type,
                        CMETA_TRAIT_COPY | CMETA_TRAIT_MOVE | CMETA_TRAIT_DESTROY),
                    CMETA_OK);

        check_equal(ByteBufVec_init(&vec, 4u), STL_OK);
        check_equal(stl_byte_buffer_from(&item, alpha, sizeof(alpha), 8u), STL_OK);
        check_equal(ByteBufVec_push(&vec, item), STL_OK);
        stl_byte_buffer_destroy(&item);

        check_equal(stl_byte_buffer_from(&item, beta, sizeof(beta), 8u), STL_OK);
        check_equal(ByteBufVec_push(&vec, item), STL_OK);
        stl_byte_buffer_destroy(&item);

        check_equal(cmeta_data_value_copy(
                        ByteBufVec_cmeta_data(), &cloned, &vec),
                    CMETA_OK);
        check_equal(ByteBufVec_size(&cloned), (size_t)2u);
        check_equal(stl_byte_buffer_size(ByteBufVec_at_const(&cloned, 0u)),
                    sizeof(alpha));
        check_equal(memcmp(stl_byte_buffer_data_const(ByteBufVec_at_const(&cloned, 0u)),
                           alpha, sizeof(alpha)),
                    0);
        check_equal(memcmp(stl_byte_buffer_data_const(ByteBufVec_at_const(&cloned, 1u)),
                           beta, sizeof(beta)),
                    0);

        ByteBufVec_destroy(&cloned);
        ByteBufVec_destroy(&vec);
    }
}
