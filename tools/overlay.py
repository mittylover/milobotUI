#!/usr/bin/env python3
"""Aligned overlay: reference vs build in one image.

The reference is drawn into the red channel and the build into the green/blue
channels. Where they agree you get neutral grey; where the reference has
something the build does not, you get red; where the build has something extra,
you get cyan. That makes 1px offsets visible at a glance instead of having to
reason about numbers.

    python3 tools/overlay.py --ref defaultVer.png --raw /tmp/mb_default.raw --out /tmp/ov.png
    python3 tools/overlay.py --ref nestedVer.png --raw /tmp/mb_nested.raw --scale 2
"""
import argparse
import os
import struct
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def _chunks(buf):
    i = 8
    while i < len(buf):
        ln = struct.unpack(">I", buf[i:i + 4])[0]
        yield buf[i + 4:i + 8], buf[i + 8:i + 8 + ln]
        i += 12 + ln


def read_png(path):
    idat, plte = b"", None
    w = h = bd = ct = 0
    for typ, data in _chunks(open(path, "rb").read()):
        if typ == b"IHDR":
            w, h, bd, ct, _, _, _ = struct.unpack(">IIBBBBB", data)
        elif typ == b"IDAT":
            idat += data
        elif typ == b"PLTE":
            plte = data
    raw = zlib.decompress(idat)
    ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ct]
    stride = w * ch
    prev = bytearray(stride)
    lines = []
    pos = 0
    for _ in range(h):
        f = raw[pos]; pos += 1
        line = bytearray(raw[pos:pos + stride]); pos += stride
        if f == 1:
            for x in range(ch, stride):
                line[x] = (line[x] + line[x - ch]) & 255
        elif f == 2:
            for x in range(stride):
                line[x] = (line[x] + prev[x]) & 255
        elif f == 3:
            for x in range(stride):
                a = line[x - ch] if x >= ch else 0
                line[x] = (line[x] + ((a + prev[x]) >> 1)) & 255
        elif f == 4:
            for x in range(stride):
                a = line[x - ch] if x >= ch else 0
                b = prev[x]
                c = prev[x - ch] if x >= ch else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[x] = (line[x] + pr) & 255
        lines.append(line); prev = line
    out = []
    for y in range(h):
        row = []
        for x in range(w):
            o = x * ch
            if ct in (2, 6):
                row.append((lines[y][o], lines[y][o + 1], lines[y][o + 2]))
            elif ct in (0, 4):
                v = lines[y][o]; row.append((v, v, v))
            else:
                i2 = lines[y][o] * 3
                row.append((plte[i2], plte[i2 + 1], plte[i2 + 2]))
        out.append(row)
    return w, h, out


def read_raw(path):
    d = open(path, "rb").read()
    w, h = struct.unpack("<2i", d[:8])
    px = d[8:]
    return w, h, [[(px[(y * w + x) * 4], px[(y * w + x) * 4 + 1], px[(y * w + x) * 4 + 2])
                   for x in range(w)] for y in range(h)]


def write_png(path, rows, scale=1):
    h, w = len(rows), len(rows[0])
    raw = bytearray()
    for row in rows:
        for _ in range(scale):
            raw.append(0)
            line = bytearray()
            for r, g, b in row:
                line += bytes((r, g, b)) * scale
            raw += line
    W, H = w * scale, h * scale

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    out = b"\x89PNG\r\n\x1a\n"
    out += chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))
    out += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    out += chunk(b"IEND", b"")
    open(path, "wb").write(out)


def find_window(rows, w, h):
    def grey(p):
        return (max(p) - min(p)) <= 3

    def longest(seq):
        best = cur = 0
        for p in seq:
            cur = cur + 1 if grey(p) else 0
            if cur > best:
                best = cur
        return best

    ys = [y for y in range(h) if longest(rows[y]) >= 400]
    xs = []
    for x in range(w):
        col = [rows[y][x] for y in range(h)]
        if longest(col) >= 300:
            xs.append(x)
    if not ys or not xs:
        return 0, 0
    return min(xs), min(ys)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--ref", required=True)
    ap.add_argument("--raw", required=True)
    ap.add_argument("--out", default="/tmp/overlay.png")
    ap.add_argument("--scale", type=int, default=2)
    ap.add_argument("--gain", type=float, default=1.0,
                    help="amplify faint differences (1.0 = literal)")
    ap.add_argument("--mode", choices=["overlay", "side"], default="overlay")
    args = ap.parse_args()

    rpath = args.ref if os.path.isabs(args.ref) else os.path.join(ROOT, args.ref)
    rw, rh, ref = read_png(rpath)
    ow, oh, out = read_raw(args.raw)
    rx, ry = find_window(ref, rw, rh)
    W = min(rw - rx, ow)
    H = min(rh - ry, oh)

    rows = []
    for y in range(H):
        row = []
        for x in range(W):
            a = ref[y + ry][x + rx]
            b = out[y][x]
            ra = (a[0] + a[1] + a[2]) // 3
            rb = (b[0] + b[1] + b[2]) // 3
            if args.mode == "side":
                row.append((ra, ra, ra) if x % 2 == 0 else (rb, rb, rb))
            else:
                g = args.gain
                ar = max(0, min(255, int(ra * g)))
                ab = max(0, min(255, int(rb * g)))
                row.append((ar, ab, ab))
        rows.append(row)

    write_png(args.out, rows, args.scale)
    print(f"wrote {args.out}  ({W}x{H} at scale {args.scale}, ref origin {rx},{ry})")


if __name__ == "__main__":
    main()
