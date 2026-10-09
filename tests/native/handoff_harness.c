#include "test_check.h"
#include <pthread.h>
#include <stdint.h>

#include "domain/handoff.h"

#define CAPACITY 8U

typedef struct {
    uint64_t frame;
    int16_t value;
} element_t;

static synth_handoff_queue_t queue;
static element_t queue_storage[CAPACITY];

static void queue_setup(void)
{
    synth_handoff_queue_init(&queue, queue_storage, sizeof(element_t), CAPACITY);
}

static bool push_value(int16_t value)
{
    element_t element = {.frame = (uint64_t)value << 32, .value = value};
    return synth_handoff_queue_push(&queue, &element);
}

int32_t host_vector_queue_fifo(void)
{
    queue_setup();
    for (int16_t i = 1; i <= 3; ++i) {
        if (!push_value(i)) return -1;
    }
    int32_t result = 0;
    element_t element;
    while (synth_handoff_queue_pop(&queue, &element)) {
        if (element.frame != (uint64_t)element.value << 32) return -2;
        result = result * 10 + element.value;
    }
    return result;
}

/* Full: the push is rejected and counted; depth and high water stay at capacity. */
int32_t host_vector_queue_full(void)
{
    queue_setup();
    for (uint32_t i = 0; i < CAPACITY; ++i) {
        if (!push_value((int16_t)i)) return -1;
    }
    if (push_value(99)) return -2;
    return (int32_t)(queue.rejected * 1000U + queue.high_water * 10U + synth_handoff_queue_depth(&queue));
}

int32_t host_vector_queue_wraps(void)
{
    queue_setup();
    element_t element = {0};
    for (uint32_t cycle = 0; cycle < 4; ++cycle) {
        for (uint32_t i = 0; i < CAPACITY; ++i) {
            if (!push_value((int16_t)(cycle * CAPACITY + i))) return -1;
        }
        for (uint32_t i = 0; i < CAPACITY; ++i) {
            if (!synth_handoff_queue_pop(&queue, &element) || element.value != (int16_t)(cycle * CAPACITY + i)) return -2;
        }
    }
    return synth_handoff_queue_pop(&queue, &element) ? -3 : element.value;
}

/* Producer and consumer on two threads: every accepted element arrives once,
 * in order, intact. */
#define STRESS_COUNT 200000

static void *produce(void *arg)
{
    (void)arg;
    for (int32_t sent = 0; sent < STRESS_COUNT;) {
        element_t element = {.frame = (uint64_t)sent * 3U, .value = (int16_t)sent};
        if (synth_handoff_queue_push(&queue, &element)) {
            ++sent;
        }
    }
    return NULL;
}

int32_t host_vector_queue_two_threads(void)
{
    queue_setup();
    pthread_t producer;
    pthread_create(&producer, NULL, produce, NULL);
    int32_t received = 0;
    while (received < STRESS_COUNT) {
        element_t element;
        if (!synth_handoff_queue_pop(&queue, &element)) continue;
        if (element.frame != (uint64_t)received * 3U || element.value != (int16_t)received) return -1;
        ++received;
    }
    pthread_join(producer, NULL);
    return received == STRESS_COUNT;
}

typedef struct {
    uint32_t sequence;
    uint32_t words[30];
    uint32_t check; /* sequence repeated: a torn copy mixes generations */
} snapshot_t;

static synth_handoff_store_t store;
static snapshot_t store_storage[SYNTH_HANDOFF_SLOTS];

static snapshot_t snapshot(uint32_t sequence)
{
    snapshot_t s = {.sequence = sequence, .check = sequence};
    for (unsigned i = 0; i < 30; ++i) s.words[i] = sequence;
    return s;
}

static bool whole(const snapshot_t *s)
{
    for (unsigned i = 0; i < 30; ++i) {
        if (s->words[i] != s->sequence) return false;
    }
    return s->check == s->sequence;
}

int32_t host_vector_store_reads_latest(void)
{
    snapshot_t s = snapshot(1);
    synth_handoff_store_init(&store, store_storage, sizeof(s), &s);
    s = snapshot(2);
    if (!synth_handoff_store_publish(&store, &s)) return -1;
    snapshot_t read;
    synth_handoff_store_read(&store, &read);
    return whole(&read) ? (int32_t)read.sequence : -2;
}

/* A slot being read is never overwritten; with both others busy the
 * publication is skipped and counted. */
int32_t host_vector_store_respects_readers(void)
{
    snapshot_t s = snapshot(7);
    synth_handoff_store_init(&store, store_storage, sizeof(s), &s);
    uint32_t first = store.published;
    store.readers[first] = 1;
    s = snapshot(8);
    if (!synth_handoff_store_publish(&store, &s)) return -1;
    s = snapshot(9);
    if (!synth_handoff_store_publish(&store, &s)) return -2;
    if (store_storage[first].sequence != 7) return -3;
    store.readers[(first + 1U) % SYNTH_HANDOFF_SLOTS] = 1;
    store.readers[(first + 2U) % SYNTH_HANDOFF_SLOTS] = 1;
    s = snapshot(10);
    if (synth_handoff_store_publish(&store, &s)) return -4;
    return (int32_t)store.publish_skipped;
}

static _Atomic bool writing;

static void *write_snapshots(void *arg)
{
    (void)arg;
    for (uint32_t sequence = 1; sequence <= STRESS_COUNT; ++sequence) {
        snapshot_t s = snapshot(sequence);
        synth_handoff_store_publish(&store, &s);
    }
    atomic_store(&writing, false);
    return NULL;
}

/* Writer and reader on two threads: every read is one whole generation, and
 * generations never go backwards. */
int32_t host_vector_store_two_threads(void)
{
    snapshot_t s = snapshot(0);
    synth_handoff_store_init(&store, store_storage, sizeof(s), &s);
    atomic_store(&writing, true);
    pthread_t writer;
    pthread_create(&writer, NULL, write_snapshots, NULL);
    uint32_t last = 0;
    while (atomic_load(&writing)) {
        snapshot_t read;
        synth_handoff_store_read(&store, &read);
        if (!whole(&read) || read.sequence < last) return -1;
        last = read.sequence;
    }
    pthread_join(writer, NULL);
    return 1;
}

int32_t host_vector_stat_max(void)
{
    _Atomic uint32_t maximum = 5;
    synth_handoff_stat_max(&maximum, 3);
    synth_handoff_stat_max(&maximum, 9);
    return (int32_t)maximum;
}

int main(void)
{
    CHECK_VECTOR(host_vector_queue_fifo, 123);
    CHECK_VECTOR(host_vector_queue_full, 1000 + CAPACITY * 10 + CAPACITY);
    CHECK_VECTOR(host_vector_queue_wraps, 4 * CAPACITY - 1);
    CHECK_VECTOR(host_vector_queue_two_threads, 1);
    CHECK_VECTOR(host_vector_store_reads_latest, 2);
    CHECK_VECTOR(host_vector_store_respects_readers, 1);
    CHECK_VECTOR(host_vector_store_two_threads, 1);
    CHECK_VECTOR(host_vector_stat_max, 9);
    return 0;
}
