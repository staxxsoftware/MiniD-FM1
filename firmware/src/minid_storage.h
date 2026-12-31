/* SPDX-License-Identifier: GPL-3.0-only */
/* MiniD user sounds, patterns and light preferences.
 * One versioned record per protected storage sector. Alternate writes;
 * the previous CRC-checked generation is never erased before a new
 * generation is verified. No writes at boot, on recall, or per detent. */
#define MINID_USERS 32u
#define MINID_PATTERNS 16u
#define MINID_NV_V1_TAG 0x31444E4Du /* "MND1": original layout */
#define MINID_NV_TAG 0x32444E4Du /* "MND2": append per-sound chord/wheel */
#define MINID_NV_V1_BYTES 2264u
#define MINID_NONE 255u

typedef struct {
    uint8_t notes[SEQ_STEPS], velocity[SEQ_STEPS];
    uint8_t bpm, gate, input_vel, reserved;
} minid_pattern_t;
typedef struct {
    uint32_t tag, generation, sounds_used, patterns_used;
    uint8_t last_sound, last_pattern, lights[4], reserved[2];
    minid_sound_t sounds[MINID_USERS];
    minid_pattern_t patterns[MINID_PATTERNS];
    uint8_t sound_chord[MINID_USERS], sound_wheel[MINID_USERS];
} minid_nv_t;
_Static_assert(sizeof(minid_pattern_t)==68u, "MiniD pattern format");
_Static_assert(__builtin_offsetof(minid_nv_t,sound_chord)==MINID_NV_V1_BYTES,"MiniD v1 bank prefix");
_Static_assert(sizeof(minid_nv_t)==2328u && sizeof(minid_nv_t)<=SECTOR_MAX,"MiniD v2 bank format");

static minid_nv_t nv_live, nv_stage;
static uint32_t nv_side=2u;
static uint32_t lights_dirty, lights_error, lights_force, lights_saved, lights_changed_ms;
enum { BANK_SOUND_SAVE, BANK_PATTERN_SAVE, BANK_PATTERN_LOAD };
enum { BANK_READY, BANK_WAIT, BANK_SAVED, BANK_ERROR, BANK_EMPTY, BANK_LOADED,
       BANK_DELETE_CONFIRM, BANK_DELETED, BANK_DELETE_ERROR };
enum { BANK_WRITE_NONE, BANK_WRITE_SAVE, BANK_WRITE_DELETE };
static uint32_t bank_mode, bank_slot, bank_status, bank_pending;

static uint32_t nv_has_sound(uint32_t slot)
{
    return slot<MINID_USERS && (nv_live.sounds_used & (1u<<slot));
}
static uint32_t nv_has_pattern(uint32_t slot)
{
    return slot<MINID_PATTERNS && (nv_live.patterns_used & (1u<<slot));
}
static int pattern_valid(const minid_pattern_t *p)
{
    uint32_t i;
    if(p->bpm<30u || p->bpm>240u || p->gate<10u || p->gate>100u ||
       !p->input_vel || p->input_vel>127u) return 0;
    for(i=0;i<SEQ_STEPS;i++)
        if(p->notes[i]>128u || p->velocity[i]>127u || (p->notes[i] && !p->velocity[i])) return 0;
    return 1;
}
static int nv_valid(const minid_nv_t *p)
{
    uint32_t i;
    if(p->tag!=MINID_NV_TAG || (p->patterns_used>>MINID_PATTERNS)) return 0;
    if(p->last_sound!=MINID_NONE &&
       (p->last_sound>=MINID_USERS || !(p->sounds_used&(1u<<p->last_sound)))) return 0;
    if(p->last_pattern!=MINID_NONE &&
       (p->last_pattern>=MINID_PATTERNS || !(p->patterns_used&(1u<<p->last_pattern)))) return 0;
    if(p->lights[0]>100u || p->lights[1]>100u ||
       p->lights[0]%10u || p->lights[1]%10u || p->lights[2]>1u || p->lights[3]>1u) return 0;
    for(i=0;i<MINID_USERS;i++) if(p->sounds_used&(1u<<i)) {
        uint32_t chord=p->sound_chord[i];
        if(!preset_valid(&p->sounds[i]) || chord>63u || ((chord>>3)&3u)>2u ||
           p->sound_wheel[i]>127u) return 0;
    }
    for(i=0;i<MINID_PATTERNS;i++) if((p->patterns_used&(1u<<i)) && !pattern_valid(&p->patterns[i])) return 0;
    return 1;
}
/* Read either format, converting only the RAM copy of a validated v1 bank.
 * Both generations still compete by sequence, irrespective of format.
 * An upgrade never writes flash at boot or when browsing presets. */
static int nv_read(uint32_t side,minid_nv_t *p)
{
    if(minid_bank_load(side,p,sizeof *p)==0 && nv_valid(p)) return 1;
    if(minid_bank_load(side,p,MINID_NV_V1_BYTES)!=0 || p->tag!=MINID_NV_V1_TAG) return 0;
    memset(p->sound_chord,0,sizeof p->sound_chord);
    memset(p->sound_wheel,0,sizeof p->sound_wheel);
    p->tag=MINID_NV_TAG;
    return nv_valid(p);
}
static void nv_defaults(void)
{
    memset(&nv_live,0,sizeof nv_live);
    nv_live.tag=MINID_NV_TAG; nv_live.last_sound=nv_live.last_pattern=MINID_NONE;
    nv_live.lights[0]=nv_live.lights[1]=100u;
}
static void pattern_capture(minid_pattern_t *p)
{
    memset(p,0,sizeof *p);
    memcpy(p->notes,seq_pattern,SEQ_STEPS); memcpy(p->velocity,seq_vel,SEQ_STEPS);
    p->bpm=seq_bpm; p->gate=seq_gate; p->input_vel=seq_input_vel;
}
static void pattern_recall(uint32_t slot)
{
    const minid_pattern_t *p=&nv_live.patterns[slot];
    arp_disable(); seq_stop(); seq_record=0; seq_cursor=0; seq_fraction=0;
    memcpy(seq_pattern,p->notes,SEQ_STEPS); memcpy(seq_vel,p->velocity,SEQ_STEPS);
    seq_bpm=p->bpm; seq_gate=p->gate; seq_input_vel=p->input_vel;
    seq_slot=slot; seq_edited=0;
#ifdef DINGHY_HOST
    printf("PATTERN RECALL %u bpm=%u gate=%u vel=%u\n",(unsigned)slot+1u,
           (unsigned)seq_bpm,(unsigned)seq_gate,(unsigned)seq_input_vel);
#endif
}
static void user_recall(uint32_t slot)
{
    preset_apply(&nv_live.sounds[slot],MINID_PRESET_COUNT+slot,
                 nv_live.sound_chord[slot],nv_live.sound_wheel[slot]);
#ifdef DINGHY_HOST
    printf("USER RECALL %u cutoff=%u sustain=%u\n",(unsigned)slot+1u,
           (unsigned)filter_coeff,(unsigned)AMP_SUSTAIN_Q15);
#endif
}
static void nv_lights_apply(void)
{
#if !BOARD_SMK37
    fm1_led_brightness(lights_keys,lights_buttons,lights_key_idle,lights_button_idle);
#endif
}
static void nv_boot(void)
{
    int a=nv_read(0,&nv_live);
    int b=nv_read(1,&nv_stage);
    if(b && (!a || (int32_t)(nv_stage.generation-nv_live.generation)>0)) {
        nv_live=nv_stage; nv_side=1u;
    } else if(a) nv_side=0u;
    else { nv_defaults(); nv_side=2u; }
    lights_keys=nv_live.lights[0]; lights_buttons=nv_live.lights[1];
    lights_key_idle=nv_live.lights[2]; lights_button_idle=nv_live.lights[3];
    if(nv_side<2u) {
        nv_lights_apply();
        if(nv_live.last_sound!=MINID_NONE) user_recall(nv_live.last_sound);
        if(nv_live.last_pattern!=MINID_NONE) pattern_recall(nv_live.last_pattern);
    }
#ifdef DINGHY_HOST
    printf("MINID STORAGE boot bank=%u gen=%u sounds=%u patterns=%u\n",
           (unsigned)nv_side,(unsigned)nv_live.generation,
           (unsigned)nv_live.sounds_used,(unsigned)nv_live.patterns_used);
#endif
}
static void nv_lights_change(void)
{
    lights_dirty=lights_keys!=nv_live.lights[0] || lights_buttons!=nv_live.lights[1] ||
                 lights_key_idle!=nv_live.lights[2] || lights_button_idle!=nv_live.lights[3];
    lights_changed_ms=fm1_ms; lights_error=lights_force=lights_saved=0;
}
/* Commit only the staged copy, then read back through the CRC validator.
 * If power is lost, at least the previously committed bank stays intact. */
static int nv_commit(void)
{
    uint32_t side=nv_side==0u?1u:0u, generation=nv_live.generation+1u;
    nv_stage.generation=generation;
    nv_stage.lights[0]=lights_keys; nv_stage.lights[1]=lights_buttons;
    nv_stage.lights[2]=lights_key_idle; nv_stage.lights[3]=lights_button_idle;
    if(!nv_valid(&nv_stage) || minid_bank_save(side,&nv_stage,sizeof nv_stage) ||
       minid_bank_load(side,&nv_stage,sizeof nv_stage) || !nv_valid(&nv_stage) ||
       nv_stage.generation!=generation) return -1;
    nv_live=nv_stage; nv_side=side;
    lights_dirty=lights_error=lights_force=0; lights_saved=1u;
    return 0;
}
static void nv_recall_turn(int32_t d)
{
    uint32_t i,count=MINID_PRESET_COUNT,slot=preset_index,total=MINID_PRESET_COUNT+MINID_USERS;
    int32_t steps,dir;
    for(i=0;i<MINID_USERS;i++) if(nv_has_sound(i)) count++;
    steps=d%(int32_t)count; dir=steps<0?-1:1;
    if(steps<0) steps=-steps;
    if(!steps) {
        if(slot<MINID_PRESET_COUNT) preset_load(slot);
        else user_recall(slot-MINID_PRESET_COUNT);
        return;
    }
    while(steps--) {
        do { slot=panel_cycle(slot,dir,total); }
        while(slot>=MINID_PRESET_COUNT && !nv_has_sound(slot-MINID_PRESET_COUNT));
    }
    if(slot<MINID_PRESET_COUNT) preset_load(slot);
    else user_recall(slot-MINID_PRESET_COUNT);
}
static void bank_open(uint32_t mode)
{
    uint32_t i;
    bank_mode=mode; bank_status=BANK_READY; bank_pending=0; seq_record=0;
    if(mode==BANK_SOUND_SAVE) {
        bank_slot=0;
        if(preset_index>=MINID_PRESET_COUNT) bank_slot=preset_index-MINID_PRESET_COUNT;
        else for(i=0;i<MINID_USERS;i++) if(!nv_has_sound(i)) { bank_slot=i; break; }
    } else bank_slot=seq_slot;
}
static void bank_turn(int32_t d)
{
    if(bank_pending) return;
    bank_slot=panel_cycle(bank_slot,d,bank_mode==BANK_SOUND_SAVE?MINID_USERS:MINID_PATTERNS);
    bank_status=BANK_READY;
}
static void bank_action(void)
{
    if(bank_pending || bank_status==BANK_SAVED || bank_status==BANK_DELETED ||
       bank_status==BANK_DELETE_CONFIRM) return;
    if(bank_mode==BANK_PATTERN_LOAD) {
        if(nv_has_pattern(bank_slot)) { pattern_recall(bank_slot); bank_status=BANK_LOADED; }
        else bank_status=BANK_EMPTY;
    } else {
        arp_disable(); seq_stop(); seq_record=0;
        bank_pending=BANK_WRITE_SAVE; bank_status=BANK_WAIT;
    }
}
static void bank_delete_action(void)
{
    if(bank_pending || !nv_has_sound(bank_slot)) return;
    if(bank_status!=BANK_DELETE_CONFIRM) {
        bank_status=BANK_DELETE_CONFIRM;
        return;
    }
    arp_disable(); seq_stop(); seq_record=0;
    bank_pending=BANK_WRITE_DELETE; bank_status=BANK_WAIT;
}
/* Main loop, after MIDI and LCD work: never write during playback or release.
 * A pending bank change takes precedence over debounced lighting writes. */
static void nv_poll(void)
{
    uint32_t changed;
    if(seq_running || arp_enabled || !quiet() || fm1_in.notes) return;
    if(bank_pending) {
        int deleting=bank_pending==BANK_WRITE_DELETE;
        nv_stage=nv_live;
        if(deleting) {
            nv_stage.sounds_used&=~(1u<<bank_slot);
            memset(&nv_stage.sounds[bank_slot],0,sizeof nv_stage.sounds[bank_slot]);
            nv_stage.sound_chord[bank_slot]=nv_stage.sound_wheel[bank_slot]=0;
            if(nv_stage.last_sound==bank_slot) nv_stage.last_sound=MINID_NONE;
        } else if(bank_mode==BANK_SOUND_SAVE) {
            preset_capture(&nv_stage.sounds[bank_slot]);
            nv_stage.sound_chord[bank_slot]=(uint8_t)chord_state;
            nv_stage.sound_wheel[bank_slot]=(uint8_t)mod_wheel;
            nv_stage.sounds_used|=1u<<bank_slot;
            nv_stage.last_sound=bank_slot;
        } else {
            pattern_capture(&nv_stage.patterns[bank_slot]);
            nv_stage.patterns_used|=1u<<bank_slot;
            nv_stage.last_pattern=bank_slot;
        }
        if(nv_commit()) bank_status=deleting?BANK_DELETE_ERROR:BANK_ERROR;
        else if(deleting) {
            bank_status=BANK_DELETED;
            if(preset_index==MINID_PRESET_COUNT+bank_slot) preset_load(0);
#ifdef DINGHY_HOST
            printf("USER DELETED %u\n",(unsigned)bank_slot+1u);
#endif
        } else {
            bank_status=BANK_SAVED;
            if(bank_mode==BANK_SOUND_SAVE) {
                preset_index=MINID_PRESET_COUNT+bank_slot; preset_edited=0;
#ifdef DINGHY_HOST
                printf("USER SAVED %u cutoff=%u sustain=%u\n",(unsigned)bank_slot+1u,
                       (unsigned)filter_coeff,(unsigned)AMP_SUSTAIN_Q15);
#endif
            } else { seq_slot=bank_slot; seq_edited=0; }
        }
        bank_pending=BANK_WRITE_NONE;
        return;
    }
    changed=fm1_ms-lights_changed_ms;
    if(lights_dirty && !lights_error && (lights_force || changed>=2000u)) {
        nv_stage=nv_live;
        if(nv_commit()) { lights_error=1u; lights_force=0; }
    }
}
