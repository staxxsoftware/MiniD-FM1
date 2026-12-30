# MiniD — 2026-12-30 Preview

## MiniD branding update

- The independent instrument is now called MiniD.
- Amber MiniD startup wordmark, all six synth pages, chord, arpeggiator,
  sequencer, lights, MIDI settings and sound/pattern save/load screens.
- Startup branding uses existing drawing strips; the logo dismisses on
  notes or controls or after 600 ms, without delaying audio/MIDI processing.
- Application rescue/crash titles and the embedded update loader show
  MiniD. External M-bootloader, FM-1_990 product identity and storage
  identifiers are unchanged.
- All existing factory/user sounds, sequencer/ARP and LED settings behave
  as in the previous preset recall preview. No new storage format change.
- Default, long-envelope, and notes during startup rendered identical WAV
  data against that preceding build.

## Included

- Six retro-styled synth control pages, direct FM-1 button navigation.
- Three oscillators, five waveforms, oscillator mixer, noise, filter
  emphasis/contour/key tracking, amp and filter contours, linked release
  switch, glide, oscillator 3 LOW/routing and MIDI CC1 modulation.
- 32 original factory presets and 32 persistent user sound slots.
- 32-step, two-bar 4/4 step-entry sequencer; 16 saved pattern slots.
- Four-direction arpeggiator, adjustable division/tempo/octaves/gate and latch.
- One-key chord mode: seven types, inversions and open voicing.
- Independent key and button LED brightness, idle lighting, saved settings.
- Existing USB device MIDI/audio, TRS MIDI input, and optional USB MIDI
  host input on FM-1. Host mode uses an externally powered connection,
  starts only on confirmation, and resets to device mode at boot.
- Existing updater and independent bootloader recovery compatibility.

## Preset recall update

- Factory presets restore all sound parameters, chord OFF (root/close)
  and a zero modulation wheel. All 32 are checked against their exact
  existing synthesis settings.
- User presets now save and restore chord mode, type, inversion, voicing
  and wheel value along with their existing sound parameters.
- Master tuning, live pitch bend, octave, MIDI channel, USB role, lighting,
  ARP/SEQ configuration, transport and latch remain independent.
- Old MND1 banks load without writing flash. Their existing content is
  retained and new fields default to OFF/zero. The next verified save
  upgrades an alternate sector to MND2. Old firmware cannot read the
  extended format: retain a verified pre-install backup for rollback.
- New regressions cover all 32 factory sounds, two distinct saved user
  sounds, live recall during ARP/SEQ, old-format migration and an
  interrupted upgrade. Existing audio regression remains byte-identical.

## Inherited reliability changes

- MIDI notes now have independent USB/TRS and channel ownership.
  Physical keys retain the output channel used at note-on.
- CC123 releases the sending channel's notes without cutting other
  sources; CC120 clears the affected latch and silences an unowned voice.
- HOME held + PLAY is a global internal panic; it clears the held and
  latched notes and stops the sequencer and arpeggiator.
- USB session loss clears stale MIDI and keeps other sources intact.
  The input-only USB host selects a valid input interface even when an
  output-only interface precedes it.
- Range, chord and vibrato phase increments cannot wrap above Nyquist.
- Legacy MIDI channel/octave flash save errors are visible and retryable.
- Preset recall keeps the old synthesis record layout and extends the bank format. See below.

## Status and known limitations

**Preview, not a stable public hardware-validated release.**

The application, loader and fwsc package were built using the actual
JieLi target toolchain. The companion tests exercise synthesis, panels,
patch/pattern storage, timing, arpeggiator/latch, chord pitches and actual
USB host code against a modeled controller. The default audio and long-envelope regression remained byte-for-byte
identical against the preceding preset-recall build. New audio, MIDI ownership,
panic and failure-injection tests pass. The preceding reliability release also completed the documented
AddressSanitizer and UndefinedBehaviorSanitizer host cases.

The project owner successfully flashed and tested an earlier firmware on
their physical FM-1 (old 0x856014 flash). This branded
build has not yet been confirmed on a physical device. USB-host controller
compatibility, LEDs, persistent flash behavior, audio quality and real
hardware update/recovery remain acceptance checks for this preview.
No assertion of compatibility with every FM-1 revision is made. Only
the FM-1 package is supplied; SMK-37 is not a release target.

Native Bluetooth LE MIDI is not present. It needs the compatible AC79
Bluetooth stack, radio integration and device testing. USB host handles
class-compliant USB MIDI 1.0 input, not controller output or MIDI 2.0 UMP.
It cannot simultaneously be a computer-facing USB device. Power attached
controllers externally; do not connect two USB hosts to each other.
Traditional MIDI messages, notes and velocity, CC1 and all-notes-off use
the existing MIDI mapping; external clock messages are received but
the internal arp and sequencer do not synchronize to that clock.

The synth is monophonic; chord mode is three oscillators sharing one
filter/envelope, not three polyphonic voices. Chord settings and wheel depth are saved with user sounds; arp latch
is session-only. Generated arp/sequence/chord notes are not transmitted
as MIDI note streams. There is no real-time sequencer recording,
independent release parameter, analog circuit-perfect model or preset
name editor. The physical keyboard and standard MIDI note input remain
usable in either USB mode.

The packaged binary uses the existing FM-1_990 product code while
showing MiniD in its own app and loader screens. Distribution release name
is date-based; the binary's identity/version is unchanged to avoid
introducing untested flash/update changes. The archive does not include
an image with a changed flash identity.

## Source and distribution

MiniD is an independent derivative of Dinghy, Felucca and the
credited platform projects, and is not affiliated with M-VAVE, Moog,
Hügelton Instruments or the recovery utility authors. See source/LICENSE,
source/LICENSING.md and source/LICENSES for the detailed notices.
The embedded packaging files come from JieLi's AC79 SDK; its Apache-2.0
text accompanies the release. The SDK and compiler themselves are
downloadable build prerequisites, not redistributed here.

The release excludes the restricted upstream logo assets, original
stock firmware, personal flash dumps, personal settings, internal Git
history, private build-kit archives, and old development binaries.
The source folder is a self-contained MiniD project snapshot, not a
patch series; it contains the source for this exact application build.
The optional source-update.patch applies only to the preceding preset recall
source, not to a stock Dinghy project. See SOURCE-SYNC.md.
