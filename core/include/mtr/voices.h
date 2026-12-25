#ifndef MTR_VOICES_H
#define MTR_VOICES_H

#include "mtr/dsp.h"
#include "mtr/types.h"

/* ---------------- Track 1: Parametric 6-Piece Hip-Hop Drum Kit ---------------- */
typedef struct {
    /* Kick (bridged-T / acoustic punch hybrid) */
    uint8_t kick_active;
    float   kick_phase;
    float   kick_amp;
    float   kick_amp_mul;
    float   kick_pitch_env;
    float   kick_pitch_mul;
    float   kick_click_env;
    float   kick_base_hz;
    float   kick_vel;

    /* Snare (dual-mode body + Sallen-Key HPF noise + brush option) */
    uint8_t snare_active;
    float   snare_p1, snare_p2;
    float   snare_body_env, snare_body_mul;
    float   snare_noise_env, snare_noise_mul;
    float   snare_vel;
    mtr_svf_t snare_filt;

    /* Clap (4-burst 1kHz BPF comparator + room tail) */
    uint8_t clap_active;
    uint32_t clap_age;
    float   clap_tail_env, clap_tail_mul;
    float   clap_vel;
    mtr_svf_t clap_filt;

    /* Closed & Open Hi-Hats (6 inharmonic Schmitt-trigger oscs + choke) */
    uint8_t ch_active;
    uint8_t oh_active;
    float   hat_ph[6];
    float   ch_env, ch_mul, ch_vel;
    float   oh_env, oh_mul, oh_vel;
    float   oh_choke_mul;
    uint8_t roll_rem;      /* 1/32 roll (2-hit) or triplet (3-hit) burst hits left */
    uint32_t roll_period;  /* samples between burst sub-hits */
    uint32_t roll_cnt;     /* countdown to next sub-hit */
    float   roll_vel_step; /* ascending velocity ramp per sub-hit */
    mtr_svf_t hat_bp;
    mtr_onepole_t hat_hp;

    /* Rimshot / Cowbell / Shaker Perc */
    uint8_t rim_active;
    float   rim_p1, rim_p2;
    float   rim_env, rim_mul, rim_vel;
    mtr_svf_t rim_filt;

    /* Shared kit DSP state (12-bit SP-style decimator + grit + noise) */
    uint32_t rng;
    float    hold_l;
    uint8_t  hold_cnt;
    mtr_onepole_t grit_lp;
    float    kick_env_out; /* Exposed for Kick -> Bass soft sidechain! */
    float    sr;
} mtr_drums_t;

void mtr_drums_init(mtr_drums_t *d, float sr);
void mtr_drums_trigger(mtr_drums_t *d, uint8_t mask, uint8_t vel, uint8_t accent_mask, const mtr_track_cfg_t *cfg);
void mtr_drums_process(mtr_drums_t *d, const mtr_track_cfg_t *cfg, float *out_l, float *out_r, uint32_t frames);

/* ---------------- Track 2: Mono/Legato Hip-Hop Bass (20..250 Hz) ---------------- */
typedef struct {
    uint8_t       active;
    uint8_t       gate;
    uint8_t       cur_note;
    float         cur_hz;
    float         target_hz;
    float         cur_midi;
    float         target_midi;
    float         glide_coeff;
    float         ph1, ph2, ph_sub, lfo_ph;
    float         pitch_env;
    float         pitch_mul;
    float         fm_ph, fm_env, fm_mul, fb_prev; /* DX7 Solid/Lately Bass FM op */
    float         vel;
    mtr_adsr_t    amp_env;
    mtr_adsr_t    flt_env;
    mtr_svf_t     flt;
    mtr_onepole_t sub_dc;
    mtr_onepole_t sat_hp; /* Post-distortion 100 Hz HPF for small-speaker translation! */
    float         sr;
} mtr_bass_t;

void mtr_bass_init(mtr_bass_t *b, float sr);
void mtr_bass_note_on(mtr_bass_t *b, uint8_t midi_note, uint8_t vel, bool slide, const mtr_track_cfg_t *cfg);
void mtr_bass_note_off(mtr_bass_t *b);
void mtr_bass_process(mtr_bass_t *b, const mtr_track_cfg_t *cfg, float *out_mono, uint32_t frames);

/* ---------------- Track 3: 3-Voice Harmonic Mid Synth (250..2500 Hz) ---------------- */
typedef struct {
    uint8_t    active;
    uint8_t    gate;
    uint8_t    note;
    uint32_t   age;
    float      hz;
    float      vel;
    float      ph1, ph2, ph3, mod_ph;
    float      tine_env;
    float      fb_prev; /* DX7 operator self-feedback */
    mtr_adsr_t amp_env;
    mtr_adsr_t flt_env;
    mtr_svf_t  flt;
} mtr_mid_voice_t;

typedef struct {
    mtr_mid_voice_t v[MTR_MID_POLY];
    uint32_t        age_ctr;
    float           lfo_ph;
    mtr_onepole_t   hpf_l, hpf_r; /* Auto HPF >= 140 Hz (LIL spectral clean) */
    float           sr;
} mtr_mid_t;

void mtr_mid_init(mtr_mid_t *m, float sr);
void mtr_mid_note_on(mtr_mid_t *m, uint8_t root_note, uint8_t vel, mtr_chord_voicing_t voicing, const mtr_track_cfg_t *cfg);
void mtr_mid_all_notes_off(mtr_mid_t *m);
void mtr_mid_process(mtr_mid_t *m, const mtr_track_cfg_t *cfg, float *out_l, float *out_r, uint32_t frames);

/* ---------------- Track 4: 2-Voice High Lead / Pad / Bell (2..14 kHz) ---------------- */
typedef struct {
    uint8_t    active;
    uint8_t    gate;
    uint8_t    note;
    uint32_t   age;
    float      cur_hz;
    float      target_hz;
    float      vel;
    float      ph1, ph2, mod_ph;
    float      hi_fb_prev, hi_tine_env, op3_ph; /* DX7 2-pair FM & self-feedback */
    mtr_adsr_t amp_env;
    mtr_adsr_t flt_env;
    mtr_svf_t  flt;
} mtr_hi_voice_t;

typedef struct {
    mtr_hi_voice_t v[MTR_HI_POLY];
    uint32_t       age_ctr;
    uint32_t       rng;
    float          vib_ph;
    mtr_onepole_t  hpf_l, hpf_r; /* Auto HPF >= 260 Hz (keeps Bass/Mid clean) */
    float          sr;
} mtr_hi_t;

void mtr_hi_init(mtr_hi_t *h, float sr);
void mtr_hi_note_on(mtr_hi_t *h, uint8_t midi_note, uint8_t vel, bool slide, const mtr_track_cfg_t *cfg);
void mtr_hi_all_notes_off(mtr_hi_t *h);
void mtr_hi_process(mtr_hi_t *h, const mtr_track_cfg_t *cfg, float *out_l, float *out_r, uint32_t frames);

/* Preset name helpers (100% original trademark-free labels) */
const char *mtr_track_name(uint8_t track_id);
const char *mtr_track_short(uint8_t track_id);
const char *mtr_preset_name(uint8_t track_id, uint8_t preset_idx);
const char *mtr_param_label(uint8_t track_id, uint8_t param_idx);
void        mtr_preset_defaults(uint8_t track_id, uint8_t preset_idx, uint8_t out_p[4]);

#endif /* MTR_VOICES_H */
