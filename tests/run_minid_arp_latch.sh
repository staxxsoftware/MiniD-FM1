#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
MINID_HOST_BUTTONS=1 sh tests/run_host.sh tests/scripts/minid-arp-latch.txt > build/host/minid-arp-latch.log
python3 - <<'PY'
from pathlib import Path
from array import array
import re, wave
p=Path("build/host")
log=(p/"minid-arp-latch.log").read_text()
events=[tuple(map(int,m)) for m in re.findall(r"^ARP (\d+) note=(\d+) vel=(\d+) gate=(\d+)",log,re.M)]
expected=[]
def expect(start,notes,velocities):
    expected.extend((start+125*i,n,velocities[n],94) for i,n in enumerate(notes))
# Original chord: one key released before another added; even HOME cannot interrupt it.
expect(300,[60,64,67,60,64,67],{60:100,64:90,67:80})
# New chord replaces all old notes; ORDER remembers true press order after release.
expect(1050,[55,62,55],{55:75,62:105})
expect(1425,[62,55],{62:105,55:75})
expect(1675,[62,55,74,67],{62:105,55:75,74:105,67:75})
# Enable latch during a held physical chord.
expect(2700,[60,64,67,72],{n:100 for n in [60,64,67,72]})
# Stop/restart cannot revive the old chord; same-tick MIDI note-on/off is captured.
expect(4100,[65,77,65,77],{65:88,77:88})
assert events==expected,(events,expected)
assert re.findall(r"ARP LATCH (\d+) enabled=(\d+) held=(\d+) captured=(\d+)",log)==[
    ("150","1","0","0"),("2100","0","0","0"),("2720","1","3","3")]
rows={int(line.split()[1]):{k:int(v) for k,v in
       (x.split("=") for x in line.split()[2:])}
       for line in log.splitlines() if line.startswith("BUTTONS ")}
for t,enabled in [(100,0),(150,1),(900,1),(2100,0),(2720,1),(3200,1),(5100,1)]:
    assert rows[t]["view"]==4 and bool(rows[t]["leds"]&(1<<3))==bool(enabled),(t,rows[t])
assert rows[470]["view"]==0 and rows[470]["arp"]==1
assert rows[3200]["arp"]==0 and rows[3800]["arp"]==1
assert rows[4500]["arp"]==0 and rows[4500]["seq"]==1
assert rows[5300]["arp"]==0
assert re.findall(r"^SEQ (\d+) step=",log,re.M)==["4500","4625","4750","4875"]
with wave.open(str(p/"dinghy.wav"),"rb") as f:
    rate=f.getframerate(); channels=f.getnchannels()
    data=array("h",f.readframes(f.getnframes()))
def window(a,b): return data[int(a*rate)*channels:int(b*rate)*channels]
assert max(map(abs,data))<32767
for a,b in [(.56,.60),(.82,.87),(1.19,1.23),(3.09,3.15),(4.12,4.17)]:
    assert any(window(a,b)),(a,b)
for a,b in [(2.58,2.68),(3.7,4.08),(5.1,5.9)]:
    assert not any(window(a,b)),(a,b)
print("Arpeggiator latch: released notes, new chord, order/octaves, physical/MIDI capture, page navigation, SEL LED, stop/restart and sequencer handoff: PASS")
PY
