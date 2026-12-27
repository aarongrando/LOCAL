/* SPDX-License-Identifier: GPL-3.0-only */
#include "signe_song_weights.h"
#include "signe_line_weights.h"

/* A phrase decision is made on the opening of each two-bar line. The
 * second bar inherits it, including when it was only a forecast. The four
 * places share a way of moving through ideas but have separate fits. */
enum { SG_STAY, SG_ALTERNATE, SG_RECALL, SG_NEW };
static unsigned sg_choice(const uint8_t *w,unsigned n,unsigned seed)
{
    unsigned sum=0,k=0;
    for(unsigned i=0;i<n;i++) sum+=w[i];
    if(!sum) return n/2;
    unsigned pick=sg_roll(seed)%sum;
    while(pick>=w[k]) pick-=w[k++];
    return k;
}
static unsigned sg_move(const sg_bar *b,const sg_bar *prev,unsigned input,unsigned seed)
{
    unsigned section=b->detail.form>>2;
    unsigned edge=section!=(prev->detail.form>>2);
    unsigned visit=(prev->course.seen>>section)&1;
    unsigned run=prev->course.run;
    unsigned history=run>=3?3:run==2?1:prev->course.alternate?2:0;
    unsigned c=8*edge*(1+visit)+4*(section==SG_FULL)+history;
    const uint8_t *w=sg_moves[b->scene][c];
    if(!prev->course.run || input!=prev->course.input) return SG_NEW;
    if(run>=3+(b->drift<45) && !edge) return SG_ALTERNATE;
    return sg_choice(w,4,seed);
}

/* Track four distinct identities, recently heard first. A section can
 * find the same opening even after several intervening turns. Empty
 * places in the bank have their own written voices until we hear more. */
static void sg_choose_theme(sg_bar *b,const sg_bar *prev,const sg_theme *bank,
                            unsigned input,unsigned seed)
{
    sg_course *c=&b->course;
    *c=prev->course;
    unsigned section=b->detail.form>>2, bit=1u<<section;
    if(c->run && (b->detail.form&1)) return;
    unsigned move=sg_move(b,prev,input,seed);
    if(!c->run) c->order=0xe4;
    unsigned id=c->order&3;
    if(!c->run && !input) {
        /* On the first pulse after a restart there may be a familiar
         * idea here even while the new hand stays on a single key. */
        for(unsigned i=1;i<SG_THEMES;i++) if(bank[i].weight>bank[id].weight) id=i;
    } else if(input && section==SG_FULL && !(c->seen&bit)) id=input&3;
    else if(move==SG_NEW) {
        if(input!=c->input) id=input&3;
        else {
            int best=-1;
            /* A different human idea gets priority over an unoccupied
             * voice. Once all four have played, favour the oldest. */
            for(unsigned k=1;k<4;k++) {
                unsigned n=(c->order>>(k*2))&3;
                int score=(!(c->seen&(16u<<n))?96:0)+k*5+bank[n].weight;
                if(score>best) { best=score; id=n; }
            }
        }
    } else if(move==SG_ALTERNATE) id=(c->order>>2)&3;
    else if(move==SG_RECALL) {
        id=!(b->detail.form&3) && (c->seen&bit)?(c->theme>>(section*2))&3:
           (c->order>>(bank[c->order>>6].weight && (seed&1)?6:4))&3;
    }
    /* A fresh invitation always wins. At a full-band return, choose
     * the phrase the hand has actually reinforced. Empty slots can
     * supply contrast, but shouldn't displace a remembered chorus. */
    unsigned strong=0;
    for(unsigned i=1;i<SG_THEMES;i++)
        if(bank[i].weight>bank[strong].weight) strong=i;
    if(c->run && input==c->input && b->drift<24 && bank[c->order&3].weight)
        id=c->order&3;
    else if(c->run && input==c->input && !(b->detail.form&3) &&
       section==SG_FULL && (c->seen&bit) && bank[strong].weight>=9)
        id=strong;
    else if(!bank[id].weight && bank[strong].weight && input==c->input &&
            (section==SG_FULL || (b->drift<64 && c->run<2))) id=strong;
    c->alternate=c->run && id==((c->order>>2)&3) && (c->seen&(16u<<id));
    if(input && input!=c->input) c->entry[input&3]=0;
    c->input=input;
    c->run=id==(c->order&3)?br_clip(c->run+1,1,255):1;
    unsigned order=id,at=2;
    for(unsigned i=0;i<8;i+=2) {
        unsigned n=(c->order>>i)&3;
        if(n!=id) { order|=n<<at; at+=2; }
    }
    c->order=order;
    if(!(c->seen&bit) || (section!=(prev->detail.form>>2) && move==SG_NEW))
        c->theme=(c->theme&~(3u<<(2*section)))|(id<<(2*section));
    c->seen|=bit|(16u<<id);
}

/* Short score fragments for an empty chair. The first two intervals
 * and the rhythm belong to one voice. The last beat and the second bar
 * are composed against the player's line. */
static const sg_idea sg_heads_by_place[SG_SCENES][SG_THEMES]={
    {{{4,6,5},{3,1}},{{2,2,4},{2,3}},{{6,5,2},{2,2}},{{2,4,3},{3,3}}},
    {{{2,1,4},{2,4}},{{4,3,1},{3,2}},{{1,2,5},{2,5}},{{4,1,2},{4,1}}},
    {{{4,2,1},{5,4}},{{2,3,6},{3,5}},{{0,4,3},{6,3}},{{5,4,1},{4,5}}},
    {{{5,5,7},{2,3}},{{2,4,2},{3,1}},{{5,3,2},{1,3}},{{2,2,1},{3,2}}}
};

static int sg_stepwise(int value)
{
    /* A bass octave is a gesture of its own. Folding it to a unison
     * would turn the lead into another ticking percussion part. */
    if(value && !(value%7)) return value<0?-7:7;
    while(value>4) value-=7;
    while(value< -4) value+=7;
    return value;
}
static int sg_key_at(const sg_line *line,unsigned at)
{
    for(unsigned i=0;i<16;i++) {
        unsigned n=line->degree[(at+16-i)&15];
        if(n) return n-1;
    }
    return -1;
}

/* A lead can sustain over a moving bass. Choose the key of the whole
 * head at once, with the interval model scoring every anchor. The two
 * flanking notes count most. Keep the same head through the answer. */
static int sg_register(const sg_bar *b,const sg_line *line,unsigned lane,
                       int *t,int *d,unsigned n)
{
    int best=-10000,first=16;
    const sg_role *m=&sg_models[b->scene][lane];
    for(int p=11;p<=25;p++) {
        int s=0;
        for(unsigned j=0;j<n;j++) {
            int hand=sg_key_at(line,t[j]);
            int root=sg_chord_at(b,t[j]);
            int k=p+d[j], chord=(k+14-root)%7;
            /* Two octave jumps can use the full register. In that
             * case preserve the three-note head, then fold its tail. */
            if(k<11 || k>25) { s=j==3?s-2048:-10000; break; }
            int tone=!chord || chord==2 || chord==4;
            int score=sg_interval(m,k,11,root,hand<0?root:hand,j?p+d[j-1]:0)/4;
            score+=tone?22:chord==3?-10:0;
            if(hand>=0) {
                int diff=(k+14-hand)%7;
                if(diff==2 || diff==4 || diff==5) score+=16;
                if(diff==1 || diff==6 || (lane && k==hand+7)) score-=18;
            }
            s+=score*(j==0 || j+1==n?2:1)-(int)sg_distance(k,17)*8;
            if(b->scene==SG_WOODS && k>18) s-=(k-18)*31;
        }
        if(s>best) { best=s; first=p; }
    }
    return first;
}

/* The head comes from a player. Complete its sentence one note at a
 * time. Look at both the overall direction and the most recent motion.
 * A landing has its own interval and duration distributions. Bias its
 * destination towards the sounding harmony without moving the head. */
static unsigned sg_direction(int x) { return 1+(x>0)-(x<0); }

static void sg_finish_line(sg_bar *b,const sg_line *line,int *t,int *d,int head,int n)
{
    unsigned phase=b->detail.form&3;
    /* Keep the first statement of each figure. Hudson has room for
     * a continuation only on its long bars. Never mark a learned
     * fourth note, a two-note answer or a rest. */
    if(n>head && b->clock>4 && b->drift>=12 && (phase || b->scene==SG_WOODS))
        b->ending=n-1;
    unsigned colour=sg_seed(b->scene)+(b->course.order&3)*43+t[2]*19+phase*7;
    if(b->drift>63) colour+=b->clock&24;
    for(int j=head;j<n;j++) {
        int end=j==n-1, last=d[j-1], step=t[j-1];
        unsigned change=end?SG_ENDING:SG_REPLY;
        unsigned seed=colour+31*j+11*(b->twist[1]&change);
        unsigned gap=br_clip(step-t[j-2],1,4);
        int delay=1+sg_choice(sg_line_time[end*4+gap-1],4,seed+89);
        if(b->scene==SG_WOODS) delay+=3;
        else if(delay==1 && b->scene!=SG_TRAIN && (end || gap>1)) delay=2;
        t[j]=br_clip(step+delay,step+1,14-2*(n-1-j));
        unsigned row=9*end+3*sg_direction(last-d[j-3])+sg_direction(last-d[j-2]);
        int hand=sg_key_at(line,t[j]), root=sg_chord_at(b,t[j]);
        uint8_t w[7];
        for(int i=0;i<7;i++) {
            int k=last+i-3,chord=(k+14-root)%7;
            int strength=sg_line_pitch[row][i];
            if(end && (!chord || chord==2 || chord==4)) strength*=3;
            if(hand>=0 && ((k-hand+14)%7==1 || (k-hand+14)%7==6)) strength/=3;
            if(i==3 && (end || last==d[j-2])) strength/=3;
            w[i]=k<11 || k>25?0:strength;
        }
        d[j]=last+(int)sg_choice(w,7,seed)-3;
    }
}

static void sg_lead(sg_bar *b,const sg_line *line,unsigned player,const sg_theme *bank)
{
    unsigned scene=b->scene, phase=b->detail.form&3, part=b->detail.form>>2;
    unsigned id=b->course.order&3, variant=b->twist[1]&15;
    const sg_theme *theme=bank+id;
    const sg_idea *head=theme->weight?&theme->head:&sg_heads_by_place[scene][id];
    unsigned slow=scene==SG_WOODS, hook=scene==SG_TRAIN;
    int reply=phase&1, hush=part==SG_RHYTHM, rise=part==SG_LIFT;
    b->twist[0]=SG_SONG;
    b->ending=0;
    b->bar=0;
    b->twist[1]=variant;
    b->twist[2]=b->twist[3]=0;
    if(hook && b->clock && !theme->weight && !b->course.input && b->drift<80 &&
       (part==SG_FULL || part==SG_VOICES)) {
        /* A simple bass pulse or one held chord still gets the tune.
         * A new idea or high Drift frees the lead to improvise. */
        unsigned quiet=part==SG_VOICES;
        /* The question stays put. In the second eight bars the reply
         * starts higher over the suspended chord and steps back down. */
        unsigned answer=reply && ((b->clock-1)&8)?4+phase/2:phase;
        const uint8_t *v=quiet?sg_train_line[phase&2]+2*reply:sg_train_line[answer];
        b->bar=v[0]&15;
        if(quiet) {
            /* At half time the opening notes fill two bars. Let
             * the higher ending land on the last chord. */
            b->twist[1]|=(v[0]&0x70)<<1;
            b->twist[2]=((v[1]&0x70)<<1)|(v[1]&15);
            b->detail.tail.accent=1;
        } else {
            b->twist[1]|=v[0]&240;
            b->twist[2]=v[1];
            b->twist[3]=v[2];
            b->detail.tail.note[0]=v[3];
            b->detail.tail.note[1]=0;
            b->detail.tail.accent=phase==1?3:5;
        }
        b->course.pitch=10+b->bar;
        return;
    }
    if(hush && !phase) {
        /* Let the last syllable of the previous line ring back on
         * the other side of the cut. It belongs to the outgoing hook. */
        if(hook && b->course.pitch && b->drift<80) {
            b->bar=br_clip((int)b->course.pitch-10,1,15);
            b->twist[1]|=2<<4;
            b->detail.tail.accent=SG_PERSONAL;
        }
        return;
    }
    int t[6],d[6];
    t[0]=0; d[0]=0;
    int n=theme->weight && theme->fourth?4:3;
    for(int j=1;j<n;j++) {
        int pitch=j<3?head->note[j]:theme->fourth&15;
        t[j]=j<3?t[j-1]+head->gap[j-1]:theme->fourth>>4;
        d[j]=d[j-1]+sg_stepwise(pitch-head->note[j-1]);
    }
    /* Leave a pickup and enough time to resolve even a long gesture. */
    if(t[n-1]>10) for(int j=1;j<n;j++) t[j]=(t[j]+1)/2+j-1;
    /* The player's rhythm appears displaced against the bass. Keep
     * this pickup through the answer, irrespective of the bass gaps. */
    int start=scene==SG_SURF?1:slow?0:2;
    if(((id^(variant>>3))&1) && !slow) start=0;
    for(int j=0;j<n;j++) t[j]+=start;
    /* Don't reharmonise a hook on every pass. Repeating the register
     * is as important to recognition as repeating its intervals. */
    /* Each learned figure gets an entrance pitch. Remember it across
     * contrasting sections so a return has its original register even
     * if the hand is now playing in a different octave. */
    int p=reply?b->course.pitch:0;
    if(theme->weight && b->drift<80 && b->course.entry[id]) p=b->course.entry[id];
    if(!p) p=sg_register(b,line,player,t,d,n);
    if(theme->weight) b->course.entry[id]=p;
    b->course.pitch=p;
    for(int j=0;j<n;j++) {
        d[j]+=p;
        while(d[j]<11) d[j]+=7;
        while(d[j]>25) d[j]-=7;
    }
    /* Echo the opening and change the landing, then leave a pocket
     * before the next entrance. A drop can quote just the pickup. */
    if(!b->clock) {
        /* Leave the player's first repeat exposed for half a bar. */
        n=2;
        t[1]=8+br_clip(t[1]-t[0],1,5);
        t[0]=8;
    } else if(hush || (rise && phase==1)) n=phase==1?2:3;
    else if(slow) {
        n=reply?2:3;
        if(!reply && t[2]<=7 && part==SG_FULL) {
            n=4;
            sg_finish_line(b,line,t,d,3,n);
        }
    }
    else if(theme->weight && (phase==0 || (hook && phase==1)) && b->drift<80) {
        /* Let the hook stand alone first, with no generated tag.
         * In the club keep it verbatim for both halves of the pair. */
    }
    else {
        if(reply) {
            /* Hold the second syllable, then answer it across the
             * backbeat. Leave space for a new phrase to enter. */
            n=3;
            if(!hook && t[2]<7) t[2]=7;
        }
        int head=n,last=t[n-1];
        if(!reply && last<=7 && (hook || b->drift>=60)) {
            last+=hook?1:2;
            ++n;
        }
        if(last<=11 && (!reply || hook || (!rise && phase==1))) {
            last+=last<9?3:2;
            ++n;
        }
        if(last<=10 && n<6 && !reply && part!=SG_VOICES) ++n;
        sg_finish_line(b,line,t,d,head,n);
    }
    if(hook && phase==3 && b->drift<80) {
        /* End the pair with its opening syllable. Give this pickup
         * one empty step on each side, even on a busy fill. */
        while(n>1 && (n==6 || t[n-1]>12)) --n;
        if(b->ending>=n) b->ending=0;
        d[n]=d[0]; t[n++]=14;
    }
    unsigned stress=theme->weight?(sg_saved.stress[scene]>>(2*id))&3:0;
    if(stress>=(unsigned)n) stress=0;
    unsigned accents=(1u<<stress)|(1u<<(n-1));
    for(int j=0;j<n;j++) {
        int code=br_clip(d[j]-10,1,15);
        int note=(t[j]<<4)|code;
        if(!j) { b->bar=code; b->twist[1]|=t[j]<<4; }
        else if(j<3) b->twist[j+1]=note;
        else b->detail.tail.note[j-3]=note;
        if(!stress && (!(t[j]&3) || (theme->weight && j<3 &&
           (j==0 || t[j]-t[j-1]>=3)))) accents|=1u<<j;
    }
    b->detail.tail.accent=accents|(theme->weight?SG_PERSONAL:0);
}

/* Read-only checks of a new idea, a contrasting section and a return.
 * Use a local take, including its history. Check the whole printed
 * line, even the last three attacks beyond the original recipe. */
static void sg_probe_song(unsigned scene,unsigned example,uint8_t *out)
{
    static const sg_theme bank[4]={
        {{{0,4,7},{3,3}},0x83,6},{{{5,3,2},{2,3}},0x81,9}
    };
    const sg_line line={.degree={[0]=1,[3]=5,[6]=8,[8]=4,[11]=6,[14]=5}};
    /* Full opens on the second figure, then shifts to the first. New input reinforces that
     * first figure. */
    sg_bar prev={.detail.form=SG_VOICES*4+3,
                 .course={.order=0xe4,.seen=0x37,.theme=1,.run=1,.input=4}};
    for(unsigned i=0;i<4;i++) {
        sg_bar b={.scene=scene,.clock=17+i,.weight=72,.drift=37};
        b.detail.form=(example==1?SG_LIFT:SG_FULL)*4+i;
        sg_choose_theme(&b,&prev,bank,example?4:8,sg_seed(scene)+29*b.clock+17*5);
        sg_lead(&b,&line,0,bank);
        unsigned check=b.course.order;
        for(unsigned k=0;k<6;k++) check=check*31+sg_syllable(&b,k);
        out[i]=check^b.detail.tail.accent;
        prev=b;
    }
}
