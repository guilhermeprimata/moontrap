/* MOONTRAP 240x240 RGB565 Graphics Engine: Classic 3.1 Beveled Windows, Pixel Font & Circular Hold Ring */
#include "mtr/ui.h"
#include <string.h>

/* Classic 3.1 Bevel Palette (RGB565) */
#define W31_HI   0xF7BEu /* Crisp silver-white top/left bevel */
#define W31_FACE 0xC638u /* Classic desktop silver-gray */
#define W31_SHAD 0x6B4Du /* Medium slate shadow */
#define W31_DARK 0x2104u /* Deep outer shadow */
#define W31_TXT  0xFFFFu

/* Compact 5x7 ASCII font (chars 32..95, uppercase + digits + symbols) */
static const uint8_t k_font5x7[64][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /* ' ' */
    {0x00,0x00,0x5F,0x00,0x00}, /* '!' */
    {0x00,0x07,0x00,0x07,0x00}, /* '"' */
    {0x14,0x7F,0x14,0x7F,0x14}, /* '#' */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* '$' */
    {0x23,0x13,0x08,0x64,0x62}, /* '%' */
    {0x36,0x49,0x55,0x22,0x50}, /* '&' */
    {0x00,0x05,0x03,0x00,0x00}, /* ''' */
    {0x00,0x1C,0x22,0x41,0x00}, /* '(' */
    {0x00,0x41,0x22,0x1C,0x00}, /* ')' */
    {0x14,0x08,0x3E,0x08,0x14}, /* '*' */
    {0x08,0x08,0x3E,0x08,0x08}, /* '+' */
    {0x00,0x50,0x30,0x00,0x00}, /* ',' */
    {0x08,0x08,0x08,0x08,0x08}, /* '-' */
    {0x00,0x60,0x60,0x00,0x00}, /* '.' */
    {0x20,0x10,0x08,0x04,0x02}, /* '/' */
    {0x3E,0x51,0x49,0x45,0x3E}, /* '0' */
    {0x00,0x42,0x7F,0x40,0x00}, /* '1' */
    {0x42,0x61,0x51,0x49,0x46}, /* '2' */
    {0x21,0x41,0x45,0x4B,0x31}, /* '3' */
    {0x18,0x14,0x12,0x7F,0x10}, /* '4' */
    {0x27,0x45,0x45,0x45,0x39}, /* '5' */
    {0x3C,0x4A,0x49,0x49,0x30}, /* '6' */
    {0x01,0x71,0x09,0x05,0x03}, /* '7' */
    {0x36,0x49,0x49,0x49,0x36}, /* '8' */
    {0x06,0x49,0x49,0x29,0x1E}, /* '9' */
    {0x00,0x36,0x36,0x00,0x00}, /* ':' */
    {0x00,0x56,0x36,0x00,0x00}, /* ';' */
    {0x08,0x14,0x22,0x41,0x00}, /* '<' */
    {0x14,0x14,0x14,0x14,0x14}, /* '=' */
    {0x00,0x41,0x22,0x14,0x08}, /* '>' */
    {0x02,0x01,0x51,0x09,0x06}, /* '?' */
    {0x32,0x49,0x79,0x41,0x3E}, /* '@' */
    {0x7E,0x11,0x11,0x11,0x7E}, /* 'A' */
    {0x7F,0x49,0x49,0x49,0x36}, /* 'B' */
    {0x3E,0x41,0x41,0x41,0x22}, /* 'C' */
    {0x7F,0x41,0x41,0x22,0x1C}, /* 'D' */
    {0x7F,0x49,0x49,0x49,0x41}, /* 'E' */
    {0x7F,0x09,0x09,0x09,0x01}, /* 'F' */
    {0x3E,0x41,0x49,0x49,0x7A}, /* 'G' */
    {0x7F,0x08,0x08,0x08,0x7F}, /* 'H' */
    {0x00,0x41,0x7F,0x41,0x00}, /* 'I' */
    {0x20,0x40,0x41,0x3F,0x01}, /* 'J' */
    {0x7F,0x08,0x14,0x22,0x41}, /* 'K' */
    {0x7F,0x40,0x40,0x40,0x40}, /* 'L' */
    {0x7F,0x02,0x0C,0x02,0x7F}, /* 'M' */
    {0x7F,0x04,0x08,0x10,0x7F}, /* 'N' */
    {0x3E,0x41,0x41,0x41,0x3E}, /* 'O' */
    {0x7F,0x09,0x09,0x09,0x06}, /* 'P' */
    {0x3E,0x41,0x51,0x21,0x5E}, /* 'Q' */
    {0x7F,0x09,0x19,0x29,0x46}, /* 'R' */
    {0x46,0x49,0x49,0x49,0x31}, /* 'S' */
    {0x01,0x01,0x7F,0x01,0x01}, /* 'T' */
    {0x3F,0x40,0x40,0x40,0x3F}, /* 'U' */
    {0x1F,0x20,0x40,0x20,0x1F}, /* 'V' */
    {0x3F,0x40,0x38,0x40,0x3F}, /* 'W' */
    {0x63,0x14,0x08,0x14,0x63}, /* 'X' */
    {0x07,0x08,0x70,0x08,0x07}, /* 'Y' */
    {0x61,0x51,0x49,0x45,0x43}, /* 'Z' */
    {0x00,0x7F,0x41,0x41,0x00}, /* '[' */
    {0x02,0x04,0x08,0x10,0x20}, /* '\' */
    {0x00,0x41,0x41,0x7F,0x00}, /* ']' */
    {0x04,0x02,0x01,0x02,0x04}, /* '^' */
    {0x40,0x40,0x40,0x40,0x40}  /* '_' */
};

/* Precomputed 64-point unit circle Q7 (starting at 12 o'clock, going clockwise) for zero-trig Hold Ring! */
static const int8_t k_ring_x[64] = {
      0,  12,  25,  37,  49,  60,  71,  81,  90,  98, 106, 112, 117, 122, 125, 127,
    127, 127, 125, 122, 117, 112, 106,  98,  90,  81,  71,  60,  49,  37,  25,  12,
      0, -12, -25, -37, -49, -60, -71, -81, -90, -98,-106,-112,-117,-122,-125,-127,
   -127,-127,-125,-122,-117,-112,-106, -98, -90, -81, -71, -60, -49, -37, -25, -12
};
static const int8_t k_ring_y[64] = {
   -127,-127,-125,-122,-117,-112,-106, -98, -90, -81, -71, -60, -49, -37, -25, -12,
      0,  12,  25,  37,  49,  60,  71,  81,  90,  98, 106, 112, 117, 122, 125, 127,
    127, 127, 125, 122, 117, 112, 106,  98,  90,  81,  71,  60,  49,  37,  25,  12,
      0, -12, -25, -37, -49, -60, -71, -81, -90, -98,-106,-112,-117,-122,-125,-127
};

void mtr_gfx_init(mtr_gfx_t *g, uint16_t *fb)
{
    if (!g) return;
    g->fb = fb;
    g->dirty = false;
    g->dx0 = MTR_UI_W; g->dy0 = MTR_UI_H;
    g->dx1 = 0u;       g->dy1 = 0u;
}

void mtr_gfx_clear_dirty(mtr_gfx_t *g)
{
    if (!g) return;
    g->dirty = false;
    g->dx0 = MTR_UI_W; g->dy0 = MTR_UI_H;
    g->dx1 = 0u;       g->dy1 = 0u;
}

void mtr_gfx_mark_dirty(mtr_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    if (!g || w == 0u || h == 0u || x >= MTR_UI_W || y >= MTR_UI_H) return;
    uint16_t x1 = (uint16_t)((x + w > MTR_UI_W) ? MTR_UI_W : (x + w));
    uint16_t y1 = (uint16_t)((y + h > MTR_UI_H) ? MTR_UI_H : (y + h));
    if (!g->dirty) {
        g->dirty = true;
        g->dx0 = x; g->dy0 = y; g->dx1 = x1; g->dy1 = y1;
    } else {
        if (x  < g->dx0) g->dx0 = x;
        if (y  < g->dy0) g->dy0 = y;
        if (x1 > g->dx1) g->dx1 = x1;
        if (y1 > g->dy1) g->dy1 = y1;
    }
}

void mtr_gfx_put_pixel(mtr_gfx_t *g, int x, int y, uint16_t c)
{
    if (!g || !g->fb || x < 0 || y < 0 || x >= (int)MTR_UI_W || y >= (int)MTR_UI_H) return;
    g->fb[(uint32_t)y * MTR_UI_W + (uint32_t)x] = c;
    mtr_gfx_mark_dirty(g, (uint16_t)x, (uint16_t)y, 1u, 1u);
}

void mtr_gfx_fill_rect(mtr_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t c)
{
    if (!g || !g->fb || w == 0u || h == 0u || x >= MTR_UI_W || y >= MTR_UI_H) return;
    if ((uint32_t)x + w > MTR_UI_W) w = (uint16_t)(MTR_UI_W - x);
    if ((uint32_t)y + h > MTR_UI_H) h = (uint16_t)(MTR_UI_H - y);
    for (uint16_t r = 0u; r < h; ++r) {
        uint16_t *row = &g->fb[(uint32_t)(y + r) * MTR_UI_W + x];
        for (uint16_t k = 0u; k < w; ++k) row[k] = c;
    }
    mtr_gfx_mark_dirty(g, x, y, w, h);
}

void mtr_gfx_draw_rect(mtr_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t c)
{
    if (w == 0u || h == 0u) return;
    mtr_gfx_fill_rect(g, x, y, w, 1u, c);
    if (h > 1u) mtr_gfx_fill_rect(g, x, (uint16_t)(y + h - 1u), w, 1u, c);
    if (h > 2u) {
        mtr_gfx_fill_rect(g, x, (uint16_t)(y + 1u), 1u, (uint16_t)(h - 2u), c);
        if (w > 1u) mtr_gfx_fill_rect(g, (uint16_t)(x + w - 1u), (uint16_t)(y + 1u), 1u, (uint16_t)(h - 2u), c);
    }
}

void mtr_gfx_draw_line(mtr_gfx_t *g, int x0, int y0, int x1, int y1, uint16_t c)
{
    int dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = -((y1 > y0) ? (y1 - y0) : (y0 - y1));
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        mtr_gfx_put_pixel(g, x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void mtr_gfx_draw_circle_ring(mtr_gfx_t *g, int cx, int cy, int r, int thickness,
                              uint16_t pct_0_100, uint16_t fg, uint16_t bg)
{
    if (!g || r <= 2) return;
    if (pct_0_100 > 100u) pct_0_100 = 100u;
    uint32_t lit_segs = ((uint32_t)pct_0_100 * 64u) / 100u;
    for (int t = 0; t < thickness; ++t) {
        int rad = r - t;
        if (rad < 2) break;
        for (uint32_t s = 0u; s < 64u; ++s) {
            int px = cx + ((int)k_ring_x[s] * rad) / 127;
            int py = cy + ((int)k_ring_y[s] * rad) / 127;
            uint16_t col = (s < lit_segs) ? fg : bg;
            mtr_gfx_fill_rect(g, (uint16_t)(px > 0 ? px : 0), (uint16_t)(py > 0 ? py : 0), 2u, 2u, col);
        }
    }
}

void mtr_gfx_draw_win31_frame(mtr_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                              uint16_t fill, bool raised)
{
    if (w < 3u || h < 3u) return;
    mtr_gfx_fill_rect(g, x, y, w, h, fill);
    uint16_t tl = raised ? W31_HI   : W31_DARK;
    uint16_t br = raised ? W31_DARK : W31_HI;
    uint16_t br_in = raised ? W31_SHAD : W31_FACE;
    mtr_gfx_fill_rect(g, x, y, w, 1u, tl);
    mtr_gfx_fill_rect(g, x, y, 1u, h, tl);
    mtr_gfx_fill_rect(g, x, (uint16_t)(y + h - 1u), w, 1u, br);
    mtr_gfx_fill_rect(g, (uint16_t)(x + w - 1u), y, 1u, h, br);
    if (w > 4u && h > 4u) {
        mtr_gfx_fill_rect(g, (uint16_t)(x + 1u), (uint16_t)(y + h - 2u), (uint16_t)(w - 2u), 1u, br_in);
        mtr_gfx_fill_rect(g, (uint16_t)(x + w - 2u), (uint16_t)(y + 1u), 1u, (uint16_t)(h - 2u), br_in);
    }
}

void mtr_gfx_draw_win31_window(mtr_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                               const char *title, uint16_t title_bg, uint16_t body_bg)
{
    mtr_gfx_draw_win31_frame(g, x, y, w, h, body_bg, true);
    if (w > 8u && h > 20u) {
        uint16_t tx = (uint16_t)(x + 3u);
        uint16_t ty = (uint16_t)(y + 3u);
        uint16_t tw = (uint16_t)(w - 6u);
        mtr_gfx_fill_rect(g, tx, ty, tw, 13u, title_bg);
        /* Tiny 3.1 window control boxes on right */
        if (tw > 28u) {
            mtr_gfx_draw_win31_frame(g, (uint16_t)(tx + tw - 12u), (uint16_t)(ty + 2u), 10u, 9u, W31_FACE, true);
            mtr_gfx_draw_text(g, (uint16_t)(tx + tw - 10u), (uint16_t)(ty + 3u), "X", W31_DARK, W31_FACE, 1u);
            mtr_gfx_draw_win31_frame(g, (uint16_t)(tx + tw - 23u), (uint16_t)(ty + 2u), 10u, 9u, W31_FACE, true);
            mtr_gfx_fill_rect(g, (uint16_t)(tx + tw - 21u), (uint16_t)(ty + 8u), 6u, 1u, W31_DARK);
        }
        if (title) {
            mtr_gfx_draw_text(g, (uint16_t)(tx + 4u), (uint16_t)(ty + 3u), title, W31_TXT, title_bg, 1u);
        }
    }
}

void mtr_gfx_draw_text(mtr_gfx_t *g, uint16_t x, uint16_t y, const char *s,
                       uint16_t fg, uint16_t bg, uint8_t scale)
{
    if (!g || !g->fb || !s || scale == 0u) return;
    uint16_t cx = x;
    while (*s) {
        char ch = *s++;
        if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
        if (ch < 32 || ch > 95) ch = '?';
        const uint8_t *cols = k_font5x7[(uint8_t)(ch - 32)];
        for (uint8_t c = 0u; c < 5u; ++c) {
            uint8_t bits = cols[c];
            for (uint8_t r = 0u; r < 7u; ++r) {
                uint16_t col = (bits & (1u << r)) ? fg : bg;
                if (col != bg || bg != 0x0001u) { /* 0x0001u acts as transparent bg sentinel */
                    mtr_gfx_fill_rect(g, (uint16_t)(cx + c * scale), (uint16_t)(y + r * scale), scale, scale, col);
                }
            }
        }
        if (bg != 0x0001u) {
            mtr_gfx_fill_rect(g, (uint16_t)(cx + 5u * scale), y, scale, (uint16_t)(7u * scale), bg);
        }
        cx = (uint16_t)(cx + 6u * scale);
        if (cx >= MTR_UI_W) break;
    }
}
