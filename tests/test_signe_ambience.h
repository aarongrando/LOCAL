/* SPDX-License-Identifier: GPL-3.0-only */
/* The sound of the places, with the sample file the package carries. */
static uint32_t amb_peak(unsigned blocks)
{
    uint32_t peak=0;
    for(unsigned n=0;n<blocks;n++) {
        int32_t out[512]={0};
        sg_ambience(out,256,4096);
        for(unsigned i=0;i<512;i++) { uint32_t v=out[i]<0?-out[i]:out[i]; if(v>peak) peak=v; }
    }
    return peak;
}
static void check_ambient_departure(void)
{
    /* The next place can open its Air all the way without bringing
     * the beach back in on the first tick. */
    sg_amb.place=SG_SURF; sg_amb.phase=SG_AMB_BAND; sg_amb.on=1;
    sg_amb.level=64; sg_amb.air=sg_amb.weight=sg_amb.filter=0;
    assert(!amb_peak(400) && sg_amb_run.env==4096);
    sg_amb.place=SG_WOODS; sg_amb.phase=SG_AMB_COUNT; sg_amb.air=127;
    assert(!amb_peak(84));
    sg_amb.on=0; amb_peak(100);

    /* Leave mid-call. The bird should recede before the waves.
     * Replay each block with opposite Air and filter settings in
     * the woods. All samples on the way out must be identical. */
    sg_amb.place=SG_SURF; sg_amb.phase=SG_AMB_BAND; sg_amb.on=1;
    sg_amb.air=14; sg_amb.weight=92; sg_amb.filter=64;
    assert(amb_peak(400) && sg_amb_run.env==4096);
    sg_amb_voice *bird=sg_amb_run.voice+SG_AMB_LOOPS;
    sg_amb_play(bird,SA_TERN,sg_amb_gain[SA_TERN],75,-10);
    amb_peak(38);
    int32_t start=bird->left;
    assert(start>0);
    sg_amb.place=SG_WOODS; sg_amb.phase=SG_AMB_COUNT;
    for(unsigned n=0;n<64;n++) {
        uint8_t saved[sizeof sg_amb_run];
        int32_t a[512]={0},b[512]={0};
        memcpy(saved,&sg_amb_run,sizeof saved);
        sg_amb.air=127; sg_amb.filter=0; sg_ambience(a,256,4096);
        memcpy(&sg_amb_run,saved,sizeof saved);
        sg_amb.air=0; sg_amb.filter=64; sg_ambience(b,256,4096);
        assert(!memcmp(a,b,sizeof a));
        if(!n) assert(bird->left>0 && bird->left<start);
    }
    assert(!bird->data && sg_amb_run.env && sg_amb_run.voice[0].left);
    sg_amb.on=0; amb_peak(100);
    sg_amb.filter=0; sg_amb.air=sg_amb.weight=127;
}
/* Force an audio IRQ before the destination is published, both while
 * resetting the engines and while they are ready. The field must take
 * the very same path as a normal change, even if a call is due. */
static void check_travel_half(void)
{
    assert(br_ready && !br_playing && !sg_amb_run.active);
    for(unsigned s=0;s<4;s++) {
        sg_amb.place=s; sg_amb.phase=SG_AMB_BAND; sg_amb.on=1;
        sg_amb.level=127; sg_amb.air=100; sg_amb.weight=127; sg_amb.filter=0;
        assert(amb_peak(400) && sg_amb_run.env==4096);
        sg_amb_run.wait=1; ++sg_amb.car; ++sg_amb.train;
        uint8_t before[sizeof sg_amb_run];
        memcpy(before,&sg_amb_run,sizeof before);
        int32_t dry[2]={12031,-6351},reference[2][512]={{0}};
        sg_amb.place=(s+1)%4;
        sg_bridge(dry,1,4096); sg_join.left=SG_JOIN;
        for(unsigned i=0;i<2;i++) sg_ambience(reference[i],256,4096);
        unsigned env=sg_amb_run.env;
        assert(env<4096 && !sg_amb_run.voice[SG_AMB_LOOPS].data);
        memcpy(&sg_amb_run,before,sizeof before);
        sg_amb.place=s;
        sg_bridge(dry,1,4096);
        assert(br_quiescent_transaction_begin_mode(BR_QUIESCENT_TRAVEL));
        assert(!br_quiescent_transaction_begin());
        for(unsigned i=0;i<2;i++) {
            int32_t out[512]={0};
            br_ready=i;
            assert(app_audio(out,256)==FM1_AUDIO_RENDER_OK);
            assert(!memcmp(out,reference[i],sizeof out));
        }
        br_quiescent_transaction_end();
        assert(sg_amb_run.env==env && !sg_amb_run.voice[SG_AMB_LOOPS].data);
        /* An ordinary load may be writing flash. Do not even advance
         * the decoder, regardless of what was playing. */
        int32_t quiet[512]={0};
        memcpy(before,&sg_amb_run,sizeof before);
        assert(br_quiescent_transaction_begin());
        assert(!br_quiescent_transaction_begin_mode(BR_QUIESCENT_TRAVEL));
        assert(app_audio(quiet,256)==FM1_AUDIO_RENDER_OK);
        br_quiescent_transaction_end();
        assert(!memcmp(before,&sg_amb_run,sizeof before));
        for(unsigned i=0;i<512;i++) assert(!quiet[i]);
        sg_amb.on=0; amb_peak(100);
        sg_amb.on=1;
        assert(br_quiescent_transaction_begin_mode(BR_QUIESCENT_TRAVEL));
        assert(app_audio(quiet,256)==FM1_AUDIO_RENDER_OK);
        br_quiescent_transaction_end();
        assert(!sg_amb_run.active);
        for(unsigned i=0;i<512;i++) assert(!quiet[i]);
        sg_amb.on=0;
    }
}
static void check_band_join(void)
{
    /* A real scene change must queue the join before restarting the count.
     * Render in uneven pieces so the fade cannot depend on the DMA length. */
    int32_t before[]={30000,-27500}, out[2*(SG_JOIN+4)], dry[2*(SG_JOIN+4)];
    sg_join.left=0;
    sg_bridge(before,1,4096);
    sg_scene(1);
    assert(sg_join.left==SG_JOIN);
    for(unsigned i=0;i<SG_JOIN+4;i++) {
        dry[2*i]=out[2*i]=-28000+(int)i*120;
        dry[2*i+1]=out[2*i+1]=31000-(int)i*73;
    }
    sg_bridge(out,1,4096);
    assert(out[0]==before[0] && out[1]==before[1]);
    sg_bridge(out+2,33,4096);
    assert(sg_join.left==SG_JOIN-34);
    sg_bridge(out+68,SG_JOIN+4-34,4096);
    for(unsigned i=0;i<SG_JOIN;i++) for(unsigned k=0;k<2;k++) {
        int n=SG_JOIN-i,j=2*i+k;
        int expected=dry[j]+((before[k]-dry[j])*n*n>>(2*SG_JOIN_BITS));
        assert(out[j]==expected && out[j]>=-32768 && out[j]<=32767);
    }
    assert(!sg_join.left && !memcmp(out+2*SG_JOIN,dry+2*SG_JOIN,8*sizeof *out));
    /* Keep MASTER in charge at the seam. Never bring a muted or
     * previously silent block back into the first new tick. */
    sg_bridge(before,1,4096);
    sg_join.left=SG_JOIN;
    memset(out,0,sizeof out);
    sg_bridge(out,8,2048);
    assert(out[0]==before[0]/2 && out[1]==before[1]/2);
    sg_bridge(out+16,1,0);
    assert(!out[16] && !out[17] && !sg_join.left);
    sg_join.left=SG_JOIN;
    out[0]=210; out[1]=-110;
    sg_bridge(out,1,4096);
    assert(out[0]==210 && out[1]==-110 && !sg_join.left);
    /* Simulate a silent half during a quiescent load. */
    assert(br_quiescent_transaction_begin());
    app_audio(out,1);
    br_quiescent_transaction_end();
    sg_join.left=SG_JOIN;
    out[0]=out[1]=0;
    sg_bridge(out,1,4096);
    assert(!out[0] && !out[1] && !sg_join.left);
    sg_scene(-1);
}

static void check_chord_departure(void)
{
    unsigned chord=control_key(4,0)|control_key(6,0)|control_key(8,0);
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot();
    for(unsigned pass=0;pass<5;pass++) {
        sg_user.selected=SG_WOODS; sg_defaults(SG_WOODS); sg_recall();
        assert(sg_prepare() && !sg_ring.left && !sg_ring.join);
        sg_select_instrument(SG_TONES);
        if(pass>=3) {
            sg_user.filter_offset[SG_WOODS]=pass==3?63:-64;
            sg_publish_filter(sg_filter());
        }
        sg_count_in(1);
        play_ms(3300);
        host_note_pressed=fm1_in.notes=chord;
        play_ms(950); fm1_in.notes=0; play_ms(12);
        assert(br_gr_key_valid && !br_gr_rv.idle && br_gr_key[0]==BR_REVERB_HALL);
        sg_scene(1); play_ms(37);
        assert(sg.now.scene==SG_TRAIN && sg.performing==SG_COUNTING);
        if(pass>=3) {
            /* Opening a new filter cannot expose the old chord. */
            assert(!sg_ring.left && !sg_ring.join && br_gr_rv.idle);
            sg_stop(); play_ms(700);
            continue;
        }
        assert(br_master.reverb_engine==BR_REVERB_ROOM && br_gr_key[0]==BR_REVERB_HALL);
        assert(sg_ring.left>30000 && (sg_ring.l || sg_ring.r));
        if(pass==0) {
            /* A second change must neither revive nor re-pitch the tail. */
            play_ms(350);
            unsigned remaining=sg_ring.left;
            assert(remaining>14000 && remaining<17000);
            sg_scene(1); play_ms(80);
            assert(sg_ring.left && sg_ring.left<remaining && br_gr_key[0]==BR_REVERB_HALL);
            play_ms(320);
            assert(!sg_ring.left && !sg_ring.join && br_gr_rv.idle);
        } else if(pass==1) {
            /* A note in the new place immediately gets its own room. */
            sg_select_instrument(SG_TONES);
            host_note_pressed=fm1_in.notes=chord;
            play_ms(55);
            assert(!sg_ring.left && !sg_ring.join && !br_gr_rv.idle);
            assert(br_gr_key_valid && br_gr_key[0]==BR_REVERB_ROOM);
            fm1_in.notes=0; play_ms(100);
        } else {
            /* A full reload always silences the old return. */
            sg_stop(); assert(sg_prepare());
            assert(!sg_ring.left && !sg_ring.join && br_gr_rv.idle);
        }
        sg_stop(); play_ms(700);
    }
}
static void check_ambient_entry(void)
{
    /* Follow the actual phrase planner. A quick tap or a very short
     * chord can have a reply, then give way to the dry pulse again.
     * Even at the slowest tempo there must be no passing sound. */
    unsigned key=control_key(7,0),chord=key|control_key(9,0)|control_key(11,0);
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot();
    for(unsigned scene=0;scene<4;scene++)for(unsigned lane=0;lane<3;lane++) {
        sg_user.selected=scene; sg_defaults(scene); sg_recall();
        sg.tempo=60;
        assert(sg_prepare());
        sg_select_instrument(lane*SG_TONES);
        sg_count_in(1);
        play_ms(4280);
        assert(sg_amb_run.env==800 && sg_amb_run.place==scene);
        /* Use each place's actual controls, including the surf above midpoint.
         * The band, the loops' balance and the call rate keep the same dial. */
        unsigned air=sg.space[1];
        unsigned prior=4096+(air>64?(air-64)*98:0);
        assert(sg_amb.air==air && sg_amb.weight==air);
        assert(4*sg_amb_trim(sg_amb.level)==prior);
        unsigned touch=lane==1?chord:key;
        host_note_pressed=fm1_in.notes=touch;
        play_ms(80); fm1_in.notes=0; play_ms(430);
        assert(sg_amb.phase==SG_AMB_PICKUP && sg_amb_run.env==1152);
        /* Simulate the very next car, train or bird being due. */
        sg_amb_run.wait=1; ++sg_amb.car; ++sg_amb.train;
        for(unsigned i=0;i<40;i++) {
            play_ms(200);
            assert(sg_amb_run.env>=800 && sg_amb_run.env<=1152);
            assert(sg_amb_run.last==SA_ITEMS);
        }
        assert(sg_amb.phase==SG_AMB_COUNT && sg_amb_run.env==800);
        /* A real hold keeps the same recording running all the
         * way from the soft pickup into the full accompaniment. */
        host_note_pressed=fm1_in.notes=touch;
        play_ms(200); assert(sg_amb.phase==SG_AMB_PICKUP);
        unsigned phase=sg_amb_run.voice[0].at;
        play_ms(1500);
        assert(sg_amb.phase==SG_AMB_BAND && sg_amb_run.env>1152);
        assert(phase!=sg_amb_run.voice[0].at);
        fm1_in.notes=0;
        play_ms(1900);
        assert(sg_amb_run.env==4096 && sg_amb_run.last==SA_ITEMS);
        sg_stop(); play_ms(650); assert(!sg_amb_run.active);
    }
}
/* The recordings do not visit every index or hit both rails. */
static void check_amb_decoder(void)
{
    for(int i=0;i<=88;i++) for(int code=0;code<16;code++) {
        int mag=code&7,next=br_clip(i+(mag<4?-1:2*(mag-3)),0,88);
        {
            sg_amb_voice v={.i=i};
            sg_amb_step(&v,code);
            assert(v.i==next);
            /* Steps 7..14 exercise every rounding remainder. */
            if(i>=8 && i!=88) continue;
            int s=i==88?32767:i+7,d=s/8+(mag&1?s/4:0)+(mag&2?s/2:0)+(mag&4?s:0);
            if(code&8)d=-d;
            assert(v.p==br_clip(d,-32768,32767));
            for(int rail=-32768;rail<=32767;rail+=65535) {
                v.i=i; v.p=rail;
                sg_amb_step(&v,code);
                assert(v.i==next && v.p==br_clip(rail+d,-32768,32767));
            }
        }
    }
}
static void check_ambience(const char *preserved)
{
    check_amb_decoder();
    static uint8_t flash[SG_AMB_BYTES] __attribute__((aligned(4)));
    FILE *f=fopen(preserved ? preserved : "tools/signe/ambience/signe_ambience.bin","rb");
    assert(f && fread(flash,1,sizeof flash,f)==sizeof flash && fgetc(f)==EOF); fclose(f);
    if(br_playing) tap(BTN_PLAY);
    play_ms(900);
    /* No samples, or those of another build: nothing is read or changed. */
    sg_amb.phase=SG_AMB_BAND; sg_amb.filter=0;
    sg_amb.on=1; sg_amb.air=sg_amb.weight=127; sg_amb.level=127; sg_amb.place=0;
    assert(!amb_peak(40));
    uint8_t bank[4];
    assert((sg_display_read(72,bank)&127u)==127u && !(bank[0]|bank[1]|bank[2]|bank[3]));
    sg_amb_flash=flash; assert(sg_amb_here());
    sg_display_read(72,bank);
    /* USB reports the installed content ID regardless of physical layout. */
    uint32_t content=SG_AMB_ID;
    assert(!memcmp(&content,bank,4));
    flash[sizeof flash-4]^=1; assert(!sg_amb_here() && !amb_peak(40)); flash[sizeof flash-4]^=1;
    flash[sizeof flash-12]^=1; assert(!sg_amb_here() && !amb_peak(40)); flash[sizeof flash-12]^=1;
    unsigned skip=preserved ? SG_PRESERVE_BYTES : 0;
    uint32_t bank_id=sg_crc(flash+skip,sizeof flash-16-skip);
    assert(bank_id==(preserved ? SG_PRESERVE_ID : SG_AMB_ID));
    assert(!memcmp(flash+sizeof flash-12,&bank_id,4));
    assert(sg_crc(flash+skip,0x4000u-skip)==(preserved ? SG_PRESERVE_CRC_A : SG_AMB_CRC_A));
    assert(sg_crc(flash+0x4000u,sizeof flash-0x4000u-16)==(preserved ? SG_PRESERVE_CRC_B : SG_AMB_CRC_B));
    assert(sg_display_read(72,bank)>>28==SA_VALID);
    uint32_t tag[4]={0};
    assert(sg_amb_tag(tag)==SA_OTHER);
    memset(tag,255,sizeof tag); assert(sg_amb_tag(tag)==SA_BLANK);
    memcpy(tag,"SGAW",4); assert(sg_amb_tag(tag)==SA_PENDING);
    memcpy(tag,"SGAM",4); assert(sg_amb_tag(tag)==SA_OLD);
    /* Every sample lies in the blank flash and decodes as it was made. */
    uint32_t crc=0xffffffffu;
    for(unsigned k=0;k<SA_ITEMS;k++) {
        const sg_amb_item *d=sg_amb_dir(k);
        uint32_t end=d->at+d->bytes;
        assert((d->at>=0x93000u+skip && end<=0x97000u) || (d->at>=0xb1000u && end<=SG_SOUND_MODELS) ||
               (preserved && k==SA_CHIRP && d->at==0xdd700u && end<=SG_AMB_DIR));
        sg_amb_voice v;
        sg_amb_play(&v,k,128,64,-12);
        assert(v.step>0 && v.step<65536u);
        sg_amb_play(&v,k,128,64,12);
        assert(v.step>0 && v.step<65536u);
        int p=0;
        for(unsigned i=0;i<d->n;i++) {
            assert(sg_amb_decode(&v));
            for(unsigned b=0;b<2;b++) {
                crc^=(uint8_t)(v.p>>(8*b));
                for(unsigned j=0;j<8;j++) crc=(crc>>1)^((crc&1)?0xedb88320u:0);
            }
            p=v.p;
        }
        /* A loop goes round without a click, and a call ends in silence. */
        assert(v.data==sg_amb_ptr(end-1)+1 && v.state==65536);
        if(d->loop) { assert(sg_amb_decode(&v) && abs(v.p-p)<2500); }
        else assert(!sg_amb_decode(&v) && abs(p)<600);
    }
    assert(~crc==SG_AMB_SOUND);
    int last=0;
    for(int x=0;x<=65536;x++) {
        int y=sg_amb_peak(x);
        assert(y>=last && y<32767 && y==-sg_amb_peak(-x));
        if(x<=29000) assert(x==y);
        last=y;
    }
    /* A turn through the transition must never get quieter. At the top
     * of the dial the existing gain curve and its ceiling are unchanged. */
    for(unsigned level=1;level<=127;level++) {
        unsigned trim=sg_amb_trim(level);
        assert(trim>=sg_amb_trim(level-1));
        if(level>=100) assert(trim==4096+(level-64)*98);
    }
    for(unsigned s=0;s<4;s++) {
        const sg_amb_place *p=sg_amb_places+s;
        /* The first half of Air has the same scale in all four places.
         * The second half has at least another 5 dB of travel. */
        assert(!sg_amb_air(0,p) && sg_amb_air(64,p)==85);
        assert(sg_amb_air(127,p)>=152 && sg_amb_air(127,p)<=192);
        for(unsigned a=1;a<128;a++) assert(sg_amb_air(a,p)>=sg_amb_air(a-1,p));
        sg_amb.place=s; sg_amb.on=1; sg_amb.phase=SG_AMB_COUNT; sg_amb.level=64; sg_amb.air=sg_amb.weight=127;
        /* Let the hat speak first. No calls, even after a long wait. */
        assert(!amb_peak(290) && !sg_amb_run.env);
        assert(amb_peak(10000) && sg_amb_run.env<=850 && sg_amb_run.last==SA_ITEMS);
        ++sg_amb.car; ++sg_amb.train;
        sg_amb.phase=SG_AMB_BAND;
        if(s==SG_TRAIN) {
            /* Ignore an early departure. At the written tempo the
             * next one is 16 beats later and must catch the train. */
            assert(amb_peak(184));
            ++sg_amb.train;
            assert(amb_peak(496));
            assert(sg_amb_run.wait>0 && sg_amb_run.wait<2*FS);
            assert(sg_amb_run.env==4096 && sg_amb_run.last==SA_ITEMS);
        } else assert(amb_peak(680) && sg_amb_run.env==4096 && sg_amb_run.last==SA_ITEMS);
        /* At most one passing sound. No car or train before a fresh cue. */
        if(s==SG_PORTER || s==SG_TRAIN) {
            amb_peak(s==SG_TRAIN?488:1600);
            assert(sg_amb_run.last==SA_ITEMS);
            if(s==SG_TRAIN) {
                ++sg_amb.train;
                amb_peak(2);
                assert(sg_amb_run.last==SA_TRAIN);
            }
        }
        unsigned heard=0,quiet=0,prev=SA_ITEMS;
        unsigned own=(1u<<p->bed)|(1u<<p->texture)|(((1u<<p->kinds)-1)<<p->call);
        /* A car can go by many times before the occasional horn.
         * Give it more chances if a different opening changed the seed. */
        for(unsigned n=0;n<26000 || (heard!=own && n<65000);n++) {
            if(!(n%172)) ++sg_amb.car;
            if(!(n%1360)) ++sg_amb.train;
            assert(amb_peak(1)<18000);
            for(unsigned v=0;v<SG_AMB_VOICES;v++) if(sg_amb_run.voice[v].data) heard|=1u<<sg_amb_run.voice[v].item;
            sg_amb_voice *call=&sg_amb_run.voice[SG_AMB_LOOPS];
            if(!call->data) ++quiet;
            else {
                if(quiet && prev!=SA_ITEMS) {
                    assert(quiet>280);
                    if(s!=0) assert(prev!=call->item);
                }
                quiet=0; prev=call->item;
            }
        }
        assert(heard==own && sg_amb_run.place==s && sg_amb_run.env==4096);
        /* Both dials down: silent, even mid-pass. */
        sg_amb.air=sg_amb.weight=0; amb_peak(120); assert(!amb_peak(40) && sg_amb_run.env==4096);
        sg_amb.air=127;
        /* With only the two loops playing, leave some space between
         * them in stereo. Keep both sides within 1.5 dB and retain
         * at least 85 percent of the power when mixed to mono. */
        uint64_t left=0,right=0,side=0;
        for(unsigned n=0;n<2000;n++) {
            ++sg_amb.car; ++sg_amb.train;
            int32_t block[512]={0};
            sg_ambience(block,256,4096);
            assert(!sg_amb_run.voice[SG_AMB_LOOPS].data);
            for(unsigned i=0;i<512;i+=2) {
                int32_t l=block[i],r=block[i+1];
                left+=l*l; right+=r*r;
                side+=(int64_t)(l-r)*(l-r);
            }
        }
        assert(71*left<100*right && 71*right<100*left);
        assert(25*side>left+right && 10*side<3*(left+right));
        /* The private level, MASTER at zero and an extreme filter. */
        sg_amb.level=0; amb_peak(100); assert(!amb_peak(20));
        /* Replay the same waves at each setting. A fire crackle in
         * only one of the three windows can outweigh a real level cut. */
        sg_amb.level=64; amb_peak(400);
        uint8_t window[sizeof sg_amb_run];
        memcpy(window,&sg_amb_run,sizeof window);
        amb_peak(100); uint32_t rest=amb_peak(900);
        memcpy(&sg_amb_run,window,sizeof window);
        sg_amb.level=127; amb_peak(100); uint32_t top=amb_peak(900);
        assert(rest && top>rest*98/10 && top<rest*102/10);
        int32_t out[512]={0}; sg_ambience(out,256,0);
        for(unsigned i=0;i<512;i++) assert(!out[i]);
        memcpy(&sg_amb_run,window,sizeof window);
        sg_amb.filter=64; amb_peak(100); uint32_t far=amb_peak(900);
        assert(far*41>top*10 && far*39<top*10);
        sg_amb.filter=0; amb_peak(100);
        /* STOP wins over a fresh cue. No new calls while fading. */
        sg_amb.weight=127; sg_amb_run.wait=1;
        ++sg_amb.car; ++sg_amb.train;
        sg_amb.on=0; assert(amb_peak(20) && !sg_amb_run.voice[SG_AMB_LOOPS].data);
        amb_peak(80); assert(!sg_amb_run.env && !sg_amb_run.active && !amb_peak(20));
    }
    /* A very early pickup doesn't have to wait for the opening fade. */
    sg_amb.on=1; sg_amb.phase=SG_AMB_COUNT; sg_amb.level=64; sg_amb.place=0;
    assert(!amb_peak(12)); sg_amb.phase=SG_AMB_BAND; assert(amb_peak(40));
    amb_peak(400); assert(sg_amb_run.place==0 && sg_amb_run.env==4096);
    /* Travel the moment a car is due. */
    sg_amb_run.wait=1; ++sg_amb.car; sg_amb.place=2;
    for(unsigned n=0;n<100 && sg_amb_run.place==0;n++) {
        unsigned was=sg_amb_run.env; amb_peak(1);
        assert(sg_amb_run.env<was || sg_amb_run.place==2);
        assert(!sg_amb_run.voice[SG_AMB_LOOPS].data);
    }
    amb_peak(400); assert(sg_amb_run.place==2 && sg_amb_run.env==4096);
    sg_amb.on=0; amb_peak(100);

    check_ambient_departure();
    check_travel_half();
    check_ambient_entry();
    check_chord_departure();

    /* SELECT on the mixer, its stops, and the level after a restart. */
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot(); assert(sg_prepare()); tap(BTN_HOME);
    if(br_playing) tap(BTN_PLAY);
    assert(!sg_saved.attenuation);
    unsigned id=sg_instrument(),air=sg.space[1];
    tap(BTN_SEL);
    host_encoder[ENC_SELECT]=-100; play_ms(20); assert(sg_amb.attenuation==127);
    int32_t band[512];
    for(unsigned i=0;i<512;i++)band[i]=8000;
    sg_ambience(band,256,4096);
    for(unsigned i=0;i<512;i++)assert(!band[i]);
    host_encoder[ENC_SELECT]=100; play_ms(20); assert(!sg_amb.attenuation);
    host_encoder[ENC_SELECT]=-13; play_ms(20);
    assert(sg_amb.attenuation==39 && sg.page==SG_MIX && sg_instrument()==id && sg_amb.air==air);
    tap(BTN_HOME);
    for(unsigned n=0;sg_store.changed && n<150;n++) play_ms(100);
    assert(sg_store.valid && !sg_store.changed);
    sg_memory_boot(); play_ms(20);
    assert(sg_saved.attenuation==39 && sg_amb.attenuation==39);
    sg_amb_flash=0; sg_saved.attenuation=0; sg_ambience_follow(); play_ms(20);
    check_band_join();
    printf("Four places, %u samples, layers, fades and instrument level passed\n",SA_ITEMS);
}
