# MiniD — FM-1

MiniD is an independent three-oscillator subtractive synth
firmware for the physical M-VAVE FM-1, derived from Dinghy and the
Felucca/SLOOP platform. The application includes retro-styled control
pages, a branded non-blocking startup display, presets, sequencing, arpeggiation/latch, oscillator chord mode,
persistent settings and an experimental USB MIDI host input mode.
The firmware is **not** official M-VAVE or Moog firmware.

The complete user and recovery instructions are in the release root.
For controls, persistence and limits from within this source tree,
see [docs/MINID-EXPANSION.md](docs/MINID-EXPANSION.md).

## Play MiniD in your browser

[MiniD v0.9.2-beta browser build](browser/v0.9.2-beta/README.md) is available as a separate `.rfm1` cartridge, with corresponding source and test results. Open it in FM-1 Pocket Player or a compatible browser simulator. Do not flash it to an FM-1; the hardware `.fwsc` release is unchanged.

## Build from this source

This snapshot contains the complete application and loader source,
linker scripts, generated font, register headers, packaging scripts,
test scripts and test models. No previous patch is needed. The existing
legacy Dinghy build filenames and storage identifiers are retained.
MiniD uses its own FM-1 product code. This is an FM-1 release; do not install on SMK-37.

### Prerequisites

- Linux x86-64, or a Mac/Windows environment with the Linux x86-64
  toolchain run through Docker; for macOS ensure Docker Desktop is running
  and the project path is shared with Docker.
- Python 3 with Pillow, a host C compiler, Git, curl and tar. The optional
  MIDI installer additionally needs mido and python-rtmidi.
- JieLi Linux pi32v2 toolchain and AC79 SDK, obtained from their own sources.

In a fresh environment:

```sh
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install Pillow
sh tools/get_toolchain.sh
git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
  https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git "$HOME/fw-AC79_AIoT_SDK"
```

If they are already installed, do not download or replace them.
Set the two variables to their actual locations when needed:

```sh
export JIELI_TOOLCHAIN="$HOME/.jieli/toolchain"
export AC79_SDK="$HOME/fw-AC79_AIoT_SDK"
```

The SDK's three packaging files and expected SHA-256 hashes are recorded
in tools/build.py. The toolchain and SDK are deliberately not bundled.

### Simulator tests and exact target build

```sh
sh tests/run_host.sh
sh tests/run_minid_persistence.sh
sh build.sh
sh tests/run_tests.sh
```

The host simulator writes WAV and screen PNG files into build/host.
The hardware compiler writes build/dinghy.bin (application),
build/loader/ota.bin (update loader) and build/dinghy.fwsc (installable
package). Default and versioned FM-1 builds both use `FM-1_57382419`.
The original `v0.9.0-beta` preview used `FM-1_990`. To reproduce that
preview, build from its tag without `--release` using the documented
JieLi toolchain and SDK. Compare rebuilt and published packages before
distributing a release.

Read docs/API.md and docs/RULES.md for the platform interfaces and
integer-only/audio ISR constraints. docs/MAKE-IT-YOURS.md and
docs/SMK37.md document inherited upstream development conventions; they
do not indicate that the preview supports every board or should be
renamed before testing.

For installation, use the root INSTALL-AND-RECOVERY.md rather than
writing raw application/loader binary files to flash. The optional
tools/fm1_install.py is retained as inherited source for other development
workflows; the documented preview install is through M-Flasher.
Never overwrite a verified recovery bootloader just to install MiniD.

## Licence and provenance

This is modified software derived from Dinghy (app, docs and host
mode by zvenson), [Felucca](https://github.com/hugelton/Felucca) (Leo
Kuroshita, Hügelton Instruments), and [SLOOP](https://github.com/isod89/sloop-fm1)
(isod89), with the board, storage and other credits in LICENSING.md.
USB MIDI host uses the credited MPL-licensed Melodee/felucca-bsp port.
The MiniD modifications up to 30 December 2026 are described in
SOURCE-NOTICE.md. See LICENSE, LICENSING.md, LICENSES and the font
licence in assets/fonts. No upstream logo, private backup or
toolchain archive is distributed.
