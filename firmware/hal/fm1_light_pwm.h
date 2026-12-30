/* SPDX-License-Identifier: GPL-3.0-only */
/* Frame-rate pulse density for the FM-1 matrix. No extra delay or timer.
 * Each level is 0..100, with LED frames evenly distributed by an accumulator. */
#pragma once
#include <stdint.h>
static inline uint32_t fm1_light_frame(uint32_t level, uint32_t *fraction)
{
    uint32_t a=*fraction+level;
    if (a>=100u) { *fraction=a-100u; return 1u; }
    *fraction=a; return 0u;
}
