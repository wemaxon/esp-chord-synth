#ifndef DOMAIN_HANDOFF_H
#define DOMAIN_HANDOFF_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Lock-free hand-over between one control task and the audio task, for
 * elements of any size in storage the owner provides:
 *
 * - a single-producer/single-consumer FIFO (power-of-two capacity) that
 *   rejects, and counts, pushes when full;
 * - a triple-buffered snapshot store: one writer that never waits, readers
 *   that always get a whole, recent element. */

typedef struct {
    uint8_t *storage; /* capacity * element_size bytes */
    size_t element_size;
    uint32_t capacity;
    _Atomic uint32_t head;
    _Atomic uint32_t tail;
    _Atomic uint32_t high_water;
    _Atomic uint32_t rejected;
} synth_handoff_queue_t;

void synth_handoff_queue_init(synth_handoff_queue_t *queue, void *storage, size_t element_size, uint32_t capacity);
/* Producer. False when full: the element is rejected, accepted ones keep their order. */
bool synth_handoff_queue_push(synth_handoff_queue_t *queue, const void *element);
/* Consumer. */
bool synth_handoff_queue_pop(synth_handoff_queue_t *queue, void *element);
uint32_t synth_handoff_queue_depth(synth_handoff_queue_t *queue);

#define SYNTH_HANDOFF_SLOTS 3U

typedef struct {
    uint8_t *storage; /* SYNTH_HANDOFF_SLOTS * element_size bytes */
    size_t element_size;
    _Atomic uint32_t readers[SYNTH_HANDOFF_SLOTS];
    _Atomic uint32_t published;
    _Atomic uint32_t reader_retries;
    _Atomic uint32_t publish_skipped;
} synth_handoff_store_t;

void synth_handoff_store_init(synth_handoff_store_t *store, void *storage, size_t element_size, const void *initial);
/* Writer. Skips (and counts) the publication if both other slots are being read. */
bool synth_handoff_store_publish(synth_handoff_store_t *store, const void *element);
/* Any task. */
void synth_handoff_store_read(synth_handoff_store_t *store, void *element);

/* Raises a statistic to value (relaxed, lock-free). */
void synth_handoff_stat_max(_Atomic uint32_t *maximum, uint32_t value);

#ifdef __cplusplus
}
#endif

#endif
