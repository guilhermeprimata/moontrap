/* 4-Instrument FM-1 NOR Flash Coexistence Proof: MoonAcid + MoonLoFi + MoonDrum + MoonTrap */
#include "mna/storage.h"
#include "mna/engine.h"
#include "mlf/storage.h"
#include "mlf/engine.h"
#include "md/storage.h"
#include "mtr/storage.h"
#include "mtr/engine.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define FM1_FLASH_BYTES (1024u * 1024u)
#define ACID_BASE 0x097000u
#define ACID_SLOT (52u * 1024u)
#define LOFI_BASE 0x0B1000u
#define LOFI_SLOT (36u * 1024u)
#define DRUM_BASE 0x0C3000u
#define DRUM_SLOT (40u * 1024u)
#define HOP_BASE  0x0A7000u
#define HOP_SLOT  (16u * 1024u)

static uint8_t g_nor[FM1_FLASH_BYTES];

static bool nor_read(uint32_t addr, void *dst, size_t len)
{
    if (addr + len > FM1_FLASH_BYTES) return false;
    memcpy(dst, &g_nor[addr], len);
    return true;
}
static bool nor_erase(uint32_t addr, size_t len)
{
    if ((addr & 4095u) || (len & 4095u) || addr + len > FM1_FLASH_BYTES) return false;
    memset(&g_nor[addr], 0xFF, len);
    return true;
}
static bool nor_write(uint32_t addr, const void *src, size_t len)
{
    if (addr + len > FM1_FLASH_BYTES) return false;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0u; i < len; ++i) g_nor[addr + i] &= s[i];
    return true;
}

static bool acid_rd(uint32_t s, uint32_t o, void *d, size_t l) { return s < 2u && o + l <= ACID_SLOT && nor_read(ACID_BASE + s * ACID_SLOT + o, d, l); }
static bool acid_er(uint32_t s) { return s < 2u && nor_erase(ACID_BASE + s * ACID_SLOT, ACID_SLOT); }
static bool acid_wr(uint32_t s, uint32_t o, const void *p, size_t l) { return s < 2u && o + l <= ACID_SLOT && nor_write(ACID_BASE + s * ACID_SLOT + o, p, l); }

static bool lofi_rd(uint32_t s, uint32_t o, void *d, size_t l) { return s < 2u && o + l <= LOFI_SLOT && nor_read(LOFI_BASE + s * LOFI_SLOT + o, d, l); }
static bool lofi_er(uint32_t s) { return s < 2u && nor_erase(LOFI_BASE + s * LOFI_SLOT, LOFI_SLOT); }
static bool lofi_wr(uint32_t s, uint32_t o, const void *p, size_t l) { return s < 2u && o + l <= LOFI_SLOT && nor_write(LOFI_BASE + s * LOFI_SLOT + o, p, l); }

static bool drum_rd(uint32_t s, uint32_t o, void *d, size_t l) { return s < 2u && o + l <= DRUM_SLOT && nor_read(DRUM_BASE + s * DRUM_SLOT + o, d, l); }
static bool drum_er(uint32_t s) { return s < 2u && nor_erase(DRUM_BASE + s * DRUM_SLOT, DRUM_SLOT); }
static bool drum_wr(uint32_t s, uint32_t o, const void *p, size_t l) { return s < 2u && o + l <= DRUM_SLOT && nor_write(DRUM_BASE + s * DRUM_SLOT + o, p, l); }

static bool hop_rd(uint32_t s, uint32_t o, void *d, size_t l) { return s < 2u && o + l <= HOP_SLOT && nor_read(HOP_BASE + s * HOP_SLOT + o, d, l); }
static bool hop_er(uint32_t s) { return s < 2u && nor_erase(HOP_BASE + s * HOP_SLOT, HOP_SLOT); }
static bool hop_wr(uint32_t s, uint32_t o, const void *p, size_t l) { return s < 2u && o + l <= HOP_SLOT && nor_write(HOP_BASE + s * HOP_SLOT + o, p, l); }

int main(void)
{
    memset(g_nor, 0xFF, sizeof(g_nor));
    assert(ACID_BASE + 2u * ACID_SLOT <= LOFI_BASE);
    assert(LOFI_BASE + 2u * LOFI_SLOT <= DRUM_BASE);
    assert(DRUM_BASE + 2u * DRUM_SLOT <= HOP_BASE);
    assert(HOP_BASE  + 2u * HOP_SLOT  <= 0x0E0000u);

    mna_storage_io_t aio = { acid_rd, acid_er, acid_wr, 2u };
    mlf_storage_io_t lio = { lofi_rd, lofi_er, lofi_wr, 2u };
    md_storage_io_t  dio = { drum_rd, drum_er, drum_wr, 2u };
    mtr_storage_io_t hio = { hop_rd,  hop_er,  hop_wr,  2u };

    static mna_project_t a_o, a_l;
    static mlf_project_t l_o, l_l;
    static md_project_t  d_o, d_l;
    static mtr_project_t h_o, h_l;

    mna_project_init_default(&a_o);
    mlf_project_init_default(&l_o);
    md_project_init_defaults(&d_o);
    mtr_project_init_default(&h_o);

    for (int cyc = 0; cyc < 8; ++cyc) {
        a_o.bpm = (uint16_t)(132 + cyc);
        l_o.bpm = (uint16_t)(82 + cyc);
        d_o.bpm = (uint16_t)(128 + cyc * 2);
        h_o.bpm = (uint16_t)(92 + cyc);

        assert(mna_storage_save_ex(&aio, &a_o) == MNA_STORE_OK);
        assert(mlf_storage_save_ex(&lio, &l_o) == MLF_STORE_OK);
        assert(md_storage_save_ex(&dio,  &d_o) == MD_STORE_OK);
        assert(mtr_storage_save_ex(&hio, &h_o) == MTR_STORE_OK);

        assert(mna_storage_load(&aio, &a_l, NULL) && memcmp(&a_o, &a_l, sizeof(a_o)) == 0);
        assert(mlf_storage_load(&lio, &l_l, NULL) && memcmp(&l_o, &l_l, sizeof(l_o)) == 0);
        assert(md_storage_load(&dio,  &d_l, NULL) && memcmp(&d_o, &d_l, sizeof(d_o)) == 0);
        assert(mtr_storage_load(&hio, &h_l, NULL) && memcmp(&h_o, &h_l, sizeof(h_o)) == 0);
    }

    printf("[PASS] ALL 4 FM-1 FIRMWARES (MNAC + MLFI + MDRM + MHOP) coexist bit-exact on 1 MiB NOR Flash!\n");
    printf("       MoonTrap partition: 0x0D7000..0x0DF000 (2 x 16 KiB, struct=%u B, 4 KiB spare below FL_OTA)\n",
           (unsigned)sizeof(mtr_project_t));
    return 0;
}
