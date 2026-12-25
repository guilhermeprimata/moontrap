#ifndef MTR_UI_HEADER_H
#define MTR_UI_HEADER_H

#include "mtr/engine.h"
#include <stdbool.h>
#include <stdint.h>

#define MTR_UI_W 240u
#define MTR_UI_H 240u
#define MTR_ABOUT_AUTHOR "PROJETO PRIMATA AUDIOTECH"
#define MTR_ABOUT_URL    "https://audiotech.projetoprimata.com"

/* GFX framebuffer + dirty rectangle tracker */
typedef struct {
    uint16_t *fb;
    bool      dirty;
    uint16_t  dx0, dy0, dx1, dy1;
} mtr_gfx_t;

void mtr_gfx_init(mtr_gfx_t *g, uint16_t *fb);
void mtr_gfx_clear_dirty(mtr_gfx_t *g);
void mtr_gfx_mark_dirty(mtr_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h);
void mtr_gfx_put_pixel(mtr_gfx_t *g, int x, int y, uint16_t c);
void mtr_gfx_fill_rect(mtr_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t c);
void mtr_gfx_draw_rect(mtr_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t c);
void mtr_gfx_draw_line(mtr_gfx_t *g, int x0, int y0, int x1, int y1, uint16_t c);
void mtr_gfx_draw_circle_ring(mtr_gfx_t *g, int cx, int cy, int r, int thickness,
                              uint16_t pct_0_100, uint16_t fg, uint16_t bg);
void mtr_gfx_draw_win31_frame(mtr_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                              uint16_t fill, bool raised);
void mtr_gfx_draw_win31_window(mtr_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                               const char *title, uint16_t title_bg, uint16_t body_bg);
void mtr_gfx_draw_text(mtr_gfx_t *g, uint16_t x, uint16_t y, const char *s,
                       uint16_t fg, uint16_t bg, uint8_t scale);

/* UI Pages */
typedef enum {
    MTR_PAGE_SPLASH = 0,
    MTR_PAGE_MIXER,       /* HOME tap: Live Performance 4-track Mini Mixer (Vol/Mute/Solo) */
    MTR_PAGE_MAIN,        /* HOME hold: Tempo BPM, Swing, Steps (4..64), CAOS */
    MTR_PAGE_TRACK,       /* Active track step grid + preset & 4 macro params */
    MTR_PAGE_FX,          /* FX tap: 5 sub-pages (1/5 FLT, 2/5 SAT, 3/5 DLY, 4/5 REV, 5/5 FX MIX) */
    MTR_PAGE_CHOP,        /* REC tap: CHOP EFFECTS 4-track Mix Mixer (K1..K4 = CHOP MIX 0..100%) */
    MTR_PAGE_ABOUT,       /* About + QR + Diagnostics */
    MTR_PAGE_SCREENSAVER, /* 20s idle sunset + mascot + live oscilloscope */
    MTR_PAGE_COUNT
} mtr_page_t;

/* Hold-confirmation actions with ATEK303-inspired circular ring */
typedef enum {
    MTR_HOLD_NONE = 0,
    MTR_HOLD_CHOP_ALL_100,    /* 12 REC hold -> set ALL 4 tracks CHOP MIX = 100%! */
    MTR_HOLD_NEW_FULL_BEAT,   /* 6 GLO hold -> compose brand new 4-track beat */
    MTR_HOLD_NEW_PRESET_T1,   /* 8 SAVE hold -> new preset + chaos params Track 1 */
    MTR_HOLD_NEW_PRESET_T2,   /* 9 ARP hold -> new preset + chaos params Track 2 */
    MTR_HOLD_NEW_PRESET_T3,   /* 10 SEQ hold -> new preset + chaos params Track 3 */
    MTR_HOLD_NEW_PRESET_T4,   /* 11 PLAY hold -> new preset + chaos params Track 4 */
    MTR_HOLD_OPEN_MAIN,       /* 7 HOME hold -> open MAIN page */
    MTR_HOLD_SAVE_FLASH       /* OCT- hold -> manual Flash save */
} mtr_hold_action_t;

typedef struct {
    mtr_gfx_t         gfx;
    mtr_page_t        page;
    mtr_page_t        prev_page;
    uint8_t           selected_track; /* 0..3 */
    uint8_t           step_page;      /* 0..3 (1-16, 17-32, 33-48, 49-64) */
    uint8_t           fx_subpage;     /* 0..4 (1/5..5/5) */
    uint8_t           octave_shift;   /* 0..2 */
    uint8_t           selected_step;  /* 0..63 */

    /* Live 27-Key CHOP remix tracking */
    uint32_t          chop_key_mask;
    uint8_t           chop_white;     /* 0..15 or 255 */
    uint8_t           chop_black;     /* 0..10 or 255 */

    /* Button hold tracking & circular progress ring */
    bool              btn_down[14];
    uint16_t          btn_hold_ms[14];
    bool              btn_hold_fired[14];
    mtr_hold_action_t active_hold;
    uint8_t           hold_pct;       /* 0..100 */
    bool              hold_overlay_visible;

    /* Toast status message (non-blocking 1.5s status bar) */
    char              toast[28];
    uint16_t          toast_ms;

    /* Idle screensaver & animation counters */
    uint32_t          idle_ms;
    uint32_t          anim_ms;
    uint16_t          anim_frame;
    bool              needs_full_redraw;
    bool              anim_dirty;
    uint8_t           last_play_step;
    bool              last_playing;
    bool              last_auto_mode;
    uint8_t           last_vu_px[MTR_NUM_TRACKS];
    bool              manual_save_req;
} mtr_ui_t;

void    mtr_ui_init(mtr_ui_t *ui, uint16_t *fb);
void    mtr_ui_service(mtr_ui_t *ui, mtr_engine_t *eng, uint32_t dt_ms);
void    mtr_ui_on_button(mtr_ui_t *ui, mtr_engine_t *eng, uint16_t btn_id, bool pressed);
void    mtr_ui_on_key(mtr_ui_t *ui, mtr_engine_t *eng, uint16_t key_id, bool pressed);
void    mtr_ui_on_encoder(mtr_ui_t *ui, mtr_engine_t *eng, uint16_t enc_id, int16_t delta);
void    mtr_ui_render(mtr_ui_t *ui, const mtr_engine_t *eng);
uint8_t mtr_ui_btn_led(const mtr_ui_t *ui, const mtr_engine_t *eng, uint16_t btn_id);
uint8_t mtr_ui_key_led(const mtr_ui_t *ui, const mtr_engine_t *eng, uint16_t key_id);

#endif /* MTR_UI_H */
