/* SPDX-License-Identifier: GPL-3.0-only */
/* LCD views for the sequencer and FM-1 lights. Uses the existing strip canvas. */
static void seq_note_label(char *s, uint32_t encoded)
{
    static const char *const names[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    uint32_t note=encoded-1u;
    const char *p;
    if (!encoded) { s[0]='-'; s[1]=0; return; }
    /* MIDI 0..11 use numeric labels to fit the three-character cells. */
    if (note<12u) { panel_number(s,note); return; }
    p=names[note%12u];
    while(*p) *s++=*p++;
    *s++=(char)('0'+note/12u-1u); *s=0;
}
static void seq_draw(void)
{
    uint32_t k, state=seq_record?2u:seq_running?1u:0u;
    uint32_t controls=seq_cursor|(seq_bpm<<5)|(seq_gate<<13)|(seq_input_vel<<20);
    uint32_t cursor=seq_cursor, head=seq_playhead;
    uint32_t header=state|(seq_slot<<4)|(seq_edited<<9);
    char s[16], slot[]="P01 / 16TH";
    if (header!=seq_header_drawn) {
        seq_header_drawn=header;
        slot[1]=(char)('0'+(seq_slot+1u)/10u); slot[2]=(char)('0'+(seq_slot+1u)%10u);
        slot[3]=seq_edited?'*':' ';
        cv_begin(240,40,P_BG);
        panel_trim(0);
        cv_text(8,4,&FONT_S,"MiniD SEQUENCER",P_CREAM);
        cv_text(144,4,&FONT_S,state==2u?"RECORD":state==1u?"PLAYING":"STOPPED",state?P_ACTIVE:P_MUTED);
        cv_text(8,21,&FONT_S,"2 BARS / 4/4",P_ACTIVE);
        cv_text(152,21,&FONT_S,slot,P_MUTED);
        cv_blit(0,0);
        cv_begin(240,32,P_BG);
        cv_rect(0,0,240,1,P_EDGE);
        cv_text(4,0,&FONT_S,"REC: ARM  FX: REST  PLAY: RUN",P_MUTED);
        cv_text(4,16,&FONT_S,"SEL: LOAD   SAVE: STORE",P_MUTED);
        cv_blit(0,208);
        lcd_sync();
    }
    for(k=0;k<SEQ_STEPS;k++) {
        uint32_t v=seq_pattern[k]|((k==cursor)<<8)|((k==head)<<9);
        uint16_t edge=k==cursor?P_COPPER:P_EDGE;
        uint16_t fill=k==head?P_ACTIVE:P_PANEL;
        uint16_t color=k==head?P_BG:seq_pattern[k]?P_CREAM:P_MUTED;
        if(v==seq_drawn[k]) continue;
        seq_drawn[k]=v;
        cv_begin(30,32,P_BG);
        cv_rect(1,1,28,30,edge);
        cv_rect(2,2,26,28,fill);
        if (k==cursor) cv_rect(2,28,26,2,P_COPPER);
        s[0]=(char)('0'+(k+1u)/10u); s[1]=(char)('0'+(k+1u)%10u); s[2]=0;
        cv_text(7,0,&FONT_S,s,k==head?P_BG:P_MUTED);
        seq_note_label(s,seq_pattern[k]);
        cv_text((30-text_w(&FONT_S,s))/2,14,&FONT_S,s,color);
        cv_blit((k%8u)*30u,40u+(k/8u)*32u);
        lcd_sync();
    }
    if (controls!=seq_controls_drawn) {
        seq_controls_drawn=controls;
        cv_begin(240,40,P_BG);
        cv_rect(0,0,240,1,P_EDGE);
        cv_text(4,3,&FONT_S,"1 STEP",P_MUTED);
        panel_number(s,seq_cursor+1u); cv_text(60,3,&FONT_S,s,P_ACTIVE);
        cv_text(124,3,&FONT_S,"2 BPM",P_MUTED);
        panel_number(s,seq_bpm); cv_text(180,3,&FONT_S,s,P_ACTIVE);
        cv_text(4,21,&FONT_S,"3 GATE",P_MUTED);
        panel_number(s,seq_gate); cv_text(60,21,&FONT_S,s,P_ACTIVE);
        cv_text(92,21,&FONT_S,"%",P_MUTED);
        cv_text(124,21,&FONT_S,"4 VEL",P_MUTED);
        panel_number(s,seq_input_vel); cv_text(180,21,&FONT_S,s,P_ACTIVE);
        cv_blit(0,168); lcd_sync();
    }
}
static void lights_draw(void)
{
    uint32_t controls=lights_keys|(lights_buttons<<7)|(lights_key_idle<<14)|(lights_button_idle<<15);
    uint32_t footer=lights_error?3u:lights_dirty?1u:lights_saved?2u:0u;
    if (!lights_header_drawn) {
        lights_header_drawn=1;
        cv_begin(240,40,P_BG);
        panel_trim(0);
        cv_text(8,4,&FONT_S,"MiniD / LIGHTS",P_CREAM);
#if BOARD_SMK37
        cv_text(8,21,&FONT_S,"FM-1 ONLY",P_MUTED);
#else
        cv_text(8,21,&FONT_S,"LED BRIGHTNESS",P_ACTIVE);
#endif
        cv_rect(0,39,240,1,P_EDGE);
        cv_blit(0,0); lcd_sync();
    }
    if(footer!=lights_footer_drawn) {
        lights_footer_drawn=footer;
        cv_begin(240,32,P_BG);
        cv_rect(0,0,240,1,P_EDGE);
        cv_text(8,2,&FONT_S,footer==3u?"SAVE FAILED - RETRY":footer==1u?"WAITING TO SAVE":footer==2u?"LIGHT SETTINGS SAVED":"IDLE = SOFT BACKLIGHT",
                footer==2u?P_ACTIVE:P_MUTED);
        #if BOARD_SMK37
        cv_text(8,16,&FONT_S,"SAVE: NOW   GLO: EXIT",P_MUTED);
#else
        cv_text(8,16,&FONT_S,"SAVE: NOW   SEL: MIDI",P_MUTED);
#endif
        cv_blit(0,208); lcd_sync();
    }
    if(controls==lights_controls_drawn) return;
    lights_controls_drawn=controls;
    panel_percent(0,"1 KEYS",lights_keys,100u);
    panel_percent(1,"2 BUTTONS",lights_buttons,100u);
    panel_cell(2,"3 KEY IDLE",lights_key_idle,1u,lights_key_idle?"ON":"OFF",PANEL_SWITCH);
    panel_cell(3,"4 BTN IDLE",lights_button_idle,1u,lights_button_idle?"ON":"OFF",PANEL_SWITCH);
}


/* Dedicated save/recall screen, with all slots visible and explicit confirmation. */
static void bank_draw(void)
{
    uint32_t state=bank_mode|(bank_slot<<2)|(bank_status<<8);
    uint32_t k,row,col,total=bank_mode==BANK_SOUND_SAVE?MINID_USERS:MINID_PATTERNS;
    uint32_t occupied=bank_mode==BANK_SOUND_SAVE?nv_has_sound(bank_slot):nv_has_pattern(bank_slot);
    const char *title=bank_mode==BANK_SOUND_SAVE?"MiniD SAVE SOUND":bank_mode==BANK_PATTERN_SAVE?"MiniD SAVE PATTERN":"MiniD LOAD PATTERN";
    const char *status=bank_status==BANK_WAIT?"RELEASE KEYS / WAIT":bank_status==BANK_ERROR?"SAVE FAILED - RETRY":
        bank_status==BANK_DELETE_CONFIRM?"DELETE THIS SOUND?":bank_status==BANK_DELETED?"DELETED / VERIFIED":
        bank_status==BANK_DELETE_ERROR?"DELETE FAILED - RETRY":
        bank_status==BANK_SAVED?"SAVED / VERIFIED":bank_status==BANK_LOADED?"PATTERN LOADED":
        bank_status==BANK_EMPTY?"EMPTY - SELECT ANOTHER":
        bank_mode==BANK_PATTERN_LOAD?(occupied?"SEL TO RECALL":"EMPTY SLOT"):
        occupied?"SAVE TO OVERWRITE":"SAVE TO CONFIRM";
    char slot[]="U01";
    if(state==bank_drawn) return;
    bank_drawn=state;
    cv_begin(240,40,P_BG);
    panel_trim(0);
    cv_text(8,4,&FONT_S,title,P_CREAM);
    cv_text(8,21,&FONT_S,"TURN K1 OR PRESETS",P_MUTED);
    cv_rect(0,39,240,1,P_EDGE);
    cv_blit(0,0);
    for(row=0;row<4u;row++) {
        cv_begin(240,32,P_BG);
        for(col=0;col<8u;col++) {
            uint32_t x=col*30u,used;
            uint16_t fill;
            k=row*8u+col;
            if(k>=total) continue;
            used=bank_mode==BANK_SOUND_SAVE?nv_has_sound(k):nv_has_pattern(k);
            fill=used?P_PANEL:P_SHADOW;
            cv_rect(x+1,1,28,30,k==bank_slot?P_COPPER:P_EDGE);
            cv_rect(x+2,2,26,28,fill);
            slot[0]=bank_mode==BANK_SOUND_SAVE?'U':'P';
            slot[1]=(char)('0'+(k+1u)/10u); slot[2]=(char)('0'+(k+1u)%10u);
            cv_text(x+3,2,&FONT_S,slot,k==bank_slot?P_CREAM:P_MUTED);
            if(used) cv_rect(x+10,22,10,3,P_ACTIVE);
            else cv_rect(x+10,23,10,1,P_EDGE);
        }
        cv_blit(0,40u+row*32u); lcd_sync();
    }
    slot[0]=bank_mode==BANK_SOUND_SAVE?'U':'P';
    slot[1]=(char)('0'+(bank_slot+1u)/10u); slot[2]=(char)('0'+(bank_slot+1u)%10u);
    cv_begin(240,40,P_BG);
    cv_rect(0,0,240,1,P_EDGE);
    cv_text(8,3,&FONT_S,slot,P_ACTIVE);
    cv_text(44,3,&FONT_S,occupied?"OCCUPIED":"EMPTY",P_MUTED);
    cv_text(8,21,&FONT_S,status,
            bank_status==BANK_SAVED || bank_status==BANK_LOADED || bank_status==BANK_DELETED?P_ACTIVE:P_CREAM);
    cv_blit(0,168);
    cv_begin(240,32,P_BG);
    cv_rect(0,0,240,1,P_EDGE);
    cv_text(8,2,&FONT_S,bank_status==BANK_DELETE_CONFIRM?"SEL: CONFIRM DELETE":
            bank_status==BANK_DELETED?"TURN TO SELECT":
            bank_mode==BANK_PATTERN_LOAD?"SEL: RECALL":"SAVE: CONFIRM",P_MUTED);
    cv_text(8,16,&FONT_S,bank_status==BANK_DELETE_CONFIRM?"HOME: CANCEL":
            bank_mode!=BANK_SOUND_SAVE?"SEQ: RETURN  HOME: EXIT":
            occupied?"SEL: DELETE  HOME: EXIT":"HOME: EXIT",P_MUTED);
    cv_blit(0,208); lcd_sync();
}

/* Performance arpeggiator, using the same original retro panel tiles. */
static void arp_draw(void)
{
    static const char *const modes[]={"UP","DOWN","UP/DOWN","ORDER"};
    static const char *const divisions[]={"1/4","1/8","1/16","1/32"};
    uint32_t latched=arp_latch && arp_enabled && arp_latched_count && !held_count;
    uint32_t header=arp_enabled|(arp_div<<1)|(arp_latch<<3)|(latched<<4);
    if(header!=arp_header_drawn) {
        arp_header_drawn=header;
        cv_begin(240,40,P_BG); panel_trim(0);
        cv_text(8,4,&FONT_S,"MiniD ARPEGGIATOR",P_CREAM);
        cv_text(184,4,&FONT_S,arp_enabled?"ON":"OFF",arp_enabled?P_ACTIVE:P_MUTED);
        cv_text(8,21,&FONT_S,latched?"LATCHED":arp_latch?"LATCH ON":"LATCH OFF",arp_latch?P_ACTIVE:P_MUTED);
        cv_text(136,21,&FONT_S,"ALG:",P_MUTED);
        cv_text(176,21,&FONT_S,divisions[arp_div],P_ACTIVE);
        cv_rect(0,39,240,1,P_EDGE); cv_blit(0,0);
        cv_begin(240,32,P_BG);
        cv_rect(0,0,240,1,P_EDGE);
        cv_text(8,1,&FONT_S,"PLAY: ON/OFF  ARP: EXIT",P_CREAM);
        cv_text(8,15,&FONT_S,"SEL: LATCH  ALG: DIV",P_MUTED);
        cv_blit(0,208); lcd_sync();
    }
    panel_cell(0,"1 DIRECTION",arp_mode,3u,modes[arp_mode],PANEL_DIAL);
    { char s[8]; panel_number(s,arp_bpm); panel_cell(1,"2 BPM",arp_bpm-30u,210u,s,PANEL_DIAL); }
    { char s[8]; panel_number(s,arp_octaves); panel_cell(2,"3 OCTAVES",arp_octaves-1u,2u,s,PANEL_DIAL); }
    panel_percent(3,"4 GATE",arp_gate,100u);
}

/* Performance chord page. Chord configuration is part of the saved sound. */
static void chord_draw(void)
{
    static const char *const inv_names[]={"ROOT","1ST","2ND"};
    static const char *const registers[]={"32'","16'","8'","4'","2'"};
    uint32_t val=chord_state,type=val&7u,inv=(val>>3)&3u,open=(val>>5)&1u;
    uint32_t state=val|(preset_index<<8)|(preset_edited<<16);
    if(chord_header_drawn!=state) {
        char label[24]="PRESET 00 ";
        uint32_t n=10u, number=preset_index+1u;
        const char *name;
        chord_header_drawn=state;
        if(preset_index<MINID_PRESET_COUNT) {
            label[7]=(char)('0'+number/10u); label[8]=(char)('0'+number%10u);
            name=minid_presets[preset_index].name;
        } else {
            number=preset_index-MINID_PRESET_COUNT+1u;
            label[7]='U'; label[8]=(char)('0'+number/10u);
            label[9]=(char)('0'+number%10u); label[10]=' '; n=11u;
            name="USER SOUND";
        }
        while(*name && n<sizeof label-2u) label[n++]=*name++;
        if(preset_edited) label[n++]='*';
        label[n]=0;
        cv_begin(240,40,P_BG); panel_trim(0);
        cv_text(8,4,&FONT_S,"MiniD CHORD MODE",P_CREAM);
        cv_text(184,4,&FONT_S,type?"ON":"OFF",type?P_ACTIVE:P_MUTED);
        cv_text(8,21,&FONT_S,label,P_MUTED);
        cv_rect(0,39,240,1,P_EDGE); cv_blit(0,0);
        cv_begin(240,32,P_BG); cv_rect(0,0,240,1,P_EDGE);
        cv_text(8,1,&FONT_S,"SEL: PERFORMANCE",P_CREAM);
        cv_text(8,15,&FONT_S,"HOME: OSC   EDIT: MIX",P_MUTED);
        cv_blit(0,208); lcd_sync();
    }
    panel_cell(0,"1 CHORD",type,7,chord_names[type],PANEL_DIAL);
    panel_cell(1,"2 INVERSION",inv,2,inv_names[inv],PANEL_DIAL);
    panel_cell(2,"3 VOICING",open,1,open?"OPEN":"CLOSE",PANEL_SWITCH);
    panel_cell(3,"OSC 1 RANGE",0,0,registers[osc1_range],PANEL_FIXED);
}

#if !BOARD_SMK37
static void midi_draw_settings(void)
{
    uint32_t mode=minid_usb_mode(),linked=minid_usb_connected();
    uint32_t blocked=midi_role_pending && minid_usb_blocked();
    uint32_t state=mode|(linked<<1)|(midi_role_pending<<2)|(blocked<<3)|(settings_error<<4);
    if(midi_header_drawn!=state) {
        midi_header_drawn=state;
        cv_begin(240,40,P_BG); panel_trim(0);
        cv_text(8,4,&FONT_S,"MiniD MIDI CONNECTIONS",P_CREAM);
        cv_text(8,21,&FONT_S,mode?(linked?"USB HOST: READY":"USB HOST: WAITING"):"USB DEVICE MODE",P_ACTIVE);
        cv_rect(0,39,240,1,P_EDGE); cv_blit(0,0);
        cv_begin(240,32,P_BG); cv_rect(0,0,240,1,P_EDGE);
        cv_text(8,1,&FONT_S,blocked?"UNPLUG COMPUTER":mode!=midi_role_pending?"SAVE: APPLY USB MODE":"GLO: LIGHTS  HOME: OSC",P_CREAM);
        cv_text(8,15,&FONT_S,settings_error?"SAVE: RETRY SETTINGS":"BOOT: DEVICE / NO VBUS",settings_error?P_ACTIVE:P_MUTED);
        cv_blit(0,208); lcd_sync();
    }
    panel_cell(0,"1 USB ROLE",midi_role_pending,1,midi_role_pending?"HOST":"DEVICE",PANEL_SWITCH);
    panel_cell(1,"USB LINK",0,0,mode?(linked?"READY":"WAITING"):"DEVICE",PANEL_FIXED);
    panel_cell(2,"3 MIDI CH",set.ch,16,set.ch?0:"OMNI",PANEL_DIAL);
    panel_cell(3,"HOST POWER",0,0,"EXTERNAL",PANEL_FIXED);
}
#endif
