#ifndef MTR_SEQ_H
#define MTR_SEQ_H

#include "mtr/types.h"
#include "mtr/voices.h"
#include "mtr/gen.h"

typedef struct {
    bool     playing;
    bool     rec_armed;
    uint8_t  rec_track;

    uint32_t sample_in_step;
    uint32_t step_samples_even;
    uint32_t step_samples_odd;
    uint32_t cur_step_len_samples;

    uint8_t  step_idx[MTR_NUM_TRACKS];
    uint8_t  gate_rem[MTR_NUM_TRACKS];
    uint32_t total_steps;

    /* MIDI Clock 24 PPQN sync */
    uint32_t midi_clk_accum;
    uint8_t  midi_tx_buf[32];
    uint8_t  midi_tx_r, midi_tx_w;

    /* Sample-accurate microtiming & sub-step ratchet roll queue */
    uint32_t pend_drum_rem;
    uint32_t pend_roll_gap;
    uint8_t  pend_drum_mask;
    uint8_t  pend_drum_vel;
    uint8_t  pend_drum_acc;
    uint8_t  pend_roll_cnt;

    mtr_autojam_t autojam;
    float         sr;
} mtr_seq_t;

void mtr_seq_init(mtr_seq_t *seq, float sr);
void mtr_seq_sync_tempo(mtr_seq_t *seq, const mtr_project_t *proj);
void mtr_seq_start(mtr_seq_t *seq, const mtr_project_t *proj);
void mtr_seq_stop(mtr_seq_t *seq, mtr_bass_t *bass, mtr_mid_t *mid, mtr_hi_t *hi);

/* Advance sequencer by 1 sample (returns true if a step fired on any track) */
void mtr_seq_advance_pending(mtr_seq_t *seq,
                               const mtr_project_t *proj,
                               mtr_drums_t *drums,
                               uint32_t samples);

void mtr_seq_tick_sample(mtr_seq_t *seq,
                         mtr_project_t *proj,
                         mtr_drums_t *drums,
                         mtr_bass_t *bass,
                         mtr_mid_t *mid,
                         mtr_hi_t *hi,
                         uint32_t *rng);

#endif /* MTR_SEQ_H */
