/* SPDX-License-Identifier: GPL-3.0-only */
/* Bounded, opt-in playback for measuring the actual four-part audio
 * path and LCD together. No bank/slot access, no captured input, no
 * changes to a stored place. A key or a time limit returns to playing. */
enum { SA_RUN_LIMIT=30000 };
static struct {
    /* The report of 0x6f in the order it leaves. The LCD, plate and
     * store words are filled in when it is asked for. */
    uint32_t count,span,late,slowest,draw_max,band_max,px_max,px,draw;
    uint32_t windows,busy,locks;
    uint16_t peak[4],sounding[4];
    uint32_t notes[4],state[5],cost[4];
    uint32_t started,first,last;
    uint16_t rooms;
    uint8_t warm;
} sa_run;
enum { SA_REPORT=offsetof(__typeof__(sa_run),started) };
_Static_assert(SA_REPORT==29*4,"The report keeps its 29 words");
static struct { uint8_t place,beat,page; } sa_return;

static void sa_trial_frame(unsigned now)
{
    if(sa_flight.force || sa_run.warm<2) {
        sa_run.warm=sa_flight.force?1:sa_run.warm+1;
        sa_run.first=sa_run.last=now;
        return;
    }
    unsigned gap=now-sa_run.last;
    sa_run.last=now;
    if(gap>sa_run.slowest)sa_run.slowest=gap;
    sa_run.late+=gap>400000u;
    sa_run.rooms+=sa_flight.room;
    if(sa_flight.room && fm1_ms-sa_run.started>=550) {
        /* Time from the last window of one full scene to the last
         * window of the next. Score-only flights do not restart it. */
        if(sa_run.warm==3) {
            unsigned span=now-sa_rooms.last;
            ++sa_rooms.count;
            sa_rooms.late+=span>400000u;
            if(span>sa_rooms.longest)sa_rooms.longest=span;
            /* A held pose may be followed by a perfectly timely change.
             * Also measure pairs with no identical exposure between.
             * Neither counter credits an identical picture as new. */
            if(sa_rooms.held==sa_rooms.still) {
                ++sa_rooms.moving;
                sa_rooms.tardy+=span>400000u;
                if(span>sa_rooms.moving_max)sa_rooms.moving_max=span;
            }
        }
        sa_rooms.held=sa_rooms.still;
        sa_run.warm=3;
        sa_rooms.last=now;
    }
    sa_run.count++;
    sa_run.px+=sa_timing.pixels;
    sa_run.draw+=sa_timing.paint;
    sa_run.windows+=sa_timing.bursts;
    if(sa_timing.paint>sa_run.draw_max)sa_run.draw_max=sa_timing.paint;
    if(sa_timing.strip>sa_run.band_max)sa_run.band_max=sa_timing.strip;
    if(sa_timing.pixels>sa_run.px_max)sa_run.px_max=sa_timing.pixels;
    for(unsigned p=0;p<4;p++) {
        sa_run.cost[p]+=sa_flight.cost[p];
        unsigned m=br_fx_meter_read(p);
        if(m>sa_run.peak[p])sa_run.peak[p]=m;
        if(m>=64)++sa_run.sounding[p];
    }
}

static void sg_audition_end(void)
{
    if(!sg_audition || !br_stop_for_storage())return;
    int travel=sa_return.beat && sg_user.selected!=sa_return.place;
    sg_user.selected=sa_return.place;
    sg_audition=0;
    sg_recall();
    sg_home();
    sg.page=sa_return.page;
    if(sg_prepare_place(travel)) {
        if(sa_return.beat)sg_count_in(1);
    } else sg_store.recall=sa_return.beat?SG_LOAD_BEAT:SG_LOAD;
}
static int sg_audition_tick(unsigned pressed)
{
    for(unsigned i=0;i<7;i++)if(fm1_enc_take(i))pressed=1;
    if(pressed || !br_playing || fm1_ms-sa_run.started>SA_RUN_LIMIT) {
        sg_audition_end();
        return sg_audition;
    }
    unsigned pos=br_step_pos[0]&63;
    if(pos!=sg.pos) {
        sg.pos=pos;
        sg.now=sg.memory[pos>>4];
        sg.next=sg.memory[((pos>>4)+1)&3];
        sg.dirty=1;
    }
    return 1;
}
/* A locked line recalled into an idle place is already in the note
 * archive. Only borrow the idle player when every event can be
 * reconstructed exactly. Unlocked parts and pending edits stay put. */
static int sa_locks_saved(void)
{
    if(!sg_store.valid || sg_store.blocked || sg_store.changed ||
       sg.changed || sg.undo || sg_store.checksum!=sg_checksum()) return 0;
    for(unsigned k=0;k<3;k++) {
        const sg_track *line=sg_tracks+k;
        unsigned id=6*sg_user.selected+k;
        const sg_index *index=sg_archive.part+id;
        if(line->cleared || line->loop || line->count!=index->count)return 0;
        if(!line->count)continue;
        if(!line->locked || line->bar || line->bars!=index->bars ||
           sg_diff(line->note,sg_archive.note+sg_offset(id),line->count*sizeof *line->note))return 0;
    }
    return 1;
}
/* Report the very same guards used on entry. A refusal on an idle
 * unit can be a held key, a clock follower or music recalled at boot.
 * Never clear the part, stop the clock or write a save to get past it. */
static unsigned sa_trial_busy(void)
{
    unsigned busy=0;
    if(br_midi_clock_enabled)busy|=1u;
    if(fm1_in.notes)busy|=2u;
    if(fm1_in.buttons)busy|=4u;
    if(sg_audition)return busy;
    if(!sg.live)busy|=8u;
    if(sg.hand || sg.finger || sg.undo || sg.changed)busy|=16u;
    if(sg.pressing || sg.cued)busy|=32u;
    if(sg.guide || sg_shelves())busy|=64u;
    if(sg.song || (sg_layers() && !sa_locks_saved()))busy|=128u;
    if(sg_store.changed || sg_store.recall || br_save_pending)busy|=256u;
    if(br_playing && sg.performing!=SG_COUNTING)busy|=512u;
    return busy;
}
/* ENV follows with the highlight on each of the four places. */
enum { SA_SHELF=SG_LFO+1, SA_GUIDE, SA_PLACES, SA_SCALE=SA_PLACES+SG_SCENES, SA_VIEWS };
/* Keep one-time setup outside the device's command loop. */
static __attribute__((noinline)) int sa_audition_start(unsigned scene,unsigned page,unsigned mode)
{
    if(scene>=4 || page>=SA_VIEWS || sa_trial_busy())return 0;
    int travel=sg_audition && (scene!=sg_user.selected || mode!=sg_audition);
    int music=!sg_audition || travel;
    if(!sg_audition) {
        sa_return.place=sg_user.selected;
        sa_return.beat=br_playing;
        sa_return.page=sg.page;
    }
    if(music) {
        if(!br_stop_for_storage())return 0;
        sg_audition=mode;
        sg_user.selected=scene;
        sg_recall();
        sg.dial.weight=92;
        sg.tempo=sg_records[scene].tempo;
        sg.mix[0]=sg.mix[1]=sg.mix[2]=90;
        sg.mix[3]=106;
        sg.space[0]=43; sg.space[1]=sg.reverb=62; sg.space[2]=26;
        if(!sg_prepare_place(travel)) { sg_audition_end(); return 0; }
        /* sg_prepare recalls each place's locks. Use only the written
         * parts during playback. Returning prepares the original place
         * from the untouched archive, including its locked lines. */
        sg_drop_tracks();
        /* Four variations on this room's written theme. Normal
         * transport, actual Plaits patches, kit and full FX chain. */
        for(unsigned b=0;b<SG_BARS;b++) {
            sg_bar bar={.recipe=sg.dial};
            sg_pattern(&bar.recipe,(unsigned[]){0,3,2,7}[b]);
            bar.feel=SG_GROUP+(b<<1);
            if(scene==SG_PORTER || scene==SG_TRAIN) {
                /* Let the written fast break give way to half time. */
                bar.detail.form=b+(scene==SG_TRAIN && b>=2?4*SG_RHYTHM:0);
                bar.clock=5+b;
                sg_bass_plan(&bar,b?&sg.memory[b-1]:&sg.now,0);
            }
            sg.memory[b]=bar;
            sg_write(&bar,b);
        }
        sg.now=sg.memory[0]; sg.next=sg.memory[1];
        sg.ready=2;
        sg.performing=SG_PLAYING;
        sg.pos=0;
        RING_PUBLISH();
        br_playing=1;
    }
    if(page<SA_PLACES || page==SA_SCALE || !sg.browse)sg_home();
    sg.names=0;
    if(page==SA_SCALE)sg.page=SG_EDIT;
    else if(page>=SA_PLACES) { sg.browse=page-SA_PLACES+1; sg.dirty=1; }
    else if(page==SA_SHELF)sg_raise_shelf();
    else if(page==SA_GUIDE)sg.guide=1;
    else sg.page=page;
    memset(&sa_run,0,sizeof sa_run);
    memset(&sa_rooms,0,sizeof sa_rooms);
    sa_run.started=fm1_ms;
    for(unsigned p=0;p<4;p++)for(unsigned i=0;i<64;i++) {
        unsigned word=br_part[p].step[i];
        if(p==3?(word&15):(word&BR_STEP_ON))sa_run.notes[p]++;
    }
    return 1;
}

/* 0x6f. Empty requests only observe. A deliberate start specifies an
 * existing scene and view. On HOME only, an optional column 0..2
 * selects a trio for the duration of the audition. No raw parameters,
 * step data or addresses. Switching back restarts the written bars. */
static unsigned sg_display_trial(const uint8_t *b,unsigned n,uint8_t *out)
{
    if(n) {
        if(n==1 && !b[0])sg_audition_end();
        else if((n!=4 && n!=5) || b[0]!='S' || b[1]!='G' || b[2]>=4 ||
                b[3]>=SA_VIEWS || (n==5 && (b[3]!=SG_HOME || b[4]>=SG_TONES))) {
            out[0]=JCP_BAD_ARGUMENT; return 1;
        } else if(!sa_audition_start(b[2],b[3],n==5?2+b[4]:1)) {out[0]=JCP_NOT_ALLOWED; return 1;}
    }
    out[0]=JCP_OK; out[1]=!!sg_audition; out[2]=sg.dial.scene;
    out[3]=sg.guide?SA_GUIDE:sg_shelves()?SA_SHELF:sg.page==SG_EDIT?SA_SCALE:sg.page;
    /* Four peaks (0..32768), then the number of completed pictures with
     * signal on each part, share four words. */
    sa_run.span=sa_run.last-sa_run.first;
    sa_run.busy=sa_trial_busy();
    sa_run.locks=0;
    for(unsigned k=0;k<3;k++) if(sg_tracks[k].locked)sa_run.locks|=1u<<k;
    sa_run.state[0]=sa_timing.failed;
    sa_run.state[1]=sa_plate_offset[sa_plate_bands()];
    sa_run.state[2]=sa.notes|(sa_run.rooms<<8);
    sa_run.state[3]=sg_store.changed;
    sa_run.state[4]=sg_store.serial;
    /* More frames may land between the diagnostic reads. Latch all
     * spacing counters here, at the same instant as the scene count. */
    sa_room_report=sa_rooms;
    memcpy(out+4,&sa_run,SA_REPORT);
    return 4+SA_REPORT;
}
