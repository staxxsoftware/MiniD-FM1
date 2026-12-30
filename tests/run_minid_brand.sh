#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Verify the startup logo is display-only and all control actions dismiss it.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/host
out="$(mktemp -d build/host/minid-brand.XXXXXX)"
trap 'rm -rf "$out"' EXIT HUP INT TERM
cc -O2 -Wall -Wno-unused-function -DDINGHY_HOST -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -o "$out/host" firmware/src/dinghy.c
python3 - "$out" <<'PY'
from pathlib import Path
from PIL import Image
import subprocess,sys,wave,array
p=Path(sys.argv[1])
def run(name, action):
    script=p/(name+".txt")
    script.write_text("0 shot\n"+action+"\n100 shot\n300 shot\n700 shot\n900 end\n")
    subprocess.run([str(p/"host"),str(p/name),str(script)],check=True,stdout=subprocess.DEVNULL)
def frame(name,t):
    return Image.open(p/f"{name}-{t}.ppm").convert("RGB")
def rows(im):
    return im.crop((4,4,48,20)).tobytes()
run("idle","")
logo=frame("idle",1)
assert logo.tobytes()==frame("idle",300).tobytes()
assert logo.tobytes()!=frame("idle",700).tobytes()
brand=rows(frame("idle",700))
assert len(set(brand))>1
for name,event in (("key","50 keys 1\n200 keys 0"),("midi","50 midi 0x90 60 100\n200 midi 0x80 60 0"),("button","50 btn 6"),("encoder","50 enc 0 1")):
    # Keep event timestamps ordered around shots.
    script=p/(name+".txt")
    lines=["0 shot","100 shot","300 shot","700 shot","900 end"]+event.splitlines()
    script.write_text("\n".join(sorted(lines,key=lambda x:int(x.split()[0])))+"\n")
    subprocess.run([str(p/"host"),str(p/name),str(script)],check=True,stdout=subprocess.DEVNULL)
    assert rows(frame(name,100))==brand,(name,"logo did not dismiss")
    if name in ("key","midi"):
        with wave.open(str(p/f"{name}.wav"),"rb") as w:
            rate=w.getframerate(); channels=w.getnchannels()
            samples=array.array('h',w.readframes(w.getnframes()))
        assert any(samples[int(.06*rate)*channels:int(.12*rate)*channels]),(name,"audio delayed")
print("MiniD startup: idle logo, automatic dismissal, keys/MIDI/button/encoder immediate dismissal and early audio: PASS")
PY
