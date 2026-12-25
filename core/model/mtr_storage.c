/* MOONTRAP Atomic A/B Flash Storage (0x0D7000..0x0DF000, 2x16 KiB) + 4-Way Foreign Guard + 7-bit SysEx */
#include "mtr/storage.h"
#include <string.h>

typedef struct {
    uint32_t magic;
    uint32_t format_version;
    uint32_t seq_gen;
    uint32_t payload_bytes;
    uint32_t payload_crc32;
} mtr_slot_hdr_t; /* 20 bytes */

/* Compile-time guarantee: project + header fits well inside 16 KiB Flash slot! */
_Static_assert(sizeof(mtr_project_t) + sizeof(mtr_slot_hdr_t) <= 15360u,
               "mtr_project_t exceeds 16 KiB FM-1 isolated Flash slot budget");

uint32_t mtr_crc32(const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < len; ++i) {
        crc ^= p[i];
        for (int b = 0; b < 8; ++b) {
            uint32_t mask = (uint32_t)(-(int32_t)(crc & 1u));
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static bool is_foreign_magic(uint32_t m)
{
    return (m == MTR_FOREIGN_MNAC || m == MTR_FOREIGN_MLFI || m == MTR_FOREIGN_MDRM);
}

static bool validate_slot(const mtr_storage_io_t *io, uint32_t slot, mtr_slot_hdr_t *out_hdr, mtr_project_t *out_proj)
{
    mtr_slot_hdr_t hdr;
    if (!io->read(slot, 0u, &hdr, sizeof(hdr))) return false;
    if (hdr.magic != MTR_PROJECT_MAGIC) return false;
    if (hdr.format_version != MTR_FORMAT_VERSION) return false;
    if (hdr.payload_bytes != (uint32_t)sizeof(mtr_project_t)) return false;

    static mtr_project_t tmp;
    if (!io->read(slot, (uint32_t)sizeof(hdr), &tmp, sizeof(tmp))) return false;
    if (mtr_crc32(&tmp, sizeof(tmp)) != hdr.payload_crc32) return false;

    if (out_hdr) *out_hdr = hdr;
    if (out_proj) *out_proj = tmp;
    return true;
}

bool mtr_storage_load(const mtr_storage_io_t *io, mtr_project_t *out_proj, uint32_t *out_seq_gen)
{
    if (!io || !io->read || !out_proj || io->slot_count == 0u) return false;

    bool found = false;
    uint32_t best_gen = 0u;
    mtr_project_t best_proj;
    memset(&best_proj, 0, sizeof(best_proj));

    for (uint32_t s = 0u; s < io->slot_count; ++s) {
        mtr_slot_hdr_t hdr;
        mtr_project_t cand;
        if (validate_slot(io, s, &hdr, &cand)) {
            if (!found || hdr.seq_gen > best_gen) {
                found = true;
                best_gen = hdr.seq_gen;
                best_proj = cand;
            }
        }
    }
    if (found) {
        *out_proj = best_proj;
        if (out_seq_gen) *out_seq_gen = best_gen;
    }
    return found;
}

mtr_storage_result_t mtr_storage_save_ex(const mtr_storage_io_t *io, const mtr_project_t *proj)
{
    if (!io || !io->read || !io->erase_slot || !io->write || !proj || io->slot_count == 0u) {
        return MTR_STORE_ERR_IO;
    }

    uint32_t best_slot = 0u;
    uint32_t best_gen = 0u;
    bool have_valid = false;
    for (uint32_t s = 0u; s < io->slot_count; ++s) {
        mtr_slot_hdr_t hdr;
        if (validate_slot(io, s, &hdr, NULL)) {
            if (!have_valid || hdr.seq_gen > best_gen) {
                have_valid = true;
                best_gen = hdr.seq_gen;
                best_slot = s;
            }
        }
    }

    uint32_t target_slot = have_valid ? ((best_slot + 1u) % io->slot_count) : 0u;

    /* 4-Way Foreign Flash Guard: NEVER erase a slot holding MoonAcid / MoonLoFi / MoonDrum data! */
    uint32_t cur_magic = 0xFFFFFFFFu;
    if (io->read(target_slot, 0u, &cur_magic, sizeof(cur_magic)) && is_foreign_magic(cur_magic)) {
        return MTR_STORE_ERR_FOREIGN;
    }

    mtr_slot_hdr_t hdr;
    hdr.magic          = MTR_PROJECT_MAGIC;
    hdr.format_version = MTR_FORMAT_VERSION;
    hdr.seq_gen        = have_valid ? (best_gen + 1u) : 1u;
    hdr.payload_bytes  = (uint32_t)sizeof(mtr_project_t);
    hdr.payload_crc32  = mtr_crc32(proj, sizeof(mtr_project_t));

    if (!io->erase_slot(target_slot)) return MTR_STORE_ERR_IO;
    /* Write payload BEFORE header so power cut never leaves a bogus valid header */
    if (!io->write(target_slot, (uint32_t)sizeof(hdr), proj, sizeof(mtr_project_t))) return MTR_STORE_ERR_IO;
    if (!io->write(target_slot, 0u, &hdr, sizeof(hdr))) return MTR_STORE_ERR_IO;

    return MTR_STORE_OK;
}

/* ==================== 7-BIT MIDI SYSEX BACKUP & RESTORE ==================== */
/* Format: F0 7D 'M' 'H' 'O' 'P' 01 <7-bit packed payload + 4-byte CRC32> F7 */

size_t mtr_sysex_encode(const mtr_project_t *proj, uint8_t *dst, size_t dst_cap)
{
    if (!proj || !dst) return 0u;
    const size_t raw_len = sizeof(mtr_project_t) + 4u;
    const size_t groups  = (raw_len + 6u) / 7u;
    const size_t needed  = 7u + groups * 8u + 1u;
    if (dst_cap < needed) return 0u;

    uint32_t crc = mtr_crc32(proj, sizeof(mtr_project_t));
    size_t o = 0u;
    dst[o++] = 0xF0u;
    dst[o++] = 0x7Du; /* Educational / non-commercial manufacturer ID */
    dst[o++] = 'M';
    dst[o++] = 'H';
    dst[o++] = 'O';
    dst[o++] = 'P';
    dst[o++] = (uint8_t)MTR_FORMAT_VERSION;

    const uint8_t *p = (const uint8_t *)proj;
    uint8_t crc_b[4] = {
        (uint8_t)(crc & 0xFFu), (uint8_t)((crc >> 8) & 0xFFu),
        (uint8_t)((crc >> 16) & 0xFFu), (uint8_t)((crc >> 24) & 0xFFu)
    };

    for (size_t i = 0u; i < raw_len; i += 7u) {
        uint8_t msbs = 0u;
        size_t chunk = (raw_len - i < 7u) ? (raw_len - i) : 7u;
        size_t hdr_pos = o++;
        for (size_t k = 0u; k < chunk; ++k) {
            size_t idx = i + k;
            uint8_t byte = (idx < sizeof(mtr_project_t)) ? p[idx] : crc_b[idx - sizeof(mtr_project_t)];
            if (byte & 0x80u) msbs |= (uint8_t)(1u << k);
            dst[o++] = (uint8_t)(byte & 0x7Fu);
        }
        for (size_t k = chunk; k < 7u; ++k) dst[o++] = 0u;
        dst[hdr_pos] = msbs;
    }
    dst[o++] = 0xF7u;
    return o;
}

bool mtr_sysex_decode(const uint8_t *src, size_t src_len, mtr_project_t *out_proj)
{
    if (!src || !out_proj || src_len < 16u) return false;
    if (src[0] != 0xF0u || src[src_len - 1u] != 0xF7u) return false;
    if (src[1] != 0x7Du || src[2] != 'M' || src[3] != 'H' || src[4] != 'O' || src[5] != 'P') return false;
    if (src[6] != (uint8_t)MTR_FORMAT_VERSION) return false;

    const size_t raw_len = sizeof(mtr_project_t) + 4u;
    const size_t groups  = (raw_len + 6u) / 7u;
    if (src_len != 7u + groups * 8u + 1u) return false;

    static mtr_project_t tmp;
    uint8_t *p = (uint8_t *)&tmp;
    uint8_t crc_b[4] = { 0, 0, 0, 0 };

    size_t pos = 7u;
    for (size_t i = 0u; i < raw_len; i += 7u) {
        uint8_t msbs = src[pos++];
        size_t chunk = (raw_len - i < 7u) ? (raw_len - i) : 7u;
        for (size_t k = 0u; k < chunk; ++k) {
            uint8_t byte = (uint8_t)((src[pos + k] & 0x7Fu) | ((msbs & (1u << k)) ? 0x80u : 0x00u));
            size_t idx = i + k;
            if (idx < sizeof(mtr_project_t)) p[idx] = byte;
            else crc_b[idx - sizeof(mtr_project_t)] = byte;
        }
        pos += 7u;
    }

    uint32_t want_crc = (uint32_t)crc_b[0] | ((uint32_t)crc_b[1] << 8) |
                        ((uint32_t)crc_b[2] << 16) | ((uint32_t)crc_b[3] << 24);
    if (tmp.magic != MTR_PROJECT_MAGIC || mtr_crc32(&tmp, sizeof(tmp)) != want_crc) return false;

    *out_proj = tmp;
    return true;
}
