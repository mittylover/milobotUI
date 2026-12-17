#!/usr/bin/env python3
"""Element-by-element comparison sheet.

Renders the reference mock-ups and the current build side by side, one row per
UI element, so every piece can be checked in isolation instead of eyeballing a
whole screenshot.

    python3 tools/compare.py                 # writes docs/compare-sheet.png
    python3 tools/compare.py --scale 6

Requires the head-less harness to have produced the frames first:

    ./build-dev/milobot_harness --out /tmp/mb_default.raw
    ./build-dev/milobot_harness --nested --out /tmp/mb_nested.raw

The harness writes raw RGBA (`<int w><int h>` then pixels); set RAW_DIR to the
directory holding the .raw files.
"""
import os
import struct
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW_DIR = os.environ.get("RAW_DIR", "/tmp")
REF_ORIGIN = (6, 8)          # reference screenshots include a desktop margin

# ---------------------------------------------------------------------------
#  tiny PNG read / write (stdlib only)
# ---------------------------------------------------------------------------


def _chunks(buf):
    assert buf[:8] == b"\x89PNG\r\n\x1a\n"
    i = 8
    while i < len(buf):
        ln = struct.unpack(">I", buf[i:i + 4])[0]
        yield buf[i + 4:i + 8], buf[i + 8:i + 8 + ln]
        i += 12 + ln


def read_png(path):
    idat, plte = b"", None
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
    rows, pos = [], 0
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
        rows.append(line); prev = line
    out = []
    for y in range(h):
        row = []
        for x in range(w):
            o = x * ch
            if ct in (2, 6):
                row.append((rows[y][o], rows[y][o + 1], rows[y][o + 2]))
            elif ct in (0, 4):
                v = rows[y][o]; row.append((v, v, v))
            else:
                i2 = rows[y][o] * 3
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


# ---------------------------------------------------------------------------
#  a 5x7 bitmap font so the sheet can be labelled without any dependency
# ---------------------------------------------------------------------------
GLYPHS = {
    "A": ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
    "B": ["11110", "10001", "11110", "10001", "10001", "10001", "11110"],
    "C": ["01111", "10000", "10000", "10000", "10000", "10000", "01111"],
    "D": ["11110", "10001", "10001", "10001", "10001", "10001", "11110"],
    "E": ["11111", "10000", "11110", "10000", "10000", "10000", "11111"],
    "F": ["11111", "10000", "11110", "10000", "10000", "10000", "10000"],
    "G": ["01111", "10000", "10000", "10111", "10001", "10001", "01111"],
    "H": ["10001", "10001", "11111", "10001", "10001", "10001", "10001"],
    "I": ["11111", "00100", "00100", "00100", "00100", "00100", "11111"],
    "J": ["00111", "00010", "00010", "00010", "10010", "10010", "01100"],
    "K": ["10001", "10010", "10100", "11000", "10100", "10010", "10001"],
    "L": ["10000", "10000", "10000", "10000", "10000", "10000", "11111"],
    "M": ["10001", "11011", "10101", "10101", "10001", "10001", "10001"],
    "N": ["10001", "11001", "10101", "10011", "10001", "10001", "10001"],
    "O": ["01110", "10001", "10001", "10001", "10001", "10001", "01110"],
    "P": ["11110", "10001", "10001", "11110", "10000", "10000", "10000"],
    "Q": ["01110", "10001", "10001", "10001", "10101", "10010", "01101"],
    "R": ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
    "S": ["01111", "10000", "10000", "01110", "00001", "00001", "11110"],
    "T": ["11111", "00100", "00100", "00100", "00100", "00100", "00100"],
    "U": ["10001", "10001", "10001", "10001", "10001", "10001", "01110"],
    "V": ["10001", "10001", "10001", "10001", "10001", "01010", "00100"],
    "W": ["10001", "10001", "10001", "10101", "10101", "11011", "10001"],
    "X": ["10001", "10001", "01010", "00100", "01010", "10001", "10001"],
    "Y": ["10001", "10001", "01010", "00100", "00100", "00100", "00100"],
    "Z": ["11111", "00001", "00010", "00100", "01000", "10000", "11111"],
    "0": ["01110", "10001", "10011", "10101", "11001", "10001", "01110"],
    "1": ["00100", "01100", "00100", "00100", "00100", "00100", "01110"],
    "2": ["01110", "10001", "00001", "00110", "01000", "10000", "11111"],
    "3": ["11110", "00001", "00001", "01110", "00001", "00001", "11110"],
    "4": ["00010", "00110", "01010", "10010", "11111", "00010", "00010"],
    "5": ["11111", "10000", "11110", "00001", "00001", "10001", "01110"],
    "6": ["00110", "01000", "10000", "11110", "10001", "10001", "01110"],
    "7": ["11111", "00001", "00010", "00100", "01000", "01000", "01000"],
    "8": ["01110", "10001", "10001", "01110", "10001", "10001", "01110"],
    "9": ["01110", "10001", "10001", "01111", "00001", "00010", "01100"],
    "-": ["00000", "00000", "00000", "11111", "00000", "00000", "00000"],
    "/": ["00001", "00010", "00010", "00100", "01000", "01000", "10000"],
    ".": ["00000", "00000", "00000", "00000", "00000", "01100", "01100"],
    "(": ["00010", "00100", "01000", "01000", "01000", "00100", "00010"],
    ")": ["01000", "00100", "00010", "00010", "00010", "00100", "01000"],
    " ": ["00000"] * 7,
}


def draw_text(rows, x, y, text, colour=(235, 235, 235)):
    for ch in text.upper():
        g = GLYPHS.get(ch, GLYPHS[" "])
        for gy, line in enumerate(g):
            for gx, c in enumerate(line):
                if c == "1" and 0 <= y + gy < len(rows) and 0 <= x + gx < len(rows[0]):
                    rows[y + gy][x + gx] = colour
        x += 6
    return x


# ---------------------------------------------------------------------------
#  regions: (label, x, y, w, h, source)
#  coordinates are window-relative; the reference origin offset is applied
# ---------------------------------------------------------------------------
#  label, x, y, w, h, source, mine_dx
#  mine_dx shifts the build crop when a region's absolute position differs
#  (the tab strip is laid out from the right, so a wider font moves it left)
REGIONS = [
    ("HEADER BRAND",         2,   0, 152, 19, "ref",     0),
    ("HEADER TABS ACTIVE", 195,   0,  56, 19, "ref",    50),
    ("HEADER TABS IDLE",   251,   0,  96, 19, "ref",    50),
    ("SEARCH BOX",         495,   0, 108, 19, "ref",     0),
    ("SUB TABS ACTIVE",     10,  19,  52, 22, "ref",     0),
    ("SUB TABS IDLE",       62,  19, 148, 22, "ref",     0),
    ("SECTION HEADER",      11,  33, 292, 25, "ref",     0),
    ("CHECK ON + KEYBIND",  11,  60, 292, 22, "ref",     0),
    ("CHECK OFF",           11, 244, 292, 20, "ref",     0),
    ("TREE GUIDE",          11,  70, 110, 48, "ref",     0),
    ("COMBO BOX",           18,  92, 288, 22, "ref",     0),
    ("SLIDER",              18, 160, 288, 26, "ref",     0),
    ("PANEL GUTTER",       288, 120,  40, 60, "ref",     0),
    ("WINDOW CORNER (build adds a resize grip)", 566, 366, 47, 38, "ref", 0),
    ("SIDEBAR GROUP",       10,  19,  76, 20, "nested",  0),
    ("SIDEBAR ITEM",        10,  36,  76, 20, "nested",  0),
    ("SIDEBAR SELECTED",    10,  36,  76, 20, "nested",  0),
    ("DROPDOWN OPEN (build only)", 18, 92, 288, 120, "popup", 0),
    ("KEYBIND OPTIONS (build only)", 230, 60, 106, 120, "keys", 0),
]

RAW = {"default": None, "nested": None, "popup": None, "keys": None, "ref_default": None, "ref_nested": None}


def load_frames():
    REF = os.path.join(ROOT)
    RAW["ref_default"] = read_png(os.path.join(REF, "defaultVer.png"))
    RAW["ref_nested"] = read_png(os.path.join(REF, "nestedVer.png"))
    mapping = {"default": "mb_default.raw", "nested": "mb_nested.raw", "popup": "mb_popup.raw",
               "keys": "mb_keyopts.raw"}
    missing = []
    for key, fn in mapping.items():
        p = os.path.join(RAW_DIR, fn)
        if os.path.exists(p):
            RAW[key] = read_raw(p)
        else:
            missing.append(p)
    return missing


def crop(frame, ox, oy, x, y, w, h):
    _, fh, rows = frame
    out = []
    for yy in range(y, y + h):
        row = []
        for xx in range(x, x + w):
            sy, sx = yy + oy, xx + ox
            if 0 <= sy < len(rows) and 0 <= sx < len(rows[0]):
                row.append(rows[sy][sx])
            else:
                row.append((13, 13, 13))
        out.append(row)
    return out


def main():
    scale = 6
    if "--scale" in sys.argv:
        scale = int(sys.argv[sys.argv.index("--scale") + 1])

    missing = load_frames()
    if missing:
        print("missing raw frames (run the harness first):")
        for m in missing:
            print("   ", m)

    PANEL_W = 300
    ROW_GAP = 4
    LABEL_H = 11

    strips = []
    ref_src = {"popup": "ref_default"}
    for label, x, y, w, h, src, mdx in REGIONS:
        ref_frame = RAW["ref_nested" if src == "nested" else "ref_default"]
        mine_frame = RAW[src if src in ("nested", "popup", "keys") else "default"]
        if mine_frame is None:
            continue
        rx0, ry0 = REF_ORIGIN
        ref_crop = crop(ref_frame, rx0, ry0, x, y, w, h)
        mine_crop = crop(mine_frame, 0, 0, x + mdx, y, w, h)
        # pad both to PANEL_W
        def pad(img):
            if len(img[0]) < PANEL_W:
                add = PANEL_W - len(img[0])
                return [r + [(13, 13, 13)] * add for r in img]
            return [r[:PANEL_W] for r in img]
        strips.append((label, pad(ref_crop), pad(mine_crop)))

    total_w = PANEL_W * 2 + 12
    total_h = sum(LABEL_H + len(a) + ROW_GAP for _, a, _ in strips) + 24
    sheet = [[(16, 16, 16) for _ in range(total_w)] for _ in range(total_h)]

    yoff = 4
    draw_text(sheet, 4, yoff, "ELEMENT COMPARISON  -  LEFT: REFERENCE   RIGHT: BUILD")
    yoff += 16
    for label, a, b in strips:
        draw_text(sheet, 4, yoff, label, (255, 150, 60))
        yoff += LABEL_H
        for i in range(len(a)):
            for xx in range(PANEL_W):
                sheet[yoff + i][xx] = a[i][xx]
                sheet[yoff + i][PANEL_W + 12 + xx] = b[i][xx]
            sheet[yoff + i][PANEL_W + 4] = (60, 40, 40)
            sheet[yoff + i][PANEL_W + 5] = (60, 40, 40)
        yoff += len(a) + ROW_GAP

    out = os.path.join(ROOT, "docs", "compare-sheet.png")
    write_png(out, sheet, scale)
    print("wrote", out, f"({total_w * scale}x{total_h * scale})")


if __name__ == "__main__":
    main()
