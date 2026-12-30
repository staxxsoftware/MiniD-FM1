#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/host
export MINID_HOST_CHORD=1 MINID_HOST_BUTTONS=1
for name in chord usb-role; do
    sh tests/run_host.sh "tests/scripts/minid-$name.txt" > "build/host/minid-$name.log"
    cp build/host/dinghy.wav "build/host/minid-$name.wav"
done
python3 - <<'PY'
from pathlib import Path
import re, wave, array, math, sys

p = Path("build/host")
def events(name):
    log = (p / f"minid-{name}.log").read_text()
    e = [(int(t), int(state), tuple(map(int, (a,b,c))))
         for t,state,a,b,c in re.findall(r"CHORD (\d+) state=(\d+) steps=(\d+),(\d+),(\d+)",log)]
    assert e, log
    return log, e
def latest(e,t):
    return [v for v in e if v[0] <= t][-1]
def pcm(name):
    with wave.open(str(p/f"minid-{name}.wav"), "rb") as f:
        assert f.getsampwidth()==2 and f.getnchannels()==2
        rate=f.getframerate()
        a=array.array("h",f.readframes(f.getnframes()))
        if sys.byteorder != "little": a.byteswap()
    assert max(map(abs,a)) < 32767, "clipping"
    return rate,a[::2]
def rms(a):
    assert len(a)
    return math.sqrt(sum(x*x for x in a)/len(a))
def section(rate,a,s,e):
    return a[round(s*rate):round(e*rate)]

log,e=events("chord")
root=25480118
for t,state,intervals in [
    (500,1,[0,4,7]),(1200,2,[0,3,7]),(1900,3,[0,2,7]),
    (2600,4,[0,5,7]),(3300,5,[0,3,6]),(4000,6,[0,4,8]),
    (4700,7,[0,7,12]),(5400,1,[0,4,7]),(6100,9,[4,7,12]),
    (6800,17,[7,12,16]),(7500,49,[7,24,16]),
    (9500,49,[7,24,16]),(10660,49,[14,31,23]),
    (10780,49,[7,24,16]),(10900,49,[14,31,23])]:
    _,actual_state,steps=latest(e,t)
    assert actual_state==state, (t,state,actual_state)
    for step,interval in zip(steps,intervals):
        expected=root*2**(interval/12)
        assert abs(step/expected-1)<0.00002,(t,step,expected)
assert latest(e,8200)[1:] == (48,(25480118,25559743,12779871))
assert [(int(t),int(n)) for t,n in re.findall(r"ARP (\d+) note=(\d+)",log)] == [(10500,60),(10625,67),(10750,60),(10875,67)]
r,a=pcm("chord")
for s in [0.6,1.2,1.9,2.6,3.3,4.0,4.7,5.4,6.1,6.8,7.5,8.2,9.5,10.6]:
    assert rms(section(r,a,s,s+0.1))>50,s
assert rms(section(r,a,11.4,11.49))==0
# Check the actual rendered chord, not just its tuning variables.
def magnitude(s,e,note):
    samples=section(r,a,s,e)
    phase=2*math.pi*440*2**((note-69)/12)/r
    n=len(samples)
    w=[x*(0.5-0.5*math.cos(2*math.pi*i/(n-1))) for i,x in enumerate(samples)]
    return math.hypot(sum(x*math.cos(phase*i) for i,x in enumerate(w)),
                      sum(x*math.sin(phase*i) for i,x in enumerate(w)))/n
assert magnitude(.65,.93,64)>3*magnitude(.65,.93,63)
assert magnitude(1.35,1.63,63)>3*magnitude(1.35,1.63,64)
print("Chords: pitch ratios, all shapes, inversions, open voicing, audible major/minor, OFF restoration and latched arpeggio: PASS")

log,e=events("usb-role")
assert re.findall(r"USB ROLE (\d+) host=(\d+)",log)==[("500","1"),("1100","0")]
assert "view=6" in log
assert latest(e,800)[2][0]==38177042
assert latest(e,1200)[2][0]==32102938
assert latest(e,1400)[2][0]==25480118
r,a=pcm("usb-role")
assert rms(section(r,a,1.35,1.45))>50
assert rms(section(r,a,2.0,2.15))==0
print("USB role UI: explicit confirmation, source-owned notes, local/TRS survival and release: PASS")
PY
