#include <cstl/heap.h>
#include <cstl/detail/instance_meta.h>

#include "sequence_internal.h"

#include <string.h>

#define SALTS_HEAP_MIN_CAPACITY 8u

static bool heap_valid(const heap_t *heap) {
    return heap != NULL && heap->initialized && heap->elem_size != 0u &&
           (heap->element_type != NULL || heap->compare != NULL);
}

static bool heap_is_typed_semantic_zero(const heap_t *heap) {
    return heap != NULL && !heap->initialized && heap->data == NULL &&
           heap->size == 0u && heap->capacity == 0u &&
           heap->elem_size == 0u && heap->elem_stride == 0u &&
           heap->elem_align == 0u && heap->element_limit == 0u &&
           heap->compare == NULL && heap->compare_ctx == NULL &&
           heap->cmeta.descriptor == &stl_heap_container_desc &&
           heap->element_type != NULL &&
           cmeta_type_desc_valid(heap->element_type);
}

static stl_status heap_materialize_for_mutation(
    heap_t *heap, heap_t *zero_snapshot, bool *materialized) {
    stl_status status;
    if (zero_snapshot == NULL || materialized == NULL)
        return STL_INVALID_ARGUMENT;
    *materialized = false;
    if (heap_valid(heap)) return STL_OK;
    if (!heap_is_typed_semantic_zero(heap)) return STL_INVALID_ARGUMENT;

    *zero_snapshot = *heap;
    status = heap_raw_init(heap, zero_snapshot->element_type, SIZE_MAX);
    if (status != STL_OK) {
        *heap = *zero_snapshot;
        return status;
    }
    heap->cmeta.descriptor = zero_snapshot->cmeta.descriptor;
    heap->generation = zero_snapshot->generation;
    *materialized = true;
    return STL_OK;
}

static void heap_rollback_materialization(
    heap_t *heap, const heap_t *zero_snapshot, bool materialized) {
    if (!materialized) return;
    heap_raw_destroy_storage(heap);
    *heap = *zero_snapshot;
}

static unsigned char *heap_slot(heap_t *heap, size_t index) {
    return (unsigned char *)heap->data + index * heap->elem_stride;
}
static const unsigned char *heap_slot_const(const heap_t *heap, size_t index) {
    return (const unsigned char *)heap->data + index * heap->elem_stride;
}
static int heap_compare_values(const heap_t *heap, size_t left, size_t right) {
    const void *a = heap_slot_const(heap, left);
    const void *b = heap_slot_const(heap, right);
    return heap->element_type ? heap->element_type->traits->compare(a, b)
                              : heap->compare(a, b, heap->compare_ctx);
}
static bool heap_less(const heap_t *heap, size_t left, size_t right) {
    return heap_compare_values(heap, left, right) < 0;
}

static stl_status heap_next_capacity(const heap_t *heap, size_t minimum,
                                                 size_t *out_capacity) {
    size_t capacity;
    if (minimum > heap->element_limit) return STL_CAPACITY_EXCEEDED;
    capacity = heap->capacity ? heap->capacity : SALTS_HEAP_MIN_CAPACITY;
    if (capacity > heap->element_limit) capacity = heap->element_limit;
    while (capacity < minimum) {
        if (capacity > heap->element_limit - capacity) { capacity = heap->element_limit; break; }
        capacity *= 2u;
    }
    *out_capacity = capacity;
    return STL_OK;
}
static stl_status heap_grow_to(heap_t *heap, size_t minimum, bool *changed) {
    void *data;
    size_t capacity, index;
    stl_status status;
    if (changed) *changed = false;
    if (!heap_valid(heap)) return STL_INVALID_ARGUMENT;
    if (minimum <= heap->capacity) return STL_OK;
    status = heap_next_capacity(heap, minimum, &capacity);
    if (status != STL_OK) return status;
    status = sequence_allocate(capacity, heap->elem_stride, heap->elem_align, &data);
    if (status != STL_OK) return status;
    if (!heap->element_type) {
        if (heap->size) memcpy(data, heap->data, heap->size * heap->elem_stride);
    } else {
        for (index = 0u; index < heap->size; ++index) {
            status = sequence_move_destroy(heap->element_type, heap->elem_size,
                (unsigned char *)data + index * heap->elem_stride, heap_slot(heap, index));
            if (status != STL_OK) { sequence_deallocate(data); return status; }
        }
    }
    sequence_deallocate(heap->data);
    heap->data = data; heap->capacity = capacity;
    if (changed) *changed = true;
    return STL_OK;
}
static stl_status heap_prepare_copy(const heap_t *heap, const void *elem,
                                                void **out_value) {
    stl_status status;
    if (!elem || !out_value) return STL_INVALID_ARGUMENT;
    status = sequence_allocate(1u, heap->elem_stride, heap->elem_align, out_value);
    if (status != STL_OK) return status;
    status = sequence_copy(heap->element_type, heap->elem_size, *out_value, elem);
    if (status != STL_OK) { sequence_deallocate(*out_value); *out_value = NULL; }
    return status;
}
static void heap_discard_prepared(const heap_t *heap, void *value) {
    if (value) { (void)sequence_destroy_value(heap->element_type, value); sequence_deallocate(value); }
}
static void heap_swap(heap_t *heap, size_t left, size_t right, void *scratch) {
    if (left == right) return;
    if (!heap->element_type) {
        memcpy(scratch, heap_slot(heap, left), heap->elem_size);
        memcpy(heap_slot(heap, left), heap_slot(heap, right), heap->elem_size);
        memcpy(heap_slot(heap, right), scratch, heap->elem_size);
        return;
    }
    (void)sequence_move_destroy(heap->element_type, heap->elem_size, scratch,
                                      heap_slot(heap, left));
    (void)sequence_move_destroy(heap->element_type, heap->elem_size,
                                      heap_slot(heap, left), heap_slot(heap, right));
    (void)sequence_move_destroy(heap->element_type, heap->elem_size,
                                      heap_slot(heap, right), scratch);
}
static void heap_sift_up(heap_t *heap, size_t index, void *scratch) {
    while (index) {
        size_t parent = (index - 1u) / 2u;
        if (!heap_less(heap, index, parent)) break;
        heap_swap(heap, index, parent, scratch);
        index = parent;
    }
}
static void heap_sift_down(heap_t *heap, size_t index, void *scratch) {
    for (;;) {
        if (index > (SIZE_MAX - 1u) / 2u) break;
        size_t left = index * 2u + 1u;
        size_t right = left + 1u;
        size_t best = index;
        if (left < heap->size && heap_less(heap, left, best)) best = left;
        if (right < heap->size && heap_less(heap, right, best)) best = right;
        if (best == index) break;
        heap_swap(heap, index, best, scratch);
        index = best;
    }
}

static stl_status heap_initialize(heap_t *heap, const cmeta_type_desc *type,
                                              size_t size, size_t align, size_t limit,
                                              heap_compare_fn compare, void *context) {
    stl_status status;
    size_t stride;
    uint64_t generation;
    if (!heap || (!type && !compare)) return STL_INVALID_ARGUMENT;
    if (heap->initialized) return STL_INVALID_ARGUMENT;
    status = sequence_stride(size, align, &stride);
    if (status != STL_OK) return status;
    generation = heap->generation + UINT64_C(1);
    memset(heap, 0, sizeof(*heap));
    heap->elem_size = size; heap->elem_stride = stride; heap->elem_align = align;
    heap->element_limit = limit; heap->element_type = type; heap->compare = compare;
    heap->compare_ctx = context; heap->generation = generation; heap->initialized = true;
    return STL_OK;
}
stl_status heap_init_bytes(heap_t *heap, size_t elem_size, size_t elem_align,
                                       size_t element_limit, heap_compare_fn compare,
                                       void *compare_ctx) {
    return heap_initialize(heap, NULL, elem_size, elem_align, element_limit, compare, compare_ctx);
}
stl_status heap_raw_init(heap_t *heap, const cmeta_type_desc *element_type,
                                 size_t element_limit) {
    stl_status status;
    if (!heap || heap->initialized) return STL_INVALID_ARGUMENT;
    status = sequence_require_type(element_type, true);
    if (status != STL_OK) return status;
    return heap_initialize(heap, element_type, element_type->size, element_type->align,
                                 element_limit, NULL, NULL);
}
stl_status heap_from_array_bytes(heap_t *heap, const void *elements, size_t count,
                                             size_t elem_size, size_t elem_align, size_t limit,
                                             heap_compare_fn compare, void *context) {
    heap_t temporary = {0};
    stl_status status;
    size_t index;
    uint64_t generation;
    if (!heap) return STL_INVALID_ARGUMENT;
    if (heap->initialized) return STL_INVALID_ARGUMENT;
    if ((count && !elements) || count > limit)
        return count > limit ? STL_CAPACITY_EXCEEDED : STL_INVALID_ARGUMENT;
    if (count != 0u && elem_size > SIZE_MAX / count) return STL_CAPACITY_EXCEEDED;
    status = heap_init_bytes(&temporary, elem_size, elem_align, limit, compare, context);
    if (status != STL_OK) return status;
    for (index = 0u; index < count; ++index) {
        status = heap_push(&temporary, (const unsigned char *)elements + index * elem_size);
        if (status != STL_OK) { heap_raw_destroy_storage(&temporary); return status; }
    }
    generation = heap->generation + UINT64_C(1);
    temporary.generation = generation;
    *heap = temporary;
    return STL_OK;
}
stl_status heap_raw_from_array(heap_t *heap, const void *elements, size_t count,
                                       const cmeta_type_desc *type, size_t limit) {
    heap_t temporary = {0};
    stl_status status;
    size_t index;
    uint64_t generation;
    if (!heap || !type) return STL_INVALID_ARGUMENT;
    if (heap->initialized) return STL_INVALID_ARGUMENT;
    if ((count && !elements) || count > limit)
        return count > limit ? STL_CAPACITY_EXCEEDED : STL_INVALID_ARGUMENT;
    if (count != 0u && type->size > SIZE_MAX / count) return STL_CAPACITY_EXCEEDED;
    status = heap_raw_init(&temporary, type, limit);
    if (status != STL_OK) return status;
    for (index = 0u; index < count; ++index) {
        status = heap_push(&temporary, (const unsigned char *)elements + index * type->size);
        if (status != STL_OK) { heap_raw_destroy_storage(&temporary); return status; }
    }
    generation = heap->generation + UINT64_C(1);
    temporary.generation = generation;
    *heap = temporary;
    return STL_OK;
}

void heap_raw_destroy_storage(heap_t *heap) {
    uint64_t generation;
    if (!heap) return;
    generation = heap->generation;
    if (heap->initialized) {
        (void)heap_clear(heap);
        generation = heap->generation + UINT64_C(1);
        sequence_deallocate(heap->data);
    }
    memset(heap, 0, sizeof(*heap));
    heap->generation = generation;
}
stl_status heap_clear(heap_t *heap) {
    size_t index;
    stl_status status;
    if (!heap_valid(heap)) return STL_INVALID_ARGUMENT;
    for (index = 0u; index < heap->size; ++index) {
        status = sequence_destroy_value(heap->element_type, heap_slot(heap, index));
        if (status != STL_OK) return status;
    }
    if (heap->size) { heap->size = 0u; ++heap->generation; }
    return STL_OK;
}
stl_status heap_reserve(heap_t *heap, size_t min_capacity) {
    heap_t zero_snapshot = {0};
    bool materialized = false;
    bool changed = false;
    stl_status status;
    if (!heap) return STL_INVALID_ARGUMENT;
    if (!heap_valid(heap) && heap_is_typed_semantic_zero(heap) &&
        min_capacity == 0u)
        return STL_OK;
    status = heap_materialize_for_mutation(heap, &zero_snapshot, &materialized);
    if (status != STL_OK) return status;
    status = heap_grow_to(heap, min_capacity, &changed);
    if (status != STL_OK) {
        heap_rollback_materialization(heap, &zero_snapshot, materialized);
        return status;
    }
    if (changed) ++heap->generation;
    return STL_OK;
}
stl_status heap_push(heap_t *heap, const void *elem) {
    heap_t zero_snapshot = {0};
    void *prepared = NULL;
    void *scratch = NULL;
    bool materialized = false;
    stl_status status;
    if (elem == NULL) return STL_INVALID_ARGUMENT;
    status = heap_materialize_for_mutation(
        heap, &zero_snapshot, &materialized);
    if (status != STL_OK) return status;
    if (heap->size >= heap->element_limit) {
        heap_rollback_materialization(heap, &zero_snapshot, materialized);
        return STL_CAPACITY_EXCEEDED;
    }
    status = heap_prepare_copy(heap, elem, &prepared);
    if (status != STL_OK) {
        heap_rollback_materialization(heap, &zero_snapshot, materialized);
        return status;
    }
    status = sequence_allocate(1u, heap->elem_stride, heap->elem_align, &scratch);
    if (status != STL_OK) {
        heap_discard_prepared(heap, prepared);
        heap_rollback_materialization(heap, &zero_snapshot, materialized);
        return status;
    }
    status = heap_grow_to(heap, heap->size + 1u, NULL);
    if (status != STL_OK) {
        sequence_deallocate(scratch);
        heap_discard_prepared(heap, prepared);
        heap_rollback_materialization(heap, &zero_snapshot, materialized);
        return status;
    }
    status = sequence_move_destroy(heap->element_type, heap->elem_size,
        heap_slot(heap, heap->size), prepared);
    sequence_deallocate(prepared);
    if (status != STL_OK) {
        sequence_deallocate(scratch);
        heap_rollback_materialization(heap, &zero_snapshot, materialized);
        return status;
    }
    ++heap->size;
    heap_sift_up(heap, heap->size - 1u, scratch);
    sequence_deallocate(scratch);
    ++heap->generation;
    return STL_OK;
}
stl_status heap_pop(heap_t *heap, void *out_elem) {
    void *scratch = NULL;
    stl_status status;
    size_t last;
    if (!heap_valid(heap)) return STL_INVALID_ARGUMENT;
    if (!heap->size) return STL_EMPTY;
    if (heap->size > 1u) {
        status = sequence_allocate(1u, heap->elem_stride, heap->elem_align, &scratch);
        if (status != STL_OK) return status;
    }
    status = out_elem ? sequence_move_destroy(heap->element_type, heap->elem_size, out_elem,
                                                     heap_slot(heap, 0u))
                     : sequence_destroy_value(heap->element_type, heap_slot(heap, 0u));
    if (status != STL_OK) { sequence_deallocate(scratch); return status; }
    last = heap->size - 1u;
    if (last) {
        (void)sequence_move_destroy(heap->element_type, heap->elem_size,
            heap_slot(heap, 0u), heap_slot(heap, last));
    }
    heap->size = last;
    if (heap->size) heap_sift_down(heap, 0u, scratch);
    sequence_deallocate(scratch);
    ++heap->generation;
    return STL_OK;
}

const void *heap_peek(const heap_t *heap) {
    return heap_valid(heap) && heap->size ? heap->data : NULL;
}
size_t heap_size(const heap_t *heap) { return heap_valid(heap) ? heap->size : 0u; }
size_t heap_capacity(const heap_t *heap) { return heap_valid(heap) ? heap->capacity : 0u; }
uint64_t heap_generation(const heap_t *heap) { return heap ? heap->generation : UINT64_C(0); }
bool heap_empty(const heap_t *heap) { return heap_size(heap) == 0u; }
