/* SPDX-License-Identifier: GPL-3.0-only */
#include "signe_timing_weights.h"

static unsigned sg_distance(int a,int b) { return a>b?a-b:b-a; }

/* The trained prior decodes recorded performances. Capture the pulse under the hand once,
 * even across a bar line. Later mutes and replies must preserve the player's timing. */
static unsigned sg_written(unsigned scene,unsigned lane,unsigned step)
{
    const sg_record *r=&sg_records[scene];
    return (r->kick|(lane?r->bass:r->keys))>>step&1;
}
static unsigned sg_accent(unsigned at,unsigned lane)
{
    unsigned p=lane?0:1;
    if(!br_part[p].sound.mute && br_part[p].sound.level && (br_part[p].step[at]&BR_STEP_ON))
        return 1;
    return !br_part[3].sound.mute && br_part[3].sound.level &&
        (br_part[3].step[at]&((at&3)?3u:7u));
}

/* Score the player's placement against the nearest swung subdivision.
 * First decision on key-down, then listen again as the surrounding
 * notes arrive. Only the copy that goes to the band moves. Keeping an
 * early attack on its own side of the boundary preserves pickups, even
 * at the head of a sixteen-bar line. No audio interrupt work. */
static unsigned sg_resolve(const sg_phrase *p,unsigned i,unsigned scene,unsigned lane,uint32_t accents)
{
    const sg_hit *h=&p->hit[i];
    unsigned time=256*h->step+h->phase;
    unsigned step=(p->first+((time+128)>>8))&15;
    int e=(int8_t)h->phase, d=sg_distance(e,0);
    int cap=br_clip(128-d,0,52);
    int same=0,side=0,roll=0,close=0,repeat=0,triple=0;
    /* Look past a whole chord. A fourth key at the same timestamp
     * must not hide the clearance to the next independent strike. */
    unsigned last=i;
    while(last+1<p->count && p->hit[last+1].step==h->step &&
          p->hit[last+1].phase==h->phase) ++last;
    for(unsigned j=i>2?i-2:0;j<p->count && j<=last+2;j++) if(j!=i) {
        const sg_hit *other=&p->hit[j];
        unsigned gap=sg_distance(time,256*other->step+other->phase);
        if(gap && gap<3u*cap) cap=gap/3;
        if(gap<175) {
            roll=1;
            if(gap<64) close=1;
            continue;
        }
        if(sg_distance(gap,341)<45 || sg_distance(gap,683)<45) triple=1;
        int offset=(int8_t)other->phase;
        same+=sg_distance(offset,e)<19;
        side+=offset*e>0 && sg_distance(offset,0)>17;
        if(other->note==h->note) repeat=1;
    }
    unsigned beat=(time+256*p->first)&1023;
    int third=sg_distance(beat,341)<42 || sg_distance(beat,683)<42;
    int anchor=12*(sg_written(scene,lane,step)^((accents>>i)&1));
    int8_t x[]={
        16,d/8,d>48?(d-48)/4:0,sg_accents[scene][lane][step&3],anchor,
        12*third,12*roll,12*close,8*(same>2?2:same),5*side,
        12*repeat,12*(lane==0),12*(same>=2),12*(d<20),12*(third && triple)
    };
    _Static_assert(sizeof x==sizeof sg_timing[0],"Local placement input count");
    int sum=3+6*anchor;
    for(unsigned j=0;j<sizeof x;j++) sum+=x[j]*sg_timing[scene][j];
    int pull=br_clip(sum/6-32,0,112);
    int move=br_clip(d*pull>>7,0,cap);
    return h->phase+(e<0?move:-move);
}

static unsigned sg_placed(unsigned i)
{
    return sg_resolve(&sg.take,i,sg_user.selected,sg_kept(),sg.accents);
}
