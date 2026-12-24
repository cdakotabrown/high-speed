#!/usr/bin/env python3
"""Copies the ROM from baserom/ to build/base.nes if its SHA-1 is the one in baserom/base.sha1. The file in baserom/ is only read."""
import glob, hashlib, os, sys
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
want = open(R + "/baserom/base.sha1").read().split()[0]
for f in glob.glob(R + "/baserom/*"):
    if not f.lower().endswith(".nes"): continue
    data = open(f, "rb").read()
    if hashlib.sha1(data).hexdigest() == want:
        os.makedirs(R + "/build", exist_ok=True); open(R + "/build/base.nes", "wb").write(data); sys.exit(0)
sys.exit("baserom/ needs a .nes file with the SHA-1 %s, see docs/ROM.md" % want)
