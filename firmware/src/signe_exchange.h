/* SPDX-License-Identifier: GPL-3.0-only */
/* Interpret a whole performance once when preparing the answering bar.
 * No persistent state, DSP work or writes to the player's notes. */
#include "signe_exchange_weights.h"

typedef struct {
    uint16_t room;
    uint8_t count, entry, gate, late;
    int8_t rise;
} sg_gesture;

static int sg_contour(int x) { return 3*br_clip(x,-6,6); }

static sg_phrase sg_heard;
static uint8_t sg_heard_extra[SG_STRIKES],sg_bars;

/* A gate counts straight sixteenths. Locate an attack within its
 * swung pair before comparing a release to the next first attack. */
static unsigned sg_when(unsigned cell,unsigned phase,unsigned swing)
{
    return 256*cell+phase+(((cell&1?256-phase:phase)*swing+64)>>7);
}
static unsigned sg_extent(const sg_phrase *p,unsigned scene,unsigned extra,int sizing)
{
    if(!p->count) return 0;
    unsigned swing=sg_records[scene].swing;
    unsigned start=sg_when(p->first,p->hit[0].phase,swing);
    unsigned end=start;
    for(unsigned i=0;i<p->count;i++) {
        const sg_hit *h=p->hit+i;
        unsigned more=i+1==p->count?extra:p==&sg.take?sg_extra()[i]:0;
        unsigned off=sg_when(p->first+h->step,h->phase,swing)+16*sg_duration(h->gate,more);
        /* A hold of at least one beat gets a full step to lift at the
         * seam. Discount only that finger when sizing, never its gate
         * on playback or another finger's deliberate short strike. */
        if(sizing && h->gate>=64) off-=192;
        if(end<off)end=off;
    }
    return end>start?end-start:0;
}
static unsigned sg_span(const sg_phrase *p,unsigned scene,unsigned extra)
{
    if(!p->count) return 1;
    const sg_hit *last=p->hit+p->count-1;
    /* Allow a quarter of a step for lifting a finger on the join.
     * The onset floor below still counts every new attack. */
    unsigned bars=(sg_extent(p,scene,extra,1)+4095-64)>>12;
    /* Never place the last attack ahead of its neighbour in the
     * same cell, including when the two phases straddle zero. */
    return bars>(last->step>>4)?bars:1+(last->step>>4);
}
static unsigned sg_phrase_bars(void)
{
    const sg_track *t=&sg_tracks[sg_kept()];
    if(t->count) return t->bars;
    if(!sg.take.count) return 1;
    unsigned bars=sg_span(&sg.take,sg_user.selected,sg_extra()[sg.take.count-1]);
    return (bars+1)&~1u;
}
/* Elapsed from the first key, independent of the four-bar audio ring.
 * A pickup keeps its beat. A rest at the end of a pair costs no notes. */
static unsigned sg_elapsed(void)
{
    return sg.take.hit[sg.take.count-1].step+sg.since;
}
static unsigned sg_live_bar(void)
{
    return (sg.take.first+sg_elapsed())>>4;
}

/* The history starts on a key, not necessarily at the start of a bar.
 * Rotate around the actual downbeat. The end of a pickup may precede
 * the first stored key, including after wrapping the 16-bar history. */
static unsigned sg_time(const sg_phrase *p,unsigned i,unsigned origin,unsigned cycle)
{
    unsigned t=p->hit[i].step+origin;
    return t>=cycle?t-cycle:t;
}
static uint16_t sg_air(const sg_phrase *p,unsigned cycle,unsigned origin,unsigned late)
{
    /* All attacks, even several in one cell, reserve their own space.
     * Look through the bar line in both directions. A held pickup at
     * step 15 can still be sounding at the beginning of this bar. */
    unsigned period=cycle*16;
    unsigned room=65535;
    for(unsigned i=0;i<p->count;i++) {
        unsigned time=sg_time(p,i,origin,cycle)*16+(p->hit[i].phase>>4);
        unsigned gate=sg_duration(p->hit[i].gate,p==&sg_heard?sg_heard_extra[i]:0);
        unsigned release=gate<12?12:gate;
        for(unsigned t=0;t<16;t++) {
            unsigned elapsed=period+t*16+late-time;
            if(elapsed>=period) elapsed-=period;
            if(elapsed<release || period-elapsed<12) room&=~(1u<<t);
        }
    }
    return room;
}
static sg_gesture sg_listen(const sg_phrase *p,unsigned cursor,unsigned scene)
{
    sg_gesture g={0};
    if(!p->count) return g;
    unsigned cycle=16*(p==&sg_heard?sg_bars:sg_span(p,scene,0));
    unsigned origin=(p->first+cycle-16*cursor)%cycle;
    unsigned lead=0;
    while(lead<p->count && p->hit[lead].step+origin<cycle) ++lead;
    int first=0,last=0,from=0,to=0,prior=0,tail=0;
    int repeat=0,travel=0,centre=0;
    unsigned n=0,rapid=0,strong=0,total=0,held=0,edge=0,space=0,opening=0;
    unsigned prev=0,finish=0;
    int lag=0;
    for(unsigned i=0;i<p->count;i++) {
        int key=p->hit[i].note;
        centre+=(key-p->hit[0].note)*3;
        if(i) {
            int d=key-p->hit[i-1].note;
            repeat+=!d;
            travel+=d<0?-d:d;
        }
    }
    for(unsigned j=0;j<=p->count;j++) {
        unsigned i=lead+j;
        if(i>=p->count) i-=p->count;
        int end=j==p->count;
        const sg_hit *h=end?0:&p->hit[i];
        unsigned t=end?16:sg_time(p,i,origin,cycle);
        unsigned length=end?0:br_clip(h->gate,1,80);
        total+=length;
        /* Include the last gap up to the bar line, even in a long line. */
        if(t>=16 && j!=n) { if(!end) tail=h->note; continue; }
        unsigned time=t<16?t*256+h->phase:4096;
        if((time>>4)>=edge+space) {
            space=(time>>4)-edge;
            opening=edge;
        }
        if(t>=16) { if(!end) prior=tail=h->note; continue; }
        if(!n) { first=t; from=h->note; }
        else if(time-prev<384) ++rapid;
        prev=time;
        to=h->note;
        last=t;
        finish=(time>>4)+h->gate;
        if(finish>edge) edge=finish;
        strong+=!(t&3u);
        held+=length;
        lag+=h->phase<128?h->phase:(int)h->phase-256;
        n++;
    }
    if(!n) return g;
    int history=n<p->count;
    int8_t x[]={
        16,br_clip(n,0,8)*4-12,(int)(held/(2*n))-12,
        (int)first*2-8,(int)last*2-16,16*history,
        sg_contour(tail-prior),sg_contour(to-from),
        br_clip(rapid,0,4)*5,(int)(total/(2*p->count))-12,16*strong/n,
        sg_contour(to-(history?prior:from)),
        (int)opening/8-16,(int)space/8-8,(finish<256?(256-(int)finish)/8:0)-8,
        repeat*16/p->count,travel*4/p->count,
        (centre-(centre<0?p->count-1:0))/p->count
    };
    _Static_assert(sizeof x==sizeof sg_exchange[0][0],"Local exchange input count");
    int y[4];
    for(unsigned k=0;k<4;k++) {
        int sum=32;
        for(unsigned j=0;j<sizeof x;j++) sum+=x[j]*sg_exchange[scene][k][j];
        y[k]=sum>>6;
    }
    g.count=br_clip((y[0]+4)>>3,0,3);
    g.entry=br_clip(y[1],0,30);
    g.rise=br_clip(y[2],-16,16);
    g.gate=br_clip((4*y[3]-5)/6,0,15);
    /* Follow a slight layback. Never displace a downbeat by an entire
     * subdivision, and never apply this offset to the player's track. */
    g.late=br_clip((lag/(int)n+8)/17,0,2);
    if(n>=9 || !g.count) { g.count=0; return g; }
    g.room=sg_air(p,cycle,origin,g.late);
    return g;
}
