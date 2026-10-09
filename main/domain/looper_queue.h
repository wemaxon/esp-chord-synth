#ifndef DOMAIN_LOOPER_QUEUE_H
#define DOMAIN_LOOPER_QUEUE_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "domain/looper.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Lock-free hand-over between the application task and the audio task:
 * a single-producer/single-consumer command queue, and a triple-buffered
 * store of looper views whose writer never waits for readers. */

#define SYNTH_LOOPER_COMMAND_CAPACITY 32U
#define SYNTH_LOOPER_VIEW_SLOT_COUNT 3U

typedef struct {
    synth_looper_command_t command;
    uint32_t submitted_block; /* for the command latency statistic */
} synth_looper_queued_command_t;

_Static_assert(sizeof(synth_looper_queued_command_t) == 24, "queued looper command grew");

typedef struct {
    synth_looper_queued_command_t commands[SYNTH_LOOPER_COMMAND_CAPACITY];
    _Atomic uint32_t head;
    _Atomic uint32_t tail;
    _Atomic uint32_t high_water;
    _Atomic uint32_t rejected;
} synth_looper_command_queue_t;

/* Raises a statistic to value (relaxed, lock-free). */
void synth_looper_stat_max(_Atomic uint32_t *maximum, uint32_t value);

void synth_looper_command_queue_init(synth_looper_command_queue_t *queue);
/* False when full: the command is rejected, accepted ones keep their order. */
bool synth_looper_command_queue_push(synth_looper_command_queue_t *queue, const synth_looper_queued_command_t *entry);
bool synth_looper_command_queue_pop(synth_looper_command_queue_t *queue, synth_looper_queued_command_t *entry);
uint32_t synth_looper_command_queue_depth(synth_looper_command_queue_t *queue);

typedef struct {
    struct {
        _Atomic uint32_t readers;
        synth_looper_view_t value;
    } slots[SYNTH_LOOPER_VIEW_SLOT_COUNT];
    _Atomic uint32_t published_slot;
    _Atomic uint32_t reader_retries;
    _Atomic uint32_t publish_skipped;
} synth_looper_view_store_t;

void synth_looper_view_store_init(synth_looper_view_store_t *store, const synth_looper_view_t *initial);
/* Skips (and counts) the publication if both other slots are being read. */
bool synth_looper_view_publish(synth_looper_view_store_t *store, const synth_looper_view_t *view);
void synth_looper_view_read(synth_looper_view_store_t *store, synth_looper_view_t *view);

#ifdef __cplusplus
}
#endif

#endif
