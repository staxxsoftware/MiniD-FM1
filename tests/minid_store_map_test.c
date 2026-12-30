/* SPDX-License-Identifier: GPL-3.0-only */
#define BOARD_SMK37 0
#define MINID_PERSIST 1
#include "store.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    assert(MINID_BANK_A==0xFD000u && MINID_BANK_B==0xFE000u);
    assert(FL_GUARD(MINID_BANK_A,0x1000u));
    assert(FL_GUARD(MINID_BANK_B,0x1000u));
    assert(FL_GUARD(SETTINGS_AT,0x1000u));
    assert(!FL_GUARD(MINID_BANK_B,0x1001u));
    assert(!FL_GUARD(0u,0x1000u));
    assert(!FL_GUARD(0x4000u,0x1000u));
    assert(!FL_GUARD(0xFF000u,0x1000u));
    puts("MiniD store map: only two additional reserved globals sectors");
    return 0;
}
