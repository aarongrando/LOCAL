/* SPDX-License-Identifier: GPL-3.0-only */
/* Two beats at a time. The same slot of the preceding bar supplies the
 * prior rhythm. The other hand can change it before the bar is printed.
 * One plus two base-six digits travels with the bar through REC. */
#include "signe_bass_weights.h"

static unsigned sg_bass_cue(const sg_bar *b,unsigned from)
{
    unsigned n=0,on=0;
    if(b->played) for(unsigned i=from;i<from+8;i++) {
        unsigned raw=b->pitch[i];
        if(raw==SG_BAND_STEP || !(raw<128?raw:raw&63)) continue;
        if(i==from) on=1;
        n++;
    }
    return n?2-on+2*(n>=3):0;
}

static void sg_bass_plan(sg_bar *b,const sg_bar *previous,unsigned variant)
{
    int train=b->scene==SG_TRAIN;
    if(!train && b->scene!=SG_PORTER) return;
    unsigned home=train?2+6*3:3+6*1;
    unsigned old=previous->detail.bass?previous->detail.bass-1:home;
    unsigned phase=b->detail.form&3;
    if(!b->drift || !b->clock) {
        b->detail.bass=1+home;
        return;
    }
    unsigned choice=0;
    for(unsigned half=0;half<2;half++) {
        unsigned prior=half?old/6:old%6;
        unsigned cue=sg_bass_cue(b,8*half);
        const uint8_t *row=sg_bass_weights[train][6*half+prior][cue];
        unsigned w[6],total=0;
        /* Keep the head of a pair of bars recognisable. Give the answer
         * a different ending after a repeat.
         * The last half-bar before a return needs a little air. */
        for(unsigned i=0;i<6;i++) {
            unsigned v=row[i];
            if(i==prior && b->drift<64) v+=v*(64-b->drift)/64;
            if(i>=4) v=v*72/(train?64:108);
            if(i==1 && !half) v=0;
            if(i==0) v/=train?4:3;
            if(i==(half?home/6:home%6)) v+=train?86:50;
            if(half && phase==3 && i>=4) v/=4;
            if(half && !(phase&1) && choice==old%6 && i==prior) v=0;
            total+=w[i]=v;
        }
        unsigned seed=sg_seed(b->scene)+variant*113+b->clock*43+half*367+cue*31;
        if(!total) { choice+=half?6:3; continue; }
        unsigned pick=sg_roll(seed)%total,i=0;
        while(pick>=w[i]) pick-=w[i++];
        if(!half && (phase&1) && b->drift<88) i=prior;
        choice+=half?6*i:i;
    }
    b->detail.bass=choice+1;
}

/* A# minor, F# major, C# major, G# suspended. */
static const int8_t sg_sub_root[]={-3,-7,0,-5};
static void sg_bass_play(const sg_bar *b,unsigned start,int base)
{
    /* Ring, enter late, answer early, answer late, drive, anticipate.
     * Beat, strength and time in sixteenths of a step. The kick and
     * piano stay on their own clocks. Keep the sub below the shells. */
    static const uint8_t hit[3][6][3][3]={
        {
            {{0,94,78}}, {{3,88,46}},
            {{0,96,29},{3,84,38}}, {{0,96,44},{6,72,15}},
            {{0,95,20},{2,69,13},{4,88,37}},
            {{0,96,34},{3,73,17},{6,84,20}}
        },{
            {{0,91,68}}, {{2,98,55}},
            {{0,85,19},{2,99,54}}, {{0,92,39},{6,98,22}},
            {{0,87,19},{2,99,23},{4,82,32}},
            {{0,86,21},{3,94,27},{6,98,22}}
        },{
            {{0,97,102}}, {{2,100,58}},
            {{0,99,68},{5,67,24}}, {{2,103,57},{6,72,20}},
            {{0,100,33},{3,69,21},{6,91,26}},
            {{0,98,51},{4,73,19},{7,87,13}}
        }
    };
    unsigned train=b->scene==SG_TRAIN,code=b->detail.bass-1;
    if(train && !(b->detail.tail.accent&SG_LEGACY)) ++train;
    unsigned phase=b->detail.form&3;
    for(unsigned half=0;half<2;half++) {
        unsigned shape=half?code/6:code%6;
        for(unsigned j=0;j<3;j++) {
            const uint8_t *n=hit[train][shape][j];
            if(!n[1]) break;
            int pitch=base;
            if(train==1) {
                pitch-=3;
                if(half && phase==3 && n[0]>=4) pitch+=7;
                else if(half && phase==2 && !j) pitch+=10;
            } else if(train==2) {
                pitch+=sg_sub_root[phase];
                if(half && n[0]>=4 && (phase&1)) pitch+=7;
                else if(n[0]==5 && phase==3) pitch+=7;
            } else if(half) {
                /* D stays under most of the vamp. The piano's Gmaj7
                 * can sit on B or low G. Leave the walk to older REC. */
                if(phase==2 && shape!=1) pitch-=7;
                else if(phase==1 && shape==3) pitch-=3;
            }
            sg_note(0,start+8*half+n[0],pitch,n[1],n[2],0);
        }
    }
}
