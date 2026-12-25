/* MOONTRAP Harmony Analyzer, CAOS Generative/Variation Engine & Autonomous Auto-Jam
 * Implements: live tonality/harmony detection, Kick-Bass interlock, LIL & anti-b9 guards,
 * Euclidean overlays, MPC/Dilla style recipes, and bounded normal timbre mutations. */
#include "mtr/gen.h"
#include "mtr/dsp.h"
#include "mtr/voices.h"
#include <string.h>

static const char *k_note_pc[12] = {
    "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"
};

static const char *k_scale_short[MTR_SCALE_COUNT] = {
    "MIN", "DOR", "PHR", "MAJ", "HJZ", "HIR", "YO"
};

static const char *k_style_names[MTR_STYLE_COUNT] = {
    "CLSC TRP", "UK DRILL", "MELO TRP", "SPC MNML", "NY DRILL", "DARK 808"
};

/* Scale pitch-class bitmasks (bit 0 = root .. bit 11 = maj7) */
static const uint16_t k_scale_masks[MTR_SCALE_COUNT] = {
    0x0AD5u, /* AEOLIAN:   0, 2, 3, 5, 7, 8, 10 */
    0x0AD5u ^ (1u << 8) ^ (1u << 9), /* DORIAN: 0, 2, 3, 5, 7, 9, 10 */
    0x05ADu, /* PHRYGIAN:  0, 1, 3, 5, 7, 8, 10 */
    0x0AB5u, /* MAJOR:     0, 2, 4, 5, 7, 9, 11 */
    0x05B3u, /* PHRYG_DOM: 0, 1, 4, 5, 7, 8, 10 (Hijaz) */
    0x018Du, /* HIRAJOSHI: 0, 2, 3, 7, 8 */
    0x04A5u  /* YO_QUARTAL:0, 2, 5, 7, 10 */
};

/* Scale degree tables (up to 7 intervals per scale) */
static const uint8_t k_scale_lens[MTR_SCALE_COUNT] = { 7u, 7u, 7u, 7u, 7u, 5u, 5u };
static const uint8_t k_scale_deg[MTR_SCALE_COUNT][7] = {
    { 0, 2, 3, 5, 7, 8, 10 },
    { 0, 2, 3, 5, 7, 9, 10 },
    { 0, 1, 3, 5, 7, 8, 10 },
    { 0, 2, 4, 5, 7, 9, 11 },
    { 0, 1, 4, 5, 7, 8, 10 },
    { 0, 2, 3, 7, 8, 0,  0 },
    { 0, 2, 5, 7, 10,0,  0 }
};

/* Curated Hip-Hop chord progressions (relative semitone offsets + quality 0=min,1=maj,2=dom,3=sus2) */
typedef struct {
    int8_t  roots[4];
    uint8_t qual[4];
} mtr_prog_t;

static const mtr_prog_t k_progs[MTR_STYLE_COUNT][6] = {
    /* WESTCOAST 94 */
    { { { 0, 5, 0, 5 }, { 0, 2, 0, 2 } },   { { 0, 10, 8, 7 }, { 0, 1, 1, 2 } },
      { { 0, 3, 5, 7 }, { 0, 1, 2, 2 } },   { { 0, 0, 10, 5 }, { 0, 0, 1, 2 } },
      { { 0, 5, 8, 7 }, { 0, 2, 1, 2 } },   { { 0, 10, 5, 7 }, { 0, 1, 2, 2 } } },
    /* BOOMBAP */
    { { { 0, 0, 5, 5 }, { 0, 0, 0, 0 } },   { { 0, 8, 5, 7 },  { 0, 1, 0, 2 } },
      { { 0, 10, 8, 7 },{ 0, 1, 1, 2 } },   { { 0, 5, 3, 7 },  { 0, 0, 1, 2 } },
      { { 0, 8, 10, 7 },{ 0, 1, 1, 2 } },   { { 0, 3, 8, 5 },  { 0, 1, 1, 0 } } },
    /* JAZZHOP */
    { { { 2, 7, 0, 9 }, { 0, 2, 1, 0 } },   { { 0, 5, 10, 0 }, { 0, 0, 2, 0 } },
      { { 4, 9, 2, 7 }, { 0, 0, 0, 2 } },   { { 0, 9, 2, 7 },  { 1, 0, 0, 2 } },
      { { 5, 4, 2, 0 }, { 1, 0, 0, 1 } },   { { 2, 1, 0, 9 },  { 0, 2, 1, 0 } } },
    /* LOFI */
    { { { 0, 4, 9, 5 }, { 1, 0, 0, 1 } },   { { 0, 10, 8, 10 },{ 0, 1, 1, 1 } },
      { { 0, 5, 2, 7 }, { 1, 1, 0, 2 } },   { { 9, 5, 0, 7 },  { 0, 1, 1, 3 } },
      { { 2, 7, 4, 9 }, { 0, 2, 0, 0 } },   { { 0, 2, 5, 0 },  { 1, 3, 1, 1 } } },
    /* TRAP / DRILL */
    { { { 0, 8, 10, 0 },{ 0, 1, 1, 0 } },   { { 0, 0, 8, 7 },  { 0, 3, 1, 2 } },
      { { 0, 1, 8, 7 }, { 0, 1, 1, 2 } },   { { 0, 5, 8, 7 },  { 0, 0, 1, 2 } },
      { { 0, 0, 1, 0 }, { 0, 3, 1, 0 } },   { { 0, 8, 5, 1 },  { 0, 1, 0, 1 } } },
    /* RAGGA / DUB */
    { { { 0, 10, 5, 0 },{ 0, 1, 0, 0 } },   { { 0, 8, 10, 0 }, { 0, 1, 1, 0 } },
      { { 0, 10, 0, 10},{ 0, 1, 0, 1 } },   { { 0, 5, 10, 5 }, { 0, 0, 1, 0 } },
      { { 0, 8, 5, 7 }, { 0, 1, 0, 2 } },   { { 0, 2, 10, 0 }, { 0, 3, 1, 0 } } }
};

const char *mtr_note_name_pc(uint8_t pc) { return k_note_pc[pc % 12u]; }
const char *mtr_scale_short(uint8_t scale) { return k_scale_short[scale % MTR_SCALE_COUNT]; }
const char *mtr_style_name(uint8_t style) { return k_style_names[style % MTR_STYLE_COUNT]; }

bool mtr_scale_contains_pc(uint8_t root_pc, uint8_t scale, uint8_t pc)
{
    uint8_t rel = (uint8_t)((pc + 12u - (root_pc % 12u)) % 12u);
    return (k_scale_masks[scale % MTR_SCALE_COUNT] & (1u << rel)) != 0u;
}

uint8_t mtr_quantize_to_scale(uint8_t midi_note, uint8_t root_pc, uint8_t scale)
{
    if (midi_note == 0u) return 0u;
    if (mtr_scale_contains_pc(root_pc, scale, (uint8_t)(midi_note % 12u))) return midi_note;
    /* Search +-1, +-2 semitones for closest in-scale note */
    for (int d = 1; d <= 3; ++d) {
        int up = (int)midi_note + d;
        if (up <= 115 && mtr_scale_contains_pc(root_pc, scale, (uint8_t)(up % 12))) return (uint8_t)up;
        int dn = (int)midi_note - d;
        if (dn >= 20 && mtr_scale_contains_pc(root_pc, scale, (uint8_t)(dn % 12))) return (uint8_t)dn;
    }
    return midi_note;
}

/* Check anti-b9 rule: avoid 13-semitone (or 1-semitone mod 12) harsh clash against Mid chord tones */
static uint8_t guard_anti_b9(uint8_t hi_note, uint8_t mid_root_pc, uint8_t mid_qual, uint8_t key_root, uint8_t scale)
{
    if (hi_note == 0u) return 0u;
    uint8_t chord_pcs[3];
    chord_pcs[0] = mid_root_pc % 12u;
    chord_pcs[1] = (uint8_t)((mid_root_pc + (mid_qual == 1u || mid_qual == 2u ? 4u : (mid_qual == 3u ? 2u : 3u))) % 12u);
    chord_pcs[2] = (uint8_t)((mid_root_pc + 7u) % 12u);

    uint8_t hpc = (uint8_t)(hi_note % 12u);
    for (int i = 0; i < 3; ++i) {
        uint8_t diff = (uint8_t)((hpc + 12u - chord_pcs[i]) % 12u);
        if (diff == 1u) { /* Minor 9th / minor 2nd clash! Nudge up or down to nearest legal scale tone */
            uint8_t alt = mtr_quantize_to_scale((uint8_t)(hi_note + 1u), key_root, scale);
            if ((alt % 12u) != ((chord_pcs[i] + 1u) % 12u)) return alt;
            return mtr_quantize_to_scale((uint8_t)(hi_note - 1u), key_root, scale);
        }
    }
    return hi_note;
}

/* Euclidean Bjorklund helper: returns true if step i has a hit in E(k, n) with rotation rot */
static bool euclid_hit(uint8_t step, uint8_t k, uint8_t n, uint8_t rot)
{
    if (n == 0u || k == 0u) return false;
    if (k >= n) return true;
    uint8_t s = (uint8_t)((step + rot) % n);
    uint32_t a = ((uint32_t)s * (uint32_t)k) / (uint32_t)n;
    uint32_t b = ((uint32_t)(s + 1u) * (uint32_t)k) / (uint32_t)n;
    return b > a;
}

/* ==================== LIVE HARMONY & TONALITY ANALYZER ==================== */

void mtr_analyze_harmony(const mtr_project_t *proj, mtr_harmony_ctx_t *out_ctx)
{
    if (!proj || !out_ctx) return;
    memset(out_ctx, 0, sizeof(*out_ctx));

    const mtr_scene_t *sc = &proj->scenes[proj->active_scene % MTR_NUM_SCENES];
    uint32_t pc_hist[12];
    uint32_t bar_hist[4][12];
    memset(pc_hist, 0, sizeof(pc_hist));
    memset(bar_hist, 0, sizeof(bar_hist));

    uint32_t total_w = 0u;
    uint8_t blen = proj->tracks[MTR_TRK_BASS].length;
    uint8_t mlen = proj->tracks[MTR_TRK_MID].length;
    uint8_t hlen = proj->tracks[MTR_TRK_HI].length;
    if (blen == 0u) blen = 16u;
    if (mlen == 0u) mlen = 16u;
    if (hlen == 0u) hlen = 16u;

    /* Scan up to 64 steps across Bass (heaviest tonal anchor), Mid, and Hi */
    for (uint8_t s = 0u; s < MTR_MAX_STEPS; ++s) {
        uint8_t bar = (uint8_t)((s / 16u) & 3u);
        uint32_t beat_w = ((s & 15u) == 0u) ? 4u : (((s & 3u) == 0u) ? 2u : 1u);

        const mtr_mel_step_t *bs = &sc->bass[s % blen];
        if ((bs->flags & 1u) && bs->note > 0u) {
            uint8_t pc = (uint8_t)(bs->note % 12u);
            uint32_t w = beat_w * 4u;
            pc_hist[pc] += w;
            bar_hist[bar][pc] += w;
            total_w += w;
        }
        const mtr_mel_step_t *ms = &sc->mid[s % mlen];
        if ((ms->flags & 1u) && ms->note > 0u) {
            uint8_t pc = (uint8_t)(ms->note % 12u);
            uint32_t w = beat_w * 3u;
            pc_hist[pc] += w;
            bar_hist[bar][pc] += w;
            total_w += w;
        }
        const mtr_mel_step_t *hs = &sc->hi[s % hlen];
        if ((hs->flags & 1u) && hs->note > 0u) {
            uint8_t pc = (uint8_t)(hs->note % 12u);
            uint32_t w = beat_w;
            pc_hist[pc] += w;
            bar_hist[bar][pc] += w;
            total_w += w;
        }
    }

    /* Empty beat -> inherit project key/scale cleanly */
    if (total_w == 0u) {
        out_ctx->root_pc = proj->root_pc % 12u;
        out_ctx->scale = proj->scale % MTR_SCALE_COUNT;
        const mtr_prog_t *pr = &k_progs[proj->style % MTR_STYLE_COUNT][0];
        for (int b = 0; b < 4; ++b) {
            out_ctx->bar_roots[b] = (uint8_t)((out_ctx->root_pc + 12u + pr->roots[b]) % 12u);
            out_ctx->bar_qual[b] = pr->qual[b];
        }
        out_ctx->confidence = 0u;
        return;
    }

    /* Correlate pitch-class histogram against all 12 roots x 7 scales */
    int32_t best_score = -1000000;
    uint8_t best_root = proj->root_pc % 12u;
    uint8_t best_scale = proj->scale % MTR_SCALE_COUNT;

    for (uint8_t r = 0u; r < 12u; ++r) {
        for (uint8_t sc_id = 0u; sc_id < MTR_SCALE_COUNT; ++sc_id) {
            uint16_t mask = k_scale_masks[sc_id];
            int32_t score = 0;
            for (uint8_t pc = 0u; pc < 12u; ++pc) {
                uint8_t rel = (uint8_t)((pc + 12u - r) % 12u);
                if (mask & (1u << rel)) {
                    int32_t mult = (rel == 0u) ? 5 : ((rel == 7u) ? 4 : ((rel == 3u || rel == 4u) ? 3 : 2));
                    score += (int32_t)pc_hist[pc] * mult;
                } else {
                    score -= (int32_t)pc_hist[pc] * 4;
                }
            }
            /* Small tie-breaker bias toward current project key/scale and 7-note Western modes */
            if (sc_id < 4u) score += (int32_t)(total_w / 6u);
            if (r == (proj->root_pc % 12u) && sc_id == (proj->scale % MTR_SCALE_COUNT)) {
                score += (int32_t)(total_w / 4u);
            }
            if (score > best_score) {
                best_score = score;
                best_root = r;
                best_scale = sc_id;
            }
        }
    }

    out_ctx->root_pc = best_root;
    out_ctx->scale = best_scale;
    out_ctx->confidence = (uint8_t)mtr_clampf((float)best_score * 25.0f / (float)(total_w + 1u), 20.0f, 100.0f);

    /* Per-bar chord root & quality inference */
    for (int b = 0; b < 4; ++b) {
        uint32_t max_w = 0u;
        uint8_t broot = best_root;
        for (uint8_t pc = 0u; pc < 12u; ++pc) {
            if (bar_hist[b][pc] > max_w) {
                max_w = bar_hist[b][pc];
                broot = pc;
            }
        }
        if (max_w == 0u) {
            broot = (b > 0) ? out_ctx->bar_roots[b - 1] : best_root;
        }
        out_ctx->bar_roots[b] = broot;
        /* Determine quality from scale membership of major vs minor 3rd above bar root */
        bool has_m3 = mtr_scale_contains_pc(best_root, best_scale, (uint8_t)((broot + 3u) % 12u));
        bool has_M3 = mtr_scale_contains_pc(best_root, best_scale, (uint8_t)((broot + 4u) % 12u));
        bool has_b7 = mtr_scale_contains_pc(best_root, best_scale, (uint8_t)((broot + 10u) % 12u));
        if (has_M3 && has_b7) out_ctx->bar_qual[b] = 2u;      /* Dom7 */
        else if (has_M3)      out_ctx->bar_qual[b] = 1u;      /* Major */
        else if (has_m3)      out_ctx->bar_qual[b] = 0u;      /* Minor */
        else                  out_ctx->bar_qual[b] = 3u;      /* Sus2 */
    }
}

/* ==================== PATTERN GENERATORS PER TRACK ==================== */

static void build_drums_pattern(mtr_scene_t *sc, uint8_t len, mtr_style_t style, uint8_t chaos, uint32_t *rng)
{
    memset(sc->drums, 0, sizeof(sc->drums));
    float c = (float)chaos * 0.01f;
    uint8_t euclid_k = (uint8_t)(3u + (mtr_rng_next(rng) % 5u));
    uint8_t euclid_rot = (uint8_t)(mtr_rng_next(rng) % 8u);

    for (uint8_t s = 0u; s < MTR_MAX_STEPS; ++s) {
        uint8_t p = s & 15u;
        uint8_t bar = (uint8_t)((s / 16u) & 3u);
        uint8_t mask = 0u;
        uint8_t acc = 0u;
        uint8_t vel = 96u;
        int8_t micro = 0;

        /* Canonical Hip-Hop recipes per style */
        switch (style) {
        case MTR_STYLE_WESTCOAST: /* TR1 Classic Trap 140 BPM: K 1,7,12 | S 9 | H8 | R 8,16 */
            if (p == 0u || (p == 6u && (bar & 1u) == 0u) || p == 11u) { mask |= MTR_DRUM_BIT_KICK; acc |= MTR_DRUM_BIT_KICK; }
            if (p == 8u) { mask |= (MTR_DRUM_BIT_SNARE | MTR_DRUM_BIT_CLAP); acc |= MTR_DRUM_BIT_SNARE; }
            if ((p & 1u) == 0u) mask |= MTR_DRUM_BIT_CH;
            if (p == 7u || (p == 15u && (bar & 1u) == 0u)) { mask |= MTR_DRUM_BIT_CH; acc |= 0x40u; } /* 1/32 roll! */
            break;

        case MTR_STYLE_BOOMBAP: /* TR2 UK/NY Drill 144 BPM: Snare on 9 (bar 1) / 13 (bar 2) + 3-3-2 Hats + Triplet! */
            if (p == 0u || p == 5u || p == 11u || p == 14u) { mask |= MTR_DRUM_BIT_KICK; acc |= MTR_DRUM_BIT_KICK; }
            if (((bar & 1u) == 0u && p == 8u) || ((bar & 1u) != 0u && p == 12u)) { mask |= MTR_DRUM_BIT_SNARE; acc |= MTR_DRUM_BIT_SNARE; }
            if (p == 0u || p == 3u || p == 6u || p == 8u || p == 10u || p == 13u) mask |= MTR_DRUM_BIT_CH;
            if (p == 4u) { mask |= MTR_DRUM_BIT_CH; acc |= 0x80u; } /* Triplet roll! */
            if (p == 11u || p == 15u) { mask |= MTR_DRUM_BIT_CH; acc |= 0x40u; }
            break;

        case MTR_STYLE_JAZZHOP:
            if (p == 0u || p == 8u || (p == 11u && mtr_rng_unif(rng) < 0.6f)) mask |= MTR_DRUM_BIT_KICK;
            if (p == 4u || p == 12u) { mask |= MTR_DRUM_BIT_SNARE; acc |= MTR_DRUM_BIT_SNARE; }
            if (p == 0u || p == 4u || p == 6u || p == 8u || p == 12u || p == 14u) mask |= MTR_DRUM_BIT_CH;
            if (p == 14u) mask |= MTR_DRUM_BIT_OH;
            if (p == 7u || p == 15u) { if (mtr_rng_unif(rng) < 0.40f + 0.35f * c) mask |= MTR_DRUM_BIT_RIM; }
            break;

        case MTR_STYLE_LOFI:
            if (p == 0u || p == 7u || p == 10u) mask |= MTR_DRUM_BIT_KICK;
            if (p == 4u || p == 12u) { mask |= MTR_DRUM_BIT_SNARE; micro = 4; }
            if ((p & 1u) == 0u && mtr_rng_unif(rng) < 0.85f) mask |= MTR_DRUM_BIT_CH;
            if (p == 15u && bar == 3u) mask |= MTR_DRUM_BIT_RIM;
            break;

        case MTR_STYLE_TRAP:
            /* Half-time: Snare+Clap on beat 3 (step 8); rapid hats & skip kicks */
            if (p == 0u || p == 6u || (p == 10u && mtr_rng_unif(rng) < 0.75f)) { mask |= MTR_DRUM_BIT_KICK; acc |= MTR_DRUM_BIT_KICK; }
            if (p == 8u) { mask |= (MTR_DRUM_BIT_SNARE | MTR_DRUM_BIT_CLAP); acc |= MTR_DRUM_BIT_SNARE; }
            if (p == 14u && c > 0.35f && mtr_rng_unif(rng) < c) mask |= MTR_DRUM_BIT_RIM;
            mask |= MTR_DRUM_BIT_CH; /* continuous 16th hats */
            if (p == 12u && mtr_rng_unif(rng) < 0.55f) { mask &= (uint8_t)~MTR_DRUM_BIT_CH; mask |= MTR_DRUM_BIT_OH; }
            break;

        default: /* MTR_STYLE_RAGGADUB (Tresillo 3+3+2 Dembow) */
            if (p == 0u || p == 4u || p == 8u || p == 12u) { mask |= MTR_DRUM_BIT_KICK; acc |= MTR_DRUM_BIT_KICK; }
            if (p == 3u || p == 6u || p == 11u || p == 14u) { mask |= MTR_DRUM_BIT_RIM; acc |= MTR_DRUM_BIT_RIM; }
            if (p == 4u || p == 12u) mask |= MTR_DRUM_BIT_CLAP;
            if ((p & 1u) == 0u) mask |= MTR_DRUM_BIT_CH;
            break;
        }

        /* CAOS-controlled musical surprises (syncopated pickups, Euclidean rim/perc, turnaround fills) */
        if (c > 0.12f) {
            if ((p == 3u || p == 13u || p == 14u) && mtr_rng_unif(rng) < c * 0.32f) {
                mask |= MTR_DRUM_BIT_KICK;
            }
            if (c > 0.45f && euclid_hit(p, euclid_k, 16u, euclid_rot) && mtr_rng_unif(rng) < (c - 0.30f) * 0.65f) {
                mask |= MTR_DRUM_BIT_RIM;
            }
            if (bar == 3u && p >= 13u && mtr_rng_unif(rng) < c * 0.55f) {
                mask |= (p == 15u ? MTR_DRUM_BIT_SNARE : MTR_DRUM_BIT_CLAP);
            }
            /* Subtle velocity humanization (never robotic) */
            int dv = (int)(mtr_rng_gauss_approx(rng) * (6.0f + 16.0f * c));
            int nv = (int)vel + dv;
            vel = (uint8_t)(nv < 42 ? 42 : (nv > 125 ? 125 : nv));
        }

        sc->drums[s].mask = mask;
        sc->drums[s].vel = vel;
        sc->drums[s].accent_mask = acc;
        sc->drums[s].micro = micro;
    }
    /* 4-Bar Musical Drum Evolution: Bar-2 subtle ghost pickup + Bar-4 dynamic turnaround fill! */
    {
        uint8_t fill_type = (uint8_t)(mtr_rng_next(rng) % 4u);
        /* Bar 2 (steps 16..31) subtle answer ghost */
        if (sc->drums[30].mask == 0u && mtr_rng_unif(rng) < (0.55f + 0.30f * c)) {
            sc->drums[30].mask |= MTR_DRUM_BIT_RIM;
            sc->drums[30].vel = 66u;
        }
        /* Bar 4 (steps 60..63) dynamic turnaround fill with ascending velocity ramp! */
        if (fill_type == 0u) {
            sc->drums[61].mask |= MTR_DRUM_BIT_SNARE; sc->drums[61].vel = 72u;
            sc->drums[62].mask |= MTR_DRUM_BIT_SNARE; sc->drums[62].vel = 94u;
            sc->drums[63].mask |= (MTR_DRUM_BIT_SNARE | MTR_DRUM_BIT_CLAP); sc->drums[63].vel = 116u;
        } else if (fill_type == 1u) {
            sc->drums[60].mask |= MTR_DRUM_BIT_RIM; sc->drums[60].vel = 84u;
            sc->drums[62].mask |= MTR_DRUM_BIT_CLAP; sc->drums[62].vel = 104u;
            sc->drums[63].mask |= MTR_DRUM_BIT_OH; sc->drums[63].vel = 92u;
        } else if (fill_type == 2u) {
            sc->drums[62].mask |= MTR_DRUM_BIT_KICK; sc->drums[62].vel = 96u;
            sc->drums[63].mask |= MTR_DRUM_BIT_RIM; sc->drums[63].vel = 108u;
        } else {
            sc->drums[61].mask |= MTR_DRUM_BIT_CH; sc->drums[61].vel = 76u;
            sc->drums[62].mask |= MTR_DRUM_BIT_OH; sc->drums[62].vel = 98u;
            sc->drums[63].mask |= MTR_DRUM_BIT_SNARE; sc->drums[63].vel = 112u;
        }
    }
    (void)len;
}

static void build_bass_pattern(mtr_scene_t *sc, const mtr_harmony_ctx_t *h, mtr_style_t style, uint8_t chaos, uint32_t *rng)
{
    memset(sc->bass, 0, sizeof(sc->bass));
    float c = (float)chaos * 0.01f;
    /* 32-step Half-Time Trap & UK/NY Drill 808 with authentic octave & 5th glides! */
    for (uint8_t s = 0u; s < MTR_MAX_STEPS; ++s) {
        uint8_t p = s & 15u;
        uint8_t bar = (uint8_t)((s / 16u) & 3u);
        uint8_t broot = h->bar_roots[bar] % 12u;
        uint8_t base_midi = (uint8_t)(24u + broot);
        if (base_midi < 28u) base_midi = (uint8_t)(base_midi + 12u);

        bool kick_hit = (sc->drums[s].mask & MTR_DRUM_BIT_KICK) != 0u;
        bool is_drill = (style == MTR_STYLE_BOOMBAP || style == MTR_STYLE_TRAP);
        bool slide_spot = (bar & 1u) && (p == 12u || p == 14u || (is_drill && p == 11u));
        if (!kick_hit && !slide_spot && p != 0u) continue;

        uint8_t note = base_midi;
        bool slide = false;
        uint8_t glen = 5u;

        if (slide_spot) {
            /* Signature UK/NY Drill & Trap +12 / +7 semitone MIDI slide! */
            uint8_t iv = (p == 14u) ? 7u : 12u;
            note = (uint8_t)(base_midi + iv);
            slide = true;
            glen = 2u;
        } else if (p == 10u && mtr_rng_unif(rng) < (0.45f + 0.35f * c)) {
            note = mtr_quantize_to_scale((uint8_t)(base_midi + 1u), h->root_pc, h->scale); /* Dark b2 tension */
        }

        if (note > 48u) note = (uint8_t)(note - 12u);
        sc->bass[s].note = note;
        sc->bass[s].vel = (uint8_t)(slide ? 110u : (p == 0u ? 120u : 104u));
        sc->bass[s].flags = (uint8_t)(1u | (slide ? 2u : 0u) | (p == 0u ? 4u : 0u));
        sc->bass[s].gate_len = glen;
    }
}

static void build_mid_pattern(mtr_scene_t *sc, const mtr_harmony_ctx_t *h, mtr_style_t style, uint8_t chaos, uint32_t *rng)
{
    memset(sc->mid, 0, sizeof(sc->mid));
    float c = (float)chaos * 0.01f;
    uint8_t slen = k_scale_lens[h->scale % MTR_SCALE_COUNT];
    uint8_t arch = (uint8_t)(mtr_rng_next(rng) % 3u);
    (void)style;
    /* Eerie Haunting Trap Dark Bell / Piano Arpeggio Motifs (sparse, hypnotic minor/b6) */
    static const uint8_t k_bell_deg[3][8] = {
        { 0u, 2u, 4u, 5u, 4u, 2u, 1u, 0u }, /* Classic dark half-step b6->5 tension */
        { 0u, 4u, 2u, 5u, 0u, 4u, 3u, 2u }, /* Metro eerie wide bell */
        { 0u, 1u, 4u, 0u, 2u, 1u, 4u, 5u }  /* Drill sinister Phrygian motif */
    };
    for (uint8_t bar = 0u; bar < 4u; ++bar) {
        for (uint8_t i = 0u; i < 8u; ++i) {
            uint8_t p = (uint8_t)(i * 2u);
            if ((i & 1u) && mtr_rng_unif(rng) > (0.55f + 0.30f * c)) continue;
            uint8_t s = (uint8_t)(bar * 16u + p);
            uint8_t deg = (uint8_t)(k_bell_deg[arch][i] % slen);
            uint8_t iv = k_scale_deg[h->scale % MTR_SCALE_COUNT][deg];
            uint8_t note = (uint8_t)(57u + ((h->root_pc + iv) % 12u));
            sc->mid[s].note = note;
            sc->mid[s].vel = (uint8_t)((i == 0u || i == 4u) ? 104u : 82u);
            sc->mid[s].flags = (uint8_t)(1u | (MTR_CHORD_SINGLE << 4));
            sc->mid[s].gate_len = 3u;
        }
    }
}

static void build_hi_pattern(mtr_scene_t *sc, const mtr_harmony_ctx_t *h, mtr_style_t style, uint8_t chaos, uint32_t *rng)
{
    memset(sc->hi, 0, sizeof(sc->hi));
    float c = (float)chaos * 0.01f;
    uint8_t slen = k_scale_lens[h->scale % MTR_SCALE_COUNT];
    uint8_t contour = (uint8_t)(mtr_rng_next(rng) % 6u);
    uint8_t rhy_id  = (uint8_t)(mtr_rng_next(rng) % 8u);
    (void)style;

    /* 6 Musical DX7 Melodic Contours (Arc, Cascade, Broken Chord 1-3-5-7, 5th Leap+Step, Pendulum, Pentatonic Call) */
    static const int8_t k_contours[6][6] = {
        { 0, 1, 2, 4, 3, 2 }, /* Ascending melodic arc */
        { 4, 3, 2, 1, 2, 0 }, /* Graceful descending cascade */
        { 0, 2, 4, 6, 4, 2 }, /* Broken 7th chord DX7 bell arp */
        { 0, 4, 3, 2, 4, 0 }, /* Expressive 5th leap + stepwise resolution */
        { 2, 4, 2, 5, 4, 2 }, /* Syncopated pendulum hook */
        { 0, 2, 3, 4, 2, 0 }  /* Catchy pentatonic call-and-response */
    };

    /* 8 Rhythmic Phrase Templates (interlocked with Mid track, zero long shrill pads!) */
    static const uint8_t k_rhy[8][6] = {
        { 2u, 6u, 10u, 14u, 15u, 255u }, /* Offbeat syncopated pluck */
        { 0u, 3u,  6u, 10u, 14u, 255u }, /* Charleston funk/house bounce */
        { 2u, 5u,  8u, 11u, 14u, 255u }, /* Tresillo melodic call */
        { 0u, 2u,  6u,  8u, 12u,  14u }, /* Driving DX7 articulated motif */
        { 4u, 7u, 10u, 12u, 15u, 255u }, /* Backbeat answer phrase */
        { 1u, 4u,  6u, 11u, 14u, 255u }, /* Jazz/Neo-Soul syncopated pickup */
        { 0u, 4u,  7u, 10u, 13u,  15u }, /* Shimmering 16th bell cascade */
        { 3u, 6u,  9u, 12u, 14u, 255u }  /* Dotted-8th hypnotic hook */
    };

    int8_t root_deg = (int8_t)(mtr_rng_next(rng) % slen);
    /* Warm DX7 musical sweet spot C4..E5 (60..76): rich harmonic presence, zero shrill fatigue! */
    uint8_t base_oct = 60u;

    for (uint8_t bar = 0u; bar < 4u; ++bar) {
        uint8_t broot = h->bar_roots[bar] % 12u;
        uint8_t bqual = h->bar_qual[bar];
        bool answer_bar = (bar == 1u || bar == 3u);
        uint8_t bar_shift = (bar == 2u) ? 2u : ((bar == 1u) ? 1u : 0u);

        for (uint8_t i = 0u; i < 6u; ++i) {
            uint8_t p = k_rhy[rhy_id][i];
            if (p >= 16u) break;

            float base_prob = 0.58f;
            float prob = (i == 0u) ? 0.88f : (base_prob + 0.28f * c);
            if (bar == 1u && i >= 4u) prob *= 0.72f; /* Leave breathing space on bar 2 */
            if (mtr_rng_unif(rng) > prob) continue;

            /* Space-Aware Interlock: if Mid attacks hard on step 0, shift Hi slightly to step 2 for call-and-response */
            uint8_t s = (uint8_t)(bar * 16u + p);
            if (p == 0u && (sc->mid[s].flags & 1u) && (rhy_id & 1u) == 0u) {
                p = 2u;
                s = (uint8_t)(bar * 16u + p);
            }

            int idx = answer_bar ? (5 - (int)i) : (int)i;
            int d = (int)root_deg + (int)k_contours[contour][idx] + (int)bar_shift;
            while (d < 0) d += (int)slen;
            uint8_t deg = (uint8_t)(d % (int)slen);
            uint8_t iv = k_scale_deg[h->scale % MTR_SCALE_COUNT][deg];
            uint8_t note = (uint8_t)(base_oct + ((h->root_pc + iv) % 12u));

            /* Musical octave lift on climax bar 3 (stays <= 76 = E5, never shrill!) */
            if (bar == 2u && i < 2u && note <= 64u) note = (uint8_t)(note + 12u);

            /* Cadential resolution on final note of bar 4 -> clean tonic or 5th! */
            if (bar == 3u && (i == 3u || i == 4u)) {
                note = (uint8_t)(base_oct + ((h->root_pc + ((mtr_rng_next(rng) & 1u) ? 0u : 7u)) % 12u));
            }

            /* Anti-b9 guard against Mid chord */
            note = guard_anti_b9(note, broot, bqual, h->root_pc, h->scale);
            while (note < 60u) note = (uint8_t)(note + 12u);
            while (note > 76u) note = (uint8_t)(note - 12u);

            /* Strictly articulated DX7 gates (1..3 steps): NEVER long drones/high pads! */
            uint8_t glen = (i == 0u || (bar == 3u && i >= 3u)) ? 3u : (((i & 1u) == 0u) ? 2u : 1u);
            uint8_t vel  = (uint8_t)((i == 0u) ? 104u : (((i & 1u) == 0u) ? 88u : 70u));
            bool slide   = (i > 0u) && (glen >= 2u) && (mtr_rng_unif(rng) < (0.18f + 0.20f * c));

            sc->hi[s].note = note;
            sc->hi[s].vel = vel;
            sc->hi[s].flags = (uint8_t)(1u | (slide ? 2u : 0u));
            sc->hi[s].gate_len = glen;
        }
    }
}

/* ==================== PUBLIC GENERATIVE & MUTATION API ==================== */

void mtr_gen_full_beat(mtr_project_t *proj, uint32_t *rng)
{
    if (!proj || !rng) return;

    float c = (float)proj->chaos * 0.01f;
    /* Choose coherent Hip-Hop style + key + scale */
    if (c > 0.35f) {
        proj->style = (uint8_t)(mtr_rng_next(rng) % MTR_STYLE_COUNT);
    }
    mtr_style_t st = (mtr_style_t)(proj->style % MTR_STYLE_COUNT);

    static const uint8_t k_hiphop_roots[8] = { 0u, 2u, 3u, 5u, 7u, 8u, 9u, 10u }; /* C, D, Eb, F, G, Ab, A, Bb */
    proj->root_pc = k_hiphop_roots[mtr_rng_next(rng) % 8u];

    switch (st) {
    case MTR_STYLE_WESTCOAST: proj->scale = (c > 0.65f && (mtr_rng_next(rng) & 1u)) ? MTR_SCALE_PHRYGIAN : MTR_SCALE_DORIAN; break;
    case MTR_STYLE_BOOMBAP:   proj->scale = (c > 0.70f) ? MTR_SCALE_HIRAJOSHI : MTR_SCALE_AEOLIAN; break;
    case MTR_STYLE_JAZZHOP:   proj->scale = (c > 0.65f) ? MTR_SCALE_YO_QUARTAL : MTR_SCALE_DORIAN; break;
    case MTR_STYLE_LOFI:      proj->scale = (mtr_rng_next(rng) & 1u) ? MTR_SCALE_MAJOR : MTR_SCALE_DORIAN; break;
    case MTR_STYLE_TRAP:      proj->scale = (c > 0.50f) ? MTR_SCALE_PHRYG_DOM : MTR_SCALE_PHRYGIAN; break;
    default:                  proj->scale = MTR_SCALE_AEOLIAN; break;
    }

    /* Set stylistically authentic tempo & swing only on full beat generation */
    switch (st) {
    case MTR_STYLE_WESTCOAST: proj->bpm = 140u; proj->swing = 50u; break;
    case MTR_STYLE_BOOMBAP:   proj->bpm = 144u; proj->swing = 50u; break;
    case MTR_STYLE_JAZZHOP:   proj->bpm = 134u; proj->swing = 51u; break;
    case MTR_STYLE_LOFI:      proj->bpm = 150u; proj->swing = 50u; break;
    case MTR_STYLE_TRAP:      proj->bpm = 142u; proj->swing = 50u; break;
    default:                  proj->bpm = 138u; proj->swing = 50u; break;
    }

    /* Build harmony context from style progression */
    mtr_harmony_ctx_t h;
    memset(&h, 0, sizeof(h));
    h.root_pc = proj->root_pc;
    h.scale = proj->scale;
    const mtr_prog_t *pr = &k_progs[st][mtr_rng_next(rng) % 6u];
    for (int b = 0; b < 4; ++b) {
        h.bar_roots[b] = (uint8_t)((h.root_pc + 12u + pr->roots[b]) % 12u);
        h.bar_qual[b] = pr->qual[b];
    }

    /* Match curated presets to style while respecting Chaos */
    static const uint8_t k_style_presets[MTR_STYLE_COUNT][4] = {
        { MTR_KIT_WESTCOAST_94, MTR_BASS_WEST_MOOG,    MTR_MID_BARK_TINE, MTR_HI_GFUNK_WHISTLE },
        { MTR_KIT_BOOMBAP_12B,  MTR_BASS_FAT_SAW,      MTR_MID_WEST_BRASS,MTR_HI_TAPE_FLUTE    },
        { MTR_KIT_JAZZ_BRUSH,   MTR_BASS_DUB_ROUND,    MTR_MID_FM_EPIANO, MTR_HI_TAPE_FLUTE    },
        { MTR_KIT_LOFI_ROOM,    MTR_BASS_PURE_SUB,     MTR_MID_DUSTY_PLUCK,MTR_HI_DREAM_PAD    },
        { MTR_KIT_CIRCUIT_808,  MTR_BASS_SUB_808_GLIDE,MTR_MID_FAT_SAW,   MTR_HI_DARK_BELL     },
        { MTR_KIT_RAGGA_DUB,    MTR_BASS_DUB_ROUND,    MTR_MID_DUB_ORGAN, MTR_HI_RAGGA_STAB    }
    };
    for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
        uint8_t bank_off = (uint8_t)((mtr_rng_next(rng) % 3u) * 6u);
        uint8_t p_id = (uint8_t)((k_style_presets[st][t] + bank_off) % MTR_NUM_PRESETS);
        if (c > 0.45f && mtr_rng_unif(rng) < (c - 0.25f)) {
            p_id = (uint8_t)(mtr_rng_next(rng) % MTR_NUM_PRESETS);
        }
        proj->tracks[t].preset = p_id;
        mtr_preset_defaults(t, p_id, proj->tracks[t].p);
        proj->tracks[t].mute = 0u;
        proj->tracks[t].solo = 0u;
    }

    mtr_scene_t *sc = &proj->scenes[proj->active_scene % MTR_NUM_SCENES];
    build_drums_pattern(sc, proj->tracks[MTR_TRK_DRUMS].length, st, proj->chaos, rng);
    build_bass_pattern(sc, &h, st, proj->chaos, rng);
    build_mid_pattern(sc, &h, st, proj->chaos, rng);
    build_hi_pattern(sc, &h, st, proj->chaos, rng);
}

void mtr_gen_vary_track_pattern(mtr_project_t *proj, uint8_t track_id, uint32_t *rng)
{
    if (!proj || !rng) return;
    track_id %= MTR_NUM_TRACKS;

    /* Step 1: ALWAYS analyze the live harmony & key of what is currently playing! */
    mtr_harmony_ctx_t h;
    mtr_analyze_harmony(proj, &h);
    proj->root_pc = h.root_pc;
    proj->scale = h.scale;

    mtr_scene_t *sc = &proj->scenes[proj->active_scene % MTR_NUM_SCENES];
    mtr_scene_t candidate;
    memcpy(&candidate, sc, sizeof(candidate));

    float c = (float)proj->chaos * 0.01f;
    /* Blend probability: low CAOS keeps ~75% of existing loop; high CAOS reimagines ~85% */
    float mut_prob = 0.22f + 0.68f * c;
    mtr_style_t st = (mtr_style_t)(proj->style % MTR_STYLE_COUNT);

    if (track_id == MTR_TRK_DRUMS) {
        build_drums_pattern(&candidate, proj->tracks[MTR_TRK_DRUMS].length, st, proj->chaos, rng);
        for (uint8_t s = 0u; s < MTR_MAX_STEPS; ++s) {
            bool anchor = ((s & 15u) == 0u || (s & 15u) == 4u || (s & 15u) == 12u);
            if (mtr_rng_unif(rng) < (anchor ? mut_prob * 0.35f : mut_prob)) {
                sc->drums[s] = candidate.drums[s];
            }
        }
        /* Guarantee kick on step 0 unless extreme chaos */
        if (proj->chaos < 85u) sc->drums[0].mask |= MTR_DRUM_BIT_KICK;
    } else if (track_id == MTR_TRK_BASS) {
        build_bass_pattern(&candidate, &h, st, proj->chaos, rng);
        for (uint8_t s = 0u; s < MTR_MAX_STEPS; ++s) {
            bool existing = (sc->bass[s].flags & 1u) != 0u;
            if (!existing || mtr_rng_unif(rng) < mut_prob) {
                sc->bass[s] = candidate.bass[s];
            } else if (mtr_rng_unif(rng) < 0.35f + 0.35f * c) {
                /* Harmonic variation of existing note: octave/5th/scale neighbor */
                int8_t shift = (mtr_rng_next(rng) & 1u) ? 7 : ((mtr_rng_next(rng) & 1u) ? 12 : -5);
                int n = (int)sc->bass[s].note + shift;
                while (n < 28) n += 12;
                while (n > 46) n -= 12;
                sc->bass[s].note = mtr_quantize_to_scale((uint8_t)n, h.root_pc, h.scale);
            }
        }
    } else if (track_id == MTR_TRK_MID) {
        build_mid_pattern(&candidate, &h, st, proj->chaos, rng);
        float mid_mut = 0.65f + 0.30f * c;
        for (uint8_t s = 0u; s < MTR_MAX_STEPS; ++s) {
            if (mtr_rng_unif(rng) < mid_mut) {
                sc->mid[s] = candidate.mid[s];
            }
        }
    } else { /* MTR_TRK_HI */
        build_hi_pattern(&candidate, &h, st, proj->chaos, rng);
        float hi_mut = 0.72f + 0.25f * c;
        for (uint8_t s = 0u; s < MTR_MAX_STEPS; ++s) {
            if (mtr_rng_unif(rng) < hi_mut) {
                sc->hi[s] = candidate.hi[s];
            } else if ((sc->hi[s].flags & 1u) && sc->hi[s].note > 0u) {
                uint8_t bar = (uint8_t)((s / 16u) & 3u);
                sc->hi[s].note = guard_anti_b9(mtr_quantize_to_scale(sc->hi[s].note, h.root_pc, h.scale),
                                               h.bar_roots[bar], h.bar_qual[bar], h.root_pc, h.scale);
            }
        }
    }
    /* Note: proj->tracks[track_id].preset and .p[0..3] are strictly UNTOUCHED! */
}

void mtr_gen_mutate_track_params(mtr_project_t *proj, uint8_t track_id, uint32_t *rng)
{
    if (!proj || !rng) return;
    track_id %= MTR_NUM_TRACKS;
    mtr_track_cfg_t *tc = &proj->tracks[track_id];

    /* Safe truncated-normal mutation around current timbre values scaled by CAOS */
    float spread = 8.0f + 0.42f * (float)proj->chaos; /* 8..50 units */
    for (uint8_t i = 0u; i < 4u; ++i) {
        int delta = (int)(mtr_rng_gauss_approx(rng) * spread);
        /* Avoid zero no-op mutation on tap */
        if (delta == 0) delta = (mtr_rng_next(rng) & 1u) ? 4 : -4;
        int nv = (int)tc->p[i] + delta;
        /* Guard musical safe bounds (never mute cutoff to 0 or blow out tune) */
        int lo = (i == 0u && track_id == MTR_TRK_DRUMS) ? 20 : 12;
        int hi = (i == 0u && track_id == MTR_TRK_DRUMS) ? 80 : 94;
        tc->p[i] = (uint8_t)(nv < lo ? lo : (nv > hi ? hi : nv));
    }
}

void mtr_gen_new_track_preset(mtr_project_t *proj, uint8_t track_id, uint32_t *rng)
{
    if (!proj || !rng) return;
    track_id %= MTR_NUM_TRACKS;
    mtr_track_cfg_t *tc = &proj->tracks[track_id];

    /* Pick a DIFFERENT preset from current one */
    uint8_t cur = tc->preset % MTR_NUM_PRESETS;
    uint8_t step = (uint8_t)(1u + (mtr_rng_next(rng) % (MTR_NUM_PRESETS - 1u)));
    uint8_t next = (uint8_t)((cur + step) % MTR_NUM_PRESETS);
    tc->preset = next;
    mtr_preset_defaults(track_id, next, tc->p);
    mtr_gen_mutate_track_params(proj, track_id, rng);
}

void mtr_gen_clear_track(mtr_project_t *proj, uint8_t track_id)
{
    if (!proj) return;
    mtr_scene_t *sc = &proj->scenes[proj->active_scene % MTR_NUM_SCENES];
    switch (track_id % MTR_NUM_TRACKS) {
    case MTR_TRK_DRUMS: memset(sc->drums, 0, sizeof(sc->drums)); break;
    case MTR_TRK_BASS:  memset(sc->bass,  0, sizeof(sc->bass));  break;
    case MTR_TRK_MID:   memset(sc->mid,   0, sizeof(sc->mid));   break;
    default:            memset(sc->hi,    0, sizeof(sc->hi));    break;
    }
}

/* ==================== AUTONOMOUS HIP-HOP DJ AUTO-MIX ARRANGER (6 GLO TAP) ==================== */

const char *mtr_autojam_phase_short(uint8_t phase)
{
    static const char *k_ph[7] = { "TRP", "DRL", "DRP", "CUT", "ROL", "808", "BRK" };
    return k_ph[phase % 7u];
}

void mtr_autojam_init(mtr_autojam_t *aj)
{
    if (!aj) return;
    memset(aj, 0, sizeof(*aj));
}

void mtr_autojam_set_active(mtr_autojam_t *aj, mtr_project_t *proj, bool on)
{
    if (!aj || !proj) return;
    proj->auto_mode = on ? 1u : 0u;
    if (on) {
        /* Preserve user's existing composition, mutes & FX as exact starting point! */
        aj->bar_count = 0u;
        aj->phase = 0u;
        for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
            aj->saved_mutes[t] = proj->tracks[t].mute;
            aj->saved_volumes[t] = proj->tracks[t].volume;
            aj->target_volumes[t] = (proj->tracks[t].volume >= 55u) ? proj->tracks[t].volume : 80u;
        }
        aj->saved_flt_mix = proj->fx.flt_mix;
        aj->saved_flt_cut = proj->fx.flt_cutoff;
        aj->saved_dly_mix = proj->fx.dly_mix;
        aj->saved_dly_fb  = proj->fx.dly_fb;
        aj->has_snapshot = true;
    } else if (aj->has_snapshot) {
        for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
            proj->tracks[t].mute = aj->saved_mutes[t];
            proj->tracks[t].volume = aj->saved_volumes[t];
        }
        proj->fx.flt_mix    = aj->saved_flt_mix;
        proj->fx.flt_cutoff = aj->saved_flt_cut;
        proj->fx.dly_mix    = aj->saved_dly_mix;
        proj->fx.dly_fb     = aj->saved_dly_fb;
        aj->has_snapshot = false;
    }
}

void mtr_autojam_on_bar(mtr_autojam_t *aj, mtr_project_t *proj, uint32_t *rng)
{
    if (!aj || !proj || !rng || !proj->auto_mode) return;
    aj->bar_count++;

    float c = (float)proj->chaos * 0.01f;
    uint32_t cycle = aj->bar_count & 15u; /* 16-bar Hip-Hop DJ phrasing cycle */

    /* Restore clean FX & mutes on phrase downbeats */
    if (cycle == 0u || cycle == 8u) {
        aj->phase = (cycle == 0u) ? 0u : 3u; /* GRV / HOK */
        for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
            proj->tracks[t].mute = 0u;
            proj->tracks[t].volume = aj->target_volumes[t];
        }
        proj->fx.flt_cutoff = aj->saved_flt_cut;
        proj->fx.flt_mix    = aj->saved_flt_mix;
        proj->fx.dly_mix    = aj->saved_dly_mix;
        proj->fx.dly_fb     = aj->saved_dly_fb;
        /* Hook entry: evolve 1 melodic/drum track harmonically scaled by CAOS */
        if (cycle == 8u && mtr_rng_unif(rng) < 0.45f + 0.50f * c) {
            uint8_t t = (uint8_t)(mtr_rng_next(rng) % MTR_NUM_TRACKS);
            mtr_gen_vary_track_pattern(proj, t, rng);
        }
    } else if (cycle == 3u) {
        /* Bar 4: Hip-Hop Pre-Phrase DJ Filter Build + Dub Echo accent */
        aj->phase = 1u; /* BLD */
        if (c > 0.15f) {
            proj->fx.flt_mix = (uint8_t)(30u + (uint8_t)(c * 40.0f));
            proj->fx.flt_cutoff = (mtr_rng_next(rng) & 1u) ? 62u : 36u;
        }
    } else if (cycle == 4u) {
        /* Bar 5: Bass Swap / Stripped Verse Pocket (drop Hi so Drums+Bass+Mid punch) */
        aj->phase = 4u; /* SWP */
        proj->fx.flt_mix = aj->saved_flt_mix;
        proj->fx.flt_cutoff = aj->saved_flt_cut;
        if (mtr_rng_unif(rng) < 0.55f + 0.30f * c) {
            proj->tracks[MTR_TRK_HI].mute = 1u;
        }
    } else if (cycle == 7u) {
        /* Bar 8: Classic 1-Bar Hip-Hop Kick/Bass Drop-Out + Post-Fader Dub Echo Throw! */
        aj->phase = 2u; /* DRP */
        proj->tracks[MTR_TRK_HI].mute = 0u;
        proj->tracks[MTR_TRK_BASS].mute = 1u;
        if (c > 0.35f) proj->tracks[MTR_TRK_DRUMS].mute = 1u;
        proj->fx.dly_mix = (uint8_t)(28u + (uint8_t)(c * 32.0f));
        proj->fx.dly_fb  = (uint8_t)(48u + (uint8_t)(c * 24.0f));
    } else if (cycle == 11u) {
        /* Bar 12: Dub Echo Throw on Mid/Hi while Drums+Bass roll */
        aj->phase = 5u; /* DUB */
        if (c > 0.20f) {
            proj->fx.dly_mix = (uint8_t)(24u + (uint8_t)(c * 34.0f));
            proj->fx.dly_fb  = (uint8_t)(42u + (uint8_t)(c * 28.0f));
        }
    } else if (cycle == 12u) {
        /* Bar 13: Clean return + CAOS-guided timbre morph */
        aj->phase = 6u; /* VAR */
        proj->fx.dly_mix = aj->saved_dly_mix;
        proj->fx.dly_fb  = aj->saved_dly_fb;
        if (c > 0.20f && mtr_rng_unif(rng) < 0.45f + 0.50f * c) {
            uint8_t t = (uint8_t)(1u + (mtr_rng_next(rng) % 3u));
            mtr_gen_mutate_track_params(proj, t, rng);
        }
    } else if (cycle == 15u) {
        /* Bar 16: Turnaround HPF rise + subtle Drum variation before next 16-bar cycle */
        aj->phase = 1u; /* BLD */
        proj->fx.flt_mix = (uint8_t)(35u + (uint8_t)(c * 42.0f));
        proj->fx.flt_cutoff = 66u;
        if (mtr_rng_unif(rng) < 0.40f + 0.50f * c) {
            mtr_gen_vary_track_pattern(proj, MTR_TRK_DRUMS, rng);
        }
    }

    /* Smoothly swell any manually lowered active channel back up to target mix volume */
    for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
        if (!proj->tracks[t].mute && proj->tracks[t].volume < aj->target_volumes[t]) {
            uint8_t next_v = (uint8_t)(proj->tracks[t].volume + 20u);
            proj->tracks[t].volume = (next_v > aj->target_volumes[t]) ? aj->target_volumes[t] : next_v;
        }
    }
}
