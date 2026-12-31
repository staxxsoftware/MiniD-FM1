#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Test all factory recalls, two independent user sounds, and migration
# across alternating v1/v2 storage records including interrupted save.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/host
D=$(mktemp -d build/host/minid-preset.XXXXXX)
trap 'rm -rf "$D"' EXIT HUP INT TERM
cc -O2 -Wall -Wno-unused-function -DDINGHY_HOST -DAPP_VER='"dev"' -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -o build/host/dinghy firmware/src/dinghy.c
HOST=build/host/dinghy
export MINID_HOST_PRESET=1
export MINID_HOST_STORE="$D/bank"
python3 - "$D" <<'PY'
from pathlib import Path
import sys
d=Path(sys.argv[1])
ref=["100 enc 6 32"]
dirty=["100 enc 6 32"]
for i in range(1,32):
    t=100+i*400
    ref.append(f"{t+250} enc 6 1")
    for offset,action in [
        (0,"btn 8"),(10,"enc 2 1"),(20,"enc 3 1"),
        (30,"btn 6"),(40,"enc 2 -1"),(50,"btn 2"),(60,"enc 2 3"),
        (70,"btn 4"),(80,"enc 2 1"),(90,"btn 3"),(100,"btn 3"),
        (110,"enc 2 2"),(120,"enc 3 1"),(130,"enc 4 1"),
        (140,"midi 0xB0 1 93"),(250,"enc 6 1")
    ]: dirty.append(f"{t+offset} {action}")
for name,lines in [("factory-ref",ref),("factory-dirty",dirty)]:
    (d/f"{name}.txt").write_text("\n".join(lines+["13000 end"])+"\n")
PY
for x in factory-ref factory-dirty; do
    "$HOST" "$D/$x" "$D/$x.txt" > "$D/$x.log"
done
"$HOST" "$D/write" tests/scripts/minid-preset-recall-write.txt > "$D/write.log"
"$HOST" "$D/read" tests/scripts/minid-preset-recall-read.txt > "$D/read.log"
python3 - "$D" <<'PY'
import sys,re,struct,zlib
from pathlib import Path
d=Path(sys.argv[1])
def log(name): return (d/f"{name}.log").read_text()
def records(name):
    return [(int(i),int(c),int(w),int(m),bytes.fromhex(data)) for i,c,w,m,data in re.findall(
        r"PRESET RECALL (\d+) chord=(\d+) wheel=(\d+) master=(-?\d+) data=([0-9a-f]+)",log(name))]
ref=records("factory-ref"); dirty=records("factory-dirty")
assert len(ref)==32 and [i for i,*_ in ref]==list(range(32))
assert all(c==w==0 for i,c,w,m,p in ref)
assert ref==dirty, "Factory recall differs after sound edits"
print("All 32 factory patches: exact 36 original synthesis bytes with chord OFF and wheel zero after edits: PASS")
write=records("write"); read=records("read")
u1=[v for v in write if v[0]==32]; u2=[v for v in write if v[0]==33]
assert len(u1)>=2 and len(u2)>=2
assert all(v[1:]==u1[0][1:] for v in u1)
assert all(v[1:]==u2[0][1:] for v in u2)
assert u1[0][1:4]==(50,68,25) and u2[0][1:4]==(9,20,25)
assert u1[0][4]!=u2[0][4]
assert [(i,c,w) for i,c,w,m,p in read]==[(33,9,20),(32,50,68),(33,9,20),(0,0,0)]
assert read[0][4]==read[2][4]==u2[0][4] and read[1][4]==u1[0][4]
assert read[3][4]==ref[0][4]
assert "MINID STORAGE save" not in log("read")
assert log("write").count("PRESET GLOBALS ch=2 oct=1 keys=70 buttons=80 arp=1 seq=0 latch=1")==3
assert "PRESET GLOBALS ch=2 oct=1 keys=70 buttons=80 arp=0 seq=1 latch=1" in log("write")
assert "PRESET GLOBALS ch=0 oct=0 keys=70 buttons=80" in log("read")
print("User recall/reboot: exact distinct chord, wheel, filter settings; global tune/MIDI/octave/lights and ARP/SEQ preserved while browsing: PASS")
# Make a previous-format fixture from the same stable prefix. The newest
# old record must beat an older valid v2 record. Include a saved pattern.
raw=(d/"bank.0").read_bytes()
magic,n,crc=struct.unpack_from("<III",raw)
assert n==2328 and zlib.crc32(raw[12:])==crc
payload=bytearray(raw[12:12+2264])
assert struct.unpack_from("<I",payload)[0]==0x32444e4d
struct.pack_into("<II",payload,0,0x31444e4d,10)
struct.pack_into("<I",payload,12,1<<5)
payload[17]=5
off=24+32*36+5*68
payload[off:off+68]=bytes([61,0,68]+[0]*29+[100,0,90]+[0]*29+[137,65,90,0])
v1=struct.pack("<III",magic,2264,zlib.crc32(payload))+payload
(d/"old.0").write_bytes(v1)
(d/"old.1").write_bytes(raw)
(d/"old.original").write_bytes(v1)
PY
export MINID_HOST_STORE="$D/old"
"$HOST" "$D/migrate-read" tests/scripts/minid-preset-recall-read.txt > "$D/migrate-read.log"
cmp "$D/old.0" "$D/old.original"
MINID_HOST_CUT=1 "$HOST" "$D/migrate-cut" tests/scripts/minid-preset-recall-upgrade.txt > "$D/migrate-cut.log"
cmp "$D/old.0" "$D/old.original"
"$HOST" "$D/migrate-recover" tests/scripts/minid-preset-recall-read.txt > "$D/migrate-recover.log"
"$HOST" "$D/migrate-write" tests/scripts/minid-preset-recall-upgrade.txt > "$D/migrate-write.log"
cmp "$D/old.0" "$D/old.original"
"$HOST" "$D/migrate-reboot" tests/scripts/minid-preset-recall-read.txt > "$D/migrate-reboot.log"
python3 - "$D" <<'PY'
from pathlib import Path
import re,struct,sys,zlib
d=Path(sys.argv[1])
def log(name): return (d/f"{name}.log").read_text()
def recalls(name): return [(int(i),int(c),int(w)) for i,c,w in re.findall(r"PRESET RECALL (\d+) chord=(\d+) wheel=(\d+)",log(name))]
for name in ("migrate-read","migrate-recover"):
    assert "MINID STORAGE boot bank=0 gen=10 sounds=3 patterns=32" in log(name)
    assert recalls(name)==[(33,0,0),(32,0,0),(33,0,0),(0,0,0)]
    assert "PATTERN RECALL 6 bpm=137 gate=65 vel=90" in log(name)
    assert "PRESET GLOBALS ch=0 oct=0 keys=70 buttons=80" in log(name)
    assert "MINID STORAGE save" not in log(name)
assert "MINID STORAGE simulated interrupted bank=1" in log("migrate-cut")
assert "MINID STORAGE save bank=1 bytes=2328" in log("migrate-write")
assert "MINID STORAGE boot bank=1 gen=11 sounds=3 patterns=32" in log("migrate-reboot")
assert recalls("migrate-reboot")==[(33,41,28),(32,0,0),(33,41,28),(0,0,0)]
raw=(d/"old.1").read_bytes(); old=(d/"old.0").read_bytes()
magic,n,crc=struct.unpack_from("<III",raw)
assert n==2328 and zlib.crc32(raw[12:])==crc
assert raw[12+8:12+2264]==old[12+8:], "v1 sound/pattern/light prefix changed"
assert raw[12+2264+1]==41 and raw[12+2264+32+1]==28
print("V1 migration: latest old record selected, defaults for new controls, no boot writes, old data survives interrupted and verified upgrades: PASS")
PY

# Start with two different saved sounds. A failed delete must leave both
# original slots available, including the last-saved sound at startup.
for mode in delete delete-other; do
    cp "$D/bank.0" "$D/$mode.0"
    cp "$D/bank.1" "$D/$mode.1"
done
export MINID_HOST_STORE="$D/delete"
MINID_HOST_CUT=1 "$HOST" "$D/delete-cut" tests/scripts/minid-preset-delete.txt > "$D/delete-cut.log"
"$HOST" "$D/delete-recover" tests/scripts/minid-preset-recall-read.txt > "$D/delete-recover.log"
"$HOST" "$D/delete" tests/scripts/minid-preset-delete.txt > "$D/delete.log"
"$HOST" "$D/delete-reboot" tests/scripts/minid-preset-recall-read.txt > "$D/delete-reboot.log"
export MINID_HOST_STORE="$D/delete-other"
"$HOST" "$D/delete-other" tests/scripts/minid-preset-delete-other.txt > "$D/delete-other.log"
"$HOST" "$D/delete-other-reboot" tests/scripts/minid-preset-recall-read.txt > "$D/delete-other-reboot.log"
python3 - "$D" <<'PY'
import re
import struct
import sys
from pathlib import Path

d = Path(sys.argv[1])
def log(name):
    return (d / f"{name}.log").read_text()

def recalls(name):
    return [int(slot) for slot in re.findall(r"PRESET RECALL (\d+)", log(name))]

original_side, original = max(
    ((side, (d / f"bank.{side}").read_bytes()[12:]) for side in (0, 1)),
    key=lambda pair: struct.unpack_from("<I", pair[1], 4)[0],
)
generation = struct.unpack_from("<I", original, 4)[0]
new_side = 1 - original_side

cut = log("delete-cut")
assert cut.count(f"MINID STORAGE simulated interrupted bank={new_side}") == 1, cut
assert "USER DELETED" not in cut
recover = log("delete-recover")
assert f"gen={generation} sounds=3 patterns=0" in recover, recover
assert recalls("delete-recover") == [33, 32, 33, 0]

delete = log("delete")
assert delete.count("MINID STORAGE save") == 1, delete
assert "USER DELETED 2" in delete and "USER SAVED" not in delete
assert recalls("delete") == [33, 0]
reboot = log("delete-reboot")
assert f"gen={generation + 1} sounds=1 patterns=0" in reboot and "MINID STORAGE save" not in reboot
assert recalls("delete-reboot") == [32, 0, 1]

other = log("delete-other")
assert other.count("MINID STORAGE save") == 1 and "USER DELETED 1" in other
assert recalls("delete-other") == [33]
other_reboot = log("delete-other-reboot")
assert f"gen={generation + 1} sounds=2 patterns=0" in other_reboot
assert recalls("delete-other-reboot") == [33, 31, 33, 0]

for name, removed, remaining, last in [("delete", 1, 0, 255), ("delete-other", 0, 1, 1)]:
    payload = (d / f"{name}.{new_side}").read_bytes()[12:]
    assert payload[16] == last
    assert payload[17:24] == original[17:24]
    for slot in (removed, remaining):
        offset = 24 + slot * 36
        sound = payload[offset:offset + 36]
        values = bytes((payload[2264 + slot], payload[2296 + slot]))
        if slot == removed:
            assert sound == bytes(36) and values == bytes(2)
        else:
            assert sound == original[offset:offset + 36]
            assert values == bytes((original[2264 + slot], original[2296 + slot]))
    assert payload[24 + 32 * 36:2264] == original[24 + 32 * 36:2264]
print("User preset deletion: confirmation, cancellation, interrupted write, recall and reboot: PASS")
print("MINID PRESET RECALL CHECKS PASSED")
PY
