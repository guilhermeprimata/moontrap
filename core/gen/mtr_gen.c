/* MOONTRAP v2.1 — Authentic 6-Style Trap & UK/NY Drill Generator, Real 1/32 & Triplet Hi-Hat Rolls & 32-Bar Auto-Mix
 * Implements Primata Musicology Rules:
 * - RUL-TRP-001: Half-time snare/clap on beat 3 (step 8 -> perceived bpm/2), 1-3 hi-hat rolls per 2 bars
 *   in 1/16, 1/16T (triplet) & 1/32 using sample-accurate sub-step ratchets (accent_mask bits 6..7)!
 * - UK/NY Drill displaced snare on step 8 + step 11/14 & aggressive octave/5th 808 slides!
 * - 6 Authentic Styles: CLSC TRP (140), UK DRILL (142), MELO TRP (136), SPC MNML (132), NY DRILL (144), DARK 808 (148)
 * - 48 dark minor/Phrygian Trap progressions + Motif Memory (A -> A' -> B -> Turnaround) */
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

static const uint16_t k_scale_masks[MTR_SCALE_COUNT] = {
    0x0AD5u,
    0x0AD5u ^ (1u << 8) ^ (1u << 9),
    0x05ADu,
    0x0AB5u,
    0x05B3u,
    0x018Du,
    0x04A5u
};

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

typedef struct {
    int8_t  roots[4];
    uint8_t qual[4];
} mtr_prog_t;

/* 8 Authentic Dark Trap / Drill / Melodic Trap Progressions per style */
static const mtr_prog_t k_progs[MTR_STYLE_COUNT][8] = {
    /* 0: CLSC TRP — Atlanta dark minor vamps (i-bVI-bVII-i, i-i-bVI-V) */
    { { { 0, 0, 8, 7 }, { 0, 0, 1, 2 } },   { { 0, 8, 10, 0 }, { 0, 1, 1, 0 } },
      { { 0, 0, 8, 10 },{ 0, 0, 1, 1 } },   { { 0, 5, 8, 7 },  { 0, 0, 1, 2 } },
      { { 0, 0, 1, 0 }, { 0, 3, 1, 0 } },   { { 0, 8, 5, 7 },  { 0, 1, 0, 2 } },
      { { 0, 10, 8, 7 },{ 0, 1, 1, 2 } },   { { 0, 0, 0, 8 },  { 0, 0, 0, 1 } } },
    /* 1: UK DRILL — Sinister static minor/Phrygian bII/bVI tension */
    { { { 0, 0, 1, 0 }, { 0, 3, 1, 0 } },   { { 0, 1, 8, 7 },  { 0, 1, 1, 2 } },
      { { 0, 0, 8, 7 }, { 0, 3, 1, 2 } },   { { 0, 8, 0, 1 },  { 0, 1, 0, 1 } },
      { { 0, 0, 0, 1 }, { 0, 0, 0, 1 } },   { { 0, 5, 1, 0 },  { 0, 0, 1, 0 } },
      { { 0, 8, 7, 1 }, { 0, 1, 2, 1 } },   { { 0, 3, 1, 0 },  { 0, 1, 1, 0 } } },
    /* 2: MELO TRP — Emotional minor/Aeolian piano & bell progressions */
    { { { 0, 8, 3, 10 },{ 0, 1, 1, 1 } },   { { 0, 10, 8, 7 }, { 0, 1, 1, 2 } },
      { { 0, 5, 8, 10 },{ 0, 0, 1, 1 } },   { { 0, 8, 10, 5 }, { 0, 1, 1, 0 } },
      { { 0, 3, 8, 7 }, { 0, 1, 1, 2 } },   { { 0, 10, 5, 8 }, { 0, 1, 0, 1 } },
      { { 0, 5, 3, 10 },{ 0, 0, 1, 1 } },   { { 0, 7, 8, 10 }, { 0, 0, 1, 1 } } },
    /* 3: SPC MNML — Spacious dark minimal hypnotic pedals */
    { { { 0, 0, 0, 0 }, { 0, 3, 0, 3 } },   { { 0, 0, 10, 0 }, { 0, 3, 1, 0 } },
      { { 0, 0, 8, 0 }, { 0, 3, 1, 0 } },   { { 0, 0, 5, 0 },  { 0, 3, 0, 0 } },
      { { 0, 0, 1, 0 }, { 0, 3, 3, 0 } },   { { 0, 8, 0, 7 },  { 0, 1, 0, 3 } },
      { { 0, 5, 0, 10 },{ 0, 0, 0, 1 } },   { { 0, 0, 7, 8 },  { 0, 0, 3, 1 } } },
    /* 4: NY DRILL — Heavy Phrygian/Hijaz aggressive urban bounce */
    { { { 0, 1, 0, 1 }, { 0, 1, 0, 1 } },   { { 0, 0, 8, 1 },  { 0, 3, 1, 1 } },
      { { 0, 8, 7, 0 }, { 0, 1, 2, 0 } },   { { 0, 1, 8, 7 },  { 0, 1, 1, 2 } },
      { { 0, 0, 6, 1 }, { 0, 3, 3, 1 } },   { { 0, 5, 8, 1 },  { 0, 0, 1, 1 } },
      { { 0, 10, 8, 1 },{ 0, 1, 1, 1 } },   { { 0, 0, 1, 8 },  { 0, 0, 1, 1 } } },
    /* 5: DARK 808 — EDM/Festival Trap & heavy brass drops */
    { { { 0, 0, 8, 7 }, { 0, 0, 1, 2 } },   { { 0, 8, 10, 0 }, { 0, 1, 1, 0 } },
      { { 0, 1, 0, 8 }, { 0, 1, 0, 1 } },   { { 0, 0, 3, 1 },  { 0, 0, 1, 1 } },
      { { 0, 5, 1, 0 }, { 0, 0, 1, 0 } },   { { 0, 10, 1, 0 }, { 0, 1, 1, 0 } },
      { { 0, 0, 0, 7 }, { 0, 0, 0, 2 } },   { { 0, 8, 5, 7 },  { 0, 1, 0, 2 } } }
};

const char *mtr_note_name_pc(uint8_t pc)    { return k_note_pc[pc % 12u]; }
const char *mtr_scale_short(uint8_t scale)  { return k_scale_short[scale % MTR_SCALE_COUNT]; }
const char *mtr_style_name(uint8_t style)   { return k_style_names[style % MTR_STYLE_COUNT]; }

bool mtr_scale_contains_pc(uint8_t root_pc, uint8_t scale, uint8_t pc)
{
    uint8_t rel = (uint8_t)((pc + 12u - (root_pc % 12u)) % 12u);
    return (k_scale_masks[scale % MTR_SCALE_COUNT] & (1u << rel)) != 0u;
}

uint8_t mtr_quantize_to_scale(uint8_t midi_note, uint8_t root_pc, uint8_t scale)
{
    if (midi_note == 0u) return 0u;
    if (mtr_scale_contains_pc(root_pc, scale, (uint8_t)(midi_note % 12u))) return midi_note;
    for (int d = 1; d <= 3; ++d) {
        int up = (int)midi_note + d;
        if (up <= 115 && mtr_scale_contains_pc(root_pc, scale, (uint8_t)(up % 12))) return (uint8_t)up;
        int dn = (int)midi_note - d;
        if (dn >= 20 && mtr_scale_contains_pc(root_pc, scale, (uint8_t)(dn % 12))) return (uint8_t)dn;
    }
    return midi_note;
}

static uint8_t guard_anti_b9(uint8_t hi_note, uint8_t mid_root_pc, uint8_t mid_qual, uint8_t key_root, uint8_t scale)
{
    if (hi_note == 0u) return 0u;
    uint8_t chord_pcs[3];
    chord_pcs[0] = mid_root_pc % 12u;
    chord_pcs[1] = (uint8_t)((mid_root_pc + (mid_qual == 1u || mid_qual == 2u ? 4u : (mid_qual == 3u ? 2u : 3u))) % 12u);
    chord_pcs[2] = (uint8_t)((mid_root_pc + 7u) % 12u);
    uint8_t hpc = (uint8_t)(hi_note % 12u);
    for (int i = 0; i < 3; ++i) {
        if (((hpc + 12u - chord_pcs[i]) % 12u) == 1u) {
            uint8_t alt = mtr_quantize_to_scale((uint8_t)(hi_note + 1u), key_root, scale);
            if ((alt % 12u) != ((chord_pcs[i] + 1u) % 12u)) return alt;
            return mtr_quantize_to_scale((uint8_t)(hi_note - 1u), key_root, scale);
        }
    }
    return hi_note;
}

/* ==================== LIVE HARMONY ANALYZER ==================== */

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
    uint8_t blen = proj->tracks[MTR_TRK_BASS].length ? proj->tracks[MTR_TRK_BASS].length : 16u;
    uint8_t mlen = proj->tracks[MTR_TRK_MID].length  ? proj->tracks[MTR_TRK_MID].length  : 16u;
    uint8_t hlen = proj->tracks[MTR_TRK_HI].length   ? proj->tracks[MTR_TRK_HI].length   : 16u;

    for (uint8_t s = 0u; s < MTR_MAX_STEPS; ++s) {
        uint8_t bar = (uint8_t)((s / 16u) & 3u);
        uint32_t beat_w = ((s & 15u) == 0u) ? 4u : (((s & 3u) == 0u) ? 2u : 1u);

        const mtr_mel_step_t *bs = &sc->bass[s % blen];
        if ((bs->flags & 1u) && bs->note > 0u) {
            uint8_t pc = (uint8_t)(bs->note % 12u);
            uint32_t w = beat_w * 4u;
            pc_hist[pc] += w; bar_hist[bar][pc] += w; total_w += w;
        }
        const mtr_mel_step_t *ms = &sc->mid[s % mlen];
        if ((ms->flags & 1u) && ms->note > 0u) {
            uint8_t pc = (uint8_t)(ms->note % 12u);
            uint32_t w = beat_w * 3u;
            pc_hist[pc] += w; bar_hist[bar][pc] += w; total_w += w;
        }
        const mtr_mel_step_t *hs = &sc->hi[s % hlen];
        if ((hs->flags & 1u) && hs->note > 0u) {
            uint8_t pc = (uint8_t)(hs->note % 12u);
            uint32_t w = beat_w;
            pc_hist[pc] += w; bar_hist[bar][pc] += w; total_w += w;
        }
    }

    if (total_w == 0u) {
        out_ctx->root_pc = proj->root_pc % 12u;
        out_ctx->scale   = proj->scale % MTR_SCALE_COUNT;
        const mtr_prog_t *pr = &k_progs[proj->style % MTR_STYLE_COUNT][0];
        for (int b = 0; b < 4; ++b) {
            out_ctx->bar_roots[b] = (uint8_t)((out_ctx->root_pc + 12u + pr->roots[b]) % 12u);
            out_ctx->bar_qual[b]  = pr->qual[b];
        }
        out_ctx->confidence = 0u;
        return;
    }

    int32_t best_score = -1000000;
    uint8_t best_root  = proj->root_pc % 12u;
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
            if (sc_id < 4u) score += (int32_t)(total_w / 6u);
            if (r == (proj->root_pc % 12u) && sc_id == (proj->scale % MTR_SCALE_COUNT)) {
                score += (int32_t)(total_w / 4u);
            }
            if (score > best_score) { best_score = score; best_root = r; best_scale = sc_id; }
        }
    }

    out_ctx->root_pc = best_root;
    out_ctx->scale   = best_scale;
    out_ctx->confidence = (uint8_t)mtr_clampf((float)best_score * 25.0f / (float)(total_w + 1u), 20.0f, 100.0f);

    for (int b = 0; b < 4; ++b) {
        uint32_t max_w = 0u;
        uint8_t broot = best_root;
        for (uint8_t pc = 0u; pc < 12u; ++pc) {
            if (bar_hist[b][pc] > max_w) { max_w = bar_hist[b][pc]; broot = pc; }
        }
        if (max_w == 0u) broot = (b > 0) ? out_ctx->bar_roots[b - 1] : best_root;
        out_ctx->bar_roots[b] = broot;
        bool has_m3 = mtr_scale_contains_pc(best_root, best_scale, (uint8_t)((broot + 3u) % 12u));
        bool has_M3 = mtr_scale_contains_pc(best_root, best_scale, (uint8_t)((broot + 4u) % 12u));
        bool has_b7 = mtr_scale_contains_pc(best_root, best_scale, (uint8_t)((broot + 10u) % 12u));
        if (has_M3 && has_b7) out_ctx->bar_qual[b] = 2u;
        else if (has_M3)      out_ctx->bar_qual[b] = 1u;
        else if (has_m3)      out_ctx->bar_qual[b] = 0u;
        else                  out_ctx->bar_qual[b] = 3u;
    }
}

/* ==================== AUTHENTIC TRAP & DRILL GENERATORS ==================== */

static void build_drums_pattern(mtr_scene_t *sc, uint8_t len, mtr_style_t style, uint8_t chaos, uint32_t *rng)
{
    memset(sc->drums, 0, sizeof(sc->drums));
    float c = (float)chaos * 0.01f;
    uint8_t var = (uint8_t)(mtr_rng_next(rng) % 3u);
    bool is_drill = ((uint8_t)style == 1u || (uint8_t)style == 4u);

    /* Pick 2-3 strategic hi-hat roll positions per 2 bars (RUL-TRP-001!) */
    uint8_t roll_a = (uint8_t)(5u + (mtr_rng_next(rng) % 3u));   /* Steps 5,6,7 before beat-3 snare */
    uint8_t roll_b = (uint8_t)(13u + (mtr_rng_next(rng) % 3u));  /* Steps 13,14,15 turnaround roll */

    for (uint8_t s = 0u; s < MTR_MAX_STEPS; ++s) {
        uint8_t p   = s & 15u;
        uint8_t bar = (uint8_t)((s / 16u) & 3u);
        uint8_t mask = 0u;
        uint8_t acc  = 0u;
        uint8_t vel  = 96u;

        if (is_drill) {
            /* Authentic UK / NY Drill:
             * - Staccato 3+3+2 tresillo hi-hat bounce (0, 3, 6, 8, 11, 14)
             * - Displaced Drill snare: beat 3 on even bars (step 8) + late step 11/14 on odd bars! */
            if (p == 0u || (p == 6u && var != 2u) || (p == 10u && (bar & 1u) == 0u) || (p == 12u && (bar & 1u) == 1u)) {
                mask |= MTR_DRUM_BIT_KICK; acc |= MTR_DRUM_BIT_KICK; vel = 114u;
            }
            if ((bar & 1u) == 0u) {
                if (p == 8u) { mask |= (MTR_DRUM_BIT_SNARE | MTR_DRUM_BIT_CLAP); acc |= MTR_DRUM_BIT_SNARE; vel = 120u; }
            } else {
                if (p == 11u || (var == 1u && p == 8u)) { mask |= (MTR_DRUM_BIT_SNARE | MTR_DRUM_BIT_CLAP); acc |= MTR_DRUM_BIT_SNARE; vel = 120u; }
                if (p == 14u && var != 1u) { mask |= MTR_DRUM_BIT_RIM; vel = 94u; }
            }
            if (p == 0u || p == 3u || p == 6u || p == 8u || p == 11u || p == 14u) {
                mask |= MTR_DRUM_BIT_CH; vel = (p == 0u || p == 8u) ? 94u : 76u;
            }
            if ((p == roll_b && (bar & 1u) == 1u) || (p == 7u && bar == 3u)) {
                mask |= MTR_DRUM_BIT_CH;
                acc  |= (uint8_t)(((mtr_rng_next(rng) & 1u) ? 2u : 1u) << 6); /* 1/16T triplet or 1/32 ratchet! */
                vel   = 82u;
            }
        } else {
            /* Authentic Atlanta / Melodic / Dark 808 Half-Time Trap (RUL-TRP-001!) */
            /* Beat 3 (step 8) = Half-time Snare + Clap anchor! */
            if (p == 8u) {
                mask |= (MTR_DRUM_BIT_SNARE | MTR_DRUM_BIT_CLAP);
                acc  |= MTR_DRUM_BIT_SNARE;
                vel   = 118u;
            }
            /* Syncopated Trap Kick (E-TRAP: 0, 6, 11, 14 or 0, 10, 14) */
            if (var == 0u && (p == 0u || p == 6u || p == 11u || (p == 14u && (bar & 1u)))) {
                mask |= MTR_DRUM_BIT_KICK; acc |= MTR_DRUM_BIT_KICK;
            } else if (var == 1u && (p == 0u || p == 10u || (p == 14u && (bar & 1u)))) {
                mask |= MTR_DRUM_BIT_KICK; acc |= MTR_DRUM_BIT_KICK;
            } else if (var == 2u && (p == 0u || p == 3u || p == 10u)) {
                mask |= MTR_DRUM_BIT_KICK; acc |= MTR_DRUM_BIT_KICK;
            }

            /* 8th-note base hi-hats + tasteful 1/16, 1/16T triplet & 1/32 ratchet rolls! */
            bool is_sparse = ((uint8_t)style == 3u);
            if ((p & 1u) == 0u && (!is_sparse || mtr_rng_unif(rng) < 0.85f)) {
                mask |= MTR_DRUM_BIT_CH;
                vel = (p == 0u || p == 8u) ? 92u : 74u;
            }
            if (p == roll_a && ((bar & 1u) == 0u || c > 0.45f)) {
                mask |= MTR_DRUM_BIT_CH;
                acc  |= (1u << 6); /* 2x 1/32 rapid hi-hat roll! */
                vel   = 78u;
            }
            if (p == roll_b && ((bar & 1u) == 1u)) {
                mask |= MTR_DRUM_BIT_CH;
                acc  |= (2u << 6); /* 3x triplet hi-hat roll (R-TRAP-roll!) */
                vel   = 80u;
            }
            if ((p == 4u || p == 12u) && (bar & 1u) && mtr_rng_unif(rng) < 0.55f) {
                mask |= MTR_DRUM_BIT_OH; vel = 82u;
            }
            if ((p == 6u || p == 14u) && mtr_rng_unif(rng) < 0.35f + 0.25f * c) {
                mask |= MTR_DRUM_BIT_RIM; vel = 72u;
            }
        }

        if (c > 0.15f && (acc >> 6) == 0u) {
            int dv = (int)(mtr_rng_gauss_approx(rng) * (4.0f + 10.0f * c));
            int nv = (int)vel + dv;
            vel = (uint8_t)(nv < 46 ? 46 : (nv > 125 ? 125 : nv));
        }

        sc->drums[s].mask        = mask;
        sc->drums[s].vel         = vel;
        sc->drums[s].accent_mask = acc;
        sc->drums[s].micro       = 0; /* Trap stays razor-tight on grid (RUL-TRP-001!) */
    }

    /* Bar-4 Dramatic Trap Turnaround (snare roll or 1-beat pre-hook silence drop!) */
    uint8_t ft = (uint8_t)(mtr_rng_next(rng) % 4u);
    if (ft == 0u) {
        sc->drums[61].mask |= MTR_DRUM_BIT_SNARE; sc->drums[61].vel = 78u;
        sc->drums[62].mask |= MTR_DRUM_BIT_SNARE; sc->drums[62].vel = 96u;
        sc->drums[63].mask |= MTR_DRUM_BIT_SNARE; sc->drums[63].vel = 114u;
        sc->drums[63].accent_mask |= (1u << 6); /* 1/32 snare roll into bar 1! */
    } else if (ft == 1u) {
        /* Iconic 1-beat Trap silence gap before hook drop! */
        sc->drums[60].mask = 0u; sc->drums[61].mask = 0u; sc->drums[62].mask = 0u;
        sc->drums[63].mask = MTR_DRUM_BIT_CLAP; sc->drums[63].vel = 110u;
    } else if (ft == 2u) {
        sc->drums[62].mask |= MTR_DRUM_BIT_CH; sc->drums[62].accent_mask |= (2u << 6); sc->drums[62].vel = 84u;
        sc->drums[63].mask |= MTR_DRUM_BIT_CH; sc->drums[63].accent_mask |= (3u << 6); sc->drums[63].vel = 96u;
    } else {
        sc->drums[61].mask |= MTR_DRUM_BIT_RIM;  sc->drums[61].vel = 82u;
        sc->drums[62].mask |= MTR_DRUM_BIT_CLAP; sc->drums[62].vel = 104u;
        sc->drums[63].mask |= MTR_DRUM_BIT_OH;   sc->drums[63].vel = 92u;
    }
    (void)len;
}

static void build_bass_pattern(mtr_scene_t *sc, const mtr_harmony_ctx_t *h, mtr_style_t style, uint8_t chaos, uint32_t *rng)
{
    memset(sc->bass, 0, sizeof(sc->bass));
    float c = (float)chaos * 0.01f;
    bool is_drill = ((uint8_t)style == 1u || (uint8_t)style == 4u);

    for (uint8_t bar = 0u; bar < 4u; ++bar) {
        uint8_t broot = h->bar_roots[bar] % 12u;
        uint8_t base_midi = (uint8_t)(24u + broot);
        if (base_midi < 29u) base_midi = (uint8_t)(base_midi + 12u); /* F1..E2 tuned 808 sweet spot */

        for (uint8_t p = 0u; p < 16u; ++p) {
            uint8_t s = (uint8_t)(bar * 16u + p);
            bool kick_hit = (sc->drums[s].mask & MTR_DRUM_BIT_KICK) != 0u;
            bool place = (p == 0u) || kick_hit;
            if (is_drill && (p == 13u || p == 15u) && (bar & 1u)) place = true; /* Drill 808 slide pickup! */
            if (!place && p == 10u && mtr_rng_unif(rng) < 0.35f + 0.30f * c) place = true;
            if (!place) continue;

            int n = (int)base_midi;
            bool slide = false;
            uint8_t glen = is_drill ? 3u : 5u;

            if (is_drill && (p == 13u || p == 14u || p == 15u)) {
                /* Iconic Drill +12 octave / +7 fifth 808 glide! */
                n = (int)base_midi + ((p == 15u) ? 12 : 7);
                slide = true;
                glen = 2u;
            } else if (p >= 12u && mtr_rng_unif(rng) < 0.40f + 0.35f * c) {
                n = (int)base_midi + ((mtr_rng_next(rng) & 1u) ? 12 : 7);
                slide = true;
                glen = 3u;
            }
            uint8_t note = mtr_quantize_to_scale((uint8_t)n, h->root_pc, h->scale);
            while (note > 48u) note = (uint8_t)(note - 12u);

            sc->bass[s].note     = note;
            sc->bass[s].vel      = (uint8_t)((p == 0u) ? 118u : 104u);
            sc->bass[s].flags    = (uint8_t)(1u | (slide ? 2u : 0u) | (p == 0u ? 4u : 0u));
            sc->bass[s].gate_len = glen;
        }
    }
}

static void build_mid_pattern(mtr_scene_t *sc, const mtr_harmony_ctx_t *h, mtr_style_t style, uint8_t chaos, uint32_t *rng)
{
    memset(sc->mid, 0, sizeof(sc->mid));
    float c = (float)chaos * 0.01f;
    uint8_t arch = (uint8_t)(mtr_rng_next(rng) % 4u);

    for (uint8_t bar = 0u; bar < 4u; ++bar) {
        uint8_t broot = h->bar_roots[bar] % 12u;
        uint8_t qual  = h->bar_qual[bar];
        uint8_t root_midi = (uint8_t)(48u + broot);

        uint8_t voicing = MTR_CHORD_SUS2; /* Dark ominous Trap/Drill sus2 & minor! */
        if ((uint8_t)style == 2u) voicing = (qual == 1u) ? MTR_CHORD_MAJ7_A : MTR_CHORD_MIN7_A;
        else if ((uint8_t)style == 5u) voicing = MTR_CHORD_POWER;
        else voicing = (bar & 1u) ? MTR_CHORD_MIN7_A : MTR_CHORD_SUS2;

        for (uint8_t p = 0u; p < 16u; ++p) {
            uint8_t s = (uint8_t)(bar * 16u + p);
            bool hit = false;
            uint8_t glen = 8u;

            if ((uint8_t)style == 2u) { /* Melodic Trap broken emotional chords */
                if (arch == 0u)      { hit = (p == 0u || p == 6u || p == 12u); glen = 4u; }
                else if (arch == 1u) { hit = (p == 0u || p == 8u); glen = 7u; }
                else                 { hit = (p == 0u || p == 10u); glen = 6u; }
            } else if ((uint8_t)style == 3u) { /* Space Minimal sparse dark hits */
                hit = (p == 0u && ((bar & 1u) == 0u || arch != 0u));
                glen = 10u;
            } else { /* Classic Trap / UK & NY Drill / Dark 808 ominous stabs */
                if (arch == 0u)      { hit = (p == 0u); glen = 10u; }
                else if (arch == 1u) { hit = (p == 0u || p == 6u || (p == 12u && (bar & 1u))); glen = 3u; }
                else if (arch == 2u) { hit = (p == 0u || p == 10u); glen = 5u; }
                else                 { hit = (p == 0u || (p == 14u && bar == 3u)); glen = 6u; }
            }
            if (!hit && p == 14u && bar == 3u && mtr_rng_unif(rng) < 0.25f * c) { hit = true; glen = 2u; }
            if (!hit) continue;

            sc->mid[s].note     = root_midi;
            sc->mid[s].vel      = (uint8_t)(76u + (p == 0u ? 14u : 0u));
            sc->mid[s].flags    = (uint8_t)(1u | ((voicing & 0x0Fu) << 4));
            sc->mid[s].gate_len = glen;
        }
    }
}

static void build_hi_pattern(mtr_scene_t *sc, const mtr_harmony_ctx_t *h, mtr_style_t style, uint8_t chaos, uint32_t *rng)
{
    memset(sc->hi, 0, sizeof(sc->hi));
    float c = (float)chaos * 0.01f;
    uint8_t slen = k_scale_lens[h->scale % MTR_SCALE_COUNT];
    uint8_t contour = (uint8_t)(mtr_rng_next(rng) % 8u);
    uint8_t rhy_id  = (uint8_t)(mtr_rng_next(rng) % 10u);

    /* 8 Hypnotic Dark Bell / Flute / Piano Trap Contours (half-step Phrygian tension + sparse vocal space!) */
    static const int8_t k_contours[8][6] = {
        { 0, 1, 0, 4, 3, 0 }, /* Dark Phrygian Bell Loop */
        { 4, 3, 2, 1, 0, 1 }, /* Haunting Descending Piano */
        { 0, 2, 4, 2, 1, 0 }, /* Melodic Trap Bell Arp */
        { 0, 4, 5, 4, 2, 0 }, /* Drill Sinister Flute */
        { 2, 0, 4, 3, 0, 1 }, /* Space Minimal Pluck */
        { 0, 3, 2, 4, 3, 0 }, /* Atlanta Dark Synth Hook */
        { 4, 2, 0, 1, 2, 0 }, /* Emotional Trap Top-Line */
        { 0, 0, 1, 4, 3, 1 }  /* Festival Trap Brass Call */
    };

    /* 10 Sparse Trap Rhythmic Templates leaving vocal midrange open! */
    static const uint8_t k_rhy[10][6] = {
        { 0u, 3u,  6u, 10u, 14u, 255u }, /* Classic Dark Bell Arp */
        { 0u, 4u,  8u, 12u, 255u, 255u },/* Hypnotic Quarter-Note Bell */
        { 0u, 6u, 12u, 255u, 255u, 255u },/* Tresillo Dark Flute */
        { 2u, 6u, 10u, 14u, 255u, 255u },/* Offbeat Pluck Counter */
        { 0u, 2u,  6u, 10u, 255u, 255u },/* Drill Haunting Violin/Bell */
        { 0u, 8u, 14u, 255u, 255u, 255u },/* Ultra-Sparse Vocal Pocket */
        { 0u, 3u,  7u, 10u, 14u, 255u }, /* Syncopated Melodic Arp */
        { 4u, 10u, 14u, 255u, 255u, 255u},/* Backbeat Answer Pluck */
        { 0u, 5u, 10u, 15u, 255u, 255u },/* Dark Polymetric Bell */
        { 2u, 8u, 12u, 14u, 255u, 255u } /* Emotional Trap Piano */
    };

    int8_t root_deg = (int8_t)(mtr_rng_next(rng) % slen);
    uint8_t base_oct = 60u;

    for (uint8_t bar = 0u; bar < 4u; ++bar) {
        uint8_t broot = h->bar_roots[bar] % 12u;
        uint8_t bqual = h->bar_qual[bar];
        bool answer_bar = (bar == 1u || bar == 3u);
        int bar_shift = (bar == 2u) ? 2 : 0;

        for (uint8_t i = 0u; i < 6u; ++i) {
            uint8_t p = k_rhy[rhy_id][i];
            if (p >= 16u) break;

            float base_p = ((uint8_t)style == 3u) ? 0.48f : 0.65f;
            float prob = (i == 0u) ? 0.88f : (base_p + 0.24f * c);
            if (bar == 1u && i >= 3u) prob *= 0.70f;
            if (mtr_rng_unif(rng) > prob) continue;

            uint8_t s = (uint8_t)(bar * 16u + p);
            int idx = answer_bar ? (5 - (int)i) : (int)i;
            int d = (int)root_deg + (int)k_contours[contour][idx] + bar_shift;
            while (d < 0) d += (int)slen;
            uint8_t iv = k_scale_deg[h->scale % MTR_SCALE_COUNT][(uint8_t)(d % (int)slen)];
            uint8_t note = (uint8_t)(base_oct + ((h->root_pc + iv) % 12u));

            if (bar == 3u && i >= 2u) {
                note = (uint8_t)(base_oct + ((h->root_pc + ((mtr_rng_next(rng) & 1u) ? 0u : 7u)) % 12u));
            }
            note = guard_anti_b9(note, broot, bqual, h->root_pc, h->scale);
            while (note < 60u) note = (uint8_t)(note + 12u);
            while (note > 76u) note = (uint8_t)(note - 12u);

            sc->hi[s].note     = note;
            sc->hi[s].vel      = (uint8_t)((i == 0u) ? 98u : 78u);
            sc->hi[s].flags    = 1u;
            sc->hi[s].gate_len = (i == 0u) ? 3u : 2u;
        }
    }
}

/* ==================== PUBLIC GENERATIVE & MUTATION API ==================== */

void mtr_gen_full_beat(mtr_project_t *proj, uint32_t *rng)
{
    if (!proj || !rng) return;

    float c = (float)proj->chaos * 0.01f;
    if (c > 0.35f) proj->style = (uint8_t)(mtr_rng_next(rng) % MTR_STYLE_COUNT);
    mtr_style_t st = (mtr_style_t)(proj->style % MTR_STYLE_COUNT);

    static const uint8_t k_trap_roots[8] = { 0u, 1u, 3u, 5u, 6u, 7u, 8u, 10u }; /* C, C#, Eb, F, F#, G, Ab, Bb */
    proj->root_pc = k_trap_roots[mtr_rng_next(rng) % 8u];

    switch ((uint8_t)st) {
    case 0u: proj->scale = MTR_SCALE_AEOLIAN;  proj->bpm = (uint16_t)(136u + (mtr_rng_next(rng) % 10u)); proj->swing = 50u; break; /* CLSC TRP */
    case 1u: proj->scale = MTR_SCALE_PHRYGIAN; proj->bpm = (uint16_t)(140u + (mtr_rng_next(rng) % 6u));  proj->swing = 50u; break; /* UK DRILL */
    case 2u: proj->scale = MTR_SCALE_AEOLIAN;  proj->bpm = (uint16_t)(130u + (mtr_rng_next(rng) % 12u)); proj->swing = 50u; break; /* MELO TRP */
    case 3u: proj->scale = MTR_SCALE_PHRYGIAN; proj->bpm = (uint16_t)(128u + (mtr_rng_next(rng) % 10u)); proj->swing = 50u; break; /* SPC MNML */
    case 4u: proj->scale = MTR_SCALE_PHRYG_DOM;proj->bpm = (uint16_t)(140u + (mtr_rng_next(rng) % 7u));  proj->swing = 50u; break; /* NY DRILL */
    default: proj->scale = MTR_SCALE_PHRYGIAN; proj->bpm = (uint16_t)(144u + (mtr_rng_next(rng) % 12u)); proj->swing = 50u; break; /* DARK 808 */
    }

    mtr_harmony_ctx_t h;
    memset(&h, 0, sizeof(h));
    h.root_pc = proj->root_pc;
    h.scale   = proj->scale;
    const mtr_prog_t *pr = &k_progs[st][mtr_rng_next(rng) % 8u];
    for (int b = 0; b < 4; ++b) {
        h.bar_roots[b] = (uint8_t)((h.root_pc + 12u + pr->roots[b]) % 12u);
        h.bar_qual[b]  = pr->qual[b];
    }

    static const uint8_t k_style_presets[MTR_STYLE_COUNT][4] = {
        { MTR_KIT_CIRCUIT_808,  MTR_BASS_SUB_808_GLIDE, MTR_MID_DUSTY_PLUCK, MTR_HI_DARK_BELL    }, /* CLSC TRP */
        { MTR_KIT_BOOMBAP_12B,  MTR_BASS_SUB_808_GLIDE, MTR_MID_FAT_SAW,     MTR_HI_TAPE_FLUTE   }, /* UK DRILL */
        { MTR_KIT_LOFI_ROOM,    MTR_BASS_PURE_SUB,      MTR_MID_FM_EPIANO,   MTR_HI_GLASS_PLUCK  }, /* MELO TRP */
        { MTR_KIT_JAZZ_BRUSH,   MTR_BASS_DUB_ROUND,     MTR_MID_DUB_ORGAN,   MTR_HI_DREAM_PAD    }, /* SPC MNML */
        { MTR_KIT_WESTCOAST_94, MTR_BASS_REESE_PWM,     MTR_MID_WEST_BRASS,  MTR_HI_DARK_BELL    }, /* NY DRILL */
        { MTR_KIT_RAGGA_DUB,    MTR_BASS_FAT_SAW,       MTR_MID_WEST_BRASS,  MTR_HI_RAGGA_STAB   }  /* DARK 808 */
    };
    for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
        uint8_t bank_off = (uint8_t)((mtr_rng_next(rng) % 3u) * 6u);
        uint8_t p_id = (uint8_t)((k_style_presets[st][t] + bank_off) % MTR_NUM_PRESETS);
        if (c > 0.48f && mtr_rng_unif(rng) < (c - 0.28f)) {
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

    mtr_harmony_ctx_t h;
    mtr_analyze_harmony(proj, &h);
    proj->root_pc = h.root_pc;
    proj->scale   = h.scale;

    mtr_scene_t *sc = &proj->scenes[proj->active_scene % MTR_NUM_SCENES];
    mtr_scene_t candidate;
    memcpy(&candidate, sc, sizeof(candidate));

    float c = (float)proj->chaos * 0.01f;
    float mut_prob = 0.30f + 0.58f * c;
    mtr_style_t st = (mtr_style_t)(proj->style % MTR_STYLE_COUNT);

    if (track_id == MTR_TRK_DRUMS) {
        build_drums_pattern(&candidate, proj->tracks[MTR_TRK_DRUMS].length, st, proj->chaos, rng);
        for (uint8_t s = 0u; s < MTR_MAX_STEPS; ++s) {
            bool anchor = ((s & 15u) == 0u || (s & 15u) == 8u);
            if (mtr_rng_unif(rng) < (anchor ? 0.15f : mut_prob)) sc->drums[s] = candidate.drums[s];
        }
        if (proj->chaos < 85u) sc->drums[0].mask |= MTR_DRUM_BIT_KICK;
    } else if (track_id == MTR_TRK_BASS) {
        build_bass_pattern(&candidate, &h, st, proj->chaos, rng);
        for (uint8_t s = 0u; s < MTR_MAX_STEPS; ++s) {
            if (mtr_rng_unif(rng) < mut_prob) sc->bass[s] = candidate.bass[s];
        }
    } else if (track_id == MTR_TRK_MID) {
        build_mid_pattern(&candidate, &h, st, proj->chaos, rng);
        for (uint8_t s = 0u; s < MTR_MAX_STEPS; ++s) {
            if (mtr_rng_unif(rng) < 0.65f + 0.30f * c) sc->mid[s] = candidate.mid[s];
        }
    } else {
        build_hi_pattern(&candidate, &h, st, proj->chaos, rng);
        for (uint8_t s = 0u; s < MTR_MAX_STEPS; ++s) {
            if (mtr_rng_unif(rng) < 0.72f + 0.25f * c) sc->hi[s] = candidate.hi[s];
        }
    }
}

void mtr_gen_mutate_track_params(mtr_project_t *proj, uint8_t track_id, uint32_t *rng)
{
    if (!proj || !rng) return;
    track_id %= MTR_NUM_TRACKS;
    mtr_track_cfg_t *tc = &proj->tracks[track_id];

    float spread = 8.0f + 0.42f * (float)proj->chaos;
    for (uint8_t i = 0u; i < 4u; ++i) {
        int delta = (int)(mtr_rng_gauss_approx(rng) * spread);
        if (delta == 0) delta = (mtr_rng_next(rng) & 1u) ? 4 : -4;
        int nv = (int)tc->p[i] + delta;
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

    uint8_t cur  = tc->preset % MTR_NUM_PRESETS;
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

/* ==================== 32-BAR / 4-ARCHETYPE TRAP & DRILL AUTO-MIX ==================== */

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
        aj->bar_count = 0u;
        aj->phase     = 0u;
        for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
            aj->saved_mutes[t]    = proj->tracks[t].mute;
            aj->saved_volumes[t]  = proj->tracks[t].volume;
            aj->target_volumes[t] = (proj->tracks[t].volume >= 55u) ? proj->tracks[t].volume : 82u;
        }
        aj->saved_flt_mix = proj->fx.flt_mix;
        aj->saved_flt_cut = proj->fx.flt_cutoff;
        aj->saved_dly_mix = proj->fx.dly_mix;
        aj->saved_dly_fb  = proj->fx.dly_fb;
        aj->has_snapshot  = true;
    } else if (aj->has_snapshot) {
        for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
            proj->tracks[t].mute   = aj->saved_mutes[t];
            proj->tracks[t].volume = aj->saved_volumes[t];
        }
        proj->fx.flt_mix    = aj->saved_flt_mix;
        proj->fx.flt_cutoff = aj->saved_flt_cut;
        proj->fx.dly_mix    = aj->saved_dly_mix;
        proj->fx.dly_fb     = aj->saved_dly_fb;
        aj->has_snapshot    = false;
    }
}

void mtr_autojam_on_bar(mtr_autojam_t *aj, mtr_project_t *proj, uint32_t *rng)
{
    if (!aj || !proj || !rng || !proj->auto_mode) return;
    aj->bar_count++;

    float c = (float)proj->chaos * 0.01f;
    uint32_t cycle = aj->bar_count & 15u;
    uint32_t arch  = (aj->bar_count >> 4) & 3u;

    if (cycle == 0u || cycle == 8u) {
        /* Bar 1 & Bar 9: Heavy 808 Hook Drop */
        aj->phase = (cycle == 0u) ? 5u : 2u; /* 808 / DRP */
        for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
            proj->tracks[t].mute = 0u;
            if (proj->tracks[t].volume < aj->target_volumes[t]) proj->tracks[t].volume = aj->target_volumes[t];
        }
        proj->fx.flt_mix    = aj->saved_flt_mix;
        proj->fx.flt_cutoff = aj->saved_flt_cut;
        proj->fx.dly_mix    = aj->saved_dly_mix;
        proj->fx.dly_fb     = aj->saved_dly_fb;
        if (cycle == 8u && mtr_rng_unif(rng) < 0.48f + 0.45f * c) {
            uint8_t t = (uint8_t)(mtr_rng_next(rng) % MTR_NUM_TRACKS);
            mtr_gen_vary_track_pattern(proj, t, rng);
        }
    } else if (cycle == 4u) {
        /* Bar 5: Sparse Trap Verse Pocket (drop Hi bells so Drums + 808 carry flow!) */
        aj->phase = 0u; /* TRP */
        proj->tracks[MTR_TRK_HI].mute = 1u;
        if (arch == 1u) proj->tracks[MTR_TRK_MID].volume = (uint8_t)(aj->target_volumes[MTR_TRK_MID] / 2u);
    } else if (cycle == 7u) {
        /* Bar 8: Pre-Hook 808 Drop-Out + Underwater LPF Dive (iconic Trap/Drill transition!) */
        aj->phase = 3u; /* CUT */
        proj->tracks[MTR_TRK_HI].mute   = 0u;
        proj->tracks[MTR_TRK_BASS].mute = 1u;
        if (arch == 2u) proj->tracks[MTR_TRK_DRUMS].mute = 1u;
        proj->fx.flt_mix    = (uint8_t)(48u + (uint8_t)(c * 36.0f));
        proj->fx.flt_cutoff = (arch & 1u) ? 26u : 68u; /* Underwater LPF or HPF cut */
        proj->fx.dly_mix    = (uint8_t)(26u + (uint8_t)(c * 28.0f));
    } else if (cycle == 12u) {
        /* Bar 13: Dark Timbre Morph / Drill Variation */
        aj->phase = 1u; /* DRL */
        proj->fx.dly_mix = aj->saved_dly_mix;
        proj->fx.dly_fb  = aj->saved_dly_fb;
        if (c > 0.20f && mtr_rng_unif(rng) < 0.48f + 0.45f * c) {
            uint8_t t = (uint8_t)(1u + (mtr_rng_next(rng) % 3u));
            mtr_gen_mutate_track_params(proj, t, rng);
        }
    } else if (cycle == 15u) {
        /* Bar 16: Pre-Cycle Tension Cut + Roll Variation */
        aj->phase = 4u; /* ROL */
        proj->tracks[MTR_TRK_BASS].mute = 1u;
        proj->fx.flt_mix    = (uint8_t)(38u + (uint8_t)(c * 38.0f));
        proj->fx.flt_cutoff = 64u;
        if (mtr_rng_unif(rng) < 0.50f + 0.40f * c) mtr_gen_vary_track_pattern(proj, MTR_TRK_DRUMS, rng);
    }

    for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
        if (!proj->tracks[t].mute && proj->tracks[t].volume < aj->target_volumes[t]) {
            uint8_t next_v = (uint8_t)(proj->tracks[t].volume + 20u);
            proj->tracks[t].volume = (next_v > aj->target_volumes[t]) ? aj->target_volumes[t] : next_v;
        }
    }
}
