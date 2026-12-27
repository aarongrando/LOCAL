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
    { 2048, 6118, 8207, 31, 12, 34, 26,102,176,  9,  0}, /* PICK */
    { 2048, 4103, 6153, 62,101, 34, 18, 12, 53, 45,191}, /* PULSE */
    { 2052, 4092,10185, 65, 32, 35, 64,115, 64, 46, 26}, /* TINES */
    { 2056, 4121, 6137, 55, 27, 24, 99, 61, 91, 34, 95}, /* REED */
    { 2043, 6120, 8197, 60, 39, 53, 20, 23,102, 41,122}, /* CLAV */
    { 2054, 6148, 4106, 19,  9, 14, 43, 59,157, 19,  0}, /* WIRE */
    { 2042, 2056, 6117, 35, 28, 17, 71, 69, 54, 24, 28}, /* SAW */
    { 2041, 4099, 8251, 63, 44, 51, 21, 48, 99, 48, 61}, /* BARK */

    { 2048, 4100, 6144, 41, 48, 27, 31, 60, 49, 32, 32}, /* DEEP */
    { 2048, 4102, 6153, 57, 72, 47, 26, 27, 44, 41,119}, /* RUBBER */
    { 2048, 4099, 6168, 65, 28, 71, 21, 75, 59, 45, 11}, /* THUMB */
    { 2040, 3076, 4119, 56, 41, 42, 98,132, 61, 46, 29}, /* TIDE */
    { 2054, 6132, 4104, 79, 46, 21, 91, 66, 58, 52, 37}, /* VELVET */
    { 2035, 2055, 4127, 51, 31, 25,111,122, 34, 38, 39}, /* TAPE */
    { 2053, 6161, 8251, 49, 37, 50, 84, 62, 38, 59,117}, /* GLASS */
    { 2048, 4079,10617, 17,  7, 19, 29, 28,174,  4,  0}, /* KALIMBA */
    { 2058, 4084, 6141, 58, 37, 27, 78, 96, 48, 29, 25}, /* FLUTE */

    { 2048, 4104, 6120, 47, 32, 25, 38,127,125, 32, 40}, /* BOW */
    { 2048, 4091, 6199,104, 53, 30, 40,119, 44, 58, 54}, /* FLOOR */
    { 2048, 4099, 6131, 68, 45, 47, 45,114, 55, 43, 60}, /* BELLOWS */
    { 2043, 4089, 8187, 43, 21, 76, 28, 88,154, 31,  0}, /* ROSEWOOD */
    { 2051, 4091, 4123, 58, 34, 36, 55,144, 44, 37,  0}, /* FELT */
    { 2041, 3074, 4111, 39, 23, 10,125,161, 65, 24,  0}, /* VIOLAS */
    { 2043, 1025, 6151, 24, 19, 18, 53,161, 81, 19,  0}, /* GUT */
    { 2043, 1023, 6183, 28, 12, 10, 37, 81, 79, 19,  0}, /* BRONZE */
    { 2052, 4091, 3068, 25, 18, 16, 66,109, 96, 18, 29}, /* BREATH */

    { 6142, 4107, 8201, 14, 68, 50, 17, 46, 25, 39,127}, /* SUB */
    { 2048, 4112, 8225, 58, 18, 52, 17, 76, 86, 37,  0}, /* KNOCK */
    { 2048, 6181, 4117, 98, 68, 34, 51, 21, 79, 65,124}, /* GRIT */
    { 2043, 2053, 8203, 58, 32, 64, 21,118, 72, 42, 25}, /* PIANO */
    { 2052, 2040, 4103, 44, 31, 21, 43, 92, 57, 38,110}, /* BRASS */
    { 2041, 2053, 4091, 44, 29, 12, 53, 98, 74, 34, 37}, /* STRINGS */
    { 2042, 4104, 1024, 59, 28, 22, 35, 79, 54, 50, 29}, /* VOICE */
    { 2041, 6157, 1024, 43, 37, 29, 63, 37, 78, 29,181}, /* TALKBOX */
    { 2043, 4107, 6147, 52, 48, 46, 42, 38, 57, 47,184}, /* FOLD */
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
static BR_POLY_COLD void sg_layer_render(br_env_t *e,unsigned pitch,
                            const br_sound_t *s,int16_t *samples,unsigned n)
{
    if(!n || s->sg_colour>=sizeof sg_colours/sizeof *sg_colours) return;
    const sg_colour *v=sg_colours+s->sg_colour;
    uint32_t step=sg_increment(pitch);
    float level=s->sg_layer*(1.f/32.f);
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
    if(!level && !e->course.trim) return;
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
