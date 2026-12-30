/* SPDX-License-Identifier: GPL-3.0-only */
/* Internal monophonic held-note arpeggiator. Main-loop clock only. No MIDI
 * output from generated notes; physical keys keep their existing MIDI path.
 * The live held-note set remains independent of the gated arpeggiator voice. */
#define ARP_MAX 384u
static uint8_t arp_notes[ARP_MAX], arp_vel[ARP_MAX];
static uint32_t arp_count, arp_index, arp_phase;
static uint32_t arp_mode, arp_bpm=120u, arp_octaves=1u, arp_gate=75u, arp_div=2u;
static uint32_t arp_revision=~0u, arp_next, arp_off_at, arp_fraction;
static uint32_t arp_clock, arp_rebuild_needed;

/* Latched chord is a separate RAM-only source. A released chord persists
 * until replaced, latch OFF, or STOP. The option itself is session-only.
 * Capture note-on events (not just a polling snapshot), so fast MIDI taps
 * and physical/FM-1 notes use the same path. Pitch order uses these
 * velocities; play order uses the compact, unique list of note numbers. */
static uint32_t arp_latch, arp_latched_count;
static uint8_t arp_latched_velocity[128], arp_latched_keys[128], arp_latched_local[128];
static uint16_t arp_latched_midi[2][128];

static void arp_latch_clear(void)
{
    memset(arp_latched_velocity,0,sizeof arp_latched_velocity);
    memset(arp_latched_local,0,sizeof arp_latched_local);
    memset(arp_latched_midi,0,sizeof arp_latched_midi);
    arp_latched_count=0;
}

static void arp_latch_append(uint32_t note,uint32_t vel)
{
    uint32_t i;
    /* A repeated note updates its velocity and moves to the end of ORDER. */
    if(arp_latched_velocity[note]) {
        for(i=0;i<arp_latched_count;i++) if(arp_latched_keys[i]==note) break;
        if(i<arp_latched_count) {
            for(;i+1u<arp_latched_count;i++) arp_latched_keys[i]=arp_latched_keys[i+1u];
            arp_latched_count--;
        }
    }
    if(arp_latched_count<128u) {
        arp_latched_keys[arp_latched_count++]=(uint8_t)note;
        arp_latched_velocity[note]=(uint8_t)(vel>127u?127u:vel);
    }
}

/* Called at each accepted note-on, before changing the live held set. */
static void arp_latch_note_on(uint32_t note,uint32_t vel,uint32_t new_chord,
                              uint32_t owner,uint32_t ch)
{
    if(!arp_latch) return;
    if(new_chord) { arp_latch_clear(); arp_phase=0; }
    arp_latch_append(note,vel);
    if(owner==NOTE_OWNER_LOCAL) arp_latched_local[note]=1;
    else arp_latched_midi[owner][note]|=(uint16_t)(1u<<ch);
    arp_rebuild_needed=1u;
}

static uint32_t arp_ordered_held(uint8_t base[128])
{
    uint32_t i,j,count=0;
    for(i=0;i<128u;i++) if(held_velocity[i]) {
        j=count++;
        while(j && held_order[base[j-1u]]>held_order[i]) {
            base[j]=base[j-1u]; j--;
        }
        base[j]=(uint8_t)i;
    }
    return count;
}

static void arp_latch_capture_held(void)
{
    uint8_t base[128];
    uint32_t i,count=arp_ordered_held(base);
    arp_latch_clear();
    for(i=0;i<count;i++) {
        uint32_t note=base[i];
        arp_latch_append(note,held_velocity[note]);
        arp_latched_local[note]=local_held[note]!=0;
        arp_latched_midi[0][note]=midi_held[0][note];
        arp_latched_midi[1][note]=midi_held[1][note];
    }
}

/* A panic or disconnect removes the affected latch owners, not a local
 * chord or another controller's memory. Return true if pitches changed. */
static uint32_t arp_latch_release_midi(uint32_t owner,uint16_t channels)
{
    uint32_t i,w=0,old=arp_latched_count;
    for(i=0;i<old;i++) {
        uint32_t note=arp_latched_keys[i];
        arp_latched_midi[owner][note]&=(uint16_t)~channels;
        if(arp_latched_local[note] || arp_latched_midi[0][note] || arp_latched_midi[1][note])
            arp_latched_keys[w++]=(uint8_t)note;
        else arp_latched_velocity[note]=0;
    }
    arp_latched_count=w;
    return old!=w;
}

static void arp_latch_toggle(void)
{
    arp_latch^=1u;
    if(arp_latch && arp_enabled) arp_latch_capture_held();
    else arp_latch_clear();
    arp_rebuild_needed=1;
#ifdef DINGHY_HOST
    printf("ARP LATCH %u enabled=%u held=%u captured=%u\n",(unsigned)fm1_ms,
           (unsigned)arp_latch,(unsigned)held_count,(unsigned)arp_latched_count);
#endif
}

static void arp_note_off(void)
{
    if(arp_note<128u) { arp_note=255u; mono_select(); }
}

static void arp_rebuild(void)
{
    uint8_t base[128];
    const uint8_t *velocity=arp_latch?arp_latched_velocity:held_velocity;
    const uint8_t *keys;
    uint32_t i,count,oct,n,old=arp_count;
    arp_count=0;
    if(arp_mode==3u) {
        if(arp_latch) { keys=arp_latched_keys; count=arp_latched_count; }
        else { keys=base; count=arp_ordered_held(base); }
        for(oct=0;oct<arp_octaves;oct++)
            for(i=0;i<count;i++) {
                n=keys[i]+12u*oct;
                if(n>127u) continue;
                arp_notes[arp_count]=(uint8_t)n;
                arp_vel[arp_count++]=velocity[keys[i]];
            }
    } else {
        /* Sort expanded pitches globally, even for widely spaced chords. */
        for(n=0;n<128u;n++) for(oct=0;oct<arp_octaves;oct++) {
            if(n<12u*oct || !velocity[n-12u*oct]) continue;
            arp_notes[arp_count]=(uint8_t)n;
            arp_vel[arp_count++]=velocity[n-12u*oct];
        }
    }
    arp_revision=held_revision; arp_rebuild_needed=0;
    if(!arp_count) {
        arp_note_off(); arp_clock=0; arp_phase=0; arp_fraction=0;
    } else if(!old || !arp_clock) {
        arp_phase=0; arp_fraction=0; arp_next=fm1_ms; arp_clock=1;
    }
}
static uint32_t arp_interval(void)
{
    /* 1/4, 1/8, 1/16 and 1/32, with carried fractional milliseconds. */
    uint32_t num=60000u>>arp_div, ms=num/arp_bpm;
    arp_fraction+=num%arp_bpm;
    if(arp_fraction>=arp_bpm) { arp_fraction-=arp_bpm; ms++; }
    return ms;
}
static uint32_t arp_take_index(void)
{
    uint32_t span=arp_count;
    if(arp_mode==2u && span>1u) span=2u*span-2u;
    arp_phase%=span;
    if(arp_mode==1u) arp_index=arp_count-1u-arp_phase;
    else if(arp_mode==2u && arp_phase>=arp_count) arp_index=span-arp_phase;
    else arp_index=arp_phase;
    arp_phase=(arp_phase+1u)%span;
    return arp_index;
}
static void arp_tick(void)
{
    uint32_t now=fm1_ms,start,interval=0,index=0,skipped=0;
    if(!arp_enabled) return;
    if((!arp_latch && arp_revision!=held_revision) || arp_rebuild_needed) arp_rebuild();
    if(!arp_count || !arp_clock) return;
    if(arp_note<128u && seq_due(now,arp_off_at)) arp_note_off();
    if(!seq_due(now,arp_next)) return;
    arp_note_off();
    /* A missed deadline skips old steps rather than emitting a catch-up burst. */
    do {
        start=arp_next; index=arp_take_index(); interval=arp_interval();
        arp_next=start+interval;
    } while(seq_due(now,arp_next) && ++skipped<ARP_MAX);
    if(seq_due(now,arp_next)) { start=now; arp_next=now+interval; }
    arp_off_at=start+(interval*arp_gate+50u)/100u;
    if(!seq_due(now,arp_off_at)) {
        arp_note=arp_notes[index]; arp_velocity=arp_vel[index];
        mono_select(); amp_note_on();
#ifdef DINGHY_HOST
        printf("ARP %u note=%u vel=%u gate=%u\n",(unsigned)now,(unsigned)arp_note,
               (unsigned)arp_velocity,(unsigned)(arp_off_at-start));
#endif
    }
}
static void arp_disable(void)
{
    if(!arp_enabled) return;
    arp_enabled=0; arp_note=255u; arp_clock=0; arp_count=0;
    arp_latch_clear();
    mono_select();
    if(last_note<128u) amp_note_on();
}
static void arp_start(void)
{
    seq_stop(); seq_record=0;
    arp_enabled=1; arp_note=255u; arp_clock=0; arp_count=0; arp_phase=0;
    if(arp_latch) arp_latch_capture_held(); else arp_latch_clear();
    arp_rebuild_needed=1; mono_select(); arp_tick();
}
static void arp_config_changed(void)
{
    arp_phase=0; arp_fraction=0; arp_rebuild_needed=1;
}
