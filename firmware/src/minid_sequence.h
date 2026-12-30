/* SPDX-License-Identifier: GPL-3.0-only */
/* Monophonic 2-bar / 32-step internal-clock sequencer.
 * All state belongs to the main loop (including LCD_IDLE), not the ISR.
 * MIDI/key notes have priority over the separate sequencer note source.
 * Zero encodes a rest; 1..128 encode MIDI notes 0..127. */
#define SEQ_STEPS 32u
static uint8_t seq_pattern[SEQ_STEPS], seq_vel[SEQ_STEPS];
static uint32_t seq_cursor, seq_bpm=120u, seq_gate=75u, seq_input_vel=100u;
static uint32_t seq_running, seq_record, seq_playhead=SEQ_STEPS;
static uint32_t seq_slot, seq_edited;
static uint32_t seq_next, seq_off_at, seq_fraction;

static void seq_note_off(void)
{
    if (seq_note >= 128u) return;
    seq_note=255u;
    if (seq_voice) mono_select();
}
static void seq_note_on(uint32_t note, uint32_t vel)
{
    seq_note=note; seq_velocity=vel;
    if (last_note==255u || seq_voice) { mono_select(); amp_note_on(); }
}
static int seq_due(uint32_t now, uint32_t deadline)
{
    return (int32_t)(now-deadline)>=0;
}
/* Fractional milliseconds are carried across steps; the pattern does not drift. */
static uint32_t seq_interval(void)
{
    uint32_t ms=15000u/seq_bpm;
    seq_fraction+=15000u%seq_bpm;
    if (seq_fraction>=seq_bpm) { seq_fraction-=seq_bpm; ms++; }
    return ms;
}
static void seq_stop(void)
{
    seq_running=0; seq_playhead=SEQ_STEPS; seq_note_off();
}
static void seq_tick(void)
{
    uint32_t now=fm1_ms, count=0, start=0, interval=0;
    if (!seq_running) return;
    if (seq_note<128u && seq_due(now,seq_off_at)) seq_note_off();
    if (!seq_due(now,seq_next)) return;
    seq_note_off();
    /* If a display or USB stall missed steps, skip them instead of playing a burst. */
    do {
        start=seq_next;
        seq_playhead=(seq_playhead+1u)%SEQ_STEPS;
        interval=seq_interval();
        seq_next=start+interval;
    } while (seq_due(now,seq_next) && ++count<SEQ_STEPS);
    if (seq_due(now,seq_next)) {
        start=now; seq_next=now+interval;
    }
    seq_off_at=start+(interval*seq_gate+50u)/100u;
    if (seq_pattern[seq_playhead] && !seq_due(now,seq_off_at)) {
        seq_note_on((uint32_t)seq_pattern[seq_playhead]-1u,seq_vel[seq_playhead]);
    }
#ifdef DINGHY_HOST
    printf("SEQ %u step=%u note=%d gate=%u\n",(unsigned)now,
           (unsigned)seq_playhead+1u,(int)seq_pattern[seq_playhead]-1,
           (unsigned)(seq_off_at-start));
#endif
}
static void seq_start(void)
{
    seq_stop(); seq_record=0;
    seq_playhead=SEQ_STEPS-1u; seq_fraction=0;
    seq_next=fm1_ms; seq_running=1; seq_tick();
}
static void seq_record_note(uint32_t note, uint32_t vel)
{
    if (!seq_record || note>127u || !vel) return;
    seq_pattern[seq_cursor]=(uint8_t)(note+1u);
    seq_vel[seq_cursor]=(uint8_t)(vel>127u?127u:vel);
    seq_cursor=(seq_cursor+1u)%SEQ_STEPS; seq_edited=1u;
}
static void seq_rest(void)
{
    seq_pattern[seq_cursor]=0; seq_vel[seq_cursor]=0;
    seq_cursor=(seq_cursor+1u)%SEQ_STEPS; seq_edited=1u;
}
static void seq_clear(void)
{
    uint32_t i;
    seq_stop(); seq_cursor=0; seq_record=0; seq_edited=1u;
    for (i=0; i<SEQ_STEPS; i++) seq_pattern[i]=seq_vel[i]=0;
}
