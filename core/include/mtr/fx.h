#ifndef MTR_FX_H
#define MTR_FX_H

#include "mtr/dsp.h"
#include "mtr/types.h"
#include "mtr/chop.h"

/* Compact static delay & 2:1 decimated FDN reverb buffers (SRAM-friendly for FM-1!) */
#define MTR_DELAY_MAX_SAMPLES 16384u /* ~371 ms @ 44.1 kHz (2:1 decimated -> ~742 ms!) */
#define MTR_REV_D0 443u
#define MTR_REV_D1 563u
#define MTR_REV_D2 683u
#define MTR_REV_D3 797u

typedef struct {
    /* Smooth track gains (anti-click mute/solo) */
    float trk_gain[MTR_NUM_TRACKS];
    float peak[MTR_NUM_TRACKS];
    float master_peak;
    float sc_env; /* Kick sidechain ducking envelope */

    /* FX 0: Global Filter */
    mtr_svf_t flt_l, flt_r;
    float     flt_mix_sm;

    /* FX 1: Global Saturation */
    mtr_onepole_t sat_lp_l, sat_lp_r;
    float         sat_hold_l, sat_hold_r;
    uint8_t       sat_hold_cnt;
    float         sat_mix_sm;

    /* FX 2: Global Synced Stereo Delay (2:1 decimated for 740ms range in 32 KiB SRAM) */
    int16_t       dly_buf_l[MTR_DELAY_MAX_SAMPLES];
    int16_t       dly_buf_r[MTR_DELAY_MAX_SAMPLES];
    uint32_t      dly_w;
    uint8_t       dly_decim;
    float         dly_last_l, dly_last_r;
    mtr_onepole_t dly_lp_l, dly_lp_r;
    mtr_onepole_t dly_hp_l, dly_hp_r;
    float         dly_mix_sm;

    /* FX 3: Global 2:1 Decimated 4x4 Hadamard FDN Reverb (ultra-light CPU & ~10 KiB SRAM) */
    float         rev_b0[MTR_REV_D0];
    float         rev_b1[MTR_REV_D1];
    float         rev_b2[MTR_REV_D2];
    float         rev_b3[MTR_REV_D3];
    uint16_t      rev_i0, rev_i1, rev_i2, rev_i3;
    float         rev_lp[4];
    mtr_onepole_t rev_hp_l, rev_hp_r;
    uint8_t       rev_decim;
    float         rev_last_l, rev_last_r;
    float         rev_mix_sm;

    /* Research-backed Trap Mixing DSP: Strict Mono Sub (<120 Hz) + Parallel 100-280 Hz 808 Warmth */
    mtr_onepole_t sub_mono_hp;
    mtr_onepole_t sub808_hp, sub808_lp;

    /* Master Bus Glue & Limiter */
    float         comp_env;
    float         lim_env;
    float         scope[64];
    uint8_t       scope_w;
    float         sr;

    /* 27-Key Live CHOP Remix Engine + static scratch buses */
    mtr_chop_t    chop;
    float         chop_bus_l[256];
    float         chop_bus_r[256];
    float         dry_bus_l[256];
    float         dry_bus_r[256];
} mtr_mixer_fx_t;

void mtr_mixer_fx_init(mtr_mixer_fx_t *m, float sr);
void mtr_mixer_fx_process(mtr_mixer_fx_t *m,
                          const mtr_project_t *proj,
                          const float *in_l[MTR_NUM_TRACKS],
                          const float *in_r[MTR_NUM_TRACKS],
                          float kick_env,
                          float *out_lr,
                          uint32_t frames);

#endif /* MTR_FX_H */
