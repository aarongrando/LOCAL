/* SPDX-License-Identifier: GPL-3.0-only */
/* The only way into long-term memory is through the player's hands.
 * Keep a short history of overlapping three-key windows across pauses.
 * A prediction never advances this history or consumes a future turn. */
enum { SG_WINDOWS=12 };
typedef struct {
    uint32_t links, starts;
    sg_idea recent[SG_WINDOWS], answer;
    uint8_t pending, quiet, due, again, heard, heard_age, lamp;
    uint8_t unscored, first, input;
} sg_hearing;
static sg_hearing sg_ear;

/* A scale run has the same two intervals at every step. Require
 * the same starting key for a human repeat, allowing octave changes.
 * An answer may be sung back in a different register or transposed. */
static int sg_alike(const sg_idea *a,const sg_idea *b,int answer)
{
    if(!b->gap[0]) return 0;
    int d=a->note[0]-b->note[0];
    if(!answer && d%7) return 0;
    for(unsigned i=0;i<2;i++)
        if(a->note[i+1]-b->note[i+1]!=d || sg_distance(a->gap[i],b->gap[i])>1) return 0;
    return sg_distance(a->gap[0]+a->gap[1],b->gap[0]+b->gap[1])<=1;
}
static sg_idea sg_window(const sg_hit *h)
{
    sg_idea a={{h[0].note,h[1].note,h[2].note},{0,0}};
    for(unsigned i=0;i<2;i++) {
        int delta=(h[i+1].step-h[i].step)*256+h[i+1].phase-h[i].phase;
        if(delta<128 || delta>11*256+127) return (sg_idea){0};
        a.gap[i]=(delta+128)>>8;
    }
    if(a.gap[0]+a.gap[1]>12) a.gap[0]=0;
    return a;
}
/* An earlier statement can have up to two extra passing notes. Its
 * three anchors must still have the same keys, rhythm and order.
 * Search backwards and stop at the most recent independent statement. */
static uint32_t sg_anchors(const sg_phrase *p,const uint8_t *source,const sg_idea *r)
{
    for(int k=(int)p->count-4;k>=2;k--) {
        const sg_hit *h=p->hit;
        int d=h[k].note-r->note[2];
        if(d%7) continue;
        for(int i=k-2;i>=0 && i>=k-4;i--) if(h[i].note==r->note[0]+d)
            for(int j=i+1;j<k;j++) if(h[j].note==r->note[1]+d) {
                sg_hit key[]={h[i],h[j],h[k]};
                sg_idea a=sg_window(key);
                if(sg_alike(r,&a,0))
                    return (1u<<source[i])|(1u<<source[j])|(1u<<source[k]);
            }
    }
    return 0;
}
static void sg_recognise(const sg_phrase *p,const uint8_t *source)
{
    unsigned n=p->count;
    if(!n || (sg.finger && p->hit[n-1].gate<4)) return;
    sg_ear.pending=0;
    sg_idea *r=sg_ear.recent,*old=sg_favourite();
    for(unsigned i=SG_WINDOWS-1;i;i--) r[i]=r[i-1];
    *r=n<3?(sg_idea){0}:sg_window(p->hit+n-3);
    if(sg_ear.quiet) { --sg_ear.quiet; return; }
    if(!r->gap[0]) return;
    int known=sg_alike(r,old,0);
    uint32_t anchors=sg_anchors(p,source,r);
    if(!anchors && !known && !sg_alike(r,&sg_ear.answer,1)) {
        unsigned i=3; /* Disjoint repetitions only. */
        while(i<SG_WINDOWS && !sg_alike(r,r+i,0)) ++i;
        if(i==SG_WINDOWS) {
            if(old->gap[0] && !sg_ear.due) sg_ear.due=8;
            return;
        }
    }
    if(known) memcpy(r->gap,old->gap,2);
    *old=*r;
    sg_ear.quiet=2;
    sg_ear.links=anchors;
    sg_ear.starts=(anchors&-anchors)|(1u<<source[n-3]);
    /* Mark the original strikes even when a brush in between was
     * omitted. The mask rolls with the same 32 keys as sg.take. */
    for(unsigned i=n-3;i<n;i++) sg_ear.links|=1u<<source[i];
    sg_ear.due=1;
    sg_ear.again=0;
    sg_changed();
}
static int sg_return_due(unsigned ahead)
{
    return sg_ear.due && sg_ear.due<=1+ahead && (!ahead || !sg_taught(&sg.next));
}
static void sg_listening_bar(void)
{
    if(sg_ear.heard_age && !--sg_ear.heard_age) sg_ear.answer.gap[0]=0;
    sg_ear.heard=0;
    if(sg_ear.due>1) --sg_ear.due;
    if(sg_taught(&sg.now) && sg_ear.due) {
        /* One distant return, then wait for the next human idea. */
        sg_ear.due=sg_ear.again?0:8;
        sg_ear.again=1;
    }
}
/* Check the voice as each attack goes past. A mute, a withdrawal,
 * or a hand taking over the part invalidates the entire suggestion.
 * Read the actual bottom voice, including the lifted Porter passing note. */
static void sg_overhear(unsigned pos)
{
    const sg_recipe *b=&sg.now.recipe;
    sg_ear.lamp=0;
    int song=b->twist[0]==SG_SONG;
    if(sg.cued || b->twist[0]<SG_SONG || !(b->bar&15) ||
       (!song && (!(b->twist[2]&15) || !(b->twist[3]&15)))) return;
    unsigned p=b->bar&16?1:2;
    if(sg_tracks[p].count || br_part[p].sound.mute || !br_part[p].sound.level ||
       !(br_part[p].step[pos]&BR_STEP_ON)) return;
    unsigned j=6;
    sg_idea a={0};
    int lo=27,hi=0,lit=0;
    for(unsigned i=0;i<(song?6:3);i++) {
        unsigned n=sg_syllable(&sg.now,i),t=n>>4;
        if(!(n&15)) break;
        unsigned word=br_part[p].step[(pos&48)+t];
        if(!(word&BR_STEP_ON) ||
           (sg.now.pitch[t]!=SG_BAND_STEP && sg_performer(sg.now.pitch[t])==p)) return;
        int d=BR_STEP_NOTE(word)-sg_tonic(b,0),k=0;
        while(k<26 && sg_pitch(k)<d) ++k;
        if(k<lo) lo=k;
        if(k>hi) hi=k;
        /* The last generated note can still turn either way. Reserve
         * its range now so the lit keys stay in one octave mapping. */
        if(song && i+1==sg.now.ending) {
            if(k-3<lo) lo=br_clip(k-3,11,25);
            if(k+3>hi) hi=br_clip(k+3,11,25);
        }
        if(t==(pos&15)) { j=i; lit=k; }
        if(i<3) {
            a.note[i]=k;
            if(i) a.gap[i-1]=t-(b->twist[i]>>4);
        }
    }
    if(j==6) return;
    /* Fold the entire answer together. The lit keys can actually
     * reproduce its intervals. Prefer the player's original octave. */
    int shift=hi>22?-14:hi>15?-7:0;
    const sg_idea *own=sg_favourite();
    if(sg_taught(&sg.now) && own->gap[0] && !((own->note[0]-a.note[0])%7))
        shift=own->note[0]-a.note[0];
    if(song && lo+shift<0) shift=-lo;
    if(lo+shift>=0 && hi+shift<16) sg_ear.lamp=1+lit+shift;
    if(sg_shared(b) || j>=3) return;
    sg_ear.heard|=1u<<j;
    if(sg_ear.heard==7) {
        sg_ear.answer=a;
        sg_ear.heard_age=3;
        sg_ear.heard=0;
    }
}
static unsigned sg_lamp(void)
{
    return sg.performing==SG_PLAYING && !sg.pressing && !sg.finger && sg.dial.drift?
        sg_ear.lamp:0;
}
