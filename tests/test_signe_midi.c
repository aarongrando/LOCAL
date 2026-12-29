/* SPDX-License-Identifier: GPL-3.0-only */
/* Real Local controls and DSP, with a 24 MHz host timer and a USB sink. */
#define BR_MIDI_CLOCK 1
#define DINGHY_HOST 1
#define SIGNE_HOST 1
#define UI_REFRESH_TEST_COUNTERS 1
#define DINGHY_DEVICE_SAVE_TEST 1
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include <assert.h>
#include <math.h>

static unsigned frame,counts[256],on[7][128],off[7][128],last;
static unsigned first[4],record_first;
static uint32_t key_start[128],key_length[128];
static uint32_t hit_at[4],gates[4];
static unsigned ticks(unsigned f) { return (uint64_t)f*24000000/FS; }
static void block(void)
{
    int32_t audio[BR_BLOCK*2]={0};
    host_ticks=ticks(frame);
    fm1_ms=5000+(uint64_t)frame*1000/FS;
    br_app_tick();
    if(br_midi_clock_enabled) br_engine_clock_dma_edge(host_ticks,(frame/BR_BLOCK)&1,BR_BLOCK);
    fm1_midi_out_block_start(&br_midi_out_schedule,host_ticks);
    assert(app_audio(audio,BR_BLOCK)==FM1_AUDIO_RENDER_OK);
    while(fm1_midi_out_pending(&br_midi_out_schedule)) {
        unsigned slot=br_midi_out_schedule.read%FM1_MIDI_OUT_SLOTS;
        uint32_t due=br_midi_out_schedule.event[slot].due,pkt;
        assert(fm1_midi_out_pop(&br_midi_out_schedule,due,&pkt));
        assert((int32_t)(due-last)>=0);
        last=due;
        unsigned st=pkt>>8&255,ch=st&15,key=pkt>>16&127;
        if(record_first) first[4-record_first--]=st;
        counts[st]++;
        if(st<0xf0) {
            assert(ch<7);
            if(ch==1) {
                if(st>>4==9) key_start[key]=due;
                else key_length[key]=due-key_start[key];
            }
            if(ch>=3) {
                assert(key==br_drum_lane_note(ch-3));
                if(st>>4==9) {
                    assert(on[ch][key]==off[ch][key]);
                    hit_at[ch-3]=due;
                } else {
                    unsigned dt=due-hit_at[ch-3];
                    /* Regular hits get 20 ms. Stop, choke or a fast
                     * retrigger may close the gate earlier. */
                    assert(dt<481000u);
                    if(dt>=479000u) ++gates[ch-3];
                }
            }
            if(st>>4==9) { assert(pkt>>24); on[ch][key]++; }
            else { assert(st>>4==8 && off[ch][key]<on[ch][key]); off[ch][key]++; }
        }
    }
    frame+=BR_BLOCK;
}
static void run(unsigned n) { while(n--) block(); }
static void tap(unsigned b)
{
    host_pressed=fm1_in.buttons=1u<<b; block();
    fm1_in.buttons=0;host_released=1u<<b; block();
}
static void knob(unsigned k,int n)
{
    assert(sg.page==SG_MIDI);
    host_encoder[ENC_KNOB1+k]=n;
    block();
}
static void event(unsigned status,unsigned sample)
{
    unsigned i=mq_w++%64;
    mq[i][0]=status;mq[i][1]=mq[i][2]=0;
    mq_time[i]=ticks(sample);mq_stamped[i]=1;
}
static void command(unsigned st) { event(st,frame); run(3); }
/* Keep the external clock running across hand starts and stops. At each
 * of four rates the button lands on a different side of a DMA edge. */
static void check_hand_starts(void)
{
    for(unsigned rate=0;rate<4;rate++) {
        unsigned bpm=(unsigned[]){82,120,137,174}[rate];
        unsigned start=frame,i=0,cycle=0,at=306;
        for(unsigned b=0;cycle<24;b++) {
            unsigned pulse=start+(uint64_t)i*FS*60/(24*bpm);
            if(pulse<=frame) { event(0xf8,pulse); ++i; }
            if(b==at || b==at+10) {
                assert(br_midi_clock_active);
                assert(br_playing==(b!=at));
                host_pressed=fm1_in.buttons=1u<<BTN_PLAY;
            } else if(fm1_in.buttons) { host_released=fm1_in.buttons;fm1_in.buttons=0; }
            block();
            if(b==at+11) {
                assert(!br_playing);
                at+=15+cycle%7;
                cycle++;
            }
        }
        run(230);assert(!br_midi_clock_active);
    }
    puts("96 starts by hand with free-running external clock passed");
}
static void pulses(unsigned n)
{
    unsigned start=frame,i=0;
    while(frame<start+n*FS/48) {
        if(i<n && start+i*FS/48<=frame) event(0xf8,start+i++*FS/48);
        block();
    }
}
/* A quiet sustained tone overlaps its own repeats. The send and feedback
 * keep trading sides. Look for clicks in the stereo difference, which
 * disappear entirely in a mono recording. */
static void check_echo_pan(void)
{
    br_fx_controls_t c={0};
    br_fx_track_t st={0};
    br_sound_t lead=br_part[2].sound;
    br_fx_config_t fx=br_part[0].fx;
    br_fx_prepare_track_controls(0,&lead,&fx,&c,sg.tempo);
    assert(c.delay_width_q15 && c.delay_engine==BR_DELAY_TAPE);
    st.delay_storage_shift=c.delay_storage_shift;
    st.delay_last_time=c.delay_time;
    int16_t saved[BR_FX_DELAY_SAMPLES];
    memcpy(saved,br_delay_line[0],sizeof saved);
    memset(br_delay_line[0],0,sizeof saved);
    double mid=0,side=0,edges=0;
    int last=0;
    for(unsigned at=0;at<4*c.delay_time;at+=BR_BLOCK) {
        int32_t in[BR_BLOCK],out[BR_BLOCK][2];
        for(unsigned i=0;i<BR_BLOCK;i++)
            in[i]=(int32_t)(2000*sin(6.28318530718*233*(at+i)/FS));
        br_fx_stage_delay_block(&st,BR_PARTS,0,0,0,0,0,in,BR_BLOCK,&c,out);
        for(unsigned i=0;i<BR_BLOCK;i++) {
            int m=out[i][0]-in[i],s=br_fx_delay_side_of(out[i][1]);
            if(at+i>=2*c.delay_time) {
                mid+=m*m;
                side+=s*s;
                edges+=(s-last)*(s-last);
            }
            last=s;
        }
    }
    memcpy(br_delay_line[0],saved,sizeof saved);
    /* The 233 Hz tone alone gives 0.0011 first-difference power
     * relative to signal power. Allow modulation, but require both a
     * smooth return and audible stereo separation. */
    assert(mid>0 && side>0.01*mid && edges<0.005*side);
}
static void check_shape(void)
{
    tap(BTN_PLAY); assert(!br_playing);
    for(unsigned scene=0;scene<4;scene++) {
        if(scene) { sg_scene(1); block(); }
        assert(sg.dial.scene==scene);
        /* Measure the full travel from centre, including the kit's
         * shared response. Opening sounds have individual settings. */
        for(unsigned p=0;p<3;p++) *sg_shape(scene,p)=0;
        sg_mix();
        /* Reverb and Echo keep their full travel. Every room lets the
         * player take both returns to zero without thinning the bass. */
        unsigned air=sg.space[1],rv=sg.reverb,echo=sg.space[0],last_room=0,last_tape=0;
        unsigned cut=br_part[0].sound.filter,send=br_part[1].sound.reverb;
        sg.space[1]=0; sg_mix();
        assert(br_part[0].sound.filter>cut && br_part[1].sound.reverb==send);
        sg.space[1]=air;
        unsigned first[7],last_fb=0;
        for(unsigned pos=0;pos<=127;pos++) {
            sg.reverb=pos;
            sg_mix();
            assert(br_part[0].sound.filter==cut && sg.space[1]==air);
            assert(!pos || (br_part[2].sound.delay==last_tape && br_part[0].fx.delay_feedback==last_fb));
            unsigned v[7]={br_master.reverb_size,br_master.reverb_decay};
            for(unsigned i=0;i<5;i++) v[2+i]=br_master.reverb_extra[i];
            if(!pos) memcpy(first,v,sizeof v);
            if(pos==127) for(unsigned i=0;i<7;i++) assert(v[i]!=first[i] && v[i]<=127);
            sg.space[0]=pos;
            sg_mix();
            const volatile br_sound_t *bass=&br_part[0].sound,*keys=&br_part[1].sound;
            const volatile br_sound_t *lead=&br_part[2].sound;
            assert(br_master.reverb_size==v[0] && br_master.reverb_decay==v[1]);
            for(unsigned i=0;i<5;i++) assert(v[2+i]==br_master.reverb_extra[i]);
            assert(br_part[0].fx.delay_feedback>=last_fb && br_part[0].fx.delay_feedback<100);
            last_fb=br_part[0].fx.delay_feedback;
            if(pos<=64 || pos==127) assert(!!br_part_pending[0].delay_width==(pos==127));
            assert(!bass->reverb && !bass->delay && bass->pan==64);
            assert(keys->pan<64 && lead->pan>64);
            assert(keys->reverb==lead->reverb && keys->delay<=lead->delay);
            assert(lead->reverb>=last_room && lead->reverb<=127);
            assert(lead->delay>=last_tape && lead->delay<=127);
            if(!pos || pos==127) assert(lead->reverb==pos && lead->delay==pos);
            if(pos==64) assert(keys->reverb>pos && keys->delay>pos);
            last_room=lead->reverb;
            last_tape=lead->delay;
        }
        check_echo_pan();
        sg.space[0]=echo; sg.reverb=rv; sg_mix();
        int kt=br_part[3].sound.timbre;
        for(unsigned id=0;id<9;id++) {
            unsigned p=id/3;
            sg_select_instrument(id);
            const sg_tone *tone=sg_sound(scene,p);
            const sg_patch *b=&tone->bank;
            const volatile br_sound_t *s=&br_part[p].sound;
            /* At the centre all 36 patches keep their original envelope.
             * Every turn lengthens or holds each stage, never shortens it. */
            assert(s->attack==b->a && s->decay==b->d && s->sustain==b->s && s->release==b->r);
            unsigned decay=0,sustain=0,release=0,cutoff=s->filter;
            for(unsigned pos=0;pos<=127;pos++) {
                sg.local[scene]=pos; sg_mix();
                assert(s->decay>=decay && s->sustain>=sustain && s->release>=release);
                assert(s->filter==cutoff);
                if(pos==96) {
                    assert(s->attack==b->a+(p?5:1));
                    assert(s->release==b->r+(p?(112-b->r)/2:7));
                }
                assert(s->attack<=127 && s->decay<=127 && s->sustain<=127 && s->release<=127);
                if(!pos) assert(!s->sustain && s->decay==64 && s->release==38);
                decay=s->decay; sustain=s->sustain; release=s->release;
            }
            assert(release>b->r && decay>b->d);
            sg.local[scene]=64; sg_mix();
            unsigned level=s->level,other=(p+1)%3;
            unsigned center=s->sg_layer;
            /* The tape head belongs to the place. Switching sounds
             * cannot retime an audible echo or leave a piano's touch
             * patch connected to the next sound on that track. */
            static const unsigned division[]={2,7,8,5};
            for(unsigned k=0;k<3;k++) {
                const volatile br_fx_config_t *fx=&br_part[k].fx;
                assert(fx->delay_engine==BR_DELAY_TAPE);
                assert(br_fx_delay_note_index(fx->delay_time)==division[scene]);
                assert(fx->delay_time==br_part[0].fx.delay_time);
                assert(fx->delay_feedback==br_part[0].fx.delay_feedback);
                assert(!br_part_pending[k].delay_short);
            }
            assert(!br_part[0].sound.delay && !br_part[0].fx.mod_mix);
            if(p==1) {
                const volatile br_route_config_t *v=&br_part[p].mod.route[0];
                int piano=scene==SG_TRAIN && id==3;
                if(piano) assert(b->model==1 && v->amount==12);
                assert(v->enabled==(b->model==3 || piano));
                if(v->enabled) assert(v->source==BR_SOURCE_VELOCITY &&
                                      v->target==BR_TARGET_TIMBRE && v->amount>0);
            }
            /* A large patch trim must not use up the fader early. */
            unsigned previous=0;
            for(unsigned pos=0;pos<=127;pos++) {
                sg.mix[p]=pos; sg_mix();
                assert(s->level>=previous && s->level<=127);
                if(pos==0) assert(!s->level);
                if(pos==92) assert(s->level==level && level==tone->trim);
                if(pos<=123) assert(s->level<127);
                previous=s->level;
            }
            assert(previous>level);
            sg.mix[p]=92; sg_mix();
            assert(center==SG_SHAPE && s->sg_colour==scene*9+id);
            br_sound_t quiet=br_part[other].sound;
            for(int j=-32;j<=32;j++) {
                host_encoder[ENC_SELECT]=j?j:0;
                block();
                assert(sg_instrument()==id && *sg_shape(scene,p)==j);
                assert(s->sg_layer<=127 && br_part[p].fx.mod_mix<=127);
                assert(!br_part_pending[p].delay_width);
                assert(s->sg_layer==j+SG_SHAPE && s->sg_colour==scene*9+id);
                if(j==32) assert(s->sg_layer>center);
                if(!j) assert(s->sg_layer==center);
                assert(br_part[3].sound.timbre==kt+j/4 && s->level==level);
                assert(!memcmp(&quiet,(const void*)&br_part[other].sound,sizeof quiet));
                assert(s->tune==12*sg_octave(scene,p) && s->preset==BR_FIRST_PLAITS+b->model);
                assert(s->timbre<=127 && s->plaits_harmonics<=127 && s->color<=127 && s->plaits_aux<=127);
                if(b->model==1 || b->model==3 || b->model==6 || b->model==10) assert(s->plaits_harmonics==b->h);
                /* LOCAL renders only OUT for the phase-distortion model. */
                if(b->model==1) {
                    assert(!s->plaits_aux && b->lfo_target!=BR_TARGET_OUTPUT && b->env_target!=BR_TARGET_OUTPUT);
                    for(unsigned r=0;r<BR_ROUTES;r++) {
                        const volatile br_route_config_t *v=&br_part[p].mod.route[r];
                        assert(!v->enabled || v->target!=BR_TARGET_OUTPUT);
                    }
                }
                if(j==32 || j==-32) {
                    const sg_response *r=j<0?&tone->left:&tone->right;
                    assert(s->timbre==br_clip(b->t+r->timbre,0,127));
                    assert(s->color==br_clip(b->m+r->morph,0,127));
                    assert(s->plaits_aux==br_clip(b->aux+r->mix,0,127));
                    assert(s->plaits_harmonics==br_clip(b->h+r->harmonics,0,127));
                }
                if(j) sg_turn_shape(-2*j);
                assert(!*sg_shape(scene,p) && s->timbre==b->t && s->color==b->m &&
                       s->plaits_harmonics==b->h && s->plaits_aux==b->aux);
            }
        }
        for(unsigned lane=0;lane<3;lane++) {
            sg_select_instrument(3*lane);
            sg_turn_shape(1+scene+lane);
            for(unsigned tone=1;tone<=3;tone++) {
                host_encoder[ENC_ALGORITHM]=1; block();
                assert(sg_lane()==lane && sg_instrument()==3*lane+tone%3);
                assert(*sg_shape(scene,lane)==1+scene+lane);
                assert(br_part[lane].sound.sg_layer==SG_SHAPE+1+scene+lane);
            }
        }
    }
    assert(sg_commit());
    sg_memory_boot();
    for(unsigned scene=0;scene<4;scene++)for(unsigned lane=0;lane<3;lane++)
        assert(*sg_shape(scene,lane)==1+scene+lane);
    sg_defaults(3);
    for(unsigned lane=0;lane<3;lane++)assert(!*sg_shape(3,lane) && *sg_shape(2,lane)==lane+3);
    sg_recall();assert(sg_prepare());
    sg_select_instrument(1);sg_turn_shape(32);
    unsigned color=br_part[0].sound.color;
    sg.dial.weight=127;sg_mix();
    assert(br_part[0].sound.color==color && !br_part[0].sound.filter_resonance);
    /* Include the live Rhythm path when exercising the packed waves.
     * Turning either dial first must land on the same corner. */
    for(unsigned id=0;id<SG_TONES;id++) {
        sg_select_instrument(id);
        const sg_patch *bank=&sg_sound(SG_TRAIN,0)->bank;
        if(bank->model!=13)continue;
        for(int k=-SG_SHAPE;k<=SG_SHAPE;k++) {
            *sg_shape(SG_TRAIN,0)=k;
            for(unsigned amount=102;amount<=127;amount++) {
                sg.dial.weight=amount; sg_mix();
                const volatile br_sound_t *s=&br_part[0].sound;
                unsigned extra=bank->lfo_target==BR_TARGET_COLOR?bank->lfo_depth:0;
                assert(s->timbre<=90 && s->color+extra<=90);
            }
        }
    }
    puts("36 macros, 2340 positions, exact detents, shared drum colour and journal passed");
}
static void clear_stopped(void)
{
    br_step_metadata_clear();
    sg_empty();
}
/* A restart begins with no song waiting. */
#define sg_memory_boot() (sg.song=0,sg_memory_boot())
static void check_output(void)
{
    for(unsigned i=0;i<4;i++)sg_defaults(i);
    sg_user.selected=0; sg_recall(); assert(sg_prepare()); sg_home();
    tap(BTN_SEL);assert(sg.page==SG_MIX);
    /* Use a synth and a drum machine with the FM-1's own sound down.
     * A performance mute still has to silence the external player. */
    for(unsigned k=0;k<4;k++) host_encoder[ENC_KNOB1+k]=-127;
    run(3);
    for(unsigned p=0;p<4;p++) assert(!sg.mix[p] && !br_part[p].sound.level);
    tap(BTN_PLAY);
    unsigned hits=on[5][46],key=0;
    run(150);
    assert(on[5][46]>hits && on[5][46]==off[5][46]);
    for(unsigned i=0;i<27;i++) if(br_black_key(i) && br_key_place(i)==3) key=1u<<i;
    assert(key);
    host_note_pressed=fm1_in.notes=key;run(2);
    assert(br_part[3].sound.mute);
    hits=on[5][46];run(150);
    assert(on[5][46]==hits);
    fm1_in.notes=0;run(2);assert(!br_part[3].sound.mute);
    run(150);assert(on[5][46]>hits);
    tap(BTN_PLAY);
    tap(BTN_GLO);assert(sg.page==SG_MIDI);
    knob(SG_CLOCK,1);
    run(10);
    assert(counts[0xf8] && !counts[0xfa]);
    knob(SG_TRANSPORT,1);
    record_first=4;
    /* From a stop a key sounds alone. PLAY sends Start with its clock. */
    host_note_pressed=fm1_in.notes=1;run(5);
    assert(!br_playing && !counts[0xfa] && on[2][50]==1);
    fm1_in.notes=0;run(5);
    assert(off[2][50]==1 && !br_live_count[2] && !sg.performing && !sg.take.count);
    memset(on,0,sizeof on);memset(off,0,sizeof off);memset(first,0,sizeof first);record_first=4;
    host_pressed=fm1_in.buttons=1u<<BTN_PLAY;block();host_released=fm1_in.buttons;fm1_in.buttons=0;
    host_note_pressed=fm1_in.notes=1;run(5);
    assert(br_playing && counts[0xfa]==1 && on[2][50]==1);
    assert(sg.page==SG_MIDI && sg.cue && !strcmp(sg.cue,"TRANSPORT OUT") && sg.meter==64);
    assert(first[0]==0xfa && first[1]==0xf8 && first[2]==0x95);
    tap(BTN_OCT_UP);
    knob(SG_NOTES_OUT,-1);
    assert(off[2][50]==1 && br_live_count[2]);
    fm1_in.notes=0;run(4);
    assert(off[2][50]==1 && !off[2][62]);
    knob(SG_NOTES_OUT,-1);
    host_note_pressed=fm1_in.notes=1;run(5);
    assert(on[2][62]==1);
    fm1_in.notes=0;run(7);
    assert(off[2][62]==1);
    /* The other end hears the key and the scale too. A key held through a
     * turn lets go of the note it sent. Third white key, D up to F. */
    sg_scale[0]=SG_OWN_KEY+1;sg_scale[1]=4;sg_keep_scale();
    unsigned third=0;
    for(unsigned i=0;i<27;i++) if(!br_black_key(i) && br_key_place(i)==2) third=1u<<i;
    host_note_pressed=fm1_in.notes=third;run(5);
    assert(on[2][66]==1 && !on[2][65]);
    sg_scale[0]=SG_OWN_KEY;sg_scale[1]=0;sg_keep_scale();run(5);
    fm1_in.notes=0;run(7);
    assert(off[2][66]==1 && !off[2][65] && !br_live_count[2]);
    knob(SG_KIT_OUT,-1);
    unsigned before=counts[0xf8],kick=counts[0x93],hat=counts[0x95];
    sg.tempo=120;sg_mix();run(345);
    assert(counts[0xf8]-before==96 || counts[0xf8]-before==97);
    assert(counts[0x93]==kick && counts[0x95]==hat);
    knob(SG_CLOCK,-1);
    before=counts[0xf8];run(25);
    assert(counts[0xf8]==before && !counts[0xfc]);
    tap(BTN_PLAY); assert(!br_playing && counts[0xfc]==1);
    knob(SG_TRANSPORT,-1);
    knob(SG_NOTES_OUT,2);knob(SG_KIT_OUT,1);
    assert(sg.song==SG_KEPT); clear_stopped(); /* The bar below is written by hand. */
    memset(counts,0,sizeof counts);
    for(unsigned p=0;p<3;p++)br_part[p].step[0]=BR_NOTE_STEP(48+7*p,93);
    br_part[3].step[0]=15;sg.performing=SG_PLAYING;br_playing=1;
    run(6);
    for(unsigned i=0;i<7;i++)assert(counts[0x90+i]);
    for(unsigned i=0;i<4;i++)assert(gates[i] && !sg_drum_release[i]);
    knob(SG_NOTES_OUT,-3); run(2);
    for(unsigned i=0;i<7;i++)assert(counts[0x80+i]==counts[0x90+i]);
    tap(BTN_PLAY);
    assert(!counts[0xfa] && !counts[0xfc] && !counts[0xf8]);
    assert(br_midi_out_schedule.sent[SG_NOTES_OUT] && br_midi_out_schedule.sent[SG_KIT_OUT]);
    assert(br_midi_out_schedule.sent[SG_CLOCK] && br_midi_out_schedule.sent[SG_TRANSPORT]);
    for(unsigned p=0;p<4;p++) sg.mix[p]=92;
    sg_mix();
    puts("Live octave, note ownership, all seven destinations and independent outputs passed");
}
/* Resume in the middle of the DAW's arrangement. The performance has
 * its own position. A host's song cursor must not stop or rewind it. */
static void check_daw_continue(void)
{
    assert(!br_playing && br_midi_clock_enabled && !br_midi_clock_hand);
    run(230);
    unsigned start=frame,i=0,paused=0;
    while(i<144) {
        unsigned pulse=start+i*FS/48;
        if(pulse<=frame) {
            if(!i) event(0xfa,pulse);
            if(i==56 || i==108) event(0xfc,pulse);
            if(i==65 || i==117) {
                assert(!br_playing && br_step_pos[0]>=8);
                paused=br_step_pos[0];
            }
            if(i==72 || i==124) {
                unsigned slot=mq_w%64;
                event(0xf2,pulse);
                mq[slot][1]=i==72?32:0;
                mq[slot][2]=i==72?3:0;
                event(0xfb,pulse);
            }
            if(i==83 || i==135)
                assert(br_playing && br_step_pos[0]>paused && br_step_pos[0]<=paused+3);
            event(0xf8,pulse); ++i;
        }
        block();
    }
    command(0xfc);assert(!br_playing);
}
static void check_gate_edges(void)
{
    /* Two strokes in one block, a full queue at release time and an
     * output disabled mid-hit. Exercise the actual scheduler. */
    assert(!br_midi_out_block_count && !br_playing);
    unsigned state=sg_tx;
    sg_tx=SG_TX_KIT; br_playing=1;
    br_midi_out_frame=13; br_midi_out_kit_hit(1,72);
    br_midi_out_frame=44; br_midi_out_kit_hit(1,94);
    assert(br_midi_out_block_count==3 && sg_drum_release[1]==45+FS/50);
    assert((br_midi_out_block[1].packet&0xffff)==0x8408);
    assert(br_midi_out_block[1].due==br_midi_out_block[2].due);
    br_midi_out_block_count=BR_MIDI_OUT_BLOCK_EVENTS;
    sg_drum_gates(FS/50+60);
    assert(sg_drum_release[1]==1);
    br_midi_out_block_count=0;
    sg_drum_gates(BR_BLOCK);
    assert(!sg_drum_release[1] && br_midi_out_block_count==1);
    br_midi_out_kit_hit(3,100); sg_tx=0;
    sg_drum_gates(BR_BLOCK);
    assert(!sg_drum_release[3] && br_midi_out_block_count==3);
    br_midi_out_frame=br_midi_out_block_count=br_playing=0;
    sg_tx=state;
}
/* STOP keeps the song. Most of these cases begin with none waiting. */
static void check_receive(void)
{
    clear_stopped();
    knob(SG_TRANSPORT,-1);assert(!br_playing);
    /* A busy controller on the same cable must not play notes, pick
     * patches, move any dials or alter a held line. */
    unsigned selected=sg_instrument(),unchanged=sg_checksum();
    for(unsigned ch=0;ch<16;ch++) {
        for(unsigned st=0x80;st<=0xe0;st+=16) {
            unsigned i=mq_w%64;
            event(st+ch,frame);
            mq[i][1]=st==0xc0?1:67;mq[i][2]=100;
        }
        block();
        assert(!br_playing && !sg.finger && sg_instrument()==selected && sg_checksum()==unchanged);
        for(unsigned p=0;p<3;p++) assert(!br_live_count[p]);
    }
    host_note_pressed=fm1_in.notes=1;run(4);
    assert(!br_playing && br_live_count[2] && sg.cue &&
           !strcmp(sg.cue,"TRANSPORT IN") && sg.meter==0);
    fm1_in.notes=0;run(3);
    command(0xfa);assert(br_playing && sg.performing==SG_COUNTING);
    run(171);command(0xfc);assert(!br_playing);
    unsigned held=br_step_pos[0];
    assert(held>=6);run(24);command(0xfb);
    assert(br_playing && br_step_pos[0]>=held);
    command(0xfc);
    knob(SG_CLOCK,-1);run(8);
    assert(!br_playing && br_midi_clock_enabled && !br_midi_clock_hand);
    command(0xfa);tap(BTN_PLAY);pulses(32);
    assert(!br_playing); /* local STOP cancels a START awaiting its first clock */
    run(230);
    command(0xfa);assert(!br_playing);
    unsigned start=frame,i=0;
    while(frame<start+2*FS) {
        if(start+i*FS/48<=frame)event(0xf8,start+i++*FS/48);
        block();
        if(i==1 && frame>=start+3*BR_BLOCK)assert(br_playing && br_step_pos[3]==0);
    }
    assert(br_playing && br_midi_clock_active && br_midi_clock_bpm>=119 && br_midi_clock_bpm<=121);
    assert(br_step_pos[0]>=15 && br_step_pos[0]<=16);
    command(0xfc);assert(!br_playing);
    check_daw_continue();
    knob(SG_TRANSPORT,1);assert(br_midi_clock_hand);
    command(0xfa);command(0xfb);assert(!br_playing);
    pulses(30);
    assert(br_midi_clock_active && !br_playing);
    knob(SG_NOTES_OUT,1);
    unsigned serial=sg_store.serial;
    pulses(140);
    assert(!br_playing && br_midi_clock_active && !sg_store.changed && sg_store.serial!=serial);
    tap(BTN_PLAY);pulses(60);
    assert(br_playing && sg.performing==SG_COUNTING && br_step_pos[0]>=9);
    command(0xfc);assert(br_playing);
    tap(BTN_PLAY);assert(!br_playing);
    pulses(30);
    /* The clock runs, but a key alone does not join it. After PLAY it is
     * the pickup, even before the first pulse. */
    host_note_pressed=fm1_in.notes=1;pulses(20);
    assert(!br_playing && !sg_armed && !sg.performing);
    fm1_in.notes=0;pulses(5);
    unsigned bass=counts[0x90],lead=counts[0x92];
    tap(BTN_PLAY);
    host_note_pressed=fm1_in.notes=1;pulses(20);
    assert(br_playing && sg.performing==SG_PLAYING && sg.hand);
    /* A lone exploratory key drops back to the count. Give it a line. */
    fm1_in.notes=0;pulses(5);
    host_note_pressed=fm1_in.notes=4;pulses(13);
    fm1_in.notes=0;pulses(192);
    assert(br_playing && sg.performing==SG_PLAYING && sg.size>=2);
    assert(counts[0x92]==lead+2 && counts[0x90]==bass);
    tap(BTN_PLAY);assert(!br_playing);
    assert(!counts[0xfa] && !counts[0xfc] && !counts[0xf8]);
    run(230);assert(!br_midi_clock_active);
    assert(sg_commit());sg_memory_boot();run(4);
    assert(!br_playing && br_midi_clock_enabled && br_midi_clock_hand);
    assert(sg_user.midi[SG_NOTES_OUT]==SG_TX_KEYS);
    tap(BTN_PLAY);assert(sg_armed && !br_playing);
    tap(BTN_PLAY);assert(!sg_armed && !br_playing);
    pulses(5);assert(!br_playing);
    run(230);
    tap(BTN_PLAY);assert(sg_armed);
    pulses(2);assert(br_playing && !sg_armed);
    tap(BTN_PLAY);run(230);
    check_hand_starts();
    tap(BTN_HOME);assert(!sg.page);
    tap(BTN_GLO);knob(SG_CLOCK,1);
    assert(!br_midi_clock_enabled);tap(BTN_PLAY);assert(br_playing);
    tap(BTN_PLAY);knob(SG_TRANSPORT,1);
    assert(!br_playing && sg_commit());
    sg_memory_boot();run(24);
    assert(!br_playing && !counts[0xfa] && !counts[0xfc] && !counts[0xf8]);
    tap(BTN_PLAY);run(12);
    assert(br_playing && counts[0xfa]==1 && !counts[0xf8]);
    tap(BTN_PLAY);
    assert(!br_playing && counts[0xfc]==1);
    puts("Transport alone, clock follow from pulse one, no echo and routing recall passed");
}
static void check_keys_chord(void)
{
    sg_stop();
    sg_drop_tracks();
    sg_defaults(0); sg_user.selected=0;
    sg_user.midi[SG_NOTES_OUT]=SG_TX_BAND;
    sg_user.midi[SG_CLOCK]=sg_user.midi[SG_TRANSPORT]=SG_OFF;
    sg_recall(); assert(sg_prepare()); sg_home();
    sg_select_instrument(3);
    sg.tempo=120; sg_mix();
    const unsigned notes[]={50,54,57};
    unsigned keys[3]={0};
    for(unsigned i=0;i<27;i++) if(!br_black_key(i) && br_key_place(i)<=4 && !(br_key_place(i)&1))
        keys[br_key_place(i)/2]=1u<<i;
    for(unsigned stagger=0;stagger<2;stagger++) {
        if(!br_playing) { clear_stopped(); sg_count_in(1); } /* PLAY goes down with the first key. */
        unsigned before[3];
        for(unsigned i=0;i<3;i++) {
            assert(keys[i]);
            before[i]=on[1][notes[i]];
            assert(before[i]==off[1][notes[i]]);
        }
        /* Reverse order on purpose. The chord that reaches the synth
         * and the cable must still start at its lowest note. */
        if(stagger) for(int i=2;i>=0;i--) {
            fm1_in.notes|=host_note_pressed=keys[i]; block();
        } else host_note_pressed=fm1_in.notes=keys[0]|keys[1]|keys[2];
        run(82);
        fm1_in.notes=0;run(3);
        assert(sg.take.count==3 && sg.take.hit[0].phase==sg.take.hit[2].phase);
        assert(sg_distance(sg.take.hit[0].gate,sg.take.hit[2].gate)<=2 && sg.take.hit[0].gate>=56);
        for(unsigned i=0;i<3;i++) assert(on[1][notes[i]]==before[i]);
        unsigned timeout=850;
        while(sg.pos<32 && --timeout)block();
        assert(timeout);
        run(22);
        assert(br_seq_note[1]==50);
        for(unsigned i=0;i<3;i++) {
            assert(on[1][notes[i]]==before[i]+1);
            assert(off[1][notes[i]]==before[i]);
        }
        run(80);
        for(unsigned i=0;i<3;i++) assert(off[1][notes[i]]==before[i]+1);
        tap(BTN_PLAY);run(4);
    }
    /* A short top note may finish while the root rings, or vice
     * versa. Check the USB deadlines on two full turns, including a
     * roll over an already sounding key and a tie through beat one. */
    for(unsigned mode=0;mode<4;mode++) {
        if(!br_playing) { clear_stopped(); sg_count_in(1); } /* PLAY goes down with the first key. */
        unsigned long_key=mode&1?2:0,short_key=2-long_key;
        unsigned long_note=notes[long_key],short_note=notes[short_key];
        unsigned before=on[1][long_note],short_before=on[1][short_note];
        host_note_pressed=fm1_in.notes=keys[long_key];
        if(mode>=2)run(55);
        host_note_pressed|=keys[short_key];
        fm1_in.notes|=keys[short_key];
        run(36);
        fm1_in.notes=keys[long_key]; run(mode==3?356:161);
        fm1_in.notes=0;run(5);
        assert(on[1][long_note]==before && on[1][short_note]==short_before);
        for(unsigned turn=1;turn<=2;turn++) {
            unsigned timeout=860;
            while(off[1][long_note]<before+turn && --timeout) block();
            assert(timeout && on[1][long_note]==before+turn);
            assert(off[1][short_note]==short_before+turn && on[1][short_note]==short_before+turn);
            unsigned length=36+(mode>=2?55:0)+(mode==3?356:161);
            assert(sg_distance(key_length[long_note],ticks(length*BR_BLOCK))<ticks(4*BR_BLOCK));
            assert(sg_distance(key_length[short_note],ticks(36*BR_BLOCK))<ticks(2*BR_BLOCK));
        }
        tap(BTN_PLAY);run(4);
    }
    puts("Simultaneous and staggered Keys voices kept independent releases on both MIDI repeats");
}
/* A source with an offset must not lift the quiet side of a stereo
 * return. Exercise both paths used by Drive, including an in-place
 * pass and the final odd block. Then test the bottom register. */
static void check_bus_center(void)
{
    int32_t x[BR_BLOCK],y[BR_BLOCK];
    for(unsigned p=0;p<BR_PARTS;p++) {
        /* The four-word silence shortcut must preserve sub-sample DC
         * through a partial word group, even at both rounding edges. */
        unsigned shift=(p==1||p==2)?9:10;
        int half=1<<(shift-1);
        for(int sign=-1;sign<=1;sign+=2)for(int edge=-1;edge<=1;edge++)
        for(unsigned first=0;first<18;first++) {
            int mean=sign*half+edge;
            br_fx_track[p].sg_dc=mean;
            memset(x,0,sizeof x);
            x[first]=sign*1200000;
            memcpy(y,x,sizeof x);
            sg_center_bus(p,y,y,17);
            for(unsigned i=0;i<17;i++) {
                int v=br_clip(x[i],-1048576,1048576)-((mean+half)>>shift);
                mean+=v;
                assert(y[i]==v);
            }
            assert(mean==br_fx_track[p].sg_dc && y[17]==x[17]);
        }
        br_fx_track[p].sg_dc=0;
        for(int sign=-1;sign<=1;sign+=2) {
            for(unsigned i=0;i<BR_BLOCK;i++)x[i]=sign*65000;
            sg_center_bus(p,x,y,BR_BLOCK);
            assert(y[0]==x[0]);
            for(unsigned i=0;i<64;i++)sg_center_bus(p,x,y,BR_BLOCK);
            for(unsigned i=0;i<BR_BLOCK;i++)assert(!y[i]);
            for(unsigned i=0;i<64;i++) {
                memset(y,0,sizeof y);
                sg_center_bus(p,y,y,BR_BLOCK-1);
            }
            for(unsigned i=0;i<BR_BLOCK;i++)assert(!y[i]);
        }
    }
    /* Less than 0.3 dB of loss at low C on the bass lane. */
    double before=0,after=0;
    for(unsigned b=0;b<200;b++) {
        for(unsigned i=0;i<BR_BLOCK;i++)
            x[i]=(int32_t)(30000*sin((b*BR_BLOCK+i)*6.283185307179586*32.703/FS));
        sg_center_bus(0,x,y,BR_BLOCK);
        if(b>=30)for(unsigned i=0;i<BR_BLOCK;i++) {
            before+=(double)x[i]*x[i];
            after+=(double)y[i]*y[i];
        }
    }
    assert(after>0.94*before && after<1.01*before);
    for(unsigned p=0;p<BR_PARTS;p++)br_fx_track[p].sg_dc=0;
}
/* A transient should make space in the return and let go again.
 * Run the actual wet processors independently of the dry mix. */
/* Leave an actively modulated room near a dip and enter the still
 * one. A constant wet signal makes a gain step unambiguous. */
static void check_room_turn(unsigned scene, unsigned pickup)
{
    int32_t l[BR_BLOCK], r[BR_BLOCK];
    br_fx_signe_init(0);
    int prev_l=0,prev_r=0;
    for(unsigned k=0;k<120;k++) {
        for(unsigned i=0;i<BR_BLOCK;i++) l[i]=r[i]=12000;
        sg_room_motion(scene,120,l,r,BR_BLOCK);
        prev_l=l[BR_BLOCK-1];
        prev_r=r[BR_BLOCK-1];
        if(prev_l<11300 || prev_r<11300) break;
    }
    assert(prev_l<11300 || prev_r<11300);
    br_master_state.filter=64;
    br_gr_key_valid=br_gr_rv.configured=1;
    br_gr_rv.idle=0;
    br_fx_signe_init(1);
    assert(sg_ring.left);
    sg_ring_plan(pickup);
    for(unsigned i=0;i<BR_BLOCK;i++) l[i]=r[i]=12000;
    sg_room_motion(SG_SURF,96,l,r,BR_BLOCK);
    sg_ring_mix(l,r,BR_BLOCK);
    if(pickup) {
        assert(!sg_ring.left && !sg_trem.send && !sg_trem.phase);
        assert(l[0]==12000 && r[0]==12000);
    } else {
        assert(abs(l[0]-prev_l)<20 && abs(r[0]-prev_r)<20);
        for(unsigned i=1;i<BR_BLOCK;i++)
            assert(abs(l[i]-l[i-1])<20 && abs(r[i]-r[i-1])<20);
        assert(l[BR_BLOCK-1]>11870 && r[BR_BLOCK-1]>11870);
        assert(!sg_trem.send);
        sg_ring_plan(1);
        assert(!sg_trem.phase && sg_ring.join);
    }
    br_fx_signe_init(0);
}

static void check_moth_effects(void)
{
    int32_t a[BR_BLOCK], b[BR_BLOCK];
    for(unsigned scene=0;scene<4;scene++) {
        memset(&sg_echo,0,sizeof sg_echo);
        memset(a,0,sizeof a);
        sg_echo_follow(scene,a,BR_BLOCK);
        assert(sg_echo.return_gain[0]==1.f);
        for(unsigned i=0;i<BR_BLOCK;i++) a[i]=i&1?18000:-18000;
        sg_echo_follow(scene,a,BR_BLOCK);
        float hit=sg_echo.return_gain[BR_BLOCK/8-1];
        assert(hit>.25f && hit<.85f && hit<sg_echo.return_gain[0]);
        /* A nonzero offset in the stereo path must use the gain of
         * that group of samples, and preserve the stereo difference. */
        int32_t in[8]={0}, left[8]={0}, right[8]={0}, wet[8][2]={{0}};
        wet[0][0]=16000; wet[0][1]=16000;
        br_gd_mix(in,left,right,wet,8,32767,BR_BLOCK-8);
        assert(left[0]==(int32_t)(6000*hit) && right[0]==(int32_t)(2000*hit));
        memset(a,0,sizeof a);
        for(unsigned k=0;k<48;k++) sg_echo_follow(scene,a,BR_BLOCK);
        assert(sg_echo.return_gain[BR_BLOCK/8-1]>.97f);
        memset(&sg_trem,0,sizeof sg_trem);
        int stereo=0, changed=0;
        for(unsigned j=0;j<60;j++) {
            for(unsigned i=0;i<BR_BLOCK;i++) a[i]=b[i]=(i&1?3000:1000);
            sg_room_motion(scene,120,a,b,BR_BLOCK);
            for(unsigned i=0;i<BR_BLOCK;i++) {
                stereo+=abs(a[i]-b[i])>18;
                changed+=abs(a[i]-(i&1?3000:1000))>20;
                assert(abs(a[i])<3900 && abs(b[i])<3900);
            }
        }
        if(scene==SG_SURF) assert(!stereo && !changed);
        else assert(stereo>500 && changed>500);
        if(scene==SG_TRAIN) {
            /* The synced pulse stays on tempo. */
            memset(&sg_trem,0,sizeof sg_trem);
            sg_room_motion(scene,60,a,b,BR_BLOCK);
            unsigned phase=sg_trem.phase;
            sg_room_motion(scene,120,a,b,BR_BLOCK);
            assert(abs((int)sg_trem.phase-3*(int)phase)<=BR_BLOCK);
        }
    }
    memset(&sg_echo,0,sizeof sg_echo);
    memset(&sg_trem,0,sizeof sg_trem);
}

int main(void)
{
    memset(host_project_flash,0xff,sizeof host_project_flash);
    memset(sg_flash,0xff,sizeof sg_flash);
    check_bus_center();
    check_moth_effects();
    for(unsigned scene=0;scene<4;scene++)
        if(scene!=SG_SURF) for(unsigned pickup=0;pickup<2;pickup++) check_room_turn(scene,pickup);
    assert(host_init_resources());br_app_init();run(4);
    check_shape();check_output();check_receive();check_gate_edges();check_keys_chord();
    return 0;
}
