/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include "fm1_light_pwm.h"
int main(void)
{
    uint32_t level,n,fraction,count,max_gap,gap;
    for (level=0;level<=100;level+=10) {
        fraction=count=max_gap=gap=0;
        for(n=0;n<1000;n++) {
            if(fm1_light_frame(level,&fraction)) { count++; if(gap>max_gap) max_gap=gap; gap=0; }
            else gap++;
            assert(fraction<100u);
        }
        assert(count==level*10u);
        if(level) assert(max_gap<=9);
    }
    puts("LED PWM: all 11 levels have exact frame density");
    return 0;
}
