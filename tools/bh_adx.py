#!/usr/bin/env python3
"""CRI ADX, as the games' voices keep it (Outbreak's NETBIO01.DAT pl00_vo.afs, Resident Evil 4's comm*.adx): read to 16 bit
PCM and written from it.

The kind both games use: encoding 3, 4 bit samples in 18 byte blocks (a big-endian u16 scale less 1, then 32 samples' nibbles,
high nibble first), a prediction from the two samples before (its coefficients from the header's high-pass frequency). The
header (big-endian): u16 0x8000, u16 where the data starts less 4, u8 encoding 3, block size 18, sample bits 4, channels,
u32 rate, u32 samples, u16 high-pass frequency (500), u8 version 3, u8 0, then zeros to "(c)CRI" just before the data.
Outbreak's clips (pl00_vo.afs: data at 0x24, mono, 24 kHz) end with one 18 byte block of 0x8001, 0x000E and zeros.
"""
import math
import struct

import numpy as np

HEAD = 0x24                 # where the data starts (the header's offset field 0x20, plus 4)
BLOCK, SAMPLES = 18, 32     # a block's bytes and samples
HIGH_PASS = 500
END = struct.pack(">HH", 0x8001, 0x000E) + bytes(BLOCK - 4)


def _coefficients(rate, high_pass):
    a = math.sqrt(2) - math.cos(2 * math.pi * high_pass / rate)
    b = math.sqrt(2) - 1
    c = (a - math.sqrt((a + b) * (a - b))) / b
    return int(math.floor(c * 8192)), int(math.floor(-(c * c) * 4096))


def decode(data):
    """(rate, int16 array (channels, samples)) of an ADX file; None when it isn't one of this kind"""
    if data[0:2] != b"\x80\x00":
        return None
    start = struct.unpack(">H", data[2:4])[0] + 4
    encoding, block, bits, channels = data[4:8]
    rate, total = struct.unpack(">II", data[8:16])
    high_pass = struct.unpack(">H", data[16:18])[0]
    if (encoding, block, bits) != (3, BLOCK, 4):
        return None
    c1, c2 = _coefficients(rate, high_pass)
    blocks = min(-(-total // SAMPLES), (len(data) - start) // (BLOCK * channels))
    raw = np.frombuffer(data[start:start + blocks * BLOCK * channels], np.uint8).reshape(blocks, channels, BLOCK)
    out = np.zeros((channels, blocks * SAMPLES), np.int16)
    for k in range(channels):
        scale = (raw[:, k, 0].astype(np.int32) << 8 | raw[:, k, 1]) + 1
        nibbles = np.stack([raw[:, k, 2:] >> 4, raw[:, k, 2:] & 15], -1).reshape(blocks, SAMPLES).astype(np.int32)
        steps = (np.where(nibbles >= 8, nibbles - 16, nibbles) * scale[:, None]).reshape(-1)
        p1 = p2 = 0
        channel = out[k]
        for i, step in enumerate(steps.tolist()):
            s = step + ((c1 * p1 + c2 * p2) >> 12)
            s = -32768 if s < -32768 else 32767 if s > 32767 else s
            channel[i] = s
            p2, p1 = p1, s
    return rate, out[:, :total]


def encode(samples, rate):
    """an ADX file (mono, Outbreak's layout) of the int16 samples at `rate`: each block's scale the smallest that holds its
    predictions' errors, the errors rounded, predicted from the samples as they'll be decoded"""
    samples = np.asarray(samples, np.int32)
    total = len(samples)
    c1, c2 = _coefficients(rate, HIGH_PASS)
    head = bytearray(HEAD)
    struct.pack_into(">HHBBBBIIHBB", head, 0, 0x8000, HEAD - 4, 3, BLOCK, 4, 1, rate, total, HIGH_PASS, 3, 0)
    head[HEAD - 6:HEAD] = b"(c)CRI"
    out = bytearray(head)
    padded = np.zeros(-(-total // SAMPLES) * SAMPLES, np.int32)
    padded[:total] = samples
    p1 = p2 = 0
    for start in range(0, len(padded), SAMPLES):
        block = padded[start:start + SAMPLES].tolist()
        # the scale from the errors against a prediction from the samples themselves, then each nibble from the decoded ones
        q1, q2, worst = p1, p2, 0
        for s in block:
            worst = max(worst, abs(s - ((c1 * q1 + c2 * q2) >> 12)))
            q2, q1 = q1, s
        scale = max(1, min(0x10000, -(-worst // 7)))
        nibbles = []
        for s in block:
            predicted = (c1 * p1 + c2 * p2) >> 12
            n = max(-8, min(7, int(round((s - predicted) / scale))))
            decoded = max(-32768, min(32767, n * scale + predicted))
            nibbles.append(n & 15)
            p2, p1 = p1, decoded
        out += struct.pack(">H", scale - 1) + bytes((nibbles[i] << 4) | nibbles[i + 1] for i in range(0, SAMPLES, 2))
    return bytes(out + END)
