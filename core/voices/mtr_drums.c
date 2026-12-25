/* MOONTRAP Track 1: 100% Synthesized Parametric 6-Piece Hip-Hop Drum Kit
 * 6 Kits: BOOM-BAP 12B, WESTCOAST 94, CIRCUIT 808, LO-FI ROOM, JAZZ BRUSH, RAGGA DUB
 * Zero samples, zero divisions in per-sample loops, active-voice gating for ultra-low FM-1 CPU. */
#include "mtr/voices.h"
#include <string.h>

/* Classic 6 inharmonic metallic frequencies (Schmitt-trigger bank) */
static const float k_hat_freqs[6] = {
    205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f
};

void mtr_drums_init(mtr_drums_t *d, float sr)
{
    if (!d) return;
    memset(d, 0, sizeof(*d));
    d->sr = (sr > 8000.0f) ? sr : 44118.0f;
    d->rng = 0x5A17C931u;
    mtr_svf_reset(&d->snare_filt);
    mtr_svf_reset(&d->clap_filt);
    mtr_svf_reset(&d->hat_bp);
    mtr_svf_reset(&d->rim_filt);
    mtr_onepole_reset(&d->hat_hp);
    mtr_onepole_reset(&d->grit_lp);

    mtr_svf_set(&d->snare_filt, 2400.0f, 0.25f, d->sr);
    mtr_svf_set(&d->clap_filt, 1080.0f, 0.42f, d->sr);
    mtr_svf_set(&d->hat_bp, 7100.0f, 0.35f, d->sr);
    mtr_svf_set(&d->rim_filt, 1750.0f, 0.52f, d->sr);
    mtr_onepole_set_hp(&d->hat_hp, 7800.0f, d->sr);
    mtr_onepole_set_lp(&d->grit_lp, 9500.0f, d->sr);
}

void mtr_drums_trigger(mtr_drums_t *d, uint8_t mask, uint8_t vel, uint8_t accent_mask, const mtr_track_cfg_t *cfg)
{
    if (!d || !cfg || mask == 0u) return;

    uint8_t raw_p = (uint8_t)(cfg->preset % MTR_NUM_PRESETS);
    uint8_t kit   = (uint8_t)(raw_p % 6u);
    uint8_t bank  = (uint8_t)(raw_p / 6u); /* 3 distinct sonic timbre banks! */
    float tune_n  = ((float)cfg->p[0] - 50.0f) * 0.02f; /* -1..+1 -> +-5 semitones */
    float tune_mul = (1.0f + tune_n * 0.28f) * ((bank == 1u) ? 0.94f : ((bank == 2u) ? 1.07f : 1.0f));
    float decay_n = (float)cfg->p[1] * 0.01f;
    float punch_n = (float)cfg->p[2] * 0.01f;
    float base_v  = mtr_clampf((float)vel * (1.0f / 127.0f), 0.15f, 1.0f);
    float inv_sr  = 1.0f / d->sr;

    /* 1. KICK */
    if (mask & MTR_DRUM_BIT_KICK) {
        float acc = (accent_mask & MTR_DRUM_BIT_KICK) ? 1.18f : 1.0f;
        float f0 = 52.0f;
        float dec_s = 0.22f;
        float p_dec = 0.028f;
        switch (kit) {
        case MTR_KIT_BOOMBAP_12B: f0 = 58.0f; dec_s = 0.18f + 0.22f * decay_n; p_dec = 0.024f; break;
        case MTR_KIT_WESTCOAST_94:f0 = 54.0f; dec_s = 0.20f + 0.25f * decay_n; p_dec = 0.022f; break;
        case MTR_KIT_CIRCUIT_808: f0 = 49.4f; dec_s = 0.35f + 0.65f * decay_n; p_dec = 0.040f; break;
        case MTR_KIT_LOFI_ROOM:   f0 = 56.0f; dec_s = 0.20f + 0.22f * decay_n; p_dec = 0.032f; break;
        case MTR_KIT_JAZZ_BRUSH:  f0 = 64.0f; dec_s = 0.16f + 0.16f * decay_n; p_dec = 0.030f; break;
        default:                  f0 = 55.0f; dec_s = 0.22f + 0.26f * decay_n; p_dec = 0.026f; break;
        }
        d->kick_active = 1u;
        d->kick_phase = 0.0f;
        d->kick_amp = 1.0f;
        d->kick_amp_mul = expf(-4.6f * inv_sr / dec_s);
        d->kick_pitch_env = 1.0f;
        d->kick_pitch_mul = expf(-4.6f * inv_sr / p_dec);
        d->kick_click_env = 0.35f + 0.65f * punch_n;
        d->kick_base_hz = mtr_clampf(f0 * tune_mul, 34.0f, 95.0f);
        d->kick_vel = mtr_clampf(base_v * acc, 0.2f, 1.25f);
    }

    /* 2. SNARE */
    if (mask & MTR_DRUM_BIT_SNARE) {
        float acc = (accent_mask & MTR_DRUM_BIT_SNARE) ? 1.18f : 1.0f;
        float b_dec = 0.08f + 0.10f * decay_n;
        float n_dec = (kit == MTR_KIT_JAZZ_BRUSH) ? (0.16f + 0.22f * decay_n) : (0.11f + 0.22f * decay_n);
        float sn_fc = (kit == MTR_KIT_LOFI_ROOM) ? 1600.0f : ((kit == MTR_KIT_JAZZ_BRUSH) ? 3400.0f : 2300.0f);
        mtr_svf_set(&d->snare_filt, sn_fc * tune_mul, 0.26f, d->sr);
        d->snare_active = 1u;
        d->snare_p1 = 0.0f;
        d->snare_p2 = 0.0f;
        d->snare_body_env = 1.0f;
        d->snare_body_mul = expf(-4.6f * inv_sr / b_dec);
        d->snare_noise_env = 1.0f;
        d->snare_noise_mul = expf(-4.6f * inv_sr / n_dec);
        d->snare_vel = mtr_clampf(base_v * acc, 0.12f, 1.25f);
    }

    /* 3. CLAP */
    if (mask & MTR_DRUM_BIT_CLAP) {
        float acc = (accent_mask & MTR_DRUM_BIT_CLAP) ? 1.16f : 1.0f;
        float c_dec = 0.10f + 0.24f * decay_n;
        float c_fc = (kit == MTR_KIT_WESTCOAST_94) ? 1280.0f : 1040.0f;
        mtr_svf_set(&d->clap_filt, c_fc * tune_mul, 0.44f, d->sr);
        d->clap_active = 1u;
        d->clap_age = 0u;
        d->clap_tail_env = 1.0f;
        d->clap_tail_mul = expf(-4.6f * inv_sr / c_dec);
        d->clap_vel = mtr_clampf(base_v * acc, 0.15f, 1.2f);
    }

    /* 4. CLOSED HI-HAT (smoothly chokes Open Hi-Hat) */
    if (mask & MTR_DRUM_BIT_CH) {
        float acc = (accent_mask & MTR_DRUM_BIT_CH) ? 1.20f : 1.0f;
        float ch_dec = 0.025f + 0.055f * decay_n;
        d->ch_active = 1u;
        d->ch_env = 1.0f;
        d->ch_mul = expf(-4.6f * inv_sr / ch_dec);
        d->ch_vel = mtr_clampf(base_v * acc, 0.10f, 1.15f);
        /* Trap/Drill 1/32 Roll (bit 6) or Triplet (bit 7) with ascending velocity ramp! */
        if (accent_mask & 0x80u) {
            d->roll_rem = 2u;
            d->roll_period = (uint32_t)(d->sr * 0.036f);
            d->roll_cnt = d->roll_period;
            d->roll_vel_step = 0.12f;
            d->ch_vel *= 0.72f;
        } else if (accent_mask & 0x40u) {
            d->roll_rem = 1u;
            d->roll_period = (uint32_t)(d->sr * 0.052f);
            d->roll_cnt = d->roll_period;
            d->roll_vel_step = 0.15f;
            d->ch_vel *= 0.78f;
        } else {
            d->roll_rem = 0u;
        }
        if (d->oh_active) {
            /* Fast 4 ms choke fade to eliminate clicks */
            d->oh_choke_mul = expf(-4.6f * inv_sr / 0.004f);
        }
    }

    /* 5. OPEN HI-HAT */
    if (mask & MTR_DRUM_BIT_OH) {
        float acc = (accent_mask & MTR_DRUM_BIT_OH) ? 1.15f : 1.0f;
        float oh_dec = (kit == MTR_KIT_JAZZ_BRUSH) ? (0.32f + 0.45f * decay_n) : (0.14f + 0.38f * decay_n);
        d->oh_active = 1u;
        d->oh_env = 1.0f;
        d->oh_mul = expf(-4.6f * inv_sr / oh_dec);
        d->oh_choke_mul = 1.0f;
        d->oh_vel = mtr_clampf(base_v * acc, 0.15f, 1.1f);
    }

    /* 6. RIMSHOT / COWBELL / PERC */
    if (mask & MTR_DRUM_BIT_RIM) {
        float acc = (accent_mask & MTR_DRUM_BIT_RIM) ? 1.18f : 1.0f;
        float r_dec = (kit == MTR_KIT_RAGGA_DUB) ? (0.06f + 0.12f * decay_n) : (0.03f + 0.06f * decay_n);
        float r_fc = (kit == MTR_KIT_RAGGA_DUB) ? 980.0f : 1780.0f;
        mtr_svf_set(&d->rim_filt, r_fc * tune_mul, 0.56f, d->sr);
        d->rim_active = 1u;
        d->rim_p1 = 0.0f;
        d->rim_p2 = 0.0f;
        d->rim_env = 1.0f;
        d->rim_mul = expf(-4.6f * inv_sr / r_dec);
        d->rim_vel = mtr_clampf(base_v * acc, 0.15f, 1.2f);
    }
}

void mtr_drums_process(mtr_drums_t *d, const mtr_track_cfg_t *cfg, float *out_l, float *out_r, uint32_t frames)
{
    if (!d || !cfg || !out_l || !out_r) return;

    /* Fast idle bypass if all 6 drum voices are silent */
    if (!d->kick_active && !d->snare_active && !d->clap_active &&
        !d->ch_active && !d->oh_active && !d->rim_active) {
        memset(out_l, 0, frames * sizeof(float));
        memset(out_r, 0, frames * sizeof(float));
        d->kick_env_out *= 0.85f;
        return;
    }

    uint8_t raw_p = (uint8_t)(cfg->preset % MTR_NUM_PRESETS);
    uint8_t kit   = (uint8_t)(raw_p % 6u);
    uint8_t bank  = (uint8_t)(raw_p / 6u); /* 3 distinct sonic timbre banks! */
    float tune_mul = 1.0f + ((float)cfg->p[0] - 50.0f) * 0.0056f;
    float punch_n = (float)cfg->p[2] * 0.01f;
    float grit_n  = (float)cfg->p[3] * 0.01f;
    float inv_sr  = 1.0f / d->sr;

    /* Block-precomputed increments */
    float sn_inc1 = 185.0f * tune_mul * inv_sr;
    float sn_inc2 = 338.0f * tune_mul * inv_sr;
    float rim_inc1 = ((kit == MTR_KIT_RAGGA_DUB) ? 540.0f : 460.0f) * tune_mul * inv_sr;
    float rim_inc2 = ((kit == MTR_KIT_RAGGA_DUB) ? 800.0f : 1680.0f) * tune_mul * inv_sr;
    float hat_inc[6];
    float hat_scale = (kit == MTR_KIT_JAZZ_BRUSH ? 1.15f : 1.0f) * tune_mul;
    for (int k = 0; k < 6; ++k) hat_inc[k] = k_hat_freqs[k] * hat_scale * inv_sr;

    /* Precompute SP-style decimation & warm LP once per block */
    uint8_t decim_step = 1u;
    if (kit == MTR_KIT_BOOMBAP_12B && grit_n > 0.25f) decim_step = 2u;
    else if (grit_n > 0.72f) decim_step = 2u;
    float lp_hz = (kit == MTR_KIT_LOFI_ROOM) ? (5200.0f - 2400.0f * grit_n) : (14000.0f - 5500.0f * grit_n);
    mtr_onepole_set_lp(&d->grit_lp, lp_hz, d->sr);

    float kick_sweep_hz = (kit == MTR_KIT_CIRCUIT_808) ? 92.0f : (115.0f + 55.0f * punch_n);
    float click_mul = expf(-4.6f * inv_sr / 0.0032f);
    uint32_t burst_step = (uint32_t)(d->sr * 0.010f); /* 10 ms clap bursts */
    float inv_burst_step = 1.0f / (float)(burst_step > 0u ? burst_step : 1u);
    float drive_gain = (1.0f + grit_n * 1.6f) * ((bank == 0u) ? 1.0f : ((bank == 1u) ? 1.24f : 1.48f));
    (void)bank;

    for (uint32_t i = 0u; i < frames; ++i) {
        float sum_l = 0.0f;
        float sum_r = 0.0f;
        float noise = mtr_rng_bipolar(&d->rng);

        /* 1. KICK (strict mono anchor) */
        if (d->kick_active) {
            float f = d->kick_base_hz + kick_sweep_hz * d->kick_pitch_env;
            d->kick_phase += f * inv_sr;
            if (d->kick_phase >= 1.0f) d->kick_phase -= 1.0f;
            float body = mtr_sin_phase(d->kick_phase);
            /* Gentle 2nd-harmonic warmth on acoustic/West Coast kits */
            if (kit != MTR_KIT_CIRCUIT_808) {
                body = mtr_soft_clip(body * (1.12f + 0.35f * punch_n));
            }
            float click = (d->kick_click_env > 0.001f) ? (noise * 0.35f + (d->kick_phase < 0.2f ? 0.5f : -0.2f)) * d->kick_click_env : 0.0f;
            float ks = (body * d->kick_amp + click * 0.45f) * d->kick_vel * 0.92f;
            sum_l += ks;
            sum_r += ks;

            d->kick_env_out = d->kick_amp * d->kick_vel;
            d->kick_amp *= d->kick_amp_mul;
            d->kick_pitch_env *= d->kick_pitch_mul;
            d->kick_click_env *= click_mul;
            if (d->kick_amp < 0.0005f) {
                d->kick_active = 0u;
                d->kick_amp = 0.0f;
                d->kick_env_out = 0.0f;
            }
        } else {
            d->kick_env_out *= 0.992f;
        }

        /* 2. SNARE */
        if (d->snare_active) {
            d->snare_p1 += sn_inc1; if (d->snare_p1 >= 1.0f) d->snare_p1 -= 1.0f;
            d->snare_p2 += sn_inc2; if (d->snare_p2 >= 1.0f) d->snare_p2 -= 1.0f;
            float tone = (mtr_sin_phase(d->snare_p1) + 0.5f * mtr_sin_phase(d->snare_p2)) * d->snare_body_env;
            float lp_s, bp_s, hp_s;
            mtr_svf_step(&d->snare_filt, noise, &lp_s, &bp_s, &hp_s);
            float wire = (kit == MTR_KIT_JAZZ_BRUSH) ? (hp_s * 0.65f + bp_s * 0.35f) : (bp_s * 0.55f + hp_s * 0.55f);
            float body_mix = (kit == MTR_KIT_JAZZ_BRUSH) ? 0.18f : (0.50f + 0.25f * punch_n);
            float sn = (tone * body_mix + wire * d->snare_noise_env * 0.72f) * d->snare_vel * 0.78f;
            sum_l += sn * 0.98f;
            sum_r += sn * 1.02f;

            d->snare_body_env *= d->snare_body_mul;
            d->snare_noise_env *= d->snare_noise_mul;
            if (d->snare_noise_env < 0.0005f && d->snare_body_env < 0.0005f) {
                d->snare_active = 0u;
            }
        }

        /* 3. CLAP (4-burst 10ms envelope + room tail) */
        if (d->clap_active) {
            float bp_c;
            mtr_svf_step(&d->clap_filt, noise, NULL, &bp_c, NULL);
            float burst = 0.0f;
            if (d->clap_age < burst_step * 3u) {
                uint32_t rem = d->clap_age % burst_step;
                burst = 1.0f - (float)rem * inv_burst_step;
                burst *= burst;
            } else {
                burst = d->clap_tail_env;
                d->clap_tail_env *= d->clap_tail_mul;
            }
            float cl = bp_c * burst * d->clap_vel * 0.76f;
            sum_l += cl * 1.08f;
            sum_r += cl * 0.92f;
            d->clap_age++;
            if (d->clap_age >= burst_step * 3u && d->clap_tail_env < 0.0006f) {
                d->clap_active = 0u;
            }
        }

        /* 4 & 5. HI-HATS (shared 6-osc Schmitt bank + choke) */
        if (d->roll_rem > 0u) {
            if (d->roll_cnt > 0u) {
                d->roll_cnt--;
            } else {
                d->roll_rem--;
                d->roll_cnt = d->roll_period;
                d->ch_active = 1u;
                d->ch_env = 1.0f;
                d->ch_vel = mtr_clampf(d->ch_vel + d->roll_vel_step, 0.2f, 1.15f);
            }
        }
        if (d->ch_active || d->oh_active) {
            float metal = 0.0f;
            for (int k = 0; k < 6; ++k) {
                d->hat_ph[k] += hat_inc[k];
                if (d->hat_ph[k] >= 1.0f) d->hat_ph[k] -= 1.0f;
                metal += (d->hat_ph[k] < 0.48f) ? 0.166f : -0.166f;
            }
            float src = (kit == MTR_KIT_JAZZ_BRUSH) ? (metal * 0.45f + noise * 0.55f) : (metal * 0.75f + noise * 0.25f);
            float bp_h;
            mtr_svf_step(&d->hat_bp, src, NULL, &bp_h, NULL);
            float hi_h = mtr_onepole_hp(&d->hat_hp, bp_h + src * 0.22f);

            float ch_out = 0.0f, oh_out = 0.0f;
            if (d->ch_active) {
                ch_out = hi_h * d->ch_env * d->ch_vel * 0.48f;
                d->ch_env *= d->ch_mul;
                if (d->ch_env < 0.0005f) d->ch_active = 0u;
            }
            if (d->oh_active) {
                oh_out = hi_h * d->oh_env * d->oh_vel * 0.44f;
                d->oh_env *= d->oh_mul * d->oh_choke_mul;
                if (d->oh_env < 0.0005f) {
                    d->oh_active = 0u;
                    d->oh_choke_mul = 1.0f;
                }
            }
            sum_l += ch_out * 0.88f + oh_out * 1.12f;
            sum_r += ch_out * 1.12f + oh_out * 0.88f;
        }

        /* 6. RIM / COWBELL / PERC */
        if (d->rim_active) {
            d->rim_p1 += rim_inc1; if (d->rim_p1 >= 1.0f) d->rim_p1 -= 1.0f;
            d->rim_p2 += rim_inc2; if (d->rim_p2 >= 1.0f) d->rim_p2 -= 1.0f;
            float sig = (d->rim_p1 < 0.5f ? 0.5f : -0.5f) + (d->rim_p2 < 0.5f ? 0.5f : -0.5f);
            float bp_r;
            mtr_svf_step(&d->rim_filt, sig + noise * 0.15f, NULL, &bp_r, NULL);
            float rm = bp_r * d->rim_env * d->rim_vel * 0.65f;
            sum_l += rm * 1.15f;
            sum_r += rm * 0.85f;
            d->rim_env *= d->rim_mul;
            if (d->rim_env < 0.0005f) d->rim_active = 0u;
        }

        /* Kit Grit / 12-bit SP flavor */
        if (decim_step > 1u) {
            if (++d->hold_cnt >= decim_step) {
                d->hold_cnt = 0u;
                d->hold_l = sum_l;
            }
            sum_l = 0.65f * sum_l + 0.35f * d->hold_l;
            sum_r = 0.65f * sum_r + 0.35f * d->hold_l;
        }
        if (grit_n > 0.08f) {
            sum_l = mtr_soft_clip(sum_l * drive_gain);
            sum_r = mtr_soft_clip(sum_r * drive_gain);
        }
        sum_l = mtr_onepole_lp(&d->grit_lp, sum_l);
        sum_r = sum_r * 0.85f + sum_l * 0.15f;

        out_l[i] = mtr_sanitize(sum_l);
        out_r[i] = mtr_sanitize(sum_r);
    }
}
