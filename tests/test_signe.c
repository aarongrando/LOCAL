/* SPDX-License-Identifier: GPL-3.0-only */
#define DINGHY_HOST 1
#define SIGNE_HOST 1
#define UI_REFRESH_TEST_COUNTERS 1
#define DINGHY_DEVICE_SAVE_TEST 1
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include <assert.h>
#include <math.h>

static int audible;
/* From a stop a key only sounds. Nearly every check here begins with the
 * line itself, so have PLAY go down on the same scan as its first key. */
static int lead_in=1;
static int white_down(void)
{
    for(unsigned k=0;k<27;k++) if((host_note_pressed>>k&1) && !br_black_key(k)) return 1;
    return 0;
}
static void play_ms(unsigned ms)
{
    static int32_t blk[512];
    static uint32_t owed;
    while(ms--) {
        ++fm1_ms;
        owed+=44100;
        while(owed>=256000) { owed-=256000; memset(blk,0,sizeof blk); app_audio(blk,256);
            for(unsigned i=0;i<512;i++) if(blk[i]) audible=1;
        }
        if(lead_in && white_down() && !(host_pressed&(1u<<BTN_PLAY)) && !br_playing && sg.live &&
           !sg.pressing && !sg_external()) { if(sg.song) sg_empty(); sg_count_in(1); }
        br_app_tick();
    }
}
static void tap(unsigned b)
{
    fm1_in.buttons=host_pressed=1u<<b;
    play_ms(1);
    fm1_in.buttons=0;host_released=1u<<b;
    play_ms(10);
}
/* STOP keeps the song. Start or stop with nothing left of it. */
/* A restart also begins with none waiting. */
#define sg_memory_boot() (sg.song=0,sg_memory_boot())
static void clear_stopped(void)
{
    br_step_metadata_clear();
    sg_empty();
}
static void tap_clean(void)
{
    if(!br_playing) clear_stopped();
    tap(BTN_PLAY);
    if(!br_playing) clear_stopped();
}
/* No control steps through the backing variations. Take one step the
 * way the composer does, with the same replan. */
/* The variation a bar should carry: the saved one on the full band,
 * the next in the cycle wherever the form model has left it. */
static unsigned texture_of(const sg_bar *b,unsigned base)
{
    if(b->detail.form>>2) base=1+(base+((b->clock-1)>>2))%15;
    return base^(base>>1);
}
static void vary_to(unsigned n)
{
    sg.variant=n&15;
    sg_pattern(&sg.dial,sg.variant);
    if(sg.ready && br_playing && (br_step_pos[0]>>4)==(sg.pos>>4)) sg_plan();
}
static void vary(void)
{
    vary_to(sg.variant+1);
    play_ms(11);
}
static void check_shutter(void)
{
    for(int r=0;r<7;r++) {
        unsigned word=sg_pulses[r]|(127u<<8);
        int lows=0,last=256;
        for(unsigned t=0;t<512;t++) {
            int level=sg_tremolo(word,t);
            assert(level>=0 && level<=256);
            lows+=level<128 && last>=128;
            last=level;
            assert(sg_tremolo(sg_pulses[r],t)==256);
        }
        assert(lows==sg_pulses[r]);
        assert(sg_tremolo(word,0)==256);
        assert(sg_tremolo(word|(64u<<23),0)==0);
    }
    unsigned lane=sg_lane();
    tap(BTN_SEL);tap(BTN_LFO);
    assert(sg.page==SG_LFO && !sg_shelves() && (sg_shutter>>30)==lane);
    host_encoder[ENC_PRESETS]=1;play_ms(12);
    assert((sg_shutter>>30)==(lane+1)%3);
    host_encoder[ENC_PRESETS]=-1;play_ms(12);
    assert(sg_lane()==lane);
    tap(BTN_LFO);assert(!sg.page && !sg_shutter);
    fm1_in.buttons=host_pressed=1u<<BTN_LFO;
    play_ms(321);assert(sg.page==SG_LFO && sg_shutter);
    fm1_in.buttons=0;host_released=1u<<BTN_LFO;
    play_ms(12);assert(!sg.page && !sg_shutter);
    tap(BTN_LFO);tap(BTN_HOME);assert(!sg.page && !sg_shutter);
}
static void frame(int index)
{
    if(!getenv("SIGNE_PPM")) return;
    char name[100];
    snprintf(name,sizeof name,"build/signe-%d.ppm",index);
    FILE *f=fopen(name,"wb");
    fprintf(f,"P6\n240 240\n255\n");
    for(unsigned i=0;i<57600;i++) {
        uint16_t c=fb[i];
        fputc(c>>11<<3,f); fputc((c>>5&63)<<2,f); fputc((c&31)<<3,f);
    }
    fclose(f);
}
/* Compare 40-line strips against a contiguous reference without overlay, captions or control
 * text. */
static void still(void)
{
    static uint16_t reference[240*240];
    unsigned page=sa.page==SG_HOME?DX_HOME:sa.page==SG_MIX?DX_MIX:DX_FX;
    dx_paint(sa.scene,page,&sa_picture,reference,0,240);
    for(int y=0;y<240;y+=40) {
        cv_begin(240,40,SG_INK);
        dx_paint(sa.scene,page,&sa_picture,cv_px,y,40);
        assert(!memcmp(reference+y*240,cv_px,240*40*2));
        cv_blit(0,y);
    }
}
static void check_traffic(void)
{
    assert(!br_playing);
    unsigned previous=0;
    for(unsigned w=0;w<=127;w++) {
        br_playing=1;
        sg.space[1]=w;
        unsigned entries=0;
        for(unsigned tick=0;tick<=8192;tick+=64) {
            br_global_beat=(tick>>7)&3;
            br_transport_phase=tick&127;
            sg.page=(tick>>7)%3;
            sa_frame();
            assert(sa_picture.t==(tick/2)%4096);
            if(!(tick&255) && tick<8192) entries+=sa.cars&1;
            if(tick>=512) assert(sa.cars==hp_road(sa_picture.t,w));
        }
        assert(entries>=previous);
        if(!w) assert(!entries);
        if(w==1) assert(entries==1);
        if(w==72) assert(entries==5);
        if(w==127) assert(entries==22);
        previous=entries;
        br_playing=0;
        sa_frame();
        assert(!sa.cars && !sa_picture.playing);
    }
    sg.page=SG_HOME;
    br_playing=1;
    sa_frame();
    assert(sa.cars==1);
    sg.space[1]=0;
    br_global_beat=2; sa_frame(); assert(sa.cars==2);
    sg.space[1]=127;
    br_transport_phase=64; sa_frame(); assert(sa.cars==2);
    br_playing=0;
    sg.space[1]=sg_current()->space[1];
    br_transport_phase=br_global_beat=0;
    sa_frame();
}
static void check_surf_rods(void)
{
    static uint16_t anchor[240*65];
    for(int i=0;i<2;i++) {
        Dx d={0};
        unsigned first=0;
        for(int n=0;n<128;n++) {
            d.v[2]=n; d.v[1]=127-n; d.t=n;
            for(int y=0;y<200;y+=40) {
                cv_begin(240,40,SG_BONE);
                dx_canvas=cv_px;
                dx_strip(&d,y,40);
                hdsea_rod(&d,i);
                cv_blit(0,y);
            }
            if(!n) memcpy(anchor,fb+120*240,sizeof anchor);
            assert(!memcmp(anchor,fb+120*240,sizeof anchor));
            unsigned hash=0;
            for(int j=81*240;j<112*240;j++) hash=hash*31+fb[j];
            if(!n) first=hash;
            if(n==127) assert(first!=hash);
        }
    }
    /* Enter, reverse while planting the next foot, turn and walk out.
     * A quick reversal during a delayed entrance cancels the visit. */
    sa_path_spec path={20,32,24,8};
    sa_visit v={0};
    assert(sa_stride(&v,&path,4,100)==1);
    assert(!sa_stride(&v,&path,10,0));
    assert(sa_stride(&v,&path,72,127)==33);
    assert(sa_stride(&v,&path,32,0)==65);
    assert(sa_stride(&v,&path,64,0)==-1);
    assert(sa_stride(&v,&path,104,0)==-65);
    assert(!sa_stride(&v,&path,96,0) && !v.here);
    for(unsigned scene=1;scene<=3;scene++) {
        int page=scene==SG_SURF?SG_MIX:SG_FX;
        sa.scene=scene;
        Dx d={.v={127,127}};
        sa_visitors(&d,page,0,1);
        for(int j=0;j<(scene==SG_SURF?4:3);j++) assert(d.animal[j]>0);
        if(scene==SG_WOODS) assert(d.deer==1);
        for(int j=0;j<40;j++) sa_visitors(&d,page,8,0);
        assert(!d.deer && !d.animal[0] && !d.animal[1] && !d.animal[2] && !d.animal[3]);
        d.v[0]=d.v[1]=0;
        sa_visitors(&d,page,8,0);
        for(int j=0;j<(scene==SG_SURF?4:3);j++) assert(d.animal[j]<0);
        if(scene==SG_WOODS) assert(d.deer==-1);
        if(scene==SG_SURF) assert(d.v[1]>110);
        for(int j=0;j<40;j++) { d.v[1]=0; sa_visitors(&d,page,8,0); }
        assert(!d.deer && !d.animal[0] && !d.animal[1] && !d.animal[2] && !d.animal[3]);
    }
}
static void check_art(void)
{
    static uint16_t before[240*240];
    static const int faces[]={-1,BTN_SEL,BTN_FX};
    uint32_t prints[12];
    for(int scene=0;scene<4;scene++) {
        sg.dial.scene=scene;
        for(unsigned i=0;i<3;i++) {
            sg_home();
            if(i) sg_controls_tick(1u<<faces[i]);
            int page=sg.page,key=sg.dial.key;
            assert(page==i);
            sg_controls_tick(1u<<BTN_OCT_DOWN);
            assert(sg.page==page && sg.dial.key==key && sg_octave(sg_user.selected,sg_lane())==-1);
            sg_controls_tick(1u<<BTN_OCT_UP);
            assert(sg.page==page && sg.dial.key==key);
            sa_frame();
            Dx *d=&sa_picture;
            d->playing=1; d->road=-1; d->deer=d->stride=0;
            memset(d->animal,0,sizeof d->animal);
            dx_clock(d,96,-1);
            still();
            uint32_t hash=0;
            for(int j=0;j<240*240;j++) hash=hash*31+fb[j];
            int slot=3*scene+i;
            for(int k=0;k<slot;k++) assert(prints[k]!=hash);
            prints[slot]=hash;
            for(int k=0;k<4;k++) {
                int original=d->v[k];
                unsigned diff=0,steps=0;
                for(int n=0;n<=8;n++) {
                    d->v[k]=n==8?127:n*16;
                    still();
                    if(n) {
                        unsigned changed=0;
                        for(int j=0;j<240*240;j++) changed+=before[j]!=fb[j];
                        steps+=changed>=20;
                        diff+=changed;
                    }
                    memcpy(before,fb,sizeof before);
                }
                if(diff<400 || !steps) fprintf(stderr,"scene %d view %d knob %d changed %u pixels on %u steps\n",scene,i,k,diff,steps);
                assert(diff>=400 && steps);
                d->v[k]=original;
            }
            tap(BTN_HOME);
            assert(!sg.page && !sg.guide);
        }
    }
    sg.dial.scene=0;
    sg.cue=NULL;
    sg_repaint();
}
static unsigned control_key(unsigned index,int black)
{
    for(unsigned k=0;k<27;k++)
        if(br_black_key(k)==black && br_key_place(k)==index) return 1u<<k;
    abort();
}
static void outside(void)
{
    assert(!sg.page && !sg.guide);
    assert(!es.mode && !es.pending);
    assert(!sa.page);
}
static void check_guide(int picture)
{
    int playing=br_playing,loop=sg.pressing;
    unsigned pos=br_step_pos[0],level=sg.mix[0],weight=sg.dial.weight;
    tap(BTN_HOME);tap(BTN_HOME);outside();
    fm1_in.buttons=host_pressed=1u<<BTN_HOME;
    play_ms(SG_GUIDE_MS-1); outside();
    play_ms(12);assert(sg.guide);
    if(picture) frame(picture);
    host_encoder[ENC_KNOB1]=7;
    play_ms(200);
    if(playing) assert(br_step_pos[0]!=pos);
    fm1_in.buttons=0;host_released=1u<<BTN_HOME;play_ms(12);
    outside();
    assert(sg.pressing==loop && br_playing==playing);
    assert(weight==sg.dial.weight && level==sg.mix[0]);
}
static void check_home_priority(void)
{
    /* Send every possible simultaneous press with HOME, including the
     * edge-only case where the button was released between scans. */
    const unsigned home=1u<<BTN_HOME;
    unsigned scene=sg.dial.scene, weight=sg.dial.weight,live=sg.live;
    for(unsigned bits=0;bits<(1u<<14);bits++) if(bits&home) {
        sg.page=SG_MIX;
        host_encoder[ENC_PRESETS]=1;
        host_encoder[ENC_KNOB1]=-1;
        sg_input(bits,0,0);
        assert(!sg.pressing && sg.live==live && !br_playing);
        assert(!sg.page && !sg.guide && !es.mode);
    }
    play_ms(12);outside();
    assert(scene==sg.dial.scene && weight==sg.dial.weight);
    /* Level-only fallback, and later buttons in the same held gesture. */
    tap(BTN_FX);
    fm1_in.buttons=home;
    play_ms(12);outside();
    host_pressed=1u<<BTN_SAVE;fm1_in.buttons|=host_pressed;
    play_ms(12);outside();
    fm1_in.buttons=0;play_ms(12);outside();
    check_guide(0);
}
static void sg_reply(sg_bar *b)
{
    sg_follow(b,0,sg.cursor,sg.tape.round,0);
}
/* Isolate deadline, arrangement and legacy loop codec checks that
 * require a fixed backing or a precise pickup against an existing clock.
 * This synthetic clock is never a gesture in the instrument. */
static void score_fixture(int stored)
{
    assert(!br_playing && sg_prepare());
    sg.now=(sg_bar){.recipe=sg.dial};
    if(stored && sg_current()->count) {
        sg_print_loop(sg_current());
        sg_pressing();
    } else {
        if(stored && sg.tape.on) sg_reply(&sg.now);
        else { sg.tape.on=0; sg.take.count=0; }
        for(unsigned i=0;i<SG_BARS;i++) sg_write(&sg.now,i);
        if(sg.now.played==2) { sg_stage(0,&sg.now.recipe,sg.cursor); sg_advance(); }
    }
    sg.performing=SG_PLAYING;
    sg_mix();
    br_playing=1;
}
static void check_performance(void)
{
    tap(BTN_FX);score_fixture(0);play_ms(2360);
    unsigned pickup=sg.pos&15;
    host_note_pressed=fm1_in.notes=control_key(4,0);play_ms(74);
    fm1_in.notes=0;play_ms(490);
    unsigned root=sg.pos&15;
    assert(root<pickup);
    host_note_pressed=fm1_in.notes=control_key(7,0);play_ms(105);
    fm1_in.notes=0;play_ms(3000);
    /* The pickup and its downbeat keep their respective halves, even
     * through a lock, a change of page and a change of Drift. */
    assert(sg.tape.on && !sg.hand && sg.now.played==2 && sg.tape.round==1);
    assert(sg.now.pitch[pickup]==57 && sg.next.pitch[root]==62);
    tap(BTN_SEL);
    tap(BTN_SAVE);
    assert(sg_tracks[sg_lane()].locked);
    assert(sg.tape.on && !sg.hand && sg.take.count==2);
    play_ms(2700);assert(sg.now.played==2 && sg.tape.round==2);
    assert(sg.memory[2].pitch[pickup]==57 && sg.now.pitch[root]==62);
    for(unsigned i=0;i<16;i++) if(i!=pickup && i!=root)
        assert(!sg.now.pitch[i] || sg.now.pitch[i]==SG_BAND_STEP);
    frame(26);
    play_ms(2750);assert(sg.tape.round==3 && sg.now.pitch[pickup]==57 && sg.next.pitch[root]==62);
    for(unsigned i=0;i<16;i++) if(i!=pickup && i!=root)
        assert(!sg.now.pitch[i] || sg.now.pitch[i]==SG_BAND_STEP);
    frame(27);
    play_ms(1830);
    assert(sg.ready);
    /* Playing across a bar leaves the current controls alone. */
    assert(sg.page==1);
    sg_home();
    host_encoder[ENC_KNOB3]=-64;play_ms(20);
    assert(!sg.dial.drift && !sg.next.drift && !sg.next.feel && sg.next.twist[0]==SG_PATTERN);
    play_ms(3630);
    assert(sg.tape.round==5 && sg.now.pitch[pickup]==57 && sg.next.pitch[root]==62);
    tap(BTN_SAVE);
    assert(!sg_tracks[sg_lane()].locked);
    host_note_pressed=fm1_in.notes=control_key(5,0);play_ms(16);
    assert(sg.tape.on && sg.hand && sg.take.count==1);
    assert(sg_tracks[2].count>=2);
    fm1_in.notes=0;play_ms(23);
    assert(sg.tape.on && sg.hand);
    tap(BTN_HOME);assert(sg.hand && sg.tape.on && sg.take.count==1);
    tap(BTN_SAVE);assert(sg.hand && sg.tape.on && br_playing && sg_tracks[2].locked);
    tap(BTN_PLAY); sg.dial.drift=37;
    assert(sg_tracks[2].locked);
    tap(BTN_SAVE);assert(!sg_tracks[2].locked);
    tap(BTN_HOME);
    host_encoder[ENC_KNOB1]=9;host_encoder[ENC_KNOB2]=5;play_ms(33);
    assert(sg.tempo==97 && sg.dial.weight==87);
    host_note_pressed=fm1_in.notes=control_key(5,0); play_ms(362);
    fm1_in.notes=0;
    sg_scene(1);play_ms(2860);
    assert(br_playing && sg.performing==SG_COUNTING && sg.now.scene==1 && br_bpm==82 && br_swing==sg_records[1].swing);
    tap(BTN_PLAY);
    sg_scene(-1);play_ms(26);
    host_encoder[ENC_KNOB1]=-9;host_encoder[ENC_KNOB2]=-5;play_ms(17);
    assert(sg.tempo==88 && sg.dial.weight==72);
    assert(sg_control(SG_HOME,3)!=sg_control(SG_FX,1));
    assert(!strcmp(sg_label(SG_FX,1),"REVERB"));
    tap(BTN_HOME);
}
static void check_groove(void)
{
    sg_bar b={.scene=SG_PORTER,.bar=3,.key=6,.weight=18};
    sg_write(&b,0);
    b.weight=127;
    sg_write(&b,1);
    b.weight=18;
    sg_write(&b,2);
    for(unsigned p=0;p<3;p++) for(unsigned i=0;i<16;i++) {
        assert(br_part[p].step[i]==br_part[p].step[i+16]);
        assert(br_seq_synth_length[p][i]==br_seq_synth_length[p][i+16]);
    }
    unsigned extra=0;
    for(int i=0;i<16;i++) {
        unsigned sparse=br_part[3].step[i],full=br_part[3].step[i+16];
        assert((sparse&1)==(full&1) && !(sparse&12));
        extra+=!!(full&12);
        assert(!br_seq_kit_micro[i][1]);
        assert(!br_seq_kit_micro[i+16][1]);
        assert(br_part[3].step[i+32]==sparse);
        for(int k=0;k<4;k++) {
            assert(br_seq_kit_velocity[i+32][k]==br_seq_kit_velocity[i][k]);
            assert(br_seq_kit_micro[i+32][k]==br_seq_kit_micro[i][k]);
        }
    }
    assert(extra);
}
static void check_patterns(void)
{
    for(unsigned scene=0;scene<SG_SCENES;scene++) {
        uint32_t words[16][4][16];
        sg_bar b={.scene=scene,.key=6,.weight=72,.drift=37};
        for(unsigned v=0;v<16;v++) {
            sg_pattern(&b.recipe,v);
            sg_write(&b,0);
            assert(br_part[3].step[0]&1);
            for(unsigned p=0;p<4;p++) for(unsigned i=0;i<16;i++) {
                uint32_t w=words[v][p][i]=br_part[p].step[i];
                if(p==0 || p==3) assert(w==words[0][p][i]);
                if(p<3) assert(br_chord_word_valid(w) && !br_seq_synth_micro[p][i]);
                for(unsigned lane=0;lane<4;lane++) {
                    int offset=scene==SG_PORTER && lane==2 && (i&4)?
                        ((i&3)==1?2:(i&3)==2?5:0):0;
                    if(scene==SG_TRAIN && lane==2 && (i&1) && (br_part[3].step[i]&4))
                        offset=1;
                    assert(br_seq_kit_micro[i][lane]==offset);
                    if(offset) assert(br_part[3].step[i]&4u);
                }
            }
            for(unsigned k=0;k<v;k++) assert(memcmp(words[k],words[v],sizeof words[v]));
        }
        for(unsigned v=0;v<16;v++) {
            unsigned moved=0,changed=0;
            for(unsigned p=1;p<=2;p++) for(unsigned i=0;i<16;i++) {
                unsigned a=words[v][p][i],next=words[(v+1)%16][p][i];
                if(a && next) changed+=a!=next;
                else if(a!=next) { assert(i%4 && p==2); ++moved; }
            }
            assert((changed==1 && !moved) || (!changed && moved==2));
        }
        /* A played line owns its notes and rests across every mutation. */
        sg_blank_line(&b,2);
        b.pitch[5]=66; b.gate[5]=24;
        for(unsigned v=0;v<16;v++) {
            sg_pattern(&b.recipe,v);
            sg_write(&b,0);
            for(unsigned i=0;i<16;i++) assert(br_part[2].step[i]==(i==5?BR_NOTE_STEP(66,87):0));
        }
    }
}
static void check_shapes(void)
{
    /* Exercise all four scores, including old recipes with a twist on
     * every part. Compare the actual step words and gates in order. */
    for(unsigned scene=0;scene<SG_SCENES;scene++) {
        unsigned moved=0;
        assert(sg_records[scene].swing<=8);
        if(scene==SG_TRAIN) assert(!sg_records[scene].swing);
        for(unsigned bar=0;bar<32;bar++) for(unsigned v=1;v<=15;v++)
        for(unsigned w=0;w<=127;w+=127) {
            sg_bar b={.scene=scene,.bar=bar,.key=6,.weight=w,.drift=w};
            if(v==15) { b.played=1; b.pitch[6]=60; b.gate[6]=33; }
            sg_write(&b,0);
            memset(b.twist,v,sizeof b.twist);
            sg_write(&b,1);
            for(unsigned i=0;i<32;i++) {
                for(unsigned p=0;p<3;p++) assert(!br_seq_synth_micro[p][i]);
                for(unsigned l=0;l<4;l++) assert(!br_seq_kit_micro[i][l]);
            }
            for(unsigned p=0;p<4;p++) {
                unsigned changes=0, attacks=0;
                for(unsigned i=0;i<16;i++) {
                    if(br_part[p].step[i]==br_part[p].step[i+16]) continue;
                    assert(p==1 || (p==2 && !b.played));
                    assert(i%4 && bar!=31);
                    ++changes;
                    if(!br_part[p].step[i]) continue;
                    ++attacks;
                    unsigned dst=(!br_part[p].step[i-1] && br_part[p].step[16+i-1])?i-1:i+1;
                    assert(dst/4==i/4 && !br_part[p].step[dst]);
                    assert(br_part[p].step[16+dst]==br_part[p].step[i]);
                    assert(br_seq_synth_length[p][16+dst]==br_seq_synth_length[p][i]);
                }
                assert(attacks<=1 && changes==2*attacks);
                moved+=attacks;
            }
        }
        assert(moved);
    }
}
/* Probe the actual master tap at the displayed corner and two octaves
 * above it. Compare the optimized block path to the frame path. */
static void check_ladder(void)
{
    const int control=36;
    const double pi=acos(-1.0), corner=20*pow(800.0,control/62.0);
    for(int octave=0;octave<=2;octave+=2) {
        br_filter_t a=*br_master_ladder_state(0), b=a;
        double in=0, out=0, freq=corner*(1<<octave);
        for(int block=0;block<180;block++) {
            int32_t row[64], dry[64];
            for(int i=0;i<64;i++)
                row[i]=dry[i]=lrint(3000*sin(2*pi*(block*64+i)*freq/44100));
            br_filter_block(&a,row,64,control,0);
            for(int i=0;i<64;i++) {
                assert(row[i]==br_filter_ladder_fine(&b,dry[i],control,0,0));
                if(block>=20) { in+=dry[i]*dry[i]; out+=row[i]*row[i]; }
            }
        }
        double w=tan(pi*freq/44100)/tan(pi*corner/44100)*sqrt(pow(2,0.25)-1);
        double db=10*log10(out/in);
        printf("Local master %.1f Hz, measured %.2f dB\n",freq,db);
        assert(fabs(db+40*log10(1+w*w))<0.1);
    }
    br_filter_t track={0};
    br_filter_ladder_fine(&track,1000,control,0,0);
    assert(track.post_g>0 && track.ladder_g==br_filter_ladder_g[control]);
}
/* Start at all 16 tick phases. A steady or silent block must leave the
 * same state for the first control change as a frame at a time. */
static void check_filter_spans(void)
{
    /* Include both ends of int32_t and every possible Q15 remainder. */
    for(uint32_t i=0;i<65536u;i++) {
        int32_t d[]={(int32_t)i-32768,INT32_MIN+(int32_t)i,INT32_MAX-(int32_t)i};
        for(unsigned j=0;j<3;j++)
            assert(br_filter_blend_full(d[j])==(int64_t)d[j]*32767/32768);
    }
    static const unsigned lengths[]={1,15,16,17,31,64,127,255,256};
    for(unsigned master=0;master<2;master++)for(unsigned high=0;high<2;high++)
    for(unsigned quiet=0;quiet<2;quiet++)for(unsigned phase=1;phase<=16;phase++) {
        br_filter_t a={0},b;
        br_filter_init(&a);
        if(master)a.post_g=BR_FILTER_FOUR_POLE;
        unsigned control=high?91:36,res=phase==1?0:93;
        int fine=phase&1?-117:83;
        for(unsigned i=0;i<512;i++)br_filter_run(&a,quiet?0:1200,control,res,fine);
        a.ladder_tick=phase;
        b=a;
        for(unsigned pass=0;pass<2;pass++) {
            for(unsigned k=0;k<sizeof lengths/sizeof *lengths;k++) {
                unsigned n=lengths[k];
                int32_t row[258];
                if(pass) {
                    control=(control+37)&127;
                    fine=(int)k*31-127;
                    res=(res+41)&127;
                }
                for(unsigned i=0;i<n+2;i++)
                    row[i]=quiet && !pass?0:(int16_t)dx_rand(n*257+i);
                row[0]=row[n+1]=0x13579;
                br_filter_block_fine(&a,row+1,n,control,res,fine);
                assert(row[0]==0x13579 && row[n+1]==0x13579);
                for(unsigned i=1;i<=n;i++) {
                    int x=quiet && !pass?0:(int16_t)dx_rand(n*257+i);
                    assert(row[i]==br_filter_run(&b,x,control,res,fine));
                }
                assert(!memcmp(&a,&b,sizeof a));
            }
        }
    }
}
#if !BR_MASTER_SPLIT_CORES
/* A stereo difference can precede or follow the last peak. Include
 * all-quiet blocks, identical channels, +/-2 and the exact fade edge. */
static void check_master_tail(void)
{
    enum { N=37 };
    br_master_state_t saved=br_master_state;
    br_master_state.controls_stable=1;
    br_master_state.filter=36;
    br_master_state.resonance=93;
    br_master_state.filter_tail=FS/4+N;
    br_filter_t f={0};
    br_filter_init(&f);
    f.post_g=BR_FILTER_FOUR_POLE;
    for(int i=0;i<512;i++)br_filter_ladder_fine(&f,130,36,93,0);
    br_master_state.ladder[0]=br_master_state.ladder[1]=f;
    br_master_state_t start=br_master_state;
    for(int peak=-1;peak<N;peak++)for(int diff=-1;diff<N;diff++) {
        int32_t in[2*N],ref[2*N];
        br_master_state=start;
        for(int i=0;i<N;i++) {
            int x=(i==peak?3:2)*(i&1?1:-1);
            in[2*i]=x;
            in[2*i+1]=i==diff?-x:x;
            br_master_ladder_frame(in+2*i,ref+2*i,i==peak?3:2);
        }
        br_master_state_t expected=br_master_state;
        br_master_state=start;
        assert(br_master_ladder_block(in,N));
        assert(!memcmp(in,ref,sizeof in));
        assert(!memcmp(&br_master_state,&expected,sizeof expected));
    }
    br_master_state=saved;
}

/* Give the master a partial tick at either end. Compare the stereo
 * words, the untouched channel and every field carried into the next
 * block with the independent, one-frame-at-a-time filter. */
static void check_master_channel(void)
{
    br_master_state_t saved=br_master_state;
    br_master_controls_t controls=br_master_cached;
    int8_t fine=br_master_filter_fine;
    for(unsigned t=0;t<2048;t++) {
        unsigned seed=dx_rand(t+83),n=1+seed%BR_BLOCK;
        int32_t a[BR_BLOCK*2+2],b[BR_BLOCK*2+2];
        unsigned mono=(t>>4)&1,ch=mono?0:(t>>5)&1,stable=(t>>6)&1;
        unsigned f=seed%63,r=t&128?(seed>>6)&127:0;
        br_master_state.controls_stable=stable;
        br_master_state.filter=f; br_master_state.resonance=r;
        br_master_cached.filter=stable?f:(seed>>10)%63;
        br_master_cached.resonance=stable?r:(seed>>17)&127;
        br_master_filter_fine=(int8_t)(seed>>24);
        br_filter_t ref={0};
        br_filter_init(&ref); ref.post_g=BR_FILTER_FOUR_POLE;
        if(t&768) br_filter_ladder_fine(&ref,(int16_t)seed,f,r,br_master_filter_fine);
        ref.mix=32767; ref.ladder_tick=1+(t&15);
        br_master_state.ladder[ch]=ref;
        for(unsigned i=0;i<2*BR_BLOCK+2;i++) {
            int x=(int)(dx_rand(seed+i)&0x1fffffu)-1048576;
            if(!(t&768)) x=i&1; /* both 0 and 1 shift to silence */
            else if(!(t&1024)) x>>=6;
            if(mono && (i&1)) x=a[i-1];
            a[i]=b[i]=x;
        }
        br_master_ladder_channel(a,n,ch,!(t&1024),mono);
        for(unsigned i=0;i<n;i++) {
            if(!stable) {
                f+=(f<br_master_cached.filter)-(f>br_master_cached.filter);
                r+=(r<br_master_cached.resonance)-(r>br_master_cached.resonance);
            }
            int32_t *p=b+2*i+ch;
            int x=br_clip(*p>>BR_FX_MASTER_LADDER_HEADROOM_SHIFT,-262144,262144);
            int y=br_filter_ladder_fine(&ref,x,f,r,f==br_master_cached.filter?br_master_filter_fine:0);
            *p+=(int32_t)((uint32_t)(y-x)<<BR_FX_MASTER_LADDER_HEADROOM_SHIFT);
            if(mono)p[1]=*p;
        }
        assert(!memcmp(a,b,sizeof a));
        assert(!memcmp(&ref,&br_master_state.ladder[ch],sizeof ref));
    }
    br_master_state=saved; br_master_cached=controls; br_master_filter_fine=fine;
}
#endif
static void check_filter_level(void)
{
    int32_t buf[2*BR_BLOCK];
    /* A constant stereo pair exposes gain steps, channel skew and
     * discontinuities as SELECT moves away from the dry centre. */
    for(int side=0;side<2;side++) {
        assert(!br_master_state.filter_lift && !br_master_state.limit_cut);
        int last=1024;
        for(int i=0;i<64;i++) {
            br_master_cached.filter=side?64+i:63-i;
            br_master_filter_fine=0;
            for(int repeat=0;repeat<3;repeat++) {
                for(unsigned j=0;j<BR_BLOCK;j++) { buf[2*j]=1024; buf[2*j+1]=-1024; }
                br_master_limit_block(buf,BR_BLOCK);
                for(unsigned j=0;j<BR_BLOCK;j++) {
                    assert(buf[2*j]==-buf[2*j+1]);
                    assert(buf[2*j]>=last && buf[2*j]-last<=8);
                    last=buf[2*j];
                }
            }
        }
        assert(side?(last>14000 && last<15000):(last>6000 && last<6200));
        /* A large accent on just one channel must limit the boost
         * on both, including the first sample of a block. */
        for(unsigned j=0;j<BR_BLOCK;j++) { buf[2*j]=20000; buf[2*j+1]=-10000; }
        br_master_limit_block(buf,BR_BLOCK);
        for(unsigned j=0;j<BR_BLOCK;j++) {
            assert(buf[2*j]<=BR_MASTER_LIMIT_KNEE && buf[2*j]>=20000);
            assert(abs(buf[2*j]+2*buf[2*j+1])<=1);
        }
        br_master_cached.filter=64;
        br_master_limit_block(buf,BR_BLOCK);
        assert(!br_master_state.filter_lift && !br_master_state.limit_cut);
        for(int i=0;i<2*BR_BLOCK;i++) buf[i]=i-201;
        br_master_limit_block(buf,BR_BLOCK);
        for(int i=0;i<2*BR_BLOCK;i++) assert(buf[i]==i-201);
    }
    /* Returning to OPEN from a loud burst leaves the stock limiter
     * responsible for overloads and never generates sound from silence. */
    br_master_cached.filter=127;
    memset(buf,0,sizeof buf);
    for(int i=0;i<32;i++) br_master_limit_block(buf,BR_BLOCK);
    for(unsigned i=0;i<2*BR_BLOCK;i++) assert(!buf[i]);
    buf[0]=200000; buf[1]=-200000;
    br_master_limit_block(buf,BR_BLOCK);
    assert(!br_master_state.filter_lift && br_master_state.limit_cut);
    assert(buf[0]==32767 && buf[1]==-32767);
    br_master_cached.filter=64;
    br_fx_init();
}
/* ENV looks before it travels. KNOB 1 and SELECT move the highlight,
 * the other left knobs rest, and HOME leaves with the band where it was. */
static void check_places(void)
{
    unsigned scene=sg.dial.scene,lane=sg_lane(),tone=sg_user.tone[scene][lane];
    int shape=*sg_shape(scene,lane);
    assert(!scene);
    tap(BTN_ENV); assert(sg.browse==1 && !sg.page && !sg.dial.scene);
    host_encoder[ENC_KNOB1]=1; play_ms(10); assert(sg.browse==2 && !sg.dial.scene);
    host_encoder[ENC_SELECT]=1; play_ms(10); assert(sg.browse==3 && sg_lane()==lane);
    host_encoder[ENC_PRESETS]=1; host_encoder[ENC_ALGORITHM]=5; play_ms(10);
    assert(sg_user.tone[scene][lane]==tone && *sg_shape(scene,lane)==shape && !sg_shelves());
    host_encoder[ENC_KNOB1]=9; play_ms(10); assert(sg.browse==4);
    host_encoder[ENC_SELECT]=-9; play_ms(10); assert(sg.browse==1);
    tap(BTN_HOME); assert(!sg.browse && !sg.dial.scene);
    tap(BTN_ENV); tap(BTN_ENV); assert(!sg.browse && !sg.dial.scene);
    tap(BTN_ENV); host_encoder[ENC_SELECT]=1; play_ms(10);
    tap(BTN_ENV); assert(!sg.browse && sg.dial.scene==1 && sg_user.selected==1);
    tap(BTN_ENV); host_encoder[ENC_KNOB1]=-1; play_ms(10);
    tap(BTN_ENV); assert(!sg.browse && !sg.dial.scene);
}
static void check_lanes(void)
{
    /* The initial, pre-selector format used zeros for the new fields.
     * Take a key off on its original part before changing the target. */
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot(); sg.tempo=88; sg_sync(); assert(sg_prepare()); tap(BTN_HOME);
    assert(sg_lane()==2 && sg_kept()==2);
    unsigned white=control_key(0,0);
    for(unsigned p=0;p<3;p++) {
        host_encoder[ENC_PRESETS]=1; play_ms(15);
        assert(sg_lane()==p && sg_shelves() && !sg.cue);
        audible=0;
        host_note_pressed=fm1_in.notes=white; play_ms(160);
        assert(audible && sg.note[0]==(p?50:38));
        fm1_in.notes=0; play_ms(16); assert(!sg.note[0]);
    }
    /* The preferred Wire starts below centre. A fast turn catches
     * the centre detent before the next turn can brighten it. */
    tap(BTN_HOME);
    int wire=*sg_shape(0,2);
    host_encoder[ENC_SELECT]=15; play_ms(20);
    assert(wire<0 && !*sg_shape(0,2));
    host_encoder[ENC_SELECT]=15; play_ms(20);
    assert(sg.page==SG_HOME && sg_lane()==2 && *sg_shape(0,2)==15 && sg_filter()==64);
    host_encoder[ENC_SELECT]=-15; play_ms(20);
    host_encoder[ENC_SELECT]=wire; play_ms(20);
    assert(*sg_shape(0,2)==wire);
    tap(BTN_HOME); host_encoder[ENC_PRESETS]=1;play_ms(16);
    tap(BTN_PLAY);score_fixture(0);sg_raise_shelf();play_ms(245);
    assert(sg_shelves() && sa.rise==SA_POP);
    unsigned bass=sg.pos;
    uint32_t chord=br_part[1].step[0],kick=br_part[3].step[0];
    /* The first pickup on the pedal is the eighth before beat three. */
    const unsigned at=6;
    uint32_t pickup=br_part[0].step[at];
    assert(chord && kick && pickup && bass>0 && bass<3);
    host_note_pressed=fm1_in.notes=white; play_ms(32);
    assert(sg.note[0]==38 && sg.hand && br_part[0].step[at]==pickup);
    assert(sg_shelves() && !sg.cue);
    host_encoder[ENC_PRESETS]=3;play_ms(18);
    assert(sg_lane()==0 && sg.hand && sg.finger && sg.note[0]==38);
    play_ms(11);
    host_encoder[ENC_PRESETS]=1;play_ms(18);
    assert(sg_lane()==1 && !sg.hand && !sg.finger && !sg.note[0]);
    assert(br_part[0].step[at]==pickup && br_part[1].step[0]==chord && br_part[3].step[0]==kick);
    fm1_in.notes=0;play_ms(475);
    play_ms(11);
    unsigned keys=sg.pos;
    host_note_pressed=fm1_in.notes=white;play_ms(25);fm1_in.notes=0;play_ms(15);
    assert(sg.note[0]==0 && sg.hand && keys>bass && keys<15);
    tap(BTN_REC);
    assert(sg.cued && sg_shelves() && br_playing && sg_current()->count==1);
    assert(BR_STEP_NOTE(br_part[0].step[16+bass])==38 && BR_STEP_NOTE(br_part[1].step[16+keys])==50);
    assert(br_part[1].step[16]==chord && br_part[3].step[16]==kick);
    play_ms(11);
    host_encoder[ENC_PRESETS]=1;play_ms(20);
    assert(sg_lane()==2 && sg.cued);
    host_encoder[ENC_PRESETS]=-1;play_ms(20);
    assert(sg_lane()==1 && br_playing);
    tap(BTN_HOME);
    tap(BTN_PLAY);
    assert(!br_playing && !sg.pressing);
    /* A knob turn alone leaves a kept line on its original voice.
     * The held solo follows the selector, including across wrap. */
    score_fixture(0);play_ms(2190);assert(sg.ready);
    unsigned mark=sg.pos;
    host_note_pressed=fm1_in.notes=white; play_ms(30);fm1_in.notes=0;play_ms(12);
    assert(sg_kept()==1 && sg.tape.on);
    host_encoder[ENC_PRESETS]=1;play_ms(620);
    assert(sg_lane()==2 && sg.tape.on && sg_kept()==1 && sg.now.played==2);
    assert(BR_STEP_NOTE(br_part[1].step[32+mark])==50);
    host_note_pressed=fm1_in.notes=control_key(4,1); play_ms(24);
    assert(br_part[1].sound.mute && !br_part[2].sound.mute);
    host_encoder[ENC_PRESETS]=1;play_ms(20);
    assert(!br_part[0].sound.mute && br_part[2].sound.mute);
    fm1_in.notes=0;play_ms(24);tap(BTN_PLAY);
    for(int j=0;j<150 && sg_store.changed;j++) play_ms(100);
    assert(!sg_store.changed);
    sg_memory_boot();play_ms(24);
    assert(sg_lane()==0 && sg_kept()==1 && sg.tape.on);
    assert(!br_part[1].step[mark]);
    sg_scene(1);play_ms(30); assert(sg_lane()==2);
    sg_scene(-1);play_ms(30); assert(sg_lane()==0);
    tap(BTN_PLAY); assert(!br_playing);
    tap(BTN_HOME);
}
static void check_steady_mix(void)
{
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot();
    for(unsigned scene=0;scene<4;scene++) {
        sg_user.selected=scene; sg_recall();assert(sg_prepare());
        tap(BTN_SEL);
        for(unsigned k=0;k<4;k++) host_encoder[ENC_KNOB1+k]=-(int)(k+1)*2;
        tap(BTN_FX);
        host_encoder[ENC_SELECT]=scene==1?-14:scene==2?16:0;
        play_ms(21); tap(BTN_SEL);
        play_ms(41);
        unsigned cutoff=sg_filter(),level[4];
        uint8_t faders[4]; memcpy(faders,sg.mix,4);
        for(unsigned p=0;p<4;p++) level[p]=br_part[p].sound.level;
        for(unsigned n=0;n<3;n++) {
            host_note_pressed=fm1_in.notes=control_key(n+4,0);play_ms(85);
            fm1_in.notes=0;play_ms(195);
        }
        assert(br_playing && sg.hand && sg.take.count==3);
        /* Cross 128 four-bar boundaries. Include moves into and out of
         * the cabinet. Both the display and the sounding part must stay
         * where the player left them, through every generated reply. */
        sg_state saved=sg_user;
        unsigned changed=0,sections=0,textures=0;
        for(unsigned i=1;i<=64*128;i++) {
            br_step_pos[0]=i%64;
            if(i%31==0) sg_raise_shelf();
            sg_input(0,0,0);
            if(i%31==0) assert(sg_shelves());
            if(sg.now.twist[0]>=SG_EXCHANGE) changed++;
            /* The full band plays the original. Each section the model
             * takes away from it carries the next variation instead. */
            if(sg.now.clock && sg.now.twist[0]!=SG_PATTERN) {
                unsigned part=sg.now.detail.form>>2,texture=sg.now.twist[1]&15;
                assert(texture==texture_of(&sg.now,0) && !texture==!part);
                sections|=1u<<part; textures|=1u<<texture;
            }
            assert(br_playing && sg.now.scene==scene && sg.page==SG_MIX);
            assert(br_master.fx.filter==cutoff && sg_filter()==cutoff);
            for(unsigned p=0;p<4;p++) {
                assert(sg.mix[p]==faders[p] && sa_value(p)==faders[p]);
                assert(br_part[p].sound.level==level[p]);
            }
        }
        assert(changed && !memcmp(&sg_user,&saved,sizeof saved));
        assert(sections==15 && __builtin_popcount(textures)>=12 && !sg.variant);
        tap(BTN_PLAY); assert(!sg.performing && !br_playing);
        for(unsigned p=0;p<4;p++) assert(br_part[p].sound.level==level[p]);
    }
    puts("Manual mix and filter held for 512 bars per place");
}
static void check_clips(void)
{
    /* All playable pitches under every transposition, plus a switch
     * between parts, rests and the unplayed opening of a take. */
    for(unsigned scene=0;scene<4;scene++) for(unsigned key=0;key<=12;key++)
    for(unsigned p=0;p<3;p++) {
        sg_bar b={.scene=scene,.key=key,.played=1};
        for(unsigned k=0;k<16;k++) {
            unsigned lane=(p+k)%3;
            b.pitch[k]=sg_performance(lane,sg_tonic(&b.recipe,lane)+sg_pitch(k));
            b.gate[k]=1+k;
            b.phase[k]=k;
        }
        sg_clip clip;
        for(unsigned pass=0;pass<3;pass++) {
            sg_detail clip_info; sg_pack_bar(&clip,&clip_info,&b);
            sg_bar c=sg_unpack_bar(&clip,clip_info);
            assert(!memcmp(&b,&c,sizeof b));
            if(!pass) {
                b.pitch[0]=SG_BAND_STEP;
                b.pitch[1]=sg_performance(p,0);
                b.gate[0]=b.gate[1]=b.phase[1]=0;
            } else {
                memset(b.phase,0,sizeof b.phase);
                b.gate[3]=211; /* Legacy, uncompressed. */
            }
        }
        assert(clip.played==1 && clip.gate[3]==211);
    }
    for(int j=0;j<=255;j++) {
        unsigned code=sg_gate_code(j);
        assert(code<=63 && abs((int)sg_gate_time(code)-j)<=(j<=32?0:j<=64?1:j<=128?4:9));
    }
}
static void turn_tone(int d)
{
    unsigned id=sg_instrument(),filter=sg_filter();
    if(!sg_shelves()) play_ms(11);
    host_encoder[ENC_ALGORITHM]=d;
    play_ms(30);
    assert(sg_shelves() && sg_lane()==id/3 && sg_instrument()%3==((int)(id%3)+3+d%3)%3 && sg_filter()==filter);
}
/* Reaching the bypass or high-pass on a new attack can click while
 * the previous note is still ringing. Exercise the actual modulation
 * after each shelf change, including the key tracking on Voice. */
static void check_tone_attack(unsigned p)
{
    const uint8_t air[]={0,sg.space[1],127};
    unsigned drive=sg.space[2];
    sg.space[2]=127; sg_mix(); br_snapshot(p);
    assert(br_cached_sound[p].drive);
    sg.space[2]=0;
    for(unsigned i=0;i<3;i++) {
        sg.space[1]=air[i]; sg_mix(); br_snapshot(p);
        /* Floor moves its filter with the LFO as well as the attack.
         * Compare both ends of the envelope at the same LFO phase. */
        for(unsigned phase=0;phase<4;phase++) {
            br_mod_state_t m={.note=72,.velocity=110,.phase={phase<<30}};
            br_sound_t rest,attack;
            br_fx_config_t fx;
            int32_t pitch;
            br_mod_effective(&m,&br_cached_mod[p],&br_cached_sound[p],
                             &br_cached_fx[p],BR_MOD_Q15,&rest,&fx,&pitch);
            m.env=BR_MOD_Q15;
            br_mod_effective(&m,&br_cached_mod[p],&br_cached_sound[p],
                             &br_cached_fx[p],BR_MOD_Q15,&attack,&fx,&pitch);
            assert(attack.filter>rest.filter && attack.filter<63);
            assert(!rest.drive && !attack.drive);
        }
    }
    sg.space[1]=air[1]; sg.space[2]=drive; sg_mix(); br_snapshot(p);
}
static void check_tones(void)
{
    /* A request for an absent model silently plays engine zero.
     * Check the actual voice, including when switching between engines. */
    _Alignas(PLAITS_STATE_ALIGN) uint8_t probe[PLAITS_STATE_BYTES];
    int16_t frames[128];
    plaits_state_init(probe,1);
    for(unsigned i=0;i<SG_SCENES*3*SG_TONES;i++) {
        const sg_tone *t=&sg_tones[i/9][i/3%3][i%3];
        const sg_patch *b=&t->bank;
        assert(b->name[0] && !b->name[sizeof b->name-1]);
        plaits_note_on(probe,b->model,60*128,12000,16000,20000,99);
        plaits_render(probe,b->model,60*128,12000,16000,20000,7000,frames,128);
        assert(plaits_active_engine(probe)==b->model);
        for(int turn=-SG_SHAPE;turn<=SG_SHAPE;turn++) {
            int h=sg_shaped(t->bank.h,turn<0?t->left.harmonics:t->right.harmonics,turn<0?-turn:turn);
            int dx=h*1.02*32/127;
            if(t->bank.model==3) assert(dx==0 || dx==1 || dx==3 || dx==6 || dx==9);
            if(b->model==13) {
                /* Only the 6 x 6 corner in each bank is stored, including
                 * both neighbours. Allow full COLOR modulation and the
                 * initial sweep from zero on a fresh engine. */
                const sg_response *side=turn<0?&t->left:&t->right;
                int x=sg_shaped(b->t,side->timbre,abs(turn));
                int y=sg_shaped(b->m,side->morph,abs(turn));
                assert(b->env_target==BR_TARGET_FILTER);
                assert(b->lfo_target==BR_TARGET_COLOR || b->lfo_target==BR_TARGET_PITCH);
                if(b->lfo_target==BR_TARGET_COLOR) y+=b->lfo_depth;
                /* Above Weight 102 the bass in UNDERCITY gets up to
                 * 25 units of timbre and twice that much colour. */
                if(i/9==SG_TRAIN && i/3%3==0) {x+=25;y+=50;}
                assert(x<=90 && y<=90 && h*7>=127 && h*7<3*127);
            }
        }
        assert(t->bank.lfo_target!=BR_TARGET_HARMONICS && t->bank.env_target!=BR_TARGET_HARMONICS);
    }
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot(); assert(sg_prepare()); tap(BTN_HOME);
    for(unsigned scene=0;scene<4;scene++) {
        if(scene) { sg_scene(1); play_ms(16); }
        assert(sg_user.selected==scene);
        for(unsigned p=0;p<3;p++) {
            sg_home(); host_encoder[ENC_PRESETS]=(int)p-(int)sg_lane(); play_ms(12);
            assert(sg_lane()==p);
            if(p) tap(p==1?BTN_SEL:BTN_FX);
            sg_state before=sg_user;
            sg_raise_shelf(); play_ms(11);
            assert(!memcmp(&before,&sg_user,sizeof before) && sg_shelves() && sg.page==p);
            /* Visit all three in shelf order from whichever sound opened. */
            if(sg_instrument()%3) turn_tone(-(int)(sg_instrument()%3));
            int neighbour=br_map_note((p+1)%3,60);
            for(unsigned n=0;n<SG_TONES;n++) {
                unsigned other=(p+1)%3;
                uint32_t rev=br_part[other].sound.preset;
                if(n) turn_tone(1);
                const sg_patch *b=&sg_tones[scene][p][n].bank;
                assert(sg_lane()==p && sg_shelves() && sa.rise && sa.player==p);
                assert(sa_update.choice==n && sg_instrument()==3*p+n);
                assert(br_cached_sound[p].preset==BR_FIRST_PLAITS+b->model);
                assert(br_part[p].sound.voice_mode==(p==1?2:1));
                assert(br_part[other].sound.preset==rev && !(br_part[p].revision&1));
                assert(!sg.variant && sg_filter()==64);
                check_tone_attack(p);
                /* Trim follows the colour. The saved mixer mark must
                 * never move. Silence, the match point and the full
                 * end of the fader survive every ALGORITHM setting. */
                const sg_tone *t=sg_sound(scene,p);
                int8_t *shape=sg_shape(scene,p),original=*shape;
                unsigned fader=sg.mix[p];
                for(int turn=-SG_SHAPE;turn<=SG_SHAPE;turn++) {
                    *shape=turn;
                    const sg_response *curve=turn<0?&t->left:&t->right;
                    int k=abs(turn);
                    int match=t->trim+((8*k*curve->trim+k*(32-k)*curve->middle+128)>>8);
                    if(!k) assert(match==t->trim);
                    if(k==16) assert(match==t->trim+((curve->trim+1)>>1)+curve->middle);
                    if(k==32) assert(match==t->trim+curve->trim);
                    assert(match>0 && match<127);
                    unsigned prev=0;
                    for(unsigned v=0;v<128;v++) {
                        sg.mix[p]=v; sg_mix(); br_snapshot(p);
                        unsigned actual=br_cached_sound[p].level;
                        assert(sg.mix[p]==v && *shape==turn && actual>=prev);
                        assert(br_part[p].sound.level==(unsigned)sg_fader(v,t->trim));
                        if(!br_part[p].sound.level) assert(!actual);
                        if(v==92) assert(actual==(unsigned)match);
                        if(v==127) assert(actual>(unsigned)match && actual<=127);
                        prev=actual;
                    }
                }
                *shape=original; sg.mix[p]=fader; sg_mix();
            }
            tap(BTN_OCT_DOWN); tap(BTN_OCT_DOWN);
            assert(sg_octave(scene,p)==-1 && br_map_note(p,60)==48);
            assert(sg_user.tone[scene][p]==2);
            if(!(p&1)) turn_tone(-1);
            assert(br_map_note(p,60)==48);
            tap(BTN_OCT_UP); assert(br_map_note(p,60)==60);
            tap(BTN_OCT_UP); tap(BTN_OCT_UP);
            assert(br_map_note(p,60)==72 && br_map_note((p+1)%3,60)==neighbour && sg.dial.key==6);
            tap(BTN_OCT_DOWN);
        }
        tap(BTN_HOME);
    }
    assert(sg_commit()); sg_memory_boot(); play_ms(25);
    for(unsigned i=0;i<4;i++) for(unsigned p=0;p<3;p++)
        assert(sg_user.tone[i][p]==1+(p&1));
    host_note_pressed=fm1_in.notes=control_key(2,0); play_ms(40);
    sg_scene(1); play_ms(15);
    fm1_in.notes=0;
    assert(sg.now.scene==0 && sg.dial.scene==0 && br_playing && sg.performing==SG_COUNTING);
    unsigned before=br_part[2].sound.preset;
    play_ms(11);
    assert(br_part[2].sound.preset==before);
    turn_tone(1);
    assert(br_part[2].sound.preset!=before);
    play_ms(2150);
    assert(sg.now.scene==0 && br_part[2].sound.preset==BR_FIRST_PLAITS+sg_tones[0][2][2].bank.model);
    tap(BTN_PLAY);
    sg_defaults(0);
    for(unsigned p=0;p<3;p++) assert(!sg_user.tone[0][p] && sg_user.tone[1][p]);
}

/* The direct key keeps its clock. Measure the loop against the SMM's
 * placement, once at full precision and once through the REC codec. */
static int resolved_shift(unsigned i)
{
    sg_hit h=sg.take.hit[i];
    int duration=br_step_duration(0,(sg.take.first+h.step)&15);
    int offset=sg_placed(i);
    assert(abs(offset-h.phase)<=52);
    return (offset-h.phase)*duration/256;
}
static void check_timing(void)
{
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot(); assert(sg_prepare()); tap(BTN_HOME);
    score_fixture(0);
    unsigned t[3],len[3],step[]={0,3,15},pos[]={86,51,92},hold[]={28,60,186};
    for(unsigned j=0;j<3;j++) {
        unsigned timeout=3000;
        while((sg.pos!=step[j] || !br_record_position[0].duration || br_record_position[0].elapsed*100<
              pos[j]*br_record_position[0].duration) && --timeout) play_ms(1);
        assert(timeout);
        host_note_pressed=fm1_in.notes=control_key(j,0);play_ms(1);
        t[j]=sg.strike_clock;
        assert(sg.onset==step[j] && sg.phase[step[j]]>5);
        play_ms(hold[j]); fm1_in.notes=0; play_ms(1);
        len[j]=br_engine_record_clock(0)-t[j];
        assert(abs((int)(sg.tape.length[step[j]]*sg.step_frames/16)-(int)len[j])<210);
    }
    assert(sg.memory[0].gate[15]==sg.tape.length[15]);
    assert(sg.hand && sg.tape.on && sg.take.count==3 && sg.undo);
    play_ms(11); assert(sg.tape.on && !sg_user.tone[0][2]);
    turn_tone(1); assert(sg.tape.on && sg_user.tone[0][2]==1);
    tap(BTN_PLAY); assert(!br_playing && sg_commit());
    sg_memory_boot(); play_ms(20); tap(BTN_PLAY);
    assert(sg.tape.on && sg_user.tone[0][2]==1);
    sg_reply(&sg.now);
    int moved=0;
    for(unsigned i=0;i<3;i++) {
        int shift=resolved_shift(i);
        assert(sg_heard.hit[i].phase==sg_placed(i));
        t[i]+=shift;
        moved+=abs(shift)>100;
    }
    assert(moved && sg.take.hit[2].phase>220 && sg_phrase_bars()==2);
    sg_clip clip;
    sg_detail clip_info; sg_pack_bar(&clip,&clip_info,&sg.now);
    sg_bar decoded=sg_unpack_bar(&clip,clip_info);
    assert(!memcmp(&sg.now,&decoded,sizeof decoded));
    for(unsigned rec=0;rec<=1;rec++) {
        if(rec) {
            sg_current()->count=1;
            sg_current()->loop[0]=clip;
            assert(sg_commit()); sg_memory_boot(); play_ms(20); tap(BTN_PLAY);
        }
        score_fixture(1);
        br_snapshot(2); br_select_mode(2); br_build_effective(2);
        unsigned frame=0,worst=0;
        for(unsigned j=0;j<3;j++) {
            int pitch=50+sg_pitch(j);
            while(br_seq_note[2]!=pitch && frame<100000) {
                br_seq_process(2,1); ++frame;
            }
            assert(br_seq_note[2]==pitch);
            unsigned err=abs((int)(frame-1)-(int)t[j]);
            if(err>worst) worst=err;
            assert(err<200);
            assert(abs((int)br_seq_gate_frames[2]-(int)len[j])<211);
        }
        printf("Local %s worst first-pass error from model onset %u frames\n",rec?"REC":"live",worst);
        br_playing=0;
    }
    assert(sg_prepare()); tap(BTN_REC);
    tap(BTN_HOME); assert(sg.cued && !br_playing);
    /* PLAY counts in a waiting loop. A second press drops it. */
    tap(BTN_PLAY); assert(sg.cued && br_playing && sg.performing==SG_COUNTING);
    tap(BTN_PLAY);
    play_ms(2200);
    for(int j=16;j<32;j++) assert(!sg_step_phase[2][j]);
    assert(!br_playing && !sg.cued);
}
/* Play through the real input path. Then read the voice deadlines one
 * sample at a time across bar changes, transport wrap and another pass.
 * Counting occupied cells would miss the second strike of a fast pair. */
static void check_phrase(unsigned spacing,unsigned strikes)
{
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot(); assert(sg_prepare()); tap(BTN_HOME);
    sg.tempo=154; sg_mix(); sg_sync();
    unsigned times[40],pitch[40],edges=0,previous=sg.pos;
    for(unsigned i=0;i<strikes;i++) {
        unsigned at=spacing?spacing*i:i/2;
        unsigned phase=spacing?20+((i*13)%50):20+(i%2)*50;
        unsigned timeout=2000;
        for(;;) {
            edges+=(sg.pos-previous)&63;
            previous=sg.pos;
            if(!i || (edges==at && br_record_position[0].elapsed*100>=phase*br_record_position[0].duration)) break;
            assert(edges<=at && --timeout);
            play_ms(1);
        }
        unsigned key=(5*i+3)%16;
        host_note_pressed=fm1_in.notes=control_key(key,0);
        play_ms(1);
        times[i]=sg.strike_clock;
        if(i) times[i]-=times[0];
        pitch[i]=sg.note[key];
        assert(pitch[i]==50+sg_pitch(key));
        play_ms(12);
        assert(br_step_pos[2]==br_step_pos[3] && br_seq_frames[2]==br_seq_frames[3]);
        fm1_in.notes=0; play_ms(2);
    }
    times[0]=0;
    unsigned bars=spacing?2*spacing:2;
    if(!spacing) play_ms(3100); /* Silence after playing loses no events. */
    assert(sg.tape.on && sg.take.count==32);
    if(strikes>32) {
        /* The model has a rolling window. The live loop still owns the
         * early notes, through the third bar and across the ring. */
        assert(sg_phrase_bars()==4 && sg_tracks[2].count==strikes);
        for(unsigned i=0;i<strikes;i++) {
            const sg_event *e=sg_tracks[2].note+i;
            assert(e->at==i && BR_STEP_NOTE(e->word)==pitch[i]);
        }
    } else assert(sg_phrase_bars()==bars);
    for(unsigned i=0;i<32;i++) {
        assert(sg.take.hit[i].note==(5*(i+strikes-32)+3)%16);
        assert(sg.take.hit[i].step==(spacing?spacing*i:i/2));
    }
    if(strikes==32) {
        unsigned timeout=2500;
        while(sg.now.played!=2 && --timeout) play_ms(1);
        assert(timeout && sg.now.pitch[0]==pitch[spacing?0:1]);
        assert(br_step_pos[2]==br_step_pos[3] && br_seq_frames[2]==br_seq_frames[3]);
    }
    tap(BTN_PLAY);
    assert(!br_playing && sg_commit());
    sg_phrase saved=sg.take;
    uint32_t accents=sg.accents;
    sg.accents=~accents;
    memset(&sg.take,0,sizeof sg.take);
    sg_memory_boot();play_ms(20); tap(BTN_PLAY);
    assert(sg_store.valid && !sg_store.blocked && !memcmp(&sg.take,&saved,sizeof saved));
    assert(sg.accents==accents);
    if(strikes>32) return;
    score_fixture(1);
    br_snapshot(2);br_select_mode(2);br_build_effective(2);
    unsigned length=4*bars*br_engine_quarter_frames(),seen=0,worst=0;
    for(unsigned frame=0;frame<2*length;frame++) {
        unsigned last=br_seq_note[2];
        br_seq_process(2,1);
        if(br_step_pos[2]!=sg.pos) {
            br_step_pos[0]=br_step_pos[2];
            sg_tick();
        }
        if(br_seq_note[2]!=last && br_seq_note[2]!=255) {
            assert(seen<64 && br_seq_note[2]==pitch[seen%32]);
            int expected=times[seen%32]+(seen/32)*length;
            {
                unsigned i=seen%32;
                sg_hit h=sg.take.hit[i];
                int phase=sg_placed(i);
                if((!i || i==31) && sg_extent(&sg.take,0,0,0)+112>bars*4096) phase=h.phase;
                expected+=(phase-h.phase)*(int)br_step_duration(0,h.step)/256;
            }
            unsigned err=abs((int)frame-expected);
            if(err>worst) worst=err;
            assert(err<32);
            ++seen;
        }
    }
    printf("Live %u bar(s), %u/64 strikes after restart, worst first and second repeat onset error %u frames\n",bars,seen,worst);
    assert(seen==64);
    br_playing=0;
    play_ms(15);
}
static void check_phrase_memory(void)
{
    /* A single-page line and a paired history can coexist. Reject incomplete pairs,
     * including on rollover or next to a newer single-page record. */
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot();
    sg_current()->line=(sg_line){.on=1,.degree={[7]=8},.length={[7]=26}};
    sg_user.phase[0][3]=0x90;
    assert(sg_commit());
    sg_memory_boot();
    assert(sg.tape.on && !sg.take.count && sg.tape.degree[7]==8 && sg.phase[7]==9);
    for(unsigned n=0;n<12;n++) {
        unsigned place=n%4;
        sg_user.place[place].line.on=1;
        sg_saved.phrase[place]=(sg_phrase){.count=32,.first=2};
        for(unsigned i=0;i<32;i++) sg_saved.phrase[place].hit[i]=(sg_hit){i,5*i,n,45};
        sg_saved.bank[place][0]=(sg_theme){{{n,4,5},{2,3}},0x88,5};
        sg_saved.tail[place][0]=(sg_tail){{0x76,0x95,0xb4},n};
        assert(sg_commit());
        sg_memory_boot();
        unsigned saved=sg_store.serial;
        assert(!sg_store.blocked && sg_saved.phrase[place].hit[31].note==n);
        sg_user.place[place].tempo=201;
        sg_saved.phrase[place].hit[31].note=15;
        sg_saved.bank[place][0].head.note[0]=15;
        sg_saved.tail[place][0].accent=15;
        const int cuts[]={80,SG_ENTRY+150,SG_ENTRY+828,2*SG_ENTRY-1};
        sg_cut=cuts[n%4];
        assert(!sg_commit());
        sg_cut=-1;
        sg_memory_boot();
        assert(!sg_store.blocked && sg_store.serial==saved);
        assert(sg_saved.phrase[place].hit[31].note==n && sg_user.place[place].tempo!=201);
        assert(sg_saved.bank[place][0].head.note[0]==n && sg_saved.tail[place][0].accent==n);
    }
    for(unsigned i=0;i<4;i++) {
        assert(sg_saved.phrase[i].count==32 && sg_saved.phrase[i].hit[31].note==8+i);
        sg_defaults(i);
    }
    assert(sg_commit()); sg_memory_boot();
    assert(sg_store.valid && !sg_store.blocked && !sg.take.count && !sg.tape.on);
}
/* Each start may open another place, with what that place last held. Opening
 * one writes nothing and leaves the other three alone. */
static void check_drawn_place(void)
{
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot();
    for(unsigned i=0;i<SG_SCENES;i++) sg_user.place[i].tempo=90+i;
    sg_level_turn(-8);
    assert(sg_commit());
    unsigned serial=sg_store.serial;
    static const uint8_t order[]={2,0,3,3,1};
    for(unsigned k=0;k<sizeof order;k++) {
        sg_drawn=order[k];
        sg_memory_boot();
        assert(sg_user.selected==order[k] && sg.dial.scene==order[k] && sg.tempo==90u+order[k]);
        assert(sg_saved.attenuation==(order[k]==0?24:0));
        assert(sg_prepare() && sg_commit() && sg_store.serial==serial);
        for(unsigned i=0;i<SG_SCENES;i++) assert(sg_user.place[i].tempo==90+i);
    }
    sg_drawn=-1;
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot();
}
/* What SEL SELECT does to a finished stereo block. The first pass ends
 * any ramp, the second must be the resting gain, exact at full level. */
static void check_band_gain(unsigned level)
{
    int32_t band[512];
    assert(!sg_amb_flash && !sg_join.left && sg_amb.attenuation==127-level);
    for(unsigned pass=0;pass<2;pass++) {
        for(unsigned i=0;i<512;i++) band[i]=i&1?-6000:8000;
        sg_ambience(band,256,4096);
    }
    for(unsigned i=0;i<512;i++) {
        int dry=i&1?-6000:8000;
        assert(band[i]==(level==127?dry:dry*(int)(level*258>>3)>>12));
    }
}
static void trim_band(void)
{
    tap(BTN_SEL); assert(sg.page==SG_MIX);
    host_encoder[ENC_SELECT]=-13; play_ms(20);
    assert(sg_saved.attenuation==39); check_band_gain(88);
}
static void check_level_travel(void)
{
    if(br_playing) tap(BTN_PLAY);
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot(); assert(sg_prepare()); tap(BTN_HOME);
    for(unsigned playing=0;playing<2;playing++) {
        if(br_playing!=playing) tap(BTN_PLAY);
        assert(br_playing==playing && !sg.dial.scene); check_band_gain(127);
        uint8_t mix[2][4],space[2][3],level[2][3],saved[sizeof sg_saved.level];
        for(unsigned leg=0;leg<3;leg++) {
            unsigned at=leg&1,to=!at;
            if(leg==2) {
                /* Back where we began: the strips and the place are as left. */
                assert(!memcmp(mix[0],sg.mix,4) && !memcmp(space[0],sg.space,3));
                for(unsigned p=0;p<3;p++) assert(br_part[p].sound.level==level[0][p]);
                break;
            }
            /* Give each place its own strip and AMBIANCE, then trim. */
            unsigned strip=sg.mix[at],air=sg.space[1];
            tap(BTN_SEL); host_encoder[ENC_KNOB1+at]=-2; play_ms(24);
            tap(BTN_FX); host_encoder[ENC_KNOB4]=playing?-2:2; play_ms(24);
            assert(sg.mix[at]==strip-6 && sg.space[1]==(playing?air-6:air+6));
            trim_band();
            memcpy(mix[at],sg.mix,4); memcpy(space[at],sg.space,3);
            memcpy(saved,sg_saved.level,sizeof saved);
            for(unsigned p=0;p<3;p++) level[at][p]=br_part[p].sound.level;
            int step=(int)to-(int)at;
            /* Look at the other place, then leave with HOME. */
            tap(BTN_ENV); host_encoder[ENC_SELECT]=step; play_ms(20);
            assert(sg.browse==1+to && sg.dial.scene==at); check_band_gain(88);
            tap(BTN_HOME); play_ms(20);
            assert(!sg.browse && sg.dial.scene==at); check_band_gain(88);
            /* Turn away and back. ENV on the same place goes nowhere. */
            tap(BTN_ENV); host_encoder[ENC_SELECT]=step; play_ms(20);
            host_encoder[ENC_SELECT]=-step; play_ms(20);
            tap(BTN_ENV); play_ms(20);
            assert(!sg.browse && sg.dial.scene==at); check_band_gain(88);
            assert(!memcmp(mix[at],sg.mix,4) && !memcmp(space[at],sg.space,3));
            /* Now go. */
            tap(BTN_ENV); host_encoder[ENC_SELECT]=step; play_ms(20);
            tap(BTN_ENV); play_ms(20);
            assert(!sg.browse && sg.dial.scene==to && sg_user.selected==to && br_playing==playing);
            assert(!sg_saved.attenuation); check_band_gain(127);
            assert(!memcmp(saved,sg_saved.level,sizeof saved));
            assert(sg_amb.place==to && sg_amb.air==sg.space[1] && sg_amb.weight==sg.space[1]);
        }
    }
    /* The whole route: a closed level is silent, the next place is not. */
    audible=0; play_ms(1500); assert(audible);
    tap(BTN_SEL); host_encoder[ENC_SELECT]=-100; play_ms(20); check_band_gain(0);
    audible=0; play_ms(1500); assert(br_playing && !audible);
    tap(BTN_ENV); host_encoder[ENC_SELECT]=1; play_ms(20); tap(BTN_ENV);
    play_ms(1500); assert(br_playing && sg.dial.scene==1 && audible); check_band_gain(127);
    /* A trim written to flash does not come back after a later move. */
    tap(BTN_PLAY); assert(!br_playing);
    for(unsigned move=0;move<2;move++) {
        if(!move) trim_band();
        else { tap(BTN_ENV); host_encoder[ENC_SELECT]=-1; play_ms(20); tap(BTN_ENV); }
        tap(BTN_HOME);
        for(unsigned n=0;sg_store.changed && n<150;n++) play_ms(100);
        assert(sg_store.valid && !sg_store.changed);
        uint8_t kept[sizeof sg_saved.level];
        memcpy(kept,sg_saved.level,sizeof kept);
        sg_memory_boot(); assert(sg_prepare());
        assert(sg.dial.scene==!move && sg_saved.attenuation==(move?0:39));
        assert(!memcmp(kept,sg_saved.level,sizeof kept));
        play_ms(20); check_band_gain(move?127:88);
    }
    if(br_playing) tap(BTN_PLAY);
    puts("Instrument level kept in place, full on every arrival.");
}
/* A key from a stop is heard and forgotten. Only PLAY starts the count,
 * also under a held key, and the next key brings in the band. */
static void check_key_at_rest(void)
{
    lead_in=0;
    sg_memory_boot(); play_ms(20); tap(BTN_PLAY);
    assert(!br_playing && !sg.performing);
    unsigned serial=sg_store.serial,undo=sg.undo,on=sg.tape.on;
    sg_phrase line=sg.take;
    for(unsigned k=0;k<6;k++) {
        audible=0;
        host_note_pressed=fm1_in.notes=control_key(k,0); play_ms(120);
        assert(audible && br_live_count[sg_lane()] && !br_playing && !sg.performing);
        fm1_in.notes=0; play_ms(40);
        assert(!br_live_count[sg_lane()] && sg.undo==undo && sg.tape.on==on && !memcmp(&line,&sg.take,sizeof line));
    }
    play_ms(1200);
    assert(!br_playing && !sg_store.changed && sg_store.serial==serial);
    host_note_pressed=fm1_in.notes=control_key(2,0); play_ms(30);
    fm1_in.buttons=host_pressed=1u<<BTN_PLAY; play_ms(1);
    fm1_in.buttons=0; host_released=1u<<BTN_PLAY; play_ms(30);
    assert(br_playing && sg.performing==SG_COUNTING && br_live_count[sg_lane()]);
    fm1_in.notes=0; play_ms(20);
    assert(!br_live_count[sg_lane()] && sg.performing==SG_COUNTING);
    host_note_pressed=fm1_in.notes=control_key(4,0); play_ms(30);
    assert(sg.performing==SG_PLAYING && sg.take.count==1);
    fm1_in.notes=0; play_ms(20); tap(BTN_PLAY);
    assert(!br_playing);
    lead_in=1;
    puts("Keys at rest sound alone. PLAY starts the count, also under a held key.");
}
/* Every scale in every key: the white keys climb its seven notes from the
 * root, a passing note stays between its neighbours and the kit is left
 * alone. The place keeps its choice, the others theirs. */
static void check_scales(void)
{
    lead_in=0;
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot(); play_ms(20); tap(BTN_PLAY);
    for(unsigned scene=0;scene<SG_SCENES;scene++) {
        sg_user.selected=scene; sg_recall(); assert(sg_prepare()); play_ms(12);
        int tonic=sg_tonic(&sg.dial,2),transpose=12*sg_octave(scene,2);
        for(int n=24;n<100;n++) assert(br_map_note(2,n)==n+transpose);
        for(unsigned key=0;key<SG_KEYS;key++) for(unsigned scale=0;scale<SG_SCALE_COUNT;scale++) {
            sg_scale[0]=key; sg_scale[1]=scale; sg_keep_scale();
            int root=tonic+(int)key-SG_OWN_KEY+transpose;
            assert(root%12==(int)sg_scale_root() && __builtin_popcount(sg_scale_notes())==7);
            for(unsigned d=0;d<16;d++) {
                unsigned note=br_map_note(2,tonic+sg_pitch(d));
                assert((int)note==root+(int)(d/7)*12+sg_scales[scale].step[d%7]);
                assert(sg_scale_notes()>>(note%12)&1);
            }
            for(unsigned n=30;n<90;n++) {
                assert(br_map_note(0,n+1)>=br_map_note(0,n) && br_map_note(0,n+12)==br_map_note(0,n)+12);
                assert(br_map_note(3,n)==br_map_note(3,n+1)-1);
            }
        }
        sg.reverb=127-32*scene; sg_sync();
        sg_scale[0]=scene*3; sg_scale[1]=6-scene; sg_keep_scale();
    }
    assert(sg_commit());
    for(unsigned k=0;k<SG_SCENES;k++) {
        sg_drawn=k; sg_memory_boot();
        assert(sg.reverb==127-32*k);
        assert(sg_scale[0]==k*3 && sg_scale[1]==6-k && !sg_store.blocked);
    }
    sg_drawn=-1;
    /* An old ARP hold is not a scale. */
    sg_current()->held=(sg_recipe){.scene=3,.bar=4,.key=9,.weight=91}; sg_recall();
    assert(sg.reverb==sg.space[1]);
    assert(sg_scale[0]==SG_OWN_KEY && !sg_scale[1]);
    /* By hand, on a held key while the band plays. */
    sg_defaults(sg_user.selected); sg_recall(); assert(sg_prepare()); play_ms(20); sg_home();
    tap(BTN_EDIT); assert(sg.page==SG_EDIT && !br_playing);
    host_note_pressed=fm1_in.notes=control_key(2,0); play_ms(40);
    unsigned lane=sg_lane(),note=sg.note[2],was=br_map_note(lane,note);
    host_encoder[ENC_KNOB2]=4; play_ms(20);
    assert(sg_scale[1]==4 && !strcmp(sg.cue,"MINOR") && br_map_note(lane,note)==was-1);
    host_encoder[ENC_KNOB1]=-2; play_ms(20);
    assert(sg_scale[0]==SG_OWN_KEY-2 && br_map_note(lane,note)==was-3 && sg.note[2]==note);
    host_encoder[ENC_KNOB3]=host_encoder[ENC_KNOB4]=5; play_ms(20);
    fm1_in.notes=0; play_ms(40); assert(!br_live_count[lane]);
    host_encoder[ENC_KNOB1]=-40; host_encoder[ENC_KNOB2]=40; play_ms(20);
    assert(!sg_scale[0] && sg_scale[1]==SG_SCALE_COUNT-1 && !sg_scale[2] && !sg_scale[3]);
    frame(40);
    /* No gap at the end of the warning. A late release, a knob on the
     * last scan, another key, PLAY or HOME all cancel immediately. */
    for(unsigned cancel=0;cancel<5;cancel++) {
        host_pressed=fm1_in.buttons=1u<<BTN_EDIT; play_ms(450);
        assert(sg.cue!=sg_reset_cue);
        play_ms(1); assert(sg.cue==sg_reset_cue && sg.meter==0);
        play_ms(1450); assert(sg.cue==sg_reset_cue && sg.meter>=59);
        if(!cancel) fm1_in.buttons=0;
        if(cancel==1) { play_ms(99); host_encoder[ENC_KNOB3]=1; }
        if(cancel==2) host_note_pressed=fm1_in.notes=control_key(0,0);
        if(cancel>=3) {
            host_pressed=1u<<(cancel==3?BTN_PLAY:BTN_HOME);
            fm1_in.buttons|=host_pressed;
        }
        play_ms(1); assert(sg.cue!=sg_reset_cue);
        play_ms(200);
        host_released=fm1_in.buttons; fm1_in.buttons=fm1_in.notes=0; play_ms(30);
        assert(!sg.editing && !sg_scale[0] && sg_scale[1]==SG_SCALE_COUNT-1);
        if(br_playing) tap(BTN_PLAY);
        if(sg.page!=SG_EDIT) tap(BTN_EDIT);
    }
    /* A hold in ENV must never reset an unseen place. */
    tap(BTN_ENV); assert(sg.browse);
    host_pressed=fm1_in.buttons=1u<<BTN_EDIT; play_ms(2050);
    fm1_in.buttons=0; play_ms(40);
    assert(sg.browse && !sg_scale[0] && sg_scale[1]==SG_SCALE_COUNT-1);
    tap(BTN_HOME); tap(BTN_EDIT);
    /* Held at rest EDIT resets the notes. The key and scale stay. */
    int tuned=sg_tuning[0];
    host_pressed=fm1_in.buttons=1u<<BTN_EDIT; play_ms(2000);
    assert(sg.page==SG_EDIT && sg.cue==sg_reset_cue && sg.meter==63);
    frame(41);
    play_ms(1); assert(sg.cue && !strcmp(sg.cue,"NOTES RESET"));
    fm1_in.buttons=0; play_ms(20); frame(42);
    assert(!sg.page && !sg_scale[0] && sg_scale[1]==SG_SCALE_COUNT-1 && sg_tuning[0]==tuned);
    /* A long press with the band playing is neither a tap nor a reset. */
    tap(BTN_PLAY); sg.tempo=99;
    host_pressed=fm1_in.buttons=1u<<BTN_EDIT; play_ms(2100);
    host_released=fm1_in.buttons; fm1_in.buttons=0; play_ms(20);
    assert(!sg.page && br_playing && sg.tempo==99);
    tap(BTN_PLAY);
    memset(sg_flash,0xff,sizeof sg_flash); sg_memory_boot();
    lead_in=1;
    puts("Seven scales in twelve keys, four places, held keys and both uses of EDIT passed.");
}
static void song_change(unsigned pages, unsigned tempo)
{
    sg_user.place[0].tempo=tempo;
    if(pages>1) sg_saved.attenuation=3;
    if(pages==4) sg_archive.part[0].bars=1;
}
/* Reuse the other sector. A loss of power can affect any cells in the
 * erase, not just a prefix. Keep the last verified performance. */
static void check_song_rollover(unsigned pages,const uint8_t *base)
{
    unsigned prior=SG_ENTRIES/pages;
    static uint8_t saved[sizeof sg_flash];
    const unsigned spans[][2]={{0,0},{0,1},{0,1024},{0,4096},{17,3090},{997,311},{2048,2048}};
    for(unsigned k=0;k<sizeof spans/sizeof spans[0];k++) {
        memcpy(sg_flash,base,sizeof sg_flash);
        assert(sg_read_songs() && sg_store.serial==prior);
        song_change(pages,137);
        sg_erase_start=spans[k][0]; sg_erase_cut=(int)spans[k][1];
        assert(!sg_commit());
        sg_erase_cut=-1;
        /* One more cut during the retry. */
        for(unsigned retry=0;retry<2;retry++) {
            memcpy(saved,sg_flash,sizeof saved);
            assert(sg_read_songs() && sg_store.armed && sg_store.serial==prior);
            assert(!memcmp(saved,sg_flash,sizeof saved) && sg_user.place[0].tempo==99+prior);
            song_change(pages,142);
            if(!retry) { sg_erase_start=72; sg_erase_cut=3001; }
            assert(sg_commit()==(int)retry);
            sg_erase_cut=-1;
        }
        assert(sg_read_songs() && sg_store.serial==prior+1 && !sg_store.armed);
        assert(sg_user.place[0].tempo==142);
        /* An old permission must never cover damage to the replacement. */
        sg_flash[23]^=8;
        memcpy(saved,sg_flash,sizeof saved);
        assert(!sg_read_songs() && sg_store.blocked && !sg_commit());
        assert(!memcmp(saved,sg_flash,sizeof saved));
    }
    for(int cut=0;cut<8;cut++) {
        memcpy(sg_flash,base,sizeof sg_flash);
        assert(sg_read_songs());
        song_change(pages,143); sg_mark_cut=cut;
        assert(!sg_commit()); sg_mark_cut=-1;
        if(cut>=4 && cut<=6) {
            /* Power also fails when the first restart tries to close
             * that permission. Do not expose or edit the new song. */
            sg_mark_cut=0;
            assert(!sg_read_songs() && sg_store.blocked && !sg_commit());
            sg_mark_cut=-1;
        }
        assert(sg_read_songs() && sg_store.serial==prior+(cut>=4));
        assert(sg_user.place[0].tempo==(cut>=4 ? 143 : 99+prior));
        if(cut>=4) {
            sg_flash[23]^=8;
            memcpy(saved,sg_flash,sizeof saved);
            assert(!sg_read_songs() && !sg_commit() && !memcmp(saved,sg_flash,sizeof saved));
            sg_flash[23]^=8;
            assert(sg_read_songs());
        }
        song_change(pages,146);
        assert(sg_commit() && sg_read_songs() && sg_user.place[0].tempo==146);
    }
    if(pages==1) {
        memcpy(sg_flash,base,sizeof sg_flash);
        for(unsigned k=0;k<2;k++) {
            uint32_t word=k ? 0x474e0f44u : 0x474e4f44u;
            memcpy(sg_flash+sizeof sg_flash-4,&word,4);
            assert(sg_read_songs() && !sg_store.armed && sg_store.serial==prior);
        }
        song_change(pages,149);
        assert(sg_commit() && sg_read_songs() && sg_user.place[0].tempo==149);
    }
    /* An arbitrary subset of first-command bits, not a byte prefix. */
    for(unsigned j=0;j<32;j++) {
        memset(sg_flash,255,sizeof sg_flash);
        uint32_t header[]={SG_MAGIC,pages==1?SG_SINGLE:pages==2?SG_PAIR:SG_FOUR};
        header[0]|=0x9215ae12u^(1u<<j); header[1]|=0xaf4b51ecu^(1u<<j);
        memcpy(sg_flash,header,sizeof header);
        assert(sg_read_songs() && !sg_store.valid);
        song_change(pages,141);
        assert(sg_commit() && sg_read_songs() && sg_user.place[0].tempo==141);
    }
}
/* Exercise the real journal, including mixed headers at each power cut.
 * First save, append in unused space, then reuse of the older sector. */
/* Bytes that were never LOCAL's must not stop the instrument, and it must
 * not touch them. Anything that was once a song still goes to rescue. */
static void foreign_plays(const char *what)
{
    static uint8_t kept[sizeof sg_flash];
    memcpy(kept,sg_flash,sizeof kept);
    unsigned erases=sg_erases;
    assert(sg_read_songs()==2 && sg_store.blocked && !sg_store.valid);
    if(br_playing) tap(BTN_PLAY); /* power-on begins stopped */
    assert(!br_playing);
    sg_memory_boot();
    for(unsigned wait=0;!br_playing && wait<6000;wait++) play_ms(1);
    assert(br_playing); audible=0; play_ms(500); assert(br_playing && audible);
    tap(BTN_PLAY);
    /* Edit once the tails are gone. */
    for(unsigned wait=0;!br_engine_quiet() && wait<300;wait++) play_ms(100);
    assert(!br_playing && br_engine_quiet());
    sg.tempo=sg.tempo==144?145:144; sg_sync(); assert(sg_store.changed);
    play_ms(2600);
    assert(!br_playing && sg.cue && !strcmp(sg.cue,"NOT SAVED"));
    assert(!sg_commit() && sg_erases==erases && !memcmp(kept,sg_flash,sizeof kept));
    printf("%s: plays, says NOT SAVED, 8192 bytes unchanged\n",what);
}
static void load_songs(const char *name)
{
    FILE *f=fopen(name,"rb");
    assert(f && !fseek(f,0xDE000,SEEK_SET) && fread(sg_flash,1,sizeof sg_flash,f)==sizeof sg_flash && !fclose(f));
}
static void check_foreign_songs(void)
{
    static uint8_t one[sizeof sg_flash];
    uint32_t x=0x1234567;
    play_ms(21);
    /* The torn header rule, against the formats it stands for. */
    for(unsigned f=0;f<65536;f++) {
        uint32_t head[SG_ENTRY/4];
        static const uint16_t formats[]={SG_SINGLE,SG_PAIR,SG_PERFORMANCES,SG_FOUR,SG_HISTORY,SG_INDEX,SG_EVENTS};
        unsigned any=0;
        for(unsigned k=0;k<sizeof formats/sizeof *formats;k++) any|=(f&formats[k])==formats[k];
        memset(head,0xff,sizeof head);
        assert(!!sg_torn_header((const uint8_t *)head,SG_MAGIC,f)==!!any);
    }
    for(unsigned i=0;i<sizeof sg_flash;i++) { x=x*1664525u+1013904223u; sg_flash[i]=x>>24; }
    foreign_plays("Full area");
    memset(sg_flash,0xff,sizeof sg_flash); sg_flash[5000]=0x20;
    foreign_plays("One byte");
    memset(sg_flash,0xff,sizeof sg_flash); memcpy(sg_flash+4096,"\x55\xaa\xaa\x55\x91\x6a\x20",7);
    foreign_plays("Settings tag");
    memset(sg_flash,0,sizeof sg_flash);
    foreign_plays("Zeros");
    /* An unread page is not proof of anything. */
    for(sg_unread=0;sg_unread<SG_ENTRIES;sg_unread++) assert(!sg_read_songs() && sg_store.blocked);
    sg_unread=-1;
    for(unsigned pages=1;pages<=4;pages*=2) {
        memset(sg_flash,0xff,sizeof sg_flash);
        assert(sg_read_songs()); song_change(pages,111); assert(sg_commit());
        memcpy(one,sg_flash,sizeof one);
        assert(sg_read_songs() && sg_store.valid && !sg_store.blocked);
        /* Any single damaged bit in the only song: loaded or refused, never fresh. */
        unsigned stopped=0;
        for(unsigned bit=0;bit<pages*SG_ENTRY*8;bit++) {
            sg_flash[bit/8]^=1u<<(bit&7);
            if(!sg_read_songs()) ++stopped;
            else assert(sg_store.valid);
            sg_flash[bit/8]^=1u<<(bit&7);
        }
        /* Header, body or completion word lost. */
        const unsigned spans[][2]={{0,4},{0,16},{0,1020},{16,1008},{1020,4},{8,1016}};
        for(unsigned value=0;value<2;value++) for(unsigned k=0;k<sizeof spans/sizeof *spans;k++) {
            memcpy(sg_flash,one,sizeof one);
            memset(sg_flash+spans[k][0],value?0xa5:0,spans[k][1]);
            assert(!sg_read_songs() && sg_store.blocked && !sg_commit());
        }
        /* Other data beside a sound song is ambiguous. Stop as before. */
        memcpy(sg_flash,one,sizeof one); sg_flash[7*SG_ENTRY+9]=7;
        assert(!sg_read_songs());
        /* A later format has the magic. An armed or retired mark also counts. */
        memcpy(sg_flash,one,sizeof one); sg_flash[4]=9; assert(!sg_read_songs());
        for(unsigned k=0;k<2;k++) {
            uint32_t word=k?SG_SPENT:SG_ARMED;
            memcpy(sg_flash,one,sizeof one); memset(sg_flash,0,16);
            memcpy(sg_flash+SG_ENTRY-4,&word,4); assert(!sg_read_songs());
        }
        printf("%u-page song: %u single-bit faults stopped, the rest loaded\n",pages,stopped);
    }
    memset(sg_flash,0xff,sizeof sg_flash);
    assert(sg_read_songs() && !sg_store.blocked);
    puts("PASS: other firmware's bytes play without saving, damaged songs still stop");
}
static void check_song_cuts(void)
{
    static uint8_t base[sizeof sg_flash], projects[sizeof host_project_flash];
    unsigned count=0;
    memcpy(projects,host_project_flash,sizeof projects);
    for(unsigned pages=1;pages<=4;pages*=2) {
        for(unsigned pass=0;pass<3;pass++) {
            memset(sg_flash,0xff,sizeof sg_flash);
            unsigned prior=pass==2?SG_ENTRIES/pages:pass;
            for(unsigned i=0;i<prior;i++) {
                assert(sg_read_songs());
                song_change(pages,100+i);
                assert(sg_commit());
            }
            memcpy(base,sg_flash,sizeof base);
            if(pass==2) check_song_rollover(pages,base);
            for(unsigned n=0;n<pages*SG_ENTRY;n++) {
                memcpy(sg_flash,base,sizeof base);
                assert(sg_read_songs() && sg_store.serial==prior);
                song_change(pages,150);
                sg_cut=(int)n;
                assert(!sg_commit());
                sg_cut=-1;
                assert(sg_read_songs() && sg_store.serial==prior);
                if(prior) assert(sg_store.valid && sg_user.place[0].tempo==99+prior);
                else assert(!sg_store.valid);
                song_change(pages,155);
                assert(sg_commit() && sg_read_songs() && sg_store.serial==prior+1);
                assert(sg_user.place[0].tempo==155);
                ++count;
            }
        }
        /* A damaged last save is never downgraded to an empty project
         * or silently replaced by the previous generation. */
        for(unsigned prior=0;prior<=1;prior++) {
            memset(sg_flash,0xff,sizeof sg_flash);
            for(unsigned i=0;i<=prior;i++) {
                assert(sg_read_songs());
                song_change(pages,112+i);
                assert(sg_commit());
            }
            for(unsigned i=0;i<pages;i++) {
                unsigned pos=(prior*pages+i)*SG_ENTRY;
                unsigned faults[]={pos,pos+4,pos+16,pos+SG_ENTRY-1};
                for(unsigned k=0;k<4;k++) {
                    sg_flash[faults[k]]^=1;
                    memcpy(base,sg_flash,sizeof base);
                    assert(!sg_read_songs() && sg_store.blocked);
                    song_change(pages,129);
                    assert(!sg_commit() && !memcmp(base,sg_flash,sizeof base));
                    sg_flash[faults[k]]^=1;
                }
            }
        }
    }
    /* A new write fault cannot be mistaken for a successful save once
     * the original cue expires. Leave the current edit in memory. */
    memset(sg_flash,0xff,sizeof sg_flash); sg_memory_boot();
    assert(sg_prepare()); sg_stop(); play_ms(300);
    sg.tempo=144; sg_sync(); sg_cut=0; play_ms(2600); sg_cut=-1;
    assert(sg_store.blocked && sg_store.changed && sg.tempo==144);
    assert(sg.cue && !strcmp(sg.cue,"NOT SAVED"));
    frame(90);
    sg.cue=0; sg_memory_tick();
    assert(sg.cue && !strcmp(sg.cue,"NOT SAVED") && sg.tempo==144);
    sg_hint("AUDIO LIMITED",-1); play_ms(90);
    assert(sg.cue && !strcmp(sg.cue,"AUDIO LIMITED")); frame(91);
    play_ms(1450); assert(sg.cue && !strcmp(sg.cue,"NOT SAVED"));
    assert(!memcmp(projects,host_project_flash,sizeof projects));
    printf("Retried %u byte cuts across 1/2/4-page journals, damaged songs preserved, JamesOS unchanged.\n",count);
    puts("Repeated partial sector erases, marker cuts and mixed header bits recovered for all three formats.");
    puts("Failed runtime write: current performance kept in memory and NOT SAVED remains visible.");
}
static void check_memory(void)
{
    /* Exercise the same controls and deferred writer as the device. */
    static uint8_t projects[sizeof host_project_flash];
    memcpy(projects,host_project_flash,sizeof projects);
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot();
    assert(sg_prepare());
    tap(BTN_HOME);
    play_ms(800);
    assert(!sg_store.valid && !sg_store.changed);
    unsigned initial_echo=sg.space[0],initial_air=sg.space[1];
    assert(sg.reverb==initial_air);
    tap(BTN_FX); host_encoder[ENC_KNOB4]=3; play_ms(15); tap(BTN_HOME);
    assert(sg.space[1]==initial_air+9 && sg_amb.air==initial_air+9 && sg.reverb==initial_air);
    for(unsigned i=0;i<8;i++) { host_encoder[ENC_KNOB1]=1; play_ms(100); }
    assert(!sg_store.valid && sg.tempo==130);
    tap(BTN_FX);host_encoder[ENC_SELECT]=-28; host_encoder[ENC_KNOB2]=-50; play_ms(15);
    assert(sg.space[1]==initial_air+9 && !sg.reverb && !br_part[1].sound.reverb);
    assert(sg_filter()==36 && br_master.fx.filter==36);
    tap(BTN_SEL); host_encoder[ENC_KNOB2]=-4; play_ms(10);
    tap(BTN_FX); host_encoder[ENC_KNOB1]=2; play_ms(10); tap(BTN_HOME); host_encoder[ENC_KNOB4]=7; play_ms(10);
    tap(BTN_OCT_UP); tap(BTN_HOME);
    tap(BTN_PLAY); tap(BTN_ARP);
    assert(br_playing && sg.performing==SG_COUNTING && !sg.tape.on && !es.mode && !sg.variant);
    vary(); assert(sg.variant==1);
    host_note_pressed=fm1_in.notes=1; play_ms(80); fm1_in.notes=0; play_ms(30);
    host_note_pressed=fm1_in.notes=control_key(3,0);play_ms(64);fm1_in.notes=0;
    play_ms(3250);
    assert(sg.tape.on && br_playing && !sg_store.valid);
    assert(br_master_state.filter==36 && br_master_state.ladder[0].mix==32767);
    tap(BTN_PLAY);
    for(unsigned n=0;sg_store.changed && n<150;n++) play_ms(100);
    assert(sg_store.serial==1 && !sg_store.changed);
    sg_memory_boot(); play_ms(20);
    assert(br_playing && sg.performing==SG_COUNTING && sg.tape.on && !sg.now.played && sg.tempo==130);
    tap(BTN_PLAY);
    assert(sg_filter()==36 && br_master.fx.filter==36);
    assert(br_map_note(2,60)==72 && br_map_note(1,60)==60);
    assert(!sg.reverb && sg.space[1]==initial_air+9);
    assert(sg.mix[1]==80 && sg.space[0]==initial_echo+6 && sg.local[0]==85 && sg.variant==1 && sg.dial.key==6 && sg_octave(0,2)==1);
    sg_scene(1); play_ms(12);
    assert(sg.reverb==68 && sg.space[1]==68);
    assert(sg.tempo==82 && !sg.variant && !sg.tape.on && sg.mix[1]==92 && sg.local[1]==64);
    assert(sg_filter()==64 && br_master.fx.filter==64);
    tap(BTN_FX);host_encoder[ENC_SELECT]=90; play_ms(20);
    assert(sg_filter()==127 && br_master.fx.filter==127);tap(BTN_HOME);
    host_encoder[ENC_KNOB1]=10; play_ms(800);
    assert(sg_store.serial==2 && sg.tempo==92);
    host_encoder[ENC_KNOB1]=-3; play_ms(10);
    host_encoder[ENC_KNOB1]=3; play_ms(800);
    assert(sg_store.serial==2 && !sg_store.changed);
    /* A tap of EDIT opens its page and nothing else. */
    vary(); sg.cue=0; tap(BTN_EDIT);
    assert(sg.page==SG_EDIT && sg.variant==1 && sg.tempo==92 && !sg.cue && !sg.undo);
    tap(BTN_EDIT); assert(!sg.page);
    vary_to(0);
    host_pressed=fm1_in.buttons=1u<<BTN_EDIT; play_ms(900);
    fm1_in.buttons=0; play_ms(30); assert(sg.tempo==92);
    tap(BTN_REC); assert(!sg.pressing && !br_playing);
    host_pressed=fm1_in.buttons=1u<<BTN_EDIT; play_ms(2100);
    fm1_in.buttons=0; play_ms(900);
    assert(sg.tempo==92 && !sg.pressing && !sg_current()->count);
    assert(sg_filter()==127 && br_master.fx.filter==127);
    sg_memory_boot(); play_ms(10);
    assert(sg.dial.scene==1 && sg.tempo==92 && !sg.pressing);
    tap(BTN_PLAY); assert(!br_playing);
    sg_scene(-1); play_ms(10);
    assert(sg.tempo==130 && sg.tape.on && sg.variant && sg.mix[1]==80);
    assert(sg_filter()==36 && br_master.fx.filter==36);
    tap(BTN_FX);host_encoder[ENC_SELECT]=80; play_ms(15);
    assert(sg_filter()==64 && !strcmp(sg.cue,"OPEN"));
    host_encoder[ENC_SELECT]=-90; play_ms(10);
    assert(sg_filter()==0 && !strcmp(sg.cue,"LP 20"));
    assert(!memcmp(projects,host_project_flash,sizeof projects));

    /* Model cuts during an append and sector rollover. Read the old
     * state after each one, then make another successful edit. */
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot();
    for(unsigned i=0;i<24;i++) {
        sg_user.place[0].tempo=100+i;
        assert(sg_commit());
        sg_memory_boot();
        assert(!sg_store.blocked && sg.tempo==100+i && sg_store.serial==i+1);
        if(i==1 || i==6 || i==12 || i==20) {
            sg_cut=i==1?80:1023;
            sg_user.place[0].tempo=199;
            assert(!sg_commit());
            sg_cut=-1;
            sg_memory_boot();
            assert(!sg_store.blocked && sg.tempo==100+i && sg_store.serial==i+1);
        }
    }
    assert(sg_erases>=4);
    sg_flash[sg_store.latest*SG_ENTRY+88]^=1;
    sg_memory_boot(); assert(sg.tempo==122 && sg_store.blocked);
    assert(!sg_commit());
    sg_flash[4]=2;
    sg_memory_boot(); assert(sg_store.blocked);
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_flash[sizeof sg_flash-1]=0x31;
    sg_memory_boot(); assert(sg_store.blocked && !sg_store.valid);
    sg_user.selected=2; sg_changed(); play_ms(1200);
    assert(sg_flash[0]==0xff && sg_flash[sizeof sg_flash-1]==0x31);
    tap(BTN_PLAY); assert(!br_playing);
}
/* A partial pass must leave exactly what the same frozen frame would
 * have drawn on a blank screen. Include the cue and the retained rows. */
static unsigned check_transfer(unsigned elapsed)
{
    static uint16_t actual[240*240];
    fm1_ms+=elapsed;
    ui_test_lcd_pixel_bytes=0;
    unsigned calls=0;
    do {
        sg_draw();
        calls++;
        assert(calls<=6 && !cv_ox && !cv_oy);
    } while(sg.strip);
    unsigned pixels=ui_test_lcd_pixel_bytes/2;
    memcpy(actual,fb,sizeof actual);
    for(unsigned y=0;y<240;y+=40) {
        cv_begin(240,40,SG_INK);
        cv_oy=-(int)y;
        sa_paint_strip(y);
        cv_oy=0;
        cv_blit(0,y);
    }
    if(memcmp(actual,fb,sizeof actual)) {
        for(int i=0;i<240*240;i++)if(actual[i]!=fb[i]) {
            fprintf(stderr,"stale scene %d page %d at %d,%d after %u pixels\\n",
                    sa.scene,sa.page,i%240,i/240,pixels);
            break;
        }
        assert(0);
    }
    return pixels;
}
static void check_transfers(void)
{
    sg.pressing=sg.guide=sg.hand=sg.tape.on=sg.ready=0;
    sg.cue=NULL;
    sg.performing=SG_PLAYING;
    br_playing=sg.live=1;
    for(int scene=0;scene<4;scene++) {
        sg_user.selected=scene;sg_recall();
        for(int page=0;page<=SG_FX;page++) {
            sg.page=page;sg_repaint();
            assert(check_transfer(84)==240*240);
            for(int n=0;n<16;n++) {
                sg.flashes=1u<<(n%16);
                unsigned pixels=check_transfer(84);
                assert(pixels==240*240);
            }
            const char *name=sg_records[scene].name;
            assert(br_widget_text_width_scaled(name,2)+23<179);
            sg_hint(name,-1);
            assert(sa_title_visible());
            check_transfer(10);
            check_transfer(84);
            check_transfer(1401);
            assert(!sg.cue && !sa_title_visible());
            if(page) {
                for(int i=0;i<4;i++) {
                    *sg_control(page,i)^=127;
                    sg.motion[ENC_KNOB1+i]++;
                    sg_hint(sg_label(page,i),-1);
                    assert(check_transfer(10)==240*240);
                    assert(check_transfer(84)==240*240);
                    check_transfer(1401);
                }
                br_part[0].sound.mute^=1;
                check_transfer(84);
                br_part[0].sound.mute^=1;
                check_transfer(84);
            }
            sg_user.filter_offset[scene]^=31;
            assert(check_transfer(84)==240*240);
            /* Interrupt a partially drawn page with the guide, then
             * return to the same page after the guide has overwritten it. */
            fm1_ms+=84;sg_draw();assert(sg.strip);
            sg.guide=1;sg_repaint();assert(check_transfer(1)==240*240);
            sg.guide=0;sg_repaint();assert(check_transfer(1)==240*240);
        }
    }
    /* The four corners and all five strip boundaries were compared above.
     * A held beat must not advance a train on a foreground redraw. */
    unsigned t=sa_picture.t;
    for(int k=0;k<8;k++) {
        sg.dirty=1;
        assert(check_transfer(12)==240*240 && sa_picture.t==t);
    }
}

static unsigned note_pixels(unsigned next,unsigned colour)
{
    unsigned found=0;
    for(unsigned y=203;y<234;y++) for(unsigned x=SA_LEFT+SA_PAGE*next;x<SA_LEFT+SA_PAGE*next+112;x++)
        found+=fb[y*240+x]==sa.ink[colour];
    return found;
}
/* The color of an instrument that is not being played. */
static unsigned other_pixels(unsigned next)
{
    unsigned found=0;
    for(unsigned p=0;p<3;p++) if(p!=sa.player) found+=note_pixels(next,SI_ROLL+p);
    return found;
}
/* Inspect the retained LCD after actual input. The guide and SEL have
 * their own foreground. The running phrase follows Home, Mix, FX and
 * the captured loop without adding a page or losing partial transfers. */
static void check_note_strip(void)
{
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot();
    for(unsigned scene=0;scene<4;scene++) {
        sg_user.selected=scene; sg_defaults(scene); sg_recall(); assert(sg_prepare());
        sg_count_in(1); sg_home(); play_ms(45); sg_repaint(); check_transfer(1);
        assert(sa.notes==1);
        unsigned beat=br_engine_quarter_frames()*1000/44100u;
        for(unsigned i=0;i<4;i++) {
            host_note_pressed=fm1_in.notes=control_key((unsigned[]){4,7,11,9}[i],0);
            play_ms(beat/4);
            fm1_in.notes=0; play_ms(beat/4);
        }
        /* Look at the roll without waiting for the knob names to go. */
        sg_home(); sg.names=0; check_transfer(1);
        assert(sg.hand && sa.notes==2 && note_pixels(0,SI_ROLL+sa.player));
        for(unsigned p=0;p<4;p++) {
            uint16_t hue=swap16(dx_ink(dx_lane[p]));
            assert((sa.ink[SI_ROLL+p]==hue)==(p==sg_lane()));
        }
        play_ms(beat*3);
        sg_repaint(); check_transfer(1);
        assert(sg.hand && sg.now.played==1 && sg.next.played==2 && note_pixels(0,SI_ROLL+sa.player));
        play_ms(beat*4);
        assert(!sg.hand && sg.now.played==2 && sg.ready==2);
        unsigned answers=0;
        for(unsigned page=0;page<=SG_FX;page++) {
            sg_home(); sg.names=0; sg.page=page; check_transfer(1);
            assert(sa.notes==2 && note_pixels(0,SI_ROLL+sa.player));
            answers+=!!other_pixels(0)+!!other_pixels(1);
            for(unsigned i=0;i<4;i++) {
                unsigned pixels=check_transfer(84);
                /* Visitors and foreground shadows now cross these rows. */
                assert(pixels==240*240);
            }
        }
        assert(answers);
        tap(BTN_SEQ); sg_repaint(); check_transfer(1); assert(!sa.notes && sg.hidden);
        tap(BTN_SEQ); sg_home(); check_transfer(1); assert(sa.notes==2);
        sg.guide=1; sg_repaint(); check_transfer(1); assert(!sa.notes);
        sg_home(); check_transfer(1); assert(sa.notes==2);
        sg.names=0; tap(BTN_REC); sg_repaint(); check_transfer(1);
        assert(sg.cued && sa.notes==2 && (note_pixels(0,SI_ROLL+sa.player) || note_pixels(1,SI_ROLL+sa.player)));
        tap(BTN_PLAY); sg_home(); check_transfer(1);
        assert(!br_playing && sg.song==SG_KEPT && sg.cued && sa.notes==2);
    }
    puts("Live and predicted strokes matched full redraws in twelve views and recorded loops");
}
/* Each shelf occupies two complete strips. Changing an instrument should
 * leave the others on the LCD. Compare every update with a full repaint. */
static void check_shelves(void)
{
    br_playing=sg.guide=sg.pressing=sg.finger=0;
    sg.buttons=sg.black=0;
    sg_home();
    /* Compare the actual drawings, without labels or room lighting. */
    uint32_t drawings[SG_SCENES*3*SG_TONES];
    sa_frame();
    for(unsigned n=0;n<SG_SCENES*3*SG_TONES;n++) {
        uint32_t hash=0,paint=0;
        for(int y=0;y<48;y+=40) {
            cv_begin(64,40,SG_INK);
            cv_oy=-y;
            sp_model(0,0,n,0);
            sp_details(0,0,n,0);
            cv_oy=0;
            for(int i=0;i<64*(y?8:40);i++) {
                paint+=cv_px[i]!=swap16(SG_INK);
                hash=hash*31+cv_px[i];
            }
        }
        assert(paint>200);
        for(unsigned i=0;i<n;i++) assert(hash!=drawings[i]);
        drawings[n]=hash;
    }
    for(unsigned scene=0;scene<SG_SCENES;scene++) {
        sg_user.selected=scene;
        sg_recall();
        for(unsigned page=0;page<=SG_FX;page++) {
            sg.page=page;
            sg_repaint();
            assert(check_transfer(84)==240*240);
            /* The shelf comes up over each of the three views, follows
             * every pick on its own lane and leaves by itself. */
            sg_raise_shelf();
            check_transfer(1);
            assert(check_transfer(SG_RISE)==240*240 && sa.rise==SA_POP);
            unsigned start=sg_instrument();
            for(unsigned i=0;i<9;i++) {
                unsigned before=sg_lane();
                sg_turn_tone(1);
                assert(sg_lane()==before && check_transfer(1)==240*240);
                assert(sg_instrument()%3==(start+i+1)%3);
                assert(sa_update.choice==sg_instrument()%3 && sa.player==before && sa.rise==SA_POP);
            }
            assert(sg_shelves() && sg.page==page);
            check_transfer(SG_HOLD-1); assert(sa.rise==SA_POP);
            check_transfer(SG_FALL/2); assert(sa.rise && sa.rise<SA_POP);
            check_transfer(SG_FALL); assert(!sa.rise && !sg_shelves() && sg.page==page);
            sg_raise_shelf(); check_transfer(40); assert(sa.rise);
            sg_home();
            assert(check_transfer(1)==240*240 && !sa.rise && !sg.page);
        }
    }
}
/* Recreate the four independent training sets directly from the old
 * arrangement decoder. The live one-bar scores are never training inputs. */
static void export_scores(void)
{
    for(unsigned i=0;i<SG_SCENES;i++) for(unsigned n=0;n<32;n++) {
        sg_bar b={.scene=i,.bar=n,.key=6,.weight=72,.drift=37};
        sg_write(&b,0);
        for(unsigned t=0;t<16;t++) {
            printf("%u %u %u %u %u",i,n,t,sg_records[i].tonic,sg_harmony(b.recipe));
            for(unsigned p=0;p<3;p++)
                printf(" %u %u",(unsigned)BR_STEP_NOTE(br_part[p].step[t]),br_seq_synth_length[p][t]);
            printf(" %u\n",(unsigned)br_part[3].step[t]);
        }
    }
}

/* Input for tools/train_signe_exchange.py --check. Passes actual timestamps,
 * including several attacks on the same step, through the deployed model. */
static void export_exchanges(void)
{
    unsigned count;
    while(scanf("%u",&count)==1) {
        assert(count && count<=SG_STRIKES);
        sg_phrase take={.count=count};
        unsigned bar=0;
        for(unsigned i=0;i<count;i++) {
            unsigned t,n,g;
            assert(scanf("%u %u %u",&t,&n,&g)==3 && t<65536 && n<16 && g && g<256);
            if(!i) take.first=(t>>8)&15;
            take.hit[i]=(sg_hit){(t>>8)-take.first,t&255,n,g};
            bar=t>>12;
        }
        for(unsigned scene=0;scene<4;scene++) {
            sg_gesture g=sg_listen(&take,bar,scene);
            printf("%u %u %d %u %u %u\n",g.count,g.entry,g.rise,g.gate,g.late,g.room);
        }
    }
}

static void export_timing(int touch)
{
    unsigned scene,lane,index,count;
    while(scanf("%u %u %u %u",&scene,&lane,&index,&count)==4) {
        assert(scene<4 && lane<3 && index<count && count<=SG_STRIKES);
        unsigned accents=0;
        if(!touch) assert(scanf("%u",&accents)==1);
        sg_phrase p={.count=count};
        unsigned first=0;
        for(unsigned j=0;j<count;j++) {
            unsigned t,k,gate=1;
            assert(scanf("%u %u",&t,&k)==2 && t<65536 && k<16);
            if(touch) assert(scanf("%u",&gate)==1 && gate && gate<=255);
            if(!j) { first=t>>8; p.first=first&15; }
            p.hit[j]=(sg_hit){(t>>8)-first,t&255,k,gate};
        }
        printf("%u\n",touch?sg_brush(&p,index,scene,lane):sg_resolve(&p,index,scene,lane,accents));
    }
}

static sg_bar exchange_bar(sg_phrase take,unsigned scene,unsigned lane,unsigned cursor,unsigned drift)
{
    sg_user.selected=scene;
    sg_user.kept[scene]=(lane+1)%3;
    sg.hand=0;
    sg.tape=(sg_line){.on=1};
    sg.take=take;
    sg.accents=0;
    sg.cursor=cursor;
    sg_bar b={.scene=scene,.key=6,.weight=72,.drift=drift};
    sg_pattern(&b.recipe,0);
    sg_reply(&b);
    assert(!memcmp(&take,&sg.take,sizeof take));
    return b;
}

static void check_placement(void)
{
    /* Same finger error in three musical settings. A beat invites
     * help, a laid-back line and a triplet establish their own time. */
    for(unsigned scene=0;scene<4;scene++) for(unsigned lane=0;lane<3;lane++) {
        sg_phrase p={.count=1,.hit={{0,42,4,20},{2,42,5,19},{4,42,6,26}}};
        unsigned solo=sg_resolve(&p,0,scene,lane,0);
        assert(solo>0 && solo<=13);
        uint8_t reply[4];
        sg_probe_answer(12+3*scene+lane,reply);
        assert(reply[1]>0 && reply[1]<reply[0] && reply[0]<reply[2] && reply[2]==65);
        assert(reply[3]==1);
        p.count=3;
        assert(sg_resolve(&p,0,scene,lane,0)>=34);
        for(unsigned i=0;i<3;i++) p.hit[i].phase=214;
        assert(sg_resolve(&p,0,scene,lane,0)<=216);
        p.count=1;
        assert(sg_resolve(&p,0,scene,lane,0)>=240);
        p=(sg_phrase){.count=4,.hit={{0,0,4,16},{1,85,5,16},{2,171,6,16},{4,0,7,16}}};
        for(unsigned i=0;i<4;i++)
            assert(sg_distance(sg_resolve(&p,i,scene,lane,0),p.hit[i].phase)<=8);
        /* Preserve the order of rolls for every pair in one cell. */
        p.count=2;
        for(unsigned a=0;a<255;a++) for(unsigned b=a+1;b<256;b++) {
            p.hit[0].phase=a; p.hit[1]=(sg_hit){0,b,8,2};
            unsigned x=sg_resolve(&p,0,scene,lane,0),y=sg_resolve(&p,1,scene,lane,0);
            assert(x<y && y<=255 && 3*(y-x)>=b-a);
        }
    }
    puts("Placement preserved repeated timing, triplets and every pair of in-step attacks");
}

static void check_player_input(void)
{
    check_placement();
    /* Exactly the same gap and landing. Repeating the turn changes
     * the evidence. A fresh pass must now include both ornaments. */
    for(unsigned sc=0;sc<4;sc++) for(unsigned lane=0;lane<3;lane++) {
        sg_phrase p={.count=2,.hit={{0,240,5,1},{1,0,6,22},{4,240,8,1},{5,0,9,20}}};
        assert(sg_brush(&p,0,sc,lane));
        p.count=4;
        assert(!sg_brush(&p,0,sc,lane) && !sg_brush(&p,2,sc,lane));
        sg_bar answer=exchange_bar(p,sc,lane,0,37);
        assert(sg_heard.count==4 && answer.played==2 && !memcmp(&p,&sg.take,sizeof p));
        p.hit[0].step=1; p.hit[0].phase=0;
        assert(!sg_brush(&p,0,sc,lane));
        p.hit[0]=(sg_hit){0,0,5,2}; p.hit[1]=(sg_hit){0,28,6,12};
        assert(!sg_brush(&p,0,sc,lane));
        p=(sg_phrase){.count=5,.hit={
            {0,213,1,1},{0,213,3,1},{0,213,5,1},{0,213,7,1},{0,218,8,22}}};
        exchange_bar(p,sc,lane,0,37);
        assert(sg_heard.count==5 && sg_heard.hit[3].phase<sg_heard.hit[4].phase);
        for(unsigned j=1;j<=3;j++) assert(sg_heard.hit[j].phase==sg_heard.hit[0].phase);
    }
    /* A 1/8-step brush before the downbeat, a wildly high weak note
     * between two longer tones, a real syncopation and a held leap. */
    sg_phrase raw={.count=7,.hit={
        {0,228,6,2},{1,4,7,17},{3,129,15,2},{5,6,8,21},
        {7,95,9,3},{9,128,1,33},{13,201,8,14}}};
    sg_bar reply=exchange_bar(raw,0,2,0,37);
    assert(sg_heard.count==raw.count);
    for(unsigned i=0;i<raw.count;i++) {
        sg_hit placed=raw.hit[i];
        placed.phase=sg_placed(i);
        assert(!memcmp(&sg_heard.hit[i],&placed,sizeof placed));
    }
    assert(reply.pitch[0] && reply.pitch[3]);
    sg.tape.round=sg_phrase_bars();
    reply=(sg_bar){.scene=0,.key=6,.weight=72,.drift=37};
    sg_pattern(&reply.recipe,0);
    sg_reply(&reply);
    assert(sg_heard.count==5 && !reply.pitch[0] && !reply.pitch[3]);
    assert(reply.pitch[1] && reply.pitch[5] && reply.pitch[7] && reply.pitch[9]);
    sg_write(&reply,0); sg_stage(0,&reply.recipe,sg.cursor);
    unsigned played[]={1,3,4,5,6};
    for(unsigned j=0;j<5;j++) {
        sg_hit h=raw.hit[played[j]];
        assert(sg_hits[0][2][j].step==h.step && sg_hits[0][2][j].phase==sg_resolve(&raw,played[j],0,2,0) &&
            sg_hits[0][2][j].gate==h.gate && sg_hits[0][2][j].note==50+sg_pitch(h.note));
    }
    assert(sg_hits[0][2][5].step==255);
    assert(!memcmp(&sg.take,&raw,sizeof raw));
    /* A deliberate pair is still a pair, even inside a single step.
     * Neither a lone short tap nor a whole clipped run loses a note. */
    sg.take=(sg_phrase){.count=4,.hit={{0,21,5,1},{0,56,6,2},{1,128,13,2},{5,4,5,19}}};
    sg_phrase_view(0,sg.tape.round); assert(sg_heard.count==4);
    sg.take.count=1; sg_phrase_view(0,sg.tape.round); assert(sg_heard.count==1);
    /* Every repeat starts in the same pocket. The live and Drift 0
     * versions still carry the original positions. */
    sg_phrase line={.count=5,.hit={{0,8,4,17},{2,70,5,7},{5,14,9,10},{9,168,7,30},{12,226,4,23}}};
    for(unsigned scene=0;scene<4;scene++) for(unsigned lane=0;lane<3;lane++) {
        sg_bar first=exchange_bar(line,scene,lane,0,37);
        sg.hand=sg.finger=1;
        sg_bar live=first;
        sg_reply(&live);
        assert(!memcmp(&sg_heard,&line,2+line.count*sizeof(sg_hit)));
        sg.hand=sg.finger=0;
        unsigned changed=0,rhythm=0;
        for(unsigned pass=0;pass<32;pass++) {
            sg.tape.round=pass*sg_phrase_bars();
            sg_bar turn={.scene=scene,.key=6,.weight=72,.drift=37};
            sg_pattern(&turn.recipe,0);
            sg_reply(&turn);
            changed+=!!memcmp(first.pitch,turn.pitch,16);
            assert(turn.pitch[0]==first.pitch[0] && turn.pitch[12]==first.pitch[12]);
            assert(!memcmp(first.gate,turn.gate,16));
            for(unsigned k=0;k<line.count;k++) {
                assert(sg_heard.hit[k].phase==sg_placed(k));
            }
            assert(!memcmp(first.pitch,turn.pitch,16));
            assert(!memcmp(&line,&sg.take,sizeof line));
            sg_write(&turn,0);
            sg_bar still={.scene=scene,.key=6,.weight=72,.drift=0};
            sg_pattern(&still.recipe,0);
            sg_reply(&still);
            assert(!memcmp(still.pitch,first.pitch,16) && !still.feel);
            assert(!memcmp(&sg_heard,&line,2+line.count*sizeof(sg_hit)));
            for(unsigned k=0;k<line.count;k++)
                assert(still.phase[line.hit[k].step]==(15*line.hit[k].phase+128)/256);
            sg_write(&still,1);
            for(unsigned i=0;i<16;i++) {
                assert((br_part[3].step[i]&3)==(br_part[3].step[16+i]&3));
                if(br_part[3].step[i]!=br_part[3].step[16+i] ||
                   memcmp((const void*)br_seq_kit_velocity[i],(const void*)br_seq_kit_velocity[16+i],4))
                    ++rhythm;
            }
        }
        assert(!changed && rhythm);
    }
    puts("Selective listening and variation passed for all four places and three lanes");
}
static void sg_test_midi(unsigned status,unsigned key,unsigned velocity)
{
    mq[mq_w&63][0]=status;
    mq[mq_w&63][1]=key;
    mq[mq_w&63][2]=velocity;
    ++mq_w;
    play_ms(3);
    assert(mq_w==mq_r);
}
static void assert_empty_score(void)
{
    for(unsigned b=0;b<SG_BARS;b++) assert(!sg_count_bar[b]);
    for(unsigned p=0;p<4;p++) for(unsigned i=0;i<64;i++) {
        assert(!br_part[p].step[i]);
        if(p<3) assert(!br_seq_synth_length[p][i] && !sg_step_phase[p][i]);
    }
}
static void assert_count_only(void)
{
    assert(br_playing && sg.performing==SG_COUNTING && !sg.pressing && !sg.hand &&
           !sg.touched && !sg.size && !sg.ready);
    for(unsigned b=0;b<SG_BARS;b++) assert(sg_count_bar[b]);
    for(unsigned i=0;i<64;i++) {
        for(unsigned p=0;p<3;p++)
            assert(!br_part[p].step[i] && !br_seq_synth_length[p][i] && !sg_step_phase[p][i]);
        assert(br_part[3].step[i]==((i&3)?0:4));
        if(!(i&3)) assert(!br_seq_kit_micro[i][2] && br_seq_kit_velocity[i][2]>0 &&
                           br_seq_kit_velocity[i][2]<90);
    }
}
static void assert_first_beat(void)
{
    assert(sg.performing==SG_PLAYING && sg.now.feel==SG_TIME);
    for(unsigned i=0;i<64;i++) {
        assert(br_part[3].step[i]==((i&3)?0:i==4?5:4));
        for(unsigned p=0;p<3;p++) assert(!br_part[p].step[i]);
    }
}
/* Verify sample timing for a hit scheduled near the end of a DMA block. The start of that
 * block must remain silent until the attack. */
static void check_count_audio(void)
{
    unsigned latest=0, hits=0;
    for(unsigned scene=0;scene<4;scene++) {
        const unsigned tempos[]={60,sg_records[scene].tempo,121,220};
        for(unsigned pass=0;pass<4;pass++) {
            sg_user.selected=scene; sg_defaults(scene); sg_recall();
            sg.tempo=tempos[pass];
            assert(sg_prepare());
            sg_count_in(1);
            /* Isolate the soft answer on the last beat so the hat
             * cannot hide an early or missing kick. */
            sg_count_beat(scene,28,1);
            br_part[3].step[28]=1;
            unsigned q=br_engine_quarter_frames(), heard=0;
            assert(q==44100u*60/tempos[pass]);
            for(unsigned frame=0;heard<8;frame+=BR_BLOCK) {
                int32_t buf[2*BR_BLOCK]={0};
                app_audio(buf,BR_BLOCK);
                int expected=(int)(heard*q)-(int)frame;
                if(expected>2*(int)BR_BLOCK) continue;
                for(unsigned i=0;i<BR_BLOCK;i++) {
                    int delta=(int)i-expected;
                    if(delta< -(int)BR_BLOCK) continue;
                    assert(delta<64);
                    if(abs(buf[2*i])+abs(buf[2*i+1])<96) continue;
                    assert(delta>=0);
                    if((unsigned)delta>latest) latest=delta;
                    ++heard; ++hits;
                    break;
                }
            }
            sg_stop();
        }
    }
    printf("Count: %u rendered attacks, none early, latest %u samples after the clock\n",hits,latest);
}
/* Enter just after every sixteenth in a four-bar cycle. Keep the
 * existing clock, including pickups over the wrap and fractional
 * attacks, and reproduce the drummer from the actual recorded bar. */
static void check_pickups(void)
{
    for(unsigned scene=0;scene<4;scene++) {
        sg_user.selected=scene; sg_defaults(scene); sg_recall(); assert(sg_prepare());
        for(unsigned i=0;i<16;i++) {
            tap_clean(); assert_count_only();
            unsigned at=scene*16+i, timeout=15000;
            while((sg.pos!=at || !br_record_position[0].duration ||
                   br_record_position[0].elapsed*3<br_record_position[0].duration) &&
                  --timeout) play_ms(1);
            assert(timeout);
            unsigned before=br_engine_record_clock(0);
            host_note_pressed=fm1_in.notes=control_key(7-(i&1),0); play_ms(6);
            assert(sg.take.first==i && sg.take.count==1 && sg.pos==at);
            assert(sg.take.hit[0].phase>50 && sg.take.hit[0].phase<130);
            /* Only the quarter-note count was audible, even when a
             * full arrangement would put another voice on this step. */
            assert(sg.accents==(sg_written(scene,sg_lane(),i)^!(i&3)));
            assert(br_engine_record_clock(0)-before<600);
            unsigned beat=((at|3)+1)&63;
            assert(br_part[3].step[beat]==5);
            fm1_in.notes=0; play_ms(6);
            while(sg.pos!=beat && --timeout) play_ms(1);
            assert(timeout && br_part[3].step[beat]==5 && br_step_pos[3]==beat);
            assert(sg.now.feel==(i>=12?SG_CARRY:SG_TIME));
            sg_clip clip; sg_detail clip_info; sg_pack_bar(&clip,&clip_info,&sg.now);
            sg_bar decoded=sg_unpack_bar(&clip,clip_info);
            unsigned spare=beat^32;
            sg_write(&decoded,spare>>4);
            assert(br_part[3].step[spare]==5);
            for(unsigned l=0;l<=2;l+=2)
                assert(br_seq_kit_velocity[spare][l]==br_seq_kit_velocity[beat][l]);
            tap_clean(); assert(!br_playing); assert_empty_score();
        }
    }
    puts("64 live pickups kept their phase, next kick and loop across wrap");
}
static void check_count_in(void)
{
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot(); audible=0; play_ms(100);
    assert(sg.live && audible);
    assert_count_only();
    play_ms(10300);
    assert_count_only();
    assert(!sg_store.changed && !sg_store.serial && !sg.take.count);
    tap(BTN_REC); assert(!sg_current()->count && !sg.cued);
    assert_count_only();
    tap(BTN_PLAY); assert(!br_playing); assert_empty_score();
    unsigned white=control_key(7,0);
    for(unsigned scene=0;scene<4;scene++) {
        if(scene) { sg_scene(1); play_ms(10); }
        assert(sg.now.scene==scene && !br_playing);
        for(unsigned lane=0;lane<3;lane++) {
            tap(BTN_HOME); host_encoder[ENC_PRESETS]=1; play_ms(10);
            assert(sg_lane()==lane);
            tap(lane==0?BTN_SEL:lane==1?BTN_FX:BTN_HOME);
            tap(BTN_PLAY);assert_count_only();tap(BTN_PLAY);tap(BTN_REC);
            host_note_pressed=fm1_in.notes=control_key(2,1); play_ms(30);
            fm1_in.notes=0; play_ms(20);
            sg_test_midi(0xfa,0,0);sg_test_midi(0xfb,0,0);
            assert(!br_playing && !sg.pressing && !sg.cued);
            assert_empty_score();
            /* STOP and a fresh note on the very same scan. Releasing
             * STOP while the note is still down is not another note. */
            fm1_in.buttons=host_pressed=1u<<BTN_PLAY;
            host_note_pressed=fm1_in.notes=white; play_ms(20);
            fm1_in.buttons=0;host_released=1u<<BTN_PLAY;
            play_ms(30); assert(!br_playing);
            fm1_in.notes=0; play_ms(10);
            audible=0;
            host_note_pressed=fm1_in.notes=white; play_ms(90);
            assert(br_playing && audible && sg.hand && sg.finger==8);
            assert(sg.take.count==1 && sg.take.first==0 && !sg.take.hit[0].phase);
            assert(sg_filter()==64);
            assert_first_beat();
            tap_clean(); play_ms(44);
            assert(!br_playing && !sg.hand && !sg.finger && !sg.note[7]);
            assert_empty_score();
            fm1_in.notes=0;play_ms(10);
            unsigned channel=br_midi_channels[lane]-1;
            sg_test_midi(0x90+channel,66,0);
            assert(!br_playing);
            sg_test_midi(0x90+channel,66,95);
            assert(!br_playing && !sg.finger && !br_live_count[lane]);
            sg_test_midi(0x80+channel,66,0);
            assert(!br_playing);
        }
    }
    sg_scene(1);play_ms(30);
    /* An isolated note may get a single answer. It cannot vamp forever. */
    host_note_pressed=fm1_in.notes=white; play_ms(100);
    fm1_in.notes=0; play_ms(1500);
    unsigned notes=0;
    for(unsigned i=0;i<64;i++) {
        assert(!br_part[0].step[i] && !br_part[2].step[i]);
        assert(br_part[3].step[i]==((i&3)?0:i==4?5:4));
        notes+=!!br_part[1].step[i];
    }
    assert(notes==1);
    play_ms(900);
    assert(!sg.finger); assert_count_only();
    /* Deliberately holding a chord brings support on the next bar. */
    host_note_pressed=fm1_in.notes=white|control_key(10,0)|control_key(12,0);
    play_ms(2700);
    assert(br_playing && sg.finger && sg.take.count==3);
    assert(sg.now.feel==SG_SUPPORT && sg.next.feel>=SG_GROUP);
    assert(sg.take.hit[0].gate==sg.take.hit[2].gate && sg.take.hit[1].gate==sg.take.hit[2].gate);
    fm1_in.notes=0;play_ms(1800);
    assert(br_playing && sg.performing==SG_PLAYING && sg.now.feel>=SG_GROUP);
    tap_clean(); assert_empty_score();
    host_note_pressed=fm1_in.notes=white;play_ms(80);
    fm1_in.notes=0;play_ms(242);
    host_note_pressed=fm1_in.notes=control_key(10,0);play_ms(80);
    fm1_in.notes=0;play_ms(1900);
    assert(br_playing && sg.now.played==1 && sg_opening(sg.now.feel));
    play_ms(2030);
    assert(br_playing && sg.now.played==2 && sg_opening(sg.now.feel));
    for(unsigned i=0;i<64;i++) assert(!br_part[0].step[i] && (br_part[3].step[i]&6)==((i&3)?0:4));
    tap(BTN_FX);tap(BTN_HOME);
    assert(br_playing && sg.take.count==2 && !sg.page);
    host_note_pressed=fm1_in.notes=white;play_ms(40);
    sg_scene(1);play_ms(20);
    assert(br_playing && !sg.cued && !sg.finger);
    assert_count_only(); tap(BTN_PLAY);
    fm1_in.notes=0;play_ms(20);
    assert_empty_score();
    /* PLAY and the first note can both precede the next audio
     * interrupt. No old event, position or partial bar survives. */
    host_note_pressed=fm1_in.notes=white; play_ms(72);
    fm1_in.notes=0; play_ms(225);
    host_note_pressed=fm1_in.notes=control_key(8,0);play_ms(110);
    fm1_in.notes=0;play_ms(300);
    assert(sg.pos>0 && br_transport_prev);
    fm1_in.buttons=1u<<BTN_PLAY;
    sg_input(1u<<BTN_PLAY,0,0);assert(!br_playing);
    fm1_in.buttons=0;
    int32_t samples[512]={0};
    app_audio(samples,256);
    memset(samples,0,sizeof samples);
    sg_count_in(1);
    sg_input(0,white,white);
    assert(br_playing && sg.take.count==1 && sg.take.first==0);
    app_audio(samples,256);
    for(unsigned p=0;p<4;p++) assert(br_step_pos[p]==0 && br_seq_frames[p]==br_seq_frames[0]);
    assert(br_live_count[sg_lane()] && !sg.take.hit[0].phase);
    fm1_in.notes=white;play_ms(15);fm1_in.notes=0;play_ms(10);
    /* A down edge while HOME is showing the guide is still a STOP. */
    fm1_in.buttons=host_pressed=1u<<BTN_HOME;
    play_ms(SG_GUIDE_MS+21);assert(sg.guide && br_playing);
    fm1_in.buttons|=1u<<BTN_PLAY;
    host_pressed=1u<<BTN_PLAY;
    play_ms(10);assert(!br_playing && !sg.guide);
    sg_test_midi(0x92,64,86);
    assert(!br_playing && !br_midi_route_held(&br_midi_routes,3,64));
    host_released=fm1_in.buttons;fm1_in.buttons=0;play_ms(20);
    assert(sg.song==SG_KEPT); clear_stopped();
    assert_empty_score();
    /* No destination can start a voice from the cable. */
    sg_test_midi(0x91,61,104);assert(!br_playing && !br_live_count[1]);
    sg_test_midi(0x81,61,0);
    /* A phrase introduced by hand progresses through sparse support
     * and a complete answer. Both stages must print the same way in REC. */
    for(unsigned scene=0;scene<4;scene++) {
        sg_user.selected=scene;sg_defaults(scene);sg_recall();assert(sg_prepare());
        for(unsigned lane=0;lane<3;lane++) {
            host_encoder[ENC_PRESETS]=1;play_ms(11);assert(sg_lane()==lane);
            for(unsigned j=0;j<3;j++) {
                host_note_pressed=fm1_in.notes=control_key(5+2*j,0); play_ms(71);
                fm1_in.notes=0; play_ms(227);
            }
            assert(sg.pos<16 && sg.now.feel==SG_TIME && sg.take.count==3);
            for(unsigned stage=1;stage<=2;stage++) {
                unsigned timeout=4100;
                while(sg.pos<stage*16 && --timeout) play_ms(1);
                assert(timeout && br_playing && sg.now.played==stage);
                if(stage==1) assert(sg.now.feel==SG_SUPPORT);
                else assert(sg.now.feel>=SG_GROUP);
                sg_clip encoded;
                sg_detail encoded_info; sg_pack_bar(&encoded,&encoded_info,&sg.now);
                sg_bar decoded=sg_unpack_bar(&encoded,encoded_info);
                sg_write(&decoded,3);
                int onset=0;
                for(unsigned i=0;i<16;i++) {
                    unsigned at=16*stage+i;
                    for(unsigned p=0;p<4;p++)
                        assert(br_part[p].step[at]==br_part[p].step[48+i]);
                    if(br_part[3].step[at]) ++onset;
                }
                assert(onset>0 && (stage==2 || onset==4));
            }
            tap_clean();tap(BTN_PLAY);assert_count_only();
            tap(BTN_PLAY);assert(!br_playing);assert_empty_score();
        }
    }
    puts("Kit-only count, all parts and places, lone touch, chord, duet and STOP passed");
    check_count_audio();
    check_pickups();
}
/* Compare the actual ring slots to what enters playback. Replanning
 * never ages a phrase, spends a variation or writes in the sounding bar. */
/* Lead into the downbeat with a single tap. The planned reply may
 * cross the bar line once. It cannot repeat the pickup or ignore
 * someone starting a phrase in the space it had picked. */
static void check_last_beat(void)
{
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot(); sg_stop();
    unsigned count=0;
    for(unsigned scene=0;scene<4;scene++) {
        sg_user.selected=scene; sg_defaults(scene); sg_recall(); assert(sg_prepare());
        for(unsigned lane=0;lane<3;lane++) {
            sg_turn_lane(1); assert(sg_lane()==lane);
            for(unsigned step=12;step<=15;step++) {
                sg_count_in(1);
                unsigned timeout=9000;
                while(sg.pos!=step && --timeout) play_ms(1);
                assert(timeout);
                host_note_pressed=fm1_in.notes=control_key(7,0);
                play_ms(26); fm1_in.notes=0; play_ms(14);
                assert(sg.ready==2 && sg.next.twist[0]>=SG_TURN && (sg.next.bar&15));
                unsigned at=sg.next.twist[1]>>4, p=lane==2?1:2;
                assert(at>=step-11 && at<12 && sg.next.feel==SG_CARRY);
                assert(br_part[3].step[16]==5 && br_part[p].step[16+at]);
                unsigned attacks=0;
                /* The fourth block is scratch until the clock rolls. */
                for(unsigned t=0;t<48;t++) for(unsigned j=0;j<3;j++) attacks+=!!br_part[j].step[t];
                assert(attacks==1);
                while(sg.pos!=16 && --timeout) play_ms(1);
                assert(timeout && sg.now.twist[0]>=SG_TURN);
                for(unsigned t=32;t<64;t++) for(unsigned j=0;j<3;j++) assert(!br_part[j].step[t]);
                if(step&1) {
                    host_note_pressed=fm1_in.notes=control_key(10,0); play_ms(12);
                    assert(!br_part[p].step[16+at] && sg.now.twist[0]==SG_PATTERN);
                    fm1_in.notes=0; play_ms(22);
                } else {
                    while(sg.performing!=SG_COUNTING && --timeout) play_ms(1);
                    assert(timeout);
                    assert_count_only();
                }
                sg_stop(); ++count;
            }
        }
    }
    printf("%u last-beat taps made room for the downbeat and yielded on new input\n",count);
}

static void check_sections(void)
{
    unsigned decisions=0;
    for(unsigned s=0;s<SG_SCENES;s++) {
        sg_bar start={.scene=s,.key=6,.weight=72,.drift=37};
        sg_pattern(&start.recipe,0);
        unsigned choice[2][4]={{0}};
        for(unsigned colour=0;colour<256;colour++) for(unsigned held=0;held<2;held++) {
            sg_bar now={.feel=SG_SUPPORT};
            unsigned away=0,full=0;
            for(unsigned t=1;t<=512;t++) {
                sg_bar b=start;
                sg_section(&b,&now,held?2:6,held?64:12,colour);
                unsigned section=b.detail.form>>2,from=now.detail.form>>2;
                assert(section<4 && (b.detail.form&3)==(t&3));
                assert(b.clock==(t<255?t+1:128+((t+1)&127)));
                if(t<4) assert(section==SG_LIFT);
                else if(t<8) assert(section==SG_FULL);
                else if(t==8) {
                    assert(section!=SG_FULL);
                    choice[held][section]++;
                }
                if(t>=4 && (t&3)) assert(from==section);
                if(!(t&3)) {
                    assert(sg_transitions[s][from][section]);
                    if(from==SG_LIFT) assert(section==SG_FULL);
                    if(section==SG_FULL) { away=0; ++full; }
                    else { full=0; ++away; }
                    assert(full<=2 && away<=3);
                    ++decisions;
                }
                now=b;
            }
        }
        assert(choice[0][SG_RHYTHM]>choice[1][SG_RHYTHM]);
        assert(choice[1][SG_VOICES]>choice[0][SG_VOICES]);
        sg_bar plain=start;
        plain.drift=0;
        sg_section(&plain,&start,6,12,109);
        assert(!plain.clock && plain.detail.form==(s==SG_TRAIN?1:0));
        unsigned drums[16]={0};
        for(unsigned form=0;form<16;form++) {
            sg_bar b=start;
            b.feel=SG_GROUP|2; b.detail.form=form;
            sg_write(&b,0);
            for(unsigned j=0;j<16;j++)
                drums[form]+=__builtin_popcount(br_part[3].step[j]&15u);
            for(unsigned p=0;p<3;p++) {
                sg_blank_line(&b,p);
                b.pitch[5]=sg_performance(p,sg_tonic(&b.recipe,p)+7);
                b.gate[5]=255; b.detail.extra=62;
                sg_write(&b,1);
                sg_clip clip; sg_detail d; sg_pack_bar(&clip,&d,&b);
                sg_bar replay=sg_unpack_bar(&clip,d);
                sg_write(&replay,2);
                assert(br_seq_synth_length[p][21]==503);
                for(unsigned k=0;k<4;k++) for(unsigned i=0;i<16;i++) {
                    assert(br_part[k].step[16+i]==br_part[k].step[32+i]);
                    if(k<3) assert(br_seq_synth_length[k][16+i]==br_seq_synth_length[k][32+i]);
                    if(k==p) assert(!!br_part[k].step[16+i]==(i==5));
                    else assert(br_part[k].step[16+i]==br_part[k].step[i]);
                }
            }
            b.weight=0;
            sg_write(&b,0);
            for(unsigned j=0;j<16;j++) assert(!br_part[3].step[j]);
        }
        assert(drums[0]>drums[8] && drums[0]>drums[12]);
        assert(drums[4]!=drums[0] || s==SG_WOODS);
        /* The three other sections each have several orchestrations. A
         * saved bar gives back its own. The lift gets louder bar by
         * bar and the kit stays silent with the KIT fader down. */
        for(unsigned section=SG_RHYTHM;section<=SG_LIFT;section++) {
            uint32_t seen[15]; unsigned kinds=0;
            for(unsigned v=1;v<16;v++) {
                uint32_t mark=0; unsigned peak[4]={0};
                for(unsigned phase=0;phase<4;phase++) {
                    sg_bar b=start;
                    sg_pattern(&b.recipe,v);
                    b.feel=SG_GROUP|2; b.detail.form=4*section+phase;
                    sg_write(&b,0);
                    sg_clip clip; sg_detail d; sg_pack_bar(&clip,&d,&b);
                    sg_bar replay=sg_unpack_bar(&clip,d);
                    sg_write(&replay,1);
                    for(unsigned i=0;i<16;i++) {
                        unsigned kit=br_part[3].step[i]&15u;
                        assert(kit==(br_part[3].step[16+i]&15u));
                        mark=mark*33+kit;
                        for(unsigned p=0;p<3;p++) {
                            assert(br_part[p].step[i]==br_part[p].step[16+i]);
                            mark=mark*33+!!br_part[p].step[i];
                        }
                        for(unsigned l=0;l<4;l++) {
                            assert(br_seq_kit_velocity[i][l]==br_seq_kit_velocity[16+i][l]);
                            assert(br_seq_kit_velocity[i][l]<=127);
                            if((kit>>l&1) && br_seq_kit_velocity[i][l]>peak[phase])
                                peak[phase]=br_seq_kit_velocity[i][l];
                        }
                    }
                }
                if(section==SG_LIFT) assert(peak[0]<peak[3] && peak[1]<=peak[3]);
                unsigned k=0;
                while(k<kinds && seen[k]!=mark) k++;
                if(k==kinds) seen[kinds++]=mark;
            }
            printf("%s section %u has %u orchestrations\n",sg_records[s].name,section,kinds);
            assert(kinds>=(s==SG_TRAIN && section==SG_VOICES?2:4));
        }
        printf("%s first change across 256 lines, rhythm %u busy/%u held, voices %u busy/%u held\n",
            sg_records[s].name,choice[0][1],choice[1][1],choice[0][2],choice[1][2]);
    }
    printf("%u four-bar choices with a bounded lift, return and stable hand\n",decisions);
}
static void check_horizon(void)
{
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot();
    unsigned checked=0;
    for(unsigned scene=0;scene<4;scene++) {
        sg_user.selected=scene; sg_defaults(scene); sg_recall(); assert(sg_prepare());
        for(unsigned lane=0;lane<3;lane++) {
            sg_turn_lane(1); assert(sg_lane()==lane);
            for(unsigned k=0;k<3;k++) {
                host_note_pressed=fm1_in.notes=control_key(5+k,0);
                play_ms(42);
                assert(sg.ready==2 && sg.hand && !sg.tape.round && !sg.cursor);
                fm1_in.notes=0; play_ms(155);
            }
            assert(sg.next.feel==SG_SUPPORT && sg.ahead.feel>=SG_GROUP);
            sg_phrase source=sg.take;
            for(unsigned pass=0;pass<12;pass++) {
                unsigned here=sg.pos>>4;
                assert(sg.ready==2);
                sg_bar first=sg.next,second=sg.ahead;
                unsigned turn=sg.tape.round,cursor=sg.cursor;
                uint32_t steps[4][16];
                unsigned slot=(here+2)&3;
                for(unsigned p=0;p<4;p++)
                    memcpy(steps[p],(const void *)&br_part[p].step[16*slot],sizeof steps[p]);
                sg_plan();
                assert(sg.tape.round==turn && sg.cursor==cursor && sg.ready==2);
                assert(!memcmp(&first,&sg.next,sizeof first) && !memcmp(&second,&sg.ahead,sizeof second));
                for(unsigned p=0;p<4;p++) br_step_pos[p]=16*((here+1)&3);
                sg_tick();
                assert(sg.ready==2 && sg.tape.round==(uint8_t)(turn+(first.played==2)));
                assert(!memcmp(&sg.now,&first,sizeof first) && !memcmp(&sg.next,&second,sizeof second));
                for(unsigned p=0;p<4;p++)
                    assert(!memcmp(steps[p],(const void *)&br_part[p].step[16*slot],sizeof steps[p]));
                assert(!memcmp(&source,&sg.take,sizeof source));
                ++checked;
            }
            /* A change on the last sixteenth replaces both waiting
             * bars. In particular it must not overwrite the live kick. */
            for(unsigned p=0;p<4;p++) br_step_pos[p]=15;
            sg_tick();
            uint32_t kit[16];
            memcpy(kit,(const void *)br_part[3].step,sizeof kit);
            vary();
            assert(sg.ready==2 && (sg.next.twist[1]&15)==texture_of(&sg.next,1) && (sg.ahead.twist[1]&15)==texture_of(&sg.ahead,1));
            assert(!memcmp(kit,(const void *)br_part[3].step,sizeof kit));
            vary_to(0);
            sg_stop(); play_ms(8);
        }
    }
    printf("Two-bar preview matched %u consecutive handovers across all places and lanes\n",checked);
}

static void check_live_ensemble(void)
{
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot(); assert(sg_prepare()); tap(BTN_HOME);
    unsigned old=br_part[1].step[0];
    host_note_pressed=fm1_in.notes=control_key(7,0);
    play_ms(91);
    assert(sg.hand && sg.tape.on && sg.finger==8 && sg.take.count==1);
    fm1_in.notes=0; play_ms(310);
    host_note_pressed=fm1_in.notes=control_key(9,0); play_ms(95);
    fm1_in.notes=0; play_ms(81);
    host_note_pressed=fm1_in.notes=control_key(11,0); play_ms(113);
    fm1_in.notes=0; play_ms(830);
    assert(sg.pos<16 && sg.now.twist[0]>=SG_TURN && (sg.now.bar&15));
    assert(sg.now.played==1 && sg.now.pitch[0]==62 && br_part[1].step[0]==old);
    unsigned entry=sg.now.twist[1]>>4;
    assert(entry>5 && br_part[1].step[entry]);
    /* A partial answer and the music before it survive the loop codec. */
    sg_clip partial;
    sg_detail partial_info; sg_pack_bar(&partial,&partial_info,&sg.now);
    sg_bar before=sg_unpack_bar(&partial,partial_info);
    sg_write(&before,2);
    for(unsigned i=0;i<16;i++)
        assert(br_part[1].step[i]==br_part[1].step[32+i]);
    assert(sg.ready==2 && sg.next.played==1 && sg.ahead.played==2);
    host_note_pressed=fm1_in.notes=control_key(8,0); play_ms(841);
    /* A held late entry pulls the scheduled echo back out. The other
     * players have already responded. The lead belongs to the keys. */
    assert(sg.hand && sg.finger==9 && sg.now.played==1 && sg.now.feel);
    for(unsigned i=16;i<32;i++) assert(!br_part[2].step[i]);
    assert(sg.take.count==4 && !sg_store.valid);
    fm1_in.notes=0; play_ms(1755);
    assert(!sg.hand && sg.tape.on && sg.now.played==2);
    sg_phrase copy=sg.take;
    assert(!memcmp(&copy,&sg_saved.phrase[0],sizeof copy));
    play_ms(3020);
    assert(!memcmp(&copy,&sg_saved.phrase[0],sizeof copy) && !sg_store.valid);
    host_note_pressed=fm1_in.notes=control_key(12,0); play_ms(110);
    assert(sg.take.count==1 && sg.take.hit[0].note==12);
    host_encoder[ENC_PRESETS]=1;play_ms(12);
    assert(sg_lane()==0 && sg_kept()==2 && sg.tape.on && !sg.finger);
    fm1_in.notes=0; play_ms(80);
    host_note_pressed=fm1_in.notes=control_key(8,0); play_ms(110);
    fm1_in.notes=0; play_ms(17);
    assert(sg_lane()==0 && sg_kept()==0 && sg.take.count==1 && sg.take.hit[0].note==8);
    tap(BTN_HOME);
    assert(br_playing && sg.take.count==1 && sg_saved.phrase[0].count==1);
    tap(BTN_PLAY); assert(!br_playing);
    unsigned previous_count=sg.take.count;
    /* No note, program or CC can enter a performance or change a patch. */
    unsigned id=sg_instrument(),prior_hash=sg_checksum();
    for(unsigned ch=0;ch<16;ch++) {
        sg_test_midi(0xc0+ch,(id+1)%9,0);
        sg_test_midi(0xb0+ch,74,127);
        for(unsigned note=ch;note<128;note+=16) {
            sg_test_midi(0x90+ch,note,93);
            assert(!sg.finger && !br_playing && !br_midi_route_held(&br_midi_routes,ch+1,note));
            sg_test_midi(0x80+ch,note,0);
        }
    }
    assert(sg_instrument()==id && sg.take.count==previous_count && sg_checksum()==prior_hash);
    puts("Current-bar reply, late takeover, selection and MIDI isolation passed");
}

static void check_exchanges(void)
{
    sg_phrase a={.count=6,.hit={
        {0,22,7,16},{3,22,9,16},{6,22,11,32},
        {16,22,11,16},{19,22,10,16},{22,22,7,32}}};
    sg_phrase b=a;
    b.hit[0].note=11; b.hit[2].note=7;
    sg_bar up=exchange_bar(a,0,2,1,37);
    sg_bar down=exchange_bar(b,0,2,1,37);
    assert(!memcmp(up.pitch,down.pitch,16) && !memcmp(up.phase,down.phase,16));
    assert(up.bar && down.bar && up.twist[0]>=SG_EXCHANGE && down.twist[0]>=SG_EXCHANGE);
    sg_write(&up,0); sg_write(&down,1);
    unsigned distinct=0;
    for(unsigned i=0;i<16;i++) {
        distinct+=br_part[1].step[i]!=br_part[1].step[i+16];
        assert(!!br_part[0].step[i]==!!br_part[0].step[i+16]);
        assert(br_part[2].step[i]==br_part[2].step[i+16]);
        assert(br_part[3].step[i]==br_part[3].step[i+16]);
    }
    assert(distinct);
    /* Run a family of mirrored openings through the final note chooser.
     * A correct contour prediction can still be lost if the keyboard
     * prior always chooses the same third. Allow familiar answers, but
     * every place must be able to move away from its favourite note. */
    for(unsigned scene=0;scene<4;scene++) {
        unsigned changed=0,openings=0;
        for(unsigned n=0;n<256;n++) {
            unsigned seed=sg_roll(1729+n);
            unsigned low=seed%10,high=low+2+seed%5,phase=seed%43;
            unsigned start=16+((seed>>16)%4),len=10+(seed>>15)%20;
            sg_phrase rise={.count=6,.hit={
                {0,phase,low,len},{3,phase,(low+high)/2,len},{6,phase,high,2*len},
                {start,phase,(seed>>8)%16,len},{start+3,phase,(seed>>12)%16,len},
                {start+6,phase,(seed>>7)%16,2*len}}};
            sg_phrase fall=rise;
            fall.hit[0].note=high; fall.hit[2].note=low;
            sg_bar u=exchange_bar(rise,scene,2,1,37),v=exchange_bar(fall,scene,2,1,37);
            if(!(u.bar&15) || !(v.bar&15)) continue;
            openings|=(1u<<(u.bar&15))|(1u<<(v.bar&15));
            changed+=!!(((u.bar^v.bar)|(u.twist[2]^v.twist[2])|(u.twist[3]^v.twist[3]))&15);
        }
        assert(openings&(openings-1));
        assert(changed>128);
    }
    /* Same keys, same beats. Wait for the player who hangs on longer. */
    a.count=3; b=a;
    b.hit[0].gate=b.hit[1].gate=43; b.hit[2].gate=93;
    sg_bar short_notes=exchange_bar(a,0,2,0,37);
    sg_bar long_notes=exchange_bar(b,0,2,0,37);
    assert((long_notes.twist[1]>>4)>(short_notes.twist[1]>>4));
    assert((long_notes.twist[0]&15)>(short_notes.twist[0]&15));
    /* No attack may cut into the release of an earlier note. Check
     * both a pickup over the downbeat and a second hit inside a cell. */
    a=(sg_phrase){.count=3,.first=15,.hit={{0,96,7,44},{4,16,6,4},{4,224,8,32}}};
    sg_gesture g=sg_listen(&a,0,0);
    assert(g.count && !(g.room&0x3b) && (g.room&0x400));
    /* A dense solo gets the whole answering bar. A zero tag must not reinstate the stock
     * lead on capture. */
    a=(sg_phrase){.count=16};
    for(unsigned i=0;i<16;i++) a.hit[i]=(sg_hit){i,48,i,13};
    for(unsigned lane=0;lane<3;lane++) {
        sg_bar full=exchange_bar(a,0,lane,0,37);
        sg_clip clip;
        sg_detail clip_info; sg_pack_bar(&clip,&clip_info,&full);
        sg_bar replay=sg_unpack_bar(&clip,clip_info);
        sg_write(&replay,0);
        for(unsigned t=0;t<16;t++) {
            assert(!br_part[lane==2?1:2].step[t]);
            assert(br_part[lane].step[t]);
        }
    }
    /* Check that the stored REC recipe preserves the bass pickup, four lead attacks and note
     * words through save and restore. */
    sg_bar old={.scene=0,.key=6,.weight=72,.drift=37,.twist={SG_FIRST_BAND}};
    sg_write(&old,0);
    assert(br_part[0].step[4] && !br_part[0].step[3]);
    for(unsigned t=0;t<16;t++) assert(!!br_part[2].step[t]==!!(0x4488u&(1u<<t)));

    /* Leave the chord change to the piano. No audience reply may
     * smuggle the passing notes back into the new pedal. A REC made
     * before it still has the six walking notes, in their old order. */
    sg_clip previous={.recipe={.scene=SG_PORTER,.key=6,.weight=72,.drift=37,.twist={SG_PATTERN}}};
    sg_bar walking=sg_unpack_bar(&previous,(sg_detail){0});
    sg_write(&walking,0);
    static const unsigned pitches[16]={38,0,0,45,0,0,50,0,43,0,0,47,0,0,45,0};
    for(unsigned t=0;t<16;t++) assert(BR_STEP_NOTE(br_part[0].step[t])==pitches[t]);
    for(unsigned j=0;j<4;j++) for(unsigned cue=0;cue<16;cue++) {
        sg_bar pedal={.recipe=previous.recipe,.feel=SG_GROUP|cue,.detail={.form=j}};
        sg_write(&pedal,0);
        sg_clip body; sg_detail fields;
        sg_pack_bar(&body,&fields,&pedal);
        sg_bar copy=sg_unpack_bar(&body,fields);
        sg_write(&copy,1);
        for(unsigned i=0;i<16;i++) {
            unsigned step=br_part[0].step[i];
            assert(step==br_part[0].step[16+i]);
            assert(!!step==(i==0 || i==6 || i==8 || i==13));
            if(step) assert(BR_STEP_NOTE(step)==(j==2 && i==8?31:38));
        }
    }

    unsigned attacks=0,rests=0;
    for(unsigned i=0;i<4096;i++) {
        unsigned scene=i&3,lane=(i/4)%3,seed=sg_roll(i+11);
        sg_phrase p={.count=1+(seed&31),.first=(seed>>8)&15};
        unsigned step=0;
        for(unsigned k=0;k<p.count;k++) {
            seed=sg_roll(seed+k+1);
            if(k) step+=(seed>>4)&7;
            unsigned phase=(seed>>10)&255;
            if(k && step==p.hit[k-1].step && phase<p.hit[k-1].phase)
                phase=p.hit[k-1].phase;
            p.hit[k]=(sg_hit){step,phase,seed&15,1+((seed>>20)%108)};
        }
        unsigned cursor=(p.first+step)/16;
        if(cursor>step/16) cursor=0;
        unsigned depth=1+(seed%127),other=lane==2?1:2;
        sg_bar reply=exchange_bar(p,scene,lane,cursor,depth);
        g=sg_listen(&sg_heard,cursor,scene);
        sg_write(&reply,0);
        sg_stage(0,&reply.recipe,sg.cursor);
        sg_clip clip;
        sg_detail clip_info; sg_pack_bar(&clip,&clip_info,&reply);
        sg_bar replay=sg_unpack_bar(&clip,clip_info);
        sg_bar dry=exchange_bar(p,scene,lane,cursor,0);
        sg_write(&dry,1);
        assert(!dry.bar && dry.twist[0]==SG_PATTERN);
        assert(!memcmp(dry.pitch,reply.pitch,16) && !memcmp(dry.gate,reply.gate,16));
        assert(!memcmp(&sg_heard,&p,2+p.count*sizeof(sg_hit)));
        for(unsigned t=0;t<16;t++)
            assert(sg_distance(dry.phase[t],reply.phase[t])<=4);
        memset(&sg.take,0,sizeof sg.take);
        sg_user.selected=(scene+1)%4;
        sg_write(&replay,2);
        unsigned played=0;
        for(unsigned t=0;t<16;t++) {
            unsigned w=br_part[other].step[t];
            assert(w==br_part[other].step[t+32]);
            assert(br_seq_synth_length[other][t]==br_seq_synth_length[other][t+32]);
            assert(sg_step_phase[other][t]==sg_step_phase[other][t+32]);
            assert(br_part[lane].step[t]==br_part[lane].step[t+16]);
            assert((br_part[3].step[t]&3)==(br_part[3].step[t+16]&3));
            for(unsigned k=0;k<4;k++) {
                assert(br_part[k].step[t]==br_part[k].step[t+32]);
                assert(br_seq_kit_velocity[t][k]==br_seq_kit_velocity[t+32][k]);
            }
            if(!w) continue;
            assert((g.room>>t)&1u);
            assert(br_chord_word_valid(w) && BR_STEP_NOTE(w)>=24 && BR_STEP_NOTE(w)<115);
            assert(sg_step_phase[other][t]<=2);
            ++played;
        }
        assert(played<=g.count);
        attacks+=played; rests+=!played;
    }
    assert(attacks>2000 && rests>100);
    printf("Exchanges: %u answering notes, %u silent bars in 4096 performances\n",attacks,rests);
    memset(&sg.take,0,sizeof sg.take);
    sg.tape=(sg_line){0}; sg.cursor=0;
}

static void check_duets(void)
{
    sg.take=(sg_phrase){0}; sg.hand=sg.finger=0;
    sg_recipe swap[SG_SCENES];
    sg_line line={.on=1,.round=1,.degree={[0]=3,[3]=5,[6]=6},.length={[0]=26,[3]=22,[6]=36}};
    for(unsigned i=0;i<SG_SCENES;i++) {
        swap[i]=(sg_recipe){.scene=SG_PORTER,.key=6,.weight=72,.drift=37};
        sg_pattern(&swap[i],0);
        sg_answer(&swap[i],&line,1,&sg_models[i][1],0,sg_harmony(swap[i]));
        for(unsigned j=0;j<i;j++) assert(memcmp(&swap[i],&swap[j],sizeof swap[i]));
    }
    for(unsigned i=0;i<SG_SCENES;i++) for(unsigned lane=0;lane<3;lane++) {
        sg_user.selected=i;
        sg_user.kept[i]=(lane+1)%3;
        unsigned answer=lane==2?1:2;
        for(unsigned k=0;k<128;k++) {
            sg.tape=line;
            sg.tape.round=2*k+1;
            sg.tape.degree[0]=1+k%16;
            sg_bar call={.scene=i,.key=k%13,.weight=k,.drift=k};
            sg_pattern(&call.recipe,k%16);
            sg_bar reply=call;
            sg_reply(&reply);
            assert(!!reply.bar==!!k);
            if(k && k<=63) {
                sg.tape.round+=2;
                sg_bar again=call;
                sg_reply(&again);
                assert(again.bar==reply.bar && again.twist[1]==reply.twist[1]);
                for(int j=2;j<4;j++) assert((again.twist[j]>>4)==(reply.twist[j]>>4));
            }
            sg_write(&reply,0);
            sg.tape.round=0;
            sg_reply(&call);
            assert(!call.bar && !memcmp(call.pitch,reply.pitch,16) && !memcmp(call.gate,reply.gate,16));
            sg_write(&call,1);
            /* A captured answer must stand on its own when the hand,
             * playback counter and active place have changed. */
            sg.tape=(sg_line){0};
            sg_user.selected=(i+1)%SG_SCENES;
            sg_write(&reply,2);
            sg_user.selected=i;
            unsigned count=0;
            for(unsigned t=0;t<16;t++) for(unsigned p=0;p<4;p++) {
                uint32_t w=br_part[p].step[t];
                assert(w==br_part[p].step[t+32]);
                if(p!=answer || !k) assert(w==br_part[p].step[t+16]);
                if(p==3) continue;
                assert(br_seq_synth_length[p][t]==br_seq_synth_length[p][t+32]);
                if(p==answer && w) {
                    ++count;
                    assert(br_chord_word_valid(w) && BR_STEP_NOTE(w)>=24 && BR_STEP_NOTE(w)<115);
                }
            }
            if(k) assert(count==sg_models[i][lane].count);
        }
    }
}

/* Exercise the same white-key edges, gates and lamps as the FM-1. */
static void reach(unsigned step)
{
    unsigned timeout=12000;
    while(sg.pos!=step && --timeout) play_ms(1);
    assert(timeout);
}
/* A Keys note must retain its accent across all three audio routes, including velocity
 * stored in a staged step. */
_Static_assert(BR_FX_GLOBAL_DELAY==1, "LOCAL renders must use the FM-1 shared delay");

static void check_layers(void)
{
    _Static_assert(sizeof sg_colours/sizeof *sg_colours==SG_SCENES*3*SG_TONES,
                   "One set of partials for each sound");
    assert(fabs(sg_increment(69*128)*(44100.0/4294967296.0)-440.0)<0.001);
    for(unsigned pitch=1;pitch<128*128;pitch++)
        assert(sg_increment(pitch)>sg_increment(pitch-1));
    /* Only Wire, Kalimba and Gut should change. Include the borrowed
     * slot of a different engine, all octave positions and the top key. */
    unsigned strings = br_audio_preset_gain(BR_FIRST_PLAITS + 19);
    assert(strings == 215);
    for (unsigned patch = 0; patch < 36; patch++) {
        const sg_patch *bank = &sg_tones[patch/9][patch/3%3][patch%3].bank;
        int picked = patch == 6 || patch == 16 || patch == 24;
        br_sound_t s = {0};
        br_env_t e = {0};
        s.sg_colour = patch;
        s.preset = BR_FIRST_PLAITS + bank->model;
        unsigned base = br_audio_preset_gain(s.preset);
        for (int octave = -1; octave <= 1; octave++)
            for (int layer = 0; layer <= 2 * SG_SHAPE; layer++) {
                s.tune = 12 * octave;
                s.sg_layer = layer;
                unsigned last = 256;
                for (unsigned note = 0; note <= 127; note++) {
                    e.note = note;
                    unsigned g = sg_string_gain(&s, &e, base);
                    assert(sg_string_gain(&s, &e, 37) == 37);
                    if (!picked) { assert(g == base); continue; }
                    assert(g >= 115 && g <= 253 && g <= last);
                    if (note + s.tune == 62u) assert(g == base);
                    if (!octave && note == 50 && !layer) assert(g > base);
                    if (!octave && note == 76) assert(g < base);
                    last = g;
                }
            }
    }
    for(unsigned patch=0;patch<36;patch++) {
        br_sound_t s={0};
        s.sg_colour=patch;
        br_env_t e={0};
        br_env_start_state(&e,57,100,&s,1);
        int16_t v[256]={0};
        sg_layer_render(&e,57*128,&s,v,256);
        for(unsigned i=0;i<256;i++) assert(!v[i]);
        s.sg_layer=SG_SHAPE;
        sg_layer_render(&e,57*128,&s,v,256);
        int peak=0;
        for(unsigned i=0;i<256;i++) if(abs(v[i])>peak) peak=abs(v[i]);
        assert(peak>200 && peak<24000);
        float hit=e.course.hit;
        assert(hit>0 && e.course.body>0 && e.course.bloom>0);
        /* Turning back up during a held note must not repeat the attack. */
        s.sg_layer=0;
        sg_layer_render(&e,57*128,&s,v,256);
        memset(v,0,sizeof v);
        for(unsigned k=0;k<300;k++) sg_layer_render(&e,57*128,&s,v,256);
        for(unsigned i=0;i<256;i++) assert(!v[i]);
        s.sg_layer=SG_SHAPE;
        sg_layer_render(&e,57*128,&s,v,256);
        assert(e.course.hit<hit/5 && e.course.bloom>0);
        /* A fresh note gets the strike back. Keep phase on a connected
         * retrigger and restart cleanly after a gap. */
        e.amp=1234;
        unsigned phase=e.course.phase[0];
        br_env_start_state(&e,60,100,&s,1);
        assert(!e.course.age && !e.course.turn && e.course.phase[0]==phase && phase);
        sg_layer_render(&e,60*128,&s,v,256);
        assert(e.course.hit>=hit && !e.course.bloom);
        /* Even when the phases coincide at full colour and velocity,
         * the source has room for the base voice plus all three layers. */
        s.sg_layer=2*SG_SHAPE;
        br_env_start_state(&e,60,127,&s,1);
        for(unsigned k=0;k<430;k++) {
            sg_layer_render(&e,60*128,&s,v,256);
            assert(e.course.body+e.course.hit+e.course.bloom<=e.course.trim+.000001f);
            assert(e.course.trim>=0 && e.course.trim<1);
        }
        sg_layer_render(&e,108*128,&s,v,256);
        memset(v,0,sizeof v);
        sg_layer_render(&e,108*128,&s,v,256);
        for(unsigned i=0;i<256;i++) assert(!v[i]);
        e.stage=BR_ENV_OFF;
        br_env_start_state(&e,69,74,&s,1);
        assert(!e.course.age && !e.course.phase[0] && !e.course.trim);
    }
}

/* Exercise the second oscillator in isolation. A missing or silent layer,
 * a shared phase, a transposed strike or a dead velocity control all fail. */
static void check_undertones(void)
{
    unsigned saved=sg_half_beat;
    sg_half_beat=0x80000000u/22050;
    for(unsigned id=0;id<36;id++) {
        const sg_undertone *t=sg_under+id;
        br_env_t hard={0},soft={0};
        hard.velocity=127; soft.velocity=19;
        uint32_t step=sg_increment((47+id%21)*128+59);
        unsigned n=173;
        hard.course.age=soft.course.age=(441*t->rise+9)/10;
        int16_t loud[173]={0},quiet[173]={0};
        sg_render_under(&hard,t,step,1,loud,n);
        sg_render_under(&soft,t,step,1,quiet,n);
        assert(hard.course.carrier==n*(uint32_t)(((uint64_t)step*t->pitch)>>12));
        assert(hard.course.mod==n*(uint32_t)(((uint64_t)step*t->mod)>>12));
        assert(hard.course.blend>soft.course.blend && soft.course.blend>0);
        assert(hard.course.blend<.14f && memcmp(loud,quiet,sizeof loud));
        int peak=0;
        for(unsigned i=0;i<n;i++) if(abs(loud[i])>peak) peak=abs(loud[i]);
        assert(peak>300);
        /* Turn the knob to zero while a note rings. After one ramp,
         * the samples from the primary voice pass through intact. */
        sg_render_under(&hard,t,step,0,loud,n);
        memcpy(quiet,loud,sizeof quiet);
        sg_render_under(&hard,t,step,0,loud,n);
        assert(!memcmp(loud,quiet,sizeof loud));
        /* Let the short strikes clear. Pads keep their slower voice. */
        soft.course.age=44100*2;
        sg_render_under(&soft,t,step,1,quiet,n);
        assert((soft.course.blend>0)==(t->sustain>0));
        assert((soft.course.motion!=0)==(t->speed!=0));
    }
    sg_half_beat=saved;
}

static void check_keys_presence(void)
{
    memset(sg_flash,0xff,sizeof sg_flash); sg_memory_boot(); sg_stop();
    sg_user.selected=SG_PORTER; sg_defaults(SG_PORTER); sg_recall(); assert(sg_prepare());
    sg.tempo=174; sg_mix(); sg_sync(); sg_home();
    sg_turn_lane(-1); sg_home(); assert(sg_lane()==1);
    unsigned velocity=sg_play_velocity(SG_PORTER,1);
    assert(velocity>100 && velocity<=115);
    for(unsigned scene=0;scene<4;scene++) for(unsigned lane=0;lane<3;lane++)
        if(scene!=SG_PORTER || lane!=1) assert(sg_play_velocity(scene,lane)==87);
    for(unsigned n=0;n<SG_TONES;n++) {
        if(n) { sg_turn_tone(1); sg_home(); }
        assert(sg_user.tone[SG_PORTER][1]==n);
        unsigned level=br_part[1].sound.level;
        assert(level>=64 && level<=80); /* Leveled against the other places. */
        /* The lead sits above the keys on Porter. Both keep their
         * cutoffs as Feeling and Ambiance change. */
        unsigned keys=br_part[1].sound.filter,lead=br_part[2].sound.filter;
        assert(lead>keys);
        unsigned ambiance=sg.space[1];
        for(unsigned value=0;value<128;value++) {
            sg.local[0]=value;
            for(unsigned air=0;air<=127;air+=127) {
                sg.space[1]=air; sg_mix();
                assert(br_part[1].sound.filter==keys && br_part[2].sound.filter==lead);
            }
        }
        sg.local[0]=64; sg.space[1]=ambiance; sg_mix();
        sg.mix[1]=0; sg_mix(); assert(!br_part[1].sound.level);
        sg.mix[1]=127; sg_mix(); assert(br_part[1].sound.level>level);
        sg.mix[1]=92; sg_mix(); assert(br_part[1].sound.level==level);
        tap(BTN_PLAY); reach(2);
        for(unsigned j=0;j<3;j++) {
            reach(2+j*4); play_ms(15);
            host_note_pressed=fm1_in.notes=control_key(j+4,0); play_ms(28);
            assert(br_env[1].velocity==velocity);
            fm1_in.notes=0; play_ms(16);
        }
        reach(18); assert(!br_part[1].step[18]);
        reach(34); play_ms(41);
        assert(sg.now.played==2 && (sg_step_phase[1][34]&SG_EVENT));
        assert(BR_STEP_VEL(br_part[1].step[34])==velocity && br_env[1].velocity==velocity);
        tap(BTN_PLAY);
    }
    /* A held triad really gets three independent courses, including
     * the notes in borrowed slots. A new finger must not reset a hold. */
    int was=lead_in; lead_in=0; play_ms(1800);
    host_note_pressed=fm1_in.notes=control_key(1,0); play_ms(220);
    unsigned prior=br_env[1].course.age;
    assert(prior>=8000 && br_env[1].course.body>0);
    host_note_pressed=control_key(3,0)|control_key(5,0);
    fm1_in.notes|=host_note_pressed; play_ms(100);
    assert(!br_playing && br_env[1].course.age>prior);
    assert(sg_half_beat==0x80000000u/br_tempo_quarter_frames());
    /* Read the same held triad over the USB diagnostic, including the
     * packed idle voices. A smaller reply routine must keep every byte. */
    uint32_t snapshot[BR_CHORD_DIAG_WORDS],delay_mask=0;
    br_chord_voice_snapshot(snapshot);
    assert(snapshot[0]==1 && snapshot[1]==BR_CHORD_VOICES);
    unsigned count=0;
    for(unsigned v=0;v<BR_CHORD_VOICES;v++) {
        br_chord_voice_t *c=&br_chord_voice[v];
        unsigned shift=8*(v%4);
        assert((uint8_t)(snapshot[8+v/4]>>shift)==c->part);
        assert((uint8_t)(snapshot[10+v/4]>>shift)==c->note);
        if(c->lend_delay!=255) delay_mask|=1u<<c->lend_delay;
        if(c->part!=1 || c->env.stage==BR_ENV_OFF) continue;
        assert(c->env.course.age && c->env.course.age<prior);
        assert(c->env.course.body>0 && c->env.course.bloom>0);
        assert(c->env.course.carrier && c->env.course.blend>0);
        assert(c->header!=br_dsp[1].plaits);
        count++;
    }
    assert(count==2 && snapshot[7]==delay_mask);
    /* Sound changes start the next note. They must not retune an
     * already borrowed Clav into Tines while a chord is still held. */
    unsigned colour=br_effective_sound[1].sg_colour;
    unsigned model=sg_tones[0][1][colour%3].bank.model;
    sg_select_instrument(3);
    play_ms(64);
    assert(br_effective_sound[1].sg_colour!=colour);
    count=0;
    for(unsigned v=0;v<BR_CHORD_VOICES;v++) {
        br_chord_voice_t *c=&br_chord_voice[v];
        if(c->part!=1 || c->env.stage==BR_ENV_OFF) continue;
        assert(c->sounding.colour==colour && c->model==model);
        assert(c->env.course.age>=6500);
        count++;
    }
    assert(count==2);
    fm1_in.notes=0; play_ms(100); lead_in=was;
    puts("Porter Keys accents matched live and on the first repeat for all three colours");
}
/* Play through the scanner, actual clock and audio queue, not just the
 * projected score. Every case crosses the four-bar transport wrap. */
static void check_sustains(void)
{
    memset(sg_flash,0xff,sizeof sg_flash); sg_memory_boot(); sg_stop();
    for(unsigned scene=0;scene<4;scene++) {
        sg_user.selected=scene; sg_defaults(scene); sg_recall(); assert(sg_prepare());
        sg.tempo=192; sg_mix(); sg_sync(); sg_home();
        for(unsigned lane=0;lane<3;lane++) {
            sg_turn_lane(1); sg_home();
            assert(sg_lane()==lane);
            unsigned pitch=sg_tonic(&sg.dial,lane)+sg_pitch(5);
            unsigned long_note=lane==1, release=long_note?20:4;
            tap_clean(); reach(48);
            for(unsigned i=0;i<2;i++) {
                reach(48+5*i); play_ms(17);
                host_note_pressed=fm1_in.notes=control_key(i?8:4,0);
                play_ms(50); fm1_in.notes=0; play_ms(10);
            }
            reach(63); play_ms(41);
            host_note_pressed=fm1_in.notes=control_key(5,0);
            play_ms(9); assert(sg.finger);
            reach(0);
            assert(sg.hand && sg.finger && br_live_count[lane] && br_seq_note[lane]==255);
            reach(release); play_ms(16);
            assert(br_live_count[lane] && sg.hand);
            fm1_in.notes=0;
            play_ms(12);
            unsigned span=long_note?4:2;
            assert(!sg.finger && sg_phrase_bars()==span);
            unsigned length=sg_duration(sg.take.hit[2].gate,sg_extra()[2]);
            assert(length>16*release && length<16*(release+1));
            if(scene==3) {
                tap(BTN_REC);
                assert(sg.cued && sg_current()->count==2+long_note);
                unsigned start=((sg.pos&48)+16)&63;
                assert(br_seq_synth_length[lane][start+15]==length);
                reach((start+16)&63); assert(br_seq_note[lane]==pitch);
                tap_clean(); assert(sg_commit());
                sg_memory_boot(); assert(sg_store.valid && sg_prepare());
                sg_bar replay=sg_loop(0);
                assert(sg_duration(replay.gate[15],replay.detail.extra)==length || !long_note);
                continue;
            }
            unsigned bar=(48+16*span)&63;
            reach(bar); play_ms(40);
            assert(sg.now.played==2 && sg.tape.round==1);
            assert(br_seq_synth_length[lane][bar+15]==length);
            unsigned seam=(bar+16)&63;
            for(unsigned t=0;t<16;t++)
                assert(!br_part[lane].step[seam+t]);
            /* A sustain can cross the spine or the page turn. */
            unsigned edge=sg.right?SA_LEFT+1:120;
            if(edge<120) reach(seam);
            sg_repaint(); check_transfer(1);
            unsigned joined=0;
            for(unsigned y=202;y<234;y++) joined+=fb[240*y+edge]==sa.ink[SI_ROLL+sa.player];
            assert(joined);
            reach(seam);
            unsigned remaining=br_seq_gate_frames[lane];
            assert(br_seq_note[lane]==pitch && remaining>release*br_step_base_duration(lane));
            for(unsigned k=1;k<=release;k++) {
                reach((seam+k)&63);
                assert(br_seq_note[lane]==pitch && br_seq_gate_frames[lane]<remaining);
                remaining=br_seq_gate_frames[lane];
            }
            reach((seam+release+1)&63);
            assert(br_seq_note[lane]==255);
            tap_clean();
        }
    }
    puts("Held FM-1 notes crossed the transport wrap, bar lines, REC and recall");
}
/* A phrase can end after the downbeat but before its first note in
 * that very same sixteenth. The first echo is still a pair away from
 * the original strike. Do not lose a beat or a bar to the handover. */
static void check_joins(void)
{
    memset(sg_flash,0xff,sizeof sg_flash); sg_memory_boot(); sg_stop();
    unsigned worst=0;
    for(unsigned s=0;s<4;s++) {
        sg_user.selected=s; sg_defaults(s); sg_recall(); assert(sg_prepare());
        sg.tempo=192; sg_mix(); sg_sync(); sg_home();
        assert(sg_lane()==2);
        unsigned low=sg_tonic(&sg.dial,2);
        tap_clean(); reach(16); play_ms(54);
        host_note_pressed=fm1_in.notes=control_key(4,0); play_ms(5);
        unsigned start=sg.strike_clock;
        play_ms(42); fm1_in.notes=0; play_ms(25);
        reach(21); host_note_pressed=fm1_in.notes=control_key(8,0);
        play_ms(51); fm1_in.notes=0; play_ms(20);
        reach(47); play_ms(42);
        host_note_pressed=fm1_in.notes=control_key(5,0); play_ms(12);
        reach(48); play_ms(12);
        assert(sg.finger && br_live_count[2]);
        fm1_in.notes=0; play_ms(4);
        assert(!sg.hand && sg.now.played==2 && sg.tape.round==1 && sg_phrase_bars()==2);
        assert(br_seq_note[2]==255);
        unsigned timeout=64;
        while(br_seq_note[2]==255 && --timeout) play_ms(1);
        assert(timeout && sg.pos==48 && br_seq_note[2]==low+sg_pitch(4));
        unsigned total=br_seq_length_frames(br_step_base_duration(2),sg.take.hit[0].gate);
        unsigned repeat=br_engine_record_clock(2)-(total-br_seq_gate_frames[2]);
        int shift=sg_extent(&sg.take,s,0,0)+112>8192?0:resolved_shift(0);
        unsigned error=sg_distance(repeat-start,8*br_engine_quarter_frames()+shift);
        if(error>worst) worst=error;
        assert(error<32);
        reach(16); assert(br_seq_note[2]==low+sg_pitch(5));
        tap_clean();

        /* A pickup followed by two notes after beat one must return
         * in that order. The tail has no license to anticipate it. */
        tap_clean(); reach(14); play_ms(15);
        for(unsigned j=0;j<3;j++) {
            if(j) reach(32+2*j);
            host_note_pressed=fm1_in.notes=control_key(4+j,0); play_ms(32);
            if(!j) reach(23);
            fm1_in.notes=0; play_ms(18);
        }
        assert(sg_phrase_bars()==2 && !sg.hand && sg.tape.round==1);
        assert(!br_part[2].step[34] && !br_part[2].step[36]);
        for(unsigned j=0;j<3;j++) {
            reach(j?2*j:46);
            const sg_hit *h=&sg.take.hit[j];
            const volatile sg_hit *echo=&sg_hits[sg.pos>>4][2][sg_step_phase[2][sg.pos]&31];
            assert(echo->note==low+sg_pitch(h->note) && echo->phase==sg_placed(j) && echo->gate==h->gate);
            play_ms(25); assert(br_seq_note[2]==echo->note);
        }
        tap_clean();

        /* Capture before the pickup, in its step but before its
         * attack, and just after it. Only the last case gets four. */
        tap_clean(); reach(14); play_ms(49);
        for(unsigned j=0;j<3;j++) {
            if(j) reach(32+2*j);
            host_note_pressed=fm1_in.notes=control_key(4+j,0); play_ms(32);
            if(!j) reach(23);
            fm1_in.notes=0; play_ms(18);
        }
        assert(sg.now.played==2 && sg.touched && br_part[2].step[46]);
        if(s) { reach(46); play_ms(s==3?61:7); }
        assert((br_seq_note[2]!=255)==(s==3));
        tap(BTN_REC);
        assert(sg.cued && sg_current()->count==3);
        reach(48); /* The third bar enters the two-bar forecast. */
        for(unsigned i=0;i<48;i++) assert(!!br_part[2].step[(48+i)&63]==
            (i==14 || i==34 || i==36 || (i==46 && s==3)));
        tap_clean();

        /* A held white key underneath a newer tap still owns the lane. */
        tap_clean(); reach(14); host_note_pressed=fm1_in.notes=control_key(0,0);play_ms(8);
        reach(15); fm1_in.notes|=host_note_pressed=control_key(4,0); play_ms(28);
        fm1_in.notes=control_key(0,0); play_ms(5);
        assert(!sg.finger && sg_keys_held());
        reach(16); assert(sg.hand && br_live_count[2] && br_seq_note[2]==255);
        fm1_in.notes=0; play_ms(12);
        assert(!sg_keys_held() && sg.hand);
        reach(32); assert(!sg.hand);
        tap_clean();
    }
    printf("Same-step joins, pickup order and overlapping keys, worst first echo error %u samples\n",worst);
}
/* Exercise both directions of the rounding between the swung step,
 * the gate unit, and the audio deadline. In particular a PORTER ST
 * release at 12/272 just misses phase 11/256 by a few samples. */
static void check_join_deadlines(void)
{
    unsigned count=0;
    for(unsigned scene=0;scene<4;scene++) for(unsigned step=0;step<16;step++) {
        unsigned p=step%3;
        unsigned duration=32*(256+((step&1)?-2:2)*sg_records[scene].swing);
        br_seq_current_duration[p]=duration;
        br_step_pos[p]=step;
        for(unsigned phase=0;phase<256;phase++) {
            sg_hits[0][p][0].gate=1;
            sg_hits[0][p][0].phase=phase;
            unsigned due=duration*phase>>8;
            for(unsigned k=0;k<3;k++) {
                unsigned elapsed=k==0?due/2:k==1?32*((due+31)/32):due+duration/16+1;
                if(elapsed>duration) continue;
                br_seq_frames[p]=duration-elapsed;
                memset(br_micro_event[p],0,sizeof br_micro_event[p]);
                assert(br_engine_signe_join(p,step)==(k!=2));
                br_micro_event_t *event=&br_micro_event[p][0];
                assert(!!event->active==(k!=2));
                if(k!=2) {
                    assert(event->lane==1 && event->step==step);
                    assert(event->remaining==(elapsed>due?0:due-elapsed));
                    assert(!br_engine_signe_join(p,step));
                }
                ++count;
            }
        }
    }
    br_engine_init();
    printf("%u swing and phase joins with no duplicate attacks\n",count);
}
static void play_three(unsigned at,const uint8_t key[3],unsigned a,unsigned b)
{
    for(unsigned j=0;j<3;j++) {
        if(br_playing) reach((at+(j?j==1?a:a+b:0))&63);
        play_ms(12+j*5);
        host_note_pressed=fm1_in.notes=control_key(key[j],0);
        play_ms(51);
        fm1_in.notes=0; play_ms(14);
    }
}
static void check_shared(void)
{
    const uint8_t key[]={4,7,5};
    memset(sg_flash,0xff,sizeof sg_flash); sg_memory_boot(); sg_stop();
    for(unsigned sc=0;sc<4;sc++) {
        sg_user.selected=sc; sg_defaults(sc); sg_recall(); assert(sg_prepare());
        sg_home();
        play_three(0,key,2,2);
        assert(!sg_favourite()->gap[0] && !sg_ear.links);
        reach(14);
        assert(!sg_favourite()->gap[0] && sg_ear.recent[0].gap[0]);
        play_three(16,key,2,2);
        reach(23);
        assert(sg_ear.links==63 && !memcmp(sg_favourite()->note,key,3));
        assert(sg_shared(&sg.now.recipe) && !sg_shared(&sg.next.recipe));
        check_transfer(1);
        unsigned start=sg.now.twist[1]>>4;
        int original=0;
        for(unsigned i=0;i<3;i++) {
            reach(16+start+2*i); play_ms(3);
            assert(sg_lamp() && sg_lamp()<=16);
            if(!i) original=(int)sg_lamp()-key[i];
            assert((int)sg_lamp()-key[i]==original);
            check_transfer(88);
        }
        sg_clip plain; sg_detail plain_info; sg_pack_bar(&plain,&plain_info,&sg.now);
        sg_bar loop=sg_unpack_bar(&plain,plain_info); sg_write(&loop,0);
        for(int t=0;t<16;t++) assert(br_part[1].step[t]==br_part[1].step[t+16]);
        sg_phrase played=sg.take;
        /* Forecasting both bars repeatedly must never age the idea. */
        unsigned wait=sg_ear.due;
        for(int i=0;i<8;i++) sg_plan();
        assert(wait==8 && sg_ear.due==wait && !memcmp(&sg.take,&played,sizeof played));
        for(unsigned i=1;i<=9;i++) {
            reach((16*(i+1))&63);
            assert(!!sg_shared(&sg.now.recipe)==(i==8));
            if(i==6) assert(sg_shared(&sg.ahead.recipe));
            if(i==7) assert(sg_shared(&sg.next.recipe));
            if(i==8) {
                sg_clip clip; sg_detail clip_info; sg_pack_bar(&clip,&clip_info,&sg.now);
                sg_bar copy=sg_unpack_bar(&clip,clip_info);
                unsigned scratch=((sg.pos>>4)+3)&3;
                sg_write(&copy,scratch);
                for(unsigned p=0;p<4;p++) for(unsigned t=0;t<16;t++)
                    assert(br_part[p].step[sg.pos+t]==br_part[p].step[scratch*16+t]);
            }
        }
        assert(!sg_ear.due && !memcmp(&sg.take,&played,sizeof played));
        tap(BTN_PLAY); assert(!br_playing && !sg_lamp() && sg_commit());
        sg_memory_boot(); play_ms(44);
        assert(!sg_store.blocked && sg.performing==SG_COUNTING);
        assert_count_only();
        for(unsigned j=0;j<=sc;j++) assert(!memcmp(sg_saved.idea[j].note,key,3));
        tap(BTN_PLAY);
    }
    tap(BTN_EDIT); assert(sg_saved.idea[3].gap[0]);
    /* Only the reset of the notes at rest makes a place forget. */
    fm1_in.buttons=host_pressed=1u<<BTN_EDIT; play_ms(2100);
    fm1_in.buttons=0; play_ms(30);
    assert(!sg_saved.idea[3].gap[0] && sg_commit());
    sg_memory_boot(); play_ms(40);
    assert(!sg_saved.idea[3].gap[0] && sg_saved.idea[2].gap[0]);
    sg_stop();
    puts("Three-note responses, lamps, eighth-bar return, two previews, REC and independent recall passed");
}

static void check_recognition(void)
{
    sg_user.selected=0;
    sg_defaults(0);
    memset(&sg_ear,0,sizeof sg_ear);
    sg.finger=0;
    uint8_t source[32];
    for(unsigned i=0;i<32;i++) source[i]=i;
    sg_phrase p={.hit={
        {0,14,3,9},{1,43,6,4},{2,26,7,12},{3,7,4,6},{5,22,5,12},
        {8,10,3,18},{9,226,7,11},{13,5,5,7}}};
    for(unsigned i=1;i<=8;i++) {
        p.count=i; sg_recognise(&p,source);
        if(i<8) assert(!sg_favourite()->gap[0]);
    }
    assert(sg_ear.links==0xf5 && sg_ear.starts==0x21 && sg_favourite()->note[0]==3 &&
           sg_favourite()->note[1]==7 && sg_favourite()->note[2]==5);
    sg.take=p;
    for(unsigned i=0;i<16;i++) {
        sg_phrase_view(127,i);
        assert(sg_heard.count==8);
        for(unsigned j=0;j<8;j++) if(0xf5&(1u<<j)) {
            assert(sg_heard.hit[j].note==p.hit[j].note);
        }
    }
    /* A scale, a repeated chord or an overlapping ABABA is not
     * evidence for two separate statements of the same three notes. */
    for(unsigned k=0;k<3;k++) {
        sg_defaults(0);
        memset(&sg_ear,0,sizeof sg_ear);
        for(unsigned j=0;j<(k==2?5:8);j++) {
            p.hit[j]=(sg_hit){k==1?0:2*j,0,k==1?j%3:k?j%2:j,18};
            p.count=j+1; sg_recognise(&p,source);
            assert(!sg_ear.links && !sg_favourite()->gap[0]);
        }
    }
    /* Only the brief history crosses the fresh-line boundary. */
    memset(&sg_ear,0,sizeof sg_ear);
    for(unsigned i=0;i<2;i++) for(unsigned j=0;j<3;j++) {
        p.hit[j]=(sg_hit){2*j,0,7*i+2*j,16};
        p.count=j+1; sg_recognise(&p,source);
    }
    assert(sg_ear.links==7 && sg_favourite()->note[0]==7);
    puts("Three anchors survived ornaments, octave changes and drift. Scales, chords and overlaps stayed free");
}

static void check_copying(void)
{
    const uint8_t key[]={4,7,5};
    uint8_t echo[3]={0},t[3]={0};
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot(); sg_stop();
    for(int mute=0;mute<2;mute++) {
        sg_defaults(0); sg_recall(); assert(sg_prepare()); sg_home();
        play_three(0,key,2,2);
        if(mute) {
            host_note_pressed=fm1_in.notes=control_key(1,1); play_ms(8);
            assert(br_part[1].sound.mute);
        }
        unsigned n=0;
        for(unsigned i=5;i<16;i++) {
            reach(i);
            if(sg_lamp()) {
                assert(n<3);
                echo[n]=sg_lamp()-1;
                t[n++]=i;
            }
        }
        assert(!sg_favourite()->gap[0] && n==(mute?0:3));
        assert(!!sg_ear.answer.gap[0]==!mute);
        fm1_in.notes=0; play_ms(8);
        play_three(16,echo,t[1]-t[0],t[2]-t[1]);
        if(mute) assert(!sg_favourite()->gap[0]);
        else {
            assert(!memcmp(sg_favourite()->note,echo,3) && sg_ear.links==56);
            assert(sg_favourite()->gap[0]==t[1]-t[0]);
        }
        sg_stop();
    }
    /* A new key can take the rest back at any point. */
    sg_defaults(0);sg_recall();assert(sg_prepare());sg_home();
    play_three(0,key,2,2);play_three(16,key,2,2);reach(22);
    assert(sg_shared(&sg.now.recipe) && (sg.now.twist[1]>>4)>=7);
    host_note_pressed=fm1_in.notes=control_key(9,0);play_ms(22);
    for(unsigned i=23;i<32;i++) assert(!br_part[1].step[i]);
    assert(!(sg.now.bar&15) && !(sg.now.twist[2]&15) && !(sg.now.twist[3]&15));
    sg_clip clip;sg_detail clip_info; sg_pack_bar(&clip,&clip_info,&sg.now);
    sg_bar copy=sg_unpack_bar(&clip,clip_info);
    sg_write(&copy,0);
    for(unsigned i=0;i<16;i++) assert(br_part[1].step[i]==br_part[1].step[i+16]);
    fm1_in.notes=0; play_ms(14); sg_stop();
    puts("The three lit keys taught a reply once. Muted suggestions and interrupted tails stayed out");
}

static void check_returns(void)
{
    unsigned seed=71,n=0,skips=0;
    for(unsigned scene=0;scene<4;scene++) for(unsigned lane=0;lane<3;lane++) {
        for(unsigned k=0;k<512;k++) {
            seed=sg_roll(seed+1);
            sg_idea a={{seed&15,(seed>>4)&15,(seed>>8)&15},{1+((seed>>12)&3),1+((seed>>14)&3)}};
            sg_line line={.on=1,.degree={[0]=3,[2]=6,[4]=4},.length={[0]=16,[2]=12,[4]=18}};
            sg_gesture g={.count=2,.entry=18,.late=seed%3,.room=(k%7)?0xffc0:0x5555,.gate=k&15};
            sg_bar bar={.scene=scene,.key=k%13,.weight=k%128,.drift=37,.feel=SG_GROUP|(k&15)};
            sg_pattern(&bar.recipe,k&15);
            sg_blank_line(&bar,lane);
            sg_bar before=bar;
            if(!sg_quote(&bar.recipe,&line,lane,&g,&a,k&1)) {
                ++skips;
                assert(!memcmp(&bar,&before,sizeof bar));
                if(k%7) {
                    unsigned low=15,high=0;
                    for(int i=0;i<3;i++) {
                        if(a.note[i]<low) low=a.note[i];
                        if(a.note[i]>high) high=a.note[i];
                    }
                    assert(!low && high==15);
                }
                continue;
            }
            assert(k%7 && sg_shared(&bar.recipe));
            unsigned answer=lane==2?1:2;
            sg_write(&bar,0);
            sg_clip clip;
            sg_detail clip_info; sg_pack_bar(&clip,&clip_info,&bar);
            sg_bar plain=sg_unpack_bar(&clip,clip_info);
            sg_write(&plain,1);
            for(unsigned p=0;p<4;p++) for(unsigned i=0;i<16;i++) {
                unsigned word=br_part[p].step[i];
                assert(word==br_part[p].step[16+i]);
                if(p==lane) assert(!word);
                if(p==3 || !word) continue;
                assert(br_chord_word_valid(word) && BR_STEP_NOTE(word)>=24 && BR_STEP_NOTE(word)<115);
                if(p==answer) assert((g.room&(1u<<i)) && sg_step_phase[p][i]==g.late);
            }
            int first=bar.twist[1]>>4,degree=(bar.bar&15)+(answer==1?1:10);
            unsigned t=first;
            for(int i=0;i<3;i++) {
                if(i) t+=a.gap[i-1];
                assert(t==(bar.twist[i+1]>>4));
                int pitch=sg_tonic(&bar.recipe,0)+sg_pitch(degree+a.note[i]-a.note[0]);
                assert((int)BR_STEP_NOTE(br_part[answer].step[t])==pitch);
                assert(16*t+br_seq_synth_length[answer][t]<=256);
            }
            ++n;
        }
    }
    printf("%u complete three-note choices, %u rests, exact intervals and REC reproduction\n",n,skips);
}

#include "test_signe_song.h"
#include "test_signe_tracks.h"
/* Release a sustained note about half a sixteenth after the loop point.
 * Both the first return and the next whole pass must land in time. */
static void check_tail_joins(void)
{
    memset(sg_flash,0xff,sizeof sg_flash); sg_memory_boot();
    for(unsigned scene=0;scene<4;scene++) {
        track_start(scene);
        sg.dial.drift=0;
        unsigned low=sg_tonic(&sg.dial,2);
        track_key(0,4,60);
        track_key(5,8,50);
        reach(24); play_ms(10);
        host_note_pressed=fm1_in.notes=control_key(5,0); play_ms(10);
        reach(32); play_ms(43);
        assert(sg.hand && br_live_count[2]);
        fm1_in.notes=0; play_ms(12);
        assert(sg_phrase_bars()==2 && !sg.hand && sg.tape.round==1 && sg.now.played==2);
        unsigned length=sg.take.hit[2].gate;
        assert(length>128 && length<=144);
        reach(37); play_ms(22); assert(br_seq_note[2]==low+sg_pitch(8));
        reach(56); play_ms(24); assert(br_seq_synth_length[2][56]==length);
        reach(0); play_ms(18); assert(br_seq_note[2]==low+sg_pitch(4));
        tap(BTN_PLAY);
    }
    sg_phrase p={.count=2};
    p.hit[0].step=0;
    p.hit[1].step=24;
    p.hit[1].gate=144;
    assert(sg_span(&p,0,0)==2);
    p.hit[1].gate++;
    assert(sg_span(&p,0,0)==3);
    p.hit[1].step=32; p.hit[1].gate=1;
    assert(sg_span(&p,0,0)==3);
}
#include "test_signe_ambience.h"
int main(int argc,char **argv)
{
    memset(host_project_flash,0xff,sizeof host_project_flash);
    memset(sg_flash,0xff,sizeof sg_flash);
    host_init_resources(); br_app_init(); fm1_ms=5000;
    if(argc==2 && !strcmp(argv[1],"--save-cuts")) { check_song_cuts(); return 0; }
    if(argc==2 && !strcmp(argv[1],"--foreign")) { check_foreign_songs(); return 0; }
    /* The song area of a 1 MiB backup, read only. */
    if(argc==3 && !strcmp(argv[1],"--backup")) {
        load_songs(argv[2]);
        int ok=sg_read_songs();
        printf("start=%d valid=%u serial=%u blocked=%u used=%02x\n",ok,sg_store.valid,sg_store.serial,
               sg_store.blocked,sg_store.used);
        return 0;
    }
    if(argc==2 && !strcmp(argv[1],"--archive")) {
        play_ms(21); check_archive(); check_punch(); return 0;
    }
    if(argc==2 && !strcmp(argv[1],"--tracks")) {
        play_ms(21); check_tracks(); return 0;
    }
    if(argc==2 && !strcmp(argv[1],"--level")) { play_ms(21); check_level_travel(); return 0; }
    if(argc==2 && !strcmp(argv[1],"--song")) {
        play_ms(21); sg_stop(); check_song_model(); check_motif_bank(); return 0;
    }
    if(argc==2 && !strcmp(argv[1],"--listen")) { check_player_input(); check_count_in(); check_live_ensemble(); return 0; }
    if(argc==2 && !strcmp(argv[1],"--exchanges")) { export_exchanges(); return 0; }
    if(argc==2 && !strcmp(argv[1],"--timing")) { export_timing(0); return 0; }
    if(argc==2 && !strcmp(argv[1],"--touch")) { export_timing(1); return 0; }
    if(argc==2 && (!strcmp(argv[1],"--answers") || !strcmp(argv[1],"--probes"))) {
        unsigned entries=!strcmp(argv[1],"--probes")?60:12;
        for(unsigned i=0;i<entries;i++) {
            uint8_t answer[4];
            sg_probe_answer(i,answer);
            printf("%u %u %u %u\n",answer[0],answer[1],answer[2],answer[3]);
        }
        return 0;
    }
    if(argc==2 && !strcmp(argv[1],"--scores")) { export_scores(); return 0; }
    play_ms(20);
    assert(!sg.pressing && sg.live && br_playing && sg.performing==SG_COUNTING);
    /* Let the first count start before the sound test stops playback. */
    /* A first note joins the count even with a tone shelf open. */
    host_encoder[ENC_PRESETS]=3;play_ms(11);assert(!sg_store.changed && !sg_user.tone[0][2]);
    assert(sg_shelves() && sg.live && br_playing && sg.performing==SG_COUNTING);
    audible=0;
    host_note_pressed=fm1_in.notes=control_key(3,0);play_ms(130);
    assert(audible && sg.note[3] && br_playing);
    assert(sg_shelves() && sa.rise==SA_POP && sa.win[sg_lane()]);
    fm1_in.notes=0;play_ms(20);assert(!sg.note[3]);
    /* HOME sends the shelf away before its time, with the same slide. */
    tap(BTN_HOME);assert(sg_shelves() && sg_shelf_travel()<SG_RISE);
    play_ms(SG_FALL);assert(!sg_shelves());
    tap(BTN_PLAY);
    check_ladder();
    check_filter_spans();
#if !BR_MASTER_SPLIT_CORES
    check_master_tail();
    check_master_channel();
#endif
    check_filter_level();
    check_traffic();
    check_surf_rods();
    check_art();
    check_home_priority();
    tap(BTN_SEL); assert(sg.page==SG_MIX);
    tap(BTN_SEL); assert(sg.page==SG_MIX); tap(BTN_HOME); assert(!sg.page);
    check_places();
    tap(BTN_GLO); assert(sg.page==SG_MIDI); tap(BTN_GLO); assert(!sg.page);
    check_shutter();
    play_ms(11);
    host_encoder[ENC_PRESETS]=3; play_ms(20);
    assert(sg_shelves() && !sg.variant && sg_lane()==2);
    host_encoder[ENC_PRESETS]=-3; play_ms(20);
    assert(sg_lane()==2);
    tap(BTN_HOME);
    for(int n=0;n<4;n++) {
        assert(sg.dial.scene==n);
        score_fixture(0);
        assert(sg.live && br_playing && !sg.page && !sg.guide);
        /* SELECT follows the active page. */
        for(unsigned page=SG_HOME;page<=SG_FX;page++) {
            if(page!=SG_HOME) tap(page==SG_MIX?BTN_SEL:BTN_FX);
            sg_recipe before=sg.dial;
            unsigned id=sg_instrument();
            int base=sg_filter(),shape=*sg_shape(n,sg_lane());
            int delta=page==SG_FX?-12:page==SG_MIX || shape==SG_SHAPE?-1:1;
            host_encoder[ENC_SELECT]=delta;
            play_ms(10);
            assert(sg.page==page && !sg.tape.on);
            if(page==SG_FX) {
                assert(sg.cue==sg_filter_cue && sg_instrument()==id);
                assert(br_master.fx.filter==base+delta && sg_filter()==base+delta);
            } else if(page==SG_MIX) {
                assert(sg_filter()==base && sg_instrument()==id);
                assert(sg_saved.attenuation==3 && sg.cue && !strcmp(sg.cue,"INSTRUMENT LEVEL"));
            } else assert(sg_filter()==base && sg_instrument()==id && *sg_shape(n,sg_lane())==shape+delta && strstr(sg.cue,"CHARACTER"));
            host_encoder[ENC_SELECT]=-delta; play_ms(10);
            assert(sg_instrument()==id && br_master.fx.filter==base && *sg_shape(n,sg_lane())==shape);
            assert(!memcmp(&before,&sg.dial,sizeof before) && !host_encoder[ENC_SELECT]);
        }
        int pinned=!!sg_tracks[sg_lane()].locked;
        tap(BTN_SAVE);
        if(sg_tracks[sg_lane()].locked!=pinned) tap(BTN_SAVE);
        assert(!sg_tracks[sg_lane()].locked);
        volatile br_sound_t *keys=&br_part[1].sound;
        unsigned air=sg.space[1],release=keys->release;
        host_encoder[ENC_KNOB4]=10;play_ms(24);
        assert(sg.space[1]==air+30 && sg_amb.air==air+30 && sg_amb.weight==air+30 && keys->release==release);
        host_encoder[ENC_KNOB4]=-10;play_ms(24);
        tap(BTN_HOME);
        host_encoder[ENC_KNOB4]=-16;play_ms(24);
        assert(sg.cue && !strcmp(sg.cue,"FEELING"));
        assert(sg.local[n]==16 && keys->release<release && sg_amb.air==air);
        host_encoder[ENC_KNOB4]=32;play_ms(24);
        assert(sg.local[n]==112 && keys->release>release && sg_amb.air==air);
        host_encoder[ENC_KNOB4]=-16;play_ms(24);
        assert(sg.local[n]==64 && keys->release==release);
        audible=0;
        play_ms(600);
        assert(audible);
        frame(n);
        assert(br_cached_sound[3].preset==BR_KIT_PLAITS);
        for(int p=0;p<3;p++) assert(br_is_plaits(br_cached_sound[p].preset));
        tap(BTN_SEL);
        play_ms(240);
        assert(sg.page==1 && sa.meter);
        assert(sa.needle[0] || sa.needle[1] || sa.needle[2] || sa.needle[3]);
        unsigned level=br_cached_sound[0].level;
        host_encoder[ENC_KNOB1]=-4; play_ms(20);
        assert(br_cached_sound[0].level<level);
        host_encoder[ENC_KNOB1]=4; play_ms(20);
        assert(br_cached_sound[0].level==level);
        unsigned black=0; while(!br_black_key(black)) black++;
        host_note_pressed=fm1_in.notes=1u<<black; play_ms(24);
        assert(br_cached_sound[0].mute);
        fm1_in.notes=0; play_ms(24);
        assert(!br_cached_sound[0].mute);
        tap(BTN_HOME);assert(!sa.meter);
        play_ms(3700);
        printf("scene %d bar %d position %d stored %d\n",n,sg.now.bar,sg.pos,sg.size);
        assert(sg.size);
        host_note_pressed=fm1_in.notes=1;
        play_ms(5);
        assert(sg.hand && sg.finger==1);
        fm1_in.notes=0;
        play_ms(20);
        tap(BTN_PLAY);
        sg_scene(1);
        play_ms(20);
    }
    /* Keep this cross-bar gesture at the tempo of an older saved place. */
    assert(sg.tempo==122);
    sg.tempo=88;
    sg_sync();
    /* A late touch must replace the prepared bar, without changing
     * the earlier melody or requiring a button press. */
    tap(BTN_SEL);score_fixture(0);
    assert(sg.page==1);
    play_ms(2200);
    assert(sg.ready && !sg.hand);
    unsigned start=sg.pos&15;
    uint32_t original_lead[16];
    for(unsigned i=0;i<16;i++) original_lead[i]=br_part[2].step[i];
    host_note_pressed=fm1_in.notes=1; play_ms(225);
    assert(sg.hand && sg.now.played && sg.next.played);
    assert(sg.now.pitch[start]==50);
    fm1_in.notes=0;play_ms(3940);
    assert(br_playing && !sg.hand && sg.tape.on && !sg.finger && sg.size==2);
    assert(sg.memory[0].played && sg.memory[0].pitch[start]==50);
    assert(sg.memory[0].gate[start]>=20 && sg.memory[0].gate[start]<=22);
    assert(sg.memory[1].played);
    /* Reprint both the original notes and the edit. Only a contacted
     * group can disappear, and the second playback keeps the edit. */
    sg_write(&sg.memory[0],3);
    for(unsigned j=0;j<16;j++) {
        uint32_t got=br_part[2].step[48+j];
        if(j==start) assert(BR_STEP_NOTE(got)==50);
        else if(sg.memory[0].pitch[j]==SG_BAND_STEP) assert(got==original_lead[j]);
        else assert(!got);
    }
    sg_write(&sg.memory[1],3);
    for(int i=0;i<16;i++) if(i!=start)
        assert(sg.memory[1].pitch[i]==0 || (sg.memory[1].pitch[i]==SG_BAND_STEP && original_lead[i]));
    assert(!br_part[2].step[48+start] && br_part[2].step[32+start]);
    assert(br_part[0].step[0] && br_part[1].step[0]);
    tap(BTN_HOME);assert(!sg.hand && br_playing);
    play_ms(3000);
    assert(sg.now.played==2 && sg.tape.on);
    host_note_pressed=fm1_in.notes=1;play_ms(10);
    fm1_in.notes=0;play_ms(10);
    assert(sg.hand && sg.now.played);
    play_ms(2940);
    assert(!sg.hand && sg.now.played==2);
    tap(BTN_PLAY);tap(BTN_FX);score_fixture(0);
    assert(sg.page==2);
    play_ms(542);
    /* The next input tick can cross a sixteenth boundary. */
    host_note_pressed=fm1_in.notes=1;play_ms(1);
    unsigned mark=sg.pos&15;
    assert(sg.now.pitch[mark]==50 && sg.onset==mark);
    play_ms(89);fm1_in.notes=0;play_ms(12);
    uint32_t outside_phrase[16];
    for(unsigned i=0;i<16;i++)outside_phrase[i]=br_part[2].step[i];
    tap(BTN_REC);assert(sg.cued && sg.live && !sg.hand);
    assert(BR_STEP_NOTE(br_part[2].step[16+mark])==50);
    for(unsigned p=0;p<4;p++) assert(br_step_pos[p]>=mark);
    for(unsigned i=mark+1;i<16;i++) assert(br_part[2].step[16+i]==outside_phrase[i]);
    assert(br_playing && sg.page==SG_FX);
    tap(BTN_REC);assert(!sg.cued && sg.live && br_playing);
    tap(BTN_PLAY);tap(BTN_HOME);
    check_performance();
    /* Each knob group has a distinct vantage point. */
    static const unsigned views[]={BTN_SEL,BTN_FX};
    for(int i=0;i<4;i++) {
        for(int j=0;j<2;j++) {
            tap(views[j]); play_ms(100);
            assert(sg.page==j+1);
            frame(9+4*i+j);
        }
        tap(BTN_HOME); sg_scene(1); play_ms(10);
    }
    score_fixture(0);
    /* The transport still rotates through four print buffers. There must
     * be no audible change at any boundary, even after the old outro. */
    for(unsigned world=0;world<SG_SCENES;world++){
        sg_user.selected=world;
        sg_recall();
        sg.pos=sg.ready=sg.tape.on=0;
        sg.now=(sg_bar){.recipe=sg.dial};
        sg_band();
        sg.now.feel=SG_TIME;
        sg_write(&sg.now,0);
        for(unsigned pass=0;pass<128;pass++) {
            br_step_pos[0]=16*(pass%4)+12;
            sg_tick();
            assert(sg.ready && !memcmp(&sg.next.recipe,&sg.dial,sizeof(sg_recipe)));
            unsigned start=16*((pass+1)%4);
            for(unsigned i=0;i<16;i++) {
                for(unsigned p=0;p<4;p++) {
                    assert(br_part[p].step[start+i]==br_part[p].step[i]);
                    if(p<3) assert(br_seq_synth_length[p][start+i]==br_seq_synth_length[p][i]);
                    assert(br_seq_kit_velocity[start+i][p]==br_seq_kit_velocity[i][p]);
                    assert(br_seq_kit_pitch[start+i][p]==br_seq_kit_pitch[i][p]);
                }
            }
            br_step_pos[0]=start;
            sg_tick();
            assert(!sg.ready && br_playing && !sg.now.bar && sg.now.scene==world);
        }
        assert(sg.size==SG_BARS);
        /* A late SEQ should be audible on the very next downbeat.
         * Only an explicit pattern edit returns to the original. */
        br_step_pos[0]=15;
        sg_tick();
        assert(sg.ready && !sg.next.twist[1]);
        vary();
        assert(sg.next.twist[1]==SG_REPLY && !sg.now.twist[1]);
        br_step_pos[0]=16;
        sg_tick();
        br_step_pos[0]=30;
        sg_tick();
        vary_to(0);
        assert(!sg.variant && !sg.next.twist[1]);
        br_step_pos[0]=32;
        sg_tick();
        assert(!sg.now.twist[1]);
    }
    /* Leave the synthetic playhead above and acquire real clock positions. */
    tap(BTN_PLAY); tap(BTN_HOME); tap(BTN_PLAY);
    for(int k=0;k<27;k++){
        fm1_in.notes=host_note_pressed=1<<k;
        play_ms(24);
        fm1_in.notes=0;
        play_ms(26);
        assert(!sg.black);
    }
    tap_clean();
    assert(!br_playing && sg.tape.on && sg.take.count==16 && !sg.now.played);
    for(int i=0;i<3;i++) {
        host_note_pressed=fm1_in.notes=control_key(6+2*i,0);play_ms(92);
        fm1_in.notes=0;play_ms(235);
    }
    tap(BTN_SEL);
    unsigned key=sg.dial.key;
    vary();assert(sg.variant==1 && sg.page==1 && br_playing);
    play_ms(3100);
    assert((sg.now.twist[1]&15)==texture_of(&sg.now,1) && sg.now.key==key);
    tap(BTN_EDIT);assert(sg.page==SG_EDIT && sg.variant==1 && br_playing);
    tap(BTN_EDIT);assert(!sg.page);tap(BTN_SEL);vary_to(0);
    play_ms(3100);
    /* With the variation cleared, the empty half of this two-bar
     * lead line gets the written piano. The next bar must give back
     * all three attacks and resume the exchange in the same key. */
    assert(sg.now.scene==SG_TRAIN && sg_lane()==2 && sg.now.twist[0]==SG_PATTERN);
    assert((sg.now.twist[1]&15)==texture_of(&sg.now,0) && sg.now.key==key);
    {
        unsigned off=sg.pos&48;
        uint32_t chord=br_part[1].step[off];
        assert(br_chord_word_valid(chord) && (chord&31) && (chord>>5&31));
        for(unsigned i=0;i<16;i++)assert(!br_part[2].step[off+i]);
        off=(off+16)&48;
        reach(off);
        assert(sg.now.key==key && sg.now.played==2);
        unsigned hits=0;
        for(unsigned i=0;i<16;i++) {
            unsigned note=BR_STEP_NOTE(br_part[2].step[off+i]);
            if(note) {
                assert(note==sg.now.pitch[i]);
                hits++;
            }
        }
        assert(hits==3);
    }
    assert(sg.now.twist[0]>=SG_EXCHANGE && (sg.now.twist[1]&15)==texture_of(&sg.now,0));
    tap(BTN_HOME);assert(!sg.page && !sg.guide && br_playing);
    tap(BTN_SEL);tap(BTN_SEL);
    assert(sg.page==SG_MIX && br_playing);
    tap(BTN_HOME);
    play_ms(15300);
    assert(br_playing);
    assert(sg.size>=4);
    sg_bar last=sg.memory[(sg.slot+SG_BARS-1)%SG_BARS];
    tap(BTN_REC);
    assert(br_part[0].length==64);
    assert(sg_current()->loop[3].recipe.bar==last.bar);
    assert(sg.cued && sg.live && br_playing);
    br_session_t session;
    assert(br_capture(&session) && br_session_valid(&session));
    fm1_in.buttons=(1u<<BTN_OCT_UP)|(1u<<BTN_HOME);
    host_pressed=fm1_in.buttons; play_ms(8);
    fm1_in.buttons=0;
    play_ms(180);
    assert(sg.cued && !sg.page);
    frame(4);
    uint32_t saved_bass[64];
    sg_clip capture[4];
    memcpy(capture,sg_current()->loop,sizeof capture);
    unsigned index=sg.cued-1;
    for(unsigned b=0;b<4;b++) {
        unsigned at=(sg.pos+16)&48;
        reach(at);
        for(unsigned i=0;i<16;i++) saved_bass[index*16+i]=br_part[0].step[at+i];
        index=(index+1)%4;
    }
    static br_session_t copy;
    assert(br_playing);
    int cutoff=sg_filter();
    tap(BTN_FX);
    host_encoder[ENC_SELECT]=-10; play_ms(80);
    assert(sg.cued && br_playing && sg_filter()==cutoff-10 && br_master_state.filter==cutoff-10);
    host_encoder[ENC_SELECT]=10; play_ms(80);
    assert(sg.cued && br_playing && sg_filter()==cutoff);
    tap(BTN_SEL);
    unsigned level=sg.mix[0];
    host_encoder[ENC_KNOB1]=-2; play_ms(50);
    assert(sg.mix[0]==level-6);
    host_encoder[ENC_KNOB1]=2; play_ms(50);
    tap(BTN_FX);play_ms(11);tap(BTN_EDIT);tap(BTN_FX);tap(BTN_SAVE);
    assert(sg.cued && sg.page==SG_FX && br_playing);
    check_guide(5);
    assert(br_capture(&copy));
    assert(!memcmp(capture,sg_current()->loop,sizeof capture));
    tap_clean();assert(!br_playing);
    assert_empty_score();
    static uint8_t original[sizeof host_project_flash];
    memcpy(original,host_project_flash,sizeof original);
    tap(BTN_SAVE); outside(); assert(!sg.pressing && !br_playing);
    unsigned scene=sg.dial.scene;
    sg_scene(1); play_ms(12);
    assert(!sg.pressing && sg.dial.scene!=scene);
    sg_scene(-1); play_ms(12);
    assert(!sg.pressing && sg.dial.scene==scene && !br_playing);
    play_ms(1600);
    assert(!sg_store.changed && sg_store.valid && !sg_store.blocked);
    sg_memory_boot(); play_ms(15);
    assert(!sg.pressing && br_playing && sg.dial.scene==scene);
    assert_count_only();
    tap(BTN_REC);assert(sg.cued && br_playing);
    host_note_pressed=fm1_in.notes=control_key(4,0);play_ms(120);
    fm1_in.notes=0;play_ms(20);assert(br_playing && sg.now.feel==SG_TIME);
    for(unsigned block=0;block<4;block++) {
        unsigned at=(block+1)%4*16,timeout=5000;
        while(sg.pos!=at && --timeout) play_ms(1);
        assert(timeout);
        for(unsigned j=0;j<16;j++) assert(saved_bass[16*block+j]==br_part[0].step[at+j]);
    }
    tap(BTN_PLAY);assert(!br_playing && sg.cued && sg.song==SG_KEPT);
    assert(!memcmp(original,host_project_flash,sizeof original));
    assert(br_restore(&session)); play_ms(8);
    assert(sg.pressing && !sg.live);
    tap(BTN_REC);assert(sg.live && !sg.pressing && !br_playing);
    check_guide(8);
    const uint8_t hello[]={0x7d,0x53,0x52,RD_HELLO};
    rd_host_len=0;
    assert(br_reader_frame(hello,sizeof hello));
    assert(rd_host_len>6+sizeof("LOCAL ") && rd_host_out[4]==RD_HELLO);
    assert(!memcmp(rd_host_out+6,"LOCAL ",6));
    rd_host_len=0;
    play_ms(150);
    assert(rd_host_len>20 && rd_host_out[4]==RD_SAY && !memcmp(rd_host_out+6,"LOCAL. ",7));
    for(unsigned n=0;n<4;n++) for(unsigned d=0;d<32;d++) for(unsigned v=0;v<4;v++) {
        sg_bar b=(sg_bar){.recipe=sg.dial};
        b.drift=d*4; b.scene=n; b.weight=v*42;
        for(int i=0;i<48;i++) {
            if(i<32) { b.twist[0]=0; b.bar=i; }
            else sg_pattern(&b.recipe,i-32);
            sg_write(&b,0);
            for(int p=0;p<3;p++) for(int s=0;s<16;s++) {
                uint32_t w=br_part[p].step[s];
                if(!w) continue;
                assert(br_chord_word_valid(w));
                assert(BR_STEP_NOTE(w)>=24 && BR_STEP_NOTE(w)<115 && BR_STEP_VEL(w));
            }
        }
    }
    for(unsigned n=0;n<=16;n++) for(unsigned r=0;r<16;r++) {
        unsigned pattern=sg_euclid(n,r),hits=0;
        for(unsigned i=0;i<16;i++) hits+=(pattern>>i)&1u;
        assert(hits==n);
    }
    check_groove();
    check_shapes();
    check_patterns();
    for(unsigned scene=0;scene<4;scene++) {
        sg_bar b={.scene=scene,.weight=127,.key=6,.drift=37};
        sg_pattern(&b.recipe,0);
        sg_write(&b,0);
        b.twist[0]=SG_OLD_PATTERN;
        sg_write(&b,1);
        assert(sg_harmony(b.recipe)==sg_records[scene].changes[0]);
        for(unsigned i=0;i<16;i++) {
            for(unsigned l=0;l<4;l++) assert(!br_seq_kit_micro[16+i][l]);
            if(scene==SG_PORTER) {
                assert(!!(br_part[3].step[i]&4)==((i&3)!=3));
                assert(!!(br_part[3].step[i]&1)==!(i&3));
            }
            if(scene==SG_TRAIN) assert(!!br_part[2].step[16+i]==!!(0x0908u&(1u<<i)));
        }
    }
    check_duets();
    check_exchanges();
    /* The sequencer must agree with SEND at each beat, even if the
     * playhead wraps every 15 steps. Test the actual scheduling path. */
    br_part[0].length=15;
    for(unsigned j=0;j<64;j++) br_part[0].step[j]=0;
    for(unsigned bpm=60;bpm<=220;bpm++) for(unsigned div=0;div<3;div++) {
        br_bpm=bpm;
        br_part[0].division=div;
        for(unsigned swing=0;swing<=77;swing++) {
            br_swing=swing;
            br_seq_started[0]=br_seq_next[0]=0;
            for(int beat=0;beat<9;beat++) {
                unsigned frames=0;
                for(unsigned j=0;j<(2u<<div);j++) {
                    br_seq_step(0);
                    frames+=br_seq_frames[0];
                    /* In the Local range, the offbeat can lag a straight
                     * sixteenth by at most 1/64 of a quarter note. */
                    if(div==1 && swing<=8) {
                        int q=br_engine_quarter_frames();
                        int lag=4*(int)frames-(int)(j+1)*q;
                        assert(lag>=-3 && lag<=(j&1?0:q/16));
                    }
                }
                assert(frames==br_engine_quarter_frames());
            }
        }
    }
    check_player_input();
    check_count_in();
    check_live_ensemble();
    check_last_beat();
    check_horizon();
    check_sections();
    check_lanes();
    check_steady_mix();
    check_clips();
    check_tones();
    check_timing();
    check_phrase(1,32);
    check_phrase(0,32);
    check_phrase(4,32);
    check_phrase(8,32);
    check_phrase(1,36);
    check_phrase_memory();
    check_level_travel();
    check_drawn_place();
    check_key_at_rest();
    check_scales();
    check_memory();
    check_transfers();
    check_shelves();
    check_note_strip();
    check_layers();
    check_undertones();
    check_keys_presence();
    check_sustains();
    check_tail_joins();
    check_joins();
    check_join_deadlines();
    check_recognition();
    check_copying();
    check_shared();
    check_returns();
    check_tracks();
    check_song_model();
    check_motif_bank();
    check_ambience();
    puts("Local passed");
}
