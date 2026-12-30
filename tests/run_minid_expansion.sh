#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Host-only regression for the factory bank, sequencer and lighting controls.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/host
cc -O2 -Wall -Ifirmware/hal -o build/host/fm1_light_pwm_test tests/fm1_light_pwm_test.c
build/host/fm1_light_pwm_test
sh tests/run_host.sh tests/scripts/minid-presets.txt > build/host/minid-presets.log
cp build/host/dinghy.wav build/host/minid-presets.wav
sh tests/run_host.sh tests/scripts/minid-sequence.txt > build/host/minid-sequence.log
cp build/host/dinghy.wav build/host/minid-sequence.wav
sh tests/run_host.sh tests/scripts/minid-lights.txt > build/host/minid-lights.log
python3 - <<'PY'
from array import array
from pathlib import Path
import re, wave, math, sys, hashlib
out=Path("build/host")
def read(name):
    with wave.open(str(out/name),"rb") as f:
        assert f.getsampwidth()==2 and f.getnchannels()==2
        rate=f.getframerate()
        data=array("h", f.readframes(f.getnframes()))
        if sys.byteorder!="little": data.byteswap()
    assert max(map(abs,data))<32767, "clipped samples"
    return rate,data
def window(rate,data,a,b):
    return data[int(a*rate)*2:int(b*rate)*2]
r,data=read("minid-presets.wav")
signatures=set()
for i in range(32):
    x=window(r,data,3*i+1.1,3*i+1.6)
    rms=math.sqrt(sum(v*v for v in x)/len(x))
    assert rms>20, (i,rms)
    signatures.add(hashlib.sha256(x.tobytes()).digest())
    print(f"Preset {i+1:02}: RMS={rms:.1f}, peak={max(map(abs,x))}")
assert len(signatures)==32
log=(out/"minid-presets.log").read_text()
assert [int(x) for x in re.findall(r"FACTORY RECALL (\d+) ",log)]==list(range(2,33))+[1]
log=(out/"minid-sequence.log").read_text()
events=[tuple(map(int,m)) for m in re.findall(r"SEQ (\d+) step=(\d+) note=(-?\d+) gate=(\d+)",log)]
first=[event for event in events if event[0]<6000]
second=[event for event in events if event[0]>=6000]
assert len(first)==34, events
for i,(t,step,note,gate) in enumerate(first):
    assert t==1000+125*i and step==1+i%32 and gate==94, (i,t,step,note,gate)
    assert note=={1:60,3:67,17:48,32:72}.get(step,-1), (step,note)
# After CLEAR, test a non-integer interval at 137 BPM and 100 percent gate.
expected=0
while 6100+expected*15000//137<9700: expected+=1
assert len(second)==expected, second
for i,(t,step,note,gate) in enumerate(second):
    assert t==6100+i*15000//137 and step==1+i%32 and note==-1, (i,t,step,note)
    assert gate==(i+1)*15000//137-i*15000//137, (i,gate)
r,data=read("minid-sequence.wav")
for a,b in [(1.00,1.09),(1.25,1.33),(3.035,3.085),(4.88,4.96),(5.01,5.09)]:
    assert any(window(r,data,a,b)), (a,b)
assert not any(window(r,data,5.7,9.8)), "stuck note after STOP or CLEAR"
print("Sequencer: step-entry, 120/137 BPM timing, gate, 32-step wrap, STOP and CLEAR: PASS")
log=(out/"minid-lights.log").read_text()
for pattern in ["keys=30 buttons=100 idle=0/0","keys=30 buttons=60 idle=1/1",
                "keys=0 buttons=100 idle=1/1","keys=100 buttons=0 idle=0/0"]:
    assert "LIGHTS "+pattern in log, pattern
print("Lighting: independent controls, idle and limits: PASS")
print("MINID EXPANSION HOST CHECKS PASSED")
PY
