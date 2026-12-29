/* SPDX-License-Identifier: GPL-3.0-only */
/* Moth core/effects.hpp, fx::Echo and fx::Modulator, adapted to
 * LOCAL's shared sends. Keep the detector out of the feedback loop.
 * Tremolo moves only the stereo room. A dry note, the field recording
 * and the count never pass through either effect. */
static struct {
    float envelope;
    float return_gain[(BR_BLOCK+7)/8];
} sg_echo;
static unsigned sg_fx_scene(void)
{
    unsigned colour=br_fx_sound_at(0)->sg_colour;
    return colour<36 ? colour/9 : 0;
}

/* Moth follows the mono level at .007 on attack and .00039 on
 * release. Take the mean rectified input every eight frames and use
 * the equivalent time constants. The send bus has two extra bits.
 * Both delay paths consume this exact curve, including short blocks. */
static BR_FX_PREPARE_CODE void sg_echo_follow(unsigned scene, const int32_t *in, unsigned n)
{
    /* Rhodes 73, Porcelain, Dub Kora, Crosstalk. */
    static const uint8_t duck[]={43,91,28,89};
    float amount=duck[scene]*(.00043f/(4.f*127.f));
    float level=sg_echo.envelope;
    for(unsigned i=0;i<n;i+=8) {
        unsigned count=n-i<8?n-i:8;
        uint32_t sum=0;
        for(unsigned j=0;j<count;j++) {
            int32_t x=in[i+j];
            sum+=x<0 ? 0u-(uint32_t)x : (uint32_t)x;
        }
        float target=(float)sum/count;
        level+=(target-level)*(target>level?.054646f:.003116f)*(count*.125f);
        sg_echo.return_gain[i>>3]=1.f/(1.f+amount*level);
    }
    sg_echo.envelope=level<.001f?0.f:level;
}

/* Cycle::read(sine), one phase offset for each ear. */
static float sg_trem_wave(uint32_t phase)
{
    float half=(int32_t)phase*(1.f/2147483648.f);
    float y=4*half*(half<0?1+half:1-half);
    return y*(.775f+.225f*(y<0?-y:y));
}

static BR_FX_PREPARE_CODE void sg_room_motion(unsigned scene, uint32_t bpm,
                                              int32_t *l, int32_t *r, unsigned n)
{
    /* Moth's speed, depth, stereo phase, chop, split and send. The
     * free rates are .2 * 2^(9.6 * speed/127) at 44100 Hz. Crossfade
     * plays eight cycles per bar. Porcelain leaves its return still. */
    static const struct { uint32_t step; uint8_t depth,width,chop,split,send; } mod[]={
        {347598,73,105,0,0,26},   /* Rhodes 73, rate 55 */
        {0,0,0,0,0,0},
        {476001,79,94,0,28,44},   /* Spin Room, rate 61 */
        {0,64,84,46,87,98}        /* Crossfade, rate 70 synced */
    };
    /* Carry the outgoing split, gains and wet depth across a turn.
     * Interpolate back to unity in the first block of the fading tail.
     * The next room gets a clean start even on an immediate new send. */
    unsigned send=sg_ring.left ? sg_trem.send : mod[scene].send;
    if (!n || !send) return;
    float depth=sg_ring.left ? 0 : mod[scene].depth*(1.f/127.f);
    float chop=mod[scene].chop*(1.f/127.f);
    float split=mod[scene].split*(1.f/127.f);
    float amount=send*(1.f/127.f);
    amount*=.5f*(2.f-amount);
    uint32_t step=mod[scene].step;
    if (!step) step=(uint32_t)(bpm*(4294967296.f/(30*44100)));
    sg_trem.phase+=step*n;
    for(unsigned j=0;j<2;j++) {
        int32_t *wet=j?r:l;
        float x=sg_trem_wave(sg_trem.phase+j*mod[scene].width*16909320u)*(1+23*chop*chop);
        float high=1-depth*(.5f-.5f*(x>1?1:x< -1?-1:x));
        float low=high+split*(2-depth-2*high);
        float h=sg_trem.send?sg_trem.high_gain[j]:high;
        float b=sg_trem.send?sg_trem.low_gain[j]:low;
        float dh=(high-h)/n, db=(low-b)/n;
        float bottom=sg_trem.low[j];
        for(unsigned i=0;i<n;i++) {
            float v=wet[i];
            bottom+=.085f*(v-bottom);
            h+=dh;
            b+=db;
            float y=v+amount*((v-bottom)*h+bottom*b-v);
            wet[i]=y>65535?65535:y< -65535?-65535:(int32_t)y;
        }
        sg_trem.high_gain[j]=high;
        sg_trem.low_gain[j]=low;
        sg_trem.low[j]=bottom;
    }
    sg_trem.send=sg_ring.left ? 0 : send;
}
