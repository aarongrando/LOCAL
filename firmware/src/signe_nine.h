/* SPDX-License-Identifier: GPL-3.0-only */
/* The device has three simultaneous melodic voices. The score supplies
 * their entrances, harmony and hooks. Use the learned rows of the three
 * actual instruments to phrase the answers. Keep both hands and written
 * chords intact. One byte identifies this casting in a recorded bar. */
#include "../../tools/signe/band/signe_nine_weights.h"
static unsigned sg_four(const uint8_t *table,unsigned i)
{
    return table[i>>1]>>((i&1)*4)&15;
}
static unsigned sg_nine_role(unsigned cast,unsigned p)
{
    return p*3+(cast/(p==0?1:p==1?3:9))%3;
}
static int sg_nine_interval(int note,int base,int chord)
{
    static const uint8_t scale[]={0,0,1,1,2,3,3,4,4,5,5,6};
    return note?(scale[(note+120-base)%12]+7-chord)%7:7;
}
static int sg_nine_pitch(unsigned row,int key,int hand,int prev,int note,int beat,
                         int chord,int target,unsigned roll)
{
    /* Local contour, the previous reply and the note over it. Keep
     * answers within a third of the original melody. */
    unsigned root=sg_nine_root[row>>3]>>(row&7)&1;
    unsigned contour=sg_nine_interval(prev,key,chord)+8*root;
    int play=sg_nine_interval(hand,key,chord);
    int best=-128,choice=note;
    for(int x=0;x<7;x++) {
        int n=key+sg_pitch(chord+x);
        n+=12*((note+126-n)/12-10);
        int jump=n-note,pc=(n+120-hand)%12;
        if(jump>4 || jump< -4 || (hand && (pc==1 || pc==11))) continue;
        int score=sg_four(sg_nine_degree,(row*2+!prev)*7+x)
                 +sg_four(sg_nine_turn,(contour*2+beat)*7+x)
                 +sg_four(sg_nine_hand,play*7+x)
                 +(int)(roll&7);
        roll>>=3;
        if(n==note) score+=4;
        if(beat && (x&1)) score-=6;
        if(n<target-9 || n>target+9) score-=5;
        if(hand && !pc) score-=4;
        if(score>best) { best=score; choice=n; }
    }
    return choice;
}

static SG_SCORE_CALL void sg_nine_answer(const sg_bar *b,unsigned block,unsigned parts)
{
    unsigned cast=b->detail.cast-1,player=cast/27,h=sg_nine_role(cast,player);
    unsigned first=b->scene*9;
    int key=sg_records[b->scene].tonic+b->key-6;
    unsigned start=16*block;
    for(unsigned p=0;p<3;p++) if((parts&(1u<<p)) && p!=player) {
        unsigned id=sg_nine_role(cast,p),row=first+id;
        int rating=sg_nine_base[row]-sg_nine_base[first+h]+(int)sg_four(sg_nine_relative,first+h)-8;
        unsigned was=0,hand=0,end=0;
        int last=-1,prev=0;
        for(unsigned t=0;t<16;t++) {
            unsigned step=br_part[p].step[start+t],raw=b->pitch[t];
            int attack=0;
            if(b->played && raw!=SG_BAND_STEP && sg_performer(raw)==player) {
                unsigned n=raw<128?raw:raw&63;
                if(n) {
                    hand=raw<128?n:n+24;
                    end=16*t+sg_duration(b->gate[t],b->detail.extra);
                    attack=1;
                }
            }
            if(16*t>=end) hand=0;
            if(!(step&BR_STEP_ON)) continue;
            unsigned gap=1;
            while(t+gap<16 && !br_part[p].step[start+t+gap]) gap++;
            int beat=(t&3)==0,action=attack?2:hand?1:0;
            int d=(int)t-last,r=last<0?6:d>=8?5:d>=5?4:d-1;
            int pulse=(int)sg_four(sg_nine_pulse,row*16+t)
                     +sg_four(sg_nine_gap,((t&3)*7+r)*3+action)
                     +sg_four(sg_nine_response,row*3+action)-30;
            unsigned play=sg_four(sg_nine_play,(row*8+h-(h>id))*2+was);
            unsigned odds=sg_nine_odds[play];
            unsigned roll=sg_roll(b->twist[1]+b->bar*53u+row*149u+t*937u+cast*37u);
            int note=BR_STEP_NOTE(step),vel=BR_STEP_VEL(step);
            unsigned chord=step&BR_STEP_CHORD_MASK;
            unsigned length=br_seq_synth_length[p][start+t];
            int hook=p==2 && b->twist[0]==SG_SONG;
            if(!chord && !hook && last>=0 && !beat && attack && gap<4 &&
               pulse<0 && (roll&255)>odds) {
                /* Leave a hole for a closely doubled attack. Never cut
                 * the first entry of a voice or change the pulse. */
                br_part[p].step[start+t]=0;
                br_seq_synth_length[p][start+t]=0;
                continue;
            }
            if(!chord && !hook && p && !beat && b->drift && (roll&127)<b->drift) {
                int harmony=sg_chord_at(b,t);
                note=sg_nine_pitch(row,key,hand,prev,note,beat,harmony,sg_nine_center[row],roll>>7);
            }
            int offset=(int)sg_four(sg_nine_accent,2*row+beat)-8+rating/2+br_clip(pulse,-4,4);
            vel=br_clip(vel+br_clip(offset,-9,9),1,127);
            if(!hook && length && length<16*gap) {
                int bin=gap<=2?0:gap<=4?1:gap<=8?2:3;
                int a=last<0?2:(d<=2);
                int gate=gap*(1+sg_four(sg_nine_duration,(row*3+a)*4+bin))+sg_nine_tail[gap-1];
                length=br_clip((3*(int)length+gate+2)/4,1,16*gap-1);
            }
            sg_note(p,start+t,note,vel,length,chord);
            last=t; prev=note; was=1;
        }
    }
}
