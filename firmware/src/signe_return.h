/* SPDX-License-Identifier: GPL-3.0-only */
#include "signe_return_weights.h"

/* Place the three notes as a unit. The touch and exchange models have
 * already reserved all the player's attacks, holds and pickups. Leave
 * those untouched even if it means waiting another bar. Try the actual
 * spacing first, then a double-time version in a shorter breath. */
static int sg_quote(sg_recipe *b,const sg_line *line,unsigned player,
                    const sg_gesture *g,const sg_idea *a,int again)
{
    if(!g->room || !a->gap[0]) return 0;
    int keys=player==2, low=keys?2:11, hand=-1;
    const int8_t *w=sg_rank[b->scene];
    const sg_role *m=&sg_models[b->scene][player];
    for(int i=0;i<16;i++) if(line->degree[i]) hand=line->degree[i]-1;
    /* In the empty half of a pair resolve against the call itself. */
    if(hand<0) hand=a->note[2];
    int best=-30000, degree=0, first=0, mid=0, last=0;
    for(int half=0;half<2 && !degree;half++) {
        int u=(a->gap[0]+half)>>half,v=u+((a->gap[1]+half)>>half);
        unsigned span=(2u<<v)-1;
        for(int t=0;t+v<16;t++) {
            if(((g->room>>t)&span)!=span) continue;
            int score=w[21+(t&3)]+w[25+((t+v)&3)]+sg_onset(m,line,t)/4;
            score-=(int)sg_distance(2*t,g->entry)*6;
            /* The chord, colour of each part, landing against the hand
             * and an extension between two stable tones all count. */
            for(int p=low;p<=low+14;p++) {
                int q=p+a->note[1]-a->note[0],r=p+a->note[2]-a->note[0];
                if(q<low || r<low || q>low+14 || r>low+14) continue;
                int s=score+w[29+(p+21-hand)%7]+w[36+(r+21-hand)%7];
                int prev=0;
                for(int j=0;j<3;j++) {
                    int step=t+(j?j==1?u:v:0),k=j?j==1?q:r:p;
                    int chord=b->scene==SG_PORTER && step>=8?3:sg_records[b->scene].changes[0];
                    s+=w[7*j+(k+7-chord)%7]+sg_interval(m,k,low,chord,hand,prev)/5;
                    s-=(int)sg_distance(k,low+7)*3;
                    prev=k;
                }
                /* First let people recognise their own notes. A later
                 * return can set the same intervals against a new chord. */
                int shift=(p+21-a->note[0])%7;
                if(!shift) s+=again?-45:62;
                if(s>best) {
                    best=s; degree=p-low+1; first=t; mid=t+u; last=t+v;
                }
            }
        }
    }
    if(!degree) return 0;
    int gate=g->gate;
    /* Don't let the answering instrument ring across the next hand. */
    int end=last+1;
    while(end<16 && (g->room&(1u<<end))) ++end;
    int space=end-last;
    if(mid-first<space) space=mid-first;
    if(last-mid<space) space=last-mid;
    b->twist[0]=SG_SHARED+16*g->late+br_clip(gate,0,(space*16-8)/6);
    b->bar=(keys<<4)|degree;
    b->twist[1]=(first<<4)|(b->twist[1]&15);
    b->twist[2]=(mid<<4)|(degree+a->note[1]-a->note[0]);
    b->twist[3]=(last<<4)|(degree+a->note[2]-a->note[0]);
    return 1;
}
