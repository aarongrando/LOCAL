/* SPDX-License-Identifier: GPL-3.0-only */
/* One set per sound in the same order as sg_tones. Every live note
 * and every borrowed chord slot owns its own phase and gain, before
 * its envelope, filters, stereo sends and tremolo.
 *
 * Phase increments relative to the note (2048 = unison), then the
 * fundamental, late course and striker levels, the strike and bloom
 * times in 4 ms units, phase modulation and Plaits attenuation.
 * The last byte holds the rhythm division (high two bits) and
 * modulation depth (low six bits) of the late voice. */
typedef struct {
    uint16_t a,b,c;
    uint8_t body, late, tap, fall, rise, fm, mix, pulse;
} sg_colour;
/* SUB takes its fundamental from the FM carrier alone. The quiet
 * third harmonic lets the octave breathe without two fundamentals
 * cancelling partway between the bare and layered sounds. */
static const sg_colour sg_colours[]={
    { 2048, 4107, 6146, 46, 14, 62, 20, 68, 87, 23,  0}, /* FINGER */
    { 2048, 4100,10241, 40, 10, 46, 14, 90,110, 24,  0}, /* PICK */
    { 2048, 4103, 6153, 62,101, 34, 18, 12, 53, 45,191}, /* PULSE */
    { 2052, 4092,10185, 65, 32, 35, 64,115, 64, 46, 26}, /* TINES */
    { 2056, 4121, 6137, 55, 27, 24, 99, 61, 91, 34, 95}, /* REED */
    { 2043, 6120, 8197, 60, 39, 53, 20, 23,102, 41,122}, /* CLAV */
    { 2054, 6148, 4106, 19,  9, 14, 43, 59,157, 19,  0}, /* WIRE */
    { 2042, 2056, 6117, 29, 19, 17, 71, 69, 54, 17, 28}, /* SAW */
    { 2041, 4099, 8251, 52, 25, 41, 21, 48, 99, 32, 61}, /* BARK */

    { 2048, 4100, 6144, 41, 48, 27, 31, 60, 49, 32, 32}, /* DEEP */
    { 2048, 4102, 6153, 57, 72, 47, 26, 27, 44, 41,119}, /* RUBBER */
    { 2048, 4099, 6168, 65, 28, 71, 21, 75, 59, 45, 11}, /* THUMB */
    { 2044, 4100, 6150, 48, 26, 10, 98,132, 20, 36,  0}, /* TIDE */
    { 2050, 4104, 6148, 45, 14, 22, 60, 60, 40, 24,  0}, /* VELVET */
    { 2041, 2057,10253, 35, 29, 41, 32, 40, 60, 23,  0}, /* TAPE */
    { 2048, 6161,14116, 29, 23, 36, 40, 40, 30, 18, 84}, /* GLASS */
    { 2048, 4079,10617, 18,  7, 24, 29, 28,174,  4,  0}, /* KALIMBA */
    { 2058, 4084,12404, 38, 26, 42, 78, 96, 84, 20, 25}, /* FLUTE */

    { 2048, 4104, 6120, 47, 32, 25, 38,127,125, 32, 40}, /* BOW */
    { 2048, 4091, 6199,104, 53, 30, 40,119, 44, 58, 54}, /* FLOOR */
    { 2048, 4099, 6131, 68, 45, 47, 45,114, 55, 43, 60}, /* BELLOWS */
    { 2043, 4089,10226, 43, 21, 73, 28, 88,154, 31,  0}, /* ROSEWOOD */
    { 2051, 4091, 4123, 58, 34, 36, 55,144, 44, 37,  0}, /* FELT */
    { 2041, 3074, 4111, 39, 23, 10,125,161, 65, 24,  0}, /* VIOLAS */
    { 2043, 1025, 6151, 24, 19, 18, 53,161, 81, 19,  0}, /* GUT */
    { 2043, 1023, 6183, 28, 12, 10, 37, 81, 79, 19,  0}, /* BRONZE */
    { 2052, 4091, 3068, 25, 18, 16, 66,109, 96, 18, 29}, /* BREATH */

    { 6142, 4107, 8201, 14, 68, 50, 17, 46, 25, 39,127}, /* SUB */
    { 2048, 4112, 8225, 58, 18, 52, 17, 76, 86, 37,  0}, /* KNOCK */
    { 2048, 6181, 4117, 98, 68, 34, 51, 21, 79, 65,124}, /* GRIT */
    { 2043, 2053, 8203, 53, 32, 64, 21,118, 72, 35, 25}, /* PIANO */
    { 2052, 2040, 4103, 44, 31, 21, 43, 92, 57, 38,110}, /* BRASS */
    { 2041, 2053, 4091, 44, 29, 12, 53, 98, 74, 30, 37}, /* STRINGS */
    { 2042, 4104, 1024, 41, 22, 22, 35, 79, 54, 34, 29}, /* VOICE */
    { 2041, 6157, 1024, 43, 37, 29, 63, 37, 78, 25,181}, /* TALKBOX */
    { 2043, 4107, 6147, 52, 48, 46, 42, 38, 57, 38,184}, /* FOLD */
};

/* Q32 advance at 44100 Hz for MIDI 120..132, shifted by octave.
 * Interpolate the fractional semitone to follow the pitch envelope. */
static uint32_t sg_increment(unsigned pitch)
{
    static const uint32_t top[]={
        815363807,863847862,915214929,969636441,1027294024,1088380105,
        1153098554,1221665363,1294309365,1371273005,1452813141,1539201906,1630727614
    };
    unsigned key=pitch>>7,i=key%12;
    return (top[i]+((top[i+1]-top[i])>>7)*(pitch&127))>>(10-key/12);
}
/* Soft sine-like partials from three continuous parabolas. The odd
 * overtones help a note stay audible on a small speaker. */
/* This is inside the sample loop three times for every note. */
static inline __attribute__((always_inline)) int32_t sg_partial(uint32_t phase)
{
    int32_t x=(int32_t)phase>>16;
    return x*(32768-(x<0?-x:x)) >> 13;
}
/* A borrowed note can ring through another preset, even on a
 * different lane while waiting for a new start. Keep both layers
 * and the last oscillator settings together for that whole note. */
typedef struct {
    uint8_t colour, layer, timbre, color, harmonics, aux;
} sg_pair;
static inline sg_pair sg_pair_for(const br_sound_t *s)
{
    return (sg_pair){s->sg_colour,s->sg_layer,s->timbre,s->color,
                     s->plaits_harmonics,s->plaits_aux};
}

/* Each LOCAL sound keeps its Plaits voice, stroke and moving partials.
 * The quieter course is a separate carrier with a second oscillator
 * modulating its phase. Tuning, touch and motion are adapted from named
 * Moth layers. Keep it inside the voice so a borrowed key, a mute and
 * the release envelope all act on both sounds together.
 *
 * The two frequency ratios are Q12 relative to the key. Times are ms,
 * sustain and touch are percentages, the two modulation indices are
 * hundredths of a radian, speed is in eighths of a turn per beat, and
 * gain is the peak share in 1024ths. */
typedef struct {
    uint16_t pitch, mod, rise, fall;
    uint8_t sustain, strike, body, speed, touch, gain;
} sg_undertone;
static const sg_undertone sg_under[]={
    /* Porter St */
    {16356, 4068,  3, 260, 16, 96,22,0,63, 70}, /* FINGER    11C FLATWOUND */
    {12253,20445,  2, 149,  0,120,27,0,78,123}, /* PICK      5D CLAV D6 */
    {20504, 4120, 54, 680, 61, 35,63,3,24, 72}, /* PULSE     24D PENDULUM */
    { 8183,20471,  2, 759, 15,113,12,0,72,101}, /* TINES     2B RHODES 73 */
    {12316, 8220,  3, 414, 24,134,33,2,80, 65}, /* REED      3D WURLI 200 */
    {20433, 8145,  2, 239,  3,126,31,0,75,112}, /* CLAV      5C CLAV D6 */
    { 8201,12297,  3, 440, 23, 92,23,0,54, 43}, /* WIRE      28B WIRE CUT */
    {16450, 4162, 62, 697, 74, 43,62,3,25, 39}, /* SAW       27C HIGH BEAM */
    {12260,16356,  3, 341, 16,117,32,2,69, 56}, /* BARK      34C SPLINTER */
    /* Downshore */
    {12288, 4096,  8, 487, 33, 61,12,0,47, 74}, /* DEEP      18C SUB SILK */
    { 8206, 4110, 32, 460, 56,121,24,3,33, 67}, /* RUBBER    67C TAFFY */
    { 8201,12297,  3, 275, 13,104,20,0,67, 93}, /* THUMB     60B BOSSA */
    {16422, 4134,243,1130, 84, 15,51,1,14, 35}, /* TIDE      56C BLUE HOUR */
    { 8173,16365,  8, 717, 16, 79,16,0,55, 70}, /* VELVET    4C FELT */
    {20456, 4072, 70, 822, 68, 39,66,3,28, 43}, /* TAPE      61B VHS SPLIT */
    {16422,24614,  2, 914,  6, 65, 8,0,66, 85}, /* GLASS     13C VIBES */
    {25623, 4087,  2, 166,  0, 36, 5,0,72, 38}, /* KALIMBA   12C MARIMBA */
    { 8211, 4115, 86, 580, 60,104,29,3,25, 56}, /* FLUTE     14B RIVER CANE */
    /* Hudson */
    {16422, 4134,115, 931, 81, 60,47,1,24, 46}, /* BOW       15C CELLO */
    {20504, 4120,  4, 248, 12, 94,12,0,61, 97}, /* FLOOR     10B UPRIGHT */
    {16441,12345, 35, 784, 87, 72,56,4,18, 61}, /* BELLOWS   76B MELODIKA */
    {16412,22772,  2, 382,  5, 45,10,0,68, 92}, /* ROSEWOOD  12B MARIMBA */
    {12316, 8220,  6, 810, 16, 72,11,0,67, 71}, /* FELT      1C GRAND */
    {16337, 4049,210, 886, 89, 22,49,1,15, 32}, /* VIOLAS    126C BOWED SUN */
    { 8201,20489,  3, 231, 15, 81,16,0,66, 44}, /* GUT       9D NYLON */
    { 8192,14787,  3, 960, 32, 81,25,1,62, 34}, /* BRONZE    79B TEMPLE */
    {16346,12250, 12, 540, 33, 82,27,2,44, 46}, /* BREATH    14C RIVER CANE */
    /* Undercity */
    {20480, 4096, 14, 590, 60, 48,12,4,23, 48}, /* SUB       71B DEEPSET */
    {11311,22131,  2, 146,  0, 75, 5,0,79,112}, /* KNOCK     65B KNOCKER */
    {16431,12335,  3, 337, 28,103,42,4,60, 72}, /* GRIT      81D BLACK BEAR */
    {12267, 8171,  8, 795, 18, 96,15,0,68, 82}, /* PIANO     1D GRAND */
    {12245, 4053, 51, 750, 77, 43,80,3,28, 46}, /* BRASS     88C FOGHORN */
    {16318, 4030,166, 915, 87, 20,51,2,22, 43}, /* STRINGS   45C VHS CHOIR */
    {12316, 4124,155, 880, 70,  6,33,2,12, 26}, /* VOICE     45B VHS CHOIR */
    { 8192,12288, 24, 600, 49, 64,35,4,28, 34}, /* TALKBOX   29D SIREN */
    {20397, 8109, 28, 638, 53, 89,44,6,34, 37}, /* FOLD      107D FOLD HERE */
};
_Static_assert(sizeof sg_under/sizeof *sg_under == sizeof sg_colours/sizeof *sg_colours,
               "one undertone for each instrument");

/* Match the two phases to the pitch envelope. Ratios above unity can
 * wrap a 32-bit product, so shift only after retaining the low bits. */
static inline uint32_t sg_ratio(uint32_t step, uint32_t ratio)
{
    return (step>>12)*ratio + (((step&4095u)*ratio)>>12);
}

/* The two inner loops read and write the same buffer on each active
 * key. Run together from instruction RAM so five oscillators do not
 * compete with room drawing and wavetable fetches for flash. */
#ifdef FM1_DEVICE
#define SG_COURSE_RAM __attribute__((section(".ram_audio.signe.course")))
#else
#define SG_COURSE_RAM
#endif
static SG_COURSE_RAM BR_POLY_COLD void sg_render_under(br_env_t *e, const sg_undertone *t,
                                        uint32_t step, float level, int16_t *samples, unsigned n)
{
    /* Only the colour moves. A note can drift a few cents without
     * bending the main voice or its attack. Back off the outer bands
     * in the upper register before they can fold into the note. */
    float ms=e->course.age*(1000.f/44100.f);
    float attack=ms/t->rise;
    float fall=1.f-(ms-t->rise)/t->fall;
    if (attack>1.f) attack=1.f;
    if (fall>1.f) fall=1.f;
    if (fall<0.f) fall=0.f;
    fall*=fall;
    float keep=t->sustain*.01f;
    float touch=1.f-(127-e->velocity)*(t->touch*(.01f/127.f));
    float wave=sg_partial(e->course.motion)*(1.f/32768.f);
    e->course.motion+=n*(sg_half_beat>>2)*t->speed;
    if (!fall && !t->sustain && !e->course.blend) return;
    float gain=attack*(keep+(1.f-keep)*fall)*touch*level*(t->gain*(1.f/1024.f));
    float depth=t->body+(t->strike-t->body)*fall*touch;
    /* About 209 phase units per hundredth of a radian when the
     * modulator peaks at 32768. Soften the index well before Nyquist. */
    float edge=step*(1.f/4294967296.f)*((t->pitch+2*t->mod)*(1.f/4096.f));
    float fade=2.f-4.f*edge;
    if (fade>1.f) fade=1.f;
    if (fade<0.f) fade=0.f;
    float index=depth*208.60757f*fade*(1.f+.39f*wave);
    gain*=1.f+.21f*wave;
    uint32_t d=sg_ratio(step,t->pitch), m=sg_ratio(step,t->mod);
    uint32_t carrier=e->course.carrier, mod=e->course.mod;
    float blend=e->course.blend, amount=e->course.index;
    float dg=(gain-blend)/n, di=(index-amount)/n;
    /* Both signals fit a signed sample. The linear crossfade keeps
     * that bound through a strike, a connected note or a knob turn. */
    for(unsigned i=0;i<n;i++) {
        blend+=dg;
        amount+=di;
        uint32_t phase=carrier+(uint32_t)(int32_t)(amount*sg_partial(mod));
        int32_t x=samples[i];
        samples[i]=(int16_t)(x+blend*(sg_partial(phase)-x));
        carrier+=d;
        mod+=m;
    }
    e->course.carrier=carrier; e->course.mod=mod;
    e->course.blend=gain; e->course.index=index;
}

static SG_COURSE_RAM BR_POLY_COLD void sg_render_pair(br_env_t *e, unsigned pitch,
                               unsigned colour, unsigned layer, int16_t *samples, unsigned n)
{
    if (!n || colour>=sizeof sg_colours/sizeof *sg_colours) return;
    const sg_colour *v=sg_colours+colour;
    uint32_t step=sg_increment(pitch);
    float level=layer*(1.f/32.f);
    /* Give the top octave to Plaits before the highest ratios fold. */
    if(pitch>90*128) level*=pitch>=102*128?0.f:(102*128-pitch)*(1.f/1536);
    /* Full left removes the extra voices. The note keeps aging so
     * turning back restores the sustain without a second attack. */
    if(level>1.f) level=.5f+.5f*level;
    uint32_t a=e->course.phase[0],b=e->course.phase[1],c=e->course.phase[2];
    /* The falling strike and the rising upper voice can overlap.
     * Both colour the body through phase modulation. */
    float age=(float)e->course.age;
    if(e->course.age<44100u*60u) e->course.age+=n;
    float decay=v->fall*176.4f;
    float hit=decay/(age+decay);
    float ease=age/(age+v->rise*176.4f);
    float bloom=ease*(2.f-ease);
    /* The upper course opens between beats. Only the colour pulses. */
    if(v->pulse) {
        uint32_t angle=e->course.turn;
        /* 1/2, 1, 2 or 4 cycles per beat. Follow the incoming
         * clock when it owns the delay and the score. */
        e->course.turn+=n*(sg_half_beat<<(v->pulse>>6));
        bloom*=1.f-(v->pulse&63)*(32768-sg_partial(angle-0x40000000u))*(1.f/4194304.f);
    }
    if(!level && !e->course.trim) {
        e->course.motion+=n*(sg_half_beat>>2)*sg_under[colour].speed;
        return;
    }
    float w=level*(1.f/256.f), part=level*v->mix*(1.f/128.f);
    if(part>.875f) part=.875f;
    float body=e->course.body, late=e->course.bloom, tap=e->course.hit, trim=e->course.trim;
    float to_body=w*v->body,to_bloom=w*v->late*bloom,to_hit=w*v->tap*hit*hit*(e->velocity*.01f);
    /* All three partials peak at unity. Preserve their balance with the
     * original voice and keep even coincident peaks inside the 16-bit
     * source bus. Both ends of the interpolation have the same bound. */
    float sum=1.f-part+to_body+to_bloom+to_hit;
    if(sum>1.f) {
        float scale=1.f/sum;
        to_body*=scale; to_bloom*=scale; to_hit*=scale;
        part=1.f-(1.f-part)*scale;
    }
    float k=1.f/n,da=(to_body-body)*k,db=(to_bloom-late)*k;
    float dc=(to_hit-tap)*k,dt=(part-trim)*k;
    /* Keep all fractional bits on low notes. The Q11 products
     * wrap modulo one cycle, without a 64-bit multiply per ratio. */
    uint32_t unit=step>>11, low=step&2047u;
    uint32_t u=unit*v->a+((low*v->a)>>11);
    uint32_t y=unit*v->b+((low*v->b)>>11);
    uint32_t z=unit*v->c+((low*v->c)>>11),f=v->fm*1024u;
    /* The two fundamentals start at unrelated points of their cycles
     * and could cancel. The same key then came out up to 10 dB apart
     * from one strike to the next. Slide this one into step with the
     * voice through the first 46 ms. Any detuning drifts from there. */
    if(age<2048.f) {
        float in=0,on=0;
        uint32_t q=a;
        for(unsigned i=0;i<n;i+=4,q+=4*u) {
            float x=samples[i];
            in+=x*sg_partial(q);
            on+=x*sg_partial(q+0x40000000u);
        }
        float sum=(in<0?-in:in)+(on<0?-on:on);
        if(sum>0) {
            /* Quarter turns, from the corners of a diamond. */
            float turn=on/sum;
            if(in<0) turn=(on<0?-2.f:2.f)-turn;
            u+=(int32_t)(turn*966367641.f)/(int)n;
        }
    }
    for(unsigned i=0;i<n;i++) {
        body+=da; late+=db; tap+=dc; trim+=dt;
        float strike=sg_partial(c)*tap;
        float colour=late*sg_partial(b);
        uint32_t pm=(uint32_t)(int32_t)(strike+colour)*f;
        float out=samples[i]*(1.f-trim)+body*sg_partial(a+pm)+colour+strike;
        int32_t mixed=(int32_t)out;
        samples[i]=mixed<-32768?-32768:mixed>32767?32767:mixed;
        a+=u; b+=y; c+=z;
    }
    e->course.phase[0]=a; e->course.phase[1]=b; e->course.phase[2]=c;
    e->course.body=to_body; e->course.bloom=to_bloom; e->course.hit=to_hit; e->course.trim=part;
    sg_render_under(e,sg_under+colour,step,level,samples,n);
}

#undef SG_COURSE_RAM

/* Flash and instruction RAM can be farther apart than a direct call. */
static inline void sg_call_pair(br_env_t *e, unsigned pitch, unsigned colour,
                                  unsigned layer, int16_t *samples, unsigned n)
{
#ifdef FM1_DEVICE
    __typeof__(&sg_render_pair) volatile render=sg_render_pair;
    render(e,pitch,colour,layer,samples,n);
#else
    sg_render_pair(e,pitch,colour,layer,samples,n);
#endif
}

static inline void sg_layer_render(br_env_t *e, unsigned pitch, const br_sound_t *s,
                                   int16_t *samples, unsigned n)
{
    sg_call_pair(e,pitch,s->sg_colour,s->sg_layer,samples,n);
}

/* The three plucked leads have less body low on the keyboard and a
 * louder pick at the top, more so with Character down. Apply a
 * gentle slope to the per-note Q6 calibration. The voice on loan can
 * still be finishing a different model after a change of instrument. */
static BR_POLY_COLD unsigned sg_string_gain(const br_sound_t *s, const br_env_t *e, unsigned gain)
{
    if (s->preset != BR_FIRST_PLAITS + 19 || s->sg_colour % 9 < 6 ||
        gain != br_audio_preset_gain(BR_FIRST_PLAITS + 19)) return gain;
    int key = (int)e->note + s->tune;
    int bare = s->sg_layer < 32 ? 32 - s->sg_layer : 0;
    int top = key > 67 ? (key > 79 ? 12 : key - 67) : 0;
    int adjust = (62 - key) * (bare * 5 + 96) / 32 - top * 5;
    /* 215 in this bank. Keep a full-scale note within the signed
     * multiply even at maximum velocity and channel level. */
    if (adjust > 38) adjust = 38;
    if (adjust < -100) adjust = -100;
    return (int)gain + adjust;
}
