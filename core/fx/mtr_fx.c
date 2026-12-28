/* MOONTRAP v2.1 — Trap/Drill Mixer + Parallel 100-280 Hz 808 Speaker Translation & Soft-Clip Bus Guard
 * Implements Primata Musicology Rules:
 * - RUL-TRP-002 / R-TRAP-translation: Parallel harmonic warmth (100-280 Hz) on 808 for FM-1 small speaker!
 * - RUL-TRP-002: Soft-clip bus ceiling preventing digital clipping prevalent in Trap mixes (MixCheck AES 157)
 * - RUL-MIX-002: Strict mono below 120 Hz + Reverb return HPF (260 Hz) + Delay tanh feedback safety */
#include "mtr/fx.h"
#include <string.h>

void mtr_mixer_fx_init(mtr_mixer_fx_t *m, float sr)
{
    if (!m) return;
    memset(m, 0, sizeof(*m));
    m->sr = (sr > 8000.0f) ? sr : 44118.0f;
    for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
        m->trk_gain[t] = 0.85f;
    }
    mtr_svf_reset(&m->flt_l);
    mtr_svf_reset(&m->flt_r);
    mtr_onepole_reset(&m->sat_lp_l);
    mtr_onepole_reset(&m->sat_lp_r);
    mtr_onepole_reset(&m->dly_lp_l);
    mtr_onepole_reset(&m->dly_lp_r);
    mtr_onepole_reset(&m->dly_hp_l);
    mtr_onepole_reset(&m->dly_hp_r);
    mtr_onepole_set_hp(&m->dly_hp_l, 220.0f, m->sr * 0.5f);
    mtr_onepole_set_hp(&m->dly_hp_r, 220.0f, m->sr * 0.5f);
    mtr_onepole_reset(&m->rev_hp_l);
    mtr_onepole_reset(&m->rev_hp_r);
    mtr_onepole_set_hp(&m->rev_hp_l, 260.0f, m->sr * 0.5f);
    mtr_onepole_set_hp(&m->rev_hp_r, 260.0f, m->sr * 0.5f);
    mtr_onepole_reset(&m->sub_mono_hp);
    mtr_onepole_set_hp(&m->sub_mono_hp, 120.0f, m->sr);
    mtr_onepole_reset(&m->sub808_hp);
    mtr_onepole_reset(&m->sub808_lp);
    mtr_onepole_set_hp(&m->sub808_hp, 100.0f, m->sr);
    mtr_onepole_set_lp(&m->sub808_lp, 280.0f, m->sr);
    mtr_chop_init(&m->chop, m->sr);
}

void mtr_mixer_fx_process(mtr_mixer_fx_t *m,
                          const mtr_project_t *proj,
                          const float *in_l[MTR_NUM_TRACKS],
                          const float *in_r[MTR_NUM_TRACKS],
                          float kick_env,
                          float *out_lr,
                          uint32_t frames)
{
    if (!m || !proj || !out_lr || frames == 0u) return;

    bool any_solo = false;
    for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
        if (proj->tracks[t].solo) any_solo = true;
    }
    float target_g[MTR_NUM_TRACKS];
    float pan_l[MTR_NUM_TRACKS], pan_r[MTR_NUM_TRACKS];
    for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
        bool audible = any_solo ? (proj->tracks[t].solo != 0u) : (proj->tracks[t].mute == 0u);
        target_g[t] = audible ? ((float)proj->tracks[t].volume * 0.01f) : 0.0f;
        float p = (t == MTR_TRK_BASS) ? 0.0f : mtr_clampf((float)proj->tracks[t].pan * 0.02f, -1.0f, 1.0f);
        pan_l[t] = (p <= 0.0f) ? 1.0f : (1.0f - p * 0.7f);
        pan_r[t] = (p >= 0.0f) ? 1.0f : (1.0f + p * 0.7f);
    }

    const mtr_fx_cfg_t *fx = &proj->fx;
    float flt_mix_t = (float)fx->flt_mix * 0.01f;
    float sat_mix_t = (float)fx->sat_mix * 0.01f;
    float dly_mix_t = (float)fx->dly_mix * 0.01f;
    float rev_mix_t = (float)fx->rev_mix * 0.01f;

    bool run_flt = (fx->flt_mix > 0u) || (m->flt_mix_sm > 0.002f);
    bool run_sat = (fx->sat_mix > 0u) || (m->sat_mix_sm > 0.002f);
    bool run_dly = (fx->dly_mix > 0u) || (m->dly_mix_sm > 0.002f);
    bool run_rev = (fx->rev_mix > 0u) || (m->rev_mix_sm > 0.002f);

    if (!run_flt && (m->flt_l.ic1eq != 0.0f || m->flt_r.ic1eq != 0.0f)) {
        mtr_svf_reset(&m->flt_l);
        mtr_svf_reset(&m->flt_r);
    }
    if (!run_dly && (m->dly_last_l != 0.0f || m->dly_last_r != 0.0f)) {
        memset(m->dly_buf_l, 0, sizeof(m->dly_buf_l));
        memset(m->dly_buf_r, 0, sizeof(m->dly_buf_r));
        m->dly_last_l = 0.0f;
        m->dly_last_r = 0.0f;
    }
    if (!run_rev && (m->rev_last_l != 0.0f || m->rev_last_r != 0.0f)) {
        memset(m->rev_b0, 0, sizeof(m->rev_b0));
        memset(m->rev_b1, 0, sizeof(m->rev_b1));
        memset(m->rev_b2, 0, sizeof(m->rev_b2));
        memset(m->rev_b3, 0, sizeof(m->rev_b3));
        memset(m->rev_lp, 0, sizeof(m->rev_lp));
        m->rev_last_l = 0.0f;
        m->rev_last_r = 0.0f;
    }

    bool flt_is_hp = (fx->flt_cutoff >= 54u);
    bool flt_open  = (fx->flt_cutoff >= 47u && fx->flt_cutoff <= 53u);
    if (run_flt) {
        float fc = 16000.0f;
        float res = (float)fx->flt_res * 0.0080f;
        if (flt_open) {
            fc = 17500.0f;
            res *= 0.25f;
        } else if (!flt_is_hp) {
            float n = mtr_clampf((float)fx->flt_cutoff / 46.0f, 0.0f, 1.0f);
            fc = 110.0f + n * n * 13500.0f;
        } else {
            float n = mtr_clampf((float)(fx->flt_cutoff - 54u) / 46.0f, 0.0f, 1.0f);
            fc = 35.0f + n * n * 5600.0f;
        }
        mtr_svf_set(&m->flt_l, fc, res, m->sr);
        mtr_svf_set(&m->flt_r, fc, res, m->sr);
    }
    float flt_drive = 1.0f + (float)fx->flt_tone * 0.008f;

    float sat_drive = 1.0f + (float)fx->sat_drive * 0.065f;
    uint8_t sat_mode = fx->sat_mode % 3u;
    if (run_sat) {
        float lp = 2200.0f + (float)fx->sat_color * 110.0f;
        mtr_onepole_set_lp(&m->sat_lp_l, lp, m->sr);
        mtr_onepole_set_lp(&m->sat_lp_r, lp, m->sr);
    }

    uint32_t dly_tap_l = 4096u, dly_tap_r = 4096u;
    float dly_fb = mtr_clampf((float)fx->dly_fb * 0.01f, 0.0f, 0.88f);
    if (run_dly) {
        static const float k_div_beats[5] = { 0.25f, 0.50f, 0.75f, 1.00f, 0.375f };
        float beats = k_div_beats[fx->dly_div % 5u];
        float bpm = mtr_clampf((float)proj->bpm, 60.0f, 180.0f);
        float d_sec = (60.0f / bpm) * beats;
        uint32_t tap = (uint32_t)(d_sec * (m->sr * 0.5f));
        if (tap < 128u) tap = 128u;
        if (tap >= MTR_DELAY_MAX_SAMPLES - 64u) tap = MTR_DELAY_MAX_SAMPLES - 64u;
        dly_tap_l = tap;
        dly_tap_r = (tap > 300u) ? (uint32_t)(tap * 3u / 4u) : tap;
        float lp_hz = 1200.0f + (float)fx->dly_tone * 75.0f;
        mtr_onepole_set_lp(&m->dly_lp_l, lp_hz, m->sr * 0.5f);
        mtr_onepole_set_lp(&m->dly_lp_r, lp_hz, m->sr * 0.5f);
    }

    float rev_fb = 0.52f + (float)fx->rev_decay * 0.0038f;
    float rev_damp = 0.12f + (float)fx->rev_damp * 0.0068f;
    float rev_one_m_damp = 1.0f - rev_damp;

    /* Fast Trap Kick -> 808 transient ducking so kick punch hits cleanly before 808 blooms */
    float sc_amt = (float)proj->sidechain * 0.0062f;
    float sc_target = mtr_clampf(kick_env * 1.15f, 0.0f, 1.0f);
    float gain_sm = 0.012f;
    float pk_decay = 0.9965f;

    float blk_pk[MTR_NUM_TRACKS] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float blk_mpk = 0.0f;
    float cmix[MTR_NUM_TRACKS];
    for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
        cmix[t] = mtr_clampf((float)proj->tracks[t].chop_mix * 0.01f, 0.0f, 1.0f);
    }

    for (uint32_t i = 0u; i < frames; ++i) {
        if (sc_target > m->sc_env) m->sc_env += (sc_target - m->sc_env) * 0.12f;
        else m->sc_env += (sc_target - m->sc_env) * 0.0011f;
        float bass_duck = 1.0f - sc_amt * m->sc_env;
        if (bass_duck < 0.28f) bass_duck = 0.28f;

        float cl = 0.0f, cr = 0.0f, dl = 0.0f, dr = 0.0f;
        for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
            m->trk_gain[t] += (target_g[t] - m->trk_gain[t]) * gain_sm;
            float g = m->trk_gain[t];
            if (t == MTR_TRK_BASS) g *= bass_duck;

            float sl = in_l[t][i] * g * pan_l[t];
            float sr_v = in_r[t][i] * g * pan_r[t];
            /* RUL-TRP-002: Parallel 100-280 Hz harmonic warmth on 808 for FM-1 speaker translation! */
            if (t == MTR_TRK_BASS) {
                float sat808 = mtr_soft_clip(sl * 2.2f + 0.15f * sl * sl);
                float warm   = mtr_onepole_hp(&m->sub808_hp, mtr_onepole_lp(&m->sub808_lp, sat808));
                sl   += warm * 0.20f;
                sr_v  = sl;
            }
            float cw = cmix[t];
            float dw = 1.0f - cw;
            cl += sl * cw;
            cr += sr_v * cw;
            dl += sl * dw;
            dr += sr_v * dw;

            float a = (sl < 0.0f ? -sl : sl);
            float b = (sr_v < 0.0f ? -sr_v : sr_v);
            float p = (a > b) ? a : b;
            if (p > blk_pk[t]) blk_pk[t] = p;
        }
        m->chop_bus_l[i] = cl;
        m->chop_bus_r[i] = cr;
        m->dry_bus_l[i]  = dl;
        m->dry_bus_r[i]  = dr;
    }

    mtr_chop_process(&m->chop, m->chop_bus_l, m->chop_bus_r, frames, (float)proj->bpm);

    for (uint32_t i = 0u; i < frames; ++i) {
        float sum_l = m->dry_bus_l[i] + m->chop_bus_l[i];
        float sum_r = m->dry_bus_r[i] + m->chop_bus_r[i];

        if (run_flt) {
            m->flt_mix_sm += (flt_mix_t - m->flt_mix_sm) * 0.008f;
            float lp_l, hp_l, lp_r, hp_r;
            mtr_svf_step(&m->flt_l, mtr_soft_clip(sum_l * flt_drive), &lp_l, NULL, &hp_l);
            mtr_svf_step(&m->flt_r, mtr_soft_clip(sum_r * flt_drive), &lp_r, NULL, &hp_r);
            float wl = flt_is_hp ? hp_l : lp_l;
            float wr = flt_is_hp ? hp_r : lp_r;
            sum_l += (wl - sum_l) * m->flt_mix_sm;
            sum_r += (wr - sum_r) * m->flt_mix_sm;
        }

        if (run_sat) {
            m->sat_mix_sm += (sat_mix_t - m->sat_mix_sm) * 0.008f;
            float wl = sum_l, wr = sum_r;
            if (sat_mode == 1u) {
                if (++m->sat_hold_cnt >= 2u) {
                    m->sat_hold_cnt = 0u;
                    m->sat_hold_l = mtr_soft_clip(wl * sat_drive);
                    m->sat_hold_r = mtr_soft_clip(wr * sat_drive);
                }
                wl = m->sat_hold_l;
                wr = m->sat_hold_r;
            } else if (sat_mode == 2u) {
                wl = mtr_soft_clip(wl * sat_drive + 0.14f * wl * wl);
                wr = mtr_soft_clip(wr * sat_drive + 0.14f * wr * wr);
            } else {
                wl = mtr_soft_clip(wl * sat_drive);
                wr = mtr_soft_clip(wr * sat_drive);
            }
            wl = mtr_onepole_lp(&m->sat_lp_l, wl);
            wr = mtr_onepole_lp(&m->sat_lp_r, wr);
            sum_l += (wl - sum_l) * m->sat_mix_sm;
            sum_r += (wr - sum_r) * m->sat_mix_sm;
        }

        if (run_dly) {
            m->dly_mix_sm += (dly_mix_t - m->dly_mix_sm) * 0.008f;
            if ((m->dly_decim ^= 1u) == 0u) {
                uint32_t rl = (m->dly_w + MTR_DELAY_MAX_SAMPLES - dly_tap_l) & (MTR_DELAY_MAX_SAMPLES - 1u);
                uint32_t rr = (m->dly_w + MTR_DELAY_MAX_SAMPLES - dly_tap_r) & (MTR_DELAY_MAX_SAMPLES - 1u);
                float dl = (float)m->dly_buf_l[rl] * (1.0f / 32767.0f);
                float dr = (float)m->dly_buf_r[rr] * (1.0f / 32767.0f);
                dl = mtr_onepole_hp(&m->dly_hp_l, mtr_onepole_lp(&m->dly_lp_l, dl));
                dr = mtr_onepole_hp(&m->dly_hp_r, mtr_onepole_lp(&m->dly_lp_r, dr));
                float wl = mtr_soft_clip((sum_l + dr * dly_fb) * 0.92f);
                float wr = mtr_soft_clip((sum_r + dl * dly_fb) * 0.92f);
                m->dly_buf_l[m->dly_w] = (int16_t)(mtr_clampf(wl, -0.95f, 0.95f) * 32767.0f);
                m->dly_buf_r[m->dly_w] = (int16_t)(mtr_clampf(wr, -0.95f, 0.95f) * 32767.0f);
                m->dly_w = (m->dly_w + 1u) & (MTR_DELAY_MAX_SAMPLES - 1u);
                m->dly_last_l = dl;
                m->dly_last_r = dr;
            }
            sum_l += m->dly_last_l * m->dly_mix_sm;
            sum_r += m->dly_last_r * m->dly_mix_sm;
        }

        if (run_rev) {
            m->rev_mix_sm += (rev_mix_t - m->rev_mix_sm) * 0.008f;
            if ((m->rev_decim ^= 1u) == 0u) {
                float x0 = m->rev_b0[m->rev_i0];
                float x1 = m->rev_b1[m->rev_i1];
                float x2 = m->rev_b2[m->rev_i2];
                float x3 = m->rev_b3[m->rev_i3];
                m->rev_lp[0] = mtr_flush_denormal(x0 * rev_one_m_damp + m->rev_lp[0] * rev_damp);
                m->rev_lp[1] = mtr_flush_denormal(x1 * rev_one_m_damp + m->rev_lp[1] * rev_damp);
                m->rev_lp[2] = mtr_flush_denormal(x2 * rev_one_m_damp + m->rev_lp[2] * rev_damp);
                m->rev_lp[3] = mtr_flush_denormal(x3 * rev_one_m_damp + m->rev_lp[3] * rev_damp);
                float a = m->rev_lp[0], b = m->rev_lp[1], c = m->rev_lp[2], d = m->rev_lp[3];
                float y0 = 0.5f * (a + b + c + d);
                float y1 = 0.5f * (a - b + c - d);
                float y2 = 0.5f * (a + b - c - d);
                float y3 = 0.5f * (a - b - c + d);
                float in_rl = 0.42f * sum_l + 0.14f * sum_r;
                float in_rr = 0.42f * sum_r + 0.14f * sum_l;
                m->rev_b0[m->rev_i0] = mtr_flush_denormal(in_rl + y0 * rev_fb);
                m->rev_b1[m->rev_i1] = mtr_flush_denormal(in_rr + y1 * rev_fb);
                m->rev_b2[m->rev_i2] = mtr_flush_denormal(in_rl + y2 * rev_fb);
                m->rev_b3[m->rev_i3] = mtr_flush_denormal(in_rr + y3 * rev_fb);
                if (++m->rev_i0 >= MTR_REV_D0) m->rev_i0 = 0u;
                if (++m->rev_i1 >= MTR_REV_D1) m->rev_i1 = 0u;
                if (++m->rev_i2 >= MTR_REV_D2) m->rev_i2 = 0u;
                if (++m->rev_i3 >= MTR_REV_D3) m->rev_i3 = 0u;
                m->rev_last_l = mtr_onepole_hp(&m->rev_hp_l, (y0 + y2 * 0.85f - y1 * 0.25f) * 0.56f);
                m->rev_last_r = mtr_onepole_hp(&m->rev_hp_r, (y1 + y3 * 0.85f - y0 * 0.25f) * 0.56f);
            }
            sum_l += m->rev_last_l * m->rev_mix_sm;
            sum_r += m->rev_last_r * m->rev_mix_sm;
        }

        /* RUL-TRP-002: Strict mono below 120 Hz + protective Trap bus soft-clip */
        {
            float mid_s  = 0.5f * (sum_l + sum_r);
            float side_s = mtr_onepole_hp(&m->sub_mono_hp, 0.5f * (sum_l - sum_r));
            sum_l = mid_s + side_s;
            sum_r = mid_s - side_s;
        }

        float al = (sum_l < 0.0f ? -sum_l : sum_l);
        float ar = (sum_r < 0.0f ? -sum_r : sum_r);
        float pk = (al > ar) ? al : ar;
        if (pk > m->comp_env) m->comp_env += (pk - m->comp_env) * 0.008f;
        else m->comp_env += (pk - m->comp_env) * 0.00045f;
        float glue_g = 1.0f;
        if (m->comp_env > 0.65f) {
            glue_g = mtr_clampf(1.0f - (m->comp_env - 0.65f) * 0.50f, 0.56f, 1.0f);
        }
        sum_l *= glue_g * 1.28f;
        sum_r *= glue_g * 1.28f;

        sum_l = mtr_sanitize(mtr_soft_clip(sum_l));
        sum_r = mtr_sanitize(mtr_soft_clip(sum_r));
        sum_l = mtr_clampf(sum_l, -0.96f, 0.96f); /* Controlled soft-clip ceiling */
        sum_r = mtr_clampf(sum_r, -0.96f, 0.96f);

        out_lr[i * 2u]      = sum_l;
        out_lr[i * 2u + 1u] = sum_r;

        float mp = (sum_l < 0.0f ? -sum_l : sum_l);
        if (mp > blk_mpk) blk_mpk = mp;

        if ((i & 7u) == 0u) {
            m->scope[m->scope_w & 63u] = 0.5f * (sum_l + sum_r);
            m->scope_w = (uint8_t)((m->scope_w + 1u) & 63u);
        }
    }

    for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
        if (blk_pk[t] > m->peak[t]) m->peak[t] = blk_pk[t];
        else m->peak[t] *= pk_decay;
    }
    if (blk_mpk > m->master_peak) m->master_peak = blk_mpk;
    else m->master_peak *= pk_decay;
}
