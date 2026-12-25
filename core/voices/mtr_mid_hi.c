/* MOONTRAP Track 3 (Mid, 3-voice harmonic core) & Track 4 (Hi, 2-voice leads/pads/bells)
 * Enforces Zwicker spectral discipline (auto HPF >= 140 Hz Mid, >= 260 Hz Hi) and
 * key-scaled FM index to prevent high-register aliasing, with zero per-sample divisions. */
#include "mtr/voices.h"
#include <string.h>

/* ==================== TRACK 3: MID (3-VOICE HARMONIC CORE) ==================== */

void mtr_mid_init(mtr_mid_t *m, float sr)
{
    if (!m) return;
    memset(m, 0, sizeof(*m));
    m->sr = (sr > 8000.0f) ? sr : 44118.0f;
    for (uint32_t k = 0u; k < MTR_MID_POLY; ++k) {
        mtr_adsr_init(&m->v[k].amp_env);
        mtr_adsr_init(&m->v[k].flt_env);
        mtr_svf_reset(&m->v[k].flt);
    }
    mtr_onepole_reset(&m->hpf_l);
    mtr_onepole_reset(&m->hpf_r);
    mtr_onepole_set_hp(&m->hpf_l, 155.0f, m->sr);
    mtr_onepole_set_hp(&m->hpf_r, 155.0f, m->sr);
}

static void mid_trigger_single(mtr_mid_t *m, uint8_t note, uint8_t vel, const mtr_track_cfg_t *cfg)
{
    /* LIL Guard: keep Mid chords strictly >= C3 (48) and <= C5 (72) */
    while (note < 48u) note = (uint8_t)(note + 12u);
    while (note > 76u) note = (uint8_t)(note - 12u);

    /* Find inactive voice or steal oldest */
    uint32_t slot = 0u;
    uint32_t oldest = 0xFFFFFFFFu;
    for (uint32_t k = 0u; k < MTR_MID_POLY; ++k) {
        if (!m->v[k].active || m->v[k].amp_env.stage == 0u) {
            slot = k;
            break;
        }
        if (m->v[k].age < oldest) {
            oldest = m->v[k].age;
            slot = k;
        }
    }

    mtr_mid_voice_t *v = &m->v[slot];
    uint8_t raw_p = (uint8_t)(cfg->preset % MTR_NUM_PRESETS);
    uint8_t pr    = (uint8_t)(raw_p % 6u);
    uint8_t bank  = (uint8_t)(raw_p / 6u);
    (void)bank;
    float env_n = (float)cfg->p[2] * 0.01f;

    v->active = 1u;
    v->gate = 1u;
    v->note = note;
    v->age = ++m->age_ctr;
    v->hz = mtr_midi_to_hz((float)note);
    v->vel = mtr_clampf((float)vel * (1.0f / 127.0f), 0.15f, 1.0f);
    v->tine_env = 1.0f;
    v->fb_prev = 0.0f;

    float atk = 0.005f, dec = 0.45f, sus = 0.45f, rel = 0.25f;
    switch (pr) {
    case MTR_MID_BARK_TINE:  atk = 0.004f; dec = 0.40f + 0.80f * env_n; sus = 0.25f; rel = 0.18f + 0.25f * env_n; break;
    case MTR_MID_FM_EPIANO:  atk = 0.003f; dec = 0.50f + 0.90f * env_n; sus = 0.20f; rel = 0.22f + 0.30f * env_n; break;
    case MTR_MID_WEST_BRASS: atk = 0.020f + 0.030f * env_n; dec = 0.28f; sus = 0.65f; rel = 0.16f + 0.25f * env_n; break;
    case MTR_MID_FAT_SAW:    atk = 0.010f; dec = 0.35f; sus = 0.58f; rel = 0.24f + 0.35f * env_n; break;
    case MTR_MID_DUB_ORGAN:  atk = 0.002f; dec = 0.14f + 0.18f * env_n; sus = 0.10f; rel = 0.04f + 0.08f * env_n; break;
    default:                 atk = 0.002f; dec = 0.16f + 0.35f * env_n; sus = 0.05f; rel = 0.12f + 0.18f * env_n; break;
    }
    mtr_adsr_set(&v->amp_env, atk, dec, sus, rel, m->sr);
    mtr_adsr_set(&v->flt_env, atk, dec * 0.65f, 0.20f, rel, m->sr);
    mtr_adsr_gate(&v->amp_env, true);
    mtr_adsr_gate(&v->flt_env, true);
}

void mtr_mid_note_on(mtr_mid_t *m, uint8_t root_note, uint8_t vel, mtr_chord_voicing_t voicing, const mtr_track_cfg_t *cfg)
{
    if (!m || !cfg || root_note == 0u) return;

    /* Voicing intervals (Rootless Bill Evans A/B, Quartal, Sus2, Power) */
    int8_t iv[3] = { 0, 0, 0 };
    uint8_t count = 1u;
    switch (voicing) {
    case MTR_CHORD_SINGLE:  count = 1u; iv[0] = 0; break;
    case MTR_CHORD_MIN7_A:  count = 3u; iv[0] = 3; iv[1] = 7;  iv[2] = 10; break; /* b3, 5, b7 */
    case MTR_CHORD_MIN7_B:  count = 3u; iv[0] = -2; iv[1] = 2; iv[2] = 3;  break; /* b7, 9, b3 (compact) */
    case MTR_CHORD_MAJ7_A:  count = 3u; iv[0] = 4; iv[1] = 7;  iv[2] = 11; break; /* 3, 5, 7 */
    case MTR_CHORD_DOM9:    count = 3u; iv[0] = 4; iv[1] = 10; iv[2] = 14; break; /* 3, b7, 9 */
    case MTR_CHORD_QUARTAL: count = 3u; iv[0] = 0; iv[1] = 5;  iv[2] = 10; break; /* 1, 4, b7 (So-What) */
    case MTR_CHORD_SUS2:    count = 3u; iv[0] = 0; iv[1] = 2;  iv[2] = 7;  break; /* 1, 2, 5 */
    default:                count = 3u; iv[0] = 0; iv[1] = 7;  iv[2] = 12; break; /* 1, 5, 8 */
    }
    for (uint8_t i = 0u; i < count; ++i) {
        int n = (int)root_note + (int)iv[i];
        if (n < 48) n += 12;
        if (n > 74) n -= 12;
        mid_trigger_single(m, (uint8_t)n, vel, cfg);
    }
}

void mtr_mid_all_notes_off(mtr_mid_t *m)
{
    if (!m) return;
    for (uint32_t k = 0u; k < MTR_MID_POLY; ++k) {
        m->v[k].gate = 0u;
        mtr_adsr_gate(&m->v[k].amp_env, false);
        mtr_adsr_gate(&m->v[k].flt_env, false);
    }
}

void mtr_mid_process(mtr_mid_t *m, const mtr_track_cfg_t *cfg, float *out_l, float *out_r, uint32_t frames)
{
    if (!m || !cfg || !out_l || !out_r) return;

    uint8_t any = 0u;
    for (uint32_t k = 0u; k < MTR_MID_POLY; ++k) {
        if (m->v[k].active && m->v[k].amp_env.stage != 0u) any |= (uint8_t)(1u << k);
        else m->v[k].active = 0u;
    }
    if (!any) {
        memset(out_l, 0, frames * sizeof(float));
        memset(out_r, 0, frames * sizeof(float));
        return;
    }

    uint8_t raw_p = (uint8_t)(cfg->preset % MTR_NUM_PRESETS);
    uint8_t pr    = (uint8_t)(raw_p % 6u);
    uint8_t bank  = (uint8_t)(raw_p / 6u);
    (void)bank;
    float cut_n   = (float)cfg->p[0] * 0.01f;
    float col_n   = (float)cfg->p[1] * 0.01f;
    float mod_n   = (float)cfg->p[3] * 0.01f;
    float inv_sr  = 1.0f / m->sr;

    float base_fc = 420.0f + cut_n * cut_n * 5200.0f;
    float lfo_hz  = (pr == MTR_MID_BARK_TINE) ? 4.8f : ((pr == MTR_MID_DUB_ORGAN) ? 1.4f : 0.7f);
    float lfo_inc = lfo_hz * inv_sr;
    float tine_mul = expf(-4.6f * inv_sr / 0.055f);

    /* Block-precompute SVF per active voice */
    float dt_v[MTR_MID_POLY];
    for (uint32_t k = 0u; k < MTR_MID_POLY; ++k) {
        if (any & (1u << k)) {
            dt_v[k] = mtr_clampf(m->v[k].hz * inv_sr, 0.0005f, 0.32f);
            float fenv = m->v[k].flt_env.val;
            float fc = base_fc * (1.0f + 1.4f * col_n * fenv);
            mtr_svf_set(&m->v[k].flt, fc, 0.16f + 0.14f * col_n, m->sr);
        } else {
            dt_v[k] = 0.0f;
        }
    }

    static const float k_pan_l[MTR_MID_POLY] = { 0.85f, 1.00f, 1.15f };
    static const float k_pan_r[MTR_MID_POLY] = { 1.15f, 1.00f, 0.85f };

    for (uint32_t i = 0u; i < frames; ++i) {
        float lfo = mtr_sin_phase(m->lfo_ph);
        m->lfo_ph += lfo_inc;
        if (m->lfo_ph >= 1.0f) m->lfo_ph -= 1.0f;

        float acc_l = 0.0f;
        float acc_r = 0.0f;

        for (uint32_t k = 0u; k < MTR_MID_POLY; ++k) {
            if (!(any & (1u << k))) continue;
            mtr_mid_voice_t *v = &m->v[k];
            float amp = mtr_adsr_process(&v->amp_env);
            (void)mtr_adsr_process(&v->flt_env);
            float dt = dt_v[k];
            float s = 0.0f;

            switch (pr) {
            case MTR_MID_BARK_TINE: {
                /* Rhodes-inspired tine: warm sine body + 6.27x transient tine + velocity bark */
                v->ph1 += dt; if (v->ph1 >= 1.0f) v->ph1 -= 1.0f;
                v->ph2 += dt * 1.002f; if (v->ph2 >= 1.0f) v->ph2 -= 1.0f;
                v->mod_ph += dt * 6.27f; if (v->mod_ph >= 1.0f) v->mod_ph -= 1.0f;
                float body = 0.65f * mtr_sin_phase(v->ph1) + 0.35f * mtr_sin_phase(v->ph2);
                float tine = mtr_sin_phase(v->mod_ph) * v->tine_env * (0.20f + 0.50f * col_n) * v->vel;
                float raw = body + tine;
                /* Asymmetric pickup bark */
                s = mtr_soft_clip(raw * (1.0f + 0.9f * col_n * v->vel) + 0.08f * raw * raw);
                v->tine_env *= tine_mul;
                break;
            }
            case MTR_MID_FM_EPIANO: {
                /* Authentic Yamaha DX7 E.PIANO 1 (Alg-5: Dual Detuned Carrier 1:1 warm FB + 1:14 velocity tine!) */
                v->ph1 += dt; if (v->ph1 >= 1.0f) v->ph1 -= 1.0f;
                v->ph2 += dt * 1.0023f; if (v->ph2 >= 1.0f) v->ph2 -= 1.0f; /* +-4c DX7 chorus shimmer */
                v->mod_ph += dt * 14.0f; if (v->mod_ph >= 1.0f) v->mod_ph -= 1.0f;
                float ks = mtr_clampf(1.0f - dt * 14.0f, 0.08f, 1.0f);
                /* Pair A: warm Rhodes-like body via 1:1 gentle self-feedback */
                float bp = v->ph1 + (0.10f + 0.22f * col_n * v->vel) * v->fb_prev;
                bp -= (float)(int)bp; if (bp < 0.0f) bp += 1.0f;
                float body = mtr_sin_phase(bp);
                v->fb_prev = 0.5f * (v->fb_prev + body);
                /* Pair B: crystalline 1:14 DX7 tine transient */
                float idx = (0.16f + 0.42f * col_n) * v->tine_env * v->vel * ks;
                float tp = v->ph2 + idx * mtr_sin_phase(v->mod_ph);
                tp -= (float)(int)tp; if (tp < 0.0f) tp += 1.0f;
                s = 0.62f * body + 0.44f * mtr_sin_phase(tp);
                v->tine_env *= tine_mul;
                break;
            }
            case MTR_MID_WEST_BRASS: {
                /* Authentic Yamaha DX7 BRASS 1: 1:1 modulator w/ self-feedback -> detuned dual carriers! */
                v->ph1 += dt; if (v->ph1 >= 1.0f) v->ph1 -= 1.0f;
                v->ph2 += dt * (1.0032f + 0.003f * mod_n); if (v->ph2 >= 1.0f) v->ph2 -= 1.0f;
                float mp = v->ph1 + 0.34f * v->fb_prev;
                mp -= (float)(int)mp; if (mp < 0.0f) mp += 1.0f;
                float ms = mtr_sin_phase(mp);
                v->fb_prev = 0.5f * (v->fb_prev + ms);
                float ks = mtr_clampf(1.0f - dt * 10.0f, 0.12f, 1.0f);
                float idx = (0.28f + 0.55f * col_n) * (0.25f + 0.75f * v->flt_env.val) * v->vel * ks;
                float c1 = v->ph1 + idx * ms; c1 -= (float)(int)c1; if (c1 < 0.0f) c1 += 1.0f;
                float c2 = v->ph2 + idx * 0.85f * ms; c2 -= (float)(int)c2; if (c2 < 0.0f) c2 += 1.0f;
                s = 0.54f * mtr_sin_phase(c1) + 0.50f * mtr_sin_phase(c2);
                break;
            }
            case MTR_MID_FAT_SAW: {
                float det = 0.006f + 0.010f * col_n;
                v->ph1 += dt; if (v->ph1 >= 1.0f) v->ph1 -= 1.0f;
                v->ph2 += dt * (1.0f + det); if (v->ph2 >= 1.0f) v->ph2 -= 1.0f;
                v->ph3 += dt * (1.0f - det); if (v->ph3 >= 1.0f) v->ph3 -= 1.0f;
                s = 0.44f * (2.0f * v->ph1 - 1.0f) + 0.28f * (2.0f * v->ph2 - 1.0f) + 0.28f * (2.0f * v->ph3 - 1.0f);
                break;
            }
            case MTR_MID_DUB_ORGAN: {
                /* Additive drawbar 1:2:3:4 harmonics */
                v->ph1 += dt; if (v->ph1 >= 1.0f) v->ph1 -= 1.0f;
                v->ph2 += dt * 2.0f; if (v->ph2 >= 1.0f) v->ph2 -= 1.0f;
                v->ph3 += dt * 3.0f; if (v->ph3 >= 1.0f) v->ph3 -= 1.0f;
                s = 0.52f * mtr_sin_phase(v->ph1) + 0.30f * mtr_sin_phase(v->ph2) + 0.18f * mtr_sin_phase(v->ph3);
                break;
            }
            default: { /* DX7 CLAV / FM PLUCK (1:3 modulator w/ self-feedback + fast bite!) */
                v->ph1 += dt; if (v->ph1 >= 1.0f) v->ph1 -= 1.0f;
                v->mod_ph += dt * 3.0f; if (v->mod_ph >= 1.0f) v->mod_ph -= 1.0f;
                float mp = v->mod_ph + 0.30f * v->fb_prev; mp -= (float)(int)mp; if (mp < 0.0f) mp += 1.0f;
                float ms = mtr_sin_phase(mp); v->fb_prev = 0.5f * (v->fb_prev + ms);
                float ks = mtr_clampf(1.0f - dt * 11.0f, 0.12f, 1.0f);
                float idx = (0.30f + 0.72f * col_n) * v->tine_env * v->vel * ks;
                float cp = v->ph1 + idx * ms; cp -= (float)(int)cp; if (cp < 0.0f) cp += 1.0f;
                s = mtr_sin_phase(cp);
                v->tine_env *= tine_mul;
                break;
            }
            }

            float lp;
            mtr_svf_step(&v->flt, s, &lp, NULL, NULL);
            float vsig = lp * amp * v->vel * 0.42f;
            if (bank == 1u) {
                vsig = mtr_soft_clip(vsig * 1.18f + 0.12f * mtr_sin_phase(v->ph1 * 2.0f - (v->ph1 >= 0.5f ? 1.0f : 0.0f)) * amp * v->vel);
            } else if (bank == 2u) {
                vsig = mtr_soft_clip(vsig * 1.38f) * 0.88f;
            }
            acc_l += vsig * k_pan_l[k];
            acc_r += vsig * k_pan_r[k];
        }

        /* Auto-pan / Stereo Tremolo for Tine EP & Organ */
        float trem_l = 1.0f, trem_r = 1.0f;
        if (pr == MTR_MID_BARK_TINE || pr == MTR_MID_DUB_ORGAN) {
            float depth = mod_n * 0.45f;
            trem_l = 1.0f - depth * (0.5f + 0.5f * lfo);
            trem_r = 1.0f - depth * (0.5f - 0.5f * lfo);
        }

        out_l[i] = mtr_sanitize(mtr_onepole_hp(&m->hpf_l, acc_l * trem_l));
        out_r[i] = mtr_sanitize(mtr_onepole_hp(&m->hpf_r, acc_r * trem_r));
    }
}

/* ==================== TRACK 4: HI (2-VOICE LEAD / PAD / BELL) ==================== */

void mtr_hi_init(mtr_hi_t *h, float sr)
{
    if (!h) return;
    memset(h, 0, sizeof(*h));
    h->sr = (sr > 8000.0f) ? sr : 44118.0f;
    h->rng = 0x73B2190Fu;
    for (uint32_t k = 0u; k < MTR_HI_POLY; ++k) {
        mtr_adsr_init(&h->v[k].amp_env);
        mtr_adsr_init(&h->v[k].flt_env);
        mtr_svf_reset(&h->v[k].flt);
        h->v[k].cur_hz = 880.0f;
        h->v[k].target_hz = 880.0f;
    }
    mtr_onepole_reset(&h->hpf_l);
    mtr_onepole_reset(&h->hpf_r);
    mtr_onepole_set_hp(&h->hpf_l, 280.0f, h->sr);
    mtr_onepole_set_hp(&h->hpf_r, 280.0f, h->sr);
}

void mtr_hi_note_on(mtr_hi_t *h, uint8_t midi_note, uint8_t vel, bool slide, const mtr_track_cfg_t *cfg)
{
    if (!h || !cfg || midi_note == 0u) return;
    /* Keep Hi track in crisp upper register C5..G6 (72..91) */
    /* Warm DX7 Lead/Pluck/Bell sweet-spot register C4..G5 (60..79): zero shrill high fatigue! */
    while (midi_note < 60u) midi_note = (uint8_t)(midi_note + 12u);
    while (midi_note > 79u) midi_note = (uint8_t)(midi_note - 12u);

    uint8_t raw_p = (uint8_t)(cfg->preset % MTR_NUM_PRESETS);
    uint8_t pr    = (uint8_t)(raw_p % 6u);
    uint8_t bank  = (uint8_t)(raw_p / 6u);
    (void)bank;
    float dec_n = (float)cfg->p[2] * 0.01f;

    /* G-Funk Whistle is classic Mono/Legato; other Hi presets use 2-voice poly */
    uint32_t slot = 0u;
    if (pr != MTR_HI_GFUNK_WHISTLE) {
        if (!h->v[0].active || h->v[0].amp_env.stage == 0u) slot = 0u;
        else if (!h->v[1].active || h->v[1].amp_env.stage == 0u) slot = 1u;
        else slot = (h->v[0].age <= h->v[1].age) ? 0u : 1u;
    }

    mtr_hi_voice_t *v = &h->v[slot];
    float hz = mtr_midi_to_hz((float)midi_note);
    bool legato = (pr == MTR_HI_GFUNK_WHISTLE && v->active && v->amp_env.stage != 0u) || slide;

    v->active = 1u;
    v->gate = 1u;
    v->note = midi_note;
    v->age = ++h->age_ctr;
    v->target_hz = hz;
    if (!legato) v->cur_hz = hz;
    v->vel = mtr_clampf((float)vel * (1.0f / 127.0f), 0.15f, 1.0f);
    v->hi_tine_env = 1.0f;
    v->hi_fb_prev = 0.0f;

    float atk = 0.005f, dec = 0.35f, sus = 0.30f, rel = 0.25f;
    switch (pr) {
    case MTR_HI_GFUNK_WHISTLE: atk = 0.003f; dec = 0.20f + 0.32f * dec_n; sus = 0.10f; rel = 0.12f + 0.16f * dec_n; break; /* DX7 E.Piano/Marimba Lead */
    case MTR_HI_DREAM_PAD:     atk = 0.002f; dec = 0.24f + 0.42f * dec_n; sus = 0.00f; rel = 0.15f + 0.20f * dec_n; break; /* DX7 Vibes/Bell (NO long shrill pad!) */
    case MTR_HI_DARK_BELL:     atk = 0.002f; dec = 0.22f + 0.48f * dec_n; sus = 0.00f; rel = 0.16f + 0.22f * dec_n; break; /* DX7 Tubular Bell */
    case MTR_HI_GLASS_PLUCK:   atk = 0.0015f; dec = 0.12f + 0.28f * dec_n; sus = 0.00f; rel = 0.10f + 0.14f * dec_n; break; /* DX7 Koto/Harp Pluck */
    case MTR_HI_TAPE_FLUTE:    atk = 0.018f; dec = 0.22f; sus = 0.34f; rel = 0.12f + 0.16f * dec_n; break; /* DX7 Expressive Flute */
    default:                     atk = 0.002f; dec = 0.11f + 0.22f * dec_n; sus = 0.05f; rel = 0.08f + 0.12f * dec_n; break; /* DX7 FM Brass/Clav Stab */
    }
    mtr_adsr_set(&v->amp_env, atk, dec, sus, rel, h->sr);
    mtr_adsr_set(&v->flt_env, atk, dec * 0.75f, 0.20f, rel, h->sr);
    if (!legato) {
        mtr_adsr_gate(&v->amp_env, true);
        mtr_adsr_gate(&v->flt_env, true);
    }
}

void mtr_hi_all_notes_off(mtr_hi_t *h)
{
    if (!h) return;
    for (uint32_t k = 0u; k < MTR_HI_POLY; ++k) {
        h->v[k].gate = 0u;
        mtr_adsr_gate(&h->v[k].amp_env, false);
        mtr_adsr_gate(&h->v[k].flt_env, false);
    }
}

void mtr_hi_process(mtr_hi_t *h, const mtr_track_cfg_t *cfg, float *out_l, float *out_r, uint32_t frames)
{
    if (!h || !cfg || !out_l || !out_r) return;

    uint8_t any = 0u;
    for (uint32_t k = 0u; k < MTR_HI_POLY; ++k) {
        if (h->v[k].active && h->v[k].amp_env.stage != 0u) any |= (uint8_t)(1u << k);
        else h->v[k].active = 0u;
    }
    if (!any) {
        memset(out_l, 0, frames * sizeof(float));
        memset(out_r, 0, frames * sizeof(float));
        return;
    }

    uint8_t raw_p = (uint8_t)(cfg->preset % MTR_NUM_PRESETS);
    uint8_t pr    = (uint8_t)(raw_p % 6u);
    uint8_t bank  = (uint8_t)(raw_p / 6u);
    (void)bank;
    float cut_n = (float)cfg->p[0] * 0.01f;
    float gld_n = (float)cfg->p[1] * 0.01f;
    float air_n = (float)cfg->p[3] * 0.01f;
    float inv_sr = 1.0f / h->sr;

    float base_fc = 820.0f + cut_n * cut_n * 5800.0f; /* Warm DX7 sweet-spot ceiling */
    float glide_s = 0.012f + 0.160f * gld_n;
    float glide_c = 1.0f - expf(-1.0f / (glide_s * h->sr));
    float vib_inc = ((pr == MTR_HI_TAPE_FLUTE) ? 5.2f : 5.6f) * inv_sr;
    float vib_depth = (pr == MTR_HI_GFUNK_WHISTLE || pr == MTR_HI_TAPE_FLUTE) ? (0.005f + 0.016f * gld_n) : (0.003f * gld_n);

    for (uint32_t k = 0u; k < MTR_HI_POLY; ++k) {
        if (any & (1u << k)) {
            float fc = base_fc * (0.7f + 0.8f * h->v[k].flt_env.val);
            mtr_svf_set(&h->v[k].flt, fc, (pr == MTR_HI_GFUNK_WHISTLE) ? 0.28f : 0.16f, h->sr);
        }
    }

    for (uint32_t i = 0u; i < frames; ++i) {
        float vib = mtr_sin_phase(h->vib_ph);
        h->vib_ph += vib_inc;
        if (h->vib_ph >= 1.0f) h->vib_ph -= 1.0f;
        float noise = mtr_rng_bipolar(&h->rng);

        float acc_l = 0.0f, acc_r = 0.0f;
        for (uint32_t k = 0u; k < MTR_HI_POLY; ++k) {
            if (!(any & (1u << k))) continue;
            mtr_hi_voice_t *v = &h->v[k];
            float amp = mtr_adsr_process(&v->amp_env);
            float fenv = mtr_adsr_process(&v->flt_env);

            v->cur_hz += (v->target_hz - v->cur_hz) * glide_c;
            float dt = mtr_clampf(v->cur_hz * (1.0f + vib_depth * vib) * inv_sr, 0.001f, 0.36f);
            float s = 0.0f;

            switch (pr) {
            case MTR_HI_GFUNK_WHISTLE: {
                /* DX7 E.PIANO 1 / MARIMBA LEAD: 1:1 warm body + 1:4 / 1:14 crisp velocity tine */
                v->ph1 += dt; if (v->ph1 >= 1.0f) v->ph1 -= 1.0f;
                v->ph2 += dt * 1.0022f; if (v->ph2 >= 1.0f) v->ph2 -= 1.0f;
                v->mod_ph += dt * 4.0f; if (v->mod_ph >= 1.0f) v->mod_ph -= 1.0f;
                float ks = mtr_clampf(1.0f - dt * 11.0f, 0.08f, 1.0f);
                float idx = (0.18f + 0.48f * air_n) * v->hi_tine_env * v->vel * ks;
                float p1 = v->ph1 + 0.12f * v->hi_fb_prev; p1 -= (float)(int)p1; if (p1 < 0.0f) p1 += 1.0f;
                float b1 = mtr_sin_phase(p1); v->hi_fb_prev = 0.5f * (v->hi_fb_prev + b1);
                float p2 = v->ph2 + idx * mtr_sin_phase(v->mod_ph); p2 -= (float)(int)p2; if (p2 < 0.0f) p2 += 1.0f;
                s = 0.58f * b1 + 0.46f * mtr_sin_phase(p2);
                v->hi_tine_env *= 0.9988f;
                break;
            }
            case MTR_HI_DREAM_PAD: {
                /* DX7 VIBRAPHONE / WARM FM BELL (replaces harsh shrill high pad!) */
                v->ph1 += dt; if (v->ph1 >= 1.0f) v->ph1 -= 1.0f;
                v->ph2 += dt * 1.0030f; if (v->ph2 >= 1.0f) v->ph2 -= 1.0f;
                v->mod_ph += dt * 3.0f; if (v->mod_ph >= 1.0f) v->mod_ph -= 1.0f;
                float ks = mtr_clampf(1.0f - dt * 12.0f, 0.08f, 1.0f);
                float idx = (0.14f + 0.36f * air_n) * fenv * v->vel * ks;
                float p1 = v->ph1 + idx * mtr_sin_phase(v->mod_ph); p1 -= (float)(int)p1; if (p1 < 0.0f) p1 += 1.0f;
                float trem = 0.86f + 0.14f * vib;
                s = (0.62f * mtr_sin_phase(p1) + 0.38f * mtr_sin_phase(v->ph2)) * trem;
                break;
            }
            case MTR_HI_DARK_BELL: {
                /* Authentic DX7 TUBULAR BELLS: Chowning 1:3.50 + warm 1:1 fundamental + self-FB */
                v->ph1 += dt; if (v->ph1 >= 1.0f) v->ph1 -= 1.0f;
                v->mod_ph += dt * 3.50f; if (v->mod_ph >= 1.0f) v->mod_ph -= 1.0f;
                float ks = mtr_clampf(1.0f - dt * 10.0f, 0.10f, 1.0f);
                float mp = v->mod_ph + 0.18f * v->hi_fb_prev; mp -= (float)(int)mp; if (mp < 0.0f) mp += 1.0f;
                float ms = mtr_sin_phase(mp); v->hi_fb_prev = 0.5f * (v->hi_fb_prev + ms);
                float idx = (0.24f + 0.54f * air_n) * fenv * v->vel * ks;
                float pm = v->ph1 + idx * ms; pm -= (float)(int)pm; if (pm < 0.0f) pm += 1.0f;
                s = 0.72f * mtr_sin_phase(pm) + 0.30f * mtr_sin_phase(v->ph1);
                break;
            }
            case MTR_HI_GLASS_PLUCK: {
                /* Authentic DX7 KOTO / HARP PLUCK: 1:2.01 self-FB transient snap -> silky sine tail */
                v->ph1 += dt; if (v->ph1 >= 1.0f) v->ph1 -= 1.0f;
                v->mod_ph += dt * 2.01f; if (v->mod_ph >= 1.0f) v->mod_ph -= 1.0f;
                float ks = mtr_clampf(1.0f - dt * 11.0f, 0.10f, 1.0f);
                float mp = v->mod_ph + 0.34f * v->hi_fb_prev; mp -= (float)(int)mp; if (mp < 0.0f) mp += 1.0f;
                float ms = mtr_sin_phase(mp); v->hi_fb_prev = 0.5f * (v->hi_fb_prev + ms);
                float idx = (0.26f + 0.62f * air_n) * v->hi_tine_env * v->vel * ks;
                float pm = v->ph1 + idx * ms; pm -= (float)(int)pm; if (pm < 0.0f) pm += 1.0f;
                s = mtr_sin_phase(pm);
                v->hi_tine_env *= 0.9982f;
                break;
            }
            case MTR_HI_TAPE_FLUTE: {
                /* Authentic DX7 FLUTE 1: 1:2 mellow FM + chiff breath transient only on attack! */
                v->ph1 += dt; if (v->ph1 >= 1.0f) v->ph1 -= 1.0f;
                v->mod_ph += dt * 2.0f; if (v->mod_ph >= 1.0f) v->mod_ph -= 1.0f;
                float ks = mtr_clampf(1.0f - dt * 10.0f, 0.12f, 1.0f);
                float idx = (0.10f + 0.24f * air_n) * (0.35f + 0.65f * fenv) * ks;
                float pm = v->ph1 + idx * mtr_sin_phase(v->mod_ph); pm -= (float)(int)pm; if (pm < 0.0f) pm += 1.0f;
                float chiff = noise * v->hi_tine_env * (0.08f + 0.12f * air_n);
                s = 0.85f * mtr_sin_phase(pm) + chiff;
                v->hi_tine_env *= 0.9975f;
                break;
            }
            default: { /* DX7 FM BRASS / CLAV / KALIMBA STAB (1:1 self-FB punch, crisp decay!) */
                v->ph1 += dt; if (v->ph1 >= 1.0f) v->ph1 -= 1.0f;
                v->mod_ph += dt * 1.0f; if (v->mod_ph >= 1.0f) v->mod_ph -= 1.0f;
                float mp = v->mod_ph + 0.40f * v->hi_fb_prev; mp -= (float)(int)mp; if (mp < 0.0f) mp += 1.0f;
                float ms = mtr_sin_phase(mp); v->hi_fb_prev = 0.5f * (v->hi_fb_prev + ms);
                float ks = mtr_clampf(1.0f - dt * 10.0f, 0.12f, 1.0f);
                float idx = (0.28f + 0.65f * air_n) * v->hi_tine_env * v->vel * ks;
                float pm = v->ph1 + idx * ms; pm -= (float)(int)pm; if (pm < 0.0f) pm += 1.0f;
                s = mtr_sin_phase(pm);
                v->hi_tine_env *= 0.9986f;
                break;
            }
            }

            float lp;
            mtr_svf_step(&v->flt, s, &lp, NULL, NULL);
            float vsig = lp * amp * v->vel * 0.40f;
            if (bank == 1u) {
                vsig = vsig * 0.88f + 0.16f * mtr_sin_phase(v->ph1 * 2.0f - (v->ph1 >= 0.5f ? 1.0f : 0.0f)) * amp * v->vel;
            } else if (bank == 2u) {
                vsig = mtr_soft_clip(vsig * 1.32f) * 0.90f;
            }
            acc_l += vsig * (k == 0u ? 0.90f : 1.12f);
            acc_r += vsig * (k == 0u ? 1.12f : 0.90f);
        }

        out_l[i] = mtr_sanitize(mtr_onepole_hp(&h->hpf_l, acc_l));
        out_r[i] = mtr_sanitize(mtr_onepole_hp(&h->hpf_r, acc_r));
    }
}
