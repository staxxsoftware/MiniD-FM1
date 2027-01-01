# MiniD 0.9.2-beta – browser build

**[Download MiniD .rfm1](minid-0.9.2-beta.rfm1)** ·
**[Corresponding source and test results](MiniD-0.9.2-beta-browser-source.zip)**

This is the WebAssembly / RFM1 ABI 6 build of MiniD for host players. It is
not a device flash image. Open the .rfm1 file in
[FM-1 Pocket Player](https://slowphase.github.io/fm1-pocket-player/) using
its local file picker or drop it on the page. No physical FM-1 is needed.
The [hardware beta](https://github.com/staxxsoftware/MiniD-FM1/releases/tag/v0.9.2-beta)
remains unchanged.

The browser build uses the original MiniD v0.9.2-beta application, compiled
through FM1VST's Dinghy-family host adapter with Emscripten 6.0.13. The source
bundle includes the pinned MiniD and corresponding FM1VST source, adapter
files, host-only patch, build script and tests. The embedded notices use
the current MiniD name, preserve original attribution, and include the
GPL-3.0-only and other relevant licence texts.

Verified with FM1VST's RFM1 format/runtime check, Pocket Player's headless
engine and custom regression checks for keyboard and MIDI notes, controls,
preset save, recall and delete after restarting the virtual firmware.
This is not evidence of hardware compatibility; physical USB host, USB
audio and firmware flashing are not part of the browser build.

See [SHA256SUMS.txt](SHA256SUMS.txt) for the exact cartridge and source
archive digests. See README.txt inside the source archive for build details.
