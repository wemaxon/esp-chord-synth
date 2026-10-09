#include "domain/handoff.h"

#include <string.h>

void synth_handoff_queue_init(synth_handoff_queue_t *queue, void *storage, size_t element_size, uint32_t capacity)
{
    queue->storage = storage;
    queue->element_size = element_size;
    queue->capacity = capacity;
    atomic_init(&queue->head, 0);
    atomic_init(&queue->tail, 0);
    atomic_init(&queue->high_water, 0);
    atomic_init(&queue->rejected, 0);
}

bool synth_handoff_queue_push(synth_handoff_queue_t *queue, const void *element)
{
    uint32_t head = atomic_load_explicit(&queue->head, memory_order_relaxed);
    uint32_t tail = atomic_load_explicit(&queue->tail, memory_order_acquire);
    uint32_t depth = head - tail;
    if (depth >= queue->capacity) {
        atomic_fetch_add_explicit(&queue->rejected, 1, memory_order_acq_rel);
        return false;
    }

    memcpy(queue->storage + (head & (queue->capacity - 1U)) * queue->element_size, element, queue->element_size);
    atomic_store_explicit(&queue->head, head + 1U, memory_order_release);
    synth_handoff_stat_max(&queue->high_water, depth + 1U);
    return true;
}

bool synth_handoff_queue_pop(synth_handoff_queue_t *queue, void *element)
{
    uint32_t tail = atomic_load_explicit(&queue->tail, memory_order_relaxed);
    uint32_t head = atomic_load_explicit(&queue->head, memory_order_acquire);
    if (tail == head) {
        return false;
    }

    memcpy(element, queue->storage + (tail & (queue->capacity - 1U)) * queue->element_size, queue->element_size);
    atomic_store_explicit(&queue->tail, tail + 1U, memory_order_release);
    return true;
}

uint32_t synth_handoff_queue_depth(synth_handoff_queue_t *queue)
{
    uint32_t head = atomic_load_explicit(&queue->head, memory_order_acquire);
    uint32_t tail = atomic_load_explicit(&queue->tail, memory_order_acquire);
    return head - tail;
}

static uint8_t *slot_value(synth_handoff_store_t *store, uint32_t slot)
{
    return store->storage + slot * store->element_size;
}

void synth_handoff_store_init(synth_handoff_store_t *store, void *storage, size_t element_size, const void *initial)
{
    store->storage = storage;
    store->element_size = element_size;
    for (uint32_t i = 0; i < SYNTH_HANDOFF_SLOTS; ++i) {
        atomic_init(&store->readers[i], 0);
        memcpy(slot_value(store, i), initial, element_size);
    }
    atomic_init(&store->published, 0);
    atomic_init(&store->reader_retries, 0);
    atomic_init(&store->publish_skipped, 0);
}

bool synth_handoff_store_publish(synth_handoff_store_t *store, const void *element)
{
    uint32_t published = atomic_load_explicit(&store->published, memory_order_acquire);
    for (uint32_t offset = 1; offset < SYNTH_HANDOFF_SLOTS; ++offset) {
        uint32_t slot = (published + offset) % SYNTH_HANDOFF_SLOTS;
        if (atomic_load_explicit(&store->readers[slot], memory_order_acquire) != 0) {
            continue;
        }
        memcpy(slot_value(store, slot), element, store->element_size);
        atomic_store_explicit(&store->published, slot, memory_order_release);
        return true;
    }

    atomic_fetch_add_explicit(&store->publish_skipped, 1, memory_order_acq_rel);
    return false;
}

void synth_handoff_store_read(synth_handoff_store_t *store, void *element)
{
    for (;;) {
        uint32_t slot = atomic_load_explicit(&store->published, memory_order_acquire);
        atomic_fetch_add_explicit(&store->readers[slot], 1, memory_order_acq_rel);
        if (slot != atomic_load_explicit(&store->published, memory_order_acquire)) {
            atomic_fetch_sub_explicit(&store->readers[slot], 1, memory_order_acq_rel);
            atomic_fetch_add_explicit(&store->reader_retries, 1, memory_order_acq_rel);
            continue;
        }
        memcpy(element, slot_value(store, slot), store->element_size);
        atomic_fetch_sub_explicit(&store->readers[slot], 1, memory_order_acq_rel);
        return;
    }
}

void synth_handoff_stat_max(_Atomic uint32_t *maximum, uint32_t value)
{
    uint32_t current = atomic_load_explicit(maximum, memory_order_relaxed);
    while (current < value &&
           !atomic_compare_exchange_weak_explicit(maximum, &current, value, memory_order_relaxed,
                                                  memory_order_relaxed)) {
    }
}
