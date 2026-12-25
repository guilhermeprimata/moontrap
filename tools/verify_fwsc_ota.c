/* Host end-to-end verifier: runs the REAL felucca-bsp chip/ota.c ota_stage()
 * against a built .fwsc package (never touches hardware). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FELUCCA_ID "FM-1_701"
#define OTA_FLASH_ID() 0x856014u

static uint8_t  g_logical[2 * 1024 * 1024];
static size_t   g_logical_len = 0;
static uint8_t  g_flash[1024 * 1024];
static uint8_t  g_rx_buf[1024];
static uint32_t g_rx_len = 0;
static int      g_rx_ready = 0;
static uint32_t g_fake_ms = 0;
static int      g_last_step = 0;
static int32_t  g_last_code = 0;

/* Forward declarations for hooks used by chip/ota.c */
static int      ota_wire_send(const uint8_t *p, uint32_t n);
static int      ota_frame_get(const uint8_t **p, uint32_t *n);
static void     ota_frame_done(void);
static uint32_t ota_now_ms(void) { return ++g_fake_ms; }
static void     ota_idle(void) {}
static int      ota_erase(uint32_t off) {
    if (off + 0x1000u > sizeof(g_flash) || (off & 0xFFFu)) return -8;
    memset(g_flash + off, 0xFF, 0x1000u);
    return 0;
}
static int ota_prog(uint32_t off, const void *p, uint32_t n) {
    if (off + n > sizeof(g_flash)) return -8;
    memcpy(g_flash + off, p, n);
    return 0;
}
static int ota_fread(uint32_t off, void *p, uint32_t n) {
    if (off + n > sizeof(g_flash)) return -8;
    memcpy(p, g_flash + off, n);
    return 0;
}
static void ota_show(uint32_t step, int32_t code) {
    g_last_step = (int)step;
    g_last_code = code;
}
static void ota_commit(const uint8_t *parm) { (void)parm; }

#include "ota.c"

static int ota_wire_send(const uint8_t *p, uint32_t n) {
    if (n < 2 || p[0] != 0xF0 || p[n - 1] != 0xF7) return -1;
    uint8_t dec[64];
    uint32_t d = ota_unpack7(p + 1, n - 2, dec, sizeof(dec));
    if (d != 15u || dec[0] != 0u || dec[1] != 0x59u || dec[2] != 0x30u) return -1;

    uint8_t fl = dec[6];
    uint32_t addr = ota_rd32(dec + 7);
    uint32_t len = ota_rd24(dec + 11);

    uint8_t resp[640];
    resp[0] = 0x00u;
    resp[1] = 0x59u;
    resp[2] = 0x30u;
    uint32_t body_len = len + 8u;
    resp[3] = (uint8_t)(body_len & 0xFFu);
    resp[4] = (uint8_t)((body_len >> 8) & 0xFFu);
    resp[5] = (uint8_t)((body_len >> 16) & 0xFFu);
    resp[6] = fl;
    ota_wr32(resp + 7, addr);
    resp[11] = (uint8_t)(len & 0xFFu);
    resp[12] = (uint8_t)((len >> 8) & 0xFFu);
    resp[13] = (uint8_t)((len >> 16) & 0xFFu);

    if (addr == 0xE0000000u && len == 8u) {
        memcpy(resp + 14, "success", 8);
    } else {
        if (addr + len > g_logical_len || len > 512u) {
            fprintf(stderr, "verify_fwsc_ota: out-of-range read addr=0x%x len=%u (max %zu)\n",
                    addr, len, g_logical_len);
            return -1;
        }
        memcpy(resp + 14, g_logical + addr, len);
    }

    uint32_t sum = 0u;
    for (uint32_t i = 6u; i < 14u + len; ++i) sum += resp[i];
    resp[14u + len] = (uint8_t)~sum;

    g_rx_len = ota_pack7(resp, 15u + len, g_rx_buf);
    g_rx_ready = 1;
    return 0;
}

static int ota_frame_get(const uint8_t **p, uint32_t *n) {
    if (!g_rx_ready) return 0;
    *p = g_rx_buf;
    *n = g_rx_len;
    return 1;
}

static void ota_frame_done(void) { g_rx_ready = 0; }

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <firmware.fwsc>\n", argv[0]);
        return 2;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 20 * 0x30 || (size_t)sz > sizeof(g_logical)) {
        fprintf(stderr, "invalid .fwsc size: %ld\n", sz);
        fclose(f);
        return 2;
    }
    uint8_t *raw = (uint8_t *)malloc((size_t)sz);
    if (!raw || fread(raw, 1, (size_t)sz, f) != (size_t)sz) {
        fclose(f);
        free(raw);
        return 2;
    }
    fclose(f);

    /* Strip 20 marker bytes (1 after each 0x2F-byte block) -> logical UFW image */
    char product[24];
    size_t plen = 0;
    g_logical_len = 0;
    for (int i = 0; i < 20; ++i) {
        memcpy(g_logical + g_logical_len, raw + i * 0x30, 0x2F);
        g_logical_len += 0x2F;
        uint8_t m = raw[i * 0x30 + 0x2F];
        if (m != 0x7Du && plen < sizeof(product) - 1) {
            product[plen++] = (char)((m - i - 1) & 0xFF);
        }
    }
    product[plen] = '\0';
    size_t tail = (size_t)sz - 20u * 0x30u;
    memcpy(g_logical + g_logical_len, raw + 20u * 0x30u, tail);
    g_logical_len += tail;
    free(raw);

    memset(g_flash, 0xFF, sizeof(g_flash));
    int rc = ota_stage();
    if (rc != 0) {
        fprintf(stderr, "FAIL: felucca-bsp chip/ota.c ota_stage() returned %d (step=%d, product=%s)\n",
                rc, g_last_step, product);
        return 1;
    }
    printf("PASS: %s (product=%s, logical=%zu B) passed real chip/ota.c ota_stage()!\n",
           argv[1], product, g_logical_len);
    return 0;
}
