# Install and recover MiniD

**FM-1 only | Preview dated 30 December 2026**

This is experimental third-party firmware. Flashing changes the device;
a successful software build is not a guarantee against a failed update.
Do not proceed without a verified backup and independent recovery route.
Use a reliable data cable, a stable power supply, and low monitoring volume.

## 1. Obtain a recovery utility

M-Flasher, by the independent m-bootloader project, is available from its
[official releases page](https://github.com/tidelands/m-flasher/releases).
The previous FM-1 hardware installation in this project used M-Flasher
v0.13.0 and m-bootloader 3.1. Use a version appropriate to your own
device and read the [M-Flasher usage guide](https://github.com/tidelands/m-flasher/blob/main/docs/usage.md).

This archive does not include or modify the recovery bootloader.
If you have not already established a recovery route, read the tool
documentation before changing the bootloader. Do not flash an
unverified firmware on a unit that you cannot independently recover.

## 2. Make a private full-device backup

1. Connect your FM-1, enter download mode and confirm M-Flasher identifies
   the model as FM-1 with a 1 MiB flash device.
2. Choose **Backup Full Flash** and save the complete image and metadata
   JSON side by side. A 1 MiB image is 1,048,576 bytes.
3. Verify the backup using the utility's backup/check functions. Prefer two
   independent matching reads (when device state is unchanged). Record the
   firmware/bootloader identification and keep the pre-install images in
   two safe locations. Retain the original stock backup as well as a
   current known-good working backup.
4. Confirm your independent recovery path *before* flashing. With a
   compatible m-bootloader already installed, hold **PLAY** while powering
   on to reach its recovery menu, or **REC** at power-on for download
   mode. See [m-bootloader's documentation](https://github.com/tidelands/m-bootloader).
   These gestures do not imply that a stock bootloader supports them.
5. Do not distribute or install another person's full flash dump. It can
   contain device-specific settings, identity, and pairing information.

## 3. Verify and install

After extracting the ZIP, on macOS or Linux run this from its top-level folder:

```sh
shasum -a 256 firmware/MiniD-FM1.fwsc
```

Compare the output with the firmware entry in SHA256SUMS.txt. On Linux,
`sha256sum -c SHA256SUMS.txt` can check the whole extracted release. On
Windows, PowerShell's `Get-FileHash -Algorithm SHA256` can check the
firmware file. The hashes detect changed bytes, not publisher identity.

Expected firmware SHA-256:

```text
aad8e3bd9d3d1c4fa0e54b124fc9657f3a79b8aeeeec2a75b04852ccc2fccfad
```

1. In M-Flasher, confirm the connected device is an FM-1.
2. Choose **Flash Firmware**, then choose
   `firmware/MiniD-FM1.fwsc`.
3. Review the planned write. It must be a firmware installation, retaining
   the independent bootloader and leaving protected data areas alone.
   Do not choose Flash Bootloader or Restore Full Flash for installation.
   Cancel if the model or planned write differs from expectations.
4. Confirm once. Do not disconnect USB or power while writing/verifying.
5. After the utility reports successful verification, restart the unit.
   The firmware identity is FM-1_990 (the existing build identity).
6. Begin at low MASTER volume. Hold HOME and press PLAY for panic
   if a note gets stuck; this stops ARP and SEQ immediately. Check the keyboard, six pages and controls,
   preset recall, internal audio, and normal USB MIDI. Save a test user
   preset and lighting setting, wait for verification, then restart and
   confirm recall. Test the USB host option separately as described in
   USER-GUIDE.md.

MiniD stores two alternating records in reserved global flash sectors
0xFD000 and 0xFE000. Back up again after saving any valuable sounds and
patterns. Updating or restoring another firmware can overwrite those
records; no cross-firmware data migration is promised.

This update reads old MiniD MND1 records and defaults the new chord and
wheel fields to OFF/zero, retaining existing user sounds, patterns and
lights. Recall and boot do not write or migrate the bank. The next
successful save writes an extended MND2 record to the alternate sector.
Older MiniD firmware cannot read MND2; after both sectors have been
updated it cannot recover the old bank from flash. Keep the verified
pre-update full-flash backup for a downgrade; save a new backup after
creating valuable sounds.

## 4. If something goes wrong

* Power cycling returns MiniD to normal USB device mode, even after
  switching to USB host mode. Disconnect the external USB controller
  first. Do not connect two USB hosts together.
* The application provides an OCT- held-at-startup USB rescue path
  (updater only). This depends on the app/platform starting.
* If the app fails, use the independent m-bootloader recovery procedure
  you verified earlier: PLAY at power-on for the recovery menu, then
  Download mode, or REC at power-on for direct download mode.
* Reinstall a known-good compatible firmware with Flash Firmware, or
  restore **your own** previously verified full flash backup using
  M-Flasher's Restore Full Flash workflow. Review the affected regions.
  Preserve the installed recovery bootloader if that is your intent
  and the tool's version offers that choice. A full restore replaces
  saved sounds and patterns with the backup's contents.
* Obtain official stock firmware from the manufacturer if a stock
  package is needed. No stock firmware or full-flash backup is bundled.
* If none of the recovery paths is available, stop and consult the
  recovery utility's documentation; do not try random bootloader
  images or packages for other devices.

Only the earlier recovery-capable MiniD build has been exercised on the
project owner's FM-1. This preview has passed target compilation and
software/controller-model tests but still needs a fresh hardware check.

## References

- M-Flasher: https://github.com/tidelands/m-flasher
- M-Flasher usage: https://github.com/tidelands/m-flasher/blob/main/docs/usage.md
- m-bootloader: https://github.com/tidelands/m-bootloader
