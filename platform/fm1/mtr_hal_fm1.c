/* MOONTRAP HAL implementation for M-VAVE FM-1 over felucca-bsp (MPL-2.0)
 * Product ID: FM-1_713 | Isolated Flash: 0x0D7000..0x0DF000 (2 x 16 KiB A/B slots)
 * Native 44,117.647 Hz (24 MHz / 544) audio engine, 256-frame DMA halves, 1ms RAM wait_tick. */
#include "mtr_hal.h"
#include "mtr/ui.h"
#include "fm1_master_gain.h"

#define FELUCCA_CDC 0
#define FELUCCA_OTA 1
#define FELUCCA_ID "FM-1_713"
#define FELUCCA_USB_MANUFACTURER "Projeto Primata"
#define FELUCCA_USB_PRODUCT      "MOONTRAP FM-1"
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")

static uint32_t g_jedec_id = 0u;
#define OTA_FLASH_ID() g_jedec_id

#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_clock.h"
#include "fm1_timer.h"
#include "fm1_input.h"
#include "fm1_adc.h"
#include "fm1_lcd.h"
#include "fm1_audio.h"
#include "fm1_flash.h"
#include "fm1_uart.h"
#include "libc.c"
#include "usb.c"
#include "ota.c"

extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _rt_start[], _rt_end[], _rt_load[];
extern int main(void);
extern void isr_alnk0(void);
extern void isr_timer5(void);

#define FM1_BLOCK_FRAMES 256u
#define FM1_PERIOD_TICKS 139264u /* 256 * 544 ticks @ 24 MHz = 5.8027 ms */
#define FM1_HALF_WORDS   (FM1_BLOCK_FRAMES * FM1_AUDIO_CHANNELS)

static int32_t g_dma_buf[2u * FM1_HALF_WORDS] __attribute__((aligned(4)));
static float   g_flt_buf[FM1_HALF_WORDS];

static volatile float g_master_target;
static float          g_master_current;
static uint16_t       g_master_raw = 0xFFFFu;
static int32_t        g_master_filtered_q4;
static uint32_t       g_master_last_poll, g_master_last_valid;
static uint8_t        g_master_adc_pending;

static void master_accept(uint16_t raw)
{
    if (raw > 1023u) return;
    if (g_master_raw == 0xFFFFu) g_master_filtered_q4 = (int32_t)raw * 16;
    else g_master_filtered_q4 += ((int32_t)raw * 16 - g_master_filtered_q4) / 2;
    g_master_raw = raw;
    uint16_t filtered = (uint16_t)((g_master_filtered_q4 + 8) / 16);
    if (raw <= 12u || raw >= 1008u) filtered = raw;
    g_master_target = fm1_master_gain(filtered);
}
unsigned mtr_fm1_master_raw(void) { return g_master_raw; }
unsigned mtr_fm1_master_pct(void) { return (unsigned)(g_master_target * 100.0f + 0.5f); }

static uint32_t g_audio_late, g_audio_blocks, g_tick_hist[64];
static uint32_t g_prev_isr_t0, g_isr_gap_max;
static uint8_t  g_cpu_peak, g_dsp_peak, g_cpu_load;
static uint32_t g_midi_tx_drops, g_midi_rx_drops;
static uint16_t g_fb[MTR_DISP_W * MTR_DISP_H];
static volatile uint8_t g_trs_ring[256] __attribute__((aligned(16)));
static uint32_t g_trs_r = 0u, g_trs_w = 0u;

static mtr_audio_cb_t    g_audio_cb = NULL;
static void             *g_audio_user = NULL;
static int               g_audio_last_rc = 0;
static volatile uint32_t g_ms = 0u;
static uint8_t           g_flash_ok = 0u, g_boots_ok = 0u;
static volatile uint8_t  g_audio_muted = 0u;
static uint32_t          g_btn_pend = 0u, g_btn_up_pend = 0u;
static uint32_t          g_prev_notes = 0u, g_key_pend = 0u, g_key_up_pend = 0u;

volatile struct {
    uint32_t magic;
    uint32_t pending;
    uint32_t failed;
} mtr_boot_guard __attribute__((section(".noinit")));

static void fmt_hex8(char *dst, uint32_t v)
{
    static const char H[16] = "0123456789ABCDEF";
    for (int i = 7; i >= 0; --i) dst[7 - i] = H[(v >> (i * 4)) & 0xFu];
    dst[8] = '\0';
}

static void fmt_kv_hex(char *dst, const char *label, uint32_t v)
{
    while (*label) *dst++ = *label++;
    fmt_hex8(dst, v);
}

static void mtr_fm1_show_banner(const char *title, const char *sub, uint16_t bg)
{
    mtr_gfx_t g;
    mtr_gfx_init(&g, g_fb);
    mtr_gfx_fill_rect(&g, 0u, 0u, MTR_DISP_W, MTR_DISP_H, bg);
    mtr_gfx_draw_rect(&g, 8u, 76u, 224u, 88u, 0xFFFFu);
    mtr_gfx_draw_text(&g, 18u, 96u, title, 0xFFFFu, bg, 1u);
    mtr_gfx_draw_text(&g, 18u, 124u, sub, 0xFE68u, bg, 1u);
    (void)fm1_lcd_blit(0u, 0u, MTR_DISP_W, MTR_DISP_H, g_fb, MTR_DISP_W * MTR_DISP_H);
}

static void mtr_audio_silence_dma(void)
{
    g_audio_muted = 1u;
    g_master_current = 0.0f;
    for (uint32_t i = 0u; i < 2u * FM1_HALF_WORDS; ++i) g_dma_buf[i] = 0;
    __asm__ volatile("csync" ::: "memory");
}

static void fm1_fault(const fm1_crash_t *c)
{
    fm1_audio_stop();
    if (!(FM1_LCD_SPI_CON & 1u)) (void)fm1_lcd_init();
    fm1_lcd_backlight(1u);
    mtr_gfx_t g;
    char line[32];
    const uint16_t bg = 0x8000u;
    mtr_gfx_init(&g, g_fb);
    mtr_gfx_fill_rect(&g, 0u, 0u, MTR_DISP_W, MTR_DISP_H, bg);
    mtr_gfx_draw_text(&g, 16u, 12u, "MOONTRAP FAULT", 0xFFFFu, bg, 2u);
    if (c) {
        fmt_kv_hex(line, "VEC: ", c->vec); mtr_gfx_draw_text(&g, 16u, 44u, line, 0xFFE0u, bg, 1u);
        fmt_kv_hex(line, "PC : ", c->pc);  mtr_gfx_draw_text(&g, 16u, 62u, line, 0xFFFFu, bg, 1u);
        fmt_kv_hex(line, "RET: ", c->rets);mtr_gfx_draw_text(&g, 16u, 80u, line, 0xFFFFu, bg, 1u);
        fmt_kv_hex(line, "EMU: ", c->emu); mtr_gfx_draw_text(&g, 16u, 98u, line, 0x07FFu, bg, 1u);
        fmt_kv_hex(line, "SP : ", c->sp);  mtr_gfx_draw_text(&g, 16u, 116u, line, 0xFFFFu, bg, 1u);
    }
    mtr_gfx_draw_text(&g, 16u, 206u, "REBOOTING...", 0xFFE0u, bg, 1u);
    (void)fm1_lcd_blit(0u, 0u, MTR_DISP_W, MTR_DISP_H, g_fb, MTR_DISP_W * MTR_DISP_H);
    for (uint32_t i = 0u; i < 60u; ++i) { fm1_wdt_feed(); fm1_delay_ms(50u); }
    fm1_clock_restore();
    fm1_reboot();
}

static uint32_t ota_now_ms(void) { return g_ms; }
static void ota_idle(void) { fm1_wdt_feed(); }
static int ota_in_area(uint32_t off, uint32_t n) { return FL_IN(off, n, OTA_AREA, OTA_AREA + OTA_AREA_LEN); }
static int ota_erase(uint32_t off)
{
    uint32_t took = 0u;
    if (!ota_in_area(off, 0x1000u) || (off & 0xFFFu)) return -8;
    mtr_audio_silence_dma();
    return fl_erase4k(off, &took);
}
static int ota_prog(uint32_t off, const void *p, uint32_t n)
{
    if (!ota_in_area(off, n)) return -8;
    return fl_write(off, (const uint8_t *)p, n);
}
static int ota_fread(uint32_t off, void *p, uint32_t n) { return fl_read(off, (uint8_t *)p, n); }
static void ota_show(uint32_t step, int32_t code)
{
    fm1_lcd_fill_rect(0u, 208u, 240u, 20u, 0x0000u);
    if (step < 9u) {
        uint32_t w = (step > 6u ? 6u : step) * 40u;
        if (w > 0u) fm1_lcd_fill_rect(0u, 208u, w, 20u, 0xFE68u);
    } else {
        fm1_lcd_fill_rect(0u, 208u, 240u, 20u, code == 1 ? 0x07E0u : 0xF800u);
    }
}
static void ota_commit(const uint8_t *parm)
{
    mtr_boot_guard.pending = 0u;
    mtr_boot_guard.failed = 0u;
    usb_detach();
    fm1_delay_ms(30u);
    fm1_clock_restore();
    fm1_enter_update(parm);
}

void fm1_cstart(void)
{
    fm1_time_init();
    fm1_wdt_arm(0x0Du);
    if (mtr_boot_guard.magic == MTR_PROJECT_MAGIC) {
        if (mtr_boot_guard.pending) mtr_boot_guard.failed++;
        if (mtr_boot_guard.failed >= 2u) {
            mtr_boot_guard.pending = 0u;
            mtr_boot_guard.failed = 0u;
            fm1_clock_restore();
            fm1_enter_uboot();
        }
    } else {
        mtr_boot_guard.magic = MTR_PROJECT_MAGIC;
        mtr_boot_guard.failed = 0u;
    }
    mtr_boot_guard.pending = 1u;

    fm1_irq_init();
    for (uint32_t *p = _bss_start; p < _bss_end; ++p) *p = 0u;
    for (uint32_t *d = _data_start, *s = _data_load; d < _data_end; ++d, ++s) *d = *s;
    for (uint32_t *d = _rt_start, *s = _rt_load; d < _rt_end; ++d, ++s) *d = *s;

    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    (void)main();
    fm1_clock_restore();
    fm1_reboot();
    for (;;) {}
}

/* ==================== AUDIO & TIMER5 ISRs ==================== */

void fm1_alnk0_irq(void)
{
    uint8_t p = fm1_audio_pending();
    fm1_audio_ack_aux(p);
    if (p & FM1_AUDIO_HALF) {
        uint32_t half = fm1_audio_free_half();
        int32_t *dst = g_dma_buf + half * FM1_HALF_WORDS;
        if (g_audio_cb && !g_audio_muted) {
            uint32_t t0 = fm1_ticks();
            if (g_prev_isr_t0 != 0u) {
                uint32_t gap = t0 - g_prev_isr_t0;
                if (gap > g_isr_gap_max) g_isr_gap_max = gap;
            }
            g_prev_isr_t0 = t0;

            g_audio_cb(g_flt_buf, FM1_BLOCK_FRAMES, g_audio_user);
            uint32_t t_dsp = fm1_ticks();

            const float target = g_master_target;
            float level = g_master_current;
            const float diff = target - level;
            if (diff > -1e-4f && diff < 1e-4f) {
                const float scale = 1048575.0f * target;
                for (uint32_t i = 0u; i < FM1_BLOCK_FRAMES; ++i) {
                    dst[2u * i]      = (int32_t)(g_flt_buf[2u * i] * scale);
                    dst[2u * i + 1u] = (int32_t)(g_flt_buf[2u * i + 1u] * scale);
                }
            } else {
                const float inc = diff * (1.0f / (float)FM1_BLOCK_FRAMES);
                for (uint32_t i = 0u; i < FM1_BLOCK_FRAMES; ++i) {
                    level += inc;
                    float scale = 1048575.0f * level;
                    dst[2u * i]      = (int32_t)(g_flt_buf[2u * i] * scale);
                    dst[2u * i + 1u] = (int32_t)(g_flt_buf[2u * i + 1u] * scale);
                }
            }
            g_master_current = target;
            fm1_audio_ack_half();

            uint32_t t_end = fm1_ticks();
            uint32_t dt = t_end - t0;
            uint32_t dt_dsp = t_dsp - t0;
            uint32_t pct = dt >= 3u * FM1_PERIOD_TICKS ? 255u : (dt * 100u) / FM1_PERIOD_TICKS;
            uint32_t pct_dsp = dt_dsp >= 3u * FM1_PERIOD_TICKS ? 255u : (dt_dsp * 100u) / FM1_PERIOD_TICKS;
            uint32_t bin = (dt * 32u) / FM1_PERIOD_TICKS;
            if (bin > 63u) bin = 63u;
            g_tick_hist[bin]++;
            g_audio_blocks++;
            if (dt >= FM1_PERIOD_TICKS) ++g_audio_late;
            if (pct > g_cpu_peak) g_cpu_peak = (uint8_t)(pct > 255u ? 255u : pct);
            if (pct_dsp > g_dsp_peak) g_dsp_peak = (uint8_t)(pct_dsp > 255u ? 255u : pct_dsp);
            g_cpu_load = (uint8_t)(pct > 255u ? 255u : pct);
            return;
        } else {
            for (uint32_t i = 0u; i < FM1_HALF_WORDS; ++i) dst[i] = 0;
        }
        fm1_audio_ack_half();
    }
}

void fm1_timer5_irq(void)
{
    static uint32_t sub_ms = 0u, sub_usb = 0u;
    fm1_timer5_ack();
    fm1_input_tick();
    if (++sub_ms >= 10u) { sub_ms = 0u; g_ms++; }
    if (++sub_usb >= 5u) { sub_usb = 0u; usb_poll(); }
}

/* ==================== HAL INTERFACE IMPLEMENTATION ==================== */

uint32_t mtr_hal_audio_sample_rate(void) { return FM1_AUDIO_RATE; }

bool mtr_hal_audio_start(mtr_audio_cb_t cb, uint32_t sample_rate, uint32_t block_frames, void *user)
{
    (void)sample_rate; (void)block_frames;
    g_audio_cb = cb;
    g_audio_user = user;
    g_audio_muted = 0u;
    for (uint32_t i = 0u; i < 2u * FM1_HALF_WORDS; ++i) g_dma_buf[i] = 0;
    g_audio_last_rc = fm1_audio_init_checked(g_dma_buf, sizeof(g_dma_buf) / sizeof(g_dma_buf[0]),
                                             FM1_HALF_WORDS, FM1_AUDIO_RATE, isr_alnk0, 3u);
    return (g_audio_last_rc == FM1_AUDIO_OK);
}

void mtr_hal_audio_stop(void)
{
    fm1_audio_stop();
}

static const uint8_t k_enc_map[7] = { 6, 4, 0, 1, 2, 3, 5 };

bool mtr_hal_input_poll(mtr_input_event_t *out_evt)
{
    if (!out_evt) return false;
    uint32_t released = 0u;
    g_btn_pend |= fm1_input_edges(&released);
    g_btn_up_pend |= released;
    if (g_btn_pend) {
        for (uint16_t b = 0u; b < 14u; ++b) if (g_btn_pend & (1u << b)) {
            g_btn_pend &= ~(1u << b);
            out_evt->type = MTR_EVT_BTN_DOWN; out_evt->code = b;
            out_evt->value = 1; out_evt->time_us = mtr_hal_time_us(); return true;
        }
        g_btn_pend = 0u;
    }
    if (g_btn_up_pend) {
        for (uint16_t b = 0u; b < 14u; ++b) if (g_btn_up_pend & (1u << b)) {
            g_btn_up_pend &= ~(1u << b);
            out_evt->type = MTR_EVT_BTN_UP; out_evt->code = b;
            out_evt->value = 0; out_evt->time_us = mtr_hal_time_us(); return true;
        }
        g_btn_up_pend = 0u;
    }
    uint32_t notes = fm1_in.notes;
    g_key_pend |= fm1_input_note_edges() | (notes & ~g_prev_notes);
    g_key_up_pend |= (g_prev_notes & ~notes);
    g_prev_notes = notes;
    if (g_key_pend) {
        for (uint16_t k = 0u; k < 27u; ++k) if (g_key_pend & (1u << k)) {
            g_key_pend &= ~(1u << k);
            out_evt->type = MTR_EVT_KEY_DOWN; out_evt->code = k;
            out_evt->value = 1; out_evt->time_us = mtr_hal_time_us(); return true;
        }
        g_key_pend = 0u;
    }
    if (g_key_up_pend) {
        for (uint16_t k = 0u; k < 27u; ++k) if (g_key_up_pend & (1u << k)) {
            g_key_up_pend &= ~(1u << k);
            out_evt->type = MTR_EVT_KEY_UP; out_evt->code = k;
            out_evt->value = 0; out_evt->time_us = mtr_hal_time_us(); return true;
        }
        g_key_up_pend = 0u;
    }
    for (uint16_t e = 0u; e < FM1_NENC; ++e) {
        int32_t d = fm1_enc_take(e);
        if (d != 0) {
            out_evt->type = MTR_EVT_ENC_DELTA; out_evt->code = k_enc_map[e];
            out_evt->value = (int16_t)d; out_evt->time_us = mtr_hal_time_us(); return true;
        }
    }
    return false;
}

void mtr_hal_led_set_level(uint16_t id, uint8_t level)
{
    static uint8_t prev[FM1_NKEY], ready;
    if (!ready) { for (unsigned i = 0u; i < FM1_NKEY; ++i) prev[i] = 255u; ready = 1u; }
    if (id >= FM1_NKEY || prev[id] == level) return;
    prev[id] = level;
    for (unsigned p = 0u; p < FM1_NCOL; ++p) for (unsigned r = 1u; r < 5u; ++r) {
        if (FM1_KEYMAP[r][p] != (int8_t)id) continue;
        uint8_t bit = (uint8_t)(1u << r);
        fm1_led[p] &= (uint8_t)~bit; fm1_led_dim[p] &= (uint8_t)~bit;
        fm1_led_mid[p] &= (uint8_t)~bit; fm1_led_breath[p] &= (uint8_t)~bit;
        if (level == 1u) fm1_led_dim[p] |= bit;
        else if (level == 2u) fm1_led_mid[p] |= bit;
        else if (level >= 3u) fm1_led[p] |= bit;
        return;
    }
}

uint16_t *mtr_hal_display_framebuffer(void) { return g_fb; }
void mtr_hal_display_flush_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    if (w == 0u || h == 0u || x >= MTR_DISP_W || y >= MTR_DISP_H) return;
    if ((uint32_t)x + w > MTR_DISP_W) w = (uint16_t)(MTR_DISP_W - x);
    if ((uint32_t)y + h > MTR_DISP_H) h = (uint16_t)(MTR_DISP_H - y);
    int rc = 0;
    if ((x == 0u && w == MTR_DISP_W) || (h > 1u && w >= 128u)) {
        rc = fm1_lcd_blit(0u, y, MTR_DISP_W, h, &g_fb[(uint32_t)y * MTR_DISP_W], (uint32_t)MTR_DISP_W * (uint32_t)h);
    } else {
        for (uint16_t r = 0u; r < h; ++r) {
            rc = fm1_lcd_blit(x, (uint16_t)(y + r), w, 1u, &g_fb[(uint32_t)(y + r) * MTR_DISP_W + x], w);
            if (rc == -1) break;
        }
    }
    if (rc == -1) (void)fm1_lcd_init();
}

size_t mtr_hal_midi_send(mtr_midi_port_t port, const uint8_t *data, size_t len)
{
    if (!data || len == 0u || port == MTR_MIDI_TRS) return 0u;
    if (!usb_midi_out_ready()) { g_midi_tx_drops++; return 0u; }
    size_t i = 0u;
    while (i < len) {
        uint8_t st = data[i];
        uint32_t pkt = 0u;
        if (st >= 0xF8u) { pkt = 0xFu | ((uint32_t)st << 8); i += 1u; }
        else if (st >= 0x80u && st < 0xF0u) {
            uint8_t cin = (uint8_t)(st >> 4);
            size_t ml = (cin == 0xCu || cin == 0xDu) ? 2u : 3u;
            if (i + ml > len) break;
            pkt = (uint32_t)cin | ((uint32_t)st << 8) | ((uint32_t)data[i + 1u] << 16);
            if (ml == 3u) pkt |= ((uint32_t)data[i + 2u] << 24);
            i += ml;
        } else break;
        if (!midi_out_try(pkt)) { g_midi_tx_drops++; break; }
    }
    return i;
}

size_t mtr_hal_midi_recv(mtr_midi_port_t port, uint8_t *buf, size_t max_len)
{
    if (!buf || max_len == 0u) return 0u;
    size_t out = 0u;
    if (port == MTR_MIDI_USB) {
        while (mi_r != mi_w) {
            uint32_t pkt = midi_in_q[mi_r % MQ];
            uint32_t cin = pkt & 0x0Fu;
            size_t need = (cin == 0xFu) ? 1u : ((cin == 0xCu || cin == 0xDu) ? 2u : ((cin >= 8u && cin <= 0xEu) ? 3u : 0u));
            if (need == 0u) { mi_r++; continue; }
            if (out + need > max_len) break;
            buf[out++] = (uint8_t)((pkt >> 8) & 0xFFu);
            if (need >= 2u) buf[out++] = (uint8_t)((pkt >> 16) & 0xFFu);
            if (need >= 3u) buf[out++] = (uint8_t)((pkt >> 24) & 0xFFu);
            RING_PUBLISH();
            mi_r++;
        }
        return out;
    }
    if (port == MTR_MIDI_TRS) {
        uint32_t got = fm1_uart1_rx_take();
        g_trs_w += got;
        if (g_trs_w - g_trs_r > sizeof(g_trs_ring)) {
            g_midi_rx_drops += (g_trs_w - g_trs_r) - (uint32_t)sizeof(g_trs_ring);
            g_trs_r = g_trs_w - (uint32_t)sizeof(g_trs_ring);
        }
        while (g_trs_r != g_trs_w && out < max_len) {
            buf[out++] = g_trs_ring[g_trs_r & (sizeof(g_trs_ring) - 1u)];
            g_trs_r++;
        }
        return out;
    }
    return 0u;
}

bool mtr_fm1_midi_consume_panic(void)
{
    bool panic = false;
    if (midi_usb_lost) { midi_usb_lost = 0u; panic = true; }
    if (midi_in_overflow) { midi_in_overflow = 0u; mi_r = mi_w; g_midi_rx_drops++; panic = true; }
    return panic;
}

/* Isolated Flash partition for MOONTRAP (FM-1_713): 0x0D7000..0x0DF000 (2 x 16 KiB A/B slots)
 * Zero collision with MoonAcid (0x097000), MoonLoFi (0x0B1000), MoonDrum (0x0C3000) or FL_OTA (0x0E0000)! */
#define FM1_SLOT_BASE 0x0A7000u
#define FM1_SLOT_SIZE (16u * 1024u)

size_t mtr_hal_storage_sector_size(void) { return 4096u; }
size_t mtr_hal_storage_slot_count(void) { return 2u; }
bool mtr_hal_storage_read(uint32_t slot, uint32_t off, void *dst, size_t len)
{
    if (slot >= 2u || !g_flash_ok || !dst || off + len > FM1_SLOT_SIZE) return false;
    return fl_read(FM1_SLOT_BASE + slot * FM1_SLOT_SIZE + off, (uint8_t *)dst, (uint32_t)len) == 0;
}
bool mtr_hal_storage_erase_slot(uint32_t slot)
{
    if (slot >= 2u || !g_flash_ok) return false;
    mtr_audio_silence_dma();
    uint32_t took = 0u;
    bool ok = true;
    for (uint32_t off = 0u; off < FM1_SLOT_SIZE; off += 4096u) {
        if (fl_erase4k(FM1_SLOT_BASE + slot * FM1_SLOT_SIZE + off, &took) != 0) { ok = false; break; }
    }
    g_audio_muted = 0u;
    return ok;
}
bool mtr_hal_storage_write(uint32_t slot, uint32_t off, const void *src, size_t len)
{
    if (slot >= 2u || !g_flash_ok || !src || off + len > FM1_SLOT_SIZE) return false;
    mtr_audio_silence_dma();
    bool ok = (fl_write(FM1_SLOT_BASE + slot * FM1_SLOT_SIZE + off, (const uint8_t *)src, (uint32_t)len) == 0);
    g_audio_muted = 0u;
    return ok;
}

uint32_t mtr_hal_time_us(void) { return g_ms * 1000u; }
uint32_t mtr_hal_cycles_now(void) { return fm1_ticks(); }
uint8_t  mtr_hal_cpu_load_pct(void) { return g_cpu_load; }
uint32_t mtr_fm1_audio_late(void) { return g_audio_late; }
uint8_t  mtr_fm1_cpu_peak(void) { return g_cpu_peak; }
uint8_t  mtr_fm1_dsp_peak(void) { return g_dsp_peak; }

void mtr_fm1_bsp_boot_init(void)
{
    for (uint32_t t = 0u; t < 3u; ++t) {
        fm1_vdc14_raise(7u); fm1_sysvdd_raise(15u);
        if (fm1_vdc14() == 7u && fm1_sysvdd() == 15u) break;
    }
    (void)fm1_power_stock();
    (void)fm1_clock_stock();
    {
        uint32_t id = fl_jedec();
        g_jedec_id = id;
        g_flash_ok = (id == 0x856014u || id == 0xB36014u) ? 1u : 0u;
        if (g_flash_ok) {
            ota_boot_cleanup();
            g_audio_muted = 0u;
            (void)fl_plain_window_init();
        }
    }
    (void)fm1_lcd_init();
    fm1_input_init();
    fm1_uart1_midi_init(g_trs_ring, (uint32_t)sizeof(g_trs_ring)); /* BEFORE fm1_timer5_start() */
    fm1_adc_init();
    fm1_an.con = 0u;
    int32_t initial = fm1_adc_read(FM1_ADC_MASTER);
    if (initial >= 0) master_accept((uint16_t)initial);
}

void mtr_fm1_start_irqs(void)
{
    usb_start();
    fm1_timer5_start(isr_timer5, 4u);
    fm1_guard_lock_top();
    fm1_lcd_backlight(1u);
    fm1_irq_enable_all();

    fm1_delay_ms(30u);
    if (fm1_in.buttons & (1u << 13)) {
        mtr_fm1_show_banner("UPDATE MODE (REC)", "ENTERING UBOOT...", 0x001Fu);
        fm1_delay_ms(300u);
        mtr_boot_guard.pending = 0u; mtr_boot_guard.failed = 0u;
        usb_detach(); fm1_delay_ms(30u); fm1_clock_restore(); fm1_enter_uboot();
    }
}

void mtr_fm1_show_audio_err(void)
{
    char sub[32]; fmt_kv_hex(sub, "RC:", (uint32_t)g_audio_last_rc);
    mtr_fm1_show_banner("AUDIO INIT WARN", sub, 0x8200u);
    for (uint32_t i = 0u; i < 20u; ++i) { fm1_wdt_feed(); fm1_delay_ms(50u); }
}

static void master_poll(uint32_t now)
{
    if (g_master_adc_pending) {
        if (fm1_adc_done()) {
            master_accept((uint16_t)fm1_adc_take());
            g_master_adc_pending = 0u; g_master_last_valid = now;
        } else if (now - g_master_last_poll >= 10u) {
            fm1_adc_abort(); g_master_adc_pending = 0u;
        }
    } else if (now - g_master_last_poll >= 10u) {
        g_master_last_poll = now;
        fm1_adc_start(FM1_ADC_MASTER, FM1_ADC_CON_SDK);
        g_master_adc_pending = 1u;
    }
    if (now - g_master_last_valid >= 500u) g_master_target = 0.0f;
}

void mtr_fm1_housekeeping(void)
{
    static uint32_t last_wdt_ms = 0u;
    uint32_t now = g_ms;
    master_poll(now);
    if (now - last_wdt_ms >= 100u) {
        last_wdt_ms = now;
        fm1_wdt_feed();
    }
    usb_retry(now);
    ota_service();
    if (!g_boots_ok && now >= 2000u) {
        g_boots_ok = 1u;
        mtr_boot_guard.pending = 0u;
        mtr_boot_guard.failed = 0u;
    }
    if (usb.uboot_req) {
        usb.uboot_req = 0u;
        mtr_audio_silence_dma();
        mtr_boot_guard.pending = 0u;
        mtr_boot_guard.failed = 0u;
        usb_detach();
        fm1_delay_ms(30u);
        fm1_clock_restore();
        fm1_enter_uboot();
    }
    if (usb.ota_req) {
        usb.ota_req = 0u;
        if (g_flash_ok) {
            mtr_audio_silence_dma();
            ota_session();
            g_audio_muted = 0u;
        }
    }
}

void mtr_fm1_wait_tick(void)
{
    uint32_t t = g_ms;
    while (g_ms == t) {
        __asm__ volatile("" ::: "memory");
    }
}
