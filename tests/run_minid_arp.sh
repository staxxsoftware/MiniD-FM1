#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
sh tests/run_host.sh tests/scripts/minid-arp.txt > build/host/minid-arp.log
python3 - <<'PY'
from pathlib import Path
from array import array
import re, wave
p=Path("build/host")
log=(p/"minid-arp.log").read_text()
events=[tuple(map(int,m)) for m in re.findall(r"ARP (\d+) note=(\d+) vel=(\d+) gate=(\d+)",log)]
def between(a,b): return [e for e in events if a<=e[0]<b]
for start,end,notes in [(300,800,[60,64,67,60]),(1000,1500,[67,64,60,67]),
                        (1700,2300,[60,64,67,64,60]),(2500,2850,[67,60,64])]:
    assert between(start,end)==[(start+125*i,n,{60:100,64:90,67:80}[n],94) for i,n in enumerate(notes)]
notes=[60,64,72,76,60,64]
assert between(3200,4500)==[(3200+i*30000//137,n,100 if n%12==0 else 90,
                            (i+1)*30000//137-i*30000//137) for i,n in enumerate(notes)]
assert [e[1] for e in between(4700,5100)]==[60,64]
assert [e[1] for e in between(5800,6300)]==[126,127,126]
assert len(events)==27 and not between(6300,8000), events
assert re.findall(r"SEQ (\d+) step=",log)==["7100","7225","7350"]
with wave.open(str(p/"dinghy.wav"),"rb") as f:
    rate=f.getframerate(); channels=f.getnchannels()
    data=array("h",f.readframes(f.getnframes()))
def window(a,b): return data[int(a*rate)*channels:int(b*rate)*channels]
assert max(map(abs,data))<32767
for a,b in [(0,.2),(5.65,5.79),(6.85,7.08),(7.5,7.95)]:
    assert not any(window(a,b)),(a,b)
assert any(window(.32,.36)) and any(window(3.28,3.34))
print("Arpeggiator: all 4 directions, 120/137 BPM, 1/16 + 1/8, gate, 2 octaves, physical/MIDI notes, note limits and sequencer handoff: PASS")
PY
