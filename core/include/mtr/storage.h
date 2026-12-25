#ifndef MTR_STORAGE_H
#define MTR_STORAGE_H

#include "mtr/types.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    bool   (*read)(uint32_t slot, uint32_t offset, void *dst, size_t len);
    bool   (*erase_slot)(uint32_t slot);
    bool   (*write)(uint32_t slot, uint32_t offset, const void *src, size_t len);
    uint32_t slot_count;
} mtr_storage_io_t;

typedef enum {
    MTR_STORE_OK = 0,
    MTR_STORE_ERR_IO,
    MTR_STORE_ERR_CRC,
    MTR_STORE_ERR_FOREIGN, /* Slot belongs to MoonAcid / MoonLoFi / MoonDrum */
    MTR_STORE_ERR_SIZE
} mtr_storage_result_t;

uint32_t mtr_crc32(const void *data, size_t len);

bool                 mtr_storage_load(const mtr_storage_io_t *io, mtr_project_t *out_proj, uint32_t *out_seq_gen);
mtr_storage_result_t mtr_storage_save_ex(const mtr_storage_io_t *io, const mtr_project_t *proj);

/* 7-bit MIDI SysEx project backup & restore */
size_t mtr_sysex_encode(const mtr_project_t *proj, uint8_t *dst, size_t dst_cap);
bool   mtr_sysex_decode(const uint8_t *src, size_t src_len, mtr_project_t *out_proj);

#endif /* MTR_STORAGE_H */
