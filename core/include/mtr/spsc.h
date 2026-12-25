#ifndef MTR_SPSC_H
#define MTR_SPSC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if defined(MTR_TARGET_FM1)
/* JieLi pi32v2 Clang lacks <stdatomic.h> __sync_val_compare_and_swap_4.
 * Single-core ARM/pi32v2 main-loop <-> audio-ISR SPSC uses volatile + compiler barrier. */
typedef volatile uint32_t mtr_atomic_u32_t;
#define MTR_ATOM_INIT(v)     (v)
#define MTR_ATOM_LOAD(a)     (*(a))
#define MTR_ATOM_STORE(a, v) do { __asm__ volatile("" ::: "memory"); *(a) = (v); __asm__ volatile("" ::: "memory"); } while (0)
#else
#include <stdatomic.h>
typedef _Atomic uint32_t mtr_atomic_u32_t;
#define MTR_ATOM_INIT(v)     (v)
#define MTR_ATOM_LOAD(a)     atomic_load_explicit((a), memory_order_acquire)
#define MTR_ATOM_STORE(a, v) atomic_store_explicit((a), (v), memory_order_release)
#endif

#define MTR_SPSC_CAP 64u /* power of 2 */

typedef struct {
    uint8_t  type;
    uint8_t  a;
    uint8_t  b;
    uint8_t  c;
    int32_t  i32;
    float    f32;
} mtr_msg_t;

typedef struct {
    mtr_msg_t        buf[MTR_SPSC_CAP];
    mtr_atomic_u32_t head;
    mtr_atomic_u32_t tail;
} mtr_spsc_t;

static inline void mtr_spsc_init(mtr_spsc_t *q)
{
    MTR_ATOM_STORE(&q->head, 0u);
    MTR_ATOM_STORE(&q->tail, 0u);
}

static inline bool mtr_spsc_push(mtr_spsc_t *q, const mtr_msg_t *msg)
{
    uint32_t h = MTR_ATOM_LOAD(&q->head);
    uint32_t next = (h + 1u) & (MTR_SPSC_CAP - 1u);
    if (next == MTR_ATOM_LOAD(&q->tail)) {
        return false;
    }
    q->buf[h] = *msg;
    MTR_ATOM_STORE(&q->head, next);
    return true;
}

static inline bool mtr_spsc_pop(mtr_spsc_t *q, mtr_msg_t *out)
{
    uint32_t t = MTR_ATOM_LOAD(&q->tail);
    if (t == MTR_ATOM_LOAD(&q->head)) {
        return false;
    }
    *out = q->buf[t];
    MTR_ATOM_STORE(&q->tail, (t + 1u) & (MTR_SPSC_CAP - 1u));
    return true;
}

#endif /* MTR_SPSC_H */
