#include "domain/looper_queue.h"

_Static_assert((SYNTH_LOOPER_COMMAND_CAPACITY & (SYNTH_LOOPER_COMMAND_CAPACITY - 1U)) == 0,
               "looper command capacity must be a power of two");

void synth_looper_stat_max(_Atomic uint32_t *maximum, uint32_t value)
{
    uint32_t current = atomic_load_explicit(maximum, memory_order_relaxed);
    while (current < value &&
           !atomic_compare_exchange_weak_explicit(maximum, &current, value, memory_order_relaxed,
                                                  memory_order_relaxed)) {
    }
}

void synth_looper_command_queue_init(synth_looper_command_queue_t *queue)
{
    atomic_init(&queue->head, 0);
    atomic_init(&queue->tail, 0);
    atomic_init(&queue->high_water, 0);
    atomic_init(&queue->rejected, 0);
}

bool synth_looper_command_queue_push(synth_looper_command_queue_t *queue, const synth_looper_queued_command_t *entry)
{
    uint32_t head = atomic_load_explicit(&queue->head, memory_order_relaxed);
    uint32_t tail = atomic_load_explicit(&queue->tail, memory_order_acquire);
    uint32_t depth = head - tail;
    if (depth >= SYNTH_LOOPER_COMMAND_CAPACITY) {
        atomic_fetch_add_explicit(&queue->rejected, 1, memory_order_acq_rel);
        return false;
    }

    queue->commands[head & (SYNTH_LOOPER_COMMAND_CAPACITY - 1U)] = *entry;
    atomic_store_explicit(&queue->head, head + 1U, memory_order_release);
    synth_looper_stat_max(&queue->high_water, depth + 1U);
    return true;
}

bool synth_looper_command_queue_pop(synth_looper_command_queue_t *queue, synth_looper_queued_command_t *entry)
{
    uint32_t tail = atomic_load_explicit(&queue->tail, memory_order_relaxed);
    uint32_t head = atomic_load_explicit(&queue->head, memory_order_acquire);
    if (tail == head) {
        return false;
    }

    *entry = queue->commands[tail & (SYNTH_LOOPER_COMMAND_CAPACITY - 1U)];
    atomic_store_explicit(&queue->tail, tail + 1U, memory_order_release);
    return true;
}

uint32_t synth_looper_command_queue_depth(synth_looper_command_queue_t *queue)
{
    uint32_t head = atomic_load_explicit(&queue->head, memory_order_acquire);
    uint32_t tail = atomic_load_explicit(&queue->tail, memory_order_acquire);
    return head - tail;
}

void synth_looper_view_store_init(synth_looper_view_store_t *store, const synth_looper_view_t *initial)
{
    for (uint32_t i = 0; i < SYNTH_LOOPER_VIEW_SLOT_COUNT; ++i) {
        atomic_init(&store->slots[i].readers, 0);
        store->slots[i].value = *initial;
    }
    atomic_init(&store->published_slot, 0);
    atomic_init(&store->reader_retries, 0);
    atomic_init(&store->publish_skipped, 0);
}

bool synth_looper_view_publish(synth_looper_view_store_t *store, const synth_looper_view_t *view)
{
    uint32_t published = atomic_load_explicit(&store->published_slot, memory_order_acquire);
    for (uint32_t offset = 1; offset < SYNTH_LOOPER_VIEW_SLOT_COUNT; ++offset) {
        uint32_t slot = (published + offset) % SYNTH_LOOPER_VIEW_SLOT_COUNT;
        if (atomic_load_explicit(&store->slots[slot].readers, memory_order_acquire) != 0) {
            continue;
        }
        store->slots[slot].value = *view;
        atomic_store_explicit(&store->published_slot, slot, memory_order_release);
        return true;
    }

    atomic_fetch_add_explicit(&store->publish_skipped, 1, memory_order_acq_rel);
    return false;
}

void synth_looper_view_read(synth_looper_view_store_t *store, synth_looper_view_t *view)
{
    for (;;) {
        uint32_t slot = atomic_load_explicit(&store->published_slot, memory_order_acquire);
        atomic_fetch_add_explicit(&store->slots[slot].readers, 1, memory_order_acq_rel);
        if (slot != atomic_load_explicit(&store->published_slot, memory_order_acquire)) {
            atomic_fetch_sub_explicit(&store->slots[slot].readers, 1, memory_order_acq_rel);
            atomic_fetch_add_explicit(&store->reader_retries, 1, memory_order_acq_rel);
            continue;
        }
        *view = store->slots[slot].value;
        atomic_fetch_sub_explicit(&store->slots[slot].readers, 1, memory_order_acq_rel);
        return;
    }
}
