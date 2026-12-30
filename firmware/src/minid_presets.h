/* SPDX-License-Identifier: GPL-3.0-only */
/* Original factory patches for MiniD. Chord and wheel default to zero; global tuning and MIDI remain independent. */
typedef struct {
    const char *name;
    uint8_t wave[3], range[3], level[3];
    uint16_t detune[2], cutoff;
    uint32_t resonance;
    uint16_t contour;
    uint8_t times[4], sustain[2], noise_mode, noise_level, tracking;
    uint8_t keyboard3, decay, glide, filter_mod;
} minid_preset_t;

static const minid_preset_t minid_presets[] = {
    /* name     waves   ranges  levels     detune     cut   res    contour  A D A D       S S      noise ... */
    {"INIT",    {1,1,2}, {2,2,1}, {100,100,100}, {320,320}, 5150,8192, 0,     {12,18,12,18}, {60,60}, 0,0,0, 1,1,0,0},
    {"SUB BASS",{2,1,0}, {1,1,0}, {100,65,85}, {640,640}, 3300,12288,3500,   {2,15,1,16},   {80,35}, 0,0,0, 1,1,0,0},
    {"FAT BASS",{1,1,2}, {1,1,2}, {100,95,65}, {128,320}, 5600,28672,9500,   {3,17,2,16},   {65,25}, 0,0,1, 1,1,1,0},
    {"ACID",    {1,2,2}, {2,2,1}, {100,0,0},   {320,320}, 2500,98304,16500, {0,17,0,17},   {50,5},  0,0,1, 1,1,0,0},
    {"WARM LEAD",{1,1,0},{2,2,2}, {100,85,70}, {176,480}, 7200,16384,6500,  {8,20,9,23},   {85,45}, 0,0,2, 1,1,3,0},
    {"PULSE",   {3,4,2}, {2,2,1}, {100,85,50}, {208,320}, 8700,32768,5000,  {4,16,3,17},   {70,30}, 0,0,2, 1,1,0,0},
    {"BRASS",   {1,1,2}, {2,2,2}, {100,80,40}, {208,480}, 4800,12288,11500, {14,21,15,21}, {75,60}, 0,0,2, 1,1,0,0},
    {"SOFT REED",{0,3,0},{2,2,1}, {85,75,40},  {400,640}, 6000,24576,2500,  {15,20,17,22}, {80,65}, 0,0,2, 1,1,0,0},
    {"SLOW SWELL",{1,0,1},{2,2,1},{90,85,55},  {128,176}, 3600,24576,10000, {24,26,25,27}, {75,70}, 2,8,1, 1,1,2,0},
    {"DUST",    {2,3,0}, {1,2,5}, {65,65,0},  {320,320}, 4200,65536,10000, {3,19,2,19},   {40,20}, 1,30,1,0,1,0,0},
    {"DEEP TRI", {0,0,2}, {1,1,0}, {100,70,40}, {640,640}, 4200,8192,2000,   {4,18,2,18},   {90,60}, 0,0,0, 1,1,0,0},
    {"RUBBER",   {3,1,2}, {1,2,1}, {100,65,60}, {240,400}, 3600,49152,12000, {2,18,3,18},   {70,20}, 0,0,1, 1,1,2,0},
    {"PLUCK",    {1,0,2}, {2,2,1}, {100,90,45}, {320,480}, 5600,28672,14000, {0,16,0,14},   {22,8},  0,0,1, 1,1,0,0},
    {"ROUND KEY",{0,2,0}, {2,2,1}, {100,40,30}, {560,640}, 4800,12288,4000,  {4,20,6,22},   {55,35}, 0,0,2, 1,1,0,0},
    {"BUZZ",     {1,2,4}, {2,2,2}, {100,70,40}, {160,240}, 12500,32768,2500, {3,20,4,21},   {82,55}, 0,0,1, 1,1,0,0},
    {"OCTAVE",   {1,2,1}, {1,2,3}, {100,75,50}, {320,400}, 7500,8192,6500,  {6,19,8,17},   {75,45}, 0,0,2, 1,1,0,0},
    {"HOLLOW",   {2,2,3}, {2,2,1}, {100,70,35}, {176,512}, 7200,20480,2000,  {9,20,10,23},  {80,55}, 0,0,2, 1,1,1,0},
    {"OCT AIR",{0,1,3}, {2,3,1}, {100,40,25}, {240,640}, 9200,12288,6000,  {15,22,17,23}, {80,50}, 2,9,2, 1,1,1,0},
    {"CLOUD",    {1,0,3}, {2,2,2}, {85,75,50}, {112,192}, 5200,20480,10000,  {22,26,24,26}, {80,65}, 2,10,1,1,1,3,0},
    {"GLASS",    {0,0,4}, {2,3,3}, {100,55,35}, {400,240}, 11000,40960,8000, {6,21,4,20},   {60,25}, 0,0,3, 1,1,0,0},
    {"LASER",    {1,4,2}, {2,3,5}, {100,65,0}, {208,320}, 4000,73728,18000,  {1,18,1,19},   {45,5},  0,0,1, 0,1,0,0},
    {"WIND",     {0,1,0}, {2,2,1}, {60,25,35}, {480,640}, 5800,32768,7000,   {21,23,22,24}, {76,55}, 1,35,1,1,1,0,0},
    {"PINK HAZE",{0,0,2}, {2,2,1}, {50,35,20}, {240,512}, 5800,16384,6500,  {19,25,21,25}, {60,50}, 2,45,0,1,1,0,0},
    {"PERC NOISE",{2,0,0},{1,1,1}, {35,15,0}, {640,640}, 7800,45056,12000,  {0,15,0,16},   {12,8},  1,65,0,1,1,0,0},
    {"VELVET",   {0,1,0}, {1,2,1}, {90,35,70}, {400,640}, 4000,8192,5500,   {13,23,16,24}, {85,65}, 0,0,2, 1,1,1,0},
    {"THIN LEAD",{4,3,0}, {2,2,3}, {100,55,25}, {176,400}, 10000,24576,4700, {5,20,7,19},   {85,45}, 0,0,3, 1,1,2,0},
    {"SWEEP",    {1,1,0}, {2,2,1}, {100,80,60}, {144,320}, 3000,49152,17000, {16,24,23,25}, {80,15}, 0,0,0, 1,1,0,0},
    {"ELECTRO",  {2,1,4}, {1,2,2}, {100,65,60}, {192,320}, 6400,32768,10000, {3,18,1,18},   {70,32}, 0,0,1, 1,1,0,0},
    {"DARK REED",{3,0,2}, {2,2,1}, {90,50,35}, {352,640}, 3900,24576,4000,   {12,21,12,23}, {70,45}, 0,0,1, 1,1,0,0},
    {"BELL TONE",{0,4,0}, {2,3,3}, {100,35,55}, {320,176}, 10500,40960,11000,{0,20,0,19},   {30,10}, 0,0,2, 1,1,0,0},
    {"ANALOG AIR",{1,0,1},{2,2,1}, {80,65,45}, {128,240}, 6500,20480,8500,   {19,26,20,25}, {78,55}, 2,15,2,1,1,2,0},
    {"THUNDER",  {1,2,2}, {0,1,5}, {100,85,0}, {320,320}, 2800,49152,6500,   {14,22,17,23}, {80,30}, 1,22,0,0,1,3,0},
};
#define MINID_PRESET_COUNT ((uint32_t)(sizeof(minid_presets)/sizeof(minid_presets[0])))
static uint32_t preset_index, preset_edited;

/* Stable, pointer-free stored patch. Preserve exact Q15 sustain and
 * original synthesis values. Chord and wheel are stored in the versioned
 * bank extension, keeping the version 1 patch layout unchanged. */
typedef struct {
    uint32_t resonance;
    uint16_t detune[2], cutoff, contour, sustain[2];
    uint8_t wave[3], range[3], level[3], times[4];
    uint8_t noise_mode, noise_level, tracking, keyboard3, decay, glide, filter_mod;
} minid_sound_t;
_Static_assert(sizeof(minid_sound_t)==36u, "MiniD sound storage format");

static int preset_valid(const minid_sound_t *p)
{
    uint32_t i;
    for(i=0;i<3u;i++)
        if(p->wave[i]>4u || p->range[i]>(i==2u?5u:4u) || p->level[i]>100u) return 0;
    for(i=0;i<2u;i++)
        if(p->detune[i]<80u || p->detune[i]>640u || p->sustain[i]>32767u) return 0;
    for(i=0;i<4u;i++)
        if(p->times[i]>ENV_LAST || ((i&1u) && p->times[i]<3u)) return 0;
    return p->cutoff>=300u && p->cutoff<=24000u && p->resonance<=114688u &&
           p->contour<=23700u && p->noise_mode<=2u && p->noise_level<=100u &&
           p->tracking<=3u && p->keyboard3<=1u && p->decay<=1u && p->glide<=7u && p->filter_mod<=1u;
}
static void preset_capture(minid_sound_t *p)
{
    uint32_t i;
    memset(p,0,sizeof *p);
    p->wave[0]=osc1_waveform; p->wave[1]=osc2_waveform; p->wave[2]=osc3_waveform;
    p->range[0]=osc1_range; p->range[1]=osc2_range; p->range[2]=osc3_range;
    p->level[0]=osc1_level; p->level[1]=osc2_level; p->level[2]=osc3_level;
    p->detune[0]=osc2_detune_divisor; p->detune[1]=osc3_detune_divisor;
    p->cutoff=filter_coeff; p->resonance=filter_res; p->contour=FILTER_CONTOUR_AMOUNT;
    for(i=0;i<4u;i++) p->times[i]=env_pos[i];
    p->sustain[0]=AMP_SUSTAIN_Q15; p->sustain[1]=FILTER_SUSTAIN_Q15;
    p->noise_mode=noise_mode; p->noise_level=noise_level; p->tracking=filter_tracking;
    p->keyboard3=osc3_keyboard; p->decay=decay_enabled; p->glide=glide_shift; p->filter_mod=filter_mod;
}
static void preset_apply(const minid_sound_t *p, uint32_t index, uint32_t chord, uint32_t wheel)
{
    uint32_t i,rates[4];
    for(i=0;i<4u;i++) rates[i]=(190211u+env_ms[p->times[i]]/2u)/env_ms[p->times[i]];
    fm1_irq_off();
    osc1_waveform=p->wave[0]; osc2_waveform=p->wave[1]; osc3_waveform=p->wave[2];
    osc1_range=p->range[0]; osc2_range=p->range[1]; osc3_range=p->range[2];
    osc1_level=p->level[0]; osc2_level=p->level[1]; osc3_level=p->level[2];
    osc2_detune_divisor=p->detune[0]; osc3_detune_divisor=p->detune[1];
    filter_coeff=p->cutoff; filter_res=p->resonance; FILTER_CONTOUR_AMOUNT=p->contour;
    for(i=0;i<4u;i++) { env_pos[i]=p->times[i]; env_rate[i]=rates[i]; }
    AMP_SUSTAIN_Q15=p->sustain[0]; FILTER_SUSTAIN_Q15=p->sustain[1];
    noise_mode=p->noise_mode; noise_level=p->noise_level; filter_tracking=p->tracking;
    osc3_keyboard=p->keyboard3; decay_enabled=p->decay; glide_shift=p->glide; filter_mod=p->filter_mod;
    chord_state=chord;
    mod_wheel=wheel;
    fm1_irq_on();
    preset_index=index; preset_edited=0;
#ifdef DINGHY_HOST
    if(getenv("MINID_HOST_PRESET")) {
        minid_sound_t actual;
        uint32_t j;
        preset_capture(&actual);
        printf("PRESET RECALL %u chord=%u wheel=%u master=%d data=",
               (unsigned)index,(unsigned)chord_state,(unsigned)mod_wheel,(int)master_cents);
        for(j=0;j<sizeof actual;j++) printf("%02x",(unsigned)((uint8_t *)&actual)[j]);
        printf("\n");
    }
#endif
}
static void preset_load(uint32_t index)
{
    const minid_preset_t *p=&minid_presets[index];
    minid_sound_t sound;
    memset(&sound,0,sizeof sound);
    memcpy(sound.wave,p->wave,3); memcpy(sound.range,p->range,3); memcpy(sound.level,p->level,3);
    memcpy(sound.times,p->times,4);
    sound.detune[0]=p->detune[0]; sound.detune[1]=p->detune[1];
    sound.cutoff=p->cutoff; sound.resonance=p->resonance; sound.contour=p->contour;
    sound.sustain[0]=(p->sustain[0]*32768u+50u)/100u;
    sound.sustain[1]=(p->sustain[1]*32768u+50u)/100u;
    if(sound.sustain[0]>32767u) sound.sustain[0]=32767u;
    if(sound.sustain[1]>32767u) sound.sustain[1]=32767u;
    sound.noise_mode=p->noise_mode; sound.noise_level=p->noise_level; sound.tracking=p->tracking;
    sound.keyboard3=p->keyboard3; sound.decay=p->decay; sound.glide=p->glide; sound.filter_mod=p->filter_mod;
    if(preset_valid(&sound)) {
        preset_apply(&sound,index,0u,0u);
#ifdef DINGHY_HOST
        printf("FACTORY RECALL %u %s\n",(unsigned)index+1u,p->name);
#endif
    }
}
