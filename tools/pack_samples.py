#!/usr/bin/env python3
"""Pack the phone app's sample library (pocketkeys-midi/sounds) into one bank file for the plugin.

Bank layout (little endian):
  magic  b'PKB1'
  u32    json_len
  json   {"instruments":[{id,name,cat,prog,zones:[{key,off,len}]}]}   offsets relative to data start
  data   concatenated MP3 files

Same files as the phone, so the plugin and the APK sound the same. FluidR3 GM (CC BY 3.0, Frank Wen).
Usage: python3 tools/pack_samples.py ../pocketkeys-midi/sounds Resources/pocketkeys.pkbank
"""
import json, struct, sys
from pathlib import Path

src, dst = Path(sys.argv[1]), Path(sys.argv[2])
index = json.loads((src / "index.json").read_text())
blobs, insts, off = [], [], 0
for e in index:
    zones = []
    for k in e["keys"]:
        f = src / e["id"] / f"{k}.mp3"
        if not f.is_file():
            continue
        b = f.read_bytes(); zones.append({"key": k, "off": off, "len": len(b)}); blobs.append(b); off += len(b)
    if zones:
        insts.append({"id": e["id"], "name": e["name"], "cat": e["cat"], "prog": e.get("prog", 0), "zones": zones})
meta = json.dumps({"version": 1, "instruments": insts}, separators=(",", ":")).encode()
dst.parent.mkdir(parents=True, exist_ok=True)
with open(dst, "wb") as fh:
    fh.write(b"PKB1"); fh.write(struct.pack("<I", len(meta))); fh.write(meta)
    for b in blobs:
        fh.write(b)
print(f"packed {len(insts)} instruments, {len(blobs)} zones, {dst.stat().st_size/1e6:.1f} MB -> {dst}")
