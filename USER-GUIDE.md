# MiniD — instrument guide

**FM-1 preview · 30 December 2026**

MiniD is a three-oscillator, digital subtractive synthesizer with a
retro-inspired panel. It is monophonic in ordinary operation; chord
mode distributes intervals across the three oscillators, sharing the
filter and amplitude envelope. The physical FM-1 keys are used; there
is no separate virtual keyboard.

## Six synth pages — four knobs

| Section (button) | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
| --- | --- | --- | --- | --- |
| Oscillators (HOME) | Octave range | Waveform | OSC2/3 fine tune | OSC3 key tracking |
| Mixer (EDIT) | OSC1 level | OSC2 level | OSC3 level | Noise level |
| Filter (FX) | Cutoff | Emphasis | Contour amount | Keyboard tracking |
| Envelopes (ENV) | Attack | Decay | Sustain | Release status (read-only) |
| Performance (SEL) | Glide | Decay switch | Master tune | MIDI channel |
| Modulation (LFO) | Mod wheel | OSC3 key tracking | OSC3 range | Filter modulation |

Turn ALGORITHM on Oscillators to select OSC1/OSC2/OSC3; on Mixer to
select noise color; on Envelopes to select amp/filter contour (or press
ENV again). SELECT scrolls between the six pages. MASTER is the physical
volume control. PRESETS recalls factory and saved sounds. OCT-/OCT+
change keyboard octave.

Waveforms: triangle, saw, square, 25% pulse and 10% pulse. Oscillator 3
has a LOW range and can run independently of the keyboard for modulation.
OSC2/3 fine tuning is a positive detune against the reference oscillator;
OSC1 tuning is set through the Performance master tune control. Filter
cutoff is displayed as a coefficient rather than calibrated Hz. The
filter is a digital approximation, not a component-accurate analog
circuit model. Noise color and the three independent mixer levels are
selectable.

Envelope time controls run clockwise for longer attack/decay; sustain
is a level. The decay switch links release to the decay rate when ON,
or uses a fast release when OFF; the envelope page does not provide an
independent release knob. MIDI CC1 controls OSC3-driven pitch modulation
and, when enabled, filter modulation.

### Further controls and saving

For the physical FM-1 instrument and host simulator. The six synth pages
retain their previous control assignments, with an original charcoal,
ivory, amber and walnut-toned instrument-panel appearance. The MiniD
wordmark appears at startup and across all control pages, including
sound/pattern banks and the update/rescue screen. The logo dismisses
when you play or adjust a control (or after 600 ms of inactivity).
The internal FM-1_990 product identity and storage keys are unchanged.

## FM-1 physical button map

The bottom of every synth page shows the six matching panel buttons.
The selected page button illuminates (subject to your saved LED settings).
Turning SELECT still navigates sequentially between the six pages.

| Button | Function |
|---|---|
| HOME | Oscillators |
| EDIT | Mixer; on SEQ, hold for EDIT + FX to clear |
| FX | Filter (cutoff, emphasis, contour, key tracking); on SEQ, insert a rest |
| ENV | Amp contour, press again for filter contour, then alternate |
| SEL | Performance (glide, decay, master tune, MIDI channel); on SEQ, load a pattern; on ARP, toggle latch |
| LFO | Modulation (wheel, OSC 3 keyboard tracking/range, filter modulation) |
| GLO | LED settings / exit |
| ARP | Arpeggiator / exit |
| SEQ | Sequencer / exit |
| REC | Jump to the sequencer and arm recording; toggle record on SEQ |
| PLAY | Start/stop the active sequencer or arpeggiator |
| HOME held + PLAY | Panic: all internal sound off, stop sequencer and arpeggiator |
| SAVE | Save sound, pattern or lights depending on the view |
| OCT-/OCT+ | Octave down/up |

FX selects the existing filter section, not a new digital effects processor.
ENV starts with the amp contour whenever entered from another section.
ALGORITHM still selects the oscillator or envelope sub-bank, noise color,
sequence step pitch or arpeggiator note division as appropriate.
Navigation does not change the sound; it only changes which settings the
four knobs control. During the sequencer, HOME then FX/EDIT/SEL is a
shortcut to filter/mixer/performance without triggering rest/clear/load.
Bank dialogs use the controls shown on screen. FX, ENV, LFO, EDIT and REC
are ignored in these dialogs. HOME exits or cancels a confirmation.

## Sound banks

Turn **PRESETS** to browse 32 original factory sounds followed by saved
user slots U01–U32. Empty user slots are skipped. A star marks edits.
Recalling a sound replaces unsaved edits: oscillator settings, mixer and
noise, filter (including modulation and key tracking), contours, glide,
decay switch, chord type/inversion/voicing and modulation depth. All 32
factory sounds have chord OFF (root/close defaults) and wheel 0. User
sounds restore the values saved in their own slot, including chord and
wheel. Subsequent MIDI CC1 messages or panel adjustments can still change
the wheel normally. Master tuning, pitch bend, MIDI channel, keyboard
octave, USB role and lighting are independent instrument controls.
ARP/SEQ transport, latch and pattern settings also remain independent so
you can change sounds during playback. Factory sounds retain their
original synthesis settings. There is no custom name entry.

| 01–08 | 09–16 | 17–24 | 25–32 |
|---|---|---|---|
| 01 INIT | 09 SLOW SWELL | 17 HOLLOW | 25 VELVET |
| 02 SUB BASS | 10 DUST | 18 OCT AIR | 26 THIN LEAD |
| 03 FAT BASS | 11 DEEP TRI | 19 CLOUD | 27 SWEEP |
| 04 ACID | 12 RUBBER | 20 GLASS | 28 ELECTRO |
| 05 WARM LEAD | 13 PLUCK | 21 LASER | 29 DARK REED |
| 06 PULSE | 14 ROUND KEY | 22 WIND | 30 BELL TONE |
| 07 BRASS | 15 BUZZ | 23 PINK HAZE | 31 ANALOG AIR |
| 08 SOFT REED | 16 OCTAVE | 24 PERC NOISE | 32 THUNDER |

1. Edit a sound on the synth pages. Press **SAVE** to open the user bank.
2. Turn **Knob 1** or **PRESETS** to select U01–U32. An amber mark
   identifies an occupied slot. The selected slot states EMPTY or
   OCCUPIED, and an overwrite is explicitly labelled.
3. Press **SAVE** again to store. Release keys and wait for
   **SAVED / VERIFIED**. HOME returns to the synth. HOME before the
   confirmation cancels. PLAY/record stop for saving.
4. Recall using PRESETS. The last explicitly saved user sound is
   restored on startup while its slot exists. Browsing alone does not rewrite flash.

To delete one user sound, press **SAVE** to open the user bank. Select an
**OCCUPIED** slot, then press **SEL**. Check the slot number at
**DELETE THIS SOUND?**, then press **SEL** again. **HOME** exits without
deleting, and turning the slot selector cancels the confirmation. Release
the keys and wait for **DELETED / VERIFIED**. The slot is empty and skipped
by PRESETS after restart. If it was the active sound, MiniD switches to
INIT. If it was the last sound saved, MiniD starts with the default sound
next time.

## Sequencer

Press **SEQ** for the 32-step, two-bar 4/4 sequencer. Its clock is
internal, and the notes play the internal monophonic synth.

* **REC** opens the sequencer and arms step entry (or toggles record on the sequencer page). Play one key at a time, or send MIDI notes.
  **FX** inserts a rest; **EDIT + FX** clears the working pattern.
* **Knob 1** step; **Knob 2** tempo (30–240 BPM); **Knob 3** gate
  (10–100%); **Knob 4** physical-key step-entry velocity (1–127).
* **ALGORITHM** transposes the selected step in semitones, starting
  from C4 if empty.
* **PLAY** starts at step 1, looping until stopped. Live notes override
  the sequencer while held. Leave SEQ to edit sounds while it plays.
* **SAVE**, select P01–P16 with Knob 1 or PRESETS, then **SAVE** to
  confirm. Wait for **SAVED / VERIFIED**, then press SEQ to return.
* **SEL** on the sequencer page opens the load bank. Choose a slot
  and press **SEL** to recall it. Empty slots cannot be recalled.
  Press SEQ to return. Saves and loads stop playback.

Patterns include all 32 note/rest and velocity entries, BPM, gate and
step-entry velocity. The last explicitly saved pattern is restored at
startup, stopped. Unsaved edits (including clear) are not retained.
The sequencer is step-entry, not real-time recording.

## Arpeggiator

Press **ARP** to open the dedicated page. Press **PLAY** to enable,
then hold notes on the physical keyboard or send simultaneous MIDI notes.
With latch OFF, release the last held note to stop the arpeggio.
Press PLAY to disable.
ARP again returns to the synth pages while arpeggiation remains enabled.

| Control | Function |
|---|---|
| Knob 1 | Up, down, up/down (no repeated endpoints), press order |
| Knob 2 | 30–240 BPM |
| Knob 3 | 1–3 octaves, skipping notes beyond MIDI 127 |
| Knob 4 | 10–100% gate |
| ALGORITHM | Quarter, eighth, sixteenth or thirty-second notes |
| SEL | Toggle latch; the SEL LED and header show its state |

**Latch:** press SEL on the ARP page to enable or disable latch. Play a
chord with the arpeggiator running, then release all keys; the arpeggio
continues and the header shows LATCHED. A new note after all live keys
have been released replaces the old chord. Notes added while another
key is held join that chord, even if released. Enabling latch while
notes are already held captures them. You can change sounds, direction,
octaves, tempo or gate while the chord plays. Turning latch off releases
the memory and resumes normal held-note behaviour. PLAY stops playback
and clears the remembered notes, but retains the latch setting until
you switch it off or restart the instrument. Latch starts OFF at power-up;
remembered notes and latch state are not saved to flash.

The arpeggiator uses an independent internal clock. Starting it stops
the sequencer, and starting/recording the sequencer stops it. PLAY
outside the dedicated pages stops whichever is running; if neither
is running, PLAY starts the sequencer. The arp begins OFF at power-up,
and its controls are session settings. Both rhythmic features drive
only the internal synth; they do not transmit the generated notes or
use external MIDI-clock synchronization. Physical-key MIDI output
continues as before.

## Chord mode

On the synth pages press **SEL** for Performance, then **SEL** again
for Chord mode. SEL returns to Performance.

| Control | Function |
|---|---|
| Knob 1 | OFF, major, minor, sus2, sus4, diminished, augmented, fifth |
| Knob 2 | Root position, first or second inversion |
| Knob 3 | Close or open voicing |

One note plays a chord using all three oscillators, including when the
note comes from the arpeggiator or sequencer. The oscillators share
one filter and amplifier; this is not three independent polyphonic
voices. Oscillator 1's range supplies the common register. The mixer
levels and waveforms are independent, but OSC 2/3 tuning, range and
keyboard tracking do not change their audible chord intervals while
the mode is active. OSC 3's modulation source continues at its own
configured frequency. Selecting OFF restores the conventional tuning.
High intervals are clamped below Nyquist. Chord type, inversion and
voicing are saved per user sound; selecting a factory sound restores
OFF, root and close voicing. The physical
keyboard's ordinary MIDI output sends the played root, not the chord.

## USB MIDI host (FM-1, hardware validation pending)

The FM-1 has one USB port, which can either face a computer as a USB
device or receive MIDI from a class-compliant USB MIDI 1.0 controller
as a host. It cannot power an attached controller itself. Use an
externally powered hub or appropriate externally powered USB adapter;
do not connect two USB hosts together. This implementation receives
standard channel messages and realtime clock/transport; existing synth
mappings process notes, CC1 and all-notes-off, and the MIDI channel filter
still applies. Not supported here: host MIDI output, MIDI 2.0 UMP,
low-speed devices, or USB audio from a controller.

1. Disconnect the computer's USB cable, and power the FM-1 independently.
2. Press **GLO**, then **SEL** for MIDI Connections.
3. Turn Knob 1 to HOST and press **SAVE**. If the screen says UNPLUG
   COMPUTER, disconnect the computer and confirm again.
4. Connect the externally powered class-compliant controller. Wait for
   USB HOST: READY; WAITING indicates no supported MIDI connection yet.
5. Play the controller's keys. TRS MIDI and the local keys remain usable.
6. Disconnect the controller before changing Knob 1 back to DEVICE
   and pressing SAVE; reconnect the computer after that.

Switching to host disables the computer-facing USB MIDI/audio and updater
until device mode is restored. Rebooting always starts in DEVICE, and
the independent M-Bootloader recovery path is unchanged. Disconnecting
a host controller clears its held notes and stale arp memory while
preserving local/TRS notes and their latched pitches. Device-mode disconnect,
suspend or reset also clears the old USB note session and drops its queued
packets without discarding TRS or new-session notes. The host driver is tested
against a USB controller/register model; physical enumeration and
controller compatibility must be tested on an actual FM-1.

Native Bluetooth LE MIDI is not included in this build. It requires
the compatible AC79 BLE stack and SDK, and working radio integration and
hardware validation before it should be enabled.

## MIDI reliability and emergency silence

Hold **HOME** and press **PLAY** if a note gets stuck. ARP and SEQ stop,
latched and held notes are cleared, and the audio envelope and filter
are silenced at the next render block. Release any keys still held before
playing them again. ALL SOUND OFF appears briefly on the oscillator
page. Matching MIDI releases and CC120 are also sent to active output
channels when the USB device connection is available. This is an
internal panic, not a guarantee that another MIDI device received it.

MIDI USB and TRS notes are tracked separately for each MIDI channel,
and physical keys retain their original MIDI output channel even when
octave or channel selection changes. Note-offs from previously accepted
notes work after a channel change. CC123 releases notes for the sending
port/channel, retaining normal release tails (and intentional ARP latch
memory). CC120 also clears that source/channel's latch memory and
silences the internal voice immediately when no other voice is active.
Other inputs continue playing. High phase increments are bounded below
Nyquist rather than allowed to wrap.

If SETTINGS ERROR appears after changing octave or MIDI channel, wait
until silent, open GLO > SEL (MIDI Connections), leave the USB role
unchanged and press SAVE to retry. This is separate from saved user
sounds, patterns and lights; those have independent error indicators.

## Persistent lights

Press **GLO** for Lights. **Knob 1** sets active key LEDs; **Knob 2**
sets active button LEDs (0–100% in 10% increments). **Knobs 3/4**
enable soft idle backlighting for keys/buttons, independently.
Zero brightness disables that LED group. Press GLO again or HOME
to exit.

The four settings save automatically after two seconds without
adjustment, once the synth is silent and both rhythmic features are
disabled. Press SAVE to request an immediate safe save. Wait for
**LIGHT SETTINGS SAVED** before switching off. If a save fails,
press SAVE to retry. Defaults (100%, idle off) are used on a fresh unit.
Physical LED brightness and flicker still require a device check.

## Storage and recovery

The FM-1 keeps the two alternating MiniD records in reserved global
sectors 0xFD000 and 0xFE000, leaving the legacy settings at 0xFC000
and the bootloader, firmware and pairing regions unchanged. Each record
has an explicit format, generation and CRC; payload is written before
the header and verified on readback. At startup the newest valid
record is used. An interrupted save should leave the prior valid
generation intact; this is not a substitute for a full flash backup.

The preset-recall update reads both original MND1 (2264-byte) records
and new MND2 (2328-byte) records in the same two sectors. In the RAM
copy of an original record, only the new chord/wheel fields default to
zero; the existing sounds, patterns, lights and generation are
retained. Migration writes nothing on boot or preset recall. The next
successful sound, pattern or lighting save writes MND2 to the alternate
sector and verifies it. Older firmware does not understand MND2; after
both banks have been upgraded you need your pre-upgrade full flash
backup to restore the old bank format. Back up before installing and
before downgrading.

No writes occur just from browsing patch slots or at startup; flash
writes are deferred until quiet. Keep the original and working full
flash backups separately, and keep M-Bootloader installed. Firmware
updates must not overwrite these global sectors if saved data is to
survive. A full-flash restore will replace saved sounds and patterns
with whatever is contained in that backup.

## Validation and build

Run `sh tests/run_minid_persistence.sh`. It also executes the expansion
arpeggiator, latch, physical button mapping, chord, USB host model, MIDI reliability and preset recall/migration regressions: all 32 factory patches, two-bar
sequencer timing, LED pulse density, note direction and gate,
independent simulated reboots and interrupted-save recovery.
Host checks never write the physical FM-1 flash. Then run `sh build.sh`
to build the actual hardware firmware. Keep the original backup and
independent bootloader; do not replace the bootloader to install the
application.
