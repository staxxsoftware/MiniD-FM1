#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Direct page shortcuts, LED feedback, sequencer/bank context and audio identity.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/host
MINID_HOST_BUTTONS=1 sh tests/run_host.sh tests/scripts/minid-button-nav.txt > build/host/minid-button-nav.log
cp build/host/dinghy.wav build/host/minid-button-nav.wav
# Same held note and timing with no navigation events.
awk '$2!="btn" && $2!="enc"' tests/scripts/minid-button-nav.txt > build/host/minid-button-no-nav.txt
sh tests/run_host.sh build/host/minid-button-no-nav.txt > build/host/minid-button-no-nav.log
cmp build/host/minid-button-nav.wav build/host/dinghy.wav
MINID_HOST_BUTTONS=1 sh tests/run_host.sh tests/scripts/minid-button-context.txt > build/host/minid-button-context.log
python3 - <<'PY'
from pathlib import Path
p=Path("build/host")
def rows(name):
    return {int(line.split()[1]):{k:int(v) for k,v in
            (x.split("=") for x in line.split()[2:])}
            for line in (p/f"minid-button-{name}.log").read_text().splitlines()
            if line.startswith("BUTTONS ")}
n=rows("nav")
for ms,page,env,led in [(200,2,0,2),(300,3,0,4),(400,3,1,4),
                         (500,5,1,5),(600,1,1,6),(700,4,1,3),(800,0,1,8),
                         (1000,3,0,4),(1100,3,1,4),(1200,5,1,5)]:
    r=n[ms]
    assert (r["view"],r["page"],r["env"],r["leds"])==(0,page,env,1<<led), (ms,r)
    assert (r["cutoff"],r["attack"],r["f_attack"],r["mod"],r["osc1"],r["glide"])==(5150,12,12,0,100,0)
c=rows("context")
assert c[200]["cutoff"]==5470
assert c[300]["attack"]==14 and c[400]["f_attack"]==15
assert c[500]["mod"]==1 and c[600]["osc1"]==80 and c[700]["glide"]==2
assert (c[800]["view"],c[800]["rec"])==(1,1)
assert c[900]["cursor"]==2 and c[900]["rec"]==1 and c[900]["view"]==1
assert c[1000]["leds"] & (1<<6)
assert (c[1050]["view"],c[1050]["rec"],c[1050]["cursor"])==(1,0,0)
for ms in [1200,1300,1400]:
    assert (c[ms]["view"],c[ms]["bank"],c[ms]["leds"])==(3,2,1<<3)
assert (c[1500]["view"],c[1600]["rec"])==(1,1)
assert (c[1700]["view"],c[1700]["page"],c[1700]["rec"])==(0,5,0)
assert (c[1800]["view"],c[1900]["arp"])==(4,1)
assert (c[2000]["view"],c[2000]["page"],c[2000]["arp"])==(0,2,1)
assert c[2100]["arp"]==0
for ms in [2200,2300]:
    assert (c[ms]["view"],c[ms]["bank"],c[ms]["leds"])==(3,0,1<<9)
assert (c[2400]["view"],c[2400]["page"])==(0,0)
assert c[2500]["view"]==2 and c[2500]["leds"]==1<<7
assert (c[2600]["view"],c[2600]["page"])==(0,2)
assert (c[2700]["view"],c[2700]["page"])==(0,0)
assert "MINID STORAGE save" not in (p/"minid-button-context.log").read_text()
print("Buttons: six direct pages, AMP/FILTER switching, physical LED feedback, actual knob responses: PASS")
print("Buttons: REC shortcut, sequencer FX/EDIT/SEL, protected save dialog, ARP continues across pages: PASS")
print("Buttons: page shortcuts alone preserve held-note audio byte-for-byte")
PY
