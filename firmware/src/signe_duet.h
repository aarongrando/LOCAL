/* SPDX-License-Identifier: GPL-3.0-only */
#include "signe_exchange.h"
/* One independently fitted model per place, with a row for each part the
 * player can keep. Only the foreground bar planner runs this code. */
static int sg_onset(const sg_role *m,const sg_line *line,unsigned t)
{
    const int8_t *w=m->time;
    int score=w[t]+w[16+(t&3)];
    for(unsigned j=0;j<8;j++) if(line->degree[(t+j+12)&15]) score+=w[20+j];
    /* A stale gate in an erased slot must never hide a rest. */
    int held=0;
    for(unsigned d=1;d<16;d++) {
        unsigned i=(t+16-d)&15;
        if(line->degree[i] && line->length[i]>16*d) { held=1; break; }
    }
    if(held) score+=w[28];
    /* Prefer the gaps. A strong enough accent can still play in unison. */
    if(held || line->degree[t]) score-=80;
    return score;
}

static int sg_interval(const sg_role *m,int p,int low,int chord,int hand,int last)
{
    const int8_t *w=m->pitch;
    int c=(p+7-chord)%7, delta=p-last;
    int score=w[c]+w[7+(p+28-hand)%7]+w[14+p-low];
    if(!last) score+=w[38+c];
    else if(delta>=-4 && delta<=4) score+=w[29+delta];
    return score;
}

/* Print at most three step/degree pairs into the unused bits of a one-bar
 * recipe. REC plays the actual answer, even if the model or the hand changes.
 * bar bit 4 selects Keys. A zero degree code means no note. */
static void sg_answer(sg_recipe *b,const sg_line *line,unsigned player,const sg_role *m,
                      const sg_gesture *g,unsigned chord)
{
    unsigned keys=player==2;
    int low=keys?2:11;
    /* A phrase has a recognisable pickup. At ordinary Drift, keep
     * its rhythm and opening while only the resolution can move.
     * Past halfway, let successive answers displace the rhythm too. */
    unsigned turn=line->round>>1, shape=257u*(b->twist[1]&15);
    unsigned seed=sg_roll(shape+(b->drift>63?turn:0));
    unsigned tail=sg_roll(shape+turn);
    unsigned spread=4+b->drift/2;
    int16_t score[16];
    unsigned chosen=0, hand=0;
    for(unsigned t=0;t<16;t++) {
        score[t]=sg_onset(m,line,t)+(int)(sg_roll(seed+t)%spread);
        if(line->degree[t]) hand=line->degree[t];
    }
    unsigned count=m->count;
    if(g) {
        /* A tagged empty answer leaves this part silent. Otherwise a
         * bar containing only a tie would summon the stock melody. */
        b->twist[0]=SG_EXCHANGE|(g->late<<4)|g->gate;
        b->bar=keys<<4;
        count=g->count;
    }
    if(!hand) return;
    unsigned previous=0;
    for(unsigned j=0;j<count;j++) {
        unsigned at=16;
        int best=-10000;
        for(unsigned t=0;t<16;t++) {
            int value=score[t];
            if(g) {
                if(!(g->room&(1u<<t)) || (j && t<previous+2)) continue;
                int distance=(int)t*2-(j?(int)previous*2+7:g->entry);
                value-=(distance>0?distance:-distance)*12;
            }
            if(value>best) { best=value; at=t; }
        }
        if(at==16) { count=j; break; }
        previous=at;
        chosen|=1u<<at;
        score[at]=-10000;
        for(unsigned d=1;d<=3;d++) {
            int cost=d==1?100:d==2?42:12;
            score[(at+16-d)&15]-=cost;
            score[(at+d)&15]-=cost;
        }
    }
    int last=0, first=0;
    unsigned j=0;
    for(unsigned t=0;t<16;t++) {
        if(line->degree[t]) hand=line->degree[t];
        if(!(chosen&(1u<<t))) continue;
        int k=(int)hand-1+(player?7:0), best=-10000, degree=0;
        /* The second half of the Porter bar moves from D to G. */
        if(g && b->scene==SG_PORTER && t>=8) chord=3;
        unsigned closing=j+1==count;
        unsigned draw=closing && (!g || j)?tail:seed;
        /* Keep the answer in its instrument's register. Favour a shell
         * tone for keys and let the lead use extensions freely. */
        for(int p=keys?5:14;p<=(keys?12:23);p++) {
            int s=sg_interval(m,p,low,chord,k,last);
            if(g) {
                /* Voice the opening and resolution together, relative to
                 * the line's register. A pickup gets a passing tone. */
                int rise=br_clip(2*g->rise,-16,16);
                int aim=(keys?36:74)+(!j?-rise/2:closing?rise/2:0);
                int distance=p*4-aim;
                /* The single-bar keyboard prior otherwise strongly prefers
                 * repeating the same shell, regardless of the pickup. */
                if(keys) s/=2;
                s-=(distance>0?distance:-distance)*16;
                if(last && p==last && (rise>4 || rise< -4)) s-=40;
            }
            s+=(int)(sg_roll(draw+32+16*t+p)%(spread*7/4));
            int c=(p+7-(int)chord)%7;
            if(keys && c!=2 && c!=6) {
                if(g) s-=c==0 || c==4?0:20;
                else s-=42;
            }
            if(!keys && closing) {
                /* Let the last note land on the chord or echo the
                 * opening. Leave the model room for an extension. */
                if(!c || c==2 || c==4) s+=17;
                if(j==2 && p==first && p!=last) s+=22;
                if(last && (p>last+4 || p<last-4)) s-=25;
            }
            if(p==k || p==k+1 || p==k-1) s-=24;
            if(s>best) { best=s; degree=p; }
        }
        unsigned code=degree-low+1;
        if(!j) {
            first=degree;
            b->bar=(keys<<4)|code;
            b->twist[1]=(b->twist[1]&15)|(t<<4);
        } else b->twist[j+1]=(t<<4)|code;
        last=degree;
        ++j;
    }
}

/* Read-only JCP probe. Use local copies so the transport, the user's phrase
 * and the next scheduled bar are all untouched. */
static void sg_probe_touch(unsigned scene,unsigned lane,uint8_t *out);
static void sg_probe_song(unsigned scene,unsigned example,uint8_t *out);
static int sg_quote(sg_recipe *b,const sg_line *line,unsigned player,
                    const sg_gesture *g,const sg_idea *a,int again);
static unsigned sg_display_read(unsigned index,uint8_t *out);
static unsigned sg_probe_answer(unsigned index,uint8_t *out)
{
    if(index>=60) return sg_display_read(index,out);
    unsigned player=index%3, scene=index/3%SG_SCENES;
    if((index>=12 && index<24) || index>=36) {
#ifdef FM1_DEVICE
        uint32_t start=fm1_ticks();
#endif
        if(index<24) sg_probe_touch(scene,player,out);
        else if(index>=48) sg_probe_song(scene,player,out);
        else {
            /* Four decisions after the opening. Same contour, with
             * space, a sustained landing or a busier rhythm. */
            sg_bar b={.scene=scene,.weight=72,.drift=37,.clock=8};
            for(unsigned i=0;i<4;i++) {
                sg_section(&b,&b,player==2?5:2,player==1?72:24,109);
                out[i]=b.detail.form>>2;
                b.clock+=3;
            }
        }
#ifdef FM1_DEVICE
        return fm1_ticks()-start;
#else
        return 0;
#endif
    }
    const sg_line line={.on=1,.round=1,.degree={[0]=3,[3]=5,[6]=6},.length={[0]=26,[3]=22,[6]=36}};
    sg_recipe b={.scene=scene,.key=6,.weight=72,.drift=37};
    sg_pattern(&b,0);
#ifdef FM1_DEVICE
    uint32_t start=fm1_ticks();
#endif
    static const sg_phrase phrase={.count=3,.hit={{0,0,2,26},{3,0,4,22},{6,0,5,36}}};
    sg_gesture g=sg_listen(&phrase,0,scene);
    if(index>=24) {
        const sg_idea a={{4,7,5},{2,2}};
        sg_quote(&b,&line,player,&g,&a,1);
    } else sg_answer(&b,&line,player,&sg_models[scene][player],&g,sg_harmony(b));
#ifdef FM1_DEVICE
    uint32_t elapsed=fm1_ticks()-start;
#else
    uint32_t elapsed=0;
#endif
    out[0]=b.bar;
    for(unsigned i=1;i<4;i++) out[i]=b.twist[i];
    return elapsed;
}
