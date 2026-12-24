"""tools/sheet.py out.png a.png b.png ... : contact sheet (ImageMagick-free), 4 per row. Only for PNGs made by tools/nes.py."""
import sys, zlib, struct
def rd(p):
    d = open(p, "rb").read(); w, h = struct.unpack(">II", d[16:24]); i = 8; z = b""
    while i < len(d):
        n, t = struct.unpack(">I4s", d[i:i + 8]); z += d[i + 8:i + 8 + n] if t == b"IDAT" else b""; i += 12 + n
    r = zlib.decompress(z); return w, h, [r[y * (w * 3 + 1) + 1:(y + 1) * (w * 3 + 1)] for y in range(h)]
def main(out, *ps, cols=4):
    im = [rd(p) for p in ps]; w, h = im[0][:2]; rows = b""
    for k in range(0, len(im), cols):
        g = im[k:k + cols]
        for y in range(h): rows += b"\0" + b"".join(i[2][y] for i in g).ljust(w * 3 * cols, b"\0")
    H = h * -(-len(im) // cols); ch = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    open(out, "wb").write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", w * cols, H, 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(rows)) + ch(b"IEND", b""))
main(*sys.argv[1:])
