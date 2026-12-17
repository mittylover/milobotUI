#!/usr/bin/env python3
"""Structural diff between a reference screenshot and the current build.

Instead of eyeballing crops, this extracts an explicit structural map from both
images -- window rect, row/column tone profiles, horizontal bands, vertical
rules, text ink runs -- and reports every place they disagree, in the build's
coordinate space.

    python3 tools/diff.py --ref milobotUI/defaultVer.png --raw /tmp/mb_default.raw
    python3 tools/diff.py --ref ... --raw ... --rows      # row profile only
    python3 tools/diff.py --ref ... --raw ... --cols      # column profile only
    python3 tools/diff.py --ref ... --raw ... --bands     # detected bands
"""
import argparse
import os
import struct
import sys
import zlib
from collections import Counter

# ---------------------------------------------------------------------------
#  image loading
# ---------------------------------------------------------------------------


def _png_chunks(buf):
    assert buf[:8] == b"\x89PNG\r\n\x1a\n"
    i = 8
    while i < len(buf):
        ln = struct.unpack(">I", buf[i:i + 4])[0]
        yield buf[i + 4:i + 8], buf[i + 8:i + 8 + ln]
        i += 12 + ln


def read_png(path):
    idat, plte = b"", None
    w = h = bd = ct = 0
    for typ, data in _png_chunks(open(path, "rb").read()):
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
    planes = []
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
        planes.append(line); prev = line
    out = []
    for y in range(h):
        row = []
        for x in range(w):
            o = x * ch
            if ct in (2, 6):
                row.append((planes[y][o], planes[y][o + 1], planes[y][o + 2]))
            elif ct in (0, 4):
                v = planes[y][o]; row.append((v, v, v))
            else:
                i2 = planes[y][o] * 3
                row.append((plte[i2], plte[i2 + 1], plte[i2 + 2]))
        out.append(row)
    return w, h, out


def read_raw(path):
    d = open(path, "rb").read()
    w, h = struct.unpack("<2i", d[:8])
    px = d[8:]
    return w, h, [[(px[(y * w + x) * 4], px[(y * w + x) * 4 + 1], px[(y * w + x) * 4 + 2])
                   for x in range(w)] for y in range(h)]


# ---------------------------------------------------------------------------
#  structural extraction
# ---------------------------------------------------------------------------


def find_window(rows, w, h):
    """Bounding box of the window.

    The window is neutral grey; whatever is behind it is either bluish or
    near-black. So the window is the largest region whose rows contain a long
    run of pixels with (max - min) <= 3.
    """
    def grey(p):
        return (max(p) - min(p)) <= 3

    def longest_grey_run(row):
        best = cur = 0
        for p in row:
            cur = cur + 1 if grey(p) else 0
            if cur > best:
                best = cur
        return best

    rows_ok = [longest_grey_run(rows[y]) >= 400 for y in range(h)]
    cols_ok = []
    for x in range(w):
        cur = best = 0
        for y in range(h):
            cur = cur + 1 if grey(rows[y][x]) else 0
            if cur > best:
                best = cur
        cols_ok.append(best >= 300)

    ys = [y for y, ok in enumerate(rows_ok) if ok]
    xs = [x for x, ok in enumerate(cols_ok) if ok]
    if not ys or not xs:
        return 0, 0, w - 1, h - 1
    return min(xs), min(ys), max(xs), max(ys)


def row_profile(rows, x0, x1, y0, y1):
    """Most common grey tone per row, ignoring text (rows with ink get -1)."""
    prof = []
    for y in range(y0, y1):
        tones = Counter(rows[y][x][0] for x in range(x0, x1))
        tone, n = tones.most_common(1)[0]
        prof.append((tone, n / max(1, (x1 - x0))))
    return prof


def col_profile(rows, x0, x1, y0, y1):
    prof = []
    for x in range(x0, x1):
        tones = Counter(rows[y][x][0] for y in range(y0, y1))
        tone, n = tones.most_common(1)[0]
        prof.append((tone, n / max(1, (y1 - y0))))
    return prof


def text_rows(rows, x0, x1, y0, y1, thr=95, minc=2):
    out = []
    start = None
    for y in range(y0, y1):
        c = sum(1 for x in range(x0, x1) if rows[y][x][0] > thr)
        if c >= minc and start is None:
            start = y
        elif c < minc and start is not None:
            out.append((start, y - 1)); start = None
    if start is not None:
        out.append((start, y1 - 1))
    return out


def text_cols(rows, x0, x1, y0, y1, thr=95, gap=2):
    """Ink runs along x, merging gaps smaller than `gap`."""
    ink = []
    for x in range(x0, x1):
        if any(rows[y][x][0] > thr for y in range(y0, y1)):
            ink.append(x)
    runs = []
    for x in ink:
        if runs and x - runs[-1][1] <= gap:
            runs[-1][1] = x
        else:
            runs.append([x, x])
    return [(a, b) for a, b in runs]


# ---------------------------------------------------------------------------
#  reporting
# ---------------------------------------------------------------------------


def compare_profile(label, ref, out, ref_off, tol, limit=64):
    n = min(len(ref), len(out))
    bad = []
    for i in range(n):
        a = ref[i][0]
        b = out[i][0]
        if abs(a - b) > tol:
            bad.append((i + ref_off, a, b))
    print(f"--- {label}: {len(bad)} rows/cols differ by more than {tol}")
    for i, a, b in bad[:limit]:
        print(f"    {i:4d}  ref #{a:02x}   build #{b:02x}   delta {b - a:+d}")
    if len(bad) > limit:
        print(f"    ... {len(bad) - limit} more")
    return bad


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--ref", required=True)
    ap.add_argument("--raw", required=True)
    ap.add_argument("--tol", type=int, default=1)
    ap.add_argument("--rows", action="store_true")
    ap.add_argument("--cols", action="store_true")
    ap.add_argument("--bands", action="store_true")
    ap.add_argument("--all", action="store_true")
    args = ap.parse_args()

    rw, rh, ref = read_png(args.ref)
    ow, oh, out = read_raw(args.raw)
    if args.rows or args.cols or args.all or not (args.rows or args.cols or args.bands):
        pass

    rx0, ry0, rx1, ry1 = find_window(ref, rw, rh)
    print(f"reference window: x {rx0}..{rx1}  y {ry0}..{ry1}  "
          f"({rx1 - rx0 + 1} x {ry1 - ry0 + 1})")
    print(f"build            : 0..{ow - 1}  0..{oh - 1}  ({ow} x {oh})")
    print()

    # both profiles are taken in window-relative coordinates
    W = min(rx1 - rx0 + 1, ow)
    H = min(ry1 - ry0 + 1, oh)

    do_rows = args.rows or args.all
    do_cols = args.cols or args.all
    if not (do_rows or do_cols or args.bands):
        do_rows = do_cols = True

    if do_rows:
        rp = row_profile(ref, rx0 + 12, rx0 + W - 12, ry0, ry0 + H)
        op = row_profile(out, 12, W - 12, 0, H)
        compare_profile("ROW TONE PROFILE", rp, op, 0, args.tol)
        print()

    if do_cols:
        rp = col_profile(ref, rx0, rx0 + W, ry0 + 40, ry0 + H - 5)
        op = col_profile(out, 0, W, 40, H - 5)
        compare_profile("COL TONE PROFILE", rp, op, 0, args.tol)
        print()

    if args.bands or args.all:
        print("--- TEXT ROWS (first left column, x +20..+300)")
        tr = text_rows(ref, rx0 + 20, rx0 + 300, ry0 + 40, ry0 + H)
        to = text_rows(out, 20, 300, 40, H)
        print(f"    ref  ({len(tr)}): {tr[:26]}")
        print(f"    build({len(to)}): {to[:26]}")
        print()

        print("--- TOP TAB STRIP ink runs (y +2..+18)")
        tr = text_cols(ref, rx0 + 150, rx0 + W, ry0 + 2, ry0 + 18)
        to = text_cols(out, 150, W, 2, 18)
        print(f"    ref  ({len(tr)}):")
        print(f"        {tr}")
        print(f"    build({len(to)}):")
        print(f"        {to}")
        print()

        print("--- SUB TAB STRIP ink runs (y +20..+36)")
        tr = text_cols(ref, rx0, rx0 + 340, ry0 + 20, ry0 + 36)
        to = text_cols(out, 0, 340, 20, 36)
        print(f"    ref  ({len(tr)}):")
        print(f"        {tr}")
        print(f"    build({len(to)}):")
        print(f"        {to}")


if __name__ == "__main__":
    main()
