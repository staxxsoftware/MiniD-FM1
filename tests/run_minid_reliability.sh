#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# FM-1 session ownership, panic, extreme pitch and save retry regressions.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/host
cc -O2 -Wall -Wno-unused-function -DDINGHY_HOST -DAPP_VER='"dev"' -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -o build/host/dinghy firmware/src/dinghy.c
export MINID_HOST_CHORD=1 MINID_HOST_BUTTONS=1
for file in tests/scripts/minid-reliability-*.txt; do
    n=$(basename "$file" .txt)
    MINID_HOST_SETTINGS_FAIL=1 build/host/dinghy build/host/"$n" "$file" > build/host/"$n".log
done
python3 - <<'PY'
from pathlib import Path
import wave,array,math,re,sys
p=Path("build/host")
def log(name):
    return (p/f"minid-reliability-{name}.log").read_text()
def check(name,sounding,silent):
    with wave.open(str(p/f"minid-reliability-{name}.wav")) as f:
        assert f.getsampwidth()==2 and f.getnchannels()==2
        r=f.getframerate()
        a=array.array("h", f.readframes(f.getnframes()))
        if sys.byteorder!="little": a.byteswap()
    assert max(map(abs,a))<32767, f"{name}: clipping"
    a=a[::2]
    for start,end in sounding+silent:
        w=a[round(start*r):round(end*r)]
        assert len(w)==round(end*r)-round(start*r)
        rms=math.sqrt(sum(x*x for x in w)/len(w))
        assert (rms>100 if (start,end) in sounding else rms==0), (name,start,end,rms)
def output(name):
    return [(int(t),st,int(n),int(v)) for t,st,n,v in re.findall(r"(\d+) ms  MIDI out ([0-9A-F]+) (\d+) (\d+)",log(name))]
def arp(name):
    return [(int(t),int(n)) for t,n in re.findall(r"ARP (\d+) note=(\d+)",log(name))]
def pitches(name):
    rows=[(int(t), tuple(map(int,(a,b,c)))) for t,a,b,c in re.findall(r"CHORD (\d+) state=\d+ steps=(\d+),(\d+),(\d+)",log(name))]
    return lambda t: [v for tm,v in rows if tm<=t][-1]
check("channel-change",[(.4,.5),(1.6,1.7)],[(1.02,1.1),(1.2,1.4),(2.25,2.35)])
assert output("physical-channel")==[(300,"90",60,100),(600,"80",60,0),(1100,"91",60,100),(1400,"81",60,0)]
check("physical-channel",[(.4,.5),(1.2,1.3)],[(1.8,1.87)])
check("omni-overlap",[(.8,.9),(1.2,1.4)],[(2.,2.1)])
assert output("local-overlap")==[(200,"90",72,100),(1600,"80",72,0)]
check("local-overlap",[(1.1,1.3)],[(1.95,1.99)])
check("mixed-owners",[(.55,.65),(.9,1.)],[(1.6,1.65)])
print("MIDI ownership: channel changes, output releases, CC123, overlapping MIDI and local keys: PASS")
s=pitches("usb-loss")
assert s(350)[0]==38177042
assert s(530)[0]==48100059, s(530)
assert s(600)[0]==32102938
assert s(850)[0]==50960237
assert s(1000)[0]==32102938
assert s(1300)[0]==25480118
check("usb-loss",[(.6,.7),(1.25,1.35)],[(1.8,1.85)])
notes=arp("latch-owners")
assert set(n for t,n in notes if 500<=t<900)=={60,64,67}
assert set(n for t,n in notes if 900<=t<1500)=={60,64}
assert set(n for t,n in notes if 1500<=t<2050)=={60}
assert not any(t>=2050 for t,n in notes)
check("latch-owners",[(2.5,2.6)],[(2.1,2.3),(3.15,3.19)])
print("USB disconnect: old queued notes discarded, new notes and TRS/local owners preserved; source-scoped latch clear: PASS")
assert not any(700<=t<1200 or t>=1650 for t,n in arp("arp-panic"))
assert "MIDI PANIC 1650" in log("arp-panic")
assert "MIDI PANIC 750" in log("seq-panic")
assert not any(int(t)>=750 for t in re.findall(r"SEQ (\d+) step=",log("seq-panic")))
check("arp-panic",[(1.3,1.4),(2.,2.1)],[(.75,1.15),(1.7,1.8),(2.6,2.65)])
check("seq-panic",[(1.3,1.4)],[(.8,1.),(2.,2.05)])
print("Panic: CC120 clears latch audio; HOME+PLAY stops ARP/SEQ, immediate silence, subsequent notes recover: PASS")
q=pitches("high-pitch")
assert q(250)[0]==q(1000)[0]==0x7fffffff
assert all(0<=v<=0x7fffffff for t in (250,1000) for v in q(t))
check("high-pitch",[(.25,.35),(1.,1.1)],[(1.7,1.79)])
assert re.findall(r"SETTINGS SAVE (\w+) (\d+)",log("settings"))==[("ERROR","2201"),("OK","2700")]
print("High-note phase increments saturate without wrapping; settings-save failure and retry: PASS")
print("MINID RELIABILITY HOST CHECKS PASSED")
PY
