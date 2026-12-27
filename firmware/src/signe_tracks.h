/* SPDX-License-Identifier: GPL-3.0-only */
/* A layer is a copy of what was sounding, not a second composer. It
 * never joins the history used to infer the player's next gesture. */
static unsigned sg_put(sg_track *t,sg_event e)
{
    unsigned n=t->count;
    if(n==SG_NOTES) return 0;
    while(n && (t->note[n-1].at>e.at ||
          (t->note[n-1].at==e.at && t->note[n-1].phase>e.phase))) {
        t->note[n]=t->note[n-1];
        --n;
    }
    t->note[n]=e;
    ++t->count;
    return n+1;
}

/* Nothing to lock or clear: no song is playing or waiting for PLAY. */
static int sg_silent(void) { return sg.performing!=SG_PLAYING && sg.song!=SG_KEPT; }
/* For a long performance retain *all* turns, including pickups that
 * wrap onto beat one. Keep the current and upcoming accompaniment
 * bars, including printed chords, accents and ties. */
static void sg_copy_track(unsigned p)
{
    sg_track *t=&sg_tracks[p];
    if(t->count || t->cleared || sg_silent()) return;
    t->bar=0;
    t->bars=1;
    if(sg.tape.on && sg.take.count && sg_kept()==p) {
        unsigned turn=sg.tape.round;
        sg_phrase_view(sg.now.drift,turn?turn-1:0);
        t->bars=sg_bars;
        t->bar=(turn?sg.cursor+t->bars-1:sg_live_bar())%t->bars;
        unsigned tonic=sg_tonic(&sg.now.recipe,p);
        /* A SAVE or a full listening window can transfer a key while
         * it is still down. Only its most recent strike owns the lift. */
        unsigned pending=sg.holding;
        for(unsigned i=0;i<sg_heard.count;i++) {
            const sg_hit *h=&sg_heard.hit[i];
            unsigned down=(pending>>h->note)&1;
            if(down) for(unsigned j=i+1;j<sg_heard.count;j++)
                if(sg_heard.hit[j].note==h->note) down=0;
            sg_put(t,(sg_event){
                BR_NOTE_STEP(tonic+sg_pitch(h->note),sg_play_velocity(sg.now.scene,p)),
                (sg.take.first+h->step)%(16*t->bars),sg_duration(h->gate,sg_heard_extra[i]),
                h->phase,SG_PLAYED|(down?SG_FRESH:0),0,down});
        }
    } else if(!sg_opening(sg.now.feel)) {
        /* Play into the current pair. The far bar is already on the
         * clock, so changing a gap cannot fold it onto the near bar. */
        t->bars=2;
        for(unsigned i=0;i<(sg.ready?32:16);i++) {
            unsigned at=((sg.pos&48)+i)&63,word=br_part[p].step[at];
            if(!(word&BR_STEP_ON)) continue;
            unsigned phase=sg_step_phase[p][at];
            if(phase&SG_EVENT) continue;
            sg_put(t,(sg_event){word,i,br_seq_synth_length[p][at],phase*17,0,0,0});
        }
    }
}

/* A single undo belongs to the last gesture, not the clock. Store one
 * target plus the human source of the forecasts. Rebuilding the music
 * from these does not rewind transport, the mixer or another player. */
static struct {
    sg_track track;
    sg_phrase take;
    sg_line tape;
    sg_hearing ear;
    sg_theme bank[SG_THEMES];
    sg_idea favourite;
    uint32_t accents;
    uint8_t extra[SG_STRIKES],phase[16];
    uint8_t cursor,voice,had_layer,stress;
    uint32_t bars;
} sg_before
#ifdef FM1_DEVICE
__attribute__((section(".pool"),aligned(4)))
#endif
;

static void sg_checkpoint(unsigned kind)
{
    sg.undo=kind;
    sg_before.stress=sg_saved.stress[sg_user.selected];
    sg_before.favourite=*sg_favourite();
    sg_before.ear=sg_ear;
    memcpy(sg_before.bank,sg_saved.bank[sg_user.selected],sizeof sg_before.bank);
    sg_before.track=sg_tracks[kind-1];
    sg_before.had_layer=!!sg_tracks[sg_kept()].count;
    sg_before.take=sg.take;
    sg_before.tape=sg.tape;
    sg_before.accents=sg.accents;
    sg_before.cursor=sg.tape.on && sg.take.count && !sg.tape.round?sg_live_bar()+1:sg.cursor;
    sg_before.bars=0;
    sg_before.voice=sg_user.kept[sg_user.selected];
    memcpy(sg_before.extra,sg_extra(),SG_STRIKES);
    memcpy(sg_before.phase,sg.phase,sizeof sg.phase);
}

static int sg_undo_ready(void)
{
    if(sg.song==SG_CLEARED) return 1;
    return sg.undo && !sg.pressing && !sg.cued &&
        !sg_tracks[sg.undo-1].locked;
}
static void sg_clear_song(int clear);
static void sg_undo(void)
{
    if(sg.song==SG_CLEARED) { sg_clear_song(0); return; }
    unsigned kind=sg.undo;
    if(!kind || sg.cued || sg.pressing) {sg_hint("NOTHING TO UNDO",-1);return;}
    unsigned lane=kind-1;
    if(!sg_undo_ready()) {
        static const char *const which[]={"UNLOCK BASS","UNLOCK KEYS","UNLOCK LEAD"};
        sg_hint(which[lane],-1);return;
    }
    sg.undo=0;
    if(lane==sg_lane())sg_release();
    sg.hand=sg.touched=sg.ready=0;
    /* The punch still belongs to the performance already heard,
     * but should no longer invite a turn from the band. */
    sg.now.answered=(sg.pos&15)+1;
    sg_track *t=&sg_tracks[lane];
    *t=sg_before.track;
    if(t->count && sg_before.bars) {
        t->bar=(t->bar+sg_before.bars)%t->bars;
        for(unsigned i=0;i<t->count;i++) t->note[i].fresh&=~SG_FRESH;
    }
    sg_user.kept[sg_user.selected]=sg_before.voice;
    if(!sg_before.had_layer && !sg_tracks[sg_kept()].locked)
        sg_tracks[sg_kept()].count=0;
    sg.take=sg_before.take;
    sg.tape=sg_before.tape;
    sg.accents=sg_before.accents;
    memcpy(sg_extra(),sg_before.extra,SG_STRIKES);
    memcpy(sg.phase,sg_before.phase,sizeof sg.phase);
    sg.since=sg.written=256;
    sg.tape.age=16;
    sg.changed=1;
    sg_monitor[lane]=SG_REJOIN;
    BR_FOREGROUND_MUTATE(br_engine_part_off(lane););
    if(!sg.tape.on && !sg_layers())sg_count_in(0);
    else sg.cursor=(sg_before.cursor+sg_before.bars)%sg_phrase_bars();
    *sg_favourite()=sg_before.favourite;
    sg_saved.stress[sg_user.selected]=sg_before.stress;
    memcpy(sg_saved.bank[sg_user.selected],sg_before.bank,sizeof sg_before.bank);
    sg_ear=sg_before.ear;
    sg_changed();
    sg.replan=1;
    sg_hint("UNDONE",-1);
}

/* The first punch can displace only one attack. Its neighbours stay
 * audible until a second distinct attack confirms a replacement run.
 * Never let a chord, a flammed key or a new group eat the old group. */
static unsigned sg_on(const sg_event *e)
{
    return sg_when(e->at,e->phase,br_swing);
}
/* A continuous performance has filled one complete turn. Insert the
 * new pair at the join, keeping the earlier bars in their heard order
 * even if the player took over in the middle of a part. */
static void sg_extend(sg_track *t)
{
    if(!t->bar) t->bar=t->bars;
    else for(unsigned i=0;i<t->count;i++)
        if(t->note[i].at>=16*t->bar) t->note[i].at+=32;
    t->bars+=2;
}
/* The hand silenced the old attacks it played across. Remove exactly
 * those attacks on release, including at the start of the next turn.
 * Keep other fingers from this pass and everything beyond the lift. */
static void sg_finish_gate(unsigned n,unsigned units,int release)
{
    sg_track *t=&sg_tracks[sg_kept()];
    for(unsigned i=t->count;i;) {
        sg_event *e=t->note+--i;
        if(!e->down || BR_STEP_NOTE(e->word)!=sg.note[n])continue;
        e->gate=units;
        if(!release) return;
        e->down=0;
        unsigned start=sg_on(e),period=4096u*t->bars,kept=0;
        for(unsigned j=0;j<t->count;j++) {
            sg_event *x=&t->note[j];
            if(!(x->fresh&SG_FRESH) && (sg_on(x)+period-start)%period<16*units) continue;
            t->note[kept++]=*x;
        }
        t->count=kept;
        if(t->locked) {
            sg_file_track(6*sg_user.selected+sg_kept(),t,0);
            sg_changed();
        }
        return;
    }
}
static int sg_linked(const sg_track *t,unsigned i,unsigned j)
{
    const sg_event *a=t->note+i,*b=t->note+j;
    if((a->fresh|b->fresh)&SG_FRESH) return 0;
    unsigned gap=sg_on(b)+(j<i?4096u*t->bars:0)-sg_on(a);
    /* Keep a string of eighths together even with short releases. */
    return gap<576 || gap<16u*a->gate+256;
}
static unsigned sg_cut_group(sg_track *t,unsigned when,int start,int follow)
{
    unsigned n=t->count,period=t->bars*4096u;
    unsigned target=n,nearest=period+1;
    for(unsigned i=0;i<n;i++) {
        sg_event *e=t->note+i;
        if(start)e->group=0;
        if(e->fresh&SG_FRESH)continue;
        unsigned d=(when+period-sg_on(e))%period;
        if(d>=16u*e->gate && d>=44 && d+40<period)continue;
        unsigned distance=d+40>=period?period-d:d;
        if(distance<nearest) {nearest=distance;target=i;}
    }
    if(target==n)return 0;
    if(!t->note[target].group) {
        for(unsigned i=0;i<n;i++)t->note[i].group=0;
        unsigned first=target,last=target;
        for(unsigned k=1;k<n;k++) {
            unsigned j=first?first-1:n-1;
            if(!sg_linked(t,j,first))break;
            first=j;
        }
        while((last+1)%n!=first && sg_linked(t,last,(last+1)%n))last=(last+1)%n;
        for(unsigned i=first;i!=last;i=(i+1)%n)t->note[i].group=1;
        t->note[last].group=1;
        follow=0;
    }
    unsigned mask=0,kept=0;
    for(unsigned i=0;i<n;i++) {
        sg_event *e=t->note+i;
        if(i==target || (follow && e->group)) {
            if((e->at>>4)==t->bar)mask|=1u<<(e->at&15);
        } else t->note[kept++]=*e;
    }
    t->count=kept;
    return mask;
}

static void sg_insert(unsigned p,unsigned pitch,unsigned step,unsigned phase,int start)
{
    sg_track *t=&sg_tracks[p];
    if(!t->count)return;
    unsigned at=16*t->bar+step;
    const sg_hit *h=&sg.take.hit[sg.take.count-1];
    int follow=!start && sg.take.count>1 &&
        (h->step-h[-1].step)*256+h->phase-h[-1].phase>=96;
    unsigned mask=sg_cut_group(t,sg_when(at,phase,br_swing),start,follow);
    unsigned put=sg_put(t,(sg_event){BR_NOTE_STEP(pitch,sg_play_velocity(sg.now.scene,p)),
                                  at,1,phase,SG_PLAYED|SG_FRESH,0,1});
    if(!put) sg_hint("PHRASE FULL",-1);
    if(mask) BR_FOREGROUND_MUTATE(
        for(unsigned i=0;i<16;i++) if(mask&(1u<<i)) {
            unsigned j=(sg.pos&48)+i;
            br_part[p].step[j]=0;
            if(sg_performer(sg.now.pitch[i])==p || sg.now.pitch[i]==SG_BAND_STEP) {
                sg.now.pitch[i]=sg_performance(p,0);
                sg.now.gate[i]=sg.now.phase[i]=0;
            }
        }
    );
}

/* The hand and each locked part have independent attack deadlines,
 * even when two rolls coincide at exactly the same clock position. */
static void sg_print_tracks(unsigned block,unsigned distance,sg_bar *bar)
{
    unsigned take=sg_archive.take[sg_user.selected];
    unsigned start=block*16,player=sg.cued?(take-1)&3:sg_kept();
    for(unsigned p=0;p<3;p++) {
        const sg_track *t=sg_tracks+p;
        const sg_event *notes=t->note;
        unsigned count=t->count,which;
        if(sg.cued) {
            unsigned id=6*sg_user.selected+3+p;
            const sg_index *a=&sg_archive.part[id];
            if(!a->bars) continue;
            count=a->count;
            notes=sg_archive.note+sg_offset(id);
            which=(a->first+(sg.cued+distance-2)%sg_current()->count)%a->bars;
        } else {
            if(!count && !t->cleared) continue;
            which=(t->bar+distance)%t->bars;
        }
        unsigned n=0;
        /* At the very first repeat a pickup may have wrapped inside
         * the shortened phrase. Respect exactly which side(s) of beat
         * one had sounded at REC, including an as-yet unheard pickup. */
        unsigned heard=0xffff;
        if(sg.cued && (take&4) && p==player && bar) {
            heard=0;
            for(unsigned j=0;j<16;j++) if(bar->gate[j] && sg_performer(bar->pitch[j])==p)
                heard|=1u<<j;
        }
        volatile sg_hit *out=sg_hits[block][p];
        memset((void *)&br_part[p].step[start],0,16*sizeof br_part[p].step[0]);
        memset((void *)&sg_step_phase[p][start],0,16);
        if(p==player && bar) {
            unsigned played=bar->played;
            sg_blank_line(bar,p);
            if(played==2) bar->played=2;
        }
        for(unsigned k=0;k<count;k++) {
            const sg_event *e=notes+k;
            if((e->at>>4)!=which) continue;
            unsigned i=e->at&15,j=start+i,note=BR_STEP_NOTE(e->word);
            if(!(heard&(1u<<i))) continue;
            br_part[p].step[j]=e->word;
            br_seq_synth_length[p][j]=e->gate;
            if(!e->fresh) {
                sg_step_phase[p][j]=e->phase/17;
                if(p==player && bar) bar->pitch[i]=SG_BAND_STEP;
            } else if(n<SG_STRIKES) {
                if(!n || out[n-1].step!=i) sg_step_phase[p][j]=SG_EVENT|n;
                if(p==1) sg_key_extra[block][n]=e->gate>255?(e->gate-255+2)>>2:0;
                out[n++]=(sg_hit){i,e->phase,note,e->gate>255?255:e->gate};
                if(p==player && bar) {
                    bar->pitch[i]=sg_performance(p,note);
                    bar->gate[i]=e->gate>255?255:e->gate;
                    bar->phase[i]=(e->phase*15+128)>>8;
                    if(e->gate>255) bar->detail.extra=(e->gate-255+2)>>2;
                }
            }
        }
        if(n<SG_STRIKES) out[n].step=255;
    }
}

/* Rejoin on the audio edge, including after a long hold. */
static int sg_down(unsigned p)
{
    if(p==sg_lane()) for(unsigned k=0;k<16;k++) if(sg.note[k]) return 1;
    return 0;
}
static void sg_rejoin(void)
{
    for(unsigned p=0;p<3;p++) if(sg_monitor[p]==SG_SOLO && !sg_down(p))
        sg_monitor[p]=(sg_tracks[p].locked || sg.cued)?SG_REJOIN:SG_RING;
}
static void sg_lock(void)
{
    unsigned p=sg_lane();
    sg_track *t=&sg_tracks[p];
    unsigned existing=t->count;
    if(!t->locked) {
        if(sg_silent() || sg.cued) { sg_hint("PLAY A LINE",-1); return; }
        sg_measure_gate();
        sg_copy_track(p);
        if(!t->count) { sg_hint("NO NOTES",-1); return; }
        t->locked=1;
    } else {
        t->locked=0;
        int mine=0;
        for(unsigned i=0;i<t->count;i++) mine|=t->note[i].fresh&SG_PLAYED;
        if(!mine || sg_silent())t->count=0;
        if(sg_monitor[p]==SG_REJOIN) sg_monitor[p]=SG_RING;
    }
    if(!sg_file_track(6*sg_user.selected+p,t->locked?t:0,0)) {
        t->locked=0;
        if(!existing) t->count=t->bar=t->bars=0;
        sg_hint("LOCK FULL",-1);
        return;
    }
    sg_changed();
    sg.replan=sg.dirty=1;
    sg.partial=0;
    sg_hint(t->locked?"LOCKED":"UNLOCKED",-1);
}

/* Why this part cannot be cleared now, or 0. */
static const char *sg_part_refused(void)
{
    const sg_track *t=&sg_tracks[sg_lane()];
    if(!br_playing) return sg_silent()?"NO NOTES":0;
    return sg.cued?"REC TO RELEASE":t->locked?"UNLOCK FIRST":
        t->cleared || sg.performing!=SG_PLAYING?"NO NOTES":0;
}
/* Every part, the locked ones too. Their notes stay in memory. */
static void sg_clear_song(int clear)
{
    sg_stop(); /* Another machine can have left it paused. */
    if(!sg.song) return;
    sg.song=clear?SG_CLEARED:SG_KEPT;
    for(unsigned p=0;p<3;p++) if(sg_tracks[p].locked)
        sg_file_track(6*sg_user.selected+p,clear?0:&sg_tracks[p],0);
    sg_changed();
    if(clear) { sg.ready=0; sg_standby(); }
    else sg_rewind();
    sg_hint(clear?"SONG CLEARED":"UNDONE",-1);
}
/* Leave the band and its clock alone. An empty player owns silence
 * until the next white key, even on a part the band was supplying. */
static void sg_clear_part(void)
{
    if(!br_playing) { sg_clear_song(1); return; }
    unsigned p=sg_lane();
    sg_track *t=&sg_tracks[p];
    sg_checkpoint(p+1);
    t->count=t->bar=0;
    t->bars=t->cleared=1;
    if(p==sg_kept()) {
        sg.hand=sg.touched=0;
        sg_blank_line(&sg.now,p);
    }
    BR_FOREGROUND_MUTATE(
        br_engine_part_off(p);
        memset((void *)&br_part[p].step[sg.pos&48],0,16*sizeof br_part[p].step[0]);
    );
    sg.replan=sg.dirty=1;
    sg_hint("CLEARED",-1);
}
