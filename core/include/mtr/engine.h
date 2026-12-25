#ifndef MTR_ENGINE_H
#define MTR_ENGINE_H

#include "mtr/types.h"
#include "mtr/spsc.h"
#include "mtr/voices.h"
#include "mtr/fx.h"
#include "mtr/seq.h"
#include "mtr/gen.h"

#define MTR_MAX_BLOCK_FRAMES 256u

typedef enum {
    MTR_CMD_NONE = 0,
    MTR_CMD_PLAY_TOGGLE,
    MTR_CMD_NOTE_ON,
    MTR_CMD_NOTE_OFF,
    MTR_CMD_PANIC,
    MTR_CMD_MIDI_BYTE,
    MTR_CMD_CHOP_KEYS
} mtr_cmd_type_t;

typedef struct {
    mtr_project_t     project;
    mtr_harmony_ctx_t harmony;
    mtr_drums_t       drums;
    mtr_bass_t        bass;
    mtr_mid_t         mid;
    mtr_hi_t          hi;
    mtr_mixer_fx_t    mixer;
    mtr_seq_t         seq;
    mtr_spsc_t        cmd_q;

    uint32_t          rng;
    uint32_t          sr;
    uint32_t          dirty_gen; /* Incremented on user edit for debounced Flash save */

    /* Static scratch audio buffers (zero heap allocation!) */
    float buf_l[MTR_NUM_TRACKS][MTR_MAX_BLOCK_FRAMES];
    float buf_r[MTR_NUM_TRACKS][MTR_MAX_BLOCK_FRAMES];
} mtr_engine_t;

void   mtr_project_init_default(mtr_project_t *proj);
void   mtr_engine_init(mtr_engine_t *eng, uint32_t sample_rate);
void   mtr_engine_sync_params(mtr_engine_t *eng);
void   mtr_engine_process(mtr_engine_t *eng, float *out_lr, uint32_t frames);

/* Lock-free UI -> Audio commands */
bool   mtr_engine_post_play_toggle(mtr_engine_t *eng);
bool   mtr_engine_post_note(mtr_engine_t *eng, uint8_t track_id, uint8_t midi_note, uint8_t vel, bool on);
bool   mtr_engine_post_midi_byte(mtr_engine_t *eng, uint8_t byte);
bool   mtr_engine_post_panic(mtr_engine_t *eng);
bool   mtr_engine_post_chop_keys(mtr_engine_t *eng, uint32_t key_mask, uint8_t white_idx, uint8_t black_idx);
size_t mtr_engine_pop_midi_tx(mtr_engine_t *eng, uint8_t *dst, size_t max_len);

#endif /* MTR_ENGINE_H */
