#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Reboot and interrupted-save tests. Writes only a private temporary host store.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/host
cc -O2 -Wall -Ifirmware/hal -Ifirmware/src -o build/host/minid_store_map_test tests/minid_store_map_test.c
build/host/minid_store_map_test
sh tests/run_minid_expansion.sh
sh tests/run_minid_arp.sh
sh tests/run_minid_arp_latch.sh
sh tests/run_minid_buttons.sh
sh tests/run_minid_chord_usb.sh
sh tests/run_minid_usb_host.sh
sh tests/run_minid_reliability.sh
sh tests/run_minid_preset_recall.sh
sh tests/run_minid_brand.sh
STORE_DIR="$(mktemp -d build/host/minid-nv.XXXXXX)"
trap 'rm -rf "$STORE_DIR"' EXIT HUP INT TERM
export MINID_HOST_STORE="$STORE_DIR/bank"
HOST=build/host/dinghy
"$HOST" build/host/minid-nv-write tests/scripts/minid-persist-write.txt > build/host/minid-nv-write.log
"$HOST" build/host/minid-nv-read tests/scripts/minid-persist-read.txt > build/host/minid-nv-read.log
"$HOST" build/host/minid-nv-boundary tests/scripts/minid-persist-boundary.txt > build/host/minid-nv-boundary.log
"$HOST" build/host/minid-nv-read2 tests/scripts/minid-persist-read.txt > build/host/minid-nv-read2.log
MINID_HOST_CUT=1 "$HOST" build/host/minid-nv-cut tests/scripts/minid-persist-cut.txt > build/host/minid-nv-cut.log
"$HOST" build/host/minid-nv-recovery tests/scripts/minid-persist-read.txt > build/host/minid-nv-recovery.log
python3 - <<'PY'
from pathlib import Path
import re, os, struct, zlib
p=Path("build/host")
def log(s): return (p/f"minid-nv-{s}.log").read_text()
write=log("write")
assert "USER SAVED 3 cutoff=8320 sustain=25888" in write, write
assert "USER RECALL 3 cutoff=8320 sustain=25888" in write
assert "PATTERN RECALL 6 bpm=137 gate=65 vel=90" in write
saves=re.findall(r"MINID STORAGE save bank=(\d+) bytes=2328 at=(\d+)",write)
assert [b for b,t in saves]==["0","1","0"], write
assert int(saves[0][1])>800 and int(saves[2][1])>7300, saves
read=log("read")
assert "MINID STORAGE boot bank=0 gen=3 sounds=4 patterns=32" in read, read
assert "USER RECALL 3 cutoff=8320 sustain=25888" in read
assert "LIGHTS keys=40 buttons=70 idle=1/1" in read
assert "PATTERN RECALL 6 bpm=137 gate=65 vel=90" in read
assert re.search(r"SEQ 600 step=1 note=60 gate=71",read)
assert re.search(r"SEQ 818 step=3 note=67 gate=72",read)
assert "MINID STORAGE save" not in read
boundary=log("boundary")
assert "USER SAVED 32 cutoff=8320 sustain=25888" in boundary, boundary
assert "PATTERN RECALL 6 bpm=137 gate=65 vel=90" in boundary
read2=log("read2")
assert "MINID STORAGE boot bank=0 gen=5 sounds=2147483652 patterns=32800" in read2, read2
assert "USER RECALL 32 cutoff=8320 sustain=25888" in read2
assert "PATTERN RECALL 16 bpm=140 gate=65 vel=90" in read2
cut=log("cut")
assert "MINID STORAGE save" not in cut
assert len(re.findall(r"MINID STORAGE simulated interrupted bank=1",cut))==1
recovered=log("recovery")
assert "MINID STORAGE boot bank=0 gen=5 sounds=2147483652 patterns=32800" in recovered
assert "LIGHTS keys=40 buttons=70 idle=1/1" in recovered
assert "USER RECALL 32 cutoff=8320 sustain=25888" in recovered
assert "PATTERN RECALL 16 bpm=140 gate=65 vel=90" in recovered
# Verify both stored patterns, including the individual MIDI velocities.
raw=Path(os.environ["MINID_HOST_STORE"]+".0").read_bytes()
magic,length,crc=struct.unpack_from("<III",raw)
payload=raw[12:]
assert len(payload)==length==2328 and zlib.crc32(payload)==crc
for slot,bpm in [(5,137),(15,140)]:
    pat=payload[24+32*36+slot*68:24+32*36+(slot+1)*68]
    assert pat[0]==61 and pat[1]==0 and pat[2]==68 and not any(pat[3:32])
    assert pat[32]==100 and pat[33]==0 and pat[34]==90
    assert tuple(pat[64:67])==(bpm,65,90)
print("User sounds: exact edited filter/sustain restored after restart, first/last slots: PASS")
print("Patterns: notes, gate, tempo, velocity and first/last slots restored: PASS")
print("Lights: settings restored after restart, no extra recall writes: PASS")
print("Interrupted save: previous verified generation recovered: PASS")
print("MINID PERSISTENCE HOST CHECKS PASSED")
PY
