# Modified source notice — MiniD

This distribution is a modified Dinghy/Felucca-derived project, prepared
30 December 2026. Original authorship and license attributions are
retained in source headers, LICENSING.md and the relevant licence texts.
The GPL-3.0-only application/platform distribution contains MPL-2.0
USB host source with its separate notices. The font retains its SIL OFL
notice. The three AC79 SDK files incorporated in the fwsc package retain
their original terms; the Apache-2.0 licence and reference are included.

MiniD's changes include the monophonic synth and oscillator DSP,
mixer/noise, filtering, envelope and performance behavior; the original
six-page user interface and input mapping; factory/user patches,
sequencer/arpeggiator/latch, storage, lighting, chord voicing and USB
host role integration; corresponding simulator models and regression
tests; MIDI ownership, panic, USB session cleanup, pitch clamping and
settings-save failure reporting; and the application rescue input correction. All source needed
to rebuild the app and loader is included. Build tools retain their
existing default firmware identity.

This snapshot is based on the local verified development checkpoint
8672ff3 with the subsequent chord/USB host and reliability, preset recall/storage migration and MiniD branding changes included in full.
The dated distribution label is external to the binary. The included application and platform code corresponds to the tested MiniD branding snapshot.
Distribution-only documents and licence texts were added; the source
README was replaced with MiniD build instructions. The upstream
all-rights-reserved Dinghy logo files, old Dinghy example screen and
automatic upstream publishing workflow are omitted. The omitted
assets/workflow are not needed to build the firmware, and a fresh
rebuild was verified to match the packaged firmware.

Do not treat any of the inherited upstream names or the flash package's
product identifier as an endorsement or a claim of manufacturer origin.
