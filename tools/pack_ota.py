#!/usr/bin/env python3
"""Wrap a raw RAM update-loader binary (loader.bin) into the JieLi AC79/WL82
SPL container format (usb_hid_ota.bin) expected by stock FM-1 firmware,
M-UPGRADE, felucca-bsp chip/ota.c, and the JieLi SPL.

Container layout:
  [0x00..0x1F] Outer 32-byte JLFS header:
                 <H crc16(hdr[2:32])
                 <H crc16(inner_hdr + lz4_blocks)
                 <I offset = 0x20
                 <I size   = len(inner_hdr + lz4_blocks)  (<= 0x4E00)
                 <B flags  = 0x41
                 <B resvd  = 0x00
                 <H index  = 0x0000
                 16s name  = b"usb_hid_ota.bin\\0"
  [0x20..0x3F] Inner 32-byte loader header:
                 <H crc16(hdr[2:32])
                 <H crc16(raw_loader_bin)
                 <I uncompressed_size = len(raw_loader_bin) (<= 0x14000)
                 <I load_addr         = 0x01C0A800
                 <I flags             = 0
                 16s name             = b"usb_hid_ota.bin\\0"
  [0x40..]     Sequence of 4096-byte LZ4 raw blocks:
                 <I compressed_len (<= 4096)
                 <I raw_len        (4096 except final block)
                 bytes[compressed_len]
"""
import argparse
import binascii
import struct
import sys
from pathlib import Path

LOADER_LOAD_ADDR = 0x01C0A800
LOADER_MAX_RAW = 0x14000
OTA_MAX_BODY = 0x4E00  # OTA_AREA_LEN (0x5000) - 0x200 (matches chip/ota.c)
BLOCK_SIZE = 4096
CONTAINER_NAME = b"usb_hid_ota.bin\x00"
LOADER_MARKER = b"FELUCCA-LOADER-1"


def crc16_xmodem(data: bytes) -> int:
    return binascii.crc_hqx(data, 0)


def lz4_compress_block(src: bytes) -> bytes:
    """Pure-Python raw LZ4 block encoder (independent per block, compatible
    with both independent and linked-block LZ4 decoders such as JieLi SPL)."""
    n = len(src)
    if n == 0:
        return b""

    out = bytearray()
    hash_bits = 12
    hash_size = 1 << hash_bits
    hash_table = [-1] * hash_size

    def _emit_literals(lit: bytes, token_match_nibble: int) -> None:
        llen = len(lit)
        tok = ((15 if llen >= 15 else llen) << 4) | (token_match_nibble & 0x0F)
        out.append(tok)
        if llen >= 15:
            rem = llen - 15
            while rem >= 255:
                out.append(255)
                rem -= 255
            out.append(rem)
        out.extend(lit)

    def _hash4(pos: int) -> int:
        v = (src[pos] | (src[pos + 1] << 8) | (src[pos + 2] << 16) | (src[pos + 3] << 24))
        return ((v * 2654435761) & 0xFFFFFFFF) >> (32 - hash_bits)

    anchor = 0
    ip = 0
    mflimit = n - 12
    match_limit = n - 5

    if n >= 13:
        while ip <= mflimit:
            h = _hash4(ip)
            ref = hash_table[h]
            hash_table[h] = ip

            if ref < 0 or (ip - ref) > 65535 or src[ref:ref + 4] != src[ip:ip + 4]:
                ip += 1
                continue

            # Found a >= 4-byte match at (ref, ip); extend forward
            mlen = 4
            while ip + mlen < match_limit and src[ref + mlen] == src[ip + mlen]:
                mlen += 1

            # Emit literals + match
            match_extra = mlen - 4
            _emit_literals(src[anchor:ip], 15 if match_extra >= 15 else match_extra)
            offset = ip - ref
            out.append(offset & 0xFF)
            out.append((offset >> 8) & 0xFF)
            if match_extra >= 15:
                rem = match_extra - 15
                while rem >= 255:
                    out.append(255)
                    rem -= 255
                out.append(rem)

            # Populate hash entries for skipped positions (better compression)
            next_ip = ip + mlen
            step_pos = ip + 1
            while step_pos < next_ip and step_pos <= mflimit:
                hash_table[_hash4(step_pos)] = step_pos
                step_pos += 1

            ip = next_ip
            anchor = ip

    # Final literal sequence (no match after it)
    _emit_literals(src[anchor:n], 0)
    return bytes(out)


def lz4_decompress_into(src: bytes, dst: bytearray) -> None:
    """Reference LZ4 raw-block decompressor (supports linked blocks)."""
    i = 0
    n = len(src)
    while i < n:
        tok = src[i]
        i += 1
        lit_len = tok >> 4
        if lit_len == 15:
            while True:
                b = src[i]
                i += 1
                lit_len += b
                if b != 255:
                    break
        if i + lit_len > n:
            raise ValueError("LZ4 literal overrun")
        dst.extend(src[i:i + lit_len])
        i += lit_len
        if i >= n:
            break
        if i + 2 > n:
            raise ValueError("LZ4 offset truncated")
        off = src[i] | (src[i + 1] << 8)
        i += 2
        if off == 0 or off > len(dst):
            raise ValueError(f"LZ4 invalid match offset {off} at out={len(dst)}")
        mlen = (tok & 0x0F) + 4
        if (tok & 0x0F) == 15:
            while True:
                b = src[i]
                i += 1
                mlen += b
                if b != 255:
                    break
        start = len(dst) - off
        for k in range(mlen):
            dst.append(dst[start + k])


def build_jlfs_head(dcrc: int, field_a: int, field_b: int, flags: int, name16: bytes) -> bytes:
    assert len(name16) == 16
    body = struct.pack("<HIIBBH16s", dcrc, field_a, field_b, flags, 0, 0, name16)
    return struct.pack("<H", crc16_xmodem(body)) + body


def pack_ota(raw_loader: bytes) -> bytes:
    if not raw_loader or len(raw_loader) > LOADER_MAX_RAW:
        raise ValueError(f"loader.bin size {len(raw_loader)} out of range (1..{LOADER_MAX_RAW})")

    blocks = bytearray()
    for off in range(0, len(raw_loader), BLOCK_SIZE):
        chunk = raw_loader[off:off + BLOCK_SIZE]
        comp = lz4_compress_block(chunk)
        if len(comp) > BLOCK_SIZE:
            raise ValueError(f"LZ4 block at {off:#x} expanded to {len(comp)} B (> {BLOCK_SIZE})")
        blocks += struct.pack("<II", len(comp), len(chunk)) + comp

    inner_hdr = build_jlfs_head(
        crc16_xmodem(raw_loader),
        len(raw_loader),
        LOADER_LOAD_ADDR,
        0x00,
        CONTAINER_NAME,
    )
    payload = inner_hdr + bytes(blocks)
    if len(payload) > OTA_MAX_BODY:
        raise ValueError(f"compressed ota payload {len(payload)} B exceeds OTA staging limit {OTA_MAX_BODY} B")

    outer_hdr = build_jlfs_head(
        crc16_xmodem(payload),
        0x20,
        len(payload),
        0x41,
        CONTAINER_NAME,
    )
    ota = outer_hdr + payload
    verify_ota(ota, raw_loader)
    return ota


def verify_ota(ota: bytes, expected_raw: bytes | None = None) -> None:
    """Strictly verify container against chip/ota.c (lines 398-404) & SPL rules."""
    if len(ota) < 0x48:
        raise ValueError("ota.bin too short")
    h1 = ota[0:0x20]
    h2 = ota[0x20:0x40]
    body = ota[0x40:]

    h1_crc, h1_dcrc, h1_off, h1_len, h1_flags, _, _ = struct.unpack_from("<HHIIBBH", h1, 0)
    if crc16_xmodem(h1[2:]) != h1_crc:
        raise ValueError("outer header CRC16 mismatch")
    if h1_off != 0x20 or h1_flags != 0x41:
        raise ValueError(f"outer header off={h1_off:#x} flags={h1_flags:#x} invalid")
    if len(ota) != h1_len + 0x20 or h1_len > OTA_MAX_BODY:
        raise ValueError(f"outer len={h1_len} invalid for total={len(ota)}")
    if crc16_xmodem(ota[0x20:]) != h1_dcrc:
        raise ValueError("outer payload CRC16 mismatch")

    h2_crc, h2_dcrc, raw_size, load_addr = struct.unpack_from("<HHII", h2, 0)
    if crc16_xmodem(h2[2:]) != h2_crc:
        raise ValueError("inner header CRC16 mismatch")
    if load_addr != LOADER_LOAD_ADDR or raw_size == 0 or raw_size > LOADER_MAX_RAW:
        raise ValueError(f"inner header load_addr={load_addr:#x} raw_size={raw_size:#x} invalid")

    # Verify FELUCCA-LOADER-1 marker visibility in first LZ4 literals (chip/ota.c:403)
    window = ota[0x48:0x48 + 64]
    if LOADER_MARKER not in window:
        raise ValueError("FELUCCA-LOADER-1 marker not found in first LZ4 literals [0x48..0x88]")

    # Round-trip decompress all LZ4 blocks & check inner CRC16
    pos = 0
    decoded = bytearray()
    while pos < len(body):
        if pos + 8 > len(body):
            raise ValueError("truncated LZ4 block header")
        clen, dlen = struct.unpack_from("<II", body, pos)
        pos += 8
        if clen == 0 or clen > BLOCK_SIZE or dlen == 0 or dlen > BLOCK_SIZE or pos + clen > len(body):
            raise ValueError(f"invalid LZ4 block header clen={clen} dlen={dlen}")
        before = len(decoded)
        lz4_decompress_into(body[pos:pos + clen], decoded)
        if len(decoded) - before != dlen:
            raise ValueError(f"LZ4 block decompressed {len(decoded) - before} B, expected {dlen} B")
        pos += clen

    if len(decoded) != raw_size:
        raise ValueError(f"decompressed total {len(decoded)} B != inner raw_size {raw_size} B")
    if crc16_xmodem(bytes(decoded)) != h2_dcrc:
        raise ValueError("decompressed loader CRC16 mismatch")
    if expected_raw is not None and bytes(decoded) != expected_raw:
        raise ValueError("decompressed bytes differ from input loader.bin")


def main() -> int:
    ap = argparse.ArgumentParser(description="Wrap raw FM-1 loader.bin into JieLi LZ4 ota.bin container.")
    ap.add_argument("loader_bin", type=Path, help="Input flat RAM binary (objcopy -O binary -j .text loader.elf)")
    ap.add_argument("ota_bin", type=Path, help="Output wrapped ota.bin container for fm1pkg.py")
    args = ap.parse_args()

    raw = args.loader_bin.read_bytes()
    ota = pack_ota(raw)
    args.ota_bin.write_bytes(ota)
    print(f"pack_ota: {len(raw)} B raw -> {len(ota)} B LZ4 container (max {OTA_MAX_BODY + 32} B), verified OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
