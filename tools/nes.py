"""ctypes binding to tools/emu/nes.c (built on demand into build/nes.so)."""
import ctypes as C, os, re, subprocess
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SO, SRC = os.path.join(ROOT, "build/nes.so"), [os.path.join(ROOT, "tools/emu", f) for f in ("nes.c", "nes.h")]
if not os.path.exists(SO) or os.path.getmtime(SO) < max(map(os.path.getmtime, SRC)):
    subprocess.check_call(["gcc", "-O2", "-shared", "-fPIC", "-o", SO, SRC[0]])
u8, u16, u32, u64 = C.c_uint8, C.c_uint16, C.c_uint32, C.c_uint64
def _fields():
    t = open(SRC[1]).read(); t = t[t.index("typedef struct {"):t.index("} Nes;")]
    t = re.sub(r"/\*.*?\*/", "", t, flags=re.S).split("{", 1)[1]
    ty = {"u8": u8, "u16": u16, "u32": u32, "u64": u64, "int": C.c_int}; out = []
    for st in t.split(";"):
        st = st.split(None, 1)
        if not st: continue
        for n in st[1].split(","):
            m = re.match(r"\s*(\w+)(?:\[(.*)\])?\s*$", n); k = ty[st[0]]
            out.append((m[1], k * eval(m[2]) if m[2] else k))
    return out
class Nes(C.Structure): _fields_ = _fields()
class Write(C.Structure): _fields_ = [("addr", u16), ("val", u8), ("pc", u32)]
lib = C.CDLL(SO)
assert lib.nes_size() == C.sizeof(Nes), "struct layout"
N = Nes.in_dll(lib, "N")
nes_screen = (u8 * 61440).in_dll(lib, "nes_screen")
prg = (u8 * 0x20000).in_dll(lib, "prg"); chr_rom = (u8 * 0x10000).in_dll(lib, "chr_rom")
cov = (u8 * 0x20000).in_dll(lib, "cov"); cov_slot = (u8 * 0x20000).in_dll(lib, "cov_slot")
hook = (u8 * 0x20000).in_dll(lib, "hook"); wwatch = (u8 * 0x800).in_dll(lib, "wwatch")
HOOK = C.CFUNCTYPE(C.c_int, u32); WW = C.CFUNCTYPE(None, u16, u8, u32)
_keep = {}
def set_hook(fn, offs):
    _keep["h"] = f = HOOK(lambda o: fn(o) or 0); C.c_void_p.in_dll(lib, "hook_fn").value = C.cast(f, C.c_void_p).value
    for o in offs: hook[o] = 1
def set_watch(fn, addrs):
    _keep["w"] = f = WW(fn); C.c_void_p.in_dll(lib, "wwatch_fn").value = C.cast(f, C.c_void_p).value
    for a in addrs: wwatch[a] = 1
def save(): return C.string_at(C.addressof(N), C.sizeof(N))
def load(s): C.memmove(C.addressof(N), s, len(s))
def frame(): return lib.nes_frame()
def power(): lib.nes_power()
def render(on=1): C.c_int.in_dll(lib, "render").value = on
BTN = dict(a=1, b=2, select=4, start=8, up=16, down=32, left=64, right=128)
def pad(*names): N.pad[0] = sum(BTN[n] for n in names)
def addr(off):
    """bank:CPU address of a PRG offset with the normal mapping"""
    b = off >> 13; return "%X:%04X" % (b, (0x8000 if b == 14 else 0xE000 if b == 15 else 0xA000 + (b & 1) * 0x2000) + (off & 0x1FFF))
PAL = bytes.fromhex("666666002A881412A73B00A45C007E6E0040670600561D00333500 0B4800005200004F0800404D000000000000000000ADADAD155FD94240FF7527FEA01ACCB71E7BB531209940 6 06B6D0038870 00C9300008F32007C8D000000000000000000FFFEFF64B0FF9290FFC676FFF36AFFFE6ECCFE8170EA9E22BCBE0088D8005CE43045E08248CDDE4F4F4F000000000000FFFEFFC0DFFFD3D2FFE8C8FFFBC2FFFEC4EAFECCC5F7D8A5E4E594CFEF96BDF4ABB3F3CCB5EBF2B8B8B8000000000000".replace(" ", ""))
def png(path, scale=1):
    import zlib, struct
    s = bytes(nes_screen); rows = b"".join(b"\0" + b"".join(PAL[3 * c:3 * c + 3] * scale for c in s[y * 256:y * 256 + 256]) for y in range(240) for _ in range(scale))
    ch = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", 256 * scale, 240 * scale, 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(rows)) + ch(b"IEND", b""))
if lib.nes_load(os.path.join(ROOT, "build/base.nes").encode()): raise SystemExit("build/base.nes missing or short")
