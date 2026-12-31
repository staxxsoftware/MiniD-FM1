/* SPDX-License-Identifier: GPL-3.0-only */
/* Dinghy: the smallest FM-1 firmware to build your own on. A sine wave on the keys, and that is all.
 * This is the file to change. Everything below it (platform.c) is done: updates, the USB rescue,
 * MIDI (USB, the TRS jack), USB audio, keys, knobs, LEDs, the screen, flash storage; the FM-1 and the SMK-37.
 *
 *   keys       play sines, 4 voices; the notes go out over USB-MIDI too, on the MIDI channel
 *   OCT- OCT+  the octave (kept in flash)
 *   PRESETS    the MIDI channel: OMNI (in: all, out: 1) or 1..16 (kept in flash)
 *   MASTER     the volume (platform.c)
 *   MIDI in    notes from USB or the TRS jack play the sines, with their velocity; a MIDI clock shows its tempo
 *              and blinks PLAY on the beat, START / STOP light it
 *   SMK-37     the keys with velocity, the outer keys too, the pads (white keys F3..G5, lit while they sound), the
 *              pitch wheel bends +-2 semitones
 *
 * Rules of the road (the chip has no FPU and no libgcc): integers only, no float, no 64-bit division.
 * tests/host.c runs this file on a computer: the screen as a PNG, the sound as a WAV.
 * What platform.c offers: docs/API.md. The chip's rules: docs/RULES.md. */
static void app_idle(void);
#define LCD_IDLE app_idle                       /* while the screen's DMA runs: MIDI in (platform.c) */
#define MINID_PERSIST 1
#ifndef APP_NAME
#define APP_NAME "MiniD"
#endif
#include "platform.c"
#if BOARD_SMK37
#include "smk_wheel.h"
#endif

/* ---- the sound (runs in the audio ISR: keep it short, no flash, no screen) */
#define NV 1u                                   /* voices */
static struct {
    volatile uint32_t inc;                      /* phase step per frame: f * 2^32 / 44100 (unbent) */
    volatile int32_t gate;                      /* target level, Q15: 0 = released */
    int32_t amp;                                /* the level now: glides to gate, no clicks */
    uint32_t ph, ph2, ph3, age;
    uint8_t note;
} voice[NV];
/* Model D modulation wheel: MIDI CC1, 0-127. */
static volatile uint32_t mod_wheel = 0u;

static volatile int32_t master_cents;
static volatile uint32_t master_ratio = 65536u;
static volatile uint32_t bend_q16 = 65536;      /* the pitch wheel: the steps times this / 65536 */
/* Model D glide: zero disables portamento. */
static volatile uint32_t glide_shift = 0u;
static uint32_t glide_inc = 0u;

/* Chord performance mode: three oscillators, one shared filter/envelope.
 * A single atomic word publishes type, inversion and voicing.
 * Zero is OFF; each sound stores its own chord configuration. */
static volatile uint32_t chord_state;
static const uint8_t chord_intervals[8][3] = {
    {0,0,0}, {0,4,7}, {0,3,7}, {0,2,7}, {0,5,7},
    {0,3,6}, {0,4,8}, {0,7,12}
};
static const char *const chord_names[8] = {
    "OFF","MAJOR","MINOR","SUS2","SUS4","DIM","AUG","FIFTH"
};
/* Equal tempered Q16 frequency ratios for 0..12 semitones. */
static const uint32_t chord_ratio[13] = {
    65536,69433,73562,77936,82570,87480,92682,98193,
    104032,110218,116772,123715,131072
};
#define PHASE_LIMIT 0x7FFFFFFFu
static uint32_t phase_limit(uint64_t value)
{
    return value>PHASE_LIMIT?PHASE_LIMIT:(uint32_t)value;
}
static uint32_t ranged_pitch(uint32_t root,uint32_t range,uint32_t detune)
{
    uint64_t wide=root;
    if(range==5u) wide>>=6;
    else if(range<2u) wide>>=2u-range;
    else wide<<=range-2u;
    uint32_t step=phase_limit(wide);
    if(detune) step+=step/detune; /* bounded to < 2^32, no 64-bit division */
    return step>PHASE_LIMIT?PHASE_LIMIT:step;
}
static uint32_t chord_pitch(uint32_t root,uint32_t semitones)
{
    uint64_t value=((uint64_t)root*chord_ratio[semitones%12u])>>16;
    value <<= semitones/12u;
    /* Limit to Nyquist rather than wrapping high-note phase increments. */
    return phase_limit(value);
}


/* Oscillator 1 waveform: 0 = triangle, 1 = sawtooth, 2 = square, 3 = 25% pulse, 4 = 10% pulse. */
static uint32_t osc1_waveform = 1u;
/* OSC 1 range: 0 = 32', 1 = 16', 2 = 8', 3 = 4', 4 = 2'. */
static uint32_t osc1_range = 2u;
/* Oscillator 2 waveform: 0 = triangle, 1 = sawtooth, 2 = square, 3 = 25% pulse, 4 = 10% pulse. */
static uint32_t osc2_waveform = 1u;
/* OSC 2 range: 0 = 32', 1 = 16', 2 = 8', 3 = 4', 4 = 2'. */
static uint32_t osc2_range = 2u;
/* Oscillator 2 fine tuning: adjustable with EDIT + Knob 2. */
static uint32_t osc2_detune_divisor = 320u;
static uint32_t osc3_detune_divisor = 320u;
static uint32_t tuning_display_osc = 2u;
/* Oscillator 3 waveform: 0 = triangle, 1 = sawtooth, 2 = square, 3 = 25% pulse, 4 = 10% pulse. */
static uint32_t osc3_waveform = 2u;
/* OSC 3 range: 0 = 32', 1 = 16', 2 = 8', 3 = 4', 4 = 2'. */
static uint32_t osc3_range = 1u;

/* Model D Oscillator 3 keyboard control. */
static volatile uint32_t osc3_keyboard = 1u;
/* Independent oscillator mixer levels: 0 = silent, 100 = full. */
static uint32_t osc1_level = 100u;
static uint32_t osc2_level = 100u;
static uint32_t osc3_level = 100u;
static int32_t sine(uint32_t ph)                /* a full cycle over 2^32 -> -32767..32767 (a refined parabola, ~0.1 %) */
{
    int32_t x = (int32_t)ph >> 16, ax = x < 0 ? -x : x, y, ay;
    y = (x * (32768 - ax)) >> 13;               /* 4x(1-|x|), Q15 */
    ay = y < 0 ? -y : y;
    y += ((((y * ay) >> 15) - y) * 7373) >> 15; /* + 0.225 (y|y| - y) */
    return y > 32767 ? 32767 : y < -32767 ? -32767 : y;
}


/* MiniD: first four-pole low-pass prototype.
 * Q15 samples; four cascaded one-pole stages.
 * Not yet a nonlinear Moog ladder model.
 */

static volatile uint32_t noise_level, noise_mode, filter_tracking, filter_mod;
static uint32_t noise_rng = 0x12345678u;
static int32_t pink_a, pink_b, pink_c;
static int32_t filter_z[4] = {0, 0, 0, 0};

/* Approximately 1.2 kHz cutoff at 44.1 kHz.
 * Q15 smoothing coefficient, approximate.
 */
static uint32_t filter_coeff = 5150u;

/* Resonance feedback, Q15; conservative starting value. */
static uint32_t filter_res = 8192u;
static volatile uint32_t extended_panel = 0u;

static int32_t minid_filter(int32_t input, uint32_t coeff)
{
    int32_t x;
    uint32_t j;

    /* Feed back the final stage into the input. */
    x = input - (int32_t)(((int64_t)filter_z[3] *
                           filter_res) >> 15);

    /* Soft knee on panel-mode ladder input; bounded piecewise-linear saturation. */
    if (extended_panel) {
        if (x > 16384) x = 16384 + (x - 16384) / 4;
        if (x < -16384) x = -16384 + (x + 16384) / 4;
    }
    /* Bound feedback drive to keep the prototype stable. */
    if (x > 32767) x = 32767;
    if (x < -32767) x = -32767;
    for (j = 0; j < 4u; j++) {
        int32_t delta = x - filter_z[j];

        filter_z[j] += (int32_t)(((int64_t)delta *
                                 coeff) >> 15);

        x = filter_z[j];
    }

    return x;
}

/* MiniD amplifier envelope prototype.
 * Envelope level uses the existing voice[0].amp.
 * Fixed settings for the first test.
 */
static volatile int32_t AMP_ATTACK_STEP = 12;
static volatile int32_t AMP_DECAY_STEP = 3;
static volatile int32_t AMP_RELEASE_STEP_Q8 = 256;
static volatile int32_t AMP_SUSTAIN_Q15 = 19661;  /* approximately 60% */

static int32_t amp_peak = 0;
static uint32_t amp_release_fraction = 0u;
static uint8_t amp_stage = 0;

/* MiniD filter contour envelope. */
static volatile int32_t FILTER_ATTACK_STEP = 12;
static volatile int32_t FILTER_DECAY_STEP = 3;
static volatile int32_t FILTER_SUSTAIN_Q15 = 19661;
static volatile int32_t FILTER_CONTOUR_AMOUNT = 0;

/* Model D decay switch: enabled at startup. */
static volatile uint32_t decay_enabled = 1u;

/* Q8 fractional increments for panel envelopes. Times are full-scale ramps. */
static const uint16_t env_ms[] = {1,2,3,4,6,8,10,15,20,30,40,50,60,80,100,125,160,200,250,320,400,500,630,800,1000,1250,1600,2000,2500,3200,4000,5000,6300,8000,10000};
#define ENV_LAST ((uint32_t)(sizeof(env_ms)/sizeof(env_ms[0])-1u))
static uint32_t env_pos[4] = {12,18,12,18};
static volatile uint32_t env_rate[4] = {3170,761,3170,761};
static uint32_t amp_frac, filter_frac;
static int32_t env_increment(uint32_t rate, uint32_t *frac)
{
    uint32_t v = rate + *frac;
    *frac = v & 255u;
    return (int32_t)(v >> 8);
}
static int32_t filter_env_level = 0;
static uint8_t filter_env_stage = 0;

static void filter_env_tick(void)
{
    if (filter_env_stage == 1u) {
        /* Attack */
        filter_env_level += extended_panel ? env_increment(env_rate[2], &filter_frac) : FILTER_ATTACK_STEP;
        if (filter_env_level >= 32767) {
            filter_env_level = 32767;
            filter_env_stage = 2u;
        }
    } else if (filter_env_stage == 2u) {
        /* Decay */
        filter_env_level -= extended_panel ? env_increment(env_rate[3], &filter_frac) : FILTER_DECAY_STEP;
        if (filter_env_level <= FILTER_SUSTAIN_Q15) {
            filter_env_level = FILTER_SUSTAIN_Q15;
            filter_env_stage = 3u;
        }
    } else if (filter_env_stage == 3u) {
        /* Sustain */
        filter_env_level = FILTER_SUSTAIN_Q15;
    } else if (filter_env_stage == 4u) {
        /* Model D decay switch controls filter release. */
        if (decay_enabled)
            filter_env_level -= extended_panel ? env_increment(env_rate[3], &filter_frac) : FILTER_DECAY_STEP;
        else
            filter_env_level -= 256;
        if (filter_env_level <= 0) {
            filter_env_level = 0;
            filter_env_stage = 0u;
        }
    } else {
        filter_env_level = 0;
    }
}
/* Envelope events: MIDI produces, audio consumes. */
#define AMP_EVENT_CAPACITY 16u

static struct {
    uint8_t type;       /* 1 = note on, 2 = note off, 3 = immediate silence */
    int32_t peak;
} amp_events[AMP_EVENT_CAPACITY];

static volatile uint32_t amp_event_read = 0u;
static volatile uint32_t amp_event_write = 0u;
static volatile uint32_t amp_event_overflow = 0u;
/* Set if the event queue overflows; audio will silence the voice. */
static volatile uint32_t amp_emergency_release = 0u;
#ifdef DINGHY_HOST
static uint32_t amp_overflow_reported = 0u;
#endif
/* 0 = idle, 1 = attack, 2 = decay, 3 = sustain, 4 = release */

static void amp_queue_event(uint8_t type, int32_t peak)
{
    uint32_t write;

    fm1_irq_off();

    write = amp_event_write;

    if (write - amp_event_read < AMP_EVENT_CAPACITY) {
        amp_events[write % AMP_EVENT_CAPACITY].type = type;
        amp_events[write % AMP_EVENT_CAPACITY].peak = peak;
        amp_event_write = write + 1u;
    } else {
        amp_event_overflow++;
amp_emergency_release = 1u;
    }

    fm1_irq_on();
}

/* Panic replaces old pending envelope work, but subsequent note-ons still
 * follow it in order. The audio ISR owns the actual envelope/filter state. */
static void amp_force_off(void)
{
    uint32_t write;
    fm1_irq_off();
    write=amp_event_write;
    amp_event_read=write;
    amp_events[write%AMP_EVENT_CAPACITY].type=3u;
    amp_events[write%AMP_EVENT_CAPACITY].peak=0;
    amp_emergency_release=0;
    amp_event_write=write+1u;
    fm1_irq_on();
}
static void amp_note_on(void)
{
    amp_queue_event(1u, voice[0].gate);
}

static void amp_note_off(void)
{
    amp_queue_event(2u, 0);
}
static uint32_t glide_tick(uint32_t target)
{
    uint32_t shift = glide_shift;
    uint32_t distance, movement;

    if (shift == 0u || glide_inc == 0u) {
        glide_inc = target;
        return glide_inc;
    }

    if (target > glide_inc) {
        distance = target - glide_inc;
        movement = distance >> shift;
        glide_inc += movement ? movement : 1u;
    } else if (target < glide_inc) {
        distance = glide_inc - target;
        movement = distance >> shift;
        glide_inc -= movement ? movement : 1u;
    }

    return glide_inc;
}

static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t i;
    uint32_t ph1 = voice[0].ph;
    uint32_t ph2 = voice[0].ph2;
    uint32_t ph3 = voice[0].ph3;

    /* Preserve pitch through the range calculation without unsigned wrap.
     * Bend and master tune are applied before the range/interval limits. */
    uint32_t keyboard_step=phase_limit(
        (((uint64_t)glide_tick(voice[0].inc)*bend_q16)>>16)*master_ratio>>16);
    uint32_t step=ranged_pitch(keyboard_step,osc1_range,0);
    uint32_t step2=ranged_pitch(keyboard_step,osc2_range,osc2_detune_divisor);
    uint32_t step3=ranged_pitch(osc3_keyboard?keyboard_step:25480118u,
                                osc3_range,osc3_detune_divisor);

    uint32_t chord=chord_state, chord_type=chord&7u, chord_inv=(chord>>3)&3u;
    uint32_t chord_open=(chord>>5)&1u;
    uint32_t lfo_step3=step3, lfo_phase=ph3;
    /* Chord uses OSC 1's range as common register, and exact triad ratios.
     * Mixer/waveforms stay independent. The original ranges, tracking and
     * fine tune are applied again immediately when chord is OFF. */
    if(chord_type) {
        uint32_t semi[3];
        uint32_t root=ranged_pitch(keyboard_step,osc1_range,0);
        for(i=0;i<3u;i++) {
            semi[i]=chord_intervals[chord_type][(i+chord_inv)%3u];
            if(i+chord_inv>=3u) semi[i]+=12u;
        }
        if(chord_open) semi[1]+=12u;
        step=chord_pitch(root,semi[0]);
        step2=chord_pitch(root,semi[1]);
        step3=chord_pitch(root,semi[2]);
        /* Independent modulation source: retain pre-chord OSC3 frequency,
         * instead of using the chord's third tone as an LFO. */
        lfo_phase=voice[0].age;
    }
#ifdef DINGHY_HOST
    if(getenv("MINID_HOST_CHORD")) {
        static uint32_t old[4]={~0u,~0u,~0u,~0u};
        if(old[0]!=chord || old[1]!=step || old[2]!=step2 || old[3]!=step3) {
            printf("CHORD %u state=%u steps=%u,%u,%u\n",(unsigned)fm1_ms,
                   (unsigned)chord,(unsigned)step,(unsigned)step2,(unsigned)step3);
            old[0]=chord; old[1]=step; old[2]=step2; old[3]=step3;
        }
    }
#endif


    int32_t amp = voice[0].amp;
/* Apply queued MIDI envelope events in the audio context. */
while (amp_event_read != amp_event_write) {
    uint32_t read = amp_event_read;
    uint32_t slot = read % AMP_EVENT_CAPACITY;

    if (amp_events[slot].type == 1u) {
        amp_peak = amp_events[slot].peak;
        amp_release_fraction = 0u;
        amp_frac = filter_frac = 0u;
        amp_stage = 1u;
        filter_env_stage = 1u;
    } else if (amp_events[slot].type == 2u) {
        amp_stage = 4u;
        filter_env_stage = 4u;
    } else if (amp_events[slot].type == 3u) {
        amp=amp_peak=0; amp_stage=0;
        amp_release_fraction=amp_frac=filter_frac=0;
        filter_env_level=0; filter_env_stage=0;
        memset(filter_z,0,sizeof filter_z);
    }

    amp_event_read = read + 1u;
}
/* Fail safe: release the amplifier if MIDI events were lost. */
if (amp_emergency_release != 0u) {
    amp_emergency_release = 0u;
    amp_stage = 4u;
    filter_env_level = 0;
    filter_env_stage = 0u;
}
#ifdef DINGHY_HOST
if (amp_event_overflow != amp_overflow_reported) {
    printf("AMP QUEUE OVERFLOWS: %u\n",
           (unsigned)amp_event_overflow);
    amp_overflow_reported = amp_event_overflow;
}
#endif
    for (i = 0; i < n; i++) {
        int32_t osc1, osc2, osc3, mix, sample;


        if (amp_stage == 1) {
            /* Attack */
            amp += extended_panel ? env_increment(env_rate[0], &amp_frac) : AMP_ATTACK_STEP;
            if (amp >= amp_peak) {
                amp = amp_peak;
                amp_stage = 2;
            }
        } else if (amp_stage == 2) {
            /* Decay towards sustain level */
            int32_t sustain =
                (amp_peak * AMP_SUSTAIN_Q15) >> 15;

            if (amp > sustain) {
                amp -= extended_panel ? env_increment(env_rate[1], &amp_frac) : AMP_DECAY_STEP;
                if (amp <= sustain) {
                    amp = sustain;
                    amp_stage = 3;
                }
            } else {
                amp = sustain;
                amp_stage = 3;
            }
        } else if (amp_stage == 3) {
            /* Sustain */
            amp = (amp_peak * AMP_SUSTAIN_Q15) >> 15;
        } else if (amp_stage == 4) {
    /* Release: Q8 fractional rate */
    if (decay_enabled)
        amp_release_fraction += extended_panel ? env_rate[1] : (uint32_t)AMP_RELEASE_STEP_Q8;
    else
        amp_release_fraction += 65536u;
    amp -= (int32_t)(amp_release_fraction >> 8);
    amp_release_fraction &= 255u;

    if (amp <= 0) {
        amp = 0;
        amp_stage = 0;
        amp_release_fraction = 0u;
    }
        } else {
            amp = 0;
        }


        ph3 += step3;
        if(chord_type) lfo_phase+=lfo_step3;
        else lfo_phase=ph3;

        /*
         * Model D vibrato: OSC 3 LOW drives OSC 1 and OSC 2 pitch.
         * MIDI CC1 controls depth from zero to approximately one semitone.
         * Triangle modulation is independent of OSC 3's audible waveform.
         */
        {
            uint32_t wheel = mod_wheel;
            int32_t delta1 = 0;
            int32_t delta2 = 0;

            if (wheel != 0u) {
                int32_t lfo =
                    (int32_t)(((lfo_phase & 0x80000000u) ?
                    ~lfo_phase : lfo_phase) >> 15) - 32768;

                uint32_t depth =
                    (wheel * 1900u + 63u) / 127u;

                delta1 = (int32_t)(
                    ((int64_t)step * lfo * depth) >> 30);

                delta2 = (int32_t)(
                    ((int64_t)step2 * lfo * depth) >> 30);
            }

            /* Base step is <= Nyquist and |delta| <= 6%, so unsigned
             * addition here cannot overflow; clamp modulation too. */
            uint32_t mod1=step+(uint32_t)delta1, mod2=step2+(uint32_t)delta2;
            ph1 += mod1>PHASE_LIMIT?PHASE_LIMIT:mod1;
            ph2 += mod2>PHASE_LIMIT?PHASE_LIMIT:mod2;
        }

        /* Sawtooth waves, approximately -32768..32767 */
if (osc1_waveform == 0u) {
    /* Triangle */
    osc1 = (int32_t)(((ph1 & 0x80000000u) ? ~ph1 : ph1) >> 15) - 32768;
} else if (osc1_waveform == 1u) {
    /* Sawtooth */
    osc1 = (int32_t)ph1 >> 16;
} else if (osc1_waveform == 2u) {
    /* Square: 50% pulse width */
    osc1 = (ph1 & 0x80000000u) ? -32767 : 32767;
} else if (osc1_waveform == 3u) {
    /* Narrow pulse: 25% pulse width */
    osc1 = (ph1 < 0x40000000u) ? 32767 : -32767;
} else {
    /* Very narrow pulse: approximately 10% pulse width */
    osc1 = (ph1 < 0x1999999Au) ? 32767 : -32767;
}
        if (osc2_waveform == 0u) {
    /* Triangle */
    osc2 = (int32_t)(((ph2 & 0x80000000u) ? ~ph2 : ph2) >> 15) - 32768;
} else if (osc2_waveform == 1u) {
    /* Sawtooth */
    osc2 = (int32_t)ph2 >> 16;
} else if (osc2_waveform == 2u) {
    /* Square: 50% pulse width */
    osc2 = (ph2 & 0x80000000u) ? -32767 : 32767;
} else if (osc2_waveform == 3u) {
    /* Narrow pulse: 25% pulse width */
    osc2 = (ph2 < 0x40000000u) ? 32767 : -32767;
} else {
    /* Very narrow pulse: approximately 10% pulse width */
    osc2 = (ph2 < 0x1999999Au) ? 32767 : -32767;
}

        /* Square wave */
        if (osc3_waveform == 0u) {
    /* Triangle */
    osc3 = (int32_t)(((ph3 & 0x80000000u) ? ~ph3 : ph3) >> 15) - 32768;
} else if (osc3_waveform == 1u) {
    /* Sawtooth */
    osc3 = (int32_t)ph3 >> 16;
} else if (osc3_waveform == 2u) {
    /* Square: 50% pulse width */
    osc3 = (ph3 & 0x80000000u) ? -32767 : 32767;
} else if (osc3_waveform == 3u) {
    /* Narrow pulse: 25% pulse width */
    osc3 = (ph3 < 0x40000000u) ? 32767 : -32767;
} else {
    /* Very narrow pulse: approximately 10% pulse width */
    osc3 = (ph3 < 0x1999999Au) ? 32767 : -32767;
}
        /* Three-oscillator mixer */
        mix = (int32_t)(((int64_t)osc1 * osc1_level +
                 (int64_t)osc2 * osc2_level +
                 (int64_t)osc3 * osc3_level) / 300);

        if (noise_mode && noise_level) {
            int32_t white, noise;
            noise_rng ^= noise_rng << 13;
            noise_rng ^= noise_rng >> 17;
            noise_rng ^= noise_rng << 5;
            white = (int32_t)(noise_rng >> 16) - 32768;
            noise = white;
            if (noise_mode == 2u) {
                pink_a += (white - pink_a) >> 3;
                pink_b += (white - pink_b) >> 6;
                pink_c += (white - pink_c) >> 9;
                noise = (pink_a + pink_b + pink_c) * 2 + white / 4;
            }
            mix += noise * (int32_t)noise_level / 300;
            if (mix > 32767) mix = 32767;
            if (mix < -32768) mix = -32768;
        }
        /* Filter before the amplifier */
        filter_env_tick();
        int32_t effective_cutoff = (int32_t)filter_coeff +
            ((filter_env_level * FILTER_CONTOUR_AMOUNT) >> 15);

        if (filter_tracking) {
            /* Approximate keyboard tracking around C4, in semitone steps. */
            int32_t offset = (int32_t)voice[0].note - 60;
            int32_t amount = (filter_tracking & 1u ? 1 : 0) + (filter_tracking & 2u ? 2 : 0);
            effective_cutoff += offset * amount * (int32_t)filter_coeff / 36;
        }
        if (filter_mod && mod_wheel) {
            int32_t lfo = (int32_t)(((lfo_phase & 0x80000000u) ? ~lfo_phase : lfo_phase) >> 15) - 32768;
            effective_cutoff += (lfo * (int32_t)mod_wheel / 127) * 6000 / 32768;
        }
        if (effective_cutoff < 300)
            effective_cutoff = 300;
        if (effective_cutoff > 24000)
            effective_cutoff = 24000;

        mix = minid_filter(mix, (uint32_t)effective_cutoff);

        sample = (mix * amp) >> 15;

        out[2u * i] += sample;
        out[2u * i + 1u] += sample;

    }

    voice[0].ph = ph1;
    voice[0].ph2 = ph2;
    voice[0].ph3 = ph3;
    voice[0].age = lfo_phase;
    voice[0].amp = amp;
}

/* ---- notes (main loop) */
static const uint32_t INC_C9[12] = {            /* MIDI 120..131 (C9..B9); lower octaves shift right */
    815363807u, 863847862u, 915214929u, 969636441u, 1027294024u, 1088380105u,
    1153098554u, 1221665363u, 1294309365u, 1371273005u, 1452813141u, 1539201906u};

/* Monophonic last-note priority.
 * Each MIDI note is tracked independently.
 */
static uint32_t last_note = 255u;
static uint8_t held_velocity[128];
static uint32_t held_order[128];
static uint32_t note_sequence, held_count;
/* Separate sequencer source: a live key always takes priority. */
static uint32_t seq_note=255u, seq_velocity, seq_voice;
static uint32_t arp_enabled, arp_note=255u, arp_velocity, held_revision;
enum { NOTE_OWNER_USB, NOTE_OWNER_TRS, NOTE_OWNER_LOCAL };
static uint16_t midi_held[2][128];
static uint8_t local_held[128];
static void arp_latch_note_on(uint32_t note,uint32_t vel,uint32_t new_chord,
                              uint32_t owner,uint32_t ch);

/* Choose the most recently pressed note still held. */
static void mono_select(void)
{
    uint32_t n;
    uint32_t best_note = 255u;
    uint32_t best_order = 0u;

    if (!arp_enabled) for (n = 0u; n < 128u; n++) {
        if (held_velocity[n] != 0u &&
            (best_note == 255u ||
             held_order[n] > best_order)) {
            best_note = n;
            best_order = held_order[n];
        }
    }

    seq_voice=(!arp_enabled && best_note==255u && seq_note<128u);
    if (arp_enabled) best_note=arp_note;
    else if (seq_voice) best_note=seq_note;
    if (best_note == 255u) {
        voice[0].gate = 0;
        amp_note_off();
        last_note = 255u;
        return;
    }

    voice[0].note = (uint8_t)best_note;
    voice[0].inc =
        INC_C9[best_note % 12u] >>
        (10u - best_note / 12u);

    voice[0].gate =
        (int32_t)(arp_enabled?arp_velocity:seq_voice?seq_velocity:held_velocity[best_note]) * 240;

    last_note = best_note;
}

static void play(uint32_t note,uint32_t vel,uint32_t owner,uint32_t ch)
{
    if (note > 127u || vel == 0u) return;

    if (note_sequence == 0xFFFFFFFFu) {
        uint32_t n;
        for (n = 0u; n < 128u; n++)
            held_order[n] = 0u;
        note_sequence = 0u;
    }

    if(arp_enabled) arp_latch_note_on(note,vel,held_count==0u,owner,ch);
    if(!held_velocity[note]) held_count++;
    held_velocity[note] = (uint8_t)vel;
    held_order[note] = ++note_sequence;
    held_revision++;
    if(!arp_enabled) { mono_select(); amp_note_on(); }
}

static void stop(uint32_t note)
{
if (note > 127u || held_velocity[note] == 0u) return;

    held_velocity[note] = 0u;
    held_order[note] = 0u;
    held_count--;
    held_revision++;
    if(!arp_enabled) { mono_select(); if (seq_voice) amp_note_on(); }
}

#include "minid_sequence.h"
#include "minid_arp.h"
#include "minid_presets.h"


static int quiet(void)                          /* nothing sounds, not even a release */
{
    uint32_t v;
    for (v = 0; v < NV; v++)
        if (voice[v].gate || voice[v].amp) return 0;
    return 1;
}

/* ---- the screen: the name, the last note big, the keyboard with what sounds, the octave */
#define C_ACC RGB(180, 140, 255)                /* lilac, as the logo */
#define C_KEY RGB(210, 210, 210)
#define C_OFF RGB(90, 90, 90)
#define KEY0 53u                                /* key 0 = F3 */
static int black(uint32_t note) { return (0x54Au >> (note % 12u)) & 1u; }

/* Display each oscillator's waveform and footage. */
static void draw_waveform(void)
{
    static const char *const WAVE[5] = {
        "TRI", "SAW", "SQR", "P25", "P10"
    };

    static const char *const RANGE[6] = {
        "32'", "16'", "8'", "4'", "2'", "LOW"
    };

    char s[16];

    s[0] = 'O';
    s[1] = 'S';
    s[2] = 'C';
    s[3] = ' ';
    s[4] = '1';
    s[5] = ':';
    s[6] = ' ';
    s[7] = 0;

    {
        const char *p = WAVE[osc1_waveform];
        while (*p) s[7 + (p - WAVE[osc1_waveform])] = *p, p++;
    }

    {
        uint32_t i = 10u;
        s[i++] = ' ';
        s[i++] = RANGE[osc1_range][0];
        s[i++] = RANGE[osc1_range][1];
        s[i] = 0;
    }

    draw_text_box(0, 52, 120, &FONT_S, s, C_OFF, 1);

    /* OSC 2 */
    s[4] = '2';
    {
        const char *p = WAVE[osc2_waveform];
        uint32_t i = 7u;
        while (*p) s[i++] = *p++;
        s[i++] = ' ';
        p = RANGE[osc2_range];
        while (*p) s[i++] = *p++;
        s[i] = 0;
    }
    draw_text_box(120, 52, 120, &FONT_S, s, C_OFF, 1);

    /* OSC 3 */
    s[4] = '3';
    {
        const char *p = WAVE[osc3_waveform];
        uint32_t i = 7u;
        while (*p) s[i++] = *p++;
        s[i++] = ' ';
        p = RANGE[osc3_range];
        while (*p) s[i++] = *p++;
        s[i] = 0;
    }
    draw_text_box(0, 66, 120, &FONT_S, s, C_OFF, 1);
}

/* Display OSC 2 fine tuning as a percentage. */
static void draw_osc2_tuning(void)
{
    char s[16];
    uint32_t value = 10000u / (tuning_display_osc == 3u ? osc3_detune_divisor : osc2_detune_divisor);

    s[0] = 'O';
s[1] = 'S';
s[2] = 'C';
s[3] = tuning_display_osc == 3u ? '3' : '2';
s[4] = ' ';
    s[5] = '+';
    s[6] = (char)('0' + value / 100u);
    s[7] = '.';
    s[8] = (char)('0' + (value / 10u) % 10u);
    s[9] = (char)('0' + value % 10u);
    s[10] = '%';
    s[11] = 0;

    draw_text_box(120, 66, 120, &FONT_S, s, C_OFF, 1);
}
static void draw_note(void)
{
    static const char *const NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char s[8] = "-";
    if (last_note < 128u) {
        const char *p = NAME[last_note % 12u];
        uint32_t i = 0;
        while (*p) s[i++] = *p++;
        if (last_note >= 12u) s[i++] = (char)('0' + last_note / 12u - 1u);
        s[i] = 0;
    }
    draw_text_box(0, 82, 240, &FONT_L, s, C_WHITE, 1);
}

static void draw_keys(uint32_t lit)             /* bit k: key k sounds */
{
    uint32_t k, w = 0;
    cv_begin(240, 56, C_BLACK);
    for (k = 0; k < 27u; k++)                   /* 16 white keys of 14 px from x = 8 */
        if (!black(KEY0 + k)) {
            cv_rect(8 + (int32_t)w * 14, 0, 13, 56, lit >> k & 1u ? C_ACC : C_KEY);
            w++;
        }
    for (k = 0, w = 0; k < 27u; k++)            /* the black ones on the line between two white */
        if (black(KEY0 + k))
            cv_rect(8 + (int32_t)w * 14 - 5, 0, 9, 34, lit >> k & 1u ? C_ACC : C_BLACK);
        else
            w++;
    cv_blit(0, 140);
}

static void draw_decay(void)
{
    draw_text_box(0, 196, 120, &FONT_S,
                  decay_enabled ? "DECAY ON" : "DECAY OFF",
                  decay_enabled ? C_ACC : C_OFF, 1);
}

static void draw_glide(void)
{
    uint32_t speed = glide_shift;
    char label[8] = "GLIDE 0";
    label[6] = (char)('0' + speed);

    draw_text_box(120, 196, 120, &FONT_S,
                  speed ? label : "GLIDE OFF",
                  speed ? C_ACC : C_OFF, 1);
}

static void draw_status(int32_t oct, uint32_t ch)
{
    char s[24] = "OCT +0  MIDI OMNI";
    s[4] = oct < 0 ? '-' : '+';
    s[5] = (char)('0' + (oct < 0 ? -oct : oct));
    if (ch) {
        s[13] = 'C'; s[14] = 'H'; s[15] = (char)(ch < 10u ? ' ' : '1'); s[16] = (char)('0' + ch % 10u);
    }
    draw_text_box(0, 212, 240, &FONT_S, s, C_OFF, 1);
}

static void draw_midi(uint32_t src, uint32_t bpm, uint32_t running)   /* where notes came from last, the clock */
{
    char s[32] = "", *p = s;
    const char *a = src == 2u ? "TRS IN" : src == 1u ? "USB IN" : "";
    while (*a) *p++ = *a++;
    if (bpm) {
        if (p != s) { *p++ = ' '; *p++ = ' '; }
        a = running ? "CLOCK " : "clock ";
        while (*a) *p++ = *a++;
        if (bpm >= 100u) *p++ = (char)('0' + bpm / 100u);
        *p++ = (char)('0' + bpm / 10u % 10u);
        *p++ = (char)('0' + bpm % 10u);
        a = " BPM";
        while (*a) *p++ = *a++;
    }
    *p = 0;
    draw_text_box(0, 120, 240, &FONT_S, s, C_OFF, 1);
}

/* ---- MIDI in: from the main loop, and from app_idle while the screen draws (idle_ok) */
static uint32_t settings_error, panic_notice, panic_ms;
static struct { uint8_t oct, ch; } set = {0, 0};   /* what survives a power-off (add yours, up to SECTOR_MAX bytes) */
static uint32_t idle_ok, midi_src, clk_n, clk_t0, clk_bpm, clk_run, clk_beat_ms;
/* Keep each incoming MIDI port/channel independent, even in OMNI. A
 * physical key is not a MIDI channel: multiple local keys can produce
 * the same pitch after changing octave. Each local key records its
 * original output channel until release. */
static uint8_t local_sent[16][128];
typedef struct { uint8_t encoded, channel; } local_key_t;
static local_key_t local_keys[27];
#if BOARD_SMK37
static local_key_t pad_keys[16], ext_keys[FM1_NKEY];
#endif
static uint32_t note_has_owners(uint32_t note)
{
    return local_held[note] || midi_held[0][note] || midi_held[1][note];
}
static void midi_note_play(uint32_t note,uint32_t vel,uint32_t owner,uint32_t ch)
{
    if(note>=128u || !vel) return;
    midi_held[owner][note]|=(uint16_t)(1u<<ch);
    play(note,vel,owner,ch);
}
static void midi_note_stop(uint32_t note,uint32_t owner,uint32_t ch)
{
    if(note>=128u) return;
    midi_held[owner][note]&=(uint16_t)~(1u<<ch);
    if(!note_has_owners(note)) stop(note);
}
static void note_release_source(uint32_t owner,uint16_t channels)
{
    uint32_t n;
    for(n=0;n<128u;n++) if(midi_held[owner][n]&channels) {
        midi_held[owner][n]&=(uint16_t)~channels;
        if(!note_has_owners(n)) stop(n);
    }
}
static uint32_t midi_channel_held(uint32_t owner,uint32_t ch)
{
    uint32_t n;
    for(n=0;n<128u;n++) if((midi_held[owner][n]|arp_latched_midi[owner][n])&(1u<<ch)) return 1;
    return 0;
}
static void local_note_off(local_key_t *key)
{
    uint32_t note,ch;
    if(!key->encoded) return;
    note=key->encoded-1u; ch=key->channel;
    key->encoded=0;
    if(local_held[note]) local_held[note]--;
    if(!note_has_owners(note)) stop(note);
    if(local_sent[ch][note] && !--local_sent[ch][note])
        midi_send(0x80u|ch,note,0);
}
static void local_note_on(local_key_t *key,uint32_t note,uint32_t vel,
                          uint32_t rec_vel,uint32_t ch)
{
    if(note>=128u || !vel) return;
    if(key->encoded) local_note_off(key);
    key->encoded=(uint8_t)(note+1u); key->channel=(uint8_t)ch;
    local_held[note]++;
    play(note,vel,NOTE_OWNER_LOCAL,ch); seq_record_note(note,rec_vel);
    if(!local_sent[ch][note]++) midi_send(0x90u|ch,note,vel);
}
/* Clear only the affected source/channel from latch memory; local and
 * unrelated MIDI latch notes remain, even after their keys are released. */
static void arp_release_memory(uint32_t owner,uint16_t channels)
{
    if(!arp_enabled) return;
    if(arp_latch) {
        if(!arp_latch_release_midi(owner,channels)) return;
    } else if(arp_revision==held_revision) return;
    arp_note_off();
    arp_config_changed();
    arp_rebuild();
}
#if !BOARD_SMK37
static void usb_release_notes(void)
{
    note_release_source(NOTE_OWNER_USB,0xFFFFu);
    arp_release_memory(NOTE_OWNER_USB,0xFFFFu);
}
#endif
/* Physical panic: HOME held + PLAY. Stop both clocks and forget held
 * input state, including keys that are still physically down. Their
 * eventual releases cannot silence a new note. Send matching releases
 * using the original output channels, then a controller panic for those
 * channels (and the current selected output channel). */
static void midi_panic(void)
{
    uint32_t n,ch,used=1u<<(set.ch?set.ch-1u:0u);
    for(ch=0;ch<16u;ch++) for(n=0;n<128u;n++) if(local_sent[ch][n]) {
        used|=1u<<ch;
        midi_send(0x80u|ch,n,0);
    }
    for(ch=0;ch<16u;ch++) if(used&(1u<<ch)) midi_send(0xB0u|ch,120,0);
    memset(local_keys,0,sizeof local_keys);
#if BOARD_SMK37
    memset(pad_keys,0,sizeof pad_keys);
    memset(ext_keys,0,sizeof ext_keys);
#endif
    memset(local_held,0,sizeof local_held);
    memset(local_sent,0,sizeof local_sent);
    memset(midi_held,0,sizeof midi_held);
    memset(held_velocity,0,sizeof held_velocity);
    memset(held_order,0,sizeof held_order);
    held_count=note_sequence=0; held_revision++;
    seq_record=0; seq_stop(); arp_disable(); arp_latch_clear();
    mono_select(); amp_force_off();
    panic_notice=1; panic_ms=fm1_ms;
#ifdef DINGHY_HOST
    printf("MIDI PANIC %u\n",(unsigned)fm1_ms);
#endif
}

static void midi_in(void)
{
    uint8_t st, d1, d2;
    int src;
    for (;;) {
#if !BOARD_SMK37
        if(minid_usb_lost_take()) usb_release_notes();
#endif
        src=midi_get(&st,&d1,&d2); /* 1 USB, 2 TRS */
        if(src<0) continue;
        if(!src) break;
        uint32_t ty = st & 0xF0u;
        if (st == 0xF8u) {                      /* clock: 24 a quarter note */
            if (clk_n % 24u == 0u) {
                if (clk_n) {
                    uint32_t ms = fm1_ms - clk_t0;   /* a quarter's length */
                    clk_bpm = ms ? (60000u + ms / 2u) / ms : 0;
                }
                clk_t0 = fm1_ms;
                clk_beat_ms = fm1_ms;
            }
            clk_n++;
            continue;
        }
        if (st == 0xFAu) { clk_run = 1; clk_n = 0; continue; }   /* START: the next clock is beat 1 */
        if (st == 0xFBu) { clk_run = 1; continue; }              /* CONTINUE */
        if (st == 0xFCu) { clk_run = 0; continue; }              /* STOP */
        uint32_t owner=src==1?NOTE_OWNER_USB:NOTE_OWNER_TRS, ch=st&15u;
        uint32_t accepted=!set.ch || ch==set.ch-1u;
        /* Always accept matching releases, even if the filter changed
         * between the note-on and note-off. New notes are still filtered. */
        if (ty==0x80u || (ty==0x90u && !d2)) midi_note_stop(d1,owner,ch);
        else if (ty==0xB0u && d1==123u) note_release_source(owner,(uint16_t)(1u<<ch));
        else if (ty==0xB0u && d1==120u && (accepted || midi_channel_held(owner,ch))) {
            note_release_source(owner,(uint16_t)(1u<<ch));
            arp_release_memory(owner,(uint16_t)(1u<<ch));
            if(last_note==255u) amp_force_off();
        } else if (!accepted) continue;
        else if (ty==0x90u && d2) { midi_note_play(d1,d2,owner,ch); seq_record_note(d1,d2); midi_src=(uint32_t)src; }
        else if (ty==0xB0u && d1==1u && mod_wheel!=(d2&127u)) {
            mod_wheel=d2&127u; preset_edited=1;
        }
    }
}
static void app_idle(void)
{
    if (idle_ok) { midi_in(); seq_tick(); arp_tick(); }
}

/* MiniD panel: six pages; HOME returns to oscillator bank. */
static uint32_t panel_page, panel_osc, panel_env;
enum { VIEW_SYNTH, VIEW_SEQ, VIEW_LIGHTS, VIEW_BANK, VIEW_ARP, VIEW_CHORD, VIEW_MIDI };
static uint32_t panel_view;
#if !BOARD_SMK37
static uint32_t midi_role_pending;
#endif
static uint32_t lights_keys=100u, lights_buttons=100u, lights_key_idle, lights_button_idle;

static int32_t panel_clamp(int32_t v, int32_t lo, int32_t hi)
{ return v < lo ? lo : v > hi ? hi : v; }
static uint32_t panel_cycle(uint32_t v, int32_t d, uint32_t n)
{ int32_t r = ((int32_t)v + d) % (int32_t)n; return (uint32_t)(r < 0 ? r + n : r); }
#include "minid_storage.h"
#define ADJ(v,d,lo,hi) ((v) = panel_clamp((int32_t)(v)+(d),(lo),(hi)))
static void chord_adjust(uint32_t k,int32_t d)
{
    uint32_t val=chord_state,type=val&7u,inv=(val>>3)&3u,open=(val>>5)&1u;
    if(k==0u) type=panel_cycle(type,d,8u);
    else if(k==1u) inv=panel_cycle(inv,d,3u);
    else if(k==2u) open=(uint32_t)panel_clamp((int32_t)open+d,0,1);
    else return;
    uint32_t next=type|(inv<<3)|(open<<5);
    if(next!=val) { chord_state=next; preset_edited=1; }
}
static void arp_adjust(uint32_t k,int32_t d)
{
    if(k==0u) arp_mode=panel_cycle(arp_mode,d,4u);
    else if(k==1u) ADJ(arp_bpm,d,30,240);
    else if(k==2u) ADJ(arp_octaves,d,1,3);
    else ADJ(arp_gate,d*5,10,100);
    arp_config_changed();
}
static void panel_adjust(uint32_t k, int32_t d)
{
    if (!d) return;
    if (panel_page == 0) {
        uint32_t *r = panel_osc == 0 ? &osc1_range : panel_osc == 1 ? &osc2_range : &osc3_range;
        uint32_t *w = panel_osc == 0 ? &osc1_waveform : panel_osc == 1 ? &osc2_waveform : &osc3_waveform;
        if (k == 0) *r = panel_cycle(*r,d,panel_osc == 2 ? 6 : 5);
        if (k == 1) *w = panel_cycle(*w,d,5);
        if (k == 2 && panel_osc == 1) ADJ(osc2_detune_divisor,-d*16,80,640);
        if (k == 2 && panel_osc == 2) ADJ(osc3_detune_divisor,-d*16,80,640);
        if (k == 3 && panel_osc == 2) ADJ(osc3_keyboard,d,0,1);
    } else if (panel_page == 1) {
        if (k == 0) ADJ(osc1_level,d*5,0,100);
        if (k == 1) ADJ(osc2_level,d*5,0,100);
        if (k == 2) ADJ(osc3_level,d*5,0,100);
        if (k == 3) ADJ(noise_level,d*5,0,100);
    } else if (panel_page == 2) {
        if (k == 0) ADJ(filter_coeff,d*160,300,24000);
        if (k == 1) ADJ(filter_res,d*4096,0,114688);
        if (k == 2) ADJ(FILTER_CONTOUR_AMOUNT,d*400,0,23700);
        if (k == 3) ADJ(filter_tracking,d,0,3);
    } else if (panel_page == 3) {
        if (k < 2u) {
            uint32_t i = panel_env * 2u + k;
            env_pos[i] = (uint32_t)panel_clamp((int32_t)env_pos[i]+d,k==0?0:3,ENV_LAST);
            env_rate[i] = (190211u + env_ms[env_pos[i]]/2u) / env_ms[env_pos[i]];
        }
        if (panel_env) {
            if (k == 2) ADJ(FILTER_SUSTAIN_Q15,d*655,0,32767);
        } else {
            if (k == 2) ADJ(AMP_SUSTAIN_Q15,d*655,0,32767);
        }
    } else if (panel_page == 4) {
        if (k == 0) ADJ(glide_shift,d,0,7);
        if (k == 1) ADJ(decay_enabled,d,0,1);
        if (k == 2) {
            int32_t c;
            ADJ(master_cents,d*5,-100,100);
            c = master_cents;
            master_ratio = (uint32_t)(65536 + c*3785/100 + c*c*109/10000);
        }
        if (k == 3) ADJ(set.ch,d,0,16);
    } else {
        if (k == 0) ADJ(mod_wheel,d*4,0,127);
        if (k == 1) ADJ(osc3_keyboard,d,0,1);
        if (k == 2) osc3_range = panel_cycle(osc3_range,d,6);
        if (k == 3) ADJ(filter_mod,d,0,1);
    }
}
static void seq_adjust(uint32_t k, int32_t d)
{
    if (k==0) seq_cursor=panel_cycle(seq_cursor,d,SEQ_STEPS);
    if (k==1) { ADJ(seq_bpm,d,30,240); seq_fraction=0; }
    if (k==2) ADJ(seq_gate,d*5,10,100);
    if (k==3) ADJ(seq_input_vel,d,1,127);
    if(k>0u) seq_edited=1u;
}
static void lights_adjust(uint32_t k, int32_t d)
{
#if !BOARD_SMK37
    if (k==0) ADJ(lights_keys,d*10,0,100);
    if (k==1) ADJ(lights_buttons,d*10,0,100);
    if (k==2) ADJ(lights_key_idle,d,0,1);
    if (k==3) ADJ(lights_button_idle,d,0,1);
    nv_lights_apply();
    nv_lights_change();
#else
    (void)k; (void)d;
#endif
}
#undef ADJ
static void panel_number(char *s, uint32_t v)
{
    char rev[10]; uint32_t n=0,i;
    do { rev[n++]=(char)('0'+v%10u); v/=10u; } while(v);
    for(i=0;i<n;i++) s[i]=rev[n-1-i];
    s[n]=0;
}
/* LCD-only panel renderer. All geometry is integer; no DSP state is written.
 * A tile is 120 x 84, well inside the existing strip canvas. Cache each tile
 * so a knob turn does not resend an entire 240 x 240 screen over SPI. */
/* Warm, original vintage instrument finish for the FM-1 square LCD. */
#define P_BG       RGB(22,20,18)
#define P_PANEL    RGB(35,34,32)
#define P_EDGE     RGB(100,91,75)
#define P_CREAM    RGB(249,236,208)
#define P_MUTED    RGB(185,169,143)
#define P_COPPER   RGB(190,127,68)
#define P_ACTIVE   RGB(255,192,91)
#define P_SHADOW   RGB(9,8,7)
#define P_WOOD     RGB(92,49,23)

/* Thin walnut-toned rail, with restrained highlights and grain.
 * Procedural LCD geometry: no texture assets or framebuffer overhead. */
static void panel_trim(uint32_t y)
{
    uint32_t x;
    cv_rect(0,y,240,4,P_WOOD);
    cv_rect(0,y,240,1,RGB(156,90,43));
    cv_rect(0,y+3,240,1,RGB(57,30,15));
    for(x=5;x<236;x+=19u) {
        cv_line(x,y+1,x+9,y+1,RGB(128,72,35));
        cv_line(x+5,y+2,x+15,y+2,RGB(73,39,20));
    }
}

enum { PANEL_DIAL, PANEL_SWITCH, PANEL_FIXED };

static const int16_t panel_arc[41][2] = {
    {-181, 181}, {-201, 158}, {-218, 134}, {-232, 107}, {-243,  79},
    {-251,  50}, {-255,  20}, {-256, -10}, {-253, -40}, {-246, -69},
    {-237, -98}, {-223,-125}, {-207,-150}, {-188,-174}, {-166,-195},
    {-142,-213}, {-116,-228}, { -89,-240}, { -60,-249}, { -30,-254},
    {   0,-256}, {  30,-254}, {  60,-249}, {  89,-240}, { 116,-228},
    { 142,-213}, { 166,-195}, { 188,-174}, { 207,-150}, { 223,-125},
    { 237, -98}, { 246, -69}, { 253, -40}, { 256, -10}, { 255,  20},
    { 251,  50}, { 243,  79}, { 232, 107}, { 218, 134}, { 201, 158},
    { 181, 181}
};

static void panel_radial(uint32_t pos, int32_t inner, int32_t outer, uint16_t color)
{
    int32_t x = panel_arc[pos][0], y = panel_arc[pos][1];
    cv_line(60+x*inner/256,42+y*inner/256,
            60+x*outer/256,42+y*outer/256,color);
}

static void panel_dial(uint32_t value, uint32_t max)
{
    uint32_t i, pos = (value*40u + max/2u)/max;
    int32_t x,y;
    if (pos > 40u) pos = 40u;
    /* Ivory scale around a black fluted knob and brushed aluminium cap. */
    for (i=0;i<=40u;i+=4u)
        panel_radial(i,(i%20u)?24:22,26,i==0u||i==20u||i==40u?P_CREAM:P_MUTED);
    panel_radial(pos,24,28,P_ACTIVE);
    for(y=-20;y<=22;y++) {
        for(x=-20;x<=22;x++) {
            int32_t r=x*x+y*y;
            int32_t shadow=(x-2)*(x-2)+(y-2)*(y-2);
            if(shadow<=400) cv_pset(60+x,42+y,P_SHADOW);
            if(r<=400) {
                uint16_t c;
                if(r>360) c=x+y<0?RGB(116,112,103):RGB(18,17,15);
                else if(r>265) {
                    int32_t stripe=(x*x>y*y?y:x)+20;
                    c=(stripe%5<2)?RGB(59,57,52):RGB(25,24,22);
                } else if(r>155) c=x+y<0?RGB(68,67,63):RGB(37,36,32);
                else if(r>125) c=x+y<0?RGB(218,209,188):RGB(97,92,81);
                else if(r>0) c=RGB(153-y*3,149-y*3,137-y*3);
                else c=RGB(181,177,163);
                cv_pset(60+x,42+y,c);
            }
        }
    }
    /* Thick ivory pointer on the knob skirt; an amber index on the scale. */
    panel_radial(pos,11,19,P_CREAM);
    x=60+panel_arc[pos][0]*17/256; y=42+panel_arc[pos][1]*17/256;
    cv_rect(x-1,y-1,3,3,P_CREAM);
}

static void panel_switch(uint32_t enabled)
{
    int32_t x=enabled?61:39;
    cv_rect(35,30,50,24,P_SHADOW);
    cv_rect(36,31,48,22,P_EDGE);
    cv_rect(38,33,44,18,P_SHADOW);
    cv_rect(x+1,34,20,18,RGB(23,20,17));
    cv_rect(x,33,20,16,enabled?RGB(156,71,38):RGB(102,99,88));
    cv_rect(x,33,20,2,enabled?RGB(235,145,76):RGB(178,166,146));
    cv_rect(x,46,20,3,RGB(56,43,32));
    cv_rect(x+9,36,2,9,P_CREAM);
    /* A second visual cue, independent of colour. */
    cv_line(45,25,51,25,P_MUTED);
    cv_line(70,23,70,27,P_CREAM);
}

static void panel_center(int32_t y, const char *s, uint16_t c)
{
    cv_text((120-text_w(&FONT_S,s))/2,y,&FONT_S,s,c);
}

typedef struct {
    const char *label;
    char word[16];
    uint32_t value, max, kind;
    uint8_t valid;
} panel_tile_t;
static panel_tile_t panel_tiles[4];
static uint32_t panel_header_drawn=~0u, seq_header_drawn=~0u, seq_controls_drawn=~0u;
static uint32_t seq_drawn[SEQ_STEPS];
static uint32_t lights_header_drawn, lights_controls_drawn=~0u, lights_footer_drawn=~0u;
static uint32_t bank_drawn=~0u, arp_header_drawn=~0u, chord_header_drawn=~0u;
#if !BOARD_SMK37
static uint32_t midi_header_drawn=~0u;
#endif
static void panel_invalidate(void)
{
    uint32_t i;
    panel_header_drawn=seq_header_drawn=seq_controls_drawn=~0u;
    lights_header_drawn=0u;
    lights_controls_drawn=lights_footer_drawn=bank_drawn=arp_header_drawn=chord_header_drawn=~0u;
#if !BOARD_SMK37
    midi_header_drawn=~0u;
#endif
    for(i=0;i<4u;i++) panel_tiles[i].valid=0;
    for(i=0;i<SEQ_STEPS;i++) seq_drawn[i]=~0u;
}

static int panel_same(const char *a, const char *b)
{
    while(*a && *a==*b) { a++; b++; }
    return *a==*b;
}

static void panel_cell(uint32_t k, const char *label, uint32_t value,
                       uint32_t max, const char *word, uint32_t kind)
{
    uint32_t x=(k%2u)*120u, y=40u+(k/2u)*84u, i;
    char s[12];
    panel_tile_t *tile=&panel_tiles[k];
    if(!word) { panel_number(s,value); word=s; }
    if(tile->valid && tile->label==label && tile->value==value &&
       tile->max==max && tile->kind==kind && panel_same(tile->word,word))
        return;
    tile->label=label;
    tile->value=value;
    tile->max=max;
    tile->kind=kind;
    for(i=0;i<sizeof(tile->word)-1u && word[i];i++) tile->word[i]=word[i];
    tile->word[i]=0;
    tile->valid=1;

    cv_begin(120,84,P_BG);
    cv_rect(2,1,116,82,P_EDGE);
    cv_rect(3,2,114,80,P_PANEL);
    cv_rect(3,2,114,1,P_MUTED);
    cv_rect(3,80,114,1,P_SHADOW);
    panel_center(3,label,P_CREAM);
    if(kind==PANEL_DIAL && max) panel_dial(value,max);
    else if(kind==PANEL_SWITCH) panel_switch(value);
    else {
        cv_rect(45,37,30,11,P_SHADOW);
        cv_rect(53,41,14,2,P_MUTED);
    }
    cv_rect(10,67,100,14,P_SHADOW);
    panel_center(66,word,kind==PANEL_FIXED?P_MUTED:P_ACTIVE);
    cv_blit(x,y);
    lcd_sync();
}

static void panel_percent(uint32_t k, const char *label, uint32_t value, uint32_t max)
{
    char word[12]; uint32_t n=0;
    panel_number(word,(value*100u+max/2u)/max);
    while(word[n]) n++;
    word[n++]='%'; word[n]=0;
    panel_cell(k,label,value,max,word,PANEL_DIAL);
}

/* Full-scale linear ramp time, not the internal increment. */
static void panel_time(uint32_t k, const char *label, uint32_t pos, uint32_t minimum)
{
    char word[16]; uint32_t n=0;
    panel_number(word,env_ms[pos]);
    while(word[n]) n++;
    word[n++]='m'; word[n++]='s'; word[n]=0;
    panel_cell(k,label,pos-minimum,ENV_LAST-minimum,word,PANEL_DIAL);
}

/* Original MiniD wordmark drawn in the existing small strip canvas.
 * The normal control loop continues underneath the brief boot screen. */
static void panel_splash(void)
{
    static const uint8_t letters[5][7] = {
        {17,27,21,21,17,17,17}, /* M */
        {4,0,12,4,4,4,14},      /* i */
        {0,0,22,25,17,17,17},   /* n */
        {4,0,12,4,4,4,14},    /* i */
        {30,17,17,17,17,17,30}  /* D */
    };
    uint32_t i,r,c;
    const char *sub="THREE OSCILLATOR SYNTH";
    lcd_fill(0,0,240,240,P_BG);
    cv_begin(240,4,P_BG); panel_trim(0); cv_blit(0,0);
    cv_begin(240,64,P_BG);
    for(i=0;i<5u;i++)
        for(r=0;r<7u;r++)
            for(c=0;c<5u;c++)
                if(letters[i][r] & (16u>>c))
                    cv_rect(33+i*36+c*6,4+r*6,6,6,P_ACTIVE);
    cv_rect(24,52,192,2,P_COPPER);
    cv_rect(24,57,192,1,P_EDGE);
    cv_blit(0,72);
    cv_begin(240,16,P_BG);
    cv_text((240-text_w(&FONT_S,sub))/2,0,&FONT_S,sub,P_CREAM);
    cv_blit(0,144);
    cv_begin(240,4,P_BG); panel_trim(0); cv_blit(0,236);
    lcd_sync();
}

static void panel_header(void)
{
    static const char *const titles[]={"OSCILLATORS","MIXER","FILTER","CONTOURS","PERFORMANCE","MODULATION"};
    static const char *const osc[]={"ALG: OSC 1","ALG: OSC 2","ALG: OSC 3"};
    static const char *const noise[]={"ALG: OFF","ALG: WHITE","ALG: PINK"};
    static const char *const contour[]={"ENV: AMP","ENV: FILTER"};
    static const char *const shortcuts[]={"HOME","EDIT","FX","ENV","SEL","LFO"};
    uint32_t sub=panel_page==0?panel_osc:panel_page==1?noise_mode:panel_page==3?panel_env:0;
    uint32_t state=(panel_page<<4)|sub|(preset_index<<8)|(preset_edited<<16)|(settings_error<<17)|(panic_notice<<18);
    char page[]="1/6", name[24]="MiniD 00 ";
    uint32_t n=9u;
    const char *p=preset_index<MINID_PRESET_COUNT?minid_presets[preset_index].name:"USER SOUND";
    const char *context=panel_page==0?osc[sub]:panel_page==1?noise[sub]:panel_page==3?contour[sub]:panel_page==4?"SEL: CHORD":"";
    uint32_t i;
    if(panic_notice) context="ALL SOUND OFF";
    else if(settings_error) context="SETTINGS ERROR";
    if(state==panel_header_drawn) return;
    panel_header_drawn=state;
    page[0]=(char)('1'+panel_page);
    if(preset_index<MINID_PRESET_COUNT) {
        name[6]=(char)('0'+(preset_index+1u)/10u);
        name[7]=(char)('0'+(preset_index+1u)%10u);
    } else {
        uint32_t user=preset_index-MINID_PRESET_COUNT+1u;
        name[6]='U'; name[7]=(char)('0'+user/10u);
        name[8]=(char)('0'+user%10u); name[9]=' '; n=10u;
    }
    while(*p && n<sizeof(name)-2u) name[n++]=*p++;
    if(preset_edited) name[n++]='*';
    name[n]=0;

    cv_begin(240,40,P_BG);
    panel_trim(0);
    cv_text(8,4,&FONT_S,"MiniD",P_ACTIVE);
    cv_text(48,4,&FONT_S,name+5,P_CREAM);
    cv_text(232-text_w(&FONT_S,page),4,&FONT_S,page,P_MUTED);
    cv_text(8,21,&FONT_S,titles[panel_page],P_ACTIVE);
    cv_text(232-text_w(&FONT_S,context),21,&FONT_S,context,P_CREAM);
    cv_rect(0,39,240,1,P_EDGE);
    cv_blit(0,0);

    cv_begin(240,32,P_BG);
    cv_rect(0,0,240,1,P_EDGE);
    /* Button names act as a persistent legend for the six hardware pages. */
    for(i=0;i<6u;i++) {
        uint16_t color=i==panel_page?P_ACTIVE:P_MUTED;
        cv_rect(8+i*38,5,34,3,i==panel_page?P_ACTIVE:P_EDGE);
        cv_text(8+i*38+(34-text_w(&FONT_S,shortcuts[i]))/2,12,
                &FONT_S,shortcuts[i],color);
    }
    panel_trim(28);
    cv_blit(0,208);
    lcd_sync();
}

static void panel_draw(void)
{
    static const char *const ranges[]={"32'","16'","8'","4'","2'","LOW"};
    static const char *const waves[]={"TRI","SAW","SQR","P25","P10"};
    panel_header();
    if(panel_page==0) {
        uint32_t r=panel_osc==0?osc1_range:panel_osc==1?osc2_range:osc3_range;
        uint32_t w=panel_osc==0?osc1_waveform:panel_osc==1?osc2_waveform:osc3_waveform;
        panel_cell(0,"1 RANGE",r,panel_osc==2?5:4,ranges[r],PANEL_DIAL);
        panel_cell(1,"2 WAVE",w,4,waves[w],PANEL_DIAL);
        if(panel_osc) {
            uint32_t v=10000u/(panel_osc==1?osc2_detune_divisor:osc3_detune_divisor);
            char tune[]="+0.00%";
            tune[1]=(char)('0'+v/100u);
            tune[3]=(char)('0'+(v/10u)%10u);
            tune[4]=(char)('0'+v%10u);
            panel_cell(2,"3 TUNE",v-15u,110u,tune,PANEL_DIAL);
        } else panel_cell(2,"3 TUNE",0,0,"REF",PANEL_FIXED);
        panel_cell(3,"4 KEY TRACK",panel_osc==2?osc3_keyboard:0,1,
                   panel_osc==2?(osc3_keyboard?"ON":"OFF"):"N/A",
                   panel_osc==2?PANEL_SWITCH:PANEL_FIXED);
    } else if(panel_page==1) {
        panel_percent(0,"1 OSC 1",osc1_level,100);
        panel_percent(1,"2 OSC 2",osc2_level,100);
        panel_percent(2,"3 OSC 3",osc3_level,100);
        panel_percent(3,"4 NOISE",noise_level,100);
    } else if(panel_page==2) {
        char emphasis[]="0.0";
        uint32_t v=(filter_res*100u+57344u)/114688u;
        if(v==100u) {
            panel_cell(1,"2 EMPHASIS",filter_res,114688u,"10.0",PANEL_DIAL);
        } else {
            emphasis[0]=(char)('0'+v/10u);
            emphasis[2]=(char)('0'+v%10u);
            panel_cell(1,"2 EMPHASIS",filter_res,114688u,emphasis,PANEL_DIAL);
        }
        {
            char cutoff[12]; panel_number(cutoff,filter_coeff);
            panel_cell(0,"1 CUTOFF",filter_coeff-300u,23700u,cutoff,PANEL_DIAL);
        }
        panel_percent(2,"3 CONTOUR",FILTER_CONTOUR_AMOUNT,23700u);
        panel_cell(3,"4 KEY TRACK",filter_tracking,3,
                   filter_tracking==0?"OFF":filter_tracking==1?"1/3":filter_tracking==2?"2/3":"FULL",PANEL_DIAL);
    } else if(panel_page==3) {
        panel_time(0,"1 ATTACK",env_pos[panel_env*2u],0);
        panel_time(1,"2 DECAY",env_pos[panel_env*2u+1u],3);
        panel_percent(2,"3 SUSTAIN",panel_env?FILTER_SUSTAIN_Q15:AMP_SUSTAIN_Q15,32767u);
        /* Release has no independent adjustment in this firmware. */
        panel_cell(3,"RELEASE",0,0,decay_enabled?"DECAY LINK":"FAST",PANEL_FIXED);
    } else if(panel_page==4) {
        char tune[12]; int32_t c=master_cents;
        panel_cell(0,"1 GLIDE",glide_shift,7,glide_shift?0:"OFF",PANEL_DIAL);
        panel_cell(1,"2 DECAY",decay_enabled,1,decay_enabled?"ON":"OFF",PANEL_SWITCH);
        tune[0]=c<0?'-':'+';
        panel_number(tune+1,(uint32_t)(c<0?-c:c));
        panel_cell(2,"3 TUNE CENTS",(uint32_t)(c+100),200,tune,PANEL_DIAL);
        panel_cell(3,"4 MIDI CH",set.ch,16,set.ch?0:"OMNI",PANEL_DIAL);
    } else {
        panel_percent(0,"1 MOD WHEEL",mod_wheel,127);
        panel_cell(1,"2 OSC3 KEYS",osc3_keyboard,1,osc3_keyboard?"ON":"OFF",PANEL_SWITCH);
        panel_cell(2,"3 OSC3 RANGE",osc3_range,5,ranges[osc3_range],PANEL_DIAL);
        panel_cell(3,"4 FILTER MOD",filter_mod,1,filter_mod?"ON":"OFF",PANEL_SWITCH);
    }
}

#include "minid_views.h"

static void app_main(void)
{
    uint32_t prev = 0, k, t_change = 0, dirty = 0, lit_drawn = ~0u, note_drawn = ~0u, status_drawn = ~0u;
    uint32_t midi_drawn = ~0u;
uint32_t waveform1_drawn = ~0u, waveform2_drawn = ~0u, waveform3_drawn = ~0u;
uint32_t range1_drawn = ~0u, range2_drawn = ~0u, range3_drawn = ~0u;
uint32_t tuning_drawn = ~0u;
uint32_t decay_drawn = ~0u;
    uint32_t glide_drawn = ~0u;
#ifdef MINID_LEGACY_PANEL
    uint32_t panel_mode = 0;
#else
    uint32_t panel_mode = 1;
    extended_panel = 1;
#endif
    uint32_t panel_dirty = 1, panel_wheel_drawn = ~0u;
    uint32_t splash=panel_mode, splash_start=0;
#if BOARD_SMK37
    static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};   /* white key -> key */
    smk_pw_t wheel = {0};
    smk_pad_events = 1;                         /* the pads as events (smk_pad_take): they play here, lit while they sound */
#endif
    if (settings_load(&set, sizeof set) || (int8_t)set.oct < -2 || (int8_t)set.oct > 2 || set.ch > 16u)
        set.oct = 0, set.ch = 0;

    if(panel_mode) nv_boot();
    panel_invalidate();
    lcd_fill(0, 0, 240, 240, C_BLACK);
    if (splash) { panel_splash(); splash_start=fm1_ms; panel_dirty=0; }
    else draw_text_box(0, 18, 240, &FONT_L, APP_NAME, C_ACC, 1);

    for (;;) {
        uint32_t keys, down, up, rel, b, lit = 0, out_ch = set.ch ? set.ch - 1u : 0u, st;
        int32_t oct = (int8_t)set.oct, e;
        uint32_t base = (uint32_t)((int32_t)KEY0 + 12 * oct);
        platform_poll();

        keys = fm1_in.notes;                    /* bit k: key k (0 = F3 .. 26 = G5) */
        down = keys & ~prev;
        up = prev & ~keys;
        prev = keys;
        for (k = 0; k < 27u; k++) {                 /* (a key stops the note it started: the octave may change meanwhile) */
#if BOARD_SMK37
            uint32_t vel = fm1_in.key_vel[SMK_KEY_F3 + k];   /* the SMK's keys feel the velocity */
#else
            uint32_t vel = 100;
#endif
            if (down >> k & 1u) local_note_on(&local_keys[k],base+k,vel,BOARD_SMK37?vel:seq_input_vel,out_ch);
            if (up >> k & 1u) local_note_off(&local_keys[k]);
        }
#if BOARD_SMK37
        while ((e = smk_extkey_take()) >= 0) {  /* the keys left and right of the FM-1's 27: key << 8 | velocity */
            uint32_t key = (uint32_t)e >> 8, vel = (uint32_t)e & 0x7Fu;
            if (key >= FM1_NKEY) continue;
            if (vel) local_note_on(&ext_keys[key],base+key-SMK_KEY_F3,vel,vel,out_ch);
            else local_note_off(&ext_keys[key]);
        }
        while ((e = smk_pad_take()) >= 0) {     /* a pad: hardware pad << 8 | velocity (0 = let go) */
            uint32_t pad = ((uint32_t)e >> 8) & 15u, vel = (uint32_t)e & 0x7Fu;
            uint32_t w = pad < 8u ? pad + 8u : pad - 8u;   /* bottom row = white keys 1-8, top row 9-16 */
            if (vel) local_note_on(&pad_keys[pad],base+WHITE[w],vel,vel,out_ch);
            else local_note_off(&pad_keys[pad]);
        }
        {
            int32_t bd = smk_pw_bend(&wheel, fm1_in.wheel[0], fm1_ms);   /* 1/4096 semitone */
            bend_q16 = (uint32_t)(65536 + (bd * 3785 >> 12) + (((bd * bd) >> 12) * 109 >> 12));   /* ~2^(s/12) */
        }
#endif

        b = fm1_input_edges(&rel);              /* buttons pressed since the last call (bit = button id) */
        if(panel_mode && (b&(1u<<BTN_PLAY)) &&
           ((fm1_in.buttons|b)&(1u<<BTN_HOME))) {
            midi_in(); midi_panic();
            b&=~(1u<<BTN_PLAY); /* never start a sequence after panic */
            panel_view=VIEW_SYNTH; panel_page=0; bank_pending=0;
            panel_invalidate(); panel_dirty=1;
        }
        if(panic_notice && fm1_ms-panic_ms>=1000u) { panic_notice=0; panel_dirty=1; }
        if (b & (1u << BTN_HOME)) {
            if (!panel_mode) lcd_fill(0,0,240,240,C_BLACK);
            bank_pending=0;
            panel_mode=1; extended_panel=1; panel_page=0; panel_view=VIEW_SYNTH;
            seq_record=0; panel_invalidate(); panel_dirty=1;
        }
        if ((e = fm1_enc_take(ENC_SELECT)) != 0) {
            if (!panel_mode) lcd_fill(0,0,240,240,C_BLACK);
            panel_mode=1; extended_panel=1;
            if (panel_view!=VIEW_SYNTH) { bank_pending=0; panel_view=VIEW_SYNTH; seq_record=0; panel_invalidate(); }
            else panel_page=panel_cycle(panel_page,e,6);
            panel_dirty=1;
        }
        if (panel_mode && (b & ((1u << BTN_SEQ) | (1u << BTN_GLO) | (1u << BTN_ARP)))) {
            uint32_t view=(b & (1u << BTN_SEQ))?VIEW_SEQ:(b & (1u << BTN_ARP))?VIEW_ARP:VIEW_LIGHTS;
            bank_pending=0;
            panel_view=panel_view==view?VIEW_SYNTH:view;
            seq_record=0; panel_invalidate(); panel_dirty=1;
        }
        /* Direct hardware page shortcuts. On SEQ, FX is a rest, EDIT
         * is its clear modifier, and SEL recalls patterns. SEL toggles
         * latch on the ARP page. Bank dialogs handle their own buttons. */
        if (panel_mode && panel_view!=VIEW_BANK) {
            uint32_t dest=6u;
            if (b & (1u<<BTN_ENV)) {
                panel_env=(panel_view==VIEW_SYNTH && panel_page==3u)?(panel_env^1u):0u;
                dest=3u;
            } else if (b & (1u<<BTN_LFO)) dest=5u;
            else if (panel_view!=VIEW_SEQ) {
                if (b & (1u<<BTN_FX)) dest=2u;
                else if (b & (1u<<BTN_EDIT)) dest=1u;
                else if (b & (1u<<BTN_SEL)) {
                    if(panel_view==VIEW_ARP) arp_latch_toggle();
#if !BOARD_SMK37
                    else if(panel_view==VIEW_LIGHTS) {
                        panel_view=VIEW_MIDI; midi_role_pending=minid_usb_mode();
                        panel_invalidate(); panel_dirty=1;
                    }
#endif
                    else if(panel_view==VIEW_SYNTH && panel_page==4u) {
                        panel_view=VIEW_CHORD; panel_invalidate(); panel_dirty=1;
                    } else dest=4u;
                }
            }
            if(dest<6u) {
                bank_pending=0; seq_record=0;
                if(panel_view!=VIEW_SYNTH) panel_invalidate();
                panel_view=VIEW_SYNTH; panel_page=dest; panel_dirty=1;
            }
        }
        if (panel_mode) {
            if (panel_view==VIEW_BANK) {
                if (bank_mode==BANK_SOUND_SAVE && b==(1u<<BTN_SEL)) bank_delete_action();
                else if ((bank_mode==BANK_PATTERN_LOAD && (b&(1u<<BTN_SEL))) ||
                    (bank_mode!=BANK_PATTERN_LOAD && (b&(1u<<BTN_SAVE)))) bank_action();
            } else if (panel_view==VIEW_SEQ && (b&(1u<<BTN_SEL))) {
                bank_open(BANK_PATTERN_LOAD); panel_view=VIEW_BANK; panel_invalidate(); panel_dirty=1;
            } else if (b&(1u<<BTN_SAVE)) {
                #if !BOARD_SMK37
                if(panel_view==VIEW_MIDI) {
                    if(settings_error && midi_role_pending==minid_usb_mode()) {
                        dirty=1; t_change=fm1_ms-2001u;
                    } else minid_usb_set(midi_role_pending);
                }
                else
#endif
                if(panel_view==VIEW_LIGHTS) {
                    lights_error=0; lights_force=1;
                    if(!lights_dirty) { lights_saved=1; lights_force=0; }
                } else {
                    bank_open(panel_view==VIEW_SEQ?BANK_PATTERN_SAVE:BANK_SOUND_SAVE);
                    panel_view=VIEW_BANK; panel_invalidate(); panel_dirty=1;
                }
            }
            if (panel_view!=VIEW_BANK && (b & (1u << BTN_PLAY))) {
                if(panel_view==VIEW_ARP) {
                    if(arp_enabled) arp_disable(); else arp_start();
                } else if(panel_view==VIEW_SEQ) {
                    if(seq_running) seq_stop(); else { arp_disable(); seq_start(); }
                } else if(arp_enabled) arp_disable();
                else if(seq_running) seq_stop(); else seq_start();
            }
            /* REC is a direct entry to step recording, from a sound,
             * lights or arp page as well as the sequencer itself. */
            if (panel_view!=VIEW_BANK && panel_view!=VIEW_SEQ && (b & (1u<<BTN_REC))) {
                panel_view=VIEW_SEQ; seq_record=0; panel_invalidate(); panel_dirty=1;
            }
            if (panel_view==VIEW_SEQ) {
                if (b & (1u << BTN_REC)) {
                    if (seq_record) seq_record=0;
                    else { arp_disable(); seq_stop(); seq_record=1; }
                }
                if (b & (1u << BTN_FX)) {
                    if (fm1_in.buttons & (1u << BTN_EDIT)) seq_clear();
                    else seq_rest();
                }
            }
        }
        if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0 && panel_mode) {
            if (panel_view==VIEW_SYNTH) {
                if (panel_page == 0) panel_osc = panel_cycle(panel_osc,e,3);
                if (panel_page == 3) panel_env = panel_cycle(panel_env,e,2);
                if (panel_page == 1) { noise_mode=panel_cycle(noise_mode,e,3); preset_edited=1; }
            } else if (panel_view==VIEW_ARP) {
                arp_div=panel_cycle(arp_div,e,4u); arp_config_changed();
            } else if (panel_view==VIEW_SEQ) {
                int32_t note=seq_pattern[seq_cursor]?(int32_t)seq_pattern[seq_cursor]-1:60;
                seq_pattern[seq_cursor]=(uint8_t)(panel_clamp(note+e,0,127)+1);
                if (!seq_vel[seq_cursor]) seq_vel[seq_cursor]=(uint8_t)seq_input_vel;
                seq_edited=1u;
            }
            panel_dirty=1;
        }
        if (b & (1u << BTN_OCT_DOWN) && oct > -2) { set.oct = (uint8_t)(oct - 1); dirty = 1; t_change = fm1_ms; }
        if (b & (1u << BTN_OCT_UP) && oct < 2) { set.oct = (uint8_t)(oct + 1); dirty = 1; t_change = fm1_ms; }
        if ((e = fm1_enc_take(ENC_PRESETS)) != 0) {
            if (panel_mode) {
                if(panel_view==VIEW_BANK) bank_turn(e);
                else {
                    nv_recall_turn(e);
#ifdef DINGHY_HOST
                    if(getenv("MINID_HOST_PRESET"))
                        printf("PRESET GLOBALS ch=%u oct=%d keys=%u buttons=%u arp=%u seq=%u latch=%u\n",
                               (unsigned)set.ch,(int)(int8_t)set.oct,(unsigned)lights_keys,(unsigned)lights_buttons,
                               (unsigned)arp_enabled,(unsigned)seq_running,(unsigned)arp_latch);
#endif
                }
            }
            else { set.ch=panel_clamp((int32_t)set.ch+e,0,16); dirty=1; t_change=fm1_ms; }
            panel_dirty=1;
        }
        if (panel_mode) {
            for (k=0;k<4;k++) if ((e=fm1_enc_take(ENC_KNOB1+k)) != 0) {
                uint8_t old_ch=set.ch;
                if (panel_view==VIEW_BANK) { if(k==0u) bank_turn(e); }
                else if (panel_view==VIEW_SEQ) seq_adjust(k,e);
                else if (panel_view==VIEW_LIGHTS) lights_adjust(k,e);
                else if (panel_view==VIEW_ARP) arp_adjust(k,e);
                else if (panel_view==VIEW_CHORD) chord_adjust(k,e);
#if !BOARD_SMK37
                else if (panel_view==VIEW_MIDI) {
                    if(k==0u) midi_role_pending=(uint32_t)panel_clamp((int32_t)midi_role_pending+e,0,1);
                    else if(k==2u) set.ch=(uint8_t)panel_clamp((int32_t)set.ch+e,0,16);
                }
#endif
                else {
                    panel_adjust(k,e);
                    if (!(panel_page==4 && k>=2u)) preset_edited=1;
                }
                panel_dirty=1;
                if(old_ch!=set.ch) { dirty=1; t_change=fm1_ms; }
            }
        } else {
/* EDIT + LFO toggles OSC 3 keyboard control. */
if ((b & (1u << BTN_LFO)) &&
    (fm1_in.buttons & (1u << BTN_EDIT))) {
    osc3_keyboard ^= 1u;
}

/* EDIT + ENV + SEL toggles the Model D decay switch. */
if ((b & (1u << BTN_SEL)) &&
    (fm1_in.buttons & (1u << BTN_EDIT)) &&
    (fm1_in.buttons & (1u << BTN_ENV))) {
    decay_enabled ^= 1u;
}

/* EDIT + PLAY/REC/FX selects oscillator range.
 * Otherwise, cycle the corresponding waveform.
 */
{
    uint32_t edit_held =
        (fm1_in.buttons & (1u << BTN_EDIT)) != 0u;

    if (b & (1u << BTN_PLAY)) {
        if (edit_held)
            osc1_range = (osc1_range + 1u) % 5u;
        else
            osc1_waveform = (osc1_waveform + 1u) % 5u;
    }

    if (b & (1u << BTN_REC)) {
        if (edit_held)
            osc2_range = (osc2_range + 1u) % 5u;
        else
            osc2_waveform = (osc2_waveform + 1u) % 5u;
    }

    if (b & (1u << BTN_FX)) {
        if (edit_held)
            osc3_range = (osc3_range + 1u) % 6u;
        else
            osc3_waveform = (osc3_waveform + 1u) % 5u;
    }
}
/* FM-1 Knob 1: filter cutoff.
 * EDIT: OSC 3 tuning.
 * ENV: amplifier attack.
 * EDIT + ENV: filter attack.
 * GLO: glide speed (0 = OFF, 7 = slowest).
 */
{
    int32_t movement = fm1_enc_take(ENC_KNOB1);
    uint32_t edit_held =
        (fm1_in.buttons & (1u << BTN_EDIT)) != 0u;
uint32_t env_held =
    (fm1_in.buttons & (1u << BTN_ENV)) != 0u;
    if (movement != 0) {
    if ((fm1_in.buttons & (1u << BTN_GLO)) &&
        !env_held && !edit_held) {
        int32_t value = (int32_t)glide_shift + movement;
        if (value < 0) value = 0;
        if (value > 7) value = 7;
        glide_shift = (uint32_t)value;
    } else if (env_held && edit_held) {
        int32_t value = FILTER_ATTACK_STEP - movement;
        if (value < 1) value = 1;
        if (value > 256) value = 256;
        FILTER_ATTACK_STEP = value;
    } else if (env_held) {
        int32_t value = AMP_ATTACK_STEP - movement;
        if (value < 1) value = 1;
        if (value > 256) value = 256;
        AMP_ATTACK_STEP = value;
    } else if (edit_held) {
            int32_t value = (int32_t)osc3_detune_divisor - movement * 16;
            if (value < 80) value = 80;
            if (value > 640) value = 640;
            osc3_detune_divisor = (uint32_t)value;
tuning_display_osc = 3u;
        } else {
            int32_t value = (int32_t)filter_coeff + movement * 160;
            if (value < 300) value = 300;
            if (value > 24000) value = 24000;
            filter_coeff = (uint32_t)value;
        }
    }
}

/* FM-1 Knob 2: filter resonance / EDIT: OSC 2 tuning / ENV: amplifier decay */
{
    int32_t movement = fm1_enc_take(ENC_KNOB2);
    uint32_t edit_held =
        (fm1_in.buttons & (1u << BTN_EDIT)) != 0u;
uint32_t env_held =
    (fm1_in.buttons & (1u << BTN_ENV)) != 0u;
    if (movement != 0) {
    if (env_held && edit_held) {
        int32_t value = FILTER_DECAY_STEP - movement;
        if (value < 1) value = 1;
        if (value > 256) value = 256;
        FILTER_DECAY_STEP = value;
    } else if (env_held) {
        int32_t value = AMP_DECAY_STEP - movement;
        if (value < 1) value = 1;
        if (value > 256) value = 256;
        AMP_DECAY_STEP = value;
    } else if (edit_held) {
            int32_t value = (int32_t)osc2_detune_divisor - movement * 16;

            if (value < 80) value = 80;
            if (value > 640) value = 640;
            osc2_detune_divisor = (uint32_t)value;
tuning_display_osc = 2u;
        } else {
            int32_t value =
                (int32_t)filter_res + movement * 512;

            if (value < 0) value = 0;
            if (value > 16000) value = 16000;

                                    filter_res = (uint32_t)value;
        }
    }
}
/* FM-1 Knob 3: OSC 1 mixer / EDIT: OSC 3 mixer / ENV: amplifier sustain */
{
    int32_t movement = fm1_enc_take(ENC_KNOB3);
    uint32_t edit_held =
        (fm1_in.buttons & (1u << BTN_EDIT)) != 0u;
    uint32_t env_held =
        (fm1_in.buttons & (1u << BTN_ENV)) != 0u;
    if (movement != 0) {
        if (env_held && edit_held) {
            int32_t value = FILTER_SUSTAIN_Q15 + movement * 655;
            if (value < 0) value = 0;
            if (value > 32767) value = 32767;
            FILTER_SUSTAIN_Q15 = value;
        } else if (env_held) {
            int32_t value = AMP_SUSTAIN_Q15 + movement * 655;
            if (value < 0) value = 0;
            if (value > 32767) value = 32767;
            AMP_SUSTAIN_Q15 = value;
        } else {
            int32_t value = (int32_t)(edit_held ? osc3_level : osc1_level) + movement * 5;
            if (value < 0) value = 0;
            if (value > 100) value = 100;
            if (edit_held)
                osc3_level = (uint32_t)value;
            else
                osc1_level = (uint32_t)value;
        }
    }
}
/* FM-1 Knob 4: OSC 2 mixer / ENV: amplifier release */
{
    int32_t movement = fm1_enc_take(ENC_KNOB4);
    uint32_t env_held =
        (fm1_in.buttons & (1u << BTN_ENV)) != 0u;

    if (movement != 0) {
        if (env_held &&
            (fm1_in.buttons & (1u << BTN_EDIT))) {
            int32_t value = FILTER_CONTOUR_AMOUNT + movement * 400;
            if (value < 0) value = 0;
            if (value > 23700) value = 23700;
            FILTER_CONTOUR_AMOUNT = value;
        } else if (env_held) {
            int32_t value = AMP_RELEASE_STEP_Q8 - movement * 16;
            if (value < 1) value = 1;
            if (value > 65536) value = 65536;
            AMP_RELEASE_STEP_Q8 = value;
        } else {
            int32_t value = (int32_t)osc2_level + movement * 5;
            if (value < 0) value = 0;
            if (value > 100) value = 100;
            osc2_level = (uint32_t)value;
        }
    }
}

        } /* legacy controls */

midi_in();
        seq_tick(); arp_tick();
        if (clk_bpm && fm1_ms - clk_t0 > 2000u) clk_bpm = 0, clk_run = 0;   /* the clock has stopped coming */

        oct = (int8_t)set.oct;
        base = (uint32_t)((int32_t)KEY0 + 12 * oct);
        for (k = 0; k < NV; k++)                /* what sounds, on the keys of this octave */
            if (voice[k].gate && voice[k].note >= base && voice[k].note < base + 27u)
                lit |= 1u << (voice[k].note - base);
        for (k = 0; k < 27u; k++)
            fm1_led_key(KEY_LED(k), lit >> k & 1u);
        fm1_led_key(BTN_OCT_DOWN, oct < 0);
        fm1_led_key(BTN_OCT_UP, oct > 0);
        fm1_led_key(BTN_PLAY, arp_enabled || seq_running || clk_run || (clk_bpm && fm1_ms - clk_beat_ms < 80u));   /* lit: running; a blink a beat */
        if (panel_mode) {
            fm1_led_key(BTN_SEQ,panel_view==VIEW_SEQ);
            fm1_led_key(BTN_ARP,arp_enabled || panel_view==VIEW_ARP);
            fm1_led_key(BTN_GLO,panel_view==VIEW_LIGHTS || panel_view==VIEW_MIDI);
            fm1_led_key(BTN_REC,seq_record);
            fm1_led_key(BTN_SAVE,(panel_view==VIEW_BANK && bank_mode!=BANK_PATTERN_LOAD &&
                                 bank_status!=BANK_DELETE_CONFIRM && bank_status!=BANK_DELETED)
#if !BOARD_SMK37
                        || (panel_view==VIEW_MIDI && midi_role_pending!=minid_usb_mode())
#endif
                        );
            /* Match the physical selection LEDs to the on-screen legend. */
            fm1_led_key(BTN_HOME,panel_view==VIEW_SYNTH && panel_page==0u);
            fm1_led_key(BTN_EDIT,(panel_view==VIEW_SYNTH && panel_page==1u) ||
                        (panel_view==VIEW_SEQ && (fm1_in.buttons & (1u<<BTN_EDIT))));
            fm1_led_key(BTN_FX,panel_view==VIEW_SYNTH && panel_page==2u);
            fm1_led_key(BTN_ENV,panel_view==VIEW_SYNTH && panel_page==3u);
            fm1_led_key(BTN_SEL,(panel_view==VIEW_SYNTH && panel_page==4u) ||
                        (panel_view==VIEW_BANK && (bank_mode==BANK_PATTERN_LOAD ||
                         (bank_mode==BANK_SOUND_SAVE && !bank_pending && nv_has_sound(bank_slot)))) ||
                        (panel_view==VIEW_ARP && arp_latch) || panel_view==VIEW_CHORD);
            fm1_led_key(BTN_LFO,panel_view==VIEW_SYNTH && panel_page==5u);
#ifdef DINGHY_HOST
            if(b && getenv("MINID_HOST_BUTTONS")) {
                printf("BUTTONS %u edges=%u view=%u page=%u env=%u rec=%u cursor=%u bank=%u arp=%u seq=%u leds=%u cutoff=%u attack=%u f_attack=%u mod=%u osc1=%u glide=%u\n",
                       (unsigned)fm1_ms,(unsigned)b,(unsigned)panel_view,(unsigned)panel_page,
                       (unsigned)panel_env,(unsigned)seq_record,(unsigned)seq_cursor,
                       (unsigned)bank_mode,(unsigned)arp_enabled,(unsigned)seq_running,
                       (unsigned)(host_leds & 0x3FFFu),(unsigned)filter_coeff,
                       (unsigned)env_pos[0],(unsigned)env_pos[2],(unsigned)filter_mod,
                       (unsigned)osc1_level,(unsigned)glide_shift);
            }
#endif
        }
#if BOARD_SMK37
        for (k = 0; k < 16u; k++) {             /* a pad glows lilac while its key sounds */
            uint32_t w = k < 8u ? k + 8u : k - 8u, on = lit >> WHITE[w] & 1u;
            padled_set(k, on ? 90 : 4, on ? 60 : 2, on ? 128 : 8);
        }
        padled_flush();                         /* (sends only what changed) */
#endif

        /* Do not delay playback, MIDI, USB or controls for the logo.
         * Dismiss it immediately on playing, button/encoder changes or errors. */
        if (splash && (fm1_ms-splash_start>=600u || keys || held_count || b ||
                       panel_dirty || preset_edited || settings_error)) {
            splash=0; panel_dirty=1;
        }
        idle_ok = 1;                            /* the drawing below may read MIDI meanwhile (LCD_IDLE) */
        if (splash) { /* keep the logo only while idle */ }
        else if (panel_mode) {
            if (panel_view==VIEW_SEQ) seq_draw();
            else if (panel_view==VIEW_BANK) bank_draw();
            else if (panel_view==VIEW_ARP) arp_draw();
            else if (panel_view==VIEW_CHORD) chord_draw();
#if !BOARD_SMK37
            else if (panel_view==VIEW_MIDI) midi_draw_settings();
#endif
            else if (panel_view==VIEW_LIGHTS) {
                lights_draw(); panel_dirty=0;
            } else {
                if ((panel_page==5 && panel_wheel_drawn!=mod_wheel) ||
                    ((panel_header_drawn>>16)&1u)!=preset_edited) panel_dirty=1;
                if (panel_dirty) { panel_wheel_drawn=mod_wheel; panel_dirty=0; panel_draw(); }
            }
        } else {
        if (lit != lit_drawn) { lit_drawn = lit; draw_keys(lit); }   /* redraw only what changed */
        if (last_note != note_drawn) { note_drawn = last_note; draw_note(); }
if (osc1_waveform != waveform1_drawn ||
    osc2_waveform != waveform2_drawn ||
    osc3_waveform != waveform3_drawn ||
    osc1_range != range1_drawn ||
    osc2_range != range2_drawn ||
    osc3_range != range3_drawn) {

    waveform1_drawn = osc1_waveform;
    waveform2_drawn = osc2_waveform;
    waveform3_drawn = osc3_waveform;

    range1_drawn = osc1_range;
    range2_drawn = osc2_range;
    range3_drawn = osc3_range;

    draw_waveform();
}
{
    uint32_t selected_tuning =
        tuning_display_osc == 3u ? osc3_detune_divisor : osc2_detune_divisor;
    uint32_t display_state = selected_tuning | (tuning_display_osc << 16);

    if (display_state != tuning_drawn) {
        tuning_drawn = display_state;
        draw_osc2_tuning();
    }
}

if (decay_enabled != decay_drawn) {
    decay_drawn = decay_enabled;
    draw_decay();
}
if (glide_shift != glide_drawn) {
    glide_drawn = glide_shift;
    draw_glide();
}
        if ((st = (uint32_t)(oct + 2) | (uint32_t)set.ch << 4) != status_drawn) { status_drawn = st; draw_status(oct, set.ch); }
        if ((st = midi_src | clk_bpm << 2 | clk_run << 12) != midi_drawn) { midi_drawn = st; draw_midi(midi_src, clk_bpm, clk_run); }
        } /* legacy display */
        idle_ok = 0;
        if(panel_mode) nv_poll();

        if (dirty && !seq_running && !arp_enabled && quiet() && fm1_ms - t_change > 2000u) {   /* 2 s after the change, when silent (an erase stalls the sound) */
            settings_error=settings_save(&set,sizeof set)!=0;
            dirty=0; panel_dirty=1;
#ifdef DINGHY_HOST
            printf("SETTINGS SAVE %s %u\n",settings_error?"ERROR":"OK",(unsigned)fm1_ms);
#endif
        }
    }
}
