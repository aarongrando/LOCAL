/* SPDX-License-Identifier: GPL-3.0-only */
/* A pressing owns the actual pattern. The composer cannot write through it. */
static void sg_press_input(unsigned buttons,unsigned down)
{
    /* A pressing is for listening. Never queue a turn for the live band. */
    int moved=0;
    for(unsigned i=0;i<7;i++) moved|=fm1_enc_take(i);
    if(buttons&(1u<<BTN_REC)) {
        sg_stop();
        sg_home();
        return;
    }
    if(moved || down || buttons) sg_hint("REC TO RETURN",-1);
    if(sg.pos!=br_step_pos[0]) { sg.pos=br_step_pos[0]; sg.dirty=1; }
}

static void sg_say(rd_msg_t *m)
{
    rd_put(m,APP_NAME ". ");
    if(sg.guide) {
        rd_put(m,"LET GO TO CLOSE. ");
        rd_put(m,sg.pressing?"PLAY OR REC STOPS THE LOOP.":
               "PRESETS TRACK. ALGORITHM SOUND. HOME SELECT CHARACTER. FX SELECT FILTER. SEL SELECT INSTRUMENT LEVEL. HOME 4 FEELING. FX 4 AMBIANCE. ENV PLACES.");
        return;
    }
    if(sg.pressing) {
        rd_put(m,"LOOP. PLAY OR REC TO STOP");
    } else {
        rd_put(m,sg_records[sg.dial.scene].name);
        rd_put(m,". TRACK ");
        rd_put(m,sg_controls[SG_MIX][sg_lane()]);
        rd_put(m,". WHITE KEYS PLAY ");
        rd_put(m,sg_sound(sg_user.selected,sg_lane())->bank.name);
        if(sg_tracks[sg_lane()].locked) rd_put(m," LOCKED");
        int shape=*sg_shape(sg_user.selected,sg_lane());
        if(shape) {
            rd_put(m,shape<0?". CHARACTER LEFT ":". CHARACTER RIGHT ");
            rd_num(m,shape<0?-shape:shape);
        } else rd_put(m,". CHARACTER CENTRE");
        if(sg.browse) {
            rd_put(m,". PLACES. ");
            rd_put(m,sg_records[sg.browse-1].name);
            rd_put(m,sg.browse-1==sg.dial.scene?". YOU ARE HERE":". ENV TO GO");
        }
        int octave=sg_octave(sg_user.selected,sg_lane());
        if(octave) rd_put(m,octave>0?". OCTAVE UP":". OCTAVE DOWN");
        rd_put(m,sg.page==SG_MIX?". MIX":sg.page==SG_FX?". EFFECTS":sg.page==SG_MIDI?". MIDI":sg.page==SG_LFO?". TREMOLO":sg.page==SG_EDIT?". EDIT":". HOME");
        if(sg.page==SG_MIX) {
            rd_put(m,". INSTRUMENT LEVEL ");
            rd_num(m,127-sg_saved.attenuation);
        }
        if(sg.page!=SG_EDIT) for(unsigned i=0;i<4;i++) {
            rd_put(m,". "); rd_put(m,sg_label(sg.page,i));
            rd_put(m," ");
            if(sg.page==SG_MIDI) rd_put(m,sg_midi_name(i,sg_user.midi[i]));
            else rd_num(m,*sg_control(sg.page,i));
        }
        rd_put(m,". KEY "); rd_put(m,sg_root()); rd_put(m," "); rd_put(m,sg_scales[sg_scale[1]].name);
        if(sg_favourite()->gap[0]) rd_put(m,". THREE NOTES KEPT");
        else if(sg_ear.recent[0].gap[0]) rd_put(m,". REPEAT THOSE THREE");
        if(sg.cued) rd_put(m,sg.performing==SG_PLAYING?". LOOP. SOLO FREELY. REC TO RELEASE":". LOOP CUED");
        if(br_midi_clock_enabled) {
            if(br_midi_clock_active) { rd_put(m,". SYNC BPM "); rd_num(m,br_midi_clock_bpm); }
            else rd_put(m,". WAIT CLOCK");
        }
        if(!br_playing && sg_user.midi[SG_TRANSPORT]==SG_IN) rd_put(m,". WAIT START");
        else if(!br_playing) rd_put(m,". PLAY STARTS THE BEAT");
        else if(sg.performing==SG_COUNTING) rd_put(m,". KEEPING TIME. PLAY TO STOP");
        else rd_put(m,". PLAY TO STOP");
    }
    char filter[24];
    br_filter_text(filter,sg_filter());
    rd_put(m,". MASTER FILTER "); rd_put(m,filter);
    rd_put(m,br_playing?". PLAYING":". STOPPED");
    if(sg.cue && sg.cue!=sg_filter_cue) { rd_put(m,". "); rd_put(m,sg.cue); if(sg.amount>=0) { rd_put(m," "); rd_num(m,sg.amount); } }
}
