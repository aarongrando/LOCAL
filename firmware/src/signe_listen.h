/* SPDX-License-Identifier: GPL-3.0-only */
/* Foreground only. One scratch phrase goes to the local Small Music
 * Model and to the timed playback queue. The live voice never waits for
 * a decision and the original strikes never learn from their own echoes. */
static uint8_t sg_first_turn;

#include "signe_touch_weights.h"

/* A contact must be brief and followed by a much firmer note before
 * the model can leave it out. A recurring turn is strong evidence of
 * intent, including a turn played again in another register. */
static int sg_brush(const sg_phrase *p,unsigned i,unsigned scene,unsigned lane)
{
    const sg_hit *h=&p->hit[i];
    if(i+1>=p->count || h->gate>4 || h[1].gate<h->gate+4) return 0;
    if(i && h->step==h[-1].step && h->phase==h[-1].phase) return 0;
    int gap=256*(h[1].step-h->step)+h[1].phase-h->phase;
    if(gap<=0) return 0;
    int interval=h[1].note-h->note;
    int near=sg_distance(interval,0),d=sg_distance((int8_t)h->phase,0);
    int end=sg_distance((int8_t)h[1].phase,0);
    int leap=i && near>=5 && h[-1].gate>=8 && h[1].gate>=8 && end<40 &&
        sg_distance((int8_t)h[-1].phase,0)<40 && sg_distance(h[-1].note,h[1].note)<=3 &&
        sg_distance(h[-1].note,h->note)>=5;
    if(!(near<=2 && gap<112) && !(leap && d>47)) return 0;
    int echo=0;
    for(unsigned j=0;j+1<p->count;j++) if(j!=i) {
        const sg_hit *a=&p->hit[j];
        int dt=256*(a[1].step-a->step)+a[1].phase-a->phase;
        if(sg_distance(dt,gap)<=24 && sg_distance(a[1].note-a->note,interval)<=1) echo=1;
    }
    int step=p->first+h->step+(h->phase>=128);
    int8_t x[]={
        16,4*h->gate,leap?8:br_clip(gap/6,0,16),d/8,end/8,br_clip(h[1].gate,0,16),
        16*leap,16*echo,16*!near,16*(near==2),sg_accents[scene][lane][step&3],
        16*(d<18),16*(leap && h->gate<=2),16*(gap<=18)
    };
    _Static_assert(sizeof x==sizeof sg_touch[0],"Local contact input count");
    int sum=0;
    for(unsigned j=0;j<sizeof x;j++) sum+=x[j]*sg_touch[scene][j];
    return sum>0;
}

/* Same tap over a rest, an accent, then two neighbours matching
 * its offset. Bit zero and one test a brush alone and in a turn. */
static void sg_probe_touch(unsigned scene,unsigned lane,uint8_t *out)
{
    sg_phrase p={.count=1,.first=1,.hit={{0,65,5,18},{2,65,6,18},{4,65,8,18}}};
    unsigned quiet=sg_written(scene,lane,1);
    out[0]=sg_resolve(&p,0,scene,lane,quiet);
    out[1]=sg_resolve(&p,0,scene,lane,quiet^1);
    p.count=3;
    out[2]=sg_resolve(&p,0,scene,lane,quiet^1);
    p=(sg_phrase){.count=2,.hit={{0,240,5,1},{1,0,6,22},{4,240,8,1},{5,0,9,20}}};
    out[3]=sg_brush(&p,0,scene,lane);
    p.count=4;
    out[3]|=sg_brush(&p,0,scene,lane)<<1;
}

static unsigned sg_hit_bar(const sg_hit *h)
{
    unsigned bar=(h->step+sg_heard.first)>>4;
    return !sg_first_turn && bar==sg_bars?0:bar;
}
/* Keep answers moving after 256 bars without ever mistaking the
 * counter rollover for a fresh performance. */
static unsigned sg_next_round(unsigned n) { return n==255?128:n+1; }
static void sg_advance(void)
{
    sg.tape.round=sg_next_round(sg.tape.round);
    if(++sg.cursor>=sg_phrase_bars()) sg.cursor=0;
}

/* The player's pitches are authoritative. Drift shapes the reply.
 * The first return already has the same neighbours and accents as
 * later ones. Place each attack once from the original gesture.
 * Only the decision to omit a brush waits for a second hearing. */
static void sg_phrase_view(unsigned drift,unsigned round)
{
    uint8_t source[SG_STRIKES];
    sg_heard.first=sg.take.first;
    sg_bars=sg_phrase_bars();
    /* The two end attacks can move 52 ticks each, plus swing. A
     * close join keeps its original timing on every pass. Otherwise
     * even a small correction could steal the end of a long note. */
    unsigned last=sg.take.count-1;
    int tight=sg.take.count && sg_extent(&sg.take,sg_user.selected,sg_extra()[last],0)+112>
        4096u*sg_bars;
    unsigned n=0;
    for(unsigned i=0;i<sg.take.count;i++) {
        const sg_hit *h=&sg.take.hit[i];
        /* A pickup can end in the following bar. Each strike gets one
         * complete hearing, even on opposite sides of that downbeat. */
        unsigned wrap=h->step+sg.take.first>=16*sg_bars;
        unsigned pass=round>wrap?(round-wrap)/sg_bars:0;
        if(pass && drift && sg_brush(&sg.take,i,sg_user.selected,sg_kept())) continue;
        sg_heard.hit[n]=*h;
        sg_heard_extra[n]=sg_extra()[i];
        /* Simultaneous keys share one attack, regardless of register. */
        int together=n && i && h->step==h[-1].step && h->phase==h[-1].phase;
        unsigned phase=h->phase;
        if(together) phase=sg_heard.hit[n-1].phase;
        else if(drift && !(tight && (!i || i==last))) phase=sg_placed(i);
        source[n]=i;
        sg_heard.hit[n++].phase=phase;
    }
    sg_heard.count=n;
    if(sg_ear.pending) sg_recognise(&sg_heard,source);
}

/* The low four bits of the step and the full eight bits of the onset
 * travel together, even for a second or third strike within one cell. */
static void sg_stage(unsigned block,const sg_recipe *recipe,unsigned cursor)
{
    if(!sg.take.count) return;
    volatile sg_hit *out=sg_hits[block][sg_kept()];
    unsigned lane=sg_kept(),n=0;
    int tonic=sg_tonic(recipe,lane);
    for(unsigned i=0;i<sg_heard.count;i++) {
        sg_hit h=sg_heard.hit[i];
        if(sg_hit_bar(&h)!=cursor) continue;
        h.step=(h.step+sg_heard.first)&15;
        h.note=tonic+sg_pitch(h.note);
        out[n]=h;
        if(lane==1) sg_key_extra[block][n]=sg_heard_extra[i];
        if(!n || out[n-1].step!=h.step)
            sg_step_phase[lane][16*block+h.step]=SG_EVENT|n;
        ++n;
    }
    if(n<SG_STRIKES) out[n].step=255;
}

/* Let the model hear the edited performance. Only the player's notes
 * are evidence. Its own backing and displaced notes never teach it a
 * new figure. Favour the current bar if the part exceeds the window. */
static void sg_listen_track(const sg_track *t,unsigned cursor,int tonic)
{
    unsigned n=0;
    sg_heard.first=0;
    unsigned from=0;
    while(from+SG_STRIKES<t->count && t->note[from].at<16*cursor) ++from;
    for(unsigned i=from;i<t->count && n<SG_STRIKES;i++) {
        const sg_event *e=t->note+i;
        if(!e->fresh) continue;
        unsigned degree=((BR_STEP_NOTE(e->word)-tonic)*7+3)/12;
        sg_heard.hit[n]=(sg_hit){e->at,e->phase,degree,e->gate>255?255:e->gate};
        sg_heard_extra[n++]=e->gate>255?(e->gate-255+2)>>2:0;
    }
    sg_heard.count=n;
}

/* Three ways to play together. In a short rest, answer only in the
 * remaining space. Over a continuing solo, give the player the lane.
 * After a breath the band carries the line until the next key. */
static void sg_follow(sg_bar *b,unsigned from,unsigned cursor,unsigned round,const sg_bar *prev)
{
    int ahead=prev==&sg.next;
    unsigned lane=sg_kept();
    /* The release, including a finger held under another key, gives
     * the line back to the band. No compulsory rest before beat one. */
    int live=sg.hand && (from || sg.finger || sg_keys_held());
    sg_phrase_view(live?0:b->drift,round);
    sg_first_turn=!live && !round;
    int tonic=sg_tonic(&b->recipe,lane);
    const sg_track *t=&sg_tracks[lane];
    if(!live && t->count) {
        cursor=(t->bar+1+ahead)%t->bars;
        sg_listen_track(t,cursor,tonic);
    }
    /* Before a first repetition the rest belongs to the current
     * pair. Reserve it on the right bar, including any held pickup. */
    if(!live && lane==2 && !round && !t->count && sg_heard.count>=3 &&
       sg_live_bar()+1+ahead<sg_bars) cursor=sg_live_bar()+1+ahead;
    if(live && sg_heard.count) cursor=sg_hit_bar(&sg_heard.hit[sg_heard.count-1]);
    sg_line line=sg.tape;
    line.round=round;
    if(sg_heard.count) memset(line.degree,0,sizeof line.degree);
    if(!from) {
        sg_blank_line(b,lane);
        if(!live) b->played=2;
    }
    unsigned end=0;
    for(unsigned i=0;i<sg_heard.count;i++) {
        const sg_hit *h=&sg_heard.hit[i];
        if(sg_hit_bar(h)!=cursor) continue;
        unsigned t=(h->step+sg_heard.first)&15;
        line.degree[t]=h->note+1;
        line.length[t]=h->gate;
        if(!live && sg_heard_extra[i]) b->detail.extra=sg_heard_extra[i];
        end=t;
        if(!live) b->phase[t]=(h->phase*15+128)>>8;
    }
    if(!live) for(unsigned i=0;i<16;i++) if(line.degree[i]) {
        b->pitch[i]=sg_performance(lane,tonic+sg_pitch(line.degree[i]-1));
        b->gate[i]=line.length[i];
        if(!sg_heard.count) b->phase[i]=sg.phase[i];
    }
    if(!b->drift || b->twist[0]!=SG_PATTERN) return;
    const sg_role *role=&sg_models[b->scene][lane];
    if(!sg_heard.count) {
        if(line.round&1) sg_answer(&b->recipe,&line,lane,role,0,sg_chord_at(b,0));
        return;
    }
    sg_gesture g=sg_listen(&sg_heard,cursor,b->scene);
    if(from) {
        g.room&=(uint16_t)(0xffffu<<from);
        g.late=0;
        if(sg_opening(b->feel)) {
            /* Answer in this gap, within the next beat when there is
             * space. Keep the model's choice of pitch, hold and rest. */
            if(sg_heard.count==1 && g.count>1) g.count=1;
            if(g.entry>2*from+2) g.entry=2*from+2;
        }
    } else if(!ahead && sg.hand && !sg.finger && sg.touched && sg_heard.count==1 &&
              sg.take.first>=12 && sg_opening(sg.now.feel)) {
        /* Carry a late tap's answer through the downbeat. Give the
         * drummer beat one and leave a breath after the pickup. */
        g.room&=(uint16_t)(0xffffu<<(sg.take.first-11));
        if(g.count) g.count=1;
        g.late=0;
        sg_answer(&b->recipe,&line,lane,role,&g,sg_chord_at(b,0));
        if(b->bar&15) b->twist[0]|=SG_TURN;
        return;
    } else if(line.degree[end]) {
        /* Leave the first statement intact. Subsequent answers can
         * echo just its head, or turn the contour around and sustain
         * the resolution. The model's rest mask is still absolute. */
        unsigned pass=line.round/sg_phrase_bars();
        if(!live && pass && b->drift>=12 && g.count) {
            unsigned turn=sg_roll(11*line.degree[end]+pass+31*b->scene);
            if(pass&1) {
                if(g.count>1) --g.count;
                g.gate=br_clip(g.gate+3,0,15);
                g.entry=br_clip(g.entry+2+(turn&3),0,30);
            } else if(pass&2) {
                g.rise=g.rise?-g.rise:6;
                g.gate=br_clip((int)g.gate-2,0,15);
            }
        }
        b->feel=SG_GROUP|((end+1)/2&7)|((g.rise>0 || (!g.rise && line.degree[end]>8))?8:0);
    }
    if((!live || (from && sg_ear.links && (sg_opening(b->feel) ||
            sg.now.twist[0]>=SG_EXCHANGE))) && sg_return_due(ahead) &&
       sg_quote(&b->recipe,&line,lane,&g,sg_favourite(),sg_ear.again)) return;
    if(!from && (b->clock || (prev && !live && sg_opening(prev->feel) && sg_attacks()>=3))) {
        const sg_theme *bank=sg_saved.bank[b->scene];
        if(!b->clock) b->course.order=sg_ear.input&3;
        if(lane<2) {
            sg_lead(b,&line,lane,bank);
            return;
        }
        /* When the hand has the lead, quote a banked line on Keys
         * only in a real breath. Keep the taught return independent. */
        unsigned id=b->course.order&3;
        const sg_theme *v=&bank[id];
        if(v->weight && !live && !sg_ear.due && (b->detail.form>>2)!=SG_RHYTHM &&
           (!b->clock || (b->clock>4 && (b->detail.form&3)==2))) {
            if(!line.degree[end]) {
                unsigned cycle=16*sg_bars;
                /* Leave the first eighth open for a second statement. */
                g.room=sg_air(&sg_heard,cycle,(sg_heard.first+cycle-16*cursor)%cycle,0)&0xfffc;
                g.entry=5;
                g.gate=b->scene==SG_TRAIN?2:5;
            }
            if(sg_quote(&b->recipe,&line,lane,&g,&v->head,0)) {
                unsigned stress=(sg_saved.stress[b->scene]>>(2*id))&3;
                b->detail.tail.accent=SG_PERSONAL|(1u<<(stress==3?2:stress));
                return;
            }
        }
        /* A whole bar off the lead leaves room for the written
         * piano. A tie across beat one still owns the rest. */
        if(b->scene==SG_TRAIN && !live && b->clock && b->drift<80 && !line.degree[end]) {
            unsigned cycle=16*sg_bars;
            if(sg_air(&sg_heard,cycle,(sg_heard.first+cycle-16*cursor)%cycle,0)&1)
                return;
        }
    }
    if(!from && (b->detail.form>>2)==SG_RHYTHM && g.count)
        g.count=b->scene==SG_TRAIN && lane==2?1:b->detail.form&1;
    sg_answer(&b->recipe,&line,lane,role,&g,sg_chord_at(b,0));
}

/* A planned answer is a suggestion. While the player is still holding
 * a note, leave the very next attack free. Never move a sounding note.
 * Remember the rest in the recipe so REC gives back the same space. */
static void sg_make_room(void)
{
    unsigned t=(sg.pos&15)+1, lane=sg.now.bar&16?1:2;
    if(sg.now.twist[0]<SG_NOW || lane==sg_lane() || sg_tracks[lane].count || t>=16) return;
    /* An interrupted quotation must not keep finishing the player's
     * sentence. Cancel its unplayed notes, including the REC codes.
     * Keep their step positions for the rhythm already in this bar. */
    if(sg_shared(&sg.now.recipe)) {
        for(unsigned j=1;j<4;j++) {
            unsigned at=sg.now.twist[j]>>4;
            if(at<t) continue;
            if(j==1) sg.now.bar&=16;
            else sg.now.twist[j]&=240;
            br_part[lane].step[(sg.pos&48)+at]=0;
        }
        if(!(sg.now.bar&15) && (sg.now.detail.tail.accent&SG_PERSONAL)) {
            /* No note sounded. A second call can now earn the exact
             * taught answer in the rest of this very bar. */
            sg.now.twist[0]=SG_EXCHANGE;
            sg.now.detail.tail.accent&=SG_WALK;
        }
        return;
    }
    /* A pickup can close the first apparent gap. If none of the
     * answer has sounded, withdraw it all and listen for the new gap. */
    if(sg_opening(sg.now.feel) && sg.now.twist[0]>=SG_TURN &&
       t<=(sg.now.twist[1]>>4)) {
        for(unsigned i=1;i<=3;i++) {
            unsigned at=sg.now.twist[i]>>4;
            if(at>=t) br_part[lane].step[(sg.pos&48)+at]=0;
        }
        sg.now.recipe=sg.dial;
        return;
    }
    for(unsigned i=1;i<=3;i++) if((sg.now.twist[i]>>4)==t) {
        if(i==1) sg.now.bar&=16;
        else sg.now.twist[i]&=240;
        br_part[lane].step[sg.pos+1]=0;
    }
}

/* Read what made it into the performance, including a punch over a
 * forecast. A gap longer than a beat starts a new call. Even a single
 * new key takes precedence over a phrase in the preceding bar. */
static int sg_call_direction(const sg_bar *now,unsigned lane,unsigned t)
{
    sg_phrase p;
    p.first=0; /* Absolute cells within one bar, as in sg_listen_track. */
    for(unsigned back=0;back<=1 && back<=sg.size;back++) {
        const sg_bar *b=back?&sg.memory[(sg.slot+3)&3]:now;
        unsigned stop=t+16*back,n=0,last=0;
        int base=sg_tonic(&b->recipe,lane);
        for(unsigned j=b->answered;j<16 && j<=stop;j++) {
            unsigned v=b->pitch[j]-sg_performance(lane,0);
            if(v-1>=63) continue;
            unsigned end=16*j+b->phase[j]+sg_duration(b->gate[j],b->detail.extra);
            if(j+1>=stop || end>=16*stop) return 0;
            /* A punch and a returning loop start separate phrases.
             * Never infer a leap between the two hands. */
            if(j-last>4 || (((b->fresh>>j)^(b->fresh>>last))&1)) n=0;
            int k=((int)v+24-base)*7+3;
            p.hit[n++]=(sg_hit){j,17*b->phase[j],br_clip(k/12,0,15),b->gate[j]};
            last=j;
        }
        if(!n && !b->answered) continue;
        if(n<2) return 0;
        p.count=n;
        sg_gesture g=sg_listen(&p,0,b->scene);
        return g.count && (back || (g.room&(1u<<t)))?g.rise:0;
    }
    return 0;
}

/* Decide one step before the written ending. Both forecasts can
 * predate the player's last phrase. Keep the rhythm, the taught
 * figure and the backing. Move only to a nearby chord tone. */
static __attribute__((noinline)) void sg_cadence(void)
{
    sg_bar *b=&sg.now;
    unsigned i=b->ending,t=(sg.pos&15)+1;
    uint8_t *note=&b->detail.tail.note[i-3];
    if((*note>>4)!=t || !sg.tape.on || sg.cued ||
       sg.holding || sg.dial.drift<12 || b->scene!=sg.dial.scene ||
       sg_tracks[2].count || sg_tracks[2].cleared || sg_kept()==2) return;
    int rise=sg_call_direction(b,sg_kept(),t);
    if(!rise) return;
    int prev=10+(sg_syllable(b,i-1)&15),last=10+(*note&15);
    if((last-prev)*rise>0) { b->answered=t-1; return; }
    /* The next root, third or fifth is at most three steps away. */
    int root=sg_chord_at(b,t),k=prev,c;
    do {
        k+=rise>0?1:-1;
        if(k<11 || k>25) return;
        c=(k+7-root)%7;
    } while(c && c!=2 && c!=4);
    unsigned at=sg.pos+1;
    int vel=BR_STEP_VEL(br_part[2].step[at]);
    int pitch=sg_tonic(&b->recipe,0)+sg_pitch(k);
    if(b->scene==SG_WOODS && (b->detail.tail.accent&SG_PERSONAL))
        vel+=sg_woods_shade(*note)-sg_woods_shade(k-10);
    BR_FOREGROUND_MUTATE(
        if(br_step_pos[0]==sg.pos && (br_part[2].step[at]&BR_STEP_ON)) {
            b->answered=t-1;
            *note=(t<<4)|(k-10);
            br_part[2].step[at]=BR_NOTE_STEP(pitch,vel);
        }
    );
}

/* The first real gap need not wait a whole bar. Commit a short answer
 * only if its first attack is still ahead of the audio clock. The tag
 * lets REC reproduce the earlier written notes and the new tail. */
static void sg_breath(void)
{
    if(sg.now.ending) { sg_cadence(); return; }
    unsigned step=sg.pos&15;
    int rethink=sg_ear.links && sg_return_due(0) && sg.now.twist[0]>=SG_EXCHANGE &&
        sg.now.twist[0]<SG_TURN && sg_lane()==sg_kept() &&
        ((sg.now.bar&15)==0 || step<(sg.now.twist[1]>>4));
    unsigned wait=rethink?2:sg_opening(sg.now.feel)?3:4;
    int over=sg.now.feel==SG_CARRY && sg.take.count==1 && sg.since<9;
    if(!sg.hand || (!sg.touched && !over) || sg.finger || sg.since<wait || step>=15 ||
       sg.now.scene!=sg.dial.scene || (sg.now.twist[0]!=SG_PATTERN && !rethink) ||
       !sg.now.drift || !sg.dial.drift || sg.cued) return;
    sg_bar b=sg.now;
    if(rethink) {
        /* Preserve this bar's backing even after a live knob change. */
        b.twist[0]=SG_PATTERN;
        b.twist[1]&=15;
        b.twist[2]=b.twist[3]=b.bar=0;
    }
    sg_follow(&b,step+1,sg.cursor,sg.tape.round,0);
    const sg_track *reply=&sg_tracks[b.bar&16?1:2];
    if(!(b.bar&15) || reply->count || reply->cleared) return;
    int linked=sg_shared(&b.recipe);
    if(rethink && !linked) return;
    if(linked) b.twist[0]=SG_NOW+br_clip(b.twist[0]&15,0,11);
    else b.twist[0]|=SG_TURN;
    unsigned at=(sg.pos&48)+(b.twist[1]>>4);
    int refresh=0;
    BR_FOREGROUND_MUTATE(
        if(br_step_pos[0]==sg.pos && sg.pos<at) {
            sg.now.recipe=b.recipe;
            sg_print_answer(&b,sg.pos&48,7);
            refresh=linked;
        }
    );
    if(refresh) {
        sg_ear.due=8;
        sg_ear.again=1;
        sg.replan=1;
    }
}
