/* SPDX-License-Identifier: GPL-3.0-only */
/* Through the instrument's scanner, renderer and audio clock. No
 * synthetic clock position or direct manipulation of the played notes. */
static void track_key(unsigned step,unsigned key,unsigned length)
{
    if(br_playing) reach(step&63);
    play_ms(9);
    host_note_pressed=fm1_in.notes=control_key(key,0);
    play_ms(length);
    fm1_in.notes=0;
    play_ms(12);
}
static void track_start(unsigned scene)
{
    sg_stop();
    sg_drop_tracks();
    sg_user.selected=scene;
    sg_defaults(scene);
    sg_recall();
    assert(sg_prepare());
    sg.tempo=164;
    sg_mix(); sg_home(); sg.names=0;
}
static unsigned track_mask(unsigned p,unsigned block)
{
    unsigned out=0;
    for(unsigned i=0;i<16;i++) if(br_part[p].step[16*block+i]&BR_STEP_ON) out|=1u<<i;
    return out;
}
static void check_rolls(void)
{
    /* Three independent 32-hit rolls. All three have two attacks
     * in every cell, even in the final one before the clock wraps. */
    track_start(0);
    for(unsigned p=0;p<3;p++) {
        sg_track *t=&sg_tracks[p];
        t->bars=t->locked=1;
        for(unsigned k=0;k<32;k++) {
            unsigned note=36+12*p+(k&1)*5;
            assert(sg_put(t,(sg_event){BR_NOTE_STEP(note,87),k>>1,4,32+(k&1)*128,SG_PLAYED,0})==k+1);
        }
    }
    sg_print_tracks(0,0,0);
    br_playing=1;
    for(unsigned p=0;p<3;p++) {
        br_snapshot(p);br_select_mode(p);br_build_effective(p);
        unsigned old=255,n=0;
        for(unsigned i=0;i<4*br_engine_quarter_frames();i++) {
            br_seq_process(p,1);
            if(br_seq_note[p]!=255 && old!=br_seq_note[p]) {
                assert(n<32 && br_seq_note[p]==36+12*p+(n&1)*5);
                ++n;
            }
            old=br_seq_note[p];
        }
        assert(n==32);
    }
    br_playing=0;
    sg_drop_tracks();
    br_engine_init();
}
static void check_long_lock(void)
{
    track_start(1);
    for(unsigned i=0;i<12;i++) track_key(i*4,(i*3)%15,48);
    assert(sg_phrase_bars()==4);
    reach(50); tap(BTN_SAVE);
    sg_track *t=&sg_tracks[2];
    assert(t->locked && t->count==12 && t->bars==4 && t->bar==3);
    for(unsigned i=0;i<8;i++) {
        unsigned block=i&3;
        reach(16*block+3);
        assert(t->bar==block && sa_side()==(block&1));
        if(block==3) { assert(!track_mask(2,block)); continue; }
        assert(track_mask(2,block)==0x1111);
        for(unsigned j=0;j<4;j++) {
            const volatile sg_hit *h=sg_hits[block][2]+j;
            const sg_event *e=t->note+4*t->bar+j;
            assert(h->note==BR_STEP_NOTE(e->word) && h->phase==e->phase && h->gate==e->gate);
        }
        if(i==1) track_key(block*16+4,0,72);
    }
    tap(BTN_PLAY);
    sg_drop_tracks();
}
static void check_bass(void)
{
    for(unsigned scene=0;scene<4;scene++) {
        track_start(scene);
        sg_bar old={0},b={.recipe=sg.dial,.played=2,.feel=SG_GROUP};
        b.pitch[2]=b.pitch[9]=57;
        b.gate[2]=b.gate[9]=17;
        unsigned different=0,react=0;
        for(unsigned j=1;j<256;j++) {
            b.clock=j;
            b.detail.form=j&3;
            b.drift=37;
            sg_bass_plan(&b,&old,0);
            if(scene==1 || scene==2) { assert(!b.detail.bass); continue; }
            sg_bar other=b;
            other.pitch[0]=other.pitch[1]=other.pitch[13]=60;
            sg_bass_plan(&other,&old,0);
            react+=other.detail.bass!=b.detail.bass;
            assert(b.detail.bass && b.detail.bass<=36);
            different+=b.detail.bass!=old.detail.bass;
            sg_clip clip; sg_detail d;
            sg_pack_bar(&clip,&d,&b);
            sg_bar recall=sg_unpack_bar(&clip,d);
            sg_write(&b,0); sg_write(&recall,1);
            for(unsigned i=0;i<16;i++) {
                unsigned word=br_part[0].step[i];
                assert(word==br_part[0].step[16+i]);
                assert(br_seq_synth_length[0][i]==br_seq_synth_length[0][16+i]);
                if(word && scene==SG_TRAIN) {
                    static const uint8_t root[]={34,30,37,32};
                    int n=BR_STEP_NOTE(word)-root[j&3];
                    assert(!n || ((j&1) && n==7));
                } else if(word) assert(BR_STEP_NOTE(word)>=31 && BR_STEP_NOTE(word)<=44);
            }
            assert(BR_STEP_NOTE(br_part[2].step[2])==57);
            old=b;
        }
        if(scene==0 || scene==3) {
            assert(different>100 && react>40);
            b.drift=0; sg_bass_plan(&b,&old,0);
            old=b; b.clock=9; sg_bass_plan(&b,&old,12);
            assert(b.detail.bass==old.detail.bass);
        }
        if(scene==3) {
            assert(br_part[2].mod.route[0].enabled);
            sg_select_instrument(7);
            for(unsigned j=0;j<3;j++) assert(!br_part[2].mod.route[j].enabled);
            sg_select_instrument(6);
            assert(br_part[2].mod.route[0].enabled);
        }
    }
}
/* Exercise the playing surface without writing any music directly to
 * the score. The forecast, actual output, lock and undo are separate
 * witnesses to each gesture. */
static void check_hands(void)
{
    for(unsigned scene=0;scene<4;scene++) {
        track_start(scene);
        uint8_t *tone=sg_user.tone[scene];
        play_ms(11);
        for(unsigned i=0;i<3;i++) {
            host_encoder[ENC_ALGORITHM]=1; play_ms(21);
            assert(sg_shelves() && sg_lane()==2 && tone[2]==(i+1)%3);
            assert(!tone[0] && !tone[1]);
        }
        play_ms(11);
        host_encoder[ENC_PRESETS]=1;play_ms(15);
        play_ms(11);
        assert(sg_shelves() && sg_lane()==0 && !tone[2] && !tone[0]);
        host_encoder[ENC_ALGORITHM]=1;play_ms(10);
        tap(BTN_HOME);
        assert(tone[0]==1);
        host_encoder[ENC_PRESETS]=-1;play_ms(22);
        assert(sg_lane()==2 && !tone[2]);
        host_encoder[ENC_PRESETS]=1;play_ms(10);
        assert(sg_lane()==0 && tone[0]==1);
        host_encoder[ENC_PRESETS]=-1;play_ms(10);
        assert(sg_lane()==2 && !br_playing);
        track_key(0,4,58);track_key(2,7,56);track_key(4,5,57);
        reach(21);
        assert(sg.hand && !track_mask(2,1) && sg.next.played==2);
        reach(33);
        assert(sg.undo==3 && !sg.hand && sg.take.count==3);
        unsigned mask=0x15, base=sg_tonic(&sg.dial,2);
        assert(track_mask(2,2)==mask);
        sg_phrase original=sg.take;
        sg_theme bank[4];
        memcpy(bank,sg_saved.bank[scene],sizeof bank);
        track_key(34,11,40);
        assert(!track_mask(2,3) && track_mask(2,0)==mask &&
               BR_STEP_NOTE(br_part[2].step[2])==base+sg_pitch(11));
        reach(52);
        tap(BTN_ARP);
        assert(br_playing && !sg.undo && !memcmp(&sg.take,&original,sizeof original));
        assert(!memcmp(bank,sg_saved.bank[scene],sizeof bank));
        reach(1);
        assert(track_mask(2,0)==mask && BR_STEP_NOTE(br_part[2].step[2])==base+sg_pitch(7));
        host_encoder[ENC_PRESETS]=1;play_ms(15);
        assert(sg_lane()==0 && sg_kept()==2 && !sg_tracks[2].locked);
        track_key(7,1,48);track_key(9,3,49);
        assert(sg_kept()==0 && sg_tracks[2].count==3 && !sg_tracks[2].locked);
        reach(16);
        assert(!track_mask(2,1) && track_mask(2,2)==mask && (track_mask(0,2)&0x280)==0x280);
        assert(BR_STEP_NOTE(br_part[2].step[32])==base+sg_pitch(4));
        assert(BR_STEP_NOTE(br_part[2].step[34])==base+sg_pitch(7));
        assert(BR_STEP_NOTE(br_part[2].step[36])==base+sg_pitch(5));
        tap(BTN_ARP);
        assert(!sg.undo && sg_kept()==2 && sg_lane()==0 && !sg_layers());
        assert(!memcmp(&sg.take,&original,sizeof original));
        reach(32); assert(track_mask(2,2)==mask);
        vary(); assert(sg.variant==1);
        tap(BTN_EDIT);
        assert(sg.variant==1 && !sg.undo && !memcmp(bank,sg_saved.bank[scene],sizeof bank));
        /* Capture while both hands are represented. Let an improvised
         * note sustain across the bar. Release the loop without stopping. */
        track_key(39,1,48); track_key(41,3,49);
        reach(50);
        tap(BTN_REC);
        assert(sg.cued && sg.live && sg.pos==50 && sg_current()->count);
        sg_clip loop[SG_BARS];
        memcpy(loop,sg_current()->loop,sizeof loop);
        sg_phrase bass=sg.take;
        host_encoder[ENC_PRESETS]=-1;play_ms(10); assert(sg_lane()==2);
        reach(62);
        host_note_pressed=fm1_in.notes=control_key(8,0);play_ms(32);
        reach(2);
        assert(sg_monitor[2]==SG_SOLO && br_live_count[2] && br_seq_note[2]==255);
        fm1_in.notes=0; play_ms(15);
        assert(sg_monitor[2]==SG_REJOIN);
        tap(BTN_FX);host_encoder[ENC_SELECT]=-7;play_ms(18);
        assert(sg_filter()==57 && sg.cued);
        tap(BTN_HOME);
        tap(BTN_ARP);play_ms(11);tap(BTN_EDIT);
        assert(sg.variant==1 && sg.cued);
        assert(!memcmp(&sg.take,&bass,sizeof bass));
        assert(!memcmp(loop,sg_current()->loop,sizeof loop));
        reach(16);play_ms(24);
        assert(!sg_monitor[2] && br_seq_note[2]==base+sg_pitch(4));
        assert(track_mask(2,1)==mask && (track_mask(0,1)&0x280)==0x280);
        tap(BTN_REC);assert(!sg.cued && br_playing && sg.pos==16);
        reach(32);
        assert(track_mask(2,2)==mask && (track_mask(0,2)&0x280)==0x280);
        tap(BTN_PLAY);
        assert(sg.song==SG_KEPT && !br_playing);
        clear_stopped();
        /* A new live take can overwrite the working tracks. STOP and
         * REC still recall the full previous arrangement on both parts. */
        track_key(0,13,46); track_key(3,14,52);
        tap(BTN_PLAY);
        clear_stopped();
        assert(sg_commit());
        memset(&sg_archive,0,sizeof sg_archive);
        sg_memory_boot(); play_ms(30); assert(!sg_store.blocked);
        if(br_playing) tap(BTN_PLAY);
        tap(BTN_REC);
        assert(!br_playing && sg.cued && !sg_layers());
        sg_phrase kept=sg_saved.phrase[scene];
        assert(sg_current()->line.on && kept.count==2);
        track_key(0,10,48);
        reach(16);
        assert(sg.cued && !track_mask(2,1) && track_mask(2,2)==mask && (track_mask(0,2)&0x280)==0x280);
        assert(BR_STEP_NOTE(br_part[2].step[34])==base+sg_pitch(7));
        assert(BR_STEP_NOTE(br_part[0].step[39])==sg_tonic(&sg.dial,0)+sg_pitch(1));
        tap(BTN_REC);
        assert(sg.returning && !sg.cued);
        tap(BTN_REC);
        assert(!sg.returning && sg.cued);
        tap(BTN_REC);
        reach(32);
        assert_count_only();
        tap(BTN_REC);
        assert(sg.cued && sg_current()->line.on && !memcmp(&sg_saved.phrase[scene],&kept,sizeof kept));
        assert(!memcmp(loop,sg_current()->loop,sizeof loop));
        tap(BTN_PLAY);

        /* A held key at the instant of REC continues across beat one.
         * It cannot be struck twice by its newly frozen copy. */
        track_start(scene);
        host_note_pressed=fm1_in.notes=control_key(4,0);
        play_ms(880);
        tap(BTN_REC);
        assert(sg.cued && sg_monitor[2]==SG_SOLO);
        reach(17);
        assert(br_live_count[2] && br_seq_note[2]==255 && sg_monitor[2]==SG_SOLO);
        fm1_in.notes=0;play_ms(15);
        assert(sg_monitor[2]==SG_REJOIN);
        reach(33);
        assert(!sg_monitor[2] && br_seq_note[2]==base+sg_pitch(4));
        tap(BTN_REC);tap(BTN_SAVE);
        assert(sg_tracks[2].locked && !sg_undo_ready());
        tap(BTN_ARP);assert(sg_tracks[2].locked && sg.undo);
        tap(BTN_SAVE);assert(sg_undo_ready());
        tap(BTN_ARP);assert(!sg.undo);
        tap(BTN_PLAY);

        /* Before even hearing the first repeat, add one bass note.
         * Then do it again with a third part in the same bar. */
        for(unsigned third=0;third<2;third++) {
            track_start(scene);
            track_key(0,4,55);track_key(2,7,55);track_key(4,5,55);
            host_encoder[ENC_PRESETS]=1;play_ms(12);
            track_key(8,1,61);
            if(third) {
                host_encoder[ENC_PRESETS]=1;play_ms(12);
                track_key(12,2,57);
            }
            reach(16);
            assert(sg.now.feel==SG_SUPPORT && sg.hand);
            assert(!track_mask(2,1) && !track_mask(0,1));
            if(third)assert(!track_mask(1,1));
            for(unsigned k=0;k<2;k++) {
                unsigned block=k?0:2;
                reach(block*16);
                assert(!sg.hand && track_mask(2,block)==mask && track_mask(0,block)==(1u<<8));
                if(third)assert(track_mask(1,block)==(1u<<12));
            }
            tap(BTN_PLAY);
        }

        track_start(scene);
        track_key(0,4,24);track_key(2,4,26);
        reach(16);
        assert(sg.now.feel==SG_SUPPORT && !track_mask(2,1) && track_mask(2,2)==5);
        tap(BTN_ARP);
        assert(br_playing && sg.performing==SG_COUNTING && !sg.undo);
        assert_count_only();
        tap(BTN_PLAY);
        track_key(0,2,660);reach(16);
        assert(sg.now.feel==SG_SUPPORT && !track_mask(2,1) && track_mask(2,2)==1);
        tap(BTN_PLAY);
        track_key(0,2,200);reach(16);
        assert(sg.performing==SG_COUNTING);
        tap(BTN_PLAY);
        track_key(0,2,405);reach(16);
        assert((sg.now.feel==SG_SUPPORT)==(scene==SG_WOODS));
        tap(BTN_PLAY);
    }
    puts("All four places passed handovers, corrections, undo, held notes, pulses, live REC and solo return");
}
static void check_punch(void)
{
    /* Two little runs with a space between them. */
    track_start(0);
    unsigned lead=2;
    track_key(0,2,52); track_key(1,4,50); track_key(2,5,47);
    track_key(9,9,50); track_key(10,7,46);
    reach(18);
    assert(sg.right && sa_side()==1);
    unsigned runs=7|(3u<<9);
    assert(!track_mask(lead,1));
    reach(34);
    assert(track_mask(lead,2)==runs && !sg.hand);
    sg_hit first[5];
    memcpy(first,(const void *)sg_hits[2][lead],sizeof first);
    uint32_t heard[3][64];
    for(unsigned i=0;i<3;i++) memcpy(heard[i],(const void *)br_part[i].step,sizeof heard[i]);
    host_encoder[ENC_PRESETS]=1; play_ms(8);
    host_encoder[ENC_PRESETS]=1; play_ms(8);
    host_encoder[ENC_PRESETS]=1; play_ms(8);
    assert(sg_lane()==lead && sg_kept()==lead);
    for(unsigned i=0;i<3;i++)
        assert(!memcmp(heard[i],(const void *)br_part[i].step,sizeof heard[i]));
    track_key(37,0,41);
    sg_track *t=sg_tracks+lead;
    unsigned filled=runs|(1u<<5);
    assert(t->count==6 && !track_mask(lead,3) && track_mask(lead,0)==filled);
    assert(br_part[lead].step[41] && br_part[lead].step[42]);
    reach(0);
    assert(!sg.right && !sa_side());
    for(unsigned i=0;i<5;i++) {
        const volatile sg_hit *h=sg_hits[0][lead]+i+(i>=3);
        assert(first[i].step==h->step && first[i].note==h->note &&
               first[i].phase==h->phase && first[i].gate==h->gate);
    }
    /* A tap in the middle changes that note alone. The old opening
     * survives even when the original notes were right together. */
    track_key(1,11,48);
    assert(t->count==6 && track_mask(lead,2)==filled);
    assert(br_part[lead].step[2] && br_part[lead].step[5] && br_part[lead].step[9]);
    assert(BR_STEP_NOTE(br_part[lead].step[33])==sg_tonic(&sg.dial,lead)+sg_pitch(11));
    /* Play into two members. This time the entire run makes room.
     * The inserted note in the gap and the second run both survive. */
    track_key(2,10,43);
    unsigned changed=(filled&~7u)|6;
    assert(t->count==5 && track_mask(lead,2)==changed);
    reach(33);
    assert(!sg.right && !sa_side());
    assert(BR_STEP_NOTE(br_part[lead].step[33])==sg_tonic(&sg.dial,lead)+sg_pitch(11));
    assert(BR_STEP_NOTE(br_part[lead].step[34])==sg_tonic(&sg.dial,lead)+sg_pitch(10));
    tap(BTN_SAVE);
    assert(t->locked && !sg_monitor[lead]);
    sg_event original[5];
    memcpy(original,t->note,sizeof original);
    sg_phrase tape=sg.take;
    reach(62);
    host_note_pressed=fm1_in.notes=control_key(3,0); play_ms(32);
    assert(sg_monitor[lead]==SG_SOLO && br_live_count[lead]);
    reach(2);
    assert(sg_monitor[lead]==SG_SOLO && br_live_count[lead] && br_seq_note[lead]==255);
    fm1_in.notes=0; play_ms(16);
    assert(sg_monitor[lead]==SG_REJOIN);
    reach(11); assert(br_seq_note[lead]==255);
    reach(16); assert(!sg_monitor[lead]);
    reach(17); assert(br_seq_note[lead]==255);
    reach(33); play_ms(24);
    assert(br_seq_note[lead]==BR_STEP_NOTE(br_part[lead].step[33]));
    assert(t->count==5 && !memcmp(original,t->note,sizeof original));
    assert(!memcmp(&sg.take,&tape,sizeof tape));
    /* Changing the accompaniment changes neither pocket nor pitches. */
    host_encoder[ENC_PRESETS]=1; play_ms(15); assert(sg_lane()==0);
    track_key(20,0,30); track_key(23,3,36); track_key(28,0,55);
    reach(32);
    assert(track_mask(lead,2)==changed && !memcmp(original,t->note,sizeof original));
    tap(BTN_SAVE);
    assert(sg_tracks[0].locked);
    host_encoder[ENC_PRESETS]=1; play_ms(12);
    track_key(38,3,44); track_key(43,5,39);
    reach(48); tap(BTN_SAVE);
    assert(sg_tracks[1].locked && sg_tracks[0].locked && t->locked);
    for(unsigned block=0;block<4;block++) {
        reach((block*16)&63);
        assert(track_mask(lead,block)==(block&1?0:changed));
        assert(!memcmp(original,t->note,sizeof original));
    }
    host_encoder[ENC_PRESETS]=1;play_ms(12);
    host_note_pressed=fm1_in.notes=control_key(9,0); play_ms(15);
    assert(sg_monitor[2]==SG_SOLO);
    host_encoder[ENC_PRESETS]=1; play_ms(10);
    fm1_in.notes=0; play_ms(8);
    assert(sg_monitor[2]==SG_REJOIN);
    tap(BTN_PLAY);
    assert(!br_playing && t->locked && !sg_monitor[2] && sg.song==SG_KEPT);
    tap_clean();
    assert_count_only();
    tap(BTN_SAVE);
    assert(!sg_tracks[0].locked && t->locked);
    unsigned other=0;
    for(unsigned p=0;p<3;p++) if(sg_archive.part[6+p].count) other|=1u<<p;
    sg_scene(1); play_ms(20);
    assert(sg_user.selected==1 && sg_layers()==other);
    sg_scene(-1); play_ms(20);
    assert(sg_user.selected==0 && sg_layers()==6 && t->locked && sg_tracks[1].locked);
    assert(track_mask(lead,0)==0 || sg.performing==SG_COUNTING);
    tap(BTN_PLAY);
    assert(sg_commit());
    sg_memory_boot(); play_ms(30);
    assert(!sg_store.blocked && sg_layers()==6 && t->locked && sg_tracks[1].locked);
    assert_count_only();
    tap(BTN_PLAY);
    puts("Fixed phrases, punch groups, live locked notes, independent locks and key returns passed");
}
/* The first note of each bar is different. Leave room for edits in
 * both halves. The last beat steps over a join without a metronomic
 * run, so timing alone cannot confuse a third bar with an overdub. */
static void paired_run(unsigned bars)
{
    for(unsigned b=0;b<bars;b++) {
        track_key(16*b,2+b,41);
        track_key(16*b+2,9,42);
        track_key(16*b+4,7,43);
        track_key(16*b+12,4,44);
        assert(sg_phrase_bars()==2*(b/2+1));
    }
}
static void check_pairs(void)
{
    for(unsigned bars=1;bars<=6;bars++) {
        track_start((bars+1)&3);
        paired_run(bars);
        unsigned span=(bars+1)&~1u;
        assert(sg.take.count==4*bars && sg_phrase_bars()==span);
        assert(!sg_layers());
        if(bars&1) {
            reach(16*(bars&3));
            assert(!track_mask(2,bars&3) && !sg.tape.round && sg.ready==2);
        }
        for(unsigned b=0;b<2*span;b++) {
            unsigned block=(span+b)&3,which=b%span;
            reach(16*block); play_ms(23);
            assert(sg.now.played==2 && sg.tape.round==b+1);
            if(which==bars) { assert(!track_mask(2,block)); continue; }
            assert(track_mask(2,block)==0x1015);
            assert(br_seq_note[2]==sg_tonic(&sg.dial,2)+sg_pitch(2+which));
            for(unsigned j=0;j<4;j++) {
                const volatile sg_hit *h=&sg_hits[block][2][j];
                const sg_hit *original=&sg.take.hit[4*which+j];
                assert(h->gate==original->gate && h->step==(original->step&15));
                assert(h->phase==sg_placed(4*which+j));
            }
        }
        tap(BTN_PLAY);
    }
    puts("One through six played bars returned in full pairs across the audio ring");
}
static void check_late_edit(void)
{
    track_start(SG_TRAIN);
    paired_run(6);
    /* Listen through four bars of the repeat, then fill bar five. */
    for(unsigned b=6;b<=10;b++) reach(16*(b&3));
    sg_phrase six=sg.take;
    for(unsigned i=0;i<six.count;i++) six.hit[i].phase=sg_placed(i);
    track_key(40,11,49);
    sg_track *t=&sg_tracks[2];
    assert(t->bar==4 && t->bars==6 && t->count==25 && sg_phrase_bars()==6);
    assert(sg_heard.count==25 && sg_heard.hit[19].step==72);
    for(unsigned i=0;i<24;i++) {
        const sg_event *e=t->note+i+(i>=19);
        const sg_hit *h=six.hit+i;
        assert(e->at==h->step && e->gate==h->gate && e->phase==h->phase);
        assert(BR_STEP_NOTE(e->word)==sg_tonic(&sg.dial,2)+sg_pitch(h->note));
    }
    /* A single replacement, then confirmation of that group alone. */
    track_key(50,14,44);
    assert(t->bar==5 && t->count==25 && t->note[21].at==80);
    track_key(52,10,42);
    assert(t->count==24 && t->bars==6 && t->note[21].at==82 && t->note[23].at==92);
    assert(sg_heard.count==24 && sg_heard.hit[21].note==14 && sg_heard.hit[22].note==10);
    for(unsigned b=0;b<6;b++) {
        reach(16*(b&3));
        assert(track_mask(2,b&3)==(b==4?0x1115:b==5?0x1014:0x1015));
    }
    tap(BTN_ARP);
    assert(t->bars==6 && t->bar==5 && t->count==25);
    assert(t->note[19].at==72 && t->note[21].at==80 && t->note[22].at==82);
    reach(32); assert(t->bar==0 && track_mask(2,2)==0x1015);
    tap(BTN_PLAY);
}
static void check_overhold(void)
{
    track_start(SG_TRAIN);
    paired_run(1);
    reach(62); play_ms(10);
    host_note_pressed=fm1_in.notes=control_key(11,0); play_ms(22);
    reach(3); play_ms(8); fm1_in.notes=0; play_ms(11);
    sg_track *t=&sg_tracks[2];
    assert(t->bars==2 && t->count==3 && t->note[2].at==30);
    assert(t->note[0].at==4 && t->note[1].at==12);
    assert(t->note[2].gate>=78 && t->note[2].gate<=82);
    for(unsigned i=0;i<2;i++) {
        unsigned at=30+32*i;
        reach(at); play_ms(25);
        for(unsigned j=0;j<5;j++) {
            reach((at+j)&63); play_ms(6);
            assert(br_seq_note[2]==sg_tonic(&sg.dial,2)+sg_pitch(11));
        }
        reach((at+5)&63); play_ms(34); assert(br_seq_note[2]==255);
        reach((at+6)&63); play_ms(27);
        assert(br_seq_note[2]==sg_tonic(&sg.dial,2)+sg_pitch(7));
    }
    tap(BTN_ARP);
    assert(!sg_layers() && sg_phrase_bars()==2 && sg.take.count==4);
    tap(BTN_PLAY);
}
static void hold(unsigned b,unsigned ms)
{
    host_pressed=fm1_in.buttons=1u<<b;
    play_ms(ms);
    fm1_in.buttons=0;host_released=1u<<b;
    play_ms(15);
}
/* The count has to be on screen for the whole hold: 3, 2, 1, then gone. */
static void count_down(const char *part)
{
    int hidden=sg.hidden;
    host_pressed=fm1_in.buttons=1u<<BTN_SEQ;
    play_ms(290); assert(!sg.cue || strcmp(sg.cue,part));
    for(int left=3;left;left--) {
        play_ms(left==3?20:1000);
        assert(sg.cue && !strcmp(sg.cue,part) && sg.amount==left);
        assert(!sg_tracks[sg_lane()].cleared);
        frame(70+left);
    }
    play_ms(670); assert(sg.amount==1 && !sg_tracks[sg_lane()].cleared);
    play_ms(40);  assert(sg_tracks[sg_lane()].cleared && !strcmp(sg.cue,"CLEARED"));
    play_ms(400); assert(!strcmp(sg.cue,"CLEARED"));
    fm1_in.buttons=0;host_released=1u<<BTN_SEQ;
    play_ms(15); assert(sg.hidden==hidden);
}
/* STOP keeps the line, the other parts and the locks. SEQ clears them all
 * while the clock stands still, and ARP brings them back until the next PLAY. */
static void check_song(void)
{
    static sg_track before[3];
    static unsigned first[2][3];
    for(unsigned scene=0;scene<4;scene++) {
        lead_in=1;
        track_start(scene);
        assert(!sg.song);
        paired_run(2);
        lead_in=0; /* From here a key at rest is only itself. */
        host_encoder[ENC_PRESETS]=1; play_ms(20); assert(sg_lane()==0);
        track_key(33,3,56); track_key(36,8,57);
        reach(16); tap(BTN_SAVE); assert(sg_tracks[0].locked);
        for(int k=0;k<4;k++) reach((sg.pos+16)&48);
        assert(sg_tracks[2].count==8 && sg_tracks[0].count);
        sg_phrase take=sg.take;
        /* The count is over, so STOP and PLAY lead straight into the song. */
        for(int again=0;again<3;again++) {
            reach(again*7+5);
            tap(BTN_PLAY);
            assert(!br_playing && sg.song==SG_KEPT && !sg.performing && !sg.pos && sg.ready==2);
            assert(!memcmp(&take,&sg.take,sizeof take) && sg_tracks[0].locked);
            memcpy(before,sg_tracks,sizeof before);
            sg_home(); check_transfer(1); assert(sa.notes==2);
            for(unsigned b=0;b<2;b++) for(unsigned p=0;p<3;p++) {
                unsigned mask=track_mask(p,b);
                assert(p==1 || !sg_tracks[p].count || mask);
                if(!again) first[b][p]=mask;
                else assert(mask==first[b][p]);
            }
            /* A key at rest still only sounds. */
            track_key(0,6,40);
            assert(!memcmp(&take,&sg.take,sizeof take) && !memcmp(before,sg_tracks,sizeof before));
            tap(BTN_PLAY);
            assert(br_playing && sg.performing==SG_PLAYING && !sg.song);
            reach(3); assert(track_mask(2,0)==first[0][2] && track_mask(0,0)==first[0][0]);
            reach(18); assert(track_mask(2,1)==first[1][2] && track_mask(0,1)==first[1][0]);
        }
        /* Drift and the scale can change while the song waits. */
        tap(BTN_PLAY);
        host_encoder[ENC_KNOB3]=-60; play_ms(20);
        assert(!sg.dial.drift && !sg.next.drift && !sg.now.drift && !sg.replan);
        /* Letting go early keeps it. */
        hold(BTN_SEQ,2900); assert(sg.song==SG_KEPT);
        host_pressed=fm1_in.buttons=1u<<BTN_SEQ;
        for(int left=3;left;left--) {
            play_ms(left==3?320:1000);
            assert(sg.cue && !strcmp(sg.cue,"CLEAR SONG") && sg.amount==left);
        }
        play_ms(720); assert(sg.song==SG_CLEARED && sg.cue && !strcmp(sg.cue,"SONG CLEARED"));
        fm1_in.buttons=0; host_released=1u<<BTN_SEQ; play_ms(15);
        check_transfer(1); assert(!sa.notes && sg_undo_ready());
        assert(!sg_archive.part[6*scene].count);
        hold(BTN_SEQ,600); assert(sg.cue && !strcmp(sg.cue,"NO NOTES") && sg.song==SG_CLEARED);
        tap(BTN_ARP);
        assert(sg.song==SG_KEPT && sg_archive.part[6*scene].count==before[0].count);
        assert(!memcmp(&take,&sg.take,sizeof take) && sg_tracks[0].locked);
        for(unsigned p=0;p<3;p++) assert(sg_tracks[p].count==before[p].count &&
            !memcmp(sg_tracks[p].note,before[p].note,before[p].count*sizeof(sg_event)));
        tap(BTN_PLAY); assert(sg.performing==SG_PLAYING); reach(3);
        assert(track_mask(2,0)==first[0][2] && track_mask(0,0)==first[0][0]);
        /* The next PLAY after a clear is the count, with nothing under it. */
        tap(BTN_PLAY); hold(BTN_SEQ,3300); assert(sg.song==SG_CLEARED);
        tap(BTN_PLAY);
        assert(br_playing && sg.performing==SG_COUNTING && !sg.song && !sg_layers() && !sg_undo_ready());
        assert(!sg_tracks[0].locked && !sg.tape.on);
        track_key(4,5,60); assert(sg.take.count==1 && sg.performing==SG_PLAYING);
        track_key(8,7,60); track_key(12,9,60);
        reach(17); tap(BTN_PLAY); assert(sg.song==SG_KEPT);
        /* An undo at rest changes the waiting bars at once. */
        unsigned count=sg.take.count;
        tap(BTN_ARP); assert(sg.take.count<count);
        tap(BTN_PLAY); if(br_playing) tap(BTN_PLAY);
    }
    /* A frozen loop waits for PLAY as well. */
    lead_in=1; track_start(1); paired_run(2); lead_in=0; reach(34); tap(BTN_REC); assert(sg.cued);
    reach(5); tap(BTN_PLAY);
    assert(sg.song==SG_KEPT && sg.cued==1+1%sg_current()->count);
    tap(BTN_PLAY); assert(sg.performing==SG_PLAYING && sg.cued);
    tap(BTN_REC); assert(!sg.cued);
    /* Another machine's Start brings the song back too. */
    tap(BTN_PLAY); assert(sg.song==SG_KEPT);
    sg_user.midi[SG_TRANSPORT]=SG_IN; sg_standby();
    assert(sg.song==SG_KEPT && track_mask(2,0));
    br_playing=1; play_ms(12);
    assert(sg.performing==SG_PLAYING && !sg.song && track_mask(2,0));
    /* Its Stop is a pause. Holding SEQ then clears what was playing. */
    br_playing=0; play_ms(12); assert(sg.performing==SG_PLAYING);
    hold(BTN_SEQ,3300); assert(sg.song==SG_CLEARED);
    tap(BTN_ARP); assert(sg.song==SG_KEPT);
    hold(BTN_SEQ,3300); assert(sg.song==SG_CLEARED);
    br_playing=1; play_ms(12);
    assert(sg.performing==SG_COUNTING && !sg.song && !sg_layers());
    br_playing=0; sg_user.midi[SG_TRANSPORT]=SG_OFF;
    lead_in=1; track_start(0);
    puts("STOP kept the song, SEQ cleared it, ARP and external Start brought it back");
}
/* The knobs of HOME, SEL and FX have their names for two seconds. */
static void check_names(void)
{
    track_start(3); paired_run(2); reach(33);
    for(int n=0;n<3;n++) {
        tap(!n?BTN_SEL:n==1?BTN_FX:BTN_HOME); check_transfer(1); assert(sa.names && !sa.focus);
        play_ms(1900); check_transfer(1); assert(sa.names);
        play_ms(120); check_transfer(1); assert(!sa.names && sa.notes==2);
        host_encoder[ENC_KNOB2]=2; play_ms(15); check_transfer(1);
        assert(sa.names==(n<2) && sa.focus==2);
        play_ms(1950); check_transfer(1); assert(sa.names==(n<2));
        play_ms(70); check_transfer(1); assert(!sa.names && sa.notes==2);
    }
    /* On HOME itself no knob and no button brings them back. */
    for(int k=0;k<4;k++) {
        host_encoder[ENC_KNOB1+k]=2; play_ms(15); check_transfer(1); assert(!sa.names);
    }
    tap(BTN_HOME); check_transfer(1); assert(!sa.names);
    /* ENV and a second press of FX also come back to HOME. */
    tap(BTN_ENV); check_transfer(1); assert(!sa.names);
    tap(BTN_HOME); check_transfer(1); assert(sa.names && !sa.page);
    /* The bar under BPM stays in its column at both ends. */
    for(int d=-200;d<=400;d+=600) {
        tap(BTN_FX); tap(BTN_FX); assert(!sg.page);
        host_encoder[ENC_KNOB1]=d; play_ms(15); check_transfer(1);
        assert(sa.names && sg.tempo==(d<0?60:220));
        unsigned lit=0;
        for(unsigned x=0;x<240;x++) lit+=x<60 && fb[235*240+x]==sa.ink[SI_AMBER];
        assert(lit==(d<0?0:48));
    }
    tap(BTN_FX); tap(BTN_PLAY); check_transfer(1); assert(sa.names);
    play_ms(2100); check_transfer(1); assert(!sa.names);
    track_start(0);
    puts("Knob names came and went on HOME, SEL and FX");
}
static void check_clear(void)
{
    track_start(2);
    paired_run(2);
    reach(33);
    vary();
    assert(sg.variant);
    sg.undo=0;
    /* EDIT clears nothing while the band plays, however long it is held. */
    tap(BTN_EDIT); hold(BTN_EDIT,3300);
    assert(br_playing && sg.variant && !sg_tracks[2].cleared && !sg.undo && !sg.cue);
    /* A tap of SEQ is the roll. Letting go of the count keeps the part. */
    tap(BTN_SEQ); assert(sg.hidden && !sg.cue);
    tap(BTN_SEQ); assert(!sg.hidden && !sg.cue);
    hold(BTN_SEQ,2900);
    assert(!sg.hidden && !sg.cue && !sg_tracks[2].cleared && !sg.undo);
    /* So does anything else the player touches, and it stays ended. */
    for(int other=0;other<4;other++) {
        host_pressed=fm1_in.buttons=1u<<BTN_SEQ; play_ms(1500);
        assert(sg.amount==2);
        if(!other) { host_encoder[ENC_KNOB2]=1; play_ms(20); host_encoder[ENC_KNOB2]=-1; play_ms(20); }
        else if(other==1) { host_encoder[ENC_PRESETS]=1; play_ms(20); host_encoder[ENC_PRESETS]=-1; play_ms(20); }
        else if(other==2) { fm1_in.buttons|=1u<<BTN_HOME; host_pressed=1u<<BTN_HOME; play_ms(20); fm1_in.buttons&=~(1u<<BTN_HOME); host_released=1u<<BTN_HOME; play_ms(20); }
        else { host_note_pressed=fm1_in.notes=2; play_ms(20); fm1_in.notes=0; play_ms(20); }
        play_ms(3300);
        assert(br_playing && !sg.hidden && !sg_tracks[0].cleared && !sg_tracks[2].cleared && sg_lane()==2);
        fm1_in.buttons=0;host_released=1u<<BTN_SEQ; play_ms(15);
        assert(!sg.hidden);
    }
    sg.undo=0; reach(33);
    count_down("CLEAR LEAD");
    assert(br_playing && sg.variant && sg.undo==3);
    assert(!track_mask(2,sg.pos>>4) && !track_mask(2,((sg.pos>>4)+1)&3));
    assert(!br_live_count[2] && br_seq_note[2]==255);
    tap(BTN_ARP);
    assert(!sg_tracks[2].cleared && !sg.undo && sg.take.count==8);
    reach(0); assert(track_mask(2,0)==0x1015);
    tap(BTN_SAVE); assert(sg_tracks[2].locked);
    hold(BTN_SEQ,3300); assert(sg_tracks[2].locked && !sg_tracks[2].cleared && !sg.undo);
    host_encoder[ENC_PRESETS]=1; play_ms(20);
    assert(sg_lane()==0);
    track_key(17,3,56);track_key(20,8,57);
    reach(32);
    assert(track_mask(2,2)==0x1015);
    count_down("CLEAR BASS");
    reach(32);
    sg_track *bass=&sg_tracks[0];
    assert(sg.variant && bass->cleared && br_playing && sg_tracks[2].locked);
    assert(!track_mask(0,3) && !track_mask(0,0) && track_mask(2,0)==0x1015);
    track_key(3,10,175);
    assert(!bass->cleared && !bass->count && sg.take.count==1);
    track_key(8,6,49);
    reach(32);
    assert(track_mask(0,2)==0x108 && track_mask(2,2)==0x1015);
    tap(BTN_REC);assert(sg.cued);
    hold(BTN_SEQ,3300);assert(sg.cued && !bass->cleared && !sg.hidden);
    tap(BTN_PLAY);sg_drop_tracks();
    puts("Live clear, undo, protected locks, REC and clean re-entry passed");
}
/* Start the display just before a clock edge. Let the audio actually
 * advance before painting the last strip. A stale step here makes a
 * recorded note jump seven pixels left for exactly one frame. */
static void check_ribbon_clock(void)
{
    track_start(3);
    track_key(0,4,46);track_key(2,7,41);track_key(4,5,49);
    for(unsigned i=0;i<30;i++) {
        reach((5+i)&63);
        while(br_seq_frames[0]>256)play_ms(1);
        sg_repaint();
        for(unsigned k=0;k<5;k++) sg_draw();
        assert(sg.strip==5);
        unsigned old=sg.pos;
        int32_t audio[512]={0};
        app_audio(audio,256); sg_tick();
        assert(sg.pos==((old+1)&63));
        sg_draw();
        assert(!sg.strip && sa.step==(sg.pos&15) && sa.phase/32==sa.step);
        if(sg.pos<16)assert(note_pixels(0,SI_ROLL+sa.player));
    }
    tap(BTN_PLAY);
}
static void check_archive(void)
{
    sg_stop();
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot();
    sg_user.place[0].tempo=93; assert(sg_commit());
    sg_track t={.bars=2,.count=SG_NOTES};
    for(unsigned j=0;j<SG_NOTES;j++)
        t.note[j]=(sg_event){BR_NOTE_STEP(56+j%7,84),j/2,260+j,5*j,SG_PLAYED,0,0};
    for(unsigned id=0;id<5;id++) assert(sg_file_track(id,&t,0));
    assert(!sg_file_track(6,&t,0) && sg_offset(24)==240);
    sg_user.place[0].tempo=125;
    assert(sg_commit() && sg_store.latest==4);
    /* Each page can tear before the final commit. Keep the previous
     * complete performance, including the last high-resolution event. */
    for(unsigned page=0;page<4;page++) {
        sg_user.place[0].tempo=177;
        assert(sg_file_track(0,0,0));
        sg_cut=page*SG_ENTRY+SG_ENTRY-1;
        assert(!sg_commit());
        sg_cut=-1;
        sg_memory_boot();
        assert(!sg_store.blocked && sg.tempo==125 && sg_offset(24)==240);
        assert(!memcmp(sg_archive.note+192,t.note,sizeof t.note));
    }
    sg_defaults(0);
    assert(!sg_offset(24) && sg_commit());
    sg_memory_boot();
    assert(!sg_store.blocked && !sg_offset(24));
    /* Archive pressure must never turn a failed SAVE into a working
     * layer, or replace the previous loop when REC cannot fit. */
    track_start(0);
    for(unsigned id=6;id<11;id++) assert(sg_file_track(id,&t,0));
    track_key(0,4,51); track_key(3,7,55); track_key(6,5,40);
    assert(!sg_layers());
    tap(BTN_SAVE);
    assert(!sg_layers() && !sg_tracks[2].locked && !strcmp(sg.cue,"LOCK FULL"));
    tap(BTN_REC);
    assert(!sg.cued && !sg_layers() && !sg_current()->count && !strcmp(sg.cue,"LOOP FULL"));
    tap(BTN_PLAY);
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot();
    puts("Full locks, sub-step REC, interrupted four-page writes and reset passed");
}
/* A retained loop rewinds its notes, not the live call above them.
 * Test a new, opposite gesture after both PLAY and clear/undo. */
static void check_rewound_calls(void)
{
    for(unsigned lane=0;lane<2;lane++) {
        lead_in=1; track_start(SG_PORTER);
        host_encoder[ENC_PRESETS]=lane?-1:1; play_ms(20);
        assert(sg_lane()==lane);
        track_key(0,4,41); track_key(2,6,42); track_key(4,8,43);
        assert(sg_kept()==lane);
        lead_in=0;
        for(unsigned again=0;again<=2;again++) {
            /* Leave an eligible phrase and a real reply in the live bar. */
            unsigned bar=0;
            while(!sg.now.ending || (sg.pos&15)) {
                reach((sg.pos+16)&48);
                assert(++bar<32);
            }
            unsigned at=sg.pos, end=sg_syllable(&sg.now,sg.now.ending)>>4;
            int k=again==1?-1:1;
            track_key(at,6-k*2,42);
            track_key(at+2,6,42);
            track_key(at+4,6+k*2,42);
            int wanted=sg_call_direction(&sg.now,lane,end);
            assert(wanted*k<0);
            reach(at+end);
            unsigned i=sg.now.ending;
            int turn=(int)(sg_syllable(&sg.now,i)&15)-(int)(sg_syllable(&sg.now,i-1)&15);
            assert(sg.now.answered && turn*wanted>0);
            tap(BTN_PLAY);
            assert(!br_playing && sg.song==SG_KEPT);
            if(again==1) {
                hold(BTN_SEQ,3300);
                assert(sg.song==SG_CLEARED);
                tap(BTN_ARP);
            }
            assert(sg.song==SG_KEPT && !sg.size && !sg.now.answered && !sg.now.fresh);
            if(again<2) { tap(BTN_PLAY); assert(br_playing); }
        }
    }
    lead_in=1;
    puts("Keys and Bass took new directions after STOP, PLAY and clear/undo");
}

/* EDIT held at rest forgets what was played in this place: the line, the
 * locks, the REC loop, the figures and the favourite. The settings of the
 * place, the shared ones and the other three places stay, on screen and in
 * the journal. */
static struct {
    sg_state user; sg_history saved;
    sg_index part[24]; uint8_t take[4]; sg_event event[SG_CAPACITY];
    uint8_t mix[4],space[3],scale[2],reverb,tempo;
    int8_t tuning[12];
} kept;
static void keep_all(void)
{
    kept.user=sg_user; kept.saved=sg_saved;
    memcpy(kept.part,sg_archive.part,sizeof kept.part);
    memcpy(kept.take,sg_archive.take,sizeof kept.take);
    memcpy(kept.event,sg_archive.note,sizeof kept.event);
    memcpy(kept.mix,sg.mix,sizeof kept.mix); memcpy(kept.space,sg.space,sizeof kept.space);
    memcpy(kept.scale,sg_scale,sizeof kept.scale);
    kept.reverb=sg.reverb; kept.tempo=sg.tempo;
    for(unsigned n=0;n<12;n++) kept.tuning[n]=sg_tuning[n];
}
#define KEPT(now,then) assert(!memcmp(&(now),&(then),sizeof(now)))
/* What was played in one place, exactly as it was. */
static void notes_kept(unsigned s)
{
    KEPT(sg_user.place[s].line,kept.user.place[s].line);
    KEPT(sg_user.place[s].loop,kept.user.place[s].loop);
    assert(sg_user.place[s].count==kept.user.place[s].count && sg_archive.take[s]==kept.take[s]);
    KEPT(sg_user.phase[s],kept.user.phase[s]);
    KEPT(sg_saved.phrase[s],kept.saved.phrase[s]);
    KEPT(sg_saved.accents[s],kept.saved.accents[s]);
    KEPT(sg_saved.extra[s],kept.saved.extra[s]);
    KEPT(sg_saved.idea[s],kept.saved.idea[s]);
    /* Clearing another place moves these in the shared archive. */
    for(unsigned id=6*s;id<6*s+6;id++) {
        unsigned at=0;
        for(unsigned i=0;i<id;i++) at+=kept.part[i].count;
        KEPT(sg_archive.part[id],kept.part[id]);
        assert(!memcmp(sg_archive.note+sg_offset(id),kept.event+at,kept.part[id].count*sizeof(sg_event)));
    }
}
static void only_notes_gone(unsigned s)
{
    sg_place_state *p=&sg_user.place[s];
    const sg_place_state *q=&kept.user.place[s];
    assert(!p->line.on && !p->count && !sg_archive.take[s]);
    assert(!sg_saved.phrase[s].count && !sg_saved.idea[s].gap[0]);
    for(unsigned j=0;j<SG_THEMES;j++) assert(!sg_saved.bank[s][j].weight);
    for(unsigned id=6*s;id<6*s+6;id++) assert(!sg_archive.part[id].count && !sg_archive.part[id].bars);
    /* The key and scale travel in held, with the split of the two sends. */
    KEPT(p->held,q->held); KEPT(p->mix,q->mix); KEPT(p->space,q->space);
    assert(p->tempo==q->tempo && p->local==q->local);
    assert(p->dial.scene==s && p->dial.weight==q->dial.weight &&
           p->dial.drift==q->dial.drift && p->dial.key==q->dial.key);
    assert(sg_user.selected==s);
    KEPT(sg_user.filter_offset,kept.user.filter_offset); KEPT(sg_user.voice,kept.user.voice);
    KEPT(sg_user.tone,kept.user.tone); KEPT(sg_user.octave,kept.user.octave);
    KEPT(sg_user.midi,kept.user.midi);
    KEPT(sg_saved.level,kept.saved.level); KEPT(sg_saved.shape,kept.saved.shape);
    assert(sg_saved.attenuation==kept.saved.attenuation);
    for(unsigned j=0;j<SG_SCENES;j++) if(j!=s) {
        KEPT(sg_user.place[j],kept.user.place[j]);
        KEPT(sg_saved.bank[j],kept.saved.bank[j]); KEPT(sg_saved.detail[j],kept.saved.detail[j]);
        KEPT(sg_saved.tail[j],kept.saved.tail[j]); KEPT(sg_saved.cast[j],kept.saved.cast[j]);
        KEPT(sg_saved.bass[j],kept.saved.bass[j]);
        assert(sg_saved.stress[j]==kept.saved.stress[j] && sg_user.kept[j]==kept.user.kept[j]);
        notes_kept(j);
    }
    /* The knobs and the pitches in use, not only their saved copies. */
    KEPT(sg.mix,kept.mix); KEPT(sg.space,kept.space);
    assert(sg.reverb==kept.reverb && sg.tempo==kept.tempo);
    assert(sg_scale[0]==kept.scale[0] && sg_scale[1]==kept.scale[1]);
    for(unsigned n=0;n<12;n++) assert(sg_tuning[n]==kept.tuning[n]);
}
#undef KEPT
/* A lead line and a locked bass, a loop if asked, then every setting moved
 * while the song waits at STOP. */
static void fill_place(unsigned scene,int loop)
{
    lead_in=1; track_start(scene);
    paired_run(2);
    lead_in=0;
    host_encoder[ENC_PRESETS]=1; play_ms(20); assert(sg_lane()==0);
    track_key(33,3,56); track_key(36,8,57);
    reach(16); tap(BTN_SAVE); assert(sg_tracks[0].locked);
    if(loop) { reach(34); tap(BTN_REC); assert(sg.cued); }
    reach(5); tap(BTN_PLAY); assert(!br_playing && sg.song==SG_KEPT);
    tap(BTN_HOME); turn_tone(1); tap(BTN_OCT_UP);
    host_encoder[ENC_KNOB1]=-7-(int)scene; host_encoder[ENC_KNOB2]=-5; host_encoder[ENC_KNOB3]=4;
    host_encoder[ENC_KNOB4]=6; host_encoder[ENC_SELECT]=3; play_ms(20);
    tap(BTN_SEL); host_encoder[ENC_KNOB2]=-4; host_encoder[ENC_KNOB4]=-6; host_encoder[ENC_SELECT]=-3; play_ms(20);
    tap(BTN_HOME); tap(BTN_FX);
    host_encoder[ENC_KNOB1]=5; host_encoder[ENC_KNOB2]=-6; host_encoder[ENC_KNOB3]=2;
    host_encoder[ENC_KNOB4]=3; host_encoder[ENC_SELECT]=-20; play_ms(20);
    tap(BTN_HOME); tap(BTN_EDIT);
    host_encoder[ENC_KNOB1]=2; host_encoder[ENC_KNOB2]=4; play_ms(20);
    tap(BTN_HOME);
    /* check_shared and check_motif_bank teach these two by hand. */
    sg_saved.idea[scene]=(sg_idea){{4,7,5},{2,2}};
    sg_saved.bank[scene][0]=(sg_theme){.head={{4,7,5},{2,2}},.weight=8};
    assert(sg_scale[0]==SG_OWN_KEY+2 && sg_scale[1]==4 && sg_filter()!=64 && sg.reverb!=sg.space[1]);
    assert(sg_octave(scene,0)==1 && sg_user.tone[scene][0] && *sg_shape(scene,0) && sg_saved.attenuation);
    assert(sg_saved.phrase[scene].count && sg_archive.part[6*scene].count);
    assert(!!sg_current()->count==loop && !!sg_archive.take[scene]==loop);
}
static void check_note_reset(void)
{
    static const uint8_t with[]={BTN_SEQ,BTN_FX,BTN_LFO,BTN_SAVE};
    for(unsigned scene=0;scene<SG_SCENES;scene++) {
        memset(sg_flash,0xff,sizeof sg_flash);
        sg_memory_boot(); play_ms(20); sg_stop();
        fill_place((scene+1)%SG_SCENES,0);
        fill_place(scene,1);
        if(!scene) {
            keep_all();
            /* A tap is the page. */
            tap(BTN_EDIT); assert(sg.page==SG_EDIT);
            tap(BTN_EDIT); assert(!sg.page); notes_kept(scene);
            /* Too short for the reset, too long for a tap. */
            hold(BTN_EDIT,1990); assert(!sg.page && !sg.cue); notes_kept(scene);
            /* Another button ends the hold, whichever goes down first, and
             * letting go of it does not start the hold again. */
            for(unsigned i=0;i<2*sizeof with;i++) {
                unsigned edit=1u<<BTN_EDIT,other=1u<<with[i/2],first=i&1?other:edit;
                host_pressed=fm1_in.buttons=first; play_ms(100);
                host_pressed=(edit|other)&~first; fm1_in.buttons=edit|other; play_ms(2100);
                fm1_in.buttons=edit; host_released=other; play_ms(2100);
                assert(!sg.cue || strcmp(sg.cue,"NOTES RESET"));
                fm1_in.buttons=0; host_released=edit; play_ms(15);
                tap(BTN_HOME); sg.hidden=0; notes_kept(scene);
            }
            /* So does a white key, also after it comes up. */
            host_pressed=fm1_in.buttons=1u<<BTN_EDIT; play_ms(600);
            host_note_pressed=fm1_in.notes=control_key(3,0); play_ms(60);
            fm1_in.notes=0; play_ms(2500);
            fm1_in.buttons=0; host_released=1u<<BTN_EDIT; play_ms(15); notes_kept(scene);
            /* While the band plays it does nothing at all. */
            tap(BTN_PLAY); assert(br_playing && sg.performing==SG_PLAYING);
            hold(BTN_EDIT,3300);
            assert(br_playing && !sg.page && sg_tracks[0].locked); notes_kept(scene);
            tap(BTN_PLAY); assert(!br_playing && sg.song==SG_KEPT); play_ms(600);
        }
        assert(sg_commit());
        keep_all();
        unsigned serial=sg_store.serial,filter=sg_filter();
        host_pressed=fm1_in.buttons=1u<<BTN_EDIT; play_ms(2000);
        assert(sg.cue && !strcmp(sg.cue,"RESET NOTES") && sg.meter==63); notes_kept(scene);
        play_ms(1); assert(sg.cue && !strcmp(sg.cue,"NOTES RESET"));
        /* Once per press, however long it lasts. */
        play_ms(2500); assert(!sg.cue || strcmp(sg.cue,"RESET NOTES"));
        fm1_in.buttons=0; host_released=1u<<BTN_EDIT; play_ms(40);
        assert(!br_playing && !sg.cued && !sg.song && !sg.tape.on && !sg.take.count);
        assert(!sg_layers() && !sg_tracks[0].locked && !sg_undo_ready());
        assert_empty_score(); only_notes_gone(scene);
        assert(sg_filter()==filter && br_master.fx.filter==filter);
        /* PLAY finds nothing to repeat. */
        tap(BTN_PLAY); assert_count_only(); tap(BTN_PLAY); assert(!br_playing);
        /* The same after a restart, from what the device wrote by itself. */
        for(unsigned n=0;sg_store.changed && n<150;n++) play_ms(100);
        assert(!sg_store.changed && !sg_store.blocked && sg_store.serial>serial);
        sg_memory_boot(); assert(!sg_store.blocked); only_notes_gone(scene);
        play_ms(44); assert_count_only();
        /* A new line starts from its first key. */
        track_key(4,5,60); assert(sg.take.count==1 && sg.performing==SG_PLAYING);
        tap(BTN_PLAY);
    }
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot(); play_ms(20); sg_stop();
    lead_in=1;
    puts("EDIT forgot the notes of one place and kept its settings, the other places and a playing band");
}

static void check_tracks(void)
{
    check_hands();
    check_bass();
    check_rolls();
    check_long_lock();
    check_punch();
    check_pairs();
    check_late_edit();
    check_overhold();
    check_clear(); check_song(); check_note_reset(); check_rewound_calls(); check_names();
    check_ribbon_clock();
    check_archive();
}
