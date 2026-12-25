/* MOONTRAP portable C11 DSP primitives (zero heap, zero double in hot loops, zero per-sample divisions) */
#include "mtr/dsp.h"
#include <string.h>

/* Precomputed MIDI 0..127 -> Hz lookup table (avoids powf() in audio loops) */
static const float k_midi_hz[128] = {
    8.175799f, 8.661957f, 9.177024f, 9.722718f, 10.300861f, 10.913382f, 11.562326f, 12.249857f,
    12.978272f, 13.750000f, 14.567618f, 15.433853f, 16.351598f, 17.323914f, 18.354048f, 19.445436f,
    20.601722f, 21.826764f, 23.124651f, 24.499715f, 25.956544f, 27.500000f, 29.135235f, 30.867706f,
    32.703196f, 34.647829f, 36.708096f, 38.890873f, 41.203445f, 43.653529f, 46.249303f, 48.999429f,
    51.913087f, 55.000000f, 58.270470f, 61.735413f, 65.406391f, 69.295658f, 73.416192f, 77.781746f,
    82.406889f, 87.307058f, 92.498606f, 97.998859f, 103.826174f, 110.000000f, 116.540940f, 123.470825f,
    130.812783f, 138.591315f, 146.832384f, 155.563492f, 164.813778f, 174.614116f, 184.997211f, 195.997718f,
    207.652349f, 220.000000f, 233.081881f, 246.941651f, 261.625565f, 277.182631f, 293.664768f, 311.126984f,
    329.627557f, 349.228231f, 369.994423f, 391.995436f, 415.304698f, 440.000000f, 466.163762f, 493.883301f,
    523.251131f, 554.365262f, 587.329536f, 622.253967f, 659.255114f, 698.456463f, 739.988845f, 783.990872f,
    830.609395f, 880.000000f, 932.327523f, 987.766603f, 1046.502261f, 1108.730524f, 1174.659072f, 1244.507935f,
    1318.510228f, 1396.912926f, 1479.977691f, 1567.981744f, 1661.218790f, 1760.000000f, 1864.655046f, 1975.533205f,
    2093.004522f, 2217.461048f, 2349.318143f, 2489.015870f, 2637.020455f, 2793.825851f, 2959.955382f, 3135.963488f,
    3322.437581f, 3520.000000f, 3729.310092f, 3951.066410f, 4186.009045f, 4434.922096f, 4698.636287f, 4978.031740f,
    5274.040911f, 5587.651703f, 5919.910763f, 6271.926976f, 6644.875161f, 7040.000000f, 7458.620184f, 7902.132820f,
    8372.018090f, 8869.844191f, 9397.272573f, 9956.063479f, 10548.081821f, 11175.303406f, 11839.821527f, 12543.853951f
};

float mtr_midi_to_hz(float midi_note)
{
    float n = mtr_clampf(midi_note, 0.0f, 126.999f);
    int idx = (int)n;
    float frac = n - (float)idx;
    return k_midi_hz[idx] + frac * (k_midi_hz[idx + 1] - k_midi_hz[idx]);
}

void mtr_svf_reset(mtr_svf_t *f)
{
    if (!f) return;
    f->ic1eq = 0.0f;
    f->ic2eq = 0.0f;
    f->a1 = 0.0f;
    f->a2 = 0.0f;
    f->a3 = 0.0f;
    f->k = 2.0f;
    f->g = 0.1f;
}

/* Fast tan(x) approximation for x in [0, 1.45] to avoid expensive tanf() per block */
static inline float fast_tanf(float x)
{
    float x2 = x * x;
    return x * (1.0f + x2 * (0.3333333f + x2 * (0.1333333f + x2 * 0.05396825f)));
}

void mtr_svf_set(mtr_svf_t *f, float cutoff_hz, float res_0_1, float sr)
{
    float max_c = sr * 0.42f;
    float fc = mtr_clampf(cutoff_hz, 20.0f, max_c);
    float r = mtr_clampf(res_0_1, 0.0f, 0.94f);
    float w = MTR_PI * fc / sr;
    float g = (w < 1.1f) ? fast_tanf(w) : tanf(w);
    float k = 2.0f - 1.92f * r;
    float a1 = 1.0f / (1.0f + g * (g + k));
    f->g = g;
    f->k = k;
    f->a1 = a1;
    f->a2 = g * a1;
    f->a3 = g * f->a2;
}

void mtr_onepole_reset(mtr_onepole_t *p)
{
    if (!p) return;
    p->z1 = 0.0f;
    p->x1 = 0.0f;
    p->coeff = 0.1f;
}

void mtr_onepole_set_lp(mtr_onepole_t *p, float hz, float sr)
{
    float fc = mtr_clampf(hz, 10.0f, sr * 0.45f);
    float x = MTR_TAU * fc / sr;
    p->coeff = mtr_clampf(x / (1.0f + x), 0.0005f, 0.995f);
}

void mtr_onepole_set_hp(mtr_onepole_t *p, float hz, float sr)
{
    float fc = mtr_clampf(hz, 5.0f, sr * 0.45f);
    float x = MTR_TAU * fc / sr;
    p->coeff = mtr_clampf(1.0f / (1.0f + x), 0.005f, 0.9995f);
}

void mtr_adsr_init(mtr_adsr_t *e)
{
    if (!e) return;
    memset(e, 0, sizeof(*e));
    e->atk_inc = 0.01f;
    e->dec_mul = 0.999f;
    e->sus_lvl = 0.7f;
    e->rel_mul = 0.999f;
}

void mtr_adsr_set(mtr_adsr_t *e, float atk_s, float dec_s, float sus, float rel_s, float sr)
{
    float a = mtr_clampf(atk_s, 0.0005f, 4.0f);
    float d = mtr_clampf(dec_s, 0.005f, 6.0f);
    float r = mtr_clampf(rel_s, 0.005f, 6.0f);
    e->atk_inc = 1.0f / (a * sr);
    e->dec_mul = expf(-4.6f / (d * sr));
    e->sus_lvl = mtr_clampf(sus, 0.0f, 1.0f);
    e->rel_mul = expf(-4.6f / (r * sr));
}

void mtr_adsr_gate(mtr_adsr_t *e, bool on)
{
    if (on) {
        e->stage = 1u;
    } else if (e->stage != 0u) {
        e->stage = 4u;
    }
}

float mtr_adsr_process(mtr_adsr_t *e)
{
    switch (e->stage) {
    case 0u:
        return 0.0f;
    case 1u:
        e->val += e->atk_inc;
        if (e->val >= 1.0f) {
            e->val = 1.0f;
            e->stage = 2u;
        }
        return e->val;
    case 2u:
        e->val = e->sus_lvl + (e->val - e->sus_lvl) * e->dec_mul;
        if (e->val <= e->sus_lvl + 0.0005f) {
            e->val = e->sus_lvl;
            e->stage = (e->sus_lvl > 0.0005f) ? 3u : 0u;
        }
        return e->val;
    case 3u:
        return e->sus_lvl;
    default:
        e->val *= e->rel_mul;
        if (e->val < 0.0003f) {
            e->val = 0.0f;
            e->stage = 0u;
        }
        return e->val;
    }
}
