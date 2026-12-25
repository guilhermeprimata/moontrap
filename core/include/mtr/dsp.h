#ifndef MTR_DSP_H
#define MTR_DSP_H

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#define MTR_PI  3.14159265358979323846f
#define MTR_TAU 6.28318530717958647692f

static inline float mtr_clampf(float x, float lo, float hi)
{
    return (x < lo) ? lo : ((x > hi) ? hi : x);
}

static inline float mtr_flush_denormal(float x)
{
    union { float f; uint32_t u; } v;
    v.f = x;
    if ((v.u & 0x7F800000u) == 0u) return 0.0f;
    return x;
}

static inline float mtr_sanitize(float x)
{
    union { float f; uint32_t u; } v;
    v.f = x;
    if ((v.u & 0x7F800000u) == 0x7F800000u) return 0.0f; /* NaN / Inf -> 0 */
    if ((v.u & 0x7F800000u) == 0u) return 0.0f;          /* subnormal -> 0 */
    return x;
}

/* Fast soft saturation (Pade tanh approximation, zero divisions in hot path when pre-scaled) */
static inline float mtr_tanh_fast(float x)
{
    if (x < -3.0f) return -1.0f;
    if (x >  3.0f) return  1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/* Ultra-fast soft clip (branchless cubic, zero division!) for inner voice loops */
static inline float mtr_soft_clip(float x)
{
    if (x > 1.5f) return 1.0f;
    if (x < -1.5f) return -1.0f;
    return x - (4.0f / 27.0f) * x * x * x;
}

/* Fast sine approximation on normalized phase p in [0, 1) -> [-1, 1], zero trig calls! */
static inline float mtr_sin_phase(float p)
{
    /* Map [0,1) -> [-1,1) */
    float x = p * 2.0f - 1.0f;
    float y = 4.0f * x * (1.0f - (x < 0.0f ? -x : x));
    /* Parabolic refinement (~0.1% max error, pure mul-add) */
    float ay = (y < 0.0f) ? -y : y;
    return y * (0.775f + 0.225f * ay);
}

/* PolyBLEP residual for band-limited saw / square */
static inline float mtr_polyblep(float t, float dt, float inv_dt)
{
    if (t < dt) {
        float x = t * inv_dt;
        return x + x - x * x - 1.0f;
    } else if (t > 1.0f - dt) {
        float x = (t - 1.0f) * inv_dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

/* Fast MIDI note to Hz (precomputed lookup + fractional interpolation) */
float mtr_midi_to_hz(float midi_note);

/* Xorshift32 PRNG (deterministic, fast, zero division) */
static inline uint32_t mtr_rng_next(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) x = 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

/* Uniform float in [-1, 1] */
static inline float mtr_rng_bipolar(uint32_t *state)
{
    return (float)((int32_t)mtr_rng_next(state)) * (1.0f / 2147483648.0f);
}

/* Uniform float in [0, 1) */
static inline float mtr_rng_unif(uint32_t *state)
{
    return (float)(mtr_rng_next(state) >> 8) * (1.0f / 16777216.0f);
}

/* Truncated normal-ish sample (Irwin-Hall 3-sum) in [-1, 1], concentrated near 0 */
static inline float mtr_rng_gauss_approx(uint32_t *state)
{
    float s = mtr_rng_unif(state) + mtr_rng_unif(state) + mtr_rng_unif(state);
    return (s - 1.5f) * (2.0f / 3.0f);
}

/* Zero-Delay Feedback / TPT 2-pole State Variable Filter (block-precomputed coefficients) */
typedef struct {
    float ic1eq;
    float ic2eq;
    float a1;
    float a2;
    float a3;
    float k;
    float g;
} mtr_svf_t;

void mtr_svf_reset(mtr_svf_t *f);
void mtr_svf_set(mtr_svf_t *f, float cutoff_hz, float res_0_1, float sr);

static inline void mtr_svf_step(mtr_svf_t *f, float v0, float *lp, float *bp, float *hp)
{
    float v3 = v0 - f->ic2eq;
    float v1 = f->a1 * f->ic1eq + f->a2 * v3;
    float v2 = f->ic2eq + f->a2 * f->ic1eq + f->a3 * v3;
    f->ic1eq = mtr_flush_denormal(2.0f * v1 - f->ic1eq);
    f->ic2eq = mtr_flush_denormal(2.0f * v2 - f->ic2eq);
    if (lp) *lp = v2;
    if (bp) *bp = v1;
    if (hp) *hp = v0 - f->k * v1 - v2;
}

/* 1-pole DC blocker / simple HPF / LPF (zero division per sample) */
typedef struct {
    float z1;
    float x1;
    float coeff;
} mtr_onepole_t;

void mtr_onepole_reset(mtr_onepole_t *p);
void mtr_onepole_set_lp(mtr_onepole_t *p, float hz, float sr);
void mtr_onepole_set_hp(mtr_onepole_t *p, float hz, float sr);

static inline float mtr_onepole_lp(mtr_onepole_t *p, float x)
{
    p->z1 = mtr_flush_denormal(p->z1 + p->coeff * (x - p->z1));
    return p->z1;
}

static inline float mtr_onepole_hp(mtr_onepole_t *p, float x)
{
    float y = p->coeff * (p->z1 + x - p->x1);
    p->x1 = x;
    p->z1 = mtr_flush_denormal(y);
    return y;
}

/* Exponential ADSR envelope (per-sample multiply, zero divisions) */
typedef struct {
    uint8_t stage; /* 0=idle, 1=atk, 2=dec, 3=sus, 4=rel */
    float   val;
    float   atk_inc;
    float   dec_mul;
    float   sus_lvl;
    float   rel_mul;
} mtr_adsr_t;

void  mtr_adsr_init(mtr_adsr_t *e);
void  mtr_adsr_set(mtr_adsr_t *e, float atk_s, float dec_s, float sus, float rel_s, float sr);
void  mtr_adsr_gate(mtr_adsr_t *e, bool on);
float mtr_adsr_process(mtr_adsr_t *e);

#endif /* MTR_DSP_H */
