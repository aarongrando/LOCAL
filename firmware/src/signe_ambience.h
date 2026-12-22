/* SPDX-License-Identifier: GPL-3.0-only */
/* AMBIANCE opens the steady layers and brings passing sounds
 * closer together. INSTRUMENT LEVEL trims the band before this mix.
 * Added on CPU0 to the finished mix, so USB records it and the MASTER knob
 * moves it, while the FX filter sweeps the band alone. */
#include "signe_ambience_map.h"
enum { SG_AMB_LOOPS=2, SG_AMB_VOICES=3, SG_AMB_LEVEL=64 };
typedef struct { uint32_t at, n; uint16_t step; int16_t p; uint8_t i, loop; uint16_t bytes; } sg_amb_item;
/* Publish one phase so the mixer sees a complete transition even
 * when a block interrupts the foreground on a note or release. */
enum { SG_AMB_BAND, SG_AMB_COUNT, SG_AMB_PICKUP };
static volatile struct { uint8_t place, air, weight, level, on, phase, filter, car, train, attenuation; } sg_amb;

#ifdef SIGNE_HOST
static const uint8_t *sg_amb_flash;             /* the sample file, when a test or a render supplies it */
static const uint8_t *sg_amb_ptr(uint32_t off)
{
    return sg_amb_flash+(off<0x97000u?off-0x93000u:off-0xb1000u+0x4000u);
}
#else
static const uint8_t *sg_amb_ptr(uint32_t off) { return fm1_xip_ptr(off); }
#endif
/* The journal reads through SPI. The audio engine needs direct, cached
 * reads instead. Only enable these after the chip and bank are identified. */
enum { SA_UNREAD, SA_BLANK, SA_OTHER, SA_PENDING, SA_OLD, SA_BAD_WINDOW, SA_BAD_A, SA_BAD_B, SA_VALID };
static unsigned sg_amb_tag(const uint32_t *tail)
{
    if(tail[0]==0x57414753u) return SA_PENDING;
    if((tail[0]&tail[1]&tail[2]&tail[3])==0xffffffffu) return SA_BLANK;
    if(tail[0]!=0x4d414753u) return SA_OTHER;
    return tail[1]==SG_AMB_ID && tail[2]==SA_ITEMS && tail[3]==SG_AMB_DIR?SA_VALID:SA_OLD;
}
#ifdef SIGNE_HOST
static unsigned sg_amb_status(void)
{
    return sg_amb_flash?sg_amb_tag((const uint32_t *)sg_amb_ptr(SG_AMB_TAIL)):SA_UNREAD;
}
#else
static uint8_t sg_amb_bank;
static unsigned sg_amb_status(void) { return sg_amb_bank; }
/* Once at boot with the worker parked and before audio starts. The
 * signature is read through SPI, independently of the memory mapping.
 * Validate both regions, including the sample directory, before decoding. */
static void sg_amb_boot(void)
{
    uint32_t tail[4];
    if(FL_FAR(fl_read_ram)(SG_AMB_TAIL,(uint8_t *)tail,sizeof tail)) return;
    sg_amb_bank=sg_amb_tag(tail);
    if(sg_amb_bank!=SA_VALID) return;
    fl_plain_window_init();
    if(sg_amb_tag((const uint32_t *)sg_amb_ptr(SG_AMB_TAIL))!=SA_VALID)
        sg_amb_bank=SA_BAD_WINDOW;
    else if(FL_FAR(crc32)(sg_amb_ptr(0x93000u),0x4000u)!=SG_AMB_CRC_A)
        sg_amb_bank=SA_BAD_A;
    else if(FL_FAR(crc32)(sg_amb_ptr(0xb1000u),SG_AMB_TAIL-0xb1000u)!=SG_AMB_CRC_B)
        sg_amb_bank=SA_BAD_B;
}
#endif
static int sg_amb_here(void) { return sg_amb_status()==SA_VALID; }
/* Two recordings of different lengths run under one passing sound. Keep
 * the broad wash near the middle and the quieter texture off to one side.
 * Gains are per recording, before pan. The gap is in tenths of a second.
 * Lift is extra travel for the steady sounds on the top half of Air. */
typedef struct { uint8_t bed, texture, call, kinds, gap; int8_t lift; } sg_amb_place;
static const sg_amb_place sg_amb_places[]={
    {SA_TRAFFIC,SA_TYRES, SA_PASS, 2,32, 41},
    {SA_WAVES,  SA_FIRE,  SA_TERN, 2,65, 35},
    {SA_WIND,   SA_LEAVES,SA_ROBIN,3,37, 54},
    {SA_PLATFORM,SA_MOTOR,SA_TRAIN,3,31, 32}
};
static const uint8_t sg_amb_gain[SA_ITEMS]={
    [SA_TRAFFIC]=17, [SA_TYRES]=11, [SA_PASS]=23, [SA_HORN]=4,
    [SA_WAVES]=18,   [SA_FIRE]=16,  [SA_TERN]=7,  [SA_TERNS]=8,
    [SA_WIND]=15,    [SA_LEAVES]=9, [SA_ROBIN]=4, [SA_SONG]=6, [SA_CHIRP]=5,
    [SA_PLATFORM]=17,[SA_MOTOR]=9,  [SA_TRAIN]=27,[SA_STILE_A]=19,[SA_STILE_B]=21
};
typedef struct {
    const uint8_t *data;                        /* 0: free */
    uint32_t at, n, phase, step, state;
    uint8_t previous, context;
    int32_t left, right;                        /* this block's gains, Q24 */
    int16_t a, b, p;
    uint8_t i, item, pan, gain;
} sg_amb_voice;
static struct {
    sg_amb_voice voice[SG_AMB_VOICES];
    uint32_t seed, wait, delay;                 /* frames to the next call and to the first bed */
    uint16_t cycle, env;                       /* the place fading in or out, Q12 */
    uint8_t place, active, last, car, train, swell, to, air, depth;
} sg_amb_run;
static uint32_t sg_amb_random(uint32_t n)
{
    sg_amb_run.seed=sg_amb_run.seed*1664525u+1013904223u;
    return ((sg_amb_run.seed>>16)*n)>>16;
}
static const sg_amb_item *sg_amb_dir(unsigned item)
{
    return (const sg_amb_item *)sg_amb_ptr(SG_AMB_DIR)+item;
}
/* Byte rANS, with inclusive upper edges. The initial state is three
 * bytes and at most one input byte is consumed per symbol. */
static unsigned sg_rans_start(const uint8_t *p)
{
    return p[0]+(p[1]<<8)+(p[2]<<16);
}
static unsigned sg_symbol(unsigned *state,const uint8_t **src,const uint8_t *t)
{
    unsigned v=*state,slot=v&255,lo=0,k=0;
    while(slot>t[k])lo=t[k++]+1;
    v=(v>>8)*(t[k]+1-lo)+slot-lo;
    if(v<65536)v=(v<<8)|*(*src)++;
    *state=v;
    return k;
}
static void sg_amb_rewind(sg_amb_voice *v,const sg_amb_item *d)
{
    const uint8_t *p=sg_amb_ptr(d->at);
    v->at=0; v->p=d->p; v->i=d->i;
    v->data=p+3; v->state=sg_rans_start(p);
    v->previous=v->context=0;
}
static void sg_amb_step(sg_amb_voice *v,unsigned code)
{
    static const int16_t steps[89]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,
        88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,
        1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,
        7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
    static const int8_t move[8]={-1,-1,-1,-1,2,4,6,8};
    /* The upper magnitude bits contribute 0, half, one or one and
     * a half steps. The whole step is integral, so the combined
     * product rounds identically. Round the quarter separately. */
    int s=steps[v->i];
    int d=(s>>3)+((s*(int)(code&6u))>>2);
    if(code&1u) d+=s>>2;
    /* Keep the clamps in the loop on PI32. The only downward step
     * in move[] is -1, so -1 is the only index below the table. */
    int sample=v->p+(code&8u?-d:d),index=v->i+move[code&7u];
    v->p=sample< -32768?-32768:sample>32767?32767:sample;
    v->i=index==-1?0:index>88?88:index;
}
static int sg_amb_decode(sg_amb_voice *v)
{
    if(v->at>=v->n) {
        const sg_amb_item *d=sg_amb_dir(v->item);
        if(!d->loop)return 0;
        sg_amb_rewind(v,d);
    }
    /* Predict the sign from the last delta. The model uses the last two
     * magnitudes and whether the sign changed between them. */
    const uint8_t *models=sg_amb_ptr(SG_SOUND_MODELS);
    unsigned id=models[v->item*64+v->context];
    unsigned k=sg_symbol(&v->state,&v->data,models+SA_ITEMS*64+16*id);
    unsigned code=k^(v->previous&8);
    v->context=((k&8)<<2)+((v->previous&6)<<2)+(code&7);
    v->previous=code;
    ++v->at;
    sg_amb_step(v,code);
    return 1;
}
static void sg_amb_play(sg_amb_voice *v,unsigned item,unsigned gain,unsigned pan,int bend)
{
    const sg_amb_item *d=sg_amb_dir(item);
    v->phase=0; v->n=d->n; v->item=item;
    v->step=d->step+(int)d->step*bend/256;
    v->a=v->b=0; v->left=v->right=0; v->gain=gain; v->pan=pan;
    sg_amb_rewind(v,d);
}
/* The lower half of Air is shared. Above 64 the two layers keep
 * rising together, to a ceiling chosen for this recording. */
static unsigned sg_amb_air(unsigned air,const sg_amb_place *p)
{
    return air>64?85+(air-64)*(42+p->lift)/63:air+air*(127-air)/192;
}
/* One shared rest AFTER a call, including a little silence at high
 * Ambiance. A car or train gets its cue from the scene's transport clock.
 * Read every cue even during rests so an old arrival never plays late. */
static void sg_amb_cast(uint32_t frames,const sg_amb_place *p,unsigned weight)
{
    sg_amb_voice *v=&sg_amb_run.voice[SG_AMB_LOOPS];
    unsigned car=sg_amb.car,train=sg_amb.train;
    int arrive=car!=sg_amb_run.car,depart=train!=sg_amb_run.train;
    sg_amb_run.car=car; sg_amb_run.train=train;
    if(v->data) return;
    if(sg_amb_run.wait>frames) { sg_amb_run.wait-=frames; return; }
    if(!weight) return;
    unsigned item=p->call,last=sg_amb_run.last;
    if(item==SA_PASS) {
        if(!arrive) return;
        if(last==SA_PASS && !sg_amb_random(4)) item=SA_HORN;
    } else if(item==SA_TRAIN) {
        if(last==SA_TRAIN) item=SA_STILE_A+sg_amb_random(2);
        else if(!depart) return;
    } else {
        /* Pick without an immediate repeat. */
        unsigned skip=last>=item && last<item+p->kinds;
        item+=sg_amb_random(p->kinds-skip);
        if(skip && item>=last) ++item;
    }
    int pan=33+sg_amb_random(63);
    sg_amb_play(v,item,sg_amb_gain[item],pan,(int)sg_amb_random(25)-12);
    sg_amb_run.last=item;
    sg_amb_run.wait=p->gap*(FS/10u)*(382-2*weight)/128u*(75+sg_amb_random(107))/128u;
}
/* The sum can just cross full scale at full Ambiance, a hot
 * chord and the faders all the way up. Ease just the last dB towards
 * the rail. No envelope, so a peak cannot pull down the next note. */
static int sg_amb_peak(int sample)
{
    enum { ROOM=3584, KNEE=32767-ROOM };
    if((unsigned)(sample+KNEE)<=2*KNEE) return sample;
    int over=(sample<0?-sample:sample)-KNEE;
    int limited=32767-ROOM*ROOM/(ROOM+over);
    return sample<0?-limited:limited;
}
/* Replacing a band clears the instruments and sends together. Carry
 * the last dry stereo pair into the first 2.9 ms of the new sound.
 * The count starts on time. The field recordings fade independently. */
enum { SG_JOIN_BITS=7, SG_JOIN=1<<SG_JOIN_BITS };
static struct {
    int32_t l,r;
    unsigned gain;
    volatile unsigned left;
} sg_join;
static void sg_bridge(int32_t *out,unsigned frames,unsigned gain)
{
    if(!frames) return;
    unsigned n=sg_join.left;
    if(n) {
        if(!gain || !sg_join.gain || !(sg_join.l|sg_join.r)) n=0;
        if(gain<sg_join.gain && n) {
            sg_join.l=sg_join.l*(int)gain/(int)sg_join.gain;
            sg_join.r=sg_join.r*(int)gain/(int)sg_join.gain;
        }
        if(n) BR_IDLE_OUT_ZERO_CLEAR();
        for(unsigned i=0;i<frames && n;i++,n--) {
            int a=n*n;
            out[2*i]+=((sg_join.l-out[2*i])*a)>>(2*SG_JOIN_BITS);
            out[2*i+1]+=((sg_join.r-out[2*i+1])*a)>>(2*SG_JOIN_BITS);
        }
        sg_join.left=n;
    }
    if(!n) {
        sg_join.l=out[2*frames-2];
        sg_join.r=out[2*frames-1];
    }
    sg_join.gain=gain;
}
static void sg_mix_field(int32_t *out,uint32_t frames,uint32_t master_q12)
{
#ifdef SIGNE_HOST
    if(!sg_amb_flash) return;                  /* dry tap, even in the middle of a fade */
#endif
    /* An audio half can land before the destination is published.
     * Fade the active voices exactly as on departure. Start no new place. */
    unsigned place=br_diagnostic_restore_in_progress?4u:sg_amb.place;
    unsigned level=sg_amb.level,phase=sg_amb.phase;
    int count=phase==SG_AMB_COUNT;
    int on=sg_amb.on && level;
    if(!sg_amb_run.active) {
        if(!on || place>=4 || !sg_amb_here()) return;
        memset(sg_amb_run.voice,0,sizeof sg_amb_run.voice);
        sg_amb_run.place=place;
        sg_amb_run.active=1;
        sg_amb_run.last=SA_ITEMS;
        sg_amb_run.seed^=place*977u+1u;
        sg_amb_run.delay=count?FS*7/4:0;
        sg_amb_run.wait=0;
        sg_amb_run.cycle=0; sg_amb_run.swell=90; sg_amb_run.to=123;
    }
    /* Leave the old air and filter on its tail. Borrowing the new
     * place's settings can bring a silent beach up during the fade. */
    int leaving=place!=sg_amb_run.place;
    if(!leaving) {
        sg_amb_run.air=sg_amb.air;
        sg_amb_run.depth=sg_amb.filter;
    }
    on=on && !leaving;
    const sg_amb_place *p=sg_amb_places+sg_amb_run.place;
    unsigned air=sg_amb_run.air,weight=sg_amb.weight;
    /* The first ticks stand alone. Let just a trace through while counting.
     * A pickup at any point opens the same envelope, without a restart. */
    int env=sg_amb_run.env;
    if(on && count && sg_amb_run.delay>frames) {
        sg_amb_run.delay-=frames;
        return;
    }
    sg_amb_run.delay=0;
    /* Leave the first little answer just above the count. Carry
     * the same rise into a phrase, and settle gently back into the
     * hat if it stays a tap. STOP and travel keep their short fade. */
    enum { COUNT_LEVEL=800, PICKUP_LEVEL=1152 };
    int pickup=phase==SG_AMB_PICKUP;
    int target=!on?0:count?COUNT_LEVEL:pickup?PICKUP_LEVEL:4096;
    int rate=!on?8192:!count?1820:env>COUNT_LEVEL?env:250;
    int step=1+(int)frames*rate/FS;
    env+=br_clip(target-env,-step,step);
    sg_amb_run.env=env;
    if(!env) sg_amb_run.active=0;
    if(on && !count) {
        /* A train leaves on beat four of each four-bar cycle.
         * Let the first pass go by. Be ready for the next departure
         * at 168 BPM, even after a long roll of the random delay. */
        if(!sg_amb_run.wait) sg_amb_run.wait=4*FS+sg_amb_random(p->call==SA_TRAIN?16:40)*(FS/10);
        sg_amb_cast(frames,p,pickup?0:weight);
    } else {
        sg_amb_run.car=sg_amb.car; sg_amb_run.train=sg_amb.train;
        sg_amb_run.wait=0;
        sg_amb_run.seed+=frames;
    }
    /* The upper half of Ambiance adds up to 8 dB of lift. The last
     * half of a filter sweep puts the surroundings further away. */
    uint32_t trim=level<=SG_AMB_LEVEL?level*level:4096u+(level-SG_AMB_LEVEL)*98u;
    uint32_t scale=((uint32_t)env*master_q12>>12)*trim>>12;
    unsigned depth=sg_amb_run.depth;
    if(depth>32) scale=scale*(224-3*depth)/128;
    /* Let the quieter texture ebb between the main loop's repetitions. */
    sg_amb_run.cycle+=frames;
    if(sg_amb_run.cycle>=FS/16u) {
        sg_amb_run.cycle-=FS/16u;
        if(sg_amb_run.swell==sg_amb_run.to)
            sg_amb_run.to=(sg_amb_run.swell<96?116:48)+sg_amb_random(26);
        if(sg_amb_run.swell<sg_amb_run.to) ++sg_amb_run.swell;
        else --sg_amb_run.swell;
    }
    unsigned bed=sg_amb_air(air,p);
    air+=air*(127-air)/192;
    int layered=0;
    for(unsigned k=0;k<SG_AMB_VOICES;k++) {
        sg_amb_voice *v=sg_amb_run.voice+k;
        unsigned open=air;
        if(k<SG_AMB_LOOPS) {
            open=k?bed*sg_amb_run.swell/100:bed;
            if(!air && !(v->left|v->right)) { v->data=0; continue; }
            if(!v->data) {
                unsigned item=k?p->texture:p->bed;
                sg_amb_play(v,item,sg_amb_gain[item],k?103:52,(int)sg_amb_random(7)-3);
            }
        } else {
            if(!v->data) continue;
            /* Ease the passing voice to silence with the steady layers. */
            open=(weight<32?3*weight:86+weight/3)*(60+air)/187;
            /* Fade a passing sound on the short gain ramp. Only
             * the continuous recordings need the long departure. */
            if(leaving || (count && on)) open=0;
            if(!open && !(v->left|v->right)) { v->data=0; continue; }
        }
        unsigned pan=v->pan;
        if(v->item==SA_PASS || v->item==SA_TRAIN) {
            unsigned travel=68*v->at/v->n;
            pan=v->item==SA_PASS?30+travel:98-travel;
        }
        /* Smooth the controls, then ramp to the new gain within each
         * block. Carry the low bits so quiet fades don't turn into steps. */
        int32_t aim=(int32_t)(scale*v->gain*open>>2);
        int32_t gl=v->left,gr=v->right;
        int32_t l=aim/128*(128-pan),r=aim/128*pan;
        if(!master_q12) gl=gr=0;
        if(env) {
            l=gl+(l-gl)/6; r=gr+(r-gr)/6;
            if(!aim && (l|r)<1024) l=r=0;
        }
        layered|=l|r|gl|gr;
        int32_t dl=(l-gl)/(int32_t)frames,dr=(r-gr)/(int32_t)frames;
        /* Even at maximum bend the source advances by less than one
         * sample per frame. Bit 16 is the carry above the Q16 fraction. */
        uint32_t phase=v->phase,inc=v->step;
        int32_t a=v->a,b=v->b;
        for(uint32_t f=0;f<frames;f++) {
            if(phase&65536u) {
                phase&=65535u;
                a=b;
                if(!sg_amb_decode(v)) { v->data=0; break; }
                b=v->p;
            }
            int32_t x=a+((b-a)*(int32_t)(phase>>2)>>14);
            phase+=inc;
            out[2*f]+=(x*(gl>>10))>>14;
            out[2*f+1]+=(x*(gr>>10))>>14;
            gl+=dl; gr+=dr;
        }
        v->phase=phase; v->a=a; v->b=b;
        v->left=l; v->right=r;
    }
    if(!layered) return;
    for(uint32_t f=0;f<2*frames;f++) out[f]=sg_amb_peak(out[f]);
    BR_IDLE_OUT_ZERO_CLEAR();
}
#if defined(__GNUC__)
__attribute__((noinline))
#endif
static void sg_ambience(int32_t *out,uint32_t frames,uint32_t master_q12)
{
    sg_bridge(out,frames,master_q12);
    /* Smooth the band and its effect tails together, upstream of the
     * field recordings. Full scale takes the original path. */
    static int prior;
    int cut=sg_amb.attenuation;
    if((prior || cut) && frames) {
        int gain=(127-prior)*258;
        int end=(127-cut)*258;
        int step=(end-gain)/(int)frames;
        for(unsigned i=0;i<frames;i++,gain+=step) {
            out[2*i]=out[2*i]*(gain>>3)>>12;
            out[2*i+1]=out[2*i+1]*(gain>>3)>>12;
        }
        prior=cut;
    }
    sg_mix_field(out,frames,master_q12);
}
