#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/host
for variant in host host_audio device loader; do
    case "$variant" in
        host) flags="-DTEST_HOST=1 -DTEST_UAC=0";;
        host_audio) flags="-DTEST_HOST=1 -DTEST_UAC=1";;
        device) flags="-DTEST_HOST=0 -DTEST_UAC=0";;
        loader) flags="-DTEST_HOST=1 -DTEST_UAC=0 -DFELUCCA_LOADER=1";;
    esac
    "${CC:-cc}" -std=c11 -O1 -Wall -Wextra -Wno-unused-function -Wno-unused-variable -Wno-missing-field-initializers $flags -Ifirmware/hal -o "build/host/minid_usb_$variant" tests/minid_usb_host_test.c
    "build/host/minid_usb_$variant"
done
