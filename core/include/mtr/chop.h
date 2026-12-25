#ifndef MTR_CHOP_H
#define MTR_CHOP_H

#include "mtr/dsp.h"
#include <stdbool.h>
#include <stdint.h>

/* 2:1 decimated stereo ring buffer = 16,384 samples @ 22.059 kHz (~742 ms capture window)
 * Covers full 1/4 beat even at 80 BPM in just 64 KiB static SRAM! */
#define MTR_CHOP_BUF_LEN 16384u
#define MTR_CHOP_BUF_MASK (MTR_CHOP_BUF_LEN - 1u)

typedef struct {
    int16_t       buf_l[MTR_CHOP_BUF_LEN];
    int16_t       buf_r[MTR_CHOP_BUF_LEN];
    uint32_t      write_pos;
    uint8_t       decim;

    /* Real-time key state (27 keys: bits 0..26) */
    uint32_t      key_mask;
    uint8_t       active_white; /* 0..15 or 255 if none */
    uint8_t       active_black; /* 0..10 or 255 if none */
    uint8_t       prev_white;
    uint8_t       prev_black;

    /* Time/Loop/Repeat/Reverse/Tape-Stop state */
    float         read_pos;
    float         loop_start;
    float         loop_len;
    float         speed;
    uint32_t      hold_samples;
    uint32_t      gate_phase;
    uint32_t      rng;

    /* Momentary Black-Key DJ FX state */
    mtr_svf_t     dj_l, dj_r;
    float         ring_ph;
    float         crush_l, crush_r;
    uint8_t       crush_cnt;
    float         dub_fb_l, dub_fb_r;
    float         last_l, last_r;
    float         sr;
} mtr_chop_t;

void        mtr_chop_init(mtr_chop_t *c, float sr);
void        mtr_chop_set_keys(mtr_chop_t *c, uint32_t key_mask, uint8_t white_idx, uint8_t black_idx);
void        mtr_chop_process(mtr_chop_t *c, float *io_l, float *io_r, uint32_t frames, float bpm);
const char *mtr_chop_white_name(uint8_t white_idx);
const char *mtr_chop_black_name(uint8_t black_idx);
int8_t      mtr_key_to_white_idx(uint16_t key_id);
int8_t      mtr_key_to_black_idx(uint16_t key_id);

#endif /* MTR_CHOP_H */
