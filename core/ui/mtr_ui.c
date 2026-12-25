/* MOONTRAP 240x240 RGB565 UI — West Coast 90s x Vaporwave x Classic Desktop 3.1
 * ATEK303-inspired instant controls, Circular Hold Ring confirmation, Live 4-Track Mixer,
 * MAIN (BPM/SWING/STEPS/CHAOS), 5-Page Global FX w/ Auto-Bypass FX Mixer, & Bandana Boombox Mascot! */
#include "mtr/ui.h"
#include <stdio.h>
#include <string.h>

/* ==================== WEST COAST 90s x VAPORWAVE x CLASSIC 3.1 PALETTE ==================== */
#define C_BG        0x0802u /* Deep vaporwave twilight indigo */
#define C_WIN_BODY  0x1004u /* Dark retro midnight slate (high readability!) */
#define C_WIN_31    0xC638u /* Authentic classic desktop silver-chrome */
#define C_WIN_TITLE 0x500Fu /* Deep classic teal titlebar */
#define C_WIN_MAG   0x780Fu /* Vaporwave magenta-plum titlebar */
#define C_WIN_NAVY  0x380Au /* Classic royal navy titlebar */
#define C_DARK      0x0822u /* Deep recessed meter background */
#define C_CYAN      0x3FE6u /* Electric neon cyan */
#define C_MAG       0xB01Fu /* Vaporwave hot magenta */
#define C_GOLD      0x3FE6u /* West Coast sunset gold */
#define C_SUNSET    0x901Fu /* Warm California coral-orange */
#define C_MINT      0x3FE6u /* Active mint green */
#define C_RED       0xF808u /* REC / Mute / Bandana crimson */
#define C_WHITE     0xFFFFu /* Crisp white */
#define C_MUTED     0x8432u /* Soft lavender-gray */
#define C_TRANS     0x0001u /* Transparent text bg sentinel */

/* All 27 keys (F3=0 .. G5=26) are 100% dedicated to Live CHOP Performance Remix!
 * 16 white keys = Beat-Repeat, 3/16, Triplets, Reverse, Half-Time, Tape Stop, Freeze, Gate, Pitch
 * 11 black keys = DJ LPF, DJ HPF, Radio BPF, Dub Throw, 12-Bit Crush, Ring Mod, Overdrive, Slip Cut, Riser, Rnd Chop, Wash */

static const uint16_t k_trk_col[MTR_NUM_TRACKS] = {
    C_SUNSET, /* 1:DRUMS */
    C_MAG,    /* 2:BASS */
    C_CYAN,   /* 3:MID */
    C_GOLD    /* 4:HI */
};

static const char *k_fx_names[5] = {
    "FILTER", "SATURAT", "DELAY", "REVERB", "FX MIX"
};
static const char *k_sat_modes[3] = { "TAPE", "12-B", "TUBE" };
static const char *k_dly_divs[5]  = { "1/16", "1/8 ", "3/16", "1/4 ", "1/8D" };

/* ==================== BANDANA BOOMBOX BUDDY MASCOT (WEST COAST 90s) ==================== */
static void draw_bandana_mascot(mtr_gfx_t *g, uint16_t x, uint16_t y, uint16_t frame,
                                float kick_pk, float hi_pk, bool auto_on, bool playing, bool large)
{
    uint16_t w = large ? 66u : 44u;
    uint16_t h = large ? 48u : 34u;
    mtr_gfx_fill_rect(g, x, y, w, h, C_BG);
    int bob = (kick_pk > 0.25f) ? -2 : ((playing && ((frame >> 2) & 1u)) ? -1 : 0);
    int cx = (int)x + (int)(w / 2u);
    int cy = (int)y + (large ? 22 : 16) + bob;
    int r  = large ? 15 : 10;

    /* Dark Trap Hoodie Silhouette with Purple Rim Lighting! */
    mtr_gfx_fill_rect(g, (uint16_t)(cx - r - 3), (uint16_t)(cy - r - 2), (uint16_t)((r + 3) * 2), (uint16_t)(r * 2 + 12), C_WIN_TITLE);
    mtr_gfx_draw_rect(g, (uint16_t)(cx - r - 3), (uint16_t)(cy - r - 2), (uint16_t)((r + 3) * 2), (uint16_t)(r * 2 + 12), C_MAG);
    /* Deep shadow inside hood */
    mtr_gfx_fill_rect(g, (uint16_t)(cx - r + 2), (uint16_t)(cy - r + 3), (uint16_t)((r - 2) * 2), (uint16_t)(r * 2 - 4), C_DARK);

    /* Glowing Toxic-Green Trap Eyes! */
    uint16_t eye_c = (kick_pk > 0.30f || auto_on) ? C_WHITE : C_CYAN;
    mtr_gfx_fill_rect(g, (uint16_t)(cx - 7), (uint16_t)(cy - 2), 5u, 3u, eye_c);
    mtr_gfx_fill_rect(g, (uint16_t)(cx + 3), (uint16_t)(cy - 2), 5u, 3u, eye_c);

    /* Iced-Out Glowing Neon Chain on Hoodie Chest! */
    int chy = cy + r + 1;
    uint16_t ch_c = ((frame >> 1) & 1u) ? C_CYAN : C_WHITE;
    mtr_gfx_fill_rect(g, (uint16_t)(cx - 9), (uint16_t)chy, 3u, 3u, ch_c);
    mtr_gfx_fill_rect(g, (uint16_t)(cx - 5), (uint16_t)(chy + 2), 3u, 3u, C_CYAN);
    mtr_gfx_fill_rect(g, (uint16_t)(cx - 1), (uint16_t)(chy + 3), 4u, 4u, (hi_pk > 0.15f) ? C_WHITE : C_MAG);
    mtr_gfx_fill_rect(g, (uint16_t)(cx + 4), (uint16_t)(chy + 2), 3u, 3u, C_CYAN);
    mtr_gfx_fill_rect(g, (uint16_t)(cx + 8), (uint16_t)chy, 3u, 3u, ch_c);
}

static void set_toast(mtr_ui_t *ui, const char *msg)
{
    if (!ui || !msg) return;
    snprintf(ui->toast, sizeof(ui->toast), "%s", msg);
    ui->toast_ms = 1400u;
    ui->needs_full_redraw = true;
}

static bool wake_if_splash_or_saver(mtr_ui_t *ui)
{
    ui->idle_ms = 0u;
    if (ui->page == MTR_PAGE_SPLASH) {
        ui->page = MTR_PAGE_MIXER;
        ui->needs_full_redraw = true;
        return true;
    }
    if (ui->page == MTR_PAGE_SCREENSAVER) {
        ui->page = (ui->prev_page < MTR_PAGE_SCREENSAVER) ? ui->prev_page : MTR_PAGE_MIXER;
        ui->needs_full_redraw = true;
        return true;
    }
    return false;
}

static uint8_t current_play_step(const mtr_engine_t *eng, uint8_t trk)
{
    if (!eng->seq.playing) return 255u;
    uint8_t len = eng->project.tracks[trk].length;
    if (len < 4u || len > MTR_MAX_STEPS) len = 16u;
    return (uint8_t)((eng->seq.step_idx[trk] + len - 1u) % len);
}

void mtr_ui_init(mtr_ui_t *ui, uint16_t *fb)
{
    if (!ui) return;
    memset(ui, 0, sizeof(*ui));
    mtr_gfx_init(&ui->gfx, fb);
    ui->page = MTR_PAGE_SPLASH;
    ui->prev_page = MTR_PAGE_MIXER;
    ui->selected_track = MTR_TRK_DRUMS;
    ui->octave_shift = 1u;
    ui->needs_full_redraw = true;
    ui->last_play_step = 255u;
    ui->chop_white = 255u;
    ui->chop_black = 255u;
}

/* ==================== HOLD ACTION EXECUTION (CIRCULAR RING) ==================== */

static void execute_hold_action(mtr_ui_t *ui, mtr_engine_t *eng, mtr_hold_action_t act)
{
    switch (act) {
    case MTR_HOLD_CHOP_ALL_100:
        for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
            eng->project.tracks[t].chop_mix = 100u;
        }
        eng->dirty_gen++;
        ui->page = MTR_PAGE_CHOP;
        set_toast(ui, "ALL CHOP MIX: 100%!");
        break;
    case MTR_HOLD_NEW_FULL_BEAT:
        mtr_gen_full_beat(&eng->project, &eng->rng);
        mtr_analyze_harmony(&eng->project, &eng->harmony);
        mtr_engine_sync_params(eng);
        eng->dirty_gen++;
        set_toast(ui, "NEW FULL BEAT!");
        break;
    case MTR_HOLD_NEW_PRESET_T1:
    case MTR_HOLD_NEW_PRESET_T2:
    case MTR_HOLD_NEW_PRESET_T3:
    case MTR_HOLD_NEW_PRESET_T4: {
        uint8_t t = (uint8_t)(act - MTR_HOLD_NEW_PRESET_T1);
        ui->selected_track = t;
        mtr_gen_new_track_preset(&eng->project, t, &eng->rng);
        eng->dirty_gen++;
        char buf[28];
        snprintf(buf, sizeof(buf), "T%u:%s", (unsigned)(t + 1u),
                 mtr_preset_name(t, eng->project.tracks[t].preset));
        set_toast(ui, buf);
        break;
    }
    case MTR_HOLD_OPEN_MAIN:
        ui->page = MTR_PAGE_MAIN;
        ui->needs_full_redraw = true;
        break;
    case MTR_HOLD_SAVE_FLASH:
        ui->manual_save_req = true;
        set_toast(ui, "SAVING FLASH...");
        break;
    default:
        break;
    }
}

void mtr_ui_service(mtr_ui_t *ui, mtr_engine_t *eng, uint32_t dt_ms)
{
    if (!ui || !eng) return;

    if (ui->toast_ms > 0u) {
        if (dt_ms >= ui->toast_ms) {
            ui->toast_ms = 0u;
            ui->toast[0] = '\0';
            ui->needs_full_redraw = true;
        } else {
            ui->toast_ms = (uint16_t)(ui->toast_ms - dt_ms);
        }
    }

    /* Animation tick (~10 fps for smooth lightweight mascots & splash) */
    ui->anim_ms += dt_ms;
    if (ui->anim_ms >= 100u) {
        ui->anim_ms = 0u;
        ui->anim_frame++;
        ui->anim_dirty = true;
    }

    /* Idle 20s screensaver */
    if (ui->page != MTR_PAGE_SPLASH && ui->page != MTR_PAGE_SCREENSAVER && ui->active_hold == MTR_HOLD_NONE) {
        ui->idle_ms += dt_ms;
        if (ui->idle_ms >= 20000u) {
            ui->prev_page = ui->page;
            ui->page = MTR_PAGE_SCREENSAVER;
            ui->needs_full_redraw = true;
        }
    }

    /* Button hold progress tracking -> drives ATEK303-inspired circular confirmation ring */
    mtr_hold_action_t cur_act = MTR_HOLD_NONE;
    uint16_t cur_ms = 0u;
    uint16_t threshold_ms = 850u;

    for (uint16_t b = 0u; b < MTR_BTN_COUNT; ++b) {
        if (!ui->btn_down[b] || ui->btn_hold_fired[b]) continue;
        ui->btn_hold_ms[b] = (uint16_t)((ui->btn_hold_ms[b] + dt_ms > 5000u) ? 5000u : (ui->btn_hold_ms[b] + dt_ms));

        mtr_hold_action_t act = MTR_HOLD_NONE;
        uint16_t thr = 850u;
        switch (b) {
        case MTR_BTN_REC:       act = MTR_HOLD_CHOP_ALL_100;  thr = 800u; break;
        case MTR_BTN_GLO:       act = MTR_HOLD_NEW_FULL_BEAT; thr = 900u; break;
        case MTR_BTN_HOME:      act = MTR_HOLD_OPEN_MAIN;     thr = 450u; break;
        case MTR_BTN_SAVE:      act = MTR_HOLD_NEW_PRESET_T1; thr = 750u; break;
        case MTR_BTN_ARP:       act = MTR_HOLD_NEW_PRESET_T2; thr = 750u; break;
        case MTR_BTN_SEQ:       act = MTR_HOLD_NEW_PRESET_T3; thr = 750u; break;
        case MTR_BTN_PLAY:      act = MTR_HOLD_NEW_PRESET_T4; thr = 750u; break;
        case MTR_BTN_OCT_MINUS: act = MTR_HOLD_SAVE_FLASH;    thr = 700u; break;
        default: break;
        }

        if (act != MTR_HOLD_NONE && ui->btn_hold_ms[b] >= 180u) {
            cur_act = act;
            cur_ms = ui->btn_hold_ms[b];
            threshold_ms = thr;
            if (cur_ms >= thr) {
                ui->btn_hold_fired[b] = true;
                ui->active_hold = MTR_HOLD_NONE;
                ui->hold_pct = 0u;
                ui->hold_overlay_visible = false;
                execute_hold_action(ui, eng, act);
                ui->needs_full_redraw = true;
                return;
            }
        }
    }

    if (cur_act != MTR_HOLD_NONE) {
        uint8_t pct = (uint8_t)(((uint32_t)(cur_ms - 180u) * 100u) / (uint32_t)(threshold_ms - 180u));
        if (pct > 100u) pct = 100u;
        ui->active_hold = cur_act;
        ui->hold_pct = pct;
        ui->hold_overlay_visible = true;
        ui->anim_dirty = true;
    } else if (ui->hold_overlay_visible) {
        ui->active_hold = MTR_HOLD_NONE;
        ui->hold_pct = 0u;
        ui->hold_overlay_visible = false;
        ui->needs_full_redraw = true;
    }
}

/* ==================== BUTTON HANDLER (1..12 + OCT-/OCT+) ==================== */

void mtr_ui_on_button(mtr_ui_t *ui, mtr_engine_t *eng, uint16_t btn_id, bool pressed)
{
    if (!ui || !eng || btn_id >= MTR_BTN_COUNT) return;
    if (pressed && wake_if_splash_or_saver(ui)) {
        /* Still allow OCT+ to start playback right out of splash! */
        if (btn_id != MTR_BTN_OCT_PLUS) return;
    }
    ui->idle_ms = 0u;

    if (pressed) {
        ui->btn_down[btn_id] = true;
        ui->btn_hold_ms[btn_id] = 0u;
        ui->btn_hold_fired[btn_id] = false;

        /* Instant-response buttons (no hold conflict) */
        switch (btn_id) {
        case MTR_BTN_OCT_PLUS: /* Transport PLAY / STOP */
            (void)mtr_engine_post_play_toggle(eng);
            ui->needs_full_redraw = true;
            break;

        case MTR_BTN_FX: /* 1 FX: Open Global FX (cycle 1/5..5/5 if already on FX) */
            if (ui->page == MTR_PAGE_FX) {
                ui->fx_subpage = (uint8_t)((ui->fx_subpage + 1u) % 5u);
            } else {
                ui->page = MTR_PAGE_FX;
            }
            ui->needs_full_redraw = true;
            break;

        case MTR_BTN_SEL: /* 2 SEL: Pattern variation Track 1 (Drums) — melody/rhythm only */
        case MTR_BTN_ENV: /* 3 ENV: Pattern variation Track 2 (Bass) */
        case MTR_BTN_LFO: /* 4 LFO: Pattern variation Track 3 (Mid) */
        case MTR_BTN_EDIT: { /* 5 EDIT: Pattern variation Track 4 (Hi) */
            uint8_t t = (uint8_t)(btn_id - MTR_BTN_SEL);
            ui->selected_track = t;
            mtr_gen_vary_track_pattern(&eng->project, t, &eng->rng);
            mtr_analyze_harmony(&eng->project, &eng->harmony);
            eng->dirty_gen++;
            char buf[28];
            snprintf(buf, sizeof(buf), "VARY %s (%s %s)",
                     mtr_track_short(t),
                     mtr_note_name_pc(eng->harmony.root_pc),
                     mtr_scale_short(eng->harmony.scale));
            set_toast(ui, buf);
            break;
        }
        default:
            /* Buttons with both Tap and Hold execute Tap on release if Hold did not fire */
            break;
        }
        return;
    }

    /* Button RELEASE: execute quick-tap action if button was actually pressed & long-hold did not fire */
    if (!ui->btn_down[btn_id]) return;
    bool fired = ui->btn_hold_fired[btn_id];
    ui->btn_down[btn_id] = false;
    ui->btn_hold_ms[btn_id] = 0u;
    ui->btn_hold_fired[btn_id] = false;
    if (fired) return;

    switch (btn_id) {
    case MTR_BTN_HOME: /* 7 HOME quick tap -> LIVE MIXER */
        if (ui->page == MTR_PAGE_MIXER) {
            ui->page = MTR_PAGE_TRACK;
        } else {
            ui->page = MTR_PAGE_MIXER;
        }
        ui->needs_full_redraw = true;
        break;

    case MTR_BTN_GLO: { /* 6 GLO quick tap -> Toggle Auto-Jam (starts from existing beat!) */
        bool next = (eng->project.auto_mode == 0u);
        mtr_autojam_set_active(&eng->seq.autojam, &eng->project, next);
        set_toast(ui, next ? "AUTO-MIX ON (TAP GLO:OFF)" : "AUTO-MIX: OFF");
        break;
    }

    case MTR_BTN_REC: /* 12 REC quick tap -> Open CHOP EFFECTS 4-track Mix screen */
        ui->page = (ui->page == MTR_PAGE_CHOP) ? MTR_PAGE_MIXER : MTR_PAGE_CHOP;
        ui->needs_full_redraw = true;
        break;

    case MTR_BTN_SAVE: /* 8 SAVE quick tap -> Toggle Mute Track 1 */
    case MTR_BTN_ARP:  /* 9 ARP quick tap  -> Toggle Mute Track 2 */
    case MTR_BTN_SEQ:  /* 10 SEQ quick tap -> Toggle Mute Track 3 */
    case MTR_BTN_PLAY: { /* 11 PLAY quick tap -> Toggle Mute Track 4 */
        uint8_t t = (uint8_t)(btn_id - MTR_BTN_SAVE);
        eng->project.tracks[t].mute ^= 1u;
        eng->dirty_gen++;
        ui->needs_full_redraw = true;
        char buf[28];
        snprintf(buf, sizeof(buf), "%s %s",
                 eng->project.tracks[t].mute ? "MUTE" : "UNMUTE",
                 mtr_track_short(t));
        set_toast(ui, buf);
        break;
    }

    case MTR_BTN_OCT_MINUS: { /* OCT- quick tap -> Toggle TRACK view or cycle step page */
        if (ui->page != MTR_PAGE_TRACK) {
            ui->page = MTR_PAGE_TRACK;
        } else {
            uint8_t len = eng->project.tracks[ui->selected_track].length;
            uint8_t pages = (uint8_t)((len + 15u) / 16u);
            if (pages < 1u) pages = 1u;
            ui->step_page = (uint8_t)((ui->step_page + 1u) % pages);
        }
        ui->needs_full_redraw = true;
        break;
    }

    default:
        break;
    }
}

/* ==================== 27-KEY LIVE CHOP PERFORMANCE REMIX HANDLER ==================== */

void mtr_ui_on_key(mtr_ui_t *ui, mtr_engine_t *eng, uint16_t key_id, bool pressed)
{
    if (!ui || !eng || key_id >= 27u) return;
    if (pressed && wake_if_splash_or_saver(ui)) return;
    ui->idle_ms = 0u;

    if (pressed) ui->chop_key_mask |= (1u << key_id);
    else         ui->chop_key_mask &= ~(1u << key_id);

    int8_t wi = mtr_key_to_white_idx(key_id);
    int8_t bi = mtr_key_to_black_idx(key_id);

    if (pressed) {
        if (wi >= 0) ui->chop_white = (uint8_t)wi;
        if (bi >= 0) ui->chop_black = (uint8_t)bi;
    } else {
        /* If released key was the active one, fall back to any other held key of that row */
        if (wi >= 0 && ui->chop_white == (uint8_t)wi) {
            ui->chop_white = 255u;
            for (uint16_t k = 0u; k < 27u; ++k) {
                if ((ui->chop_key_mask & (1u << k)) && mtr_key_to_white_idx(k) >= 0) {
                    ui->chop_white = (uint8_t)mtr_key_to_white_idx(k);
                }
            }
        }
        if (bi >= 0 && ui->chop_black == (uint8_t)bi) {
            ui->chop_black = 255u;
            for (uint16_t k = 0u; k < 27u; ++k) {
                if ((ui->chop_key_mask & (1u << k)) && mtr_key_to_black_idx(k) >= 0) {
                    ui->chop_black = (uint8_t)mtr_key_to_black_idx(k);
                }
            }
        }
    }

    (void)mtr_engine_post_chop_keys(eng, ui->chop_key_mask, ui->chop_white, ui->chop_black);
    ui->needs_full_redraw = true;
}

/* ==================== 7 ENCODERS HANDLER (K1..K4, ALG, PRESETS, SELECT) ==================== */

static uint8_t clamp_u8(int v, int lo, int hi)
{
    if (v < lo) return (uint8_t)lo;
    if (v > hi) return (uint8_t)hi;
    return (uint8_t)v;
}

void mtr_ui_on_encoder(mtr_ui_t *ui, mtr_engine_t *eng, uint16_t enc_id, int16_t delta)
{
    if (!ui || !eng || delta == 0) return;
    if (wake_if_splash_or_saver(ui)) return;
    ui->idle_ms = 0u;

    uint8_t trk = ui->selected_track % MTR_NUM_TRACKS;
    int dir = (delta > 0) ? 1 : -1;
    int step4 = delta * 4; /* Generous FM-1 encoder sensitivity (never requires multiple full turns!) */

    /* SELECT encoder (enc 6): switches FX subpages 1/5..5/5 on FX page, or active track/page elsewhere */
    if (enc_id == MTR_ENC_SELECT) {
        if (ui->page == MTR_PAGE_FX) {
            int np = ((int)ui->fx_subpage + dir + 5) % 5;
            ui->fx_subpage = (uint8_t)np;
        } else {
            int nt = ((int)ui->selected_track + dir + (int)MTR_NUM_TRACKS) % (int)MTR_NUM_TRACKS;
            ui->selected_track = (uint8_t)nt;
        }
        ui->needs_full_redraw = true;
        return;
    }

    /* PRESETS encoder (enc 5): SOLO toggle on MIXER, or browse 6 curated presets elsewhere */
    if (enc_id == MTR_ENC_PRESETS) {
        if (ui->page == MTR_PAGE_MIXER) {
            eng->project.tracks[trk].solo = (delta > 0) ? 1u : 0u;
        } else {
            mtr_track_cfg_t *tc = &eng->project.tracks[trk];
            int np = ((int)tc->preset + dir + (int)MTR_NUM_PRESETS) % (int)MTR_NUM_PRESETS;
            tc->preset = (uint8_t)np;
            mtr_preset_defaults(trk, tc->preset, tc->p);
        }
        eng->dirty_gen++;
        ui->needs_full_redraw = true;
        return;
    }

    /* ALGORITHM encoder (enc 4): MUTE toggle on MIXER, or cycle Hip-Hop style elsewhere */
    if (enc_id == MTR_ENC_ALGORITHM) {
        if (ui->page == MTR_PAGE_MIXER) {
            eng->project.tracks[trk].mute = (delta > 0) ? 1u : 0u;
        } else {
            int ns = ((int)eng->project.style + dir + (int)MTR_STYLE_COUNT) % (int)MTR_STYLE_COUNT;
            eng->project.style = (uint8_t)ns;
        }
        ui->needs_full_redraw = true;
        return;
    }

    /* Main 4 Knobs K1..K4 (context-sensitive per page) */
    if (enc_id >= 4u) return;

    if (ui->page == MTR_PAGE_CHOP) {
        /* CHOP EFFECTS Mixer: K1..K4 = CHOP MIX (0..100%) of Tracks 1..4! */
        mtr_track_cfg_t *tc = &eng->project.tracks[enc_id];
        tc->chop_mix = clamp_u8((int)tc->chop_mix + step4, 0, 100);
        eng->dirty_gen++;
        ui->needs_full_redraw = true;
        return;
    }

    if (ui->page == MTR_PAGE_MIXER) {
        /* Live Performance Mixer: K1..K4 = direct Volume of Tracks 1..4! */
        mtr_track_cfg_t *tc = &eng->project.tracks[enc_id];
        tc->volume = clamp_u8((int)tc->volume + step4, 0, 100);
        eng->dirty_gen++;
        ui->needs_full_redraw = true;
        return;
    }

    if (ui->page == MTR_PAGE_MAIN) {
        /* MAIN page: K1=TEMPO BPM, K2=SWING, K3=STEPS (4/8/12/16/24/32/64), K4=CHAOS */
        if (enc_id == MTR_ENC_K1) {
            eng->project.bpm = clamp_u8((int)eng->project.bpm + delta * 2, 120, 165);
            mtr_engine_sync_params(eng);
        } else if (enc_id == MTR_ENC_K2) {
            eng->project.swing = clamp_u8((int)eng->project.swing + delta, 50, 75);
            mtr_engine_sync_params(eng);
        } else if (enc_id == MTR_ENC_K3) {
            int idx = 3; /* default 16 */
            uint8_t cur = eng->project.tracks[trk].length;
            for (int i = 0; i < (int)MTR_NUM_STEP_LENGTHS; ++i) {
                if (k_mtr_step_lengths[i] == cur) { idx = i; break; }
            }
            idx += dir;
            if (idx < 0) idx = 0;
            if (idx >= (int)MTR_NUM_STEP_LENGTHS) idx = (int)MTR_NUM_STEP_LENGTHS - 1;
            uint8_t nl = k_mtr_step_lengths[idx];
            for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) eng->project.tracks[t].length = nl;
            ui->step_page = 0u;
        } else {
            eng->project.chaos = clamp_u8((int)eng->project.chaos + step4, 0, 100);
        }
        eng->dirty_gen++;
        ui->needs_full_redraw = true;
        return;
    }

    if (ui->page == MTR_PAGE_FX) {
        mtr_fx_cfg_t *fx = &eng->project.fx;
        switch (ui->fx_subpage) {
        case 0u: /* FX 1/5 FILTER */
            if (enc_id == 0u) fx->flt_cutoff = clamp_u8((int)fx->flt_cutoff + step4, 0, 100);
            else if (enc_id == 1u) fx->flt_res = clamp_u8((int)fx->flt_res + step4, 0, 100);
            else if (enc_id == 2u) fx->flt_tone = clamp_u8((int)fx->flt_tone + step4, 0, 100);
            else fx->flt_mix = clamp_u8((int)fx->flt_mix + step4, 0, 100);
            break;
        case 1u: /* FX 2/5 SATURATION */
            if (enc_id == 0u) fx->sat_drive = clamp_u8((int)fx->sat_drive + step4, 0, 100);
            else if (enc_id == 1u) fx->sat_mode = (uint8_t)(((int)fx->sat_mode + dir + 3) % 3);
            else if (enc_id == 2u) fx->sat_color = clamp_u8((int)fx->sat_color + step4, 0, 100);
            else fx->sat_mix = clamp_u8((int)fx->sat_mix + step4, 0, 100);
            break;
        case 2u: /* FX 3/5 DELAY */
            if (enc_id == 0u) fx->dly_div = (uint8_t)(((int)fx->dly_div + dir + 5) % 5);
            else if (enc_id == 1u) fx->dly_fb = clamp_u8((int)fx->dly_fb + step4, 0, 88);
            else if (enc_id == 2u) fx->dly_tone = clamp_u8((int)fx->dly_tone + step4, 0, 100);
            else fx->dly_mix = clamp_u8((int)fx->dly_mix + step4, 0, 100);
            break;
        case 3u: /* FX 4/5 REVERB */
            if (enc_id == 0u) fx->rev_decay = clamp_u8((int)fx->rev_decay + step4, 0, 100);
            else if (enc_id == 1u) fx->rev_damp = clamp_u8((int)fx->rev_damp + step4, 0, 100);
            else if (enc_id == 2u) fx->rev_size = clamp_u8((int)fx->rev_size + step4, 0, 100);
            else fx->rev_mix = clamp_u8((int)fx->rev_mix + step4, 0, 100);
            break;
        default: /* FX 5/5 FX MINI-MIXER: K1..K4 = Mix of all 4 FX (0% = auto-bypass OFF!) */
            if (enc_id == 0u) fx->flt_mix = clamp_u8((int)fx->flt_mix + step4, 0, 100);
            else if (enc_id == 1u) fx->sat_mix = clamp_u8((int)fx->sat_mix + step4, 0, 100);
            else if (enc_id == 2u) fx->dly_mix = clamp_u8((int)fx->dly_mix + step4, 0, 100);
            else fx->rev_mix = clamp_u8((int)fx->rev_mix + step4, 0, 100);
            break;
        }
        eng->dirty_gen++;
        ui->needs_full_redraw = true;
        return;
    }

    /* TRACK / STEPS page: K1..K4 = 4 timbre macros of selected track */
    eng->project.tracks[trk].p[enc_id] = clamp_u8((int)eng->project.tracks[trk].p[enc_id] + step4, 0, 100);
    eng->dirty_gen++;
    ui->needs_full_redraw = true;
}

/* ==================== RENDER HELPERS (DIRTY-RECT FRIENDLY) ==================== */

static void draw_vaporwave_sunset_bg(mtr_gfx_t *g, uint16_t y0, uint16_t h)
{
    mtr_gfx_fill_rect(g, 0u, y0, MTR_UI_W, h, C_BG);
    /* Retro striped West Coast sunset disk */
    int cx = 120, cy = (int)y0 + (int)h / 2 - 4, r = 34;
    for (int dy = -r; dy <= r; ++dy) {
        if (dy > 4 && ((dy / 3) & 1)) continue; /* Classic vaporwave horizontal sun slices */
        int xx = 0;
        while (xx * xx + dy * dy <= r * r) xx++;
        uint16_t col = (dy < -10) ? C_GOLD : ((dy < 8) ? C_SUNSET : C_MAG);
        mtr_gfx_fill_rect(g, (uint16_t)(cx - xx), (uint16_t)(cy + dy), (uint16_t)(xx * 2), 1u, col);
    }
    /* Horizon grid line */
    mtr_gfx_fill_rect(g, 0u, (uint16_t)(y0 + h - 1u), MTR_UI_W, 1u, C_CYAN);
}

static void draw_top_taskbar(mtr_gfx_t *g, const mtr_ui_t *ui, const mtr_engine_t *eng, const char *win_title, const char *right_tag)
{
    uint16_t tbg = eng->project.auto_mode ? C_WIN_MAG : C_WIN_NAVY;
    mtr_gfx_draw_win31_frame(g, 0u, 0u, MTR_UI_W, 20u, C_WIN_31, true);
    mtr_gfx_fill_rect(g, 2u, 2u, MTR_UI_W - 4u, 15u, tbg);

    mtr_gfx_draw_text(g, 6u, 6u, win_title, C_WHITE, tbg, 1u);

    char mid[20];
    snprintf(mid, sizeof(mid), "%u %s %s",
             (unsigned)eng->project.bpm,
             mtr_note_name_pc(eng->harmony.root_pc),
             mtr_scale_short(eng->harmony.scale));
    mtr_gfx_draw_text(g, 82u, 6u, mid, C_GOLD, tbg, 1u);

    if (right_tag) {
        mtr_gfx_draw_text(g, 174u, 6u, right_tag, C_CYAN, tbg, 1u);
    } else {
        uint16_t badge_c = eng->project.auto_mode ? C_GOLD : (eng->seq.playing ? C_MINT : C_RED);
        const char *st = eng->project.auto_mode ? mtr_autojam_phase_short(eng->seq.autojam.phase)
                       : (eng->seq.playing ? "PLAY" : "STOP");
        mtr_gfx_fill_rect(g, 198u, 4u, 36u, 11u, badge_c);
        mtr_gfx_draw_text(g, 204u, 6u, st, C_DARK, badge_c, 1u);
    }
    (void)ui;
}

static void draw_footer_status(mtr_gfx_t *g, const mtr_ui_t *ui, const mtr_engine_t *eng, const char *hint)
{
    mtr_gfx_draw_win31_frame(g, 0u, 222u, MTR_UI_W, 18u, C_WIN_31, true);
    if (ui->chop_white < 16u || ui->chop_black < 11u) {
        char cbuf[36];
        if (ui->chop_white < 16u && ui->chop_black < 11u) {
            snprintf(cbuf, sizeof(cbuf), "CHOP:%s + %s",
                     mtr_chop_white_name(ui->chop_white), mtr_chop_black_name(ui->chop_black));
        } else if (ui->chop_white < 16u) {
            snprintf(cbuf, sizeof(cbuf), "CHOP LIVE: %s", mtr_chop_white_name(ui->chop_white));
        } else {
            snprintf(cbuf, sizeof(cbuf), "CHOP FX: %s", mtr_chop_black_name(ui->chop_black));
        }
        mtr_gfx_fill_rect(g, 3u, 224u, 234u, 13u, C_GOLD);
        mtr_gfx_draw_text(g, 8u, 227u, cbuf, C_DARK, C_GOLD, 1u);
    } else if (ui->toast_ms > 0u && ui->toast[0]) {
        mtr_gfx_fill_rect(g, 3u, 224u, 234u, 13u, C_MAG);
        mtr_gfx_draw_text(g, 8u, 227u, ui->toast, C_WHITE, C_MAG, 1u);
    } else if (eng && eng->project.auto_mode) {
        char abuf[38];
        snprintf(abuf, sizeof(abuf), "AUTO-MIX [%02u/16 %s] GLO:EXIT",
                 (unsigned)((eng->seq.autojam.bar_count & 15u) + 1u),
                 mtr_autojam_phase_short(eng->seq.autojam.phase));
        mtr_gfx_fill_rect(g, 3u, 224u, 234u, 13u, C_GOLD);
        mtr_gfx_draw_text(g, 6u, 227u, abuf, C_DARK, C_GOLD, 1u);
    } else {
        mtr_gfx_fill_rect(g, 3u, 224u, 234u, 13u, C_DARK);
        mtr_gfx_draw_text(g, 6u, 227u, hint, C_CYAN, C_DARK, 1u);
    }
}

static void draw_hold_ring_modal(mtr_gfx_t *g, const mtr_ui_t *ui)
{
    if (!ui->hold_overlay_visible || ui->active_hold == MTR_HOLD_NONE) return;
    const char *title = "CONFIRM.EXE";
    const char *sub   = "HOLD...";
    uint16_t ring_c   = C_GOLD;
    switch (ui->active_hold) {
    case MTR_HOLD_CHOP_ALL_100:  title = "CHOP100.EXE"; sub = "ALL CHOP 100%"; ring_c = C_GOLD; break;
    case MTR_HOLD_NEW_FULL_BEAT: title = "GENBEAT.EXE"; sub = "NEW 4-TRK!"; ring_c = C_MAG;  break;
    case MTR_HOLD_NEW_PRESET_T1: title = "PRESET.EXE"; sub = "NEW T1 KIT";  ring_c = C_SUNSET; break;
    case MTR_HOLD_NEW_PRESET_T2: title = "PRESET.EXE"; sub = "NEW T2 BASS"; ring_c = C_MAG;  break;
    case MTR_HOLD_NEW_PRESET_T3: title = "PRESET.EXE"; sub = "NEW T3 MID";  ring_c = C_CYAN; break;
    case MTR_HOLD_NEW_PRESET_T4: title = "PRESET.EXE"; sub = "NEW T4 HI";   ring_c = C_GOLD; break;
    case MTR_HOLD_OPEN_MAIN:     title = "MAIN.EXE";   sub = "OPEN MAIN";   ring_c = C_MINT; break;
    case MTR_HOLD_SAVE_FLASH:    title = "SAVE.EXE";   sub = "SAVE FLASH";  ring_c = C_CYAN; break;
    default: break;
    }
    mtr_gfx_draw_win31_window(g, 52u, 64u, 136u, 114u, title, C_WIN_MAG, C_WIN_BODY);
    mtr_gfx_draw_circle_ring(g, 120, 118, 26, 4, ui->hold_pct, ring_c, C_DARK);
    char pbuf[8];
    snprintf(pbuf, sizeof(pbuf), "%u%%", (unsigned)ui->hold_pct);
    mtr_gfx_draw_text(g, 108u, 115u, pbuf, C_WHITE, C_WIN_BODY, 1u);
    mtr_gfx_draw_text(g, 76u, 158u, sub, C_GOLD, C_WIN_BODY, 1u);
}

static void draw_mixer_vu_bar(mtr_gfx_t *g, uint8_t trk, uint8_t vu_px)
{
    uint16_t sx = (uint16_t)(8u + trk * 57u);
    uint16_t vx = (uint16_t)(sx + 38u);
    uint16_t vy = 52u;
    uint16_t vh = 78u;
    if (vu_px > vh) vu_px = (uint8_t)vh;
    mtr_gfx_fill_rect(g, vx, vy, 9u, vh, C_DARK);
    if (vu_px > 0u) {
        uint16_t fill_y = (uint16_t)(vy + vh - vu_px);
        uint16_t col = (vu_px > 62u) ? C_RED : ((vu_px > 42u) ? C_GOLD : C_MINT);
        mtr_gfx_fill_rect(g, (uint16_t)(vx + 1u), fill_y, 7u, vu_px, col);
    }
}

static void render_mixer_page(mtr_gfx_t *g, const mtr_ui_t *ui, const mtr_engine_t *eng)
{
    draw_top_taskbar(g, ui, eng, "TRAP808.FM1", NULL);

    /* 4 Vertical Performance Strips (1:DRM, 2:BAS, 3:MID, 4:HI) */
    for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
        const mtr_track_cfg_t *tc = &eng->project.tracks[t];
        bool sel = (t == ui->selected_track);
        uint16_t sx = (uint16_t)(8u + t * 57u);
        uint16_t sy = 25u;
        uint16_t sw = 53u;
        uint16_t sh = 148u;

        mtr_gfx_draw_win31_frame(g, sx, sy, sw, sh, sel ? 0x294Bu : C_WIN_BODY, true);
        if (sel) mtr_gfx_draw_rect(g, sx, sy, sw, sh, k_trk_col[t]);

        /* Channel header pill */
        mtr_gfx_fill_rect(g, (uint16_t)(sx + 3u), (uint16_t)(sy + 3u), (uint16_t)(sw - 6u), 13u,
                          sel ? k_trk_col[t] : C_WIN_TITLE);
        char lbl[8];
        snprintf(lbl, sizeof(lbl), "%u:%s", (unsigned)(t + 1u), mtr_track_short(t));
        mtr_gfx_draw_text(g, (uint16_t)(sx + 6u), (uint16_t)(sy + 6u), lbl,
                          sel ? C_DARK : C_WHITE, sel ? k_trk_col[t] : C_WIN_TITLE, 1u);

        /* Volume fader track (left side) + VU meter (right side) */
        uint16_t fy = 52u, fh = 78u;
        mtr_gfx_draw_win31_frame(g, (uint16_t)(sx + 7u), fy, 26u, fh, C_DARK, false);
        uint16_t fill_h = (uint16_t)(((uint32_t)tc->volume * (fh - 4u)) / 100u);
        if (fill_h > 0u) {
            uint16_t fc = tc->mute ? C_MUTED : k_trk_col[t];
            mtr_gfx_fill_rect(g, (uint16_t)(sx + 9u), (uint16_t)(fy + fh - 2u - fill_h), 22u, fill_h, fc);
        }
        /* Classic 3.1 fader thumb cap */
        uint16_t cap_y = (uint16_t)(fy + fh - 6u - (((uint32_t)tc->volume * (fh - 10u)) / 100u));
        mtr_gfx_draw_win31_frame(g, (uint16_t)(sx + 5u), cap_y, 30u, 7u, C_WIN_31, true);

        uint8_t vu_px = (uint8_t)(mtr_clampf(eng->mixer.peak[t], 0.0f, 1.0f) * 76.0f);
        draw_mixer_vu_bar(g, t, vu_px);

        /* Volume numeric */
        char vbuf[8];
        snprintf(vbuf, sizeof(vbuf), "%3u", (unsigned)tc->volume);
        mtr_gfx_draw_text(g, (uint16_t)(sx + 6u), 134u, vbuf, C_WHITE, sel ? 0x294Bu : C_WIN_BODY, 1u);

        /* MUTE / SOLO / REC badges */
        uint16_t mc = tc->mute ? C_RED  : C_DARK;
        uint16_t sc = tc->solo ? C_GOLD : C_DARK;
        mtr_gfx_fill_rect(g, (uint16_t)(sx + 5u),  148u, 18u, 11u, mc);
        mtr_gfx_draw_text(g, (uint16_t)(sx + 11u), 150u, "M", tc->mute ? C_WHITE : C_MUTED, mc, 1u);
        mtr_gfx_fill_rect(g, (uint16_t)(sx + 26u), 148u, 18u, 11u, sc);
        mtr_gfx_draw_text(g, (uint16_t)(sx + 32u), 150u, "S", tc->solo ? C_DARK : C_MUTED, sc, 1u);

        if (sel && eng->seq.rec_armed) {
            mtr_gfx_fill_rect(g, (uint16_t)(sx + 5u), 161u, 42u, 9u, C_RED);
            mtr_gfx_draw_text(g, (uint16_t)(sx + 13u), 162u, "REC", C_WHITE, C_RED, 1u);
        }
    }

    /* Bottom Cockpit: Bandana Boombox Buddy + Active Preset & Style Panel */
    mtr_gfx_draw_win31_frame(g, 8u, 177u, 224u, 41u, C_WIN_BODY, true);
    draw_bandana_mascot(g, 12u, 181u, ui->anim_frame,
                        eng->mixer.peak[MTR_TRK_DRUMS], eng->mixer.peak[MTR_TRK_HI],
                        eng->project.auto_mode != 0u, eng->seq.playing, false);

    uint8_t st = ui->selected_track % MTR_NUM_TRACKS;
    char pinfo[26];
    snprintf(pinfo, sizeof(pinfo), "T%u:%s", (unsigned)(st + 1u), mtr_preset_name(st, eng->project.tracks[st].preset));
    mtr_gfx_draw_text(g, 62u, 183u, pinfo, k_trk_col[st], C_WIN_BODY, 1u);
    char sinfo[28];
    snprintf(sinfo, sizeof(sinfo), "%s  CHAOS:%u%%  LEN:%u",
             mtr_style_name(eng->project.style), (unsigned)eng->project.chaos,
             (unsigned)eng->project.tracks[st].length);
    mtr_gfx_draw_text(g, 62u, 197u, sinfo, C_GOLD, C_WIN_BODY, 1u);
    mtr_gfx_draw_text(g, 62u, 208u, "HOLD HOME:MAIN  GLO:AUTO", C_MUTED, C_WIN_BODY, 1u);

    draw_footer_status(g, ui, eng, "K1-4:VOL SEL:TRK ALG:M PRE:S");
}

static void render_chop_page(mtr_gfx_t *g, const mtr_ui_t *ui, const mtr_engine_t *eng)
{
    draw_top_taskbar(g, ui, eng, "CHOP_FX.EXE", "CHOP");
    mtr_gfx_draw_win31_window(g, 6u, 24u, 228u, 194u, "CHOP EFFECTS MIX (KEYS=FX)", C_WIN_MAG, C_WIN_BODY);

    for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
        uint8_t cm = eng->project.tracks[t].chop_mix;
        uint16_t sx = (uint16_t)(16u + t * 53u);
        bool on = (cm > 0u);
        char lbl[8];
        snprintf(lbl, sizeof(lbl), "%u:%s", (unsigned)(t + 1u), mtr_track_short(t));
        mtr_gfx_draw_text(g, (uint16_t)(sx + 6u), 44u, lbl, on ? k_trk_col[t] : C_MUTED, C_WIN_BODY, 1u);

        uint16_t bc = (cm == 100u) ? C_GOLD : (on ? C_MINT : C_DARK);
        mtr_gfx_fill_rect(g, (uint16_t)(sx + 5u), 55u, 36u, 11u, bc);
        mtr_gfx_draw_text(g, (uint16_t)(sx + 8u), 57u, (cm == 100u) ? "FULL" : (on ? "CHOP" : "DRY "),
                          on ? C_DARK : C_MUTED, bc, 1u);

        /* Vertical CHOP MIX fader */
        mtr_gfx_draw_win31_frame(g, (uint16_t)(sx + 8u), 70u, 30u, 86u, C_DARK, false);
        uint16_t fh = (uint16_t)(((uint32_t)cm * 80u) / 100u);
        if (fh > 0u) {
            mtr_gfx_fill_rect(g, (uint16_t)(sx + 11u), (uint16_t)(70u + 83u - fh), 24u, fh, k_trk_col[t]);
        }
        char vbuf[8];
        snprintf(vbuf, sizeof(vbuf), "%3u%%", (unsigned)cm);
        mtr_gfx_draw_text(g, (uint16_t)(sx + 8u), 160u, vbuf, on ? C_WHITE : C_MUTED, C_WIN_BODY, 1u);
        char kb[4];
        snprintf(kb, sizeof(kb), "K%u", (unsigned)(t + 1u));
        mtr_gfx_draw_text(g, (uint16_t)(sx + 16u), 171u, kb, C_GOLD, C_WIN_BODY, 1u);
    }

    /* Live 27-Key Chop Activity Readout Box */
    mtr_gfx_draw_win31_frame(g, 14u, 184u, 212u, 27u, C_DARK, false);
    char cstat[36];
    if (ui->chop_white < 16u || ui->chop_black < 11u) {
        snprintf(cstat, sizeof(cstat), "W:%-8s B:%-8s",
                 mtr_chop_white_name(ui->chop_white), mtr_chop_black_name(ui->chop_black));
        mtr_gfx_draw_text(g, 20u, 189u, cstat, C_GOLD, C_DARK, 1u);
    } else {
        mtr_gfx_draw_text(g, 20u, 189u, "HOLD ANY KEY: LIVE REMIX!", C_CYAN, C_DARK, 1u);
    }
    mtr_gfx_draw_text(g, 20u, 199u, "HOLD REC -> ALL TRACKS 100%", C_MUTED, C_DARK, 1u);
    draw_footer_status(g, ui, eng, "K1-4:CHOP MIX  HOLD REC:100%");
}

static void render_main_page(mtr_gfx_t *g, const mtr_ui_t *ui, const mtr_engine_t *eng)
{
    draw_top_taskbar(g, ui, eng, "MAIN_CTL.EXE", "MAIN");
    mtr_gfx_draw_win31_window(g, 6u, 24u, 228u, 194u, "MASTER GROOVE & CHAOS", C_WIN_TITLE, C_WIN_BODY);

    const char *labels[4] = { "K1: TEMPO BPM", "K2: SWING MPC", "K3: LOOP STEPS", "K4: CHAOS LEVEL" };
    char vals[4][18];
    uint16_t pcts[4];
    uint16_t cols[4] = { C_CYAN, C_GOLD, C_MINT, C_MAG };

    snprintf(vals[0], sizeof(vals[0]), "%u BPM", (unsigned)eng->project.bpm);
    pcts[0] = (uint16_t)(((uint32_t)(eng->project.bpm - 60u) * 100u) / 110u);

    snprintf(vals[1], sizeof(vals[1]), "%u%%", (unsigned)eng->project.swing);
    pcts[1] = (uint16_t)(((uint32_t)(eng->project.swing - 50u) * 100u) / 25u);

    uint8_t len = eng->project.tracks[ui->selected_track].length;
    snprintf(vals[2], sizeof(vals[2]), "%u STEPS", (unsigned)len);
    pcts[2] = (uint16_t)(((uint32_t)len * 100u) / 64u);

    const char *mood = (eng->project.chaos <= 25u) ? "SOLID" : ((eng->project.chaos <= 65u) ? "GROOVY" : "WILD!");
    snprintf(vals[3], sizeof(vals[3]), "%u%% %s", (unsigned)eng->project.chaos, mood);
    pcts[3] = eng->project.chaos;

    for (uint8_t i = 0u; i < 4u; ++i) {
        uint16_t ry = (uint16_t)(46u + i * 36u);
        mtr_gfx_draw_text(g, 16u, ry, labels[i], C_WHITE, C_WIN_BODY, 1u);
        mtr_gfx_draw_text(g, 140u, ry, vals[i], cols[i], C_WIN_BODY, 1u);
        mtr_gfx_draw_win31_frame(g, 16u, (uint16_t)(ry + 11u), 208u, 16u, C_DARK, false);
        uint16_t fw = (uint16_t)(((uint32_t)(pcts[i] > 100u ? 100u : pcts[i]) * 202u) / 100u);
        if (fw > 0u) mtr_gfx_fill_rect(g, 19u, (uint16_t)(ry + 14u), fw, 10u, cols[i]);
    }

    char info[36];
    snprintf(info, sizeof(info), "STYLE:%s  KEY:%s %s",
             mtr_style_name(eng->project.style),
             mtr_note_name_pc(eng->harmony.root_pc),
             mtr_scale_short(eng->harmony.scale));
    mtr_gfx_draw_text(g, 16u, 196u, info, C_GOLD, C_WIN_BODY, 1u);
    draw_footer_status(g, ui, eng, "K1-4:EDIT  ALG:STYLE  HOME:MIX");
}

static void render_fx_page(mtr_gfx_t *g, const mtr_ui_t *ui, const mtr_engine_t *eng)
{
    char tag[10];
    snprintf(tag, sizeof(tag), "FX %u/5", (unsigned)(ui->fx_subpage + 1u));
    draw_top_taskbar(g, ui, eng, "FX_31.EXE", tag);

    const mtr_fx_cfg_t *fx = &eng->project.fx;

    /* Page 5/5: Dedicated FX Mini-Mixer (4 Knobs = Mix of Filter / Sat / Delay / Reverb, 0% = OFF!) */
    if (ui->fx_subpage == 4u) {
        mtr_gfx_draw_win31_window(g, 6u, 24u, 228u, 194u, "FX MINI-MIXER (5/5)", C_WIN_MAG, C_WIN_BODY);
        const char *flbl[4] = { "FLT", "SAT", "DLY", "REV" };
        uint8_t mixes[4] = { fx->flt_mix, fx->sat_mix, fx->dly_mix, fx->rev_mix };
        uint16_t fcol[4] = { C_CYAN, C_SUNSET, C_GOLD, C_MAG };

        for (uint8_t i = 0u; i < 4u; ++i) {
            uint16_t sx = (uint16_t)(16u + i * 53u);
            bool active = (mixes[i] > 0u);
            mtr_gfx_draw_text(g, (uint16_t)(sx + 10u), 46u, flbl[i], active ? fcol[i] : C_MUTED, C_WIN_BODY, 1u);
            /* ON / OFF auto-bypass badge */
            uint16_t bc = active ? C_MINT : C_DARK;
            mtr_gfx_fill_rect(g, (uint16_t)(sx + 5u), 58u, 36u, 11u, bc);
            mtr_gfx_draw_text(g, (uint16_t)(sx + 14u), 60u, active ? "ON" : "OFF", active ? C_DARK : C_MUTED, bc, 1u);
            /* Vertical mix fader */
            mtr_gfx_draw_win31_frame(g, (uint16_t)(sx + 8u), 74u, 30u, 108u, C_DARK, false);
            uint16_t fh = (uint16_t)(((uint32_t)mixes[i] * 102u) / 100u);
            if (fh > 0u) {
                mtr_gfx_fill_rect(g, (uint16_t)(sx + 11u), (uint16_t)(74u + 105u - fh), 24u, fh, fcol[i]);
            }
            char vbuf[8];
            snprintf(vbuf, sizeof(vbuf), "%3u%%", (unsigned)mixes[i]);
            mtr_gfx_draw_text(g, (uint16_t)(sx + 8u), 188u, vbuf, active ? C_WHITE : C_MUTED, C_WIN_BODY, 1u);
            char kb[4];
            snprintf(kb, sizeof(kb), "K%u", (unsigned)(i + 1u));
            mtr_gfx_draw_text(g, (uint16_t)(sx + 16u), 202u, kb, C_GOLD, C_WIN_BODY, 1u);
        }
        draw_footer_status(g, ui, eng, "SEL:PAGE 1-5  K1-4:MIX (0=OFF)");
        return;
    }

    /* Pages 1/5..4/5: Detailed 4-knob view for each Global FX */
    char wtitle[28];
    snprintf(wtitle, sizeof(wtitle), "%s (%u/5)", k_fx_names[ui->fx_subpage], (unsigned)(ui->fx_subpage + 1u));
    mtr_gfx_draw_win31_window(g, 6u, 24u, 228u, 194u, wtitle, C_WIN_TITLE, C_WIN_BODY);

    const char *pl[4] = { "P1", "P2", "P3", "MIX" };
    char pv[4][16];
    uint16_t pp[4] = { 0, 0, 0, 0 };
    uint16_t col = C_CYAN;
    bool fx_on = false;

    if (ui->fx_subpage == 0u) {
        col = C_CYAN; fx_on = (fx->flt_mix > 0u);
        pl[0] = "K1 CUTOFF"; pl[1] = "K2 RESON"; pl[2] = "K3 TONE"; pl[3] = "K4 MIX";
        snprintf(pv[0], sizeof(pv[0]), "%s %u", fx->flt_cutoff < 50u ? "LP" : (fx->flt_cutoff > 50u ? "HP" : "BYP"), (unsigned)fx->flt_cutoff);
        snprintf(pv[1], sizeof(pv[1]), "%u%%", (unsigned)fx->flt_res);
        snprintf(pv[2], sizeof(pv[2]), "%u%%", (unsigned)fx->flt_tone);
        snprintf(pv[3], sizeof(pv[3]), "%u%%", (unsigned)fx->flt_mix);
        pp[0] = fx->flt_cutoff; pp[1] = fx->flt_res; pp[2] = fx->flt_tone; pp[3] = fx->flt_mix;
    } else if (ui->fx_subpage == 1u) {
        col = C_SUNSET; fx_on = (fx->sat_mix > 0u);
        pl[0] = "K1 DRIVE"; pl[1] = "K2 MODE"; pl[2] = "K3 COLOR"; pl[3] = "K4 MIX";
        snprintf(pv[0], sizeof(pv[0]), "%u%%", (unsigned)fx->sat_drive);
        snprintf(pv[1], sizeof(pv[1]), "%s", k_sat_modes[fx->sat_mode % 3u]);
        snprintf(pv[2], sizeof(pv[2]), "%u%%", (unsigned)fx->sat_color);
        snprintf(pv[3], sizeof(pv[3]), "%u%%", (unsigned)fx->sat_mix);
        pp[0] = fx->sat_drive; pp[1] = (uint16_t)((fx->sat_mode % 3u) * 50u); pp[2] = fx->sat_color; pp[3] = fx->sat_mix;
    } else if (ui->fx_subpage == 2u) {
        col = C_GOLD; fx_on = (fx->dly_mix > 0u);
        pl[0] = "K1 TIME"; pl[1] = "K2 FDBK"; pl[2] = "K3 TONE"; pl[3] = "K4 MIX";
        snprintf(pv[0], sizeof(pv[0]), "%s", k_dly_divs[fx->dly_div % 5u]);
        snprintf(pv[1], sizeof(pv[1]), "%u%%", (unsigned)fx->dly_fb);
        snprintf(pv[2], sizeof(pv[2]), "%u%%", (unsigned)fx->dly_tone);
        snprintf(pv[3], sizeof(pv[3]), "%u%%", (unsigned)fx->dly_mix);
        pp[0] = (uint16_t)((fx->dly_div % 5u) * 25u); pp[1] = fx->dly_fb; pp[2] = fx->dly_tone; pp[3] = fx->dly_mix;
    } else {
        col = C_MAG; fx_on = (fx->rev_mix > 0u);
        pl[0] = "K1 DECAY"; pl[1] = "K2 DAMP"; pl[2] = "K3 SIZE"; pl[3] = "K4 MIX";
        snprintf(pv[0], sizeof(pv[0]), "%u%%", (unsigned)fx->rev_decay);
        snprintf(pv[1], sizeof(pv[1]), "%u%%", (unsigned)fx->rev_damp);
        snprintf(pv[2], sizeof(pv[2]), "%u%%", (unsigned)fx->rev_size);
        snprintf(pv[3], sizeof(pv[3]), "%u%%", (unsigned)fx->rev_mix);
        pp[0] = fx->rev_decay; pp[1] = fx->rev_damp; pp[2] = fx->rev_size; pp[3] = fx->rev_mix;
    }

    for (uint8_t i = 0u; i < 4u; ++i) {
        uint16_t ry = (uint16_t)(46u + i * 36u);
        mtr_gfx_draw_text(g, 16u, ry, pl[i], C_WHITE, C_WIN_BODY, 1u);
        mtr_gfx_draw_text(g, 152u, ry, pv[i], (i == 3u && !fx_on) ? C_MUTED : col, C_WIN_BODY, 1u);
        mtr_gfx_draw_win31_frame(g, 16u, (uint16_t)(ry + 11u), 208u, 15u, C_DARK, false);
        uint16_t fw = (uint16_t)(((uint32_t)(pp[i] > 100u ? 100u : pp[i]) * 202u) / 100u);
        if (fw > 0u) mtr_gfx_fill_rect(g, 19u, (uint16_t)(ry + 14u), fw, 9u, (i == 3u && !fx_on) ? C_MUTED : col);
    }

    mtr_gfx_draw_text(g, 16u, 196u, fx_on ? "STATUS: ACTIVE" : "STATUS: BYPASS (MIX 0%)",
                      fx_on ? C_MINT : C_MUTED, C_WIN_BODY, 1u);
    draw_footer_status(g, ui, eng, "TURN SELECT: FX 1-5  HOME:MIX");
}

static void draw_step_cell(mtr_gfx_t *g, const mtr_engine_t *eng, uint8_t trk,
                           uint8_t page, uint8_t slot, uint8_t play_step, uint8_t sel_step)
{
    uint8_t stp = (uint8_t)(page * 16u + slot);
    uint8_t len = eng->project.tracks[trk].length;
    uint16_t col = (uint16_t)(slot & 7u);
    uint16_t row = (uint16_t)(slot >> 3);
    uint16_t x = (uint16_t)(8u + col * 28u);
    uint16_t y = (uint16_t)(60u + row * 34u);

    const mtr_scene_t *sc = &eng->project.scenes[eng->project.active_scene % MTR_NUM_SCENES];
    bool active = false;
    bool slide  = false;
    if (trk == MTR_TRK_DRUMS) {
        active = (sc->drums[stp].mask != 0u);
        slide = (sc->drums[stp].mask & MTR_DRUM_BIT_SNARE) != 0u;
    } else {
        const mtr_mel_step_t *ms = (trk == MTR_TRK_BASS) ? &sc->bass[stp]
                                 : ((trk == MTR_TRK_MID) ? &sc->mid[stp] : &sc->hi[stp]);
        active = ((ms->flags & 1u) != 0u) && (ms->note > 0u);
        slide = (ms->flags & 2u) != 0u;
    }

    bool in_loop = (stp < len);
    bool is_play = (stp == play_step);
    bool is_sel  = (stp == sel_step);
    uint16_t bg = in_loop ? (active ? k_trk_col[trk] : C_DARK) : 0x0821u;
    mtr_gfx_draw_win31_frame(g, x, y, 25u, 30u, bg, !active);
    if (is_play) mtr_gfx_draw_rect(g, x, y, 25u, 30u, C_MINT);
    else if (is_sel) mtr_gfx_draw_rect(g, x, y, 25u, 30u, C_WHITE);
    if (slide && active) mtr_gfx_fill_rect(g, (uint16_t)(x + 4u), (uint16_t)(y + 22u), 17u, 3u, C_DARK);

    if (is_play) mtr_gfx_fill_rect(g, (uint16_t)(x + 5u), (uint16_t)(y + 4u), 15u, 3u, C_WHITE);
}

static void render_track_page(mtr_gfx_t *g, const mtr_ui_t *ui, const mtr_engine_t *eng)
{
    uint8_t trk = ui->selected_track % MTR_NUM_TRACKS;
    const mtr_track_cfg_t *tc = &eng->project.tracks[trk];
    char tag[10];
    snprintf(tag, sizeof(tag), "P%u/%u", (unsigned)(ui->step_page + 1u), (unsigned)((tc->length + 15u) / 16u));
    draw_top_taskbar(g, ui, eng, "TRACK31.EXE", tag);

    /* Top 4-Track selector strip */
    for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
        uint16_t px = (uint16_t)(8u + t * 57u);
        bool sel = (t == trk);
        uint16_t bg = sel ? k_trk_col[t] : (eng->project.tracks[t].mute ? C_DARK : C_WIN_BODY);
        mtr_gfx_draw_win31_frame(g, px, 24u, 53u, 15u, bg, !sel);
        mtr_gfx_draw_text(g, (uint16_t)(px + 7u), 28u, mtr_track_name(t), sel ? C_DARK : C_WHITE, bg, 1u);
    }

    /* Preset & Key banner */
    char hdr[36];
    snprintf(hdr, sizeof(hdr), "%s  LEN:%u", mtr_preset_name(trk, tc->preset), (unsigned)tc->length);
    mtr_gfx_draw_text(g, 8u, 45u, hdr, k_trk_col[trk], C_BG, 1u);

    /* 16 Step Pads */
    uint8_t ps = current_play_step(eng, trk);
    for (uint8_t s = 0u; s < 16u; ++s) {
        draw_step_cell(g, eng, trk, ui->step_page, s, ps, ui->selected_step);
    }

    /* Bottom: 4 Track Timbre Macros (K1..K4) + Mini Bandana Mascot */
    mtr_gfx_draw_win31_frame(g, 8u, 132u, 224u, 86u, C_WIN_BODY, true);
    for (uint8_t k = 0u; k < 4u; ++k) {
        uint16_t ry = (uint16_t)(138u + k * 19u);
        char ml[10];
        snprintf(ml, sizeof(ml), "K%u %s", (unsigned)(k + 1u), mtr_param_label(trk, k));
        mtr_gfx_draw_text(g, 14u, (uint16_t)(ry + 2u), ml, C_WHITE, C_WIN_BODY, 1u);
        mtr_gfx_draw_win31_frame(g, 66u, ry, 82u, 13u, C_DARK, false);
        uint16_t fw = (uint16_t)(((uint32_t)tc->p[k] * 76u) / 100u);
        if (fw > 0u) mtr_gfx_fill_rect(g, 69u, (uint16_t)(ry + 3u), fw, 7u, k_trk_col[trk]);
        char vb[6];
        snprintf(vb, sizeof(vb), "%3u", (unsigned)tc->p[k]);
        mtr_gfx_draw_text(g, 152u, (uint16_t)(ry + 2u), vb, C_GOLD, C_WIN_BODY, 1u);
    }
    draw_bandana_mascot(g, 180u, 154u, ui->anim_frame,
                        eng->mixer.peak[MTR_TRK_DRUMS], eng->mixer.peak[MTR_TRK_HI],
                        eng->project.auto_mode != 0u, eng->seq.playing, false);

    draw_footer_status(g, ui, eng, "2-5:VARY 8-11:MUTE/SND PRE:SND");
}

static void render_screensaver(mtr_gfx_t *g, const mtr_ui_t *ui, const mtr_engine_t *eng)
{
    draw_vaporwave_sunset_bg(g, 0u, 132u);
    mtr_gfx_fill_rect(g, 0u, 132u, MTR_UI_W, 108u, C_DARK);

    /* Perspective vaporwave grid lines */
    for (int gy = 140; gy < 240; gy += 16) {
        mtr_gfx_fill_rect(g, 0u, (uint16_t)gy, MTR_UI_W, 1u, C_WIN_MAG);
    }
    for (int x = -120; x <= 360; x += 48) {
        mtr_gfx_draw_line(g, 120, 132, x, 239, C_WIN_MAG);
    }

    /* Mascot grooving above the sunset */
    draw_bandana_mascot(g, 87u, 22u, ui->anim_frame,
                        eng->mixer.peak[MTR_TRK_DRUMS], eng->mixer.peak[MTR_TRK_HI],
                        eng->project.auto_mode != 0u, eng->seq.playing, true);

    /* Live golden oscilloscope waveform */
    int prev_y = 186;
    for (uint16_t i = 0u; i < 64u; ++i) {
        float s = eng->mixer.scope[(eng->mixer.scope_w + i) & 63u];
        int ny = 186 - (int)(s * 42.0f);
        if (ny < 138) ny = 138;
        if (ny > 232) ny = 232;
        int x0 = (int)(i * 3u + 24u);
        mtr_gfx_draw_line(g, x0, prev_y, x0 + 3, ny, C_GOLD);
        prev_y = ny;
    }

    char hud[32];
    snprintf(hud, sizeof(hud), "MOONTRAP  %u BPM  %s %s",
             (unsigned)eng->project.bpm, mtr_note_name_pc(eng->harmony.root_pc), mtr_scale_short(eng->harmony.scale));
    mtr_gfx_draw_text(g, 30u, 8u, hud, C_CYAN, C_BG, 1u);
}

void mtr_ui_render(mtr_ui_t *ui, const mtr_engine_t *eng)
{
    if (!ui || !eng || !ui->gfx.fb) return;
    mtr_gfx_t *g = &ui->gfx;

    if (ui->page == MTR_PAGE_SCREENSAVER) {
        if (ui->needs_full_redraw || ui->anim_dirty) {
            render_screensaver(g, ui, eng);
            ui->needs_full_redraw = false;
            ui->anim_dirty = false;
        }
        return;
    }

    /* Partial fast dirty-rect updates (keeps SPI LCD overhead ultra-low!) */
    if (!ui->needs_full_redraw) {
        if (ui->hold_overlay_visible && ui->anim_dirty) {
            draw_hold_ring_modal(g, ui);
            ui->anim_dirty = false;
            return;
        }
        if (eng->seq.playing != ui->last_playing || (eng->project.auto_mode != 0u) != ui->last_auto_mode) {
            ui->last_playing = eng->seq.playing;
            ui->last_auto_mode = (eng->project.auto_mode != 0u);
            ui->needs_full_redraw = true;
        }
        if (!ui->needs_full_redraw) {
            if (ui->page == MTR_PAGE_SPLASH && ui->anim_dirty) {
                draw_bandana_mascot(g, 87u, 42u, ui->anim_frame, 0.3f, 0.25f, true, true, true);
                ui->anim_dirty = false;
            } else if (ui->page == MTR_PAGE_MIXER && ui->anim_dirty) {
                for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
                    uint8_t px = (uint8_t)(mtr_clampf(eng->mixer.peak[t], 0.0f, 1.0f) * 76.0f);
                    if (px != ui->last_vu_px[t]) {
                        draw_mixer_vu_bar(g, t, px);
                        ui->last_vu_px[t] = px;
                    }
                }
                draw_bandana_mascot(g, 12u, 181u, ui->anim_frame,
                                    eng->mixer.peak[MTR_TRK_DRUMS], eng->mixer.peak[MTR_TRK_HI],
                                    eng->project.auto_mode != 0u, eng->seq.playing, false);
                ui->anim_dirty = false;
            } else if (ui->page == MTR_PAGE_TRACK) {
                uint8_t trk = ui->selected_track % MTR_NUM_TRACKS;
                uint8_t ps = current_play_step(eng, trk);
                if (ps != ui->last_play_step) {
                    uint8_t base = (uint8_t)(ui->step_page * 16u);
                    if (ui->last_play_step >= base && ui->last_play_step < base + 16u) {
                        draw_step_cell(g, eng, trk, ui->step_page, (uint8_t)(ui->last_play_step - base), ps, ui->selected_step);
                    }
                    if (ps >= base && ps < base + 16u) {
                        draw_step_cell(g, eng, trk, ui->step_page, (uint8_t)(ps - base), ps, ui->selected_step);
                    }
                    ui->last_play_step = ps;
                }
                if (ui->anim_dirty) {
                    draw_bandana_mascot(g, 180u, 154u, ui->anim_frame,
                                        eng->mixer.peak[MTR_TRK_DRUMS], eng->mixer.peak[MTR_TRK_HI],
                                        eng->project.auto_mode != 0u, eng->seq.playing, false);
                    ui->anim_dirty = false;
                }
            }
            return;
        }
    }

    /* Full screen redraw */
    mtr_gfx_fill_rect(g, 0u, 0u, MTR_UI_W, MTR_UI_H, C_BG);

    if (ui->page == MTR_PAGE_SPLASH) {
        draw_vaporwave_sunset_bg(g, 0u, 118u);
        mtr_gfx_draw_win31_window(g, 14u, 16u, 212u, 206u, "MOONTRAP.EXE", C_WIN_NAVY, C_WIN_BODY);
        draw_bandana_mascot(g, 87u, 42u, ui->anim_frame, 0.35f, 0.25f, true, true, true);
        mtr_gfx_draw_text(g, 46u, 100u, "MOONTRAP", C_GOLD, C_WIN_BODY, 3u);
        mtr_gfx_draw_text(g, 38u, 128u, "HALF-TIME TRAP & DRILL ", C_CYAN, C_WIN_BODY, 1u);
        mtr_gfx_draw_text(g, 46u, 142u, "ROLLS + 808 + BELL + PAD ", C_MAG, C_WIN_BODY, 1u);
        mtr_gfx_draw_win31_frame(g, 38u, 164u, 164u, 22u, C_WIN_31, true);
        mtr_gfx_draw_text(g, 50u, 171u, "PRESS ANY KEY TO JAM", C_DARK, C_WIN_31, 1u);
        mtr_gfx_draw_text(g, 44u, 200u, MTR_ABOUT_AUTHOR, C_MUTED, C_WIN_BODY, 1u);
    } else if (ui->page == MTR_PAGE_MIXER) {
        render_mixer_page(g, ui, eng);
    } else if (ui->page == MTR_PAGE_MAIN) {
        render_main_page(g, ui, eng);
    } else if (ui->page == MTR_PAGE_FX) {
        render_fx_page(g, ui, eng);
    } else if (ui->page == MTR_PAGE_CHOP) {
        render_chop_page(g, ui, eng);
    } else {
        render_track_page(g, ui, eng);
    }

    draw_hold_ring_modal(g, ui);
    ui->last_playing = eng->seq.playing;
    ui->last_auto_mode = (eng->project.auto_mode != 0u);
    ui->needs_full_redraw = false;
    ui->anim_dirty = false;
}

/* ==================== 41 PHYSICAL HARDWARE LEDs ==================== */

uint8_t mtr_ui_btn_led(const mtr_ui_t *ui, const mtr_engine_t *eng, uint16_t btn_id)
{
    if (!ui || !eng || btn_id >= MTR_BTN_COUNT) return 0u;
    switch (btn_id) {
    case MTR_BTN_OCT_PLUS: /* PLAY/STOP pulses on beat! */
        if (!eng->seq.playing) return 1u;
        return ((eng->seq.total_steps & 3u) == 0u) ? 3u : 2u;
    case MTR_BTN_FX:   return (ui->page == MTR_PAGE_FX) ? 3u : 1u;
    case MTR_BTN_HOME: return (ui->page == MTR_PAGE_MIXER || ui->page == MTR_PAGE_MAIN) ? 3u : 1u;
    case MTR_BTN_GLO:  return eng->project.auto_mode ? 3u : 1u;
    case MTR_BTN_REC:  return (ui->page == MTR_PAGE_CHOP || ui->chop_key_mask != 0u) ? 3u : 1u;
    case MTR_BTN_SEL:  case MTR_BTN_ENV: case MTR_BTN_LFO: case MTR_BTN_EDIT:
        return ((uint8_t)(btn_id - MTR_BTN_SEL) == ui->selected_track) ? 3u : 1u;
    case MTR_BTN_SAVE: case MTR_BTN_ARP: case MTR_BTN_SEQ: case MTR_BTN_PLAY: {
        uint8_t t = (uint8_t)(btn_id - MTR_BTN_SAVE);
        if (eng->project.tracks[t].mute) return 0u;
        return (t == ui->selected_track) ? 2u : 1u;
    }
    default: return 1u;
    }
}

uint8_t mtr_ui_key_led(const mtr_ui_t *ui, const mtr_engine_t *eng, uint16_t key_id)
{
    if (!ui || !eng || key_id >= 27u) return 0u;
    /* Held CHOP key lights up full bright! */
    if (ui->chop_key_mask & (1u << key_id)) return 3u;
    /* Subtle live pad illumination on CHOP_FX page or beat pulse on black FX keys */
    bool is_blk = (mtr_key_to_black_idx(key_id) >= 0);
    if (ui->page == MTR_PAGE_CHOP) return is_blk ? 2u : 1u;
    return is_blk ? 1u : 0u;
}
