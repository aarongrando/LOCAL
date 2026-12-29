/* SPDX-License-Identifier: GPL-3.0-only */
/* Run the unit compositor and its DMA rectangles on the host LCD.
 * Do not use host throughput as an estimate of hardware frame rate. */
#define DINGHY_HOST 1
#define SIGNE_HOST 1
#define SIGNE_FAST_HOST 1
#define UI_REFRESH_TEST_COUNTERS 1
#define DINGHY_DEVICE_SAVE_TEST 1
/* Time and the LCD go on in the middle of a drawing, as on the unit. */
static void pass_time(void);
#define SA_PASS_TIME() pass_time()
#define main host_unused_main
#include "../firmware/src/dinghy.c"
#undef main
#include <assert.h>

static unsigned passing,polls;
static void pass_time(void)
{
    if(!passing || ++polls%passing)return;
    ++fm1_ms;
    sa_lcd_tick();
}
static Dx held;
static unsigned shelves_seen,slides_seen;
/* The shelf is printed ahead into the LCD's spare rows and lifted by the
 * controller. Compare what the screen shows with a plain drawing. */
static void check_shelf(void)
{
    static uint16_t seen[240*SA_POP];
    if(!sa_deck.up) { assert(!sa.rise && sa_fixed==SA_DECK); return; }
    unsigned rows=240-sa_fixed;
    assert(rows>=SA_HEAD && rows<=SA_POP && sa_current());
    if(rows>SA_HEAD) {
        /* No slide before the whole lane is ready. */
        for(unsigned i=0;i<3;i++)assert(sa_deck.body[i].lit!=SA_UNPRINTED);
    }
    for(unsigned i=0;i<3;i++) {
        assert(sa_deck.head[i].room==sa_deck.room && !sa_deck.head[i].lit==(i!=sa_update.choice));
        if(rows>SA_HEAD)assert(sa_deck.body[i].room==sa_deck.room &&
            sa_deck.body[i].lit==(i==sa_update.choice?sa_deck.lit:0));
    }
    for(unsigned y=0;y<rows;y++)for(unsigned x=0;x<240;x++)seen[240*y+x]=sa_lcd_pixel(x,sa_fixed+y);
    uint32_t moved=sa_deck.moved;
    sa_deck.moved=fm1_ms; /* Hold the slide while drawing the reference. */
    for(unsigned y=0;y<rows;y+=SA_ROWS) {
        cv_oy=-(int)y;
        sa_print_shelf(0,0,SG_TONES);
        for(unsigned j=0;j<SA_PIXELS && 240*y+j<240*rows;j++) if(seen[240*y+j]!=swap16(cv_px[j])) {
            fprintf(stderr,"shelf mismatch at %u %u of %u, scene %u lane %u pick %u\n",
                    j%240,y+j/240,rows,sa.scene,sa.player,sa_update.choice);
            abort();
        }
    }
    sa_deck.moved=moved;
    cv_oy=0;
    ++shelves_seen;
    slides_seen+=rows>SA_HEAD && rows<SA_POP;
}
/* The room's rows on the LCD, without the ones the shelf stands on. */
static unsigned room_pixels(void)
{
    return 240*(sa_deck.up || sa_deck.owed?SA_DECK:240);
}
static void check_picture(int independent)
{
    assert(!sa_draw.failed && sa_draw.valid);
    assert(!ds_prepared && !ds_carved);
    assert(sa_push==sa_pop);
    /* Recompute the carriage from the original geometry in every strip
     * so this reference cannot hide a wrong cached column or row. */
    if(sa_draw.make)held=sa_picture;
    for(unsigned b=0;b<6;b++) {
        unsigned y=40*b;
        cv_oy=-(int)y;
        memset(cv_px,0xab,sizeof cv_px);
        int page=sa.page==SG_MIX?DX_MIX:sa.page==SG_FX?DX_FX:DX_HOME;
        if(independent || sa_draw.platform || b==5) {
            held.pass=DX_PLATE;
            dx_paint(sa.scene,page,&held,cv_px,y,SA_ROWS);
        } else sa_restore_band(b,cv_px);
        sa_picture.pass=DX_ACTION;
        dx_paint(sa.scene,page,&sa_picture,cv_px,y,SA_ROWS);
        sa_picture.pass=DX_ALL;
        sa_finish_strip(y,64);
        for(unsigned j=0;j<SA_PIXELS && 240*y+j<room_pixels();j++) {
            if(fb[240*y+j]!=swap16(cv_px[j])) {
                fprintf(stderr,"LCD mismatch at %u %u, scene %u page %u tick %d\n",
                        j%240,y+j/240,sa.scene,sa.page,sa_picture.t);
                abort();
            }
        }
    }
    cv_oy=0;
    check_shelf();
}
static void millisecond(void)
{
    static unsigned owed;
    fm1_ms++;
    owed+=44100;
    while(owed>=256000) {
        int32_t block[512]={0};
        app_audio(block,256);
        owed-=256000;
    }
    br_app_tick();
}
static void advance_audio(unsigned ms,int compare)
{
    static const char *caption;
    static int amount,meter;
    while(ms--) {
        unsigned before=sa_timing.count;
        unsigned resuming=sa_draw.resume;
        millisecond();
        unsigned limit=1500;
        while((sg.strip || sa_flight.pixels) && --limit) {
            sg_draw();
            /* Keep the exposure of a room made between comparisons. */
            if(sa_draw.make && sg.strip)held=sa_picture;
        }
        assert(limit);
        if(compare && sa_timing.count!=before) {
            if(!resuming) { caption=sg.cue; amount=sg.amount; meter=sg.meter; }
            if(!sa_draw.resume) {
                /* A knob can change between the first and last strip.
                 * Compare with the caption sampled on the first one. */
                const char *latest=sg.cue;
                int value=sg.amount,position=sg.meter;
                sg.cue=caption; sg.amount=amount; sg.meter=meter;
                check_picture(0);
                sg.cue=latest; sg.amount=value; sg.meter=position;
            }
            else {
                /* A partial pass owns a complete, newly painted score. */
                uint16_t score[SA_PIXELS];
                memcpy(score,cv_px,sizeof score);
                cv_oy=-200;
                sa_restore_band(5,cv_px);
                sa_picture.pass=DX_ACTION;
                dx_paint(sa.scene,DX_HOME,&sa_picture,cv_px,200,SA_ROWS);
                sa_picture.pass=DX_ALL;
                sa_finish_strip(200,64);
                assert(!memcmp(score,cv_px,sizeof score));
                for(unsigned i=0;i<SA_PIXELS && 48000+i<room_pixels();i++)assert(fb[48000+i]==swap16(cv_px[i]));
                cv_oy=0;
            }
        }
    }
}

/* Repaint the whole MIDI interface independently of the LCD,
 * including strips we can usually leave alone. */
static void check_control_surface(void)
{
    assert(sa.page==SG_MIDI && !sa.rise);
    for(unsigned y=0;y<240;y+=SA_ROWS) {
        cv_oy=-(int)y;
        memset(cv_px,0xab,sizeof cv_px);
        sa_midi_face(y);
        for(unsigned j=0;j<SA_PIXELS;j++)assert(fb[240*y+j]==swap16(cv_px[j]));
    }
    cv_oy=0;
}
/* The place page: three still slivers the LCD keeps, one moving
 * window and the legend. Compare each column with its own painting. */
static void check_place_page(void)
{
    static uint16_t want[SA_PIXELS];
    assert(sa.browse==sg.browse && sa.scene==sa.browse-1u && !sa.rise);
    assert(!sa_draw.failed && sa_push==sa_pop && !sg.strip);
    /* ENV names have 12-pixel capitals and room below for the y in Undercity. */
    char name[96];
    sa_case(sg_records[sa.scene].name,name);
    assert(sa_measure(sa_scene_font,name)<=SA_WINDOW-24);
    int start=sa_place_x(sa.scene)+5;
    for(int y=201;y<=217;y++) {
        int ink=0;
        for(int x=start;x<start+12;x++)ink|=fb[240*y+x]!=sa.ink[SI_AMBER];
        assert(ink==(y>=202 && y<=213));
    }
    uint8_t report[120];
    assert(sg_display_trial(NULL,0,report)==sizeof report);
    /* The beach's last strip lies after the camp's own pixels. */
    assert(sa_run.state[1]==sa_plate_offset[5] &&
           sa_run.state[1]<=(sa.scene==SG_SURF?2*SA_SHEET:sa_plate_limit));
    if(sa.scene==SG_SURF) {
        const DxPixel *run=DX_MASK+HDSEA_RUNS;
        unsigned at=sa_plate_limit/2+2*HDSEA_RUNS+HDSEA_CAB;
        for(;*run;run+=2)at+=*run;
        assert(sa_plate_offset[4]==2*at && !(sa_plate_offset[3]>2*at));
    }
    if(sa.scene==SG_TRAIN) {
        assert(sa_run.state[1]==2*SA_CORNERS);
        /* Every moving pixel must remain within a complete tile. The
         * static ends of each column can stay on the persistent LCD. */
        __typeof__(sa_draw) saved=sa_draw;
        unsigned checked=0,left=sa_place_x(SG_TRAIN);
        for(unsigned b=0;b<SA_STRIPS;b++) {
            sa_open_rail(SA_RAILS+b);
            unsigned start=sa_draw.y,stop=start+sa_draw.groups*SA_TILE;
            assert(start%SA_TILE==0 && start<stop && stop<=200);
            assert(sa_draw.x==left && sa_draw.w && sa_draw.w%SA_TILE==0);
            assert(sa_draw.w*(stop-start)+SA_COLUMN<=SA_PIXELS);
            left+=sa_draw.w;
            for(unsigned k=0;k<sa_draw.w;k++) {
                unsigned x=sa_draw.x-sa_place_x(SG_TRAIN)+k;
                HtSlice slice=ht_column_at(sa_window_from[SG_TRAIN]+x);
                assert(start<=ht_y(slice,0));
                assert(stop==200 || stop>=ht_y(slice,267));
            }
            checked+=sa_draw.w*(stop-start);
        }
        assert(left==240 && checked<=21568);
        sa_draw=saved;
    } else assert(sa_run.state[1]>sa_plate_offset[4]);
    /* Compare the cached crop with an independent full-width painting.
     * Restore the live camp mask after building the reference. */
    static uint16_t camp[HDSEA_MASK];
    if(sa.scene==SG_SURF)memcpy(camp,DX_MASK,sizeof camp);
    for(unsigned y=0;y<240;y+=SA_ROWS) {
        cv_oy=-(int)y;
        if(y==200) { sa_place_foot(); memcpy(want,cv_px,sizeof want); }
        else for(unsigned p=0;p<SG_SCENES;p++) {
            if(p==sa.scene) {
                held.pass=DX_PLATE;
                dx_paint(sa.scene,DX_HOME,&held,cv_px,y,SA_ROWS);
                sa_picture.pass=DX_ACTION;
                dx_paint(sa.scene,DX_HOME,&sa_picture,cv_px,y,SA_ROWS);
                sa_picture.pass=DX_ALL;
                sa_place_window(y);
                /* The tint goes over the seam on its way to the LCD. */
                unsigned filter=sa_picture.v[4],depth=dx_filter_depth(filter);
                for(unsigned k=1;k<=SA_ROWS;k++)cv_px[cv_w*k-1]=
                    dx_blend(cv_px[cv_w*k-1],dx_ink(dx_filter_ink(filter)),depth);
            } else sa_sliver(p,y);
            for(unsigned k=0;k<SA_ROWS;k++)memcpy(want+240*k+cv_ox,cv_px+cv_w*k,cv_w*2);
            cv_w=240; cv_ox=0;
        }
        for(unsigned k=0;k<SA_PIXELS;k++) if(fb[240*y+k]!=swap16(want[k])) {
            fprintf(stderr,"place page mismatch at %u %u, highlight %u\n",k%240,y+k/240,sa.scene);
            abort();
        }
    }
    if(sa.scene==SG_SURF)memcpy(DX_MASK,camp,sizeof camp);
    cv_oy=0;
}

static void check_midi_desk(void)
{
    sg_controls_tick(1u<<BTN_GLO);
    assert(sg.page==SG_MIDI && !sg_shelves());
    /* Every switch combination. A plug must disappear completely, even
     * when the cable crossed another cord or ran behind the clock. */
    for(unsigned row=0;row<4*2*3*3;row++) {
        unsigned n=row;
        for(unsigned k=0;k<4;k++) {
            unsigned radix=sg_midi_max(k)+1;
            sg_midi_turn(k,(int)(n%radix)-sg_user.midi[k]);
            n/=radix;
        }
        advance_audio(102,0);
        assert(sa_draw.valid && !sa_draw.failed && !sa_draw.make);
        for(unsigned k=0;k<4;k++)assert(sa_picture.v[k]==sg_user.midi[k]);
        check_control_surface();
    }
    /* All four outputs are now connected. Exercise the two live
     * strips and erase a temporary hint from the third. */
    sg_hint("CHECK",-1);
    for(unsigned k=0;k<4;k++)++br_midi_out_schedule.sent[k];
    advance_audio(39,0);
    assert(!sa_draw.make && sa_draw.midi_cue);
    for(unsigned k=0;k<4;k++)assert(sa_picture.meter[k]>0);
    check_control_surface();
    sg.cue=0;
    sg.dirty=1;
    advance_audio(105,0);
    assert(!sa_draw.make && !sa_draw.midi_cue);
    check_control_surface();
    sg_midi_turn(SG_CLOCK,-2);
    sg_midi_turn(SG_TRANSPORT,-2);
    advance_audio(109,0);
    ++sg_received[0];++sg_received[1];
    sg.dirty=1;
    advance_audio(39,0);
    assert(!sa_draw.make && sa_picture.meter[2] && sa_picture.meter[3]);
    check_control_surface();
}

static void settle(void);
static void check_edit_picture(void)
{
    for(unsigned y=0;y<240;y+=SA_ROWS) {
        cv_oy=-(int)y;
        memset(cv_px,0xab,sizeof cv_px);
        sa_edit_face(y);
        for(unsigned j=0;j<SA_PIXELS;j++)assert(fb[240*y+j]==swap16(cv_px[j]));
    }
    cv_oy=0;
}
/* EDIT after a turn of either knob, with and without a label on top. */
static void check_edit_page(void)
{
    sg_home(); sg.page=SG_EDIT;
    for(unsigned n=0;n<26;n++) {
        sg_scale[0]=(5+5*n)%SG_KEYS; sg_scale[1]=n%SG_SCALE_COUNT; sg_keep_scale();
        if(n&1) sg_meter(sg_scales[sg_scale[1]].name,-1,9*sg_scale[1]);
        sg.dirty=1;
        advance_audio(n%3?160:1700,0);
        settle();
        uint8_t readback[4]; sg_display_read(60,readback);
        assert(readback[1]==7 && sa.page==SG_EDIT && !sa.rise && !sa_draw.failed && sa_push==sa_pop);
        check_edit_picture();
        if(getenv("SIGNE_EDIT") && (n==0 || n==3 || n==5)) {
            char name[60]; snprintf(name,sizeof name,"build/signe-test/edit%u.rgb565",n);
            FILE *f=fopen(name,"wb"); assert(f && fwrite(fb,2,240*240,f)==240*240 && !fclose(f));
        }
    }
    /* With nothing else moving, a held triad alone must repaint. Two
     * octaves of the root share one lamp until both fingers come up. */
    sg_scale[0]=SG_OWN_KEY; sg_scale[1]=0; sg_keep_scale();
    sg.dirty=1; advance_audio(1510,0); settle();
    assert(!sa_picture.meter[1]);
    host_note_pressed=fm1_in.notes=1|(1u<<4)|(1u<<7)|(1u<<12);
    advance_audio(160,0); settle(); check_edit_picture();
    unsigned root=sg_scale_root();
    assert((unsigned)sa_picture.meter[1]==((1u<<root)|(1u<<((root+4)%12))|(1u<<((root+7)%12))));
    host_encoder[ENC_KNOB1]=1; host_encoder[ENC_KNOB2]=4;
    advance_audio(160,0); settle(); check_edit_picture();
    root=sg_scale_root();
    assert((unsigned)sa_picture.meter[1]==((1u<<root)|(1u<<((root+3)%12))|(1u<<((root+7)%12))));
    fm1_in.notes=1u<<12; advance_audio(160,0); settle(); check_edit_picture();
    assert((unsigned)sa_picture.meter[1]==1u<<root);
    fm1_in.notes=0; advance_audio(160,0); settle(); check_edit_picture();
    assert(!sa_picture.meter[1]);
    sg_scale[0]=SG_OWN_KEY; sg_scale[1]=0; sg_keep_scale();
    sg_home(); settle();
    puts("EDIT matches a complete drawing after every turn.");
}
static void check_controls(void)
{
    for(unsigned n=0;n<24;n++) {
        if(n%6==0) {
            sg_controls_tick(1u<<BTN_GLO);
            assert(sg.page==SG_MIDI && !sg_shelves());
        } else if(n%6==3) {
            sg_home();
            sg_select_instrument(n%9);
            assert(sg_shelves());
        }
        int desk=sg.page==SG_MIDI;
        if(!desk) sg_turn_shape(n%6==4?-25:16);
        else {
            sg_midi_turn(SG_NOTES_OUT,n%4==0?-3:1);
            sg_midi_turn(SG_KIT_OUT,n&1?1:-1);
            sg_midi_turn(SG_CLOCK,n%3?1:-2);
            sg_midi_turn(SG_TRANSPORT,n%3?-1:2);
        }
        advance_audio(100,!desk);
        assert((sa.rise>0)==sg_shelves() && !sa_draw.failed && sa_push==sa_pop);
        uint8_t readback[4];
        sg_display_read(60,readback);
        assert(readback[1]==(desk?4:0));
        unsigned routing=sg_display_read(68,readback);
        assert(!memcmp(readback,sg_user.midi,4) && (routing&255)==sg_tx);
        assert((routing>>16&255)==br_part[3].sound.level);
        unsigned playhead=sg_display_read(69,readback);
        assert(!memcmp(readback,sg.mix,4) && (playhead&63)==br_step_pos[3]);
        assert(sg_display_read(70,readback)==br_midi_out_schedule.read);
        assert(sg_display_read(71,readback)==(sg_received[0]|sg_received[1]<<8));
        if(!desk) {
            assert(sa.player==sg_lane() && sa_update.choice==sg_instrument()%3);
            assert(sa_update.shape==*sg_shape(sg_user.selected,sg_lane()));
        } else {
            for(unsigned i=0;i<4;i++)assert(sa_picture.v[i]==sg_user.midi[i]);
            check_control_surface();
        }
    }
    sg_home();
    sg_controls_tick(1u<<BTN_SEL);
    assert(sg.page==SG_MIX && !sg_shelves());
    advance_audio(180,1);
    uint8_t buttons[4];
    sg_display_read(60,buttons);assert(buttons[1]==1);
    check_midi_desk();
}

/* Service at most one foreground turn per millisecond. Let the next
 * frame catch up with pending transfers and change pages mid-picture.
 * Every fourth view gets enough time to finish for an independent
 * comparison against the uncompressed art. */
static void interrupt_draws(void)
{
    unsigned interrupted=0,overlap=0,resumed=0;
    assert(sa_push==sa_pop && !sa_flight.pixels);
    sa_push=sa_pop=UINT32_MAX-430;
    for(unsigned i=0;i<96;i++) {
        unsigned pick=dx_rand(119+i)%12,scene=pick/3;
        int previous=sg_user.filter_offset[scene];
        uint8_t key[]={'S','G',scene,pick%3},out[120];
        assert(sg_display_trial(key,4,out)==sizeof out && out[0]==JCP_OK && sg_audition);
        unsigned duration=(i%4)?10+dx_rand(i)%93:410;
        for(unsigned j=0;j<duration;j++) {
            if(j%61==3 && i%3!=1) {
                sg_user.filter_offset[scene]=(int)(dx_rand(j+i)&127)-64;
                sg_hint("CHECK",-1);
            }
            unsigned count=sa_timing.count;
            /* Exercise a score deadline even when every dirty tile fits
             * the queue. A resume may happen before the drain below. */
            if(!(i%4) && sg.strip==2 && !sa_draw.make && !sa_draw.ready)
                fm1_ms+=9;
            unsigned resume=sa_draw.resume;
            millisecond();
            if(resume && !sa_draw.resume && sg.strip)++resumed;
            if(sa_draw.make && sg.strip)held=sa_picture;
            if(sa_flight.pixels && sg.strip)++overlap;
            assert(sa_push-sa_pop<=SA_SLOTS && !sa_draw.failed);
            /* The next picture may have departed in the same turn. */
            if(sa_timing.count!=count && !sa_flight.pixels)assert(sa_timing.done==sa_queue[(sa_flight.due-1)&(SA_SLOTS-1)].landed);
        }
        if(i%4)interrupted+=!!sg.strip;
        else {
            unsigned limit=1500;
            while((sg.strip || sa_flight.pixels || sa_push!=sa_pop || sa_draw.resume) && --limit) {
                /* The last score can arrive with part of the room
                 * still pending. Advance to the next presentation and
                 * compare the entire image after that exposure. */
                if(!sg.strip && sa_draw.resume) { ++resumed; fm1_ms+=15; }
                sg_draw();
                if(sa_draw.make && sg.strip)held=sa_picture;
            }
            assert(limit);
            check_picture(1);
        }
        sg_user.filter_offset[scene]=previous;
    }
    assert(interrupted && overlap && resumed && sa_push<UINT32_MAX-430);
}

static void check_spacing(void)
{
    /* A score update must not split a 17 ms gap into two short ones.
     * Make the first complete scene land exactly at timer rollover. */
    __typeof__(sa_flight) flight=sa_flight;
    __typeof__(sa_run) run=sa_run;
    __typeof__(sa_rooms) rooms=sa_rooms,report=sa_room_report;
    unsigned now=fm1_ms;
    memset(&sa_run,0,sizeof sa_run);
    memset(&sa_rooms,0,sizeof sa_rooms);
    sa_flight.force=0; sa_flight.room=1;
    fm1_ms=400;
    sa_trial_frame(0u-3600000u);
    sa_trial_frame(0u-3300000u);
    sa_trial_frame(0u-3000000u);
    fm1_ms=550;
    sa_trial_frame(0);
    sa_flight.room=0;
    sa_trial_frame(180000);
    sa_flight.room=1;
    sa_trial_frame(408000);
    sa_trial_frame(808000);
    /* Ask through the actual command handler. A working display
     * counter is no help if the instrument rejects the index. */
    uint8_t index=73,b[4],reply[120];
    assert(sg_display_trial(0,0,reply)==sizeof reply);
    /* A frame lands before the first read. All three answers must
     * still describe the instant we sampled the frame count. */
    sa_trial_frame(1288000);
    jcp_handle(0,1,0x6e,&index,1);
    assert(jcp_out[4]==9 && jcp_out[6]==JCP_OK);
    assert(jcp_r32(jcp_out+7)==0 && jcp_r32(jcp_out+11)==408000);
    ++index;
    jcp_handle(0,2,0x6e,&index,1);
    assert(jcp_out[4]==9 && jcp_out[6]==JCP_OK);
    assert(jcp_r32(jcp_out+7)==2 && jcp_r32(jcp_out+11)==1);
    /* An unchanged exposure remains visible during a 50 ms gap. The
     * gap still counts, but not as continuous motion. */
    ++sa_rooms.still;
    sa_trial_frame(2488000);
    ++index;
    jcp_handle(0,3,0x6e,&index,1);
    assert(jcp_out[4]==9 && jcp_out[6]==JCP_OK);
    assert(jcp_r32(jcp_out+7)==(2|(1<<16)) && jcp_r32(jcp_out+11)==408000);
    ++index;
    jcp_handle(0,4,0x6e,&index,1);
    assert(jcp_out[4]==1 && jcp_out[6]==JCP_BAD_ARGUMENT);
    sa_flight.force=1;
    sa_trial_frame(2880000);
    sa_flight.force=0;
    sa_trial_frame(4800000);
    sa_trial_frame(7200000);
    assert(sg_display_trial(0,0,reply)==sizeof reply);
    assert(sg_display_read(73,b)==1200000 && b[0]==1);
    assert(sg_display_read(74,b)==3 && b[0]==4);
    assert(sg_display_read(75,b)==480000 && jcp_r32(b)==(3|(2<<16)));
    fm1_ms=now; sa_run=run; sa_flight=flight; sa_rooms=rooms; sa_room_report=report;
}
/* Compare the compact score painter to the general ellipse and wash.
 * Include the clipped ends, where a held key meets the edge of the LCD. */
static void check_score_ink(void)
{
    static uint16_t paper[SA_PIXELS],expected[SA_PIXELS];
    unsigned w=cv_w,h=cv_h,roll=sa.ink[SI_ROLL],light=sa.ink[SI_PAPER];
    int ox=cv_ox,oy=cv_oy;
    cv_w=240; cv_h=SA_ROWS; cv_ox=0; cv_oy=-200;
    for(unsigned i=0;i<SA_PIXELS;i++)paper[i]=dx_rand(i+7);
    for(unsigned k=0;k<128;k++) {
        int x=k<8?5+k:k<16?237-(k-8):5+(k*61)%233;
        int y=206+k%26,head=6+(k*31)%228,a=166-5*(k%32);
        sa.ink[SI_ROLL]=dx_rand(k+87);
        sa.ink[SI_PAPER]=dx_rand(k+3);
        memcpy(cv_px,paper,sizeof paper);
        sa_glow(x,y,9,6,SI_ROLL,100);
        sa_wash(head,202,1,32,SI_PAPER,a);
        sa_tile(head-1,201,3,2,SI_PAPER);
        memcpy(expected,cv_px,sizeof expected);
        memcpy(cv_px,paper,sizeof paper);
        sa_note_glow(x,y,SI_ROLL);
        sa_cursor(head,a);
        sa_score_box(head-1,201,3,2,SI_PAPER);
        assert(!memcmp(expected,cv_px,sizeof expected));
    }
    sa.ink[SI_ROLL]=roll; sa.ink[SI_PAPER]=light;
    cv_w=w; cv_h=h; cv_ox=ox; cv_oy=oy;
}
static void check_shading(void)
{
    /* Check the LCD's byte order against three independent channels,
     * including the two halves of green on opposite ends of the word. */
    for(unsigned c=0;c<65536;c++) for(unsigned a=0;a<=32;a++) {
        unsigned d=(c*3907+54321)&65535;
        uint16_t mixed=dx_blend(swap16(c),swap16(d),8*a);
        unsigned r=((c>>11)*(32-a)+(d>>11)*a+16)>>5;
        unsigned g=(((c>>5)&63)*(32-a)+((d>>5)&63)*a+16)>>5;
        unsigned b=((c&31)*(32-a)+(d&31)*a+16)>>5;
        assert(mixed==swap16((r<<11)|(g<<5)|b));
    }
    /* The two-pixel wash and the symmetric glow use this interpolation
     * with a shared ink term. Cover every source colour and weight. */
    for(unsigned c=0;c<65536;c++) {
        DxPixel ink=swap16((c*3907+54321)&65535);
        for(unsigned a=0;a<=32;a++) {
            unsigned base=dx_spread(ink)*a+DX_ROUND_565;
            assert(dx_lit(swap16(c),32-a,base)==dx_blend(swap16(c),ink,8*a));
        }
    }
    /* Compare both sides of the centre and centres outside a strip
     * against a separate radius per row. Include a flat line, a point
     * and radii at the unsigned product limit. */
    DxPixel *saved=dx_canvas;
    dx_canvas=cv_px;
    dx_y0=80; dx_y1=120; dx_x0=35; dx_x1=205;
    /* A single row can cross either edge of the crop. The static
     * colour and the computed colour must land on the same pixels. */
    for(int i=0;i<128;i++){
        int x=i%2?196+i%17:22+i%21,w=i%24-2;
        int y=i%4<2?79+(i&1):119+(i&1);
        memset(cv_px,0,SA_PIXELS*2);
        dx_box(x,y,w,1,0x5286a4);
        for(int j=0;j<SA_PIXELS;j++){
            int a=j%240,b=j/240+80;
            int hit=b==y && a>=x && a<x+w && a>=35 && a<205;
            assert(cv_px[j]==(hit?dx_ink(0x5286a4):0));
        }
        dx_rect(x,y,w,1,0);
        for(int j=0;j<SA_PIXELS;j++)assert(!cv_px[j]);
    }
    const int radius[]={0,1,2,7,17,36,97,255};
    for(unsigned i=0;i<8;i++) for(unsigned j=0;j<8;j++) for(int y=32;y<=167;y+=3) {
        int rx=radius[i],ry=radius[j],x=64+y;
        memset(cv_px,0,SA_PIXELS*2);
        dx_shade(x,y,rx,ry,0xffffff,96);
        uint16_t white=dx_blend(0,dx_ink(0xffffff),96);
        for(int row=80;row<120;row++) {
            int w=dx_rad(rx,ry,row-y);
            for(int k=0;k<240;k++) {
                int hit=k>=35 && k<205 && k>=x-w && k<=x+w;
                assert(dx_row(row)[k]==(hit?white:0));
            }
        }
    }
    /* Compare the mirrored glow against independent distances at
     * each pixel. Include offscreen centres, both cropped edges,
     * the carriage stride and the last unused part of the strip. */
    for(unsigned i=0;i<520;i++) {
        unsigned v=dx_rand(137+i),c=dx_rand(82+i);
        int w=i%3?240:24;
        int x=(int)(v%384)-64,y=38+(c>>6)%127;
        int rx=1+(v>>9)%255,ry=1+(c>>19)%103,alpha=(v>>21)%431;
        dx_x0=w==240 && (i&1)?67:0;
        dx_x1=dx_x0?211:240;
        if(i>=512) {
            /* Centred light, a crop one column inside either radius,
             * then a single row with no mirror. Check a barely visible
             * and a saturated centre. The carriage uses a short stride. */
            w=24; dx_x0=0; dx_x1=23;
            x=11+(i%4==1)-(i%4==2); y=i%4==3?80:100;
            rx=12; ry=18; alpha=i<516?7:430;
        }
        for(int j=0;j<SA_PIXELS;j++)cv_px[j]=(uint16_t)(j*3217+v);
        dx_glow_rows(x,y,rx,ry,c,alpha,w);
        for(int j=0;j<SA_PIXELS;j++){
            int col=j%w,row=dx_y0+j/w;
            uint16_t want=(uint16_t)(j*3217+v);
            if(row<dx_y1 && col>=dx_x0 && col<dx_x1 &&
               abs(col-x)<rx && abs(row-y)<ry) {
                int a=(col-x)*256/rx,b=(row-y)*256/ry;
                int light=256-((a*a+b*b)>>8);
                if(light>0)want=dx_blend(want,dx_ink(c),alpha*light*light>>16);
            }
            assert(cv_px[j]==want);
        }
    }
    dx_canvas=saved;
    dx_x0=dx_y0=0; dx_x1=dx_y1=240;
    hd_src_t ink=hd_src(SG_INK);
    unsigned names=sa.names;
    sa.names=1;
    for(unsigned filter=0;filter<128;filter+=5)
    for(unsigned start=0;start<65536;start+=4800) {
        for(unsigned i=0;i<4800;i++) {
            unsigned j=i/120*240+i%120;
            cv_px[j+120]=cv_px[j]=swap16(start+i);
        }
        sa_under_notes(filter);
        for(unsigned i=0;i<4800;i++) {
            unsigned j=i/120*240+i%120;
            uint16_t c=dx_blend(swap16(start+i),dx_ink(dx_filter_ink(filter)),
                                dx_filter_depth(filter));
            hd__pp(&c,&ink,183);
            /* The darker half begins at the spine between the bars. */
            if(i%120<119) assert(cv_px[j]==c);
            hd__pp(&c,&ink,85);
            if(i%120==119) assert(cv_px[j]==c);
            assert(cv_px[j+120]==c);
        }
    }
    /* A player change can leave the filter and scenery untouched.
     * Try every original color in each half of the score and check
     * the two edges of each lane against the three separate blends. */
    unsigned player=sa.player;
    sa.names=0;
    for(unsigned p=0;p<3;p++) {
        sa.player=p;
        uint16_t old=sa.ink[SI_ROLL+p];
        sa.ink[SI_ROLL+p]=swap16(dx_ink(dx_lane[p]));
        hd_src_t light=hd_src(sa.ink[SI_ROLL+p]);
        for(unsigned filter=0;filter<128;filter+=31)
        for(unsigned start=0;start<65536;start+=119*SA_TALL) {
            unsigned top=sa_row(p)-200;
            for(unsigned y=0;y<SA_ROWS;y++) for(unsigned x=0;x<240;x++)
                cv_px[240*y+x]=swap16(start+(y+SA_TALL-top)%SA_TALL*119+x%119);
            sa_under_notes(filter);
            for(unsigned y=0;y<SA_ROWS;y++) for(unsigned x=0;x<240;x++) {
                uint16_t raw=swap16(start+(y+SA_TALL-top)%SA_TALL*119+x%119);
                uint16_t c=dx_blend(raw,dx_ink(dx_filter_ink(filter)),dx_filter_depth(filter));
                hd__pp(&c,&ink,183);
                if(x>=119)hd__pp(&c,&ink,85);
                if(y>=top && y<top+SA_TALL)hd__pp(&c,&light,18);
                assert(cv_px[240*y+x]==c);
            }
        }
        sa.ink[SI_ROLL+p]=old;
    }
    sa.player=player;
    sa.names=names;
}
static void check_meter(unsigned knob,int delta,int position)
{
    host_encoder[knob]=delta;
    advance_audio(95,0);
    assert(sg.cue && sg.meter==position);
    /* Test the actual LCD marker, including when the selected sound
     * is two rows away from the strip holding the label. */
    unsigned centre=sg.amount==SG_CENTRED?32:0;
    int at=position*7/4,ink=position==(int)centre?centre?SI_PAPER:SI_PLUM:position<(int)centre?SI_JADE:SI_AMBER;
    /* Check the actual ink bounds inside the two trim lines. */
    int bottom=24;
    int first=bottom,last=0;
    for(int y=7;y<bottom;y++)for(int x=65;x<175;x++)if(fb[y*240+x]!=sa.ink[SI_PLUM]) {
        if(first>y)first=y;
        last=y;
    }
    assert(first==11 && (last==20 || last==23));
    assert(fb[27*240+(position>(int)centre?63+at:position<(int)centre?64+at:centre?120:64)]==sa.ink[ink]);
}
/* Render only the rope and boughs so occluded pixels cannot hide a
 * collision with the enclosure, the four steel tabs or the lead. */
static void check_shutter_mount(void)
{
    dx_canvas=cv_px;
    /* MIDI and LFO use the same knob without a retained FX plate.
     * Check the face and the graduation marks as well as the pointer. */
    for(int id=0;id<2;id++)for(int value=0;value<128;value+=7) {
        Dx dial={.focus=-1};
        int part=id?PS_DRIVE:PS_FILTER,r=id?11:16;
        dial.v[part]=value;
        static uint16_t full[SA_PIXELS];
        for(int pass=DX_ALL;pass<=DX_ACTION;pass++) {
            dial.pass=pass;
            dx_strip(&dial,140,SA_ROWS);
            if(pass!=DX_ACTION)memset(cv_px,0x55,SA_PIXELS*sizeof *cv_px);
            ps_dial(&dial,part,63,159,r,0);
            if(pass==DX_ALL)memcpy(full,cv_px,sizeof full);
        }
        assert(!memcmp(full,cv_px,sizeof full));
    }
    for(int cedar=0;cedar<2;cedar++)for(int y=0;y<240;y+=SA_ROWS) {
        dx_strip(&sa_picture,y,SA_ROWS);
        memset(cv_px,0,SA_PIXELS*sizeof *cv_px);
        sa_wall_details(y,cedar);
        for(int i=0;i<SA_PIXELS;i++)if(cv_px[i]) {
            int x=i%240,b=y+i/240;
            assert(x<34 || x>208 || b<28 || b>208);
            assert(x<20 || x>218 || b<50 || (b>71 && b<155) || b>176);
            assert(b>=32 || x<160 || x>202);
        }
    }
}
static void check_meters(void)
{
    sg_home();
    /* The MIDI desk exercise left clock and transport on IN. The knob
     * must still report the source while a DAW owns the tempo. */
    int old=sg.tempo;
    check_meter(ENC_KNOB1,1,0);
    assert(!strcmp(sg.cue,"CLOCK IN") && sg.tempo==old);
    sg_midi_turn(SG_CLOCK,1);
    sg_midi_turn(SG_TRANSPORT,1);
    for(unsigned page=SG_HOME;page<=SG_LFO;page++) {
        sg_home();
        sg.page=page;
        for(unsigned k=0;k<4;k++) {
            check_meter(ENC_KNOB1+k,-200,0);
            check_meter(ENC_KNOB1+k,200,64);
        }
        if(page==SG_FX) {
            sg_user.filter_offset[sg_user.selected]=0;
            check_meter(ENC_SELECT,-200,0);
            check_meter(ENC_SELECT,200,32);
            check_meter(ENC_SELECT,200,64);
        } else if(page==SG_MIX) {
            /* The mixer's unlisted fourth level leaves the instrument alone. */
            unsigned lane=sg_lane();
            check_meter(ENC_SELECT,-200,0);
            check_meter(ENC_SELECT,200,64);
            assert(sg_lane()==lane && !strcmp(sg.cue,"INSTRUMENT LEVEL"));
            host_encoder[ENC_SELECT]=-21;
            advance_audio(95,0);
            assert(sg_saved.attenuation==63);
        } else {
            unsigned lane=(sg_lane()+1)%3;
            host_encoder[ENC_PRESETS]=1;
            advance_audio(95,0);
            assert(sg_lane()==lane && sa.player==lane && sg_shelves()==(page!=SG_MIDI));
        }
    }
    sg_home();
    sg_select_instrument(6);
    advance_audio(100,0);
    host_encoder[ENC_ALGORITHM]=1;
    advance_audio(95,0);
    assert(sg_instrument()==7 && !sg.cue && sg_shelves());
    /* From the positive side the first turn stops at the centre. */
    check_meter(ENC_SELECT,-64,*sg_shape(sg_user.selected,sg_lane())>0?32:0);
    check_meter(ENC_SELECT,-64,0);
    check_meter(ENC_SELECT,32,32);
    check_meter(ENC_SELECT,32,64);
    check_meter(ENC_KNOB1+3,-200,0);
    assert(sa.rise==SA_POP);
    /* The AIR turn above remade the plate outside a comparison. */
    held=sa_picture;
    advance_audio(SG_HOLD+SG_FALL+60,1);
    assert(!sg.cue && !sg_shelves() && !sa.rise);
    puts("Turn labels, end stops, filter centre and shelf timeout passed.");
}
static void settle(void)
{
    unsigned limit=4000;
    do {
        if(!sg.strip && !sa_flight.pixels) fm1_ms+=11;
        sg_draw();
        if(sa_draw.make && sg.strip)held=sa_picture;
    } while(--limit && (limit>3800 || sg.strip || sa_flight.pixels || sa_push!=sa_pop ||
            sa_draw.resume || sa_deck.left || sa_deck.owed));
    assert(limit);
}
static int deck_holds(void)
{
    for(unsigned i=0;i<3;i++) {
        unsigned lit=i==sa_update.choice?sa_deck.lit:0;
        if(sa_deck.body[i].room!=sa_deck.room || sa_deck.body[i].lit!=lit)return 0;
    }
    return 1;
}
/* The shelf waits in the LCD's spare rows, rises without a rebuilt room
 * and prints only the columns of a new pick. */
static void check_deck(void)
{
    unsigned start=shelves_seen,slides=slides_seen,playing=0;
    for(unsigned scene=0;scene<4;scene++)for(unsigned page=SG_HOME;page<=SG_LFO;page++) {
        if(page==SG_MIDI)continue;
        sg_scene((int)scene-(int)sg.dial.scene);
        sg_home();
        sg.names=0;
        sg.page=page;
        sg_repaint();
        if(!br_playing && page!=SG_MIX)sg_count_in(1);
        advance_audio(700,0);
        playing+=br_playing;
        assert(!sg_shelves() && !sa_deck.up && !sa_deck.owed && deck_holds());
        if((scene==SG_WOODS || scene==SG_TRAIN) && page==SG_HOME) {
            assert(sg.performing==SG_COUNTING);
            sg_repaint();
            unsigned seen=0,reused=0;
            for(unsigned i=0;i<180;i++) {
                advance_audio(25,1);
                assert(sa.notes==1 && sa_draw.scored==1+(sa.step>>2));
                seen|=1u<<(sa.step>>2);
                if(scene==SG_WOODS?!sa_draw.groups:sa_draw.w==SA_TRAIN_FOOT)++reused;
            }
            assert(seen==15 && reused>90);
        }
        uint32_t lit=0;
        for(unsigned turn=0;turn<3;turn++) {
            /* A pick on this lane, from rest. */
            host_encoder[ENC_ALGORITHM]=1;
            unsigned steps=0,fixed=sa_fixed;
            for(unsigned ms=0;ms<SG_RISE+60;ms++) {
                int remake=sa_draw.make && sg.strip;
                advance_audio(1,page!=SG_LFO);
                assert(!remake && !sa_draw.make);
                steps+=fixed!=sa_fixed;
                while(sa_push!=sa_pop)sa_lcd_tick();
                if(sa_current() && !sa_deck.left)check_shelf();
                assert(sa_fixed<=fixed);
                fixed=sa_fixed;
            }
            assert(steps>=8 && fixed==240-SA_POP && deck_holds());
            lit|=1u<<sa_update.choice;
            check_shelf();
            /* Another while it is up. */
            host_encoder[ENC_ALGORITHM]=1;
            advance_audio(40,0);
            assert(deck_holds());
            lit|=1u<<sa_update.choice;
            check_shelf();
            /* The shape only moves its mark. */
            sg_turn_shape(turn&1?-9:7);
            advance_audio(40,0);
            assert(deck_holds());
            check_shelf();
            if(turn==1) {
                /* A notice took the screen. Print everything again. */
                sa_lost=1; sa_fixed=SA_DECK;
                memset(sa_spare,0,sizeof sa_spare);
                sg_repaint();
                host_encoder[ENC_PRESETS]=1;
                advance_audio(SG_RISE+40,0);
                assert(sa.rise==SA_POP && deck_holds());
                check_shelf();
            }
            if(turn==2 && page==SG_FX) {
                host_encoder[ENC_KNOB1]=5;
                host_encoder[ENC_SELECT]=-11;
                advance_audio(120,0);
                assert(deck_holds());
                check_shelf();
                host_encoder[ENC_SELECT]=11;
            }
            advance_audio(SG_HOLD+SG_FALL+60,0);
            assert(!sa_deck.up && !sa_deck.owed && sa_fixed==SA_DECK);
            if(page!=SG_LFO) { sg.cue=0; settle(); check_picture(1); }
        }
        assert(lit==7);
    }
    printf("%u shelves, %u sliding, %u of 16 views playing\n",shelves_seen-start,slides_seen-slides,playing);
    assert(shelves_seen-start>500 && slides_seen-slides>80 && playing>4);
    /* One turn of the main loop in a millisecond, at any point of a
     * picture, a column or a slide. */
    sg_home();
    unsigned risen=0,half=0,within=0,longest=0;
    for(unsigned i=0;i<140;i++) {
        unsigned r=dx_rand(771+i),duration=20+r%400;
        if(i%17==0)sg_scene(1);
        if(i%5==4) { sg_home(); sg.page=(r>>8)%3; sg_repaint(); }
        if(i%23==7) { sa_lost=1; sa_fixed=SA_DECK; memset(sa_spare,0,sizeof sa_spare); sg_repaint(); }
        for(unsigned j=0;j<duration;j++) {
            unsigned n=dx_rand(j+i*977);
            if(n%61==0)host_encoder[(n>>8)%7]=(n>>16)%5-2;
            if(i%11==3 && j%97==50) { sg_home(); }
            /* Half of the runs let a strip last for several steps. */
            passing=i&1?6+r%40:0;
            unsigned before=sa_deck.level,ms=fm1_ms;
            millisecond();
            passing=0;
            within+=fm1_ms-ms>9 && sa_deck.up && sa_deck.ready && sa_deck.level!=before && sa_deck.steps>1;
            longest=fm1_ms-ms>longest?fm1_ms-ms:longest;
            if(sa_draw.make && sg.strip)held=sa_picture;
            half+=sa_deck.up && sa_deck.level>SA_HEAD && sa_deck.level<SA_POP;
        }
        risen+=sa_deck.up;
        settle();
        for(unsigned k=0;k<60 && sa_called() && !deck_holds();k++)settle();
        check_picture(1);
    }
    printf("%u turns moved the shelf from within a drawing, the longest took %u ms\n",within,longest);
    assert(risen>20 && half>200 && within>20);
    printf("Shelf: %u pictures, %u during a slide, matched a plain drawing.\n",
           shelves_seen-start,slides_seen-slides);
    sg_scene(-(int)sg.dial.scene);
    sg_home();
    advance_audio(300,0);
}
static void press(unsigned b,unsigned ms)
{
    fm1_in.buttons=host_pressed=1u<<b;
    advance_audio(ms,0);
    fm1_in.buttons=0; host_released=1u<<b;
    advance_audio(ms,0);
}
/* HOME on HOME keeps the picture that is on its way. From another page
 * it still goes straight there. */
static void check_home_key(void)
{
    for(unsigned scene=0;scene<4;scene++)for(int playing=0;playing<2;playing++) {
        sg_scene((int)scene-(int)sg.dial.scene);
        sg_home();
        if(playing && !br_playing)sg_count_in(1);
        if(!playing)sg_stop();
        advance_audio(700,0);
        unsigned full=sa_timing.full,count=sa_timing.count;
        for(unsigned i=0;i<12;i++) {
            press(BTN_HOME,30);
            assert(!sa_draw.make && !sg.guide && !sg.page);
        }
        assert(sa_timing.full==full);
        if(playing)assert(sa_timing.count-count>12);
        settle(); check_picture(1);
        /* A raised shelf leaves at once, and slides. */
        host_encoder[ENC_ALGORITHM]=1;
        advance_audio(SG_RISE+60,0);
        assert(sa.rise==SA_POP);
        unsigned steps=sa_deck.steps;
        press(BTN_HOME,(SG_FALL+80)/2);
        assert(!sg_shelves() && !sa_deck.up && sa_fixed==SA_DECK && sa_deck.steps-steps>5);
        assert(sa_timing.full==full);
        settle(); check_picture(1);
        press(BTN_FX,30); assert(sg.page==SG_FX);
        press(BTN_HOME,30); assert(!sg.page && sa_timing.full>full);
        settle(); check_picture(1);
        /* The knob names stand over the moving street, fire and train
         * and leave the floor as it was. */
        press(BTN_FX,30); press(BTN_HOME,30);
        advance_audio(1500,1); assert(sa.names);
        advance_audio(700,1); assert(!sa.names);
    }
    puts("HOME pressed again and again keeps its picture.");
}
/* ENV keeps its four slivers, and a fast turn never waits for a window
 * that nobody stopped at. */
static void check_places_kept(void)
{
    unsigned stopped=0,most=0;
    /* No lamp in the crop. Every pixel outside the moving carriage
     * falls in one of the two uncompressed corner regions. */
    for(unsigned x=0;x<SA_WINDOW-1;x++) {
        HtSlice p=ht_column_at(sa_window_from[SG_TRAIN]+x);
        assert(p.x<188-26 && ht_y(p,0)<=SA_ROOF);
        if(p.x>=120)assert(ht_y(p,267)<=SA_PLATFORM_BOTTOM);
        assert(ht_y(p,267)>=(x<SA_PAVING?200:SA_FLOOR));
    }
    for(unsigned scene=0;scene<4;scene++)for(int tint=0;tint<2;tint++) {
        sg_scene((int)scene-(int)sg.dial.scene);
        sg_user.filter_offset[scene]=tint?-30:0;
        sg_home();
        advance_audio(300,0);
        sg_input(1u<<BTN_ENV,0,0);
        host_encoder[ENC_KNOB1]=-4;
        advance_audio(120,0);
        for(unsigned k=0;k<3;k++) { host_encoder[ENC_KNOB1]=1; advance_audio(120,0); }
        host_encoder[ENC_KNOB1]=-3; advance_audio(120,0);
        /* Every place has now stood in its sliver. */
        for(unsigned i=0;i<SG_SCENES*SA_STRIPS;i++)assert(sa_sheet.at[i]);
        if(sa_sheet.end-SA_SHEET>most)most=sa_sheet.end-SA_SHEET;
        unsigned end=sa_sheet.end;
        for(unsigned i=0;i<90;i++) {
            unsigned n=dx_rand(i+scene*91),ms=1+n%45;
            host_encoder[n&64?ENC_KNOB1:ENC_SELECT]=(n>>8)%7-3;
            while(ms--) {
                unsigned at=sg.browse;
                int mid=sg.strip>1;
                millisecond();
                if(sa_draw.make && sg.strip)held=sa_picture;
                stopped+=mid && at!=sg.browse && sg.strip<=1;
            }
            if(i%9==8) {
                for(unsigned limit=4000;limit;limit--) {
                    if(!sg.strip && !sa_flight.pixels) {
                        if(sa.browse==sg.browse && sa_push==sa_pop && !sg.dirty)break;
                        fm1_ms+=11;
                    }
                    sg_draw();
                    if(sa_draw.make && sg.strip)held=sa_picture;
                }
                advance_audio(90,0);
                check_place_page();
            }
        }
        assert(sa_sheet.end==end && dx_x0==0 && dx_x1==240);
        /* Re-enter before a frame outside ENV completes. Even the
         * narrow stationary windows need the new filter tint. */
        sg_home();
        sg_user.filter_offset[scene]=tint?27:-30;
        sg_input(1u<<BTN_ENV,0,0);
        advance_audio(120,0);
        check_place_page();
        sg_home();
        advance_audio(200,0);
        sg_user.filter_offset[scene]=0;
    }
    assert(stopped>40);
    printf("ENV keeps four slivers in %u of %u bytes. %u fast turns left a window unfinished.\n",2*most,2*SA_SLIVERS,stopped);
}
/* The start screen. The title itself is compared with its drawing by
 * run_signe.py. Here the places behind it are painted whole, and their
 * shade measured from every pixel of the title in reach. */
static void check_cover_picture(void)
{
    static const uint8_t from[]={0,126,108,60};
    static uint16_t whole[4][SA_PIXELS];
    const uint8_t *page=sa_background;
    unsigned title=0,open=0;
    for(unsigned y=0;y<240;y++) {
        if(y%SA_ROWS==0)for(unsigned p=0;p<4;p++) {
            Dx d={.v={p==SG_WOODS?50:40,60,70,64,64},.t=700};
            dx_paint(p,DX_HOME,&d,whole[p],y,SA_ROWS);
        }
        for(unsigned x=0;x<240;x++) {
            unsigned n=page[240*y+x],p=x/60;
            if(n<=SA_LOGO_INKS) {
                assert(n && fb[240*y+x]==sa_logo_ink[n-1]);
                ++title;
                continue;
            }
            int near=97;
            for(int j=-18;j<=18;j++)for(int i=-18;i<=18;i++) {
                int a=x+i,b=y+j,h=abs(i),v=abs(j),away=3*(h>v?h:v)+(h>v?v:h);
                if(a<0 || a>239 || b<0 || b>239 || page[240*b+a]>SA_LOGO_INKS)continue;
                if(away<near)near=away;
            }
            unsigned c=swap16(whole[p][240*(y%SA_ROWS)+from[p]+x%60]);
            if((x%60==0 && x) || (x%60==59 && x<239))c=sa_logo_ink[0];
            assert(near<54?n-SA_LOGO_INKS==(unsigned)near:n-SA_LOGO_INKS>=54);
            assert(fb[240*y+x]==sa_set_back(c,n));
            open+=near>=54;
        }
    }
    assert(title>20000 && open>9000);
}
static void check_cover(void)
{
    assert(sg_cover==1 && !br_playing);
    unsigned began=fm1_ms,painted=0;
    uint8_t view[4];
    while(sg_cover) {
        advance_audio(1,0);
        if(sg_cover==1+SA_COVER_PIECES && !painted) {
            painted=fm1_ms-began;
            check_cover_picture();
            sg_display_read(60,view);
            assert(view[1]==6);
            FILE *f=fopen("build/signe-test/cover.rgb565","wb");
            assert(f && fwrite(fb,2,240*240,f)==240*240 && !fclose(f));
        }
        if(fm1_ms-began>20)assert(br_playing && sg.performing==SG_COUNTING);
    }
    assert(painted==SA_COVER_PIECES && fm1_ms-began>=painted+SA_COVER_MS && fm1_ms-began<painted+SA_COVER_MS+3);
    advance_audio(200,1);
    settle(); check_picture(1);
    /* Any touch at any moment takes it down at once, and counts. */
    unsigned key=4;
    while(br_black_key(key))++key;
    for(unsigned touch=0;touch<5;touch++)for(unsigned ms=1;ms<200;ms+=1+ms*3) {
        sg_stop(); sg_home();
        advance_audio(150,0);
        unsigned lane=sg_lane();
        sg_repaint();
        sg_cover=1;
        advance_audio(ms,0);
        assert(sg_cover==1+(ms<SA_COVER_PIECES?ms:SA_COVER_PIECES));
        if(touch==0)fm1_in.notes=1u<<key;
        else if(touch==1)fm1_in.buttons=host_pressed=1u<<BTN_FX;
        else if(touch==2)host_encoder[ENC_PRESETS]=1;
        else if(touch==3)fm1_in.buttons=host_pressed=1u<<BTN_HOME;
        else sg_hint("CHECK",-1);
        advance_audio(1,0);
        assert(!sg_cover);
        if(touch==0)assert(!br_playing && sg.note[br_key_place(key)]);
        if(touch==1)assert(sg.page==SG_FX);
        if(touch==2)assert(sg_lane()!=lane && sg_shelves());
        advance_audio(60,0);
        fm1_in.notes=fm1_in.buttons=0;
        host_released=0xffffffffu;
        advance_audio(20,0);
        settle(); check_picture(1);
    }
    sg_stop(); sg_home(); sg_scene(-(int)sg.dial.scene);
    puts("The start screen stands for four seconds and leaves at any touch.");
}
/* Resting with saved parts is different from an unsaved performance.
 * Compare all events, the storage pages and the returned play state. */
static void check_audition_locks(void)
{
    sg_stop();
    sg_home();
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot();
    sg_store.recall=0;
    sg_track line={.bars=2,.count=SG_NOTES};
    for(unsigned n=0;n<SG_NOTES;n++)
        line.note[n]=(sg_event){BR_NOTE_STEP(53+n%7,84),n/2,110+n,n*3,SG_PLAYED,0,0};
    for(unsigned n=0;n<5;n++)assert(sg_file_track(n,&line,0));
    assert(sg_commit());
    sg_memory_boot();
    assert(sg_prepare());
    sg_count_in(1);
    advance_audio(220,0);
    static uint8_t saved[sizeof sg_flash];
    memcpy(saved,sg_flash,sizeof saved);
    unsigned checksum=sg_checksum(),serial=sg_store.serial;
    assert(!sa_trial_busy() && sg_layers()==7);
    uint8_t request[]={'S','G',2,0},out[120];
    sg_tracks[0].locked=0;
    assert(sg_display_trial(request,4,out)==1 && out[0]==JCP_NOT_ALLOWED);
    sg_tracks[0].locked=1;
    sg_tracks[2].note[47].phase++;
    assert(sg_display_trial(request,4,out)==1 && out[0]==JCP_NOT_ALLOWED);
    sg_tracks[2].note[47].phase--;
    ++sg_store.checksum;
    assert(sa_trial_busy()&128);
    --sg_store.checksum;
    assert(!sa_trial_busy());
    uint8_t trio[]={'S','G',SG_PORTER,SG_HOME,0};
    trio[4]=SG_TONES;
    assert(sg_display_trial(trio,5,out)==1 && out[0]==JCP_BAD_ARGUMENT);
    trio[4]=0; trio[3]=SG_MIX;
    assert(sg_display_trial(trio,5,out)==1 && out[0]==JCP_BAD_ARGUMENT);
    trio[3]=SG_HOME;
    assert(!sg_audition && !sa_trial_busy() && sg_checksum()==checksum);
    for(unsigned pass=0;pass<3;pass++) {
        for(unsigned scene=0;scene<4;scene++) {
            request[2]=scene;
            request[3]=pass==2?SA_SCALE:SG_HOME;
            assert(sg_display_trial(request,4,out)==sizeof out && out[0]==JCP_OK);
            advance_audio(145,0);
            assert(sg_audition && !sg_layers() && !sg_store.changed);
            sg_state before=sg_user;
            trio[2]=scene;
            for(unsigned j=0;j<SG_TONES;j++) {
                trio[4]=j;
                assert(sg_display_trial(trio,5,out)==sizeof out && out[0]==JCP_OK && out[1]==1);
                advance_audio(138,0);
                for(unsigned p=0;p<3;p++) {
                    const sg_tone *t=&sg_tones[scene][p][j];
                    assert(br_part[p].sound.preset==BR_FIRST_PLAITS+t->bank.model);
                    assert(br_part[p].sound.sg_colour==scene*9+3*p+j);
                    assert(br_part[p].sound.sg_layer==SG_SHAPE+sg_saved.shape[scene][3*p+j]);
                }
                assert(!memcmp(&sg_user,&before,sizeof before) && !sg_store.changed);
            }
            if(!pass) {
                assert(sg_display_trial(request,4,out)==sizeof out && out[0]==JCP_OK);
                for(unsigned p=0;p<3;p++)
                    assert(br_part[p].sound.sg_colour==scene*9+3*p+sg_user.tone[scene][p]);
            }
        }
        if(!pass)assert(sg_display_trial((uint8_t[]){0},1,out)==sizeof out);
        else {
            if(pass==2)sa_run.started=fm1_ms-SA_RUN_LIMIT-1;
            assert(!sg_audition_tick(pass==1));
        }
        advance_audio(210,0);
        assert(!sg_audition && br_playing && sg.performing==SG_COUNTING);
        assert(!sa_trial_busy() && sg_user.selected==0 && sg_layers()==7);
        for(unsigned p=0;p<3;p++) {
            assert(sg_tracks[p].locked && sg_tracks[p].count==SG_NOTES);
            assert(!memcmp(sg_tracks[p].note,line.note,sizeof line.note));
        }
        assert(sg_checksum()==checksum && sg_store.serial==serial);
        assert(!memcmp(saved,sg_flash,sizeof saved));
    }
}

/* Draw the traffic in one pass and compare single scanlines in
 * narrow crops. At t=1598 a tail outside the crop lights x=195. */
static void check_traffic(void)
{
    static uint16_t road[240*80];
    DxPixel *saved=dx_canvas;
    Dx p={0};
    p.road=7;
    for(unsigned i=0;i<128;i++) {
        p.playing=i!=0;
        p.t=i==1?1598:dx_rand(i)&4095;
        p.v[1]=i&127;
        int x=i==1?54:dx_rand(i+139)%112;
        int end=i==1?198:240-(int)(dx_rand(i+371)%112);
        dx_x0=0; dx_x1=240; dx_y0=144; dx_y1=224;
        dx_canvas=road;
        for(int j=0;j<240*80;j++)road[j]=(uint16_t)(j*71+i);
        hp_traffic(&p);
        dx_x0=x; dx_x1=end; dx_canvas=cv_px;
        for(int y=152;y<216;y++) {
            dx_y0=y; dx_y1=y+1;
            int row=(y-144)*240;
            for(int j=0;j<240;j++)cv_px[j]=(uint16_t)((row+j)*71+i);
            hp_traffic(&p);
            assert(!memcmp(cv_px+x,road+row+x,(end-x)*sizeof *road));
        }
    }
    dx_canvas=saved;
    dx_x0=dx_y0=0; dx_x1=dx_y1=240;
}

/* At high Drift the lowest string of lamps reaches a different
 * tile. Check the whole visit, departure and return with the cursor
 * moving by one tick. Keep the real lower tiles when the sky clears. */
static void check_lamps(void)
{
    uint16_t frame[3][SA_PIXELS];
    uint8_t request[]={'S','G',SG_PORTER,SG_HOME},reply[120];
    assert(sg_display_trial(request,4,reply)==sizeof reply && reply[0]==JCP_OK);
    sg.dial.drift=127;
    sg_user.filter_offset[SG_PORTER]=0;
    sg.cue=0;
    sg_repaint();
    advance_audio(90,1);
    while(sa_draw.resume)advance_audio(1,1);
    assert(!sa_draw.make && !sa_draw.dials && !sa.browse && sa_draw.valid);
    assert(sa_plate_limit==SA_CAPACITY-2*SA_LAMPS);
    unsigned crops=0,skips=0;
    for(int t=0;t<4096;t++){
        /* Then take every pose out of order, including a loud chirp. */
        sa_picture.t=t<2048?t:(t*439)&2047;
        sa_picture.hit=t<2048?0:127;
        for(int j=0;j<4;j++)sa_picture.meter[j]=dx_rand(4*(t/3)+j)&127;
        sa_draw.dials=!t;
        for(int j=0;j<3;j++){
            unsigned y=j*SA_ROWS;
            cv_oy=-(int)y;
            sa_open_band(y);
            if(sa_draw.w<240)++crops;
            if(!sa_draw.groups)++skips;
            for(unsigned k=0;k<sa_draw.groups*SA_TILE;k++)
                memcpy(frame[j]+(sa_draw.y-y+k)*240,cv_px+sa_draw.origin+k*sa_row_stride(),sa_draw.w*2);
            sa_restore_band(j,cv_px);
            sa_picture.pass=DX_ACTION;
            dx_layers(SG_PORTER,DX_HOME,&sa_picture,cv_px,y,SA_ROWS);
            assert(!memcmp(frame[j],cv_px,SA_PIXELS*2));
        }
    }
    assert(crops>1800 && skips>7000);
    /* Change the wash and bring the count and score in and out.
     * Compare the cached pavement with an independent full strip.
     * Include an extra score update during an unfinished exposure. */
    Dx base=sa_foot;
    base.pass=DX_PLATE;
    dx_layers(SG_PORTER,DX_HOME,&base,frame[0],200,SA_ROWS);
    cv_oy=-200;
    for(unsigned t=0;t<256;t++) {
        sa.notes=t%13<2?0:t%13<5?1:2;
        sa_picture.playing=!!sa.notes;
        sa_picture.road=t&7;
        sa_picture.t=t*13;
        sa_picture.v[4]=dx_rand(t/5)&127;
        sa_draw.foreground=0;
        for(int repeat=0;repeat<1+(sa.notes==2);repeat++) {
            sa_draw.resume=sa.notes==2 && !repeat;
            sa_open_band(200);
            assert(sa_draw.patches && !sa_draw.failed);
            memcpy(frame[1],cv_px,sizeof frame[1]);
            unsigned filter=sa_picture.v[4];
            if(sa_draw.tint) {
                uint16_t ink=dx_ink(dx_filter_ink(filter));
                for(int j=0;j<SA_PIXELS;j++)
                    frame[1][j]=dx_blend(frame[1][j],ink,dx_filter_depth(filter));
            }
            memcpy(cv_px,frame[0],sizeof frame[0]);
            sa_picture.pass=DX_ACTION;
            dx_paint(SG_PORTER,DX_HOME,&sa_picture,cv_px,200,SA_ROWS);
            if(sa.notes)sa_phrase(64);
            assert(!memcmp(frame[1],cv_px,sizeof frame[1]));
        }
    }
    sa_picture.pass=DX_ALL;
    cv_oy=0;
    assert(sg_display_trial((uint8_t[]){0},1,reply)==sizeof reply);
    sg_repaint();
}
/* Every column of a black strip changes in pieces of eight rows. Touch one
 * pixel, then put it back. The LCD gets no more than that piece. */
static void check_train_pieces(unsigned strip)
{
    memset(cv_px,0,2*SA_PIXELS);
    sa_open_rail(strip);
    sa_damage();
    assert(!sa_draw.ready);
    for(unsigned k=0;k<sa_draw.w;k++)for(unsigned j=k%3;j<sa_draw.groups;j+=3) {
        unsigned i=(j*SA_TILE+(k+j)%SA_TILE)*sa_draw.w+k;
        for(unsigned edit=0;edit<2;edit++) {
            cv_px[i]^=0x0821;
            sa_damage();
            assert(sa_draw.ready);
            for(unsigned x=0;x<sa_draw.w;x++)assert(sa_cols[x]==(x==k?1u<<j:0));
            unsigned at=sa_push;
            assert(sa_send() && sa_push==at+1 && !sa_draw.ready);
            const sa_window *p=&sa_queue[at&(SA_SLOTS-1)];
            unsigned x=sa_draw.x+k,y=sa_draw.y+j*SA_TILE;
            assert(p->bytes==2*SA_TILE && p->axis[0]==((x<<8)|(x<<24)));
            assert(p->axis[1]==((y<<8)|((y+SA_TILE-1)<<24)));
            for(unsigned r=0;r<SA_TILE;r++)
                assert(sa_wire[p->start+r]==cv_px[(j*SA_TILE+r)*sa_draw.w+k]);
            sa_pop=sa_acked=sa_push;
        }
    }
    sa_damage();
    assert(!sa_draw.ready);
}
/* Two consecutive exposures of the far door on HOME at 12 ms. A change
 * at the end of one pair of rows used to cancel the next pair's change. */
static void check_train_door(void)
{
    static const uint16_t edge[]={0x25cb,0x04a2,0x12ff,0x0dfe,0x2ca4,0xc520,0xa410,0x248a};
    sa_open_rail(3);
    unsigned x=169-sa_draw.x,y=112-sa_draw.y,w=sa_draw.w;
    memset(cv_px,0,2*SA_PIXELS);
    for(unsigned i=0;i<SA_TILE;i++)cv_px[(y+i)*w+x]=edge[i];
    sa_damage();
    cv_px[(y+3)*w+x]=0x2dfe;
    cv_px[(y+4)*w+x]=0x2c94;
    sa_damage();
    assert(sa_cols[x]==(1u<<(y/SA_TILE)));
    assert(sa_send() && !sa_draw.ready);
    sa_lcd_tick();
    assert(fb[115*240+169]==swap16(0x2dfe) && fb[116*240+169]==swap16(0x2c94));
}
/* Many scattered changes. Every one is sent, no window leaves the strip,
 * and no window carries more still pieces than the cut allows. */
static void check_train_cuts(unsigned strip)
{
    static uint8_t due[56][200/SA_TILE];
    sa_open_rail(strip);
    unsigned w=sa_draw.w,windows=0;
    for(unsigned n=0;n<240;n++) {
        memset(due,0,sizeof due);
        unsigned marks=1+dx_rand(n+strip*977)%(n<120?40:400);
        for(unsigned m=0;m<marks;m++) {
            unsigned r=dx_rand(n*1009+m*31+strip),k=r%w,j=(r>>8)%sa_draw.groups;
            unsigned tall=1+(r>>16)%6,wide=1+(r>>20)%4;
            for(unsigned x=k;x<w && x<k+wide;x++)for(unsigned i=j;i<sa_draw.groups && i<j+tall;i++)
                if(!due[x][i]) { due[x][i]=1; cv_px[(i*SA_TILE+(r>>24)%SA_TILE)*w+x]^=0x0821; }
        }
        sa_damage();
        assert(sa_draw.ready);
        while(sa_draw.ready) {
            unsigned at=sa_push;
            if(!sa_send()) { assert(sa_push!=sa_pop); sa_pop=sa_acked=sa_pop+1; continue; }
            const sa_window *p=&sa_queue[at&(SA_SLOTS-1)];
            unsigned x=((p->axis[0]>>8)&255)-sa_draw.x,e=(p->axis[0]>>24)-sa_draw.x;
            unsigned y=((p->axis[1]>>8)&255)-sa_draw.y,b=(p->axis[1]>>24)-sa_draw.y+1;
            assert(x<=e && e<w && !(y%SA_TILE) && !(b%SA_TILE) && b<=sa_draw.groups*SA_TILE);
            assert(p->bytes==2*(e-x+1)*(b-y) && p->bytes<=SA_WIRE);
            assert(due[x][y/SA_TILE] && due[x][b/SA_TILE-1]);
            for(unsigned c=x;c<=e;c++) {
                unsigned still=0,run=0;
                for(unsigned i=y/SA_TILE;i<b/SA_TILE;i++) {
                    if(!due[c][i]) { ++still; assert(c>x || ++run<=1); }
                    else run=0;
                    due[c][i]=0;
                }
                assert(c==x || (still<=1 && still<(b-y)/SA_TILE));
            }
            for(unsigned r=y;r<b;r++)for(unsigned c=x;c<=e;c++)
                assert(sa_wire[p->start+(r-y)*(e-x+1)+c-x]==cv_px[r*w+c]);
            ++windows;
        }
        for(unsigned k=0;k<w;k++)for(unsigned j=0;j<sa_draw.groups;j++)assert(!due[k][j]);
        sa_pop=sa_acked=sa_push;
    }
    assert(windows>240);
}

/* Check the inverse projection against the painter one column at a
 * time, including the gap above the lamp and the edge of each tile. */
static void check_platform(void)
{
    unsigned left=0;
    for(unsigned b=0;b<4;b++) {
        unsigned x=sa_rail[b].x,w=sa_rail[b].w;
        unsigned top=sa_rail[b].top,bottom=sa_rail[b].bottom;
        assert(x==left && top>=40 && bottom<=200 && top<bottom);
        assert(!((x|w|top|bottom)%SA_TILE) && w*(bottom-top)<=SA_PIXELS);
        for(unsigned j=x;j<x+w;j++) {
            if(j<178) {
                HtSlice p=ht_column_at(j);
                assert(top==40 || top<=(unsigned)ht_y(p,0));
                assert(bottom==200 || bottom>=(unsigned)ht_y(p,267));
                if(j>=SA_TRAIN_FOOT)assert(ht_y(p,267)<=200);
            }
            if(j>=162 && j<=214)assert(b==3 && top==40 && bottom>=115);
        }
        left+=w;
    }
    assert(left==SA_PLATFORM_RIGHT);
    for(unsigned y=0;y<240;y++) {
        unsigned x=0;
        while(x<178 && y>=(unsigned)ht_y(ht_column_at(x),0) &&
              y<(unsigned)ht_y(ht_column_at(x),267))++x;
        assert(sa_wall_start(y)==x);
    }
    /* Each strip has its own run of keys, between the plate and the end. */
    unsigned keys=SA_HOME_RAIL;
    for(unsigned b=0;b<sizeof sa_rail/sizeof *sa_rail;b++) {
        if(b==SA_RAILS) { assert(keys==SA_CAPACITY/2); keys=SA_CORNERS; }
        assert(sa_rail[b].keys==keys && sa_rail[b].w<=sizeof sa_cols/sizeof *sa_cols);
        assert(sa_rail[b].w*(sa_rail[b].bottom-sa_rail[b].top)+SA_COLUMN<=SA_PIXELS);
        keys+=2*sa_rail[b].w*((sa_rail[b].bottom-sa_rail[b].top)/SA_TILE);
    }
    assert(keys==SA_CORNERS+2*SA_ENV_KEYS && keys<=SA_SHEET);
    /* A full-width plate seeds the keys of the upright strips. A changed
     * pixel then marks its whole tile once more, even in a tile whose own
     * key comes from an earlier plate. */
    unsigned push=sa_push,pop=sa_pop,acked=sa_acked;
    sa_push=sa_pop=sa_acked=0;
    memset(cv_px,0,2*SA_PIXELS);
    sa_draw.platform=sa_draw.make=sa_draw.force=1;
    sa_draw.w=240;
    sa_draw.groups=SA_GROUPS;
    for(unsigned y=SA_PLATFORM_TOP;y<SA_PLATFORM_BOTTOM;y+=SA_ROWS) {
        sa_draw.y=y;
        sa_damage();
        for(unsigned j=0;j<sa_draw.groups;j++)assert(sa_draw.rows[j]==(1u<<SA_COLS)-1);
    }
    sa_draw.make=sa_draw.force=0;
    /* A worker can finish writing the keys and stop before acknowledging
     * them. Replaying that half must still send its pixels, just once. */
    sa_damage();
    assert(!sa_draw.ready);
    sa_damage_half(NULL,SA_RESEND);
    for(unsigned j=0;j<SA_GROUPS;j++)
        assert(sa_draw.rows[j]==((j&1)?(1u<<SA_COLS)-1:0));
    sa_damage();
    assert(!sa_draw.ready);
    sa_rail_key saved[4]={0};
    sa_cells cells={DX_JOB_CELLS,cv_px,saved,4,1,1};
    sa_cells_half(&cells,1);
    sa_cells_half(&cells,SA_RESEND);
    assert(sa_cols[2]==1 && sa_cols[3]==1);
    sa_cells_half(&cells,1);
    assert(!sa_cols[2] && !sa_cols[3]);
    for(unsigned b=0;b<SA_RAILS;b++) {
        check_train_pieces(b);
        check_train_cuts(b);
    }
    check_train_door();
    sa_open_rail(1);
    memset(cv_px,0,2*SA_PIXELS);
    cv_px[(9*SA_TILE)*sa_draw.w+17]=1;
    sa_damage();
    /* The LCD has that pixel now. Level strips must take it off again. */
    sa_draw.rail=sa_draw.x=0;
    sa_draw.make=1;
    sa_draw.w=240;
    sa_draw.groups=SA_GROUPS;
    memset(cv_px,0,2*SA_PIXELS);
    sa_draw.y=SA_PLATFORM_TOP+40;
    sa_damage();
    assert(sa_draw.rows[4]&(1u<<((56+17)/SA_TILE)));
    /* On ENV the glass is at the right of three slivers. */
    unsigned scene=sa.scene,browse=sa.browse;
    sa.scene=SG_TRAIN;
    sa.browse=SG_TRAIN+1;
    sa_draw.platform=0;
    sa_draw.make=sa_draw.force=1;
    sa_draw.x=sa_place_x(sa.scene);
    assert(sa_draw.x==SA_ENV_X);
    sa_draw.w=SA_WINDOW;
    sa_draw.groups=SA_GROUPS;
    memset(sa_backing,0xa5,sizeof sa_backing);
    memset(cv_px,0,2*SA_PIXELS);
    for(unsigned y=0;y<200;y+=SA_ROWS) {
        sa_draw.y=y;
        sa_damage();
        for(unsigned j=0;j<sa_draw.groups;j++)assert(sa_draw.rows[j]==(1u<<SA_WINDOW/SA_TILE)-1);
    }
    sa_draw.make=sa_draw.force=0;
    for(unsigned k=0;k<SA_STRIPS;k++) {
        check_train_pieces(SA_RAILS+k);
        check_train_cuts(SA_RAILS+k);
    }
    sa_push=push; sa_pop=pop; sa_acked=acked;
    for(unsigned i=0;i<SA_CAPACITY/2;i++)
        if(i<SA_CORNERS || i>=SA_SHEET)assert(sa_backing[i]==0xa5a5);
    sa.scene=scene;
    sa.browse=browse;
    memset(&sa_draw,0,sizeof sa_draw);
    memset(sa_seen,0,sizeof sa_seen);
}
/* One pixel in each piece of eight by two, on HOME and in ENV's window.
 * Exactly that piece is due, then nothing. A key shared by two pieces or
 * one that reached into the plate would show here. */
static void check_fine(void)
{
    unsigned scene=sa.scene,page=sa.page,browse=sa.browse;
    unsigned push=sa_push,pop=sa_pop,acked=sa_acked;
    sa.scene=SG_SURF;
    /* Downshore keeps a coarse sky. The other views use thin
     * tiles for the score alone. Cross the boundary with a one-row
     * change, then prove the two grids left the plate intact. */
    sa.browse=0;
    for(unsigned i=0;i<4;i++) {
        sa.scene=i==0?SG_SURF:i==1?SG_PORTER:SG_WOODS;
        sa.page=i==3?SG_LFO:SG_HOME;
        unsigned first=i?200:SA_ROWS;
        memset(&sa_draw,0,sizeof sa_draw);
        sa_draw.w=sa_draw.stride=240;
        sa_draw.groups=SA_GROUPS;
        sa_draw.fine=sa_fine_bands();
        unsigned edge=2*sa_fine_keys(sa_draw.fine);
        assert(2*edge==(i?1800:9000));
        sa_backing[edge]=0xae31;
        for(unsigned pass=0;pass<4;pass++)for(unsigned y=0;y<240;y+=SA_ROWS) {
            memset(cv_px,y,2*SA_PIXELS);
            if(pass>=2 && y==first)cv_px[240*39+239]^=1;
            sa_draw.y=y;
            sa_draw.force=!pass;
            sa_damage();
            assert(sa_draw.tall==(y>=first?2:8));
            if(pass==2 && y==first) {
                assert(sa_draw.ready==20 && sa_draw.rows[19]==1u<<29);
            } else assert(!!sa_draw.ready==!pass);
            assert(sa_backing[edge]==0xae31);
        }
    }
    sa.scene=SG_SURF;
    for(unsigned env=0;env<2;env++) {
        sa.page=env?SG_HOME:SG_MIX;
        sa.browse=env?SG_SURF+1:0;
        unsigned w=env?SA_WINDOW:240,bottom=env?200:240,keys=sa_fine_keys(sa_fine_bands());
        assert(keys==3*(bottom/8)*(w/8));
        memset(&sa_draw,0,sizeof sa_draw);
        memset(sa_backing,0xa5,sizeof sa_backing);
        memset(cv_px,0,2*SA_PIXELS);
        sa_draw.fine=sa_fine_bands(); sa_draw.force=1;
        sa_draw.x=env?sa_place_x(sa.scene):0;
        sa_draw.w=w;
        sa_draw.stride=240;
        sa_draw.groups=SA_GROUPS;
        for(unsigned y=0;y<bottom;y+=SA_ROWS) {
            sa_draw.y=y;
            sa_damage();
            for(unsigned j=0;j<SA_ROWS/2;j++)assert(sa_draw.rows[j]==(1u<<(w/8))-1);
        }
        sa_draw.force=0;
        for(unsigned i=0;i<bottom/2*(w/8);i++) {
            unsigned line=i/(w/8),k=i%(w/8),j=line%(SA_ROWS/2);
            uint16_t *p=cv_px+(2*j+(i&1))*240+8*k+(i*5&7);
            for(unsigned on=0;on<2;on++) {
                *p=on?0:0x0821;
                sa_draw.y=line/(SA_ROWS/2)*SA_ROWS;
                sa_damage();
                assert(sa_draw.ready==j+1 && sa_draw.rows[j]==1u<<k);
                sa_push=sa_pop=sa_acked=0;
                assert(sa_send() && !sa_draw.ready && sa_push==1);
                unsigned x=sa_draw.x+8*k;
                assert(sa_queue[0].bytes==32 && sa_queue[0].axis[0]==((x<<8)|((x+7)<<24)));
                assert(sa_queue[0].axis[1]==((2*line<<8)|((2*line+1)<<24)));
                assert(!memcmp(sa_wire+sa_queue[0].start,cv_px+2*j*240+8*k,16));
                assert(!memcmp(sa_wire+sa_queue[0].start+8,cv_px+(2*j+1)*240+8*k,16));
            }
        }
        for(unsigned y=0;y<bottom;y+=SA_ROWS) {
            sa_draw.y=y;
            sa_damage();
            assert(!sa_draw.ready);
        }
        /* A worker that never answered owes its half once more. */
        sa_damage_half(NULL,SA_RESEND);
        for(unsigned j=0;j<SA_ROWS/2;j++)
            assert(sa_draw.rows[j]==((j&1)?(1u<<(w/8))-1:0));
        for(unsigned i=2*keys;i<SA_CAPACITY/2;i++)assert(sa_backing[i]==0xa5a5);
        /* Random marks. All of them go out, with at most one still piece
         * in a line, or a still line between two that are due. */
        sa_draw.y=0;
        for(unsigned r=0;r<400;r++) {
            static uint8_t due[SA_ROWS/2][30];
            memset(due,0,sizeof due);
            unsigned left=0;
            for(unsigned i=0;i<1+r%90;i++) {
                unsigned v=dx_rand(r*97+i),k=v%(w/8),j=(v>>8)%(SA_ROWS/2);
                if(due[j][k])continue;
                due[j][k]=1; ++left;
                cv_px[2*j*240+8*k+3]^=0x0821;
            }
            sa_damage();
            while(sa_draw.ready) {
                sa_push=sa_pop=sa_acked=0;
                assert(sa_send());
                const sa_window *q=&sa_queue[0];
                unsigned x=(((q->axis[0]>>8)&255)-sa_draw.x)/8,e=((q->axis[0]>>24)-sa_draw.x)/8;
                unsigned y=((q->axis[1]>>8)&255)/2,b=(q->axis[1]>>24)/2,before=1;
                assert(b<SA_ROWS/2 && q->bytes==32*(e-x+1)*(b-y+1));
                for(unsigned j=y;j<=b;j++) {
                    unsigned n=0;
                    for(unsigned k=x;k<=e;k++)if(due[j][k]) { due[j][k]=0; --left; ++n; }
                    assert(n?n+1>=e-x+1:before && j<b);
                    before=n;
                }
            }
            assert(!left);
        }
    }
    sa_push=push; sa_pop=pop; sa_acked=acked;
    sa.scene=scene; sa.page=page; sa.browse=browse;
    memset(&sa_draw,0,sizeof sa_draw);
    memset(sa_seen,0,sizeof sa_seen);
}
/* Every pose of the sparrow, smoke and fire against dark and pale
 * backgrounds. Outside the moving rectangles the LCD retains ink. */
static void check_cottage(void)
{
    Dx d={.pass=DX_ACTION};
    for(unsigned b=0;b<4;b++) {
        unsigned x=sa_patch[b].x,y=sa_patch[b].from;
        unsigned w=sa_patch[b].w,h=sa_patch[b].h;
        assert(!(x%SA_TILE || y%SA_TILE || w%SA_TILE || h%SA_TILE));
        assert(x+w<=240 && y+h<=SA_ROWS && sa_patch[b].back>=w*h);
        for(unsigned t=0;t<2048;t++) {
            if(sa_crossing(b,t&1023))continue;
            dx_clock(&d,t,-1);
            d.hit=t<1024?0:127;
            uint16_t clear=t<1024?0:0xffff;
            memset(cv_px,clear&255,2*SA_PIXELS);
            dx_layers(SG_WOODS,DX_HOME,&d,cv_px,b*SA_ROWS,SA_ROWS);
            for(unsigned i=0;i<SA_PIXELS;i++) {
                if(i%240-x<w && i/240-y<h)continue;
                assert(cv_px[i]==clear);
            }
        }
    }
}
/* A repeat may span several rows of a narrow window. Exercise
 * both reserved high bytes as literal ink and each end of the run. */
static void check_plate_words(void)
{
    uint16_t source[SA_PIXELS],packed[SA_PIXELS*2];
    /* Exercise both canvas alignments, including a repeat that reads
     * its own newly written rows. Compare with the original motif. */
    const unsigned gaps[]={4,SA_SLIVER,240};
    for(unsigned g=0;g<3;g++)for(unsigned shift=0;shift<=1;shift++){
        unsigned gap=gaps[g];
        uint16_t *dst=cv_px+gap+shift;
        for(unsigned i=0;i<gap;i++)dst[(int)i-(int)gap]=dx_rand(i);
        for(unsigned n=1;n<=260;n++) {
            memset(dst,0x55,(n+1)*sizeof *dst);
            assert(sa_repeat(dst,gap,n)==dst+n);
            for(unsigned i=0;i<n;i++)
                assert(dst[i]==(uint16_t)dx_rand(i%gap));
            assert(dst[n]==0x5555);
        }
    }
    for(int w=SA_SLIVER;w<=240;w+=240-SA_SLIVER) {
        int count=w*SA_ROWS;
        for(unsigned mode=0;mode<3;mode++) {
            for(int i=0;i<count;i++)
                source[i]=mode==0?0xfe00u+(i&3):
                    mode==1?(0xfe00u|(dx_rand(i)&511)):
                    ((i/271)&1?(i&3):0xffff);
            uint16_t *end=sa_pack(packed,packed+2*count,source,w);
            assert(end && end<=packed+2*count);
            if(!mode)assert(end-packed<count/10);
            memset(cv_px,0x55,sizeof(source));
            sa_unpack(packed,cv_px,w);
            assert(!memcmp(source,cv_px,2*count));
            assert(!sa_pack(packed,end-1,source,w));
        }
    }
    /* A cropped stream may copy from the row above, but never from
     * the invisible margins. Poison both gaps and check every row,
     * including odd offsets and the very last visible pixel. */
    for(unsigned place=0;place<SG_SCENES;place++) {
        unsigned left=sa_window_from[place];
        for(unsigned i=0;i<SA_PIXELS;i++) {
            unsigned x=i%240,y=i/240;
            source[i]=(y%3==0?0xff00u:0xfe00u)+(x&3);
        }
        uint16_t *end=sa_pack(packed,packed+2*SA_PIXELS,source+left,SA_WINDOW);
        assert(end);
        memset(cv_px,0x55,sizeof source);
        sa_unpack(packed,cv_px+left,SA_WINDOW);
        for(unsigned i=0;i<SA_PIXELS;i++) {
            unsigned x=i%240;
            assert(cv_px[i]==(x>=left && x<left+SA_WINDOW?source[i]:0x5555));
        }
        assert(!sa_pack(packed,end-1,source+left,SA_WINDOW));
    }
    /* A raw prefix ends in the same stream as escaped 0xffff ink.
     * Test both alignments and both strides, including the jump to
     * the other core's first row and the last word of a tight strip. */
    for(int crop=0;crop<2;crop++)for(unsigned shift=0;shift<2;shift++){
        int width=crop?SA_WINDOW:240;
        unsigned left=crop?sa_window_from[SG_SURF]:0;
        for(unsigned i=0;i<SA_PIXELS;i++)
            source[i]=i%7?dx_rand(i):0xffff;
        uint16_t *next=packed+shift;
        memset(cv_px,0x55,sizeof source);
        for(unsigned half=0;half<2;half++) {
            unsigned at=half*SA_PIXELS/2+left;
            uint16_t *start=next;
            next=sa_pack_rows(start,packed+2*SA_PIXELS,source+at,width,SA_ROWS/2,crop?6:9);
            assert(next);
            sa_unpack_rows(start,cv_px+at,width,SA_ROWS/2);
            assert(!sa_pack_rows(start,next-1,source+at,width,SA_ROWS/2,crop?6:9));
        }
        for(unsigned i=0;i<SA_PIXELS;i++) {
            unsigned x=i%240;
            assert(cv_px[i]==(x>=left && x<left+width?source[i]:0x5555));
        }
    }
    /* Zero can be named before a literal. Exercise all 65,536
     * colours, dictionary collisions and a reset on an odd byte. */
    for(unsigned base=0;base<65536;base+=SA_PIXELS/2-1) {
        source[0]=0;
        for(unsigned i=1;i<SA_PIXELS/2;i++)source[i]=base+i-1;
        uint8_t *begin=sa_background+1;
        uint8_t *end=sa_pack_bytes(begin,source,SA_PIXELS/2);
        assert(end && *begin==sa_bucket(0));
        memset(cv_px,0x55,sizeof source);
        sa_unpack_bytes(begin,cv_px,SA_PIXELS/2);
        assert(!memcmp(source,cv_px,SA_PIXELS) && cv_px[SA_PIXELS/2]==0x5555);
    }
    /* A flat row takes three words at either width. Five equal strips
     * fit in ENV. Reserving a sixth on HOME needs the compact fallback. */
    for(unsigned i=0;i<SA_PIXELS;i++)source[i]=1+i/240;
    unsigned bytes=2*(sa_pack(packed,packed+2*SA_PIXELS,source,240)-packed);
    unsigned limit=sa_word_limit;
    sa_word_limit=5*bytes;
    assert(!sa.browse && !sa_store_words(0,source));
    sa.browse=1;
    for(unsigned i=0;i<5;i++)assert(sa_store_words(i,source));
    assert(sa_plate_offset[5]==sa_word_limit);
    sa.browse=0;
    /* A plain score must fit after rounding its start to a word.
     * Tighten the limit by one byte and the old raw flag must clear.
     * Then make room again, including for inks the packer escapes. */
    unsigned page=sa.page;
    sa.page=SG_LFO;
    sa_plate_offset[5]=3;
    for(unsigned i=0;i<3;i++) {
        sa_word_limit=4+2*SA_PIXELS-(i==1);
        if(i==2)for(unsigned j=0;j<SA_PIXELS;j++)source[j]=0xfe00+(j&511);
        sa_backing[2+SA_PIXELS]=0x521f;
        assert(sa_store_band(5,source));
        assert(!!(sa_raw&32)==(i!=1) && sa_plate_offset[6]<=sa_word_limit);
        assert(sa_backing[2+SA_PIXELS]==0x521f);
        memset(cv_px,0,2*SA_PIXELS);
        sa_restore_band(5,cv_px);
        assert(!memcmp(cv_px,source,2*SA_PIXELS));
    }
    sa.page=page;
    sa_raw=0;
    sa_word_mask=0;
    sa_word_limit=limit;
    memset(sa_plate_offset,0,sizeof sa_plate_offset);
}
static void check_shorebreak(void)
{
    for(int bank=0;bank<2;bank++) for(int lift=36;lift<=229;lift++) {
        int factor=hdsea_factor(lift,bank);
        for(int crest=-100;crest<=280;crest++) {
            int rise=crest*lift/(bank?6256:9836);
            assert(dx_clamp(crest*factor>>22,0,9)==dx_clamp(rise,0,9));
        }
    }
    for(int n=1;n<=12;n++) for(int j=0;j<n+3;j++) {
        unsigned shade=4*j<=n?0:2*j<=n?1:4*j<=3*n?2:3;
        assert(((hdsea_face[n]>>(2*j))&3u)==shade);
    }
}
/* The deer passes behind the same blades of grass. Removing the spare
 * mask space must give the same result, including a hard left pan and
 * moving light on the grass. Leave the trunk its complete scratch area. */
static void check_reeds(void)
{
    static uint16_t bg[2][SA_PIXELS],plain[SA_PIXELS],cached[SA_PIXELS];
    unsigned limit=sa_plate_limit,edge=sa_edge_pixels;
    uint16_t *canvas=dx_canvas;
    sa_plate_limit=SA_CAPACITY-2*HU_MASK;
    for(int filter=0;filter<=127;filter+=127) {
        Dx d={.v={69,92,64,64,filter},.pass=DX_PLATE};
        sa_edge_pixels=HU_MASK;
        for(int j=0;j<2;j++) {
            dx_layers(SG_WOODS,DX_FX,&d,bg[j],80+40*j,40);
            assert(DX_MASK[HU_EDGE+j*HU_HIGH]);
        }
        d.pass=DX_ACTION;
        for(int i=0;i<24;i++) {
            d.t=i*37; d.hit=(i*19)&127;
            d.deer=(i%3)-1; d.stride=(i*11)&127;
            for(int j=0;j<2;j++) {
                memcpy(plain,bg[j],sizeof plain);
                memcpy(cached,bg[j],sizeof cached);
                sa_edge_pixels=HU_MASK;
                dx_layers(SG_WOODS,DX_FX,&d,cached,80+40*j,40);
                sa_edge_pixels=HU_EDGE;
                dx_layers(SG_WOODS,DX_FX,&d,plain,80+40*j,40);
                assert(!memcmp(cached,plain,sizeof plain));
            }
        }
    }
    sa_plate_limit=limit; sa_edge_pixels=edge;
    dx_canvas=canvas;
}

/* On a narrow preview strip below the driftwood, the temporary bottom
 * edge used to precede the top. Guard both sides of the requested rows. */
static void check_dune(void)
{
    static uint16_t image[240*240];
    uint16_t *canvas=dx_canvas;
    Dx d={.t=408,.pass=DX_ALL};
    for(unsigned y=209;y<240;y++) {
        unsigned end=y+23<240?y+23:240;
        memset(image,0,sizeof image);
        dx_layers(SG_SURF,DX_HOME,&d,image+y*240,y,end-y);
        for(unsigned i=0;i<y*240;i++)assert(!image[i]);
        for(unsigned i=end*240;i<240*240;i++)assert(!image[i]);
    }
    /* Protect both camp strips and the part of the mask borrowed by
     * the ENV plate. Compare the cached silhouette with the painter on
     * contrasting grounds, then again over a moving fire at every tempo. */
    static uint16_t camp[HDSEA_MASK],plain[SA_PIXELS],cached[SA_PIXELS];
    unsigned limit=sa_plate_limit,edge=sa_edge_pixels;
    sa_plate_limit=SA_CAPACITY-2*HDSEA_MASK;
    for(int crop=0;crop<=1;crop++) {
        int bottom=crop?200:240;
        dx_x0=crop?sa_window_from[SG_SURF]:0;
        dx_x1=crop?dx_x0+SA_WINDOW:240;
        d.pass=DX_PLATE;
        d.v[0]=d.v[1]=d.v[3]=d.hit=d.meter[0]=127;
        sa_edge_pixels=HDSEA_MASK;
        memset(image,0,sizeof image);
        for(int y=80;y<160;y+=40)
            dx_layers(SG_SURF,DX_HOME,&d,image+y*240,y,40);
        assert(DX_MASK[crop?HDSEA_CAB_READY:HDSEA_READY]);
        unsigned end=crop?2*HDSEA_RUNS+HDSEA_CAB:HDSEA_MASK;
        unsigned start=end-(crop?HDSEA_UPPER:HDSEA_PRINT);
        const uint16_t *r=DX_MASK+(crop?0:HDSEA_RUNS);
        unsigned used=2*HDSEA_RUNS+(crop?0:HDSEA_CAB);
        for(;*r;r+=2)used+=*r;
        assert(used<=start);
        memcpy(camp,DX_MASK,sizeof camp);
        for(int y=160;y<bottom;y+=40)
            dx_layers(SG_SURF,DX_HOME,&d,image+y*240,y,40);
        assert(!memcmp(camp,DX_MASK,start*sizeof *camp));
        assert(!memcmp(camp+end,DX_MASK+end,(HDSEA_MASK-end)*sizeof *camp));
        for(int y=160;y<bottom;y+=40) {
            for(int ground=0;ground<=255;ground+=255) {
                memset(plain,ground,sizeof plain);
                memset(cached,ground,sizeof cached);
                dx_strip(&d,y,40);
                dx_canvas=cached;
                hdsea_marks(DX_MASK+start,0);
                dx_canvas=plain;
                if(y==200)dx_y1=209;
                hdsea_dune(0);
                for(int i=dx_x0;i<SA_PIXELS;i+=240)
                    assert(!memcmp(plain+i,cached+i,(dx_x1-dx_x0)*sizeof *plain));
            }
            d.pass=DX_ACTION;
            for(int i=0;i<128;i++) {
                d.t=(271*i)&4095; d.v[0]=i;
                memcpy(cached,image+y*240,sizeof cached);
                memcpy(plain,cached,sizeof plain);
                sa_edge_pixels=HDSEA_MASK;
                dx_layers(SG_SURF,DX_HOME,&d,cached,y,40);
                sa_edge_pixels=0;
                dx_layers(SG_SURF,DX_HOME,&d,plain,y,40);
                for(int j=dx_x0;j<SA_PIXELS;j+=240)
                    assert(!memcmp(plain+j,cached+j,(dx_x1-dx_x0)*sizeof *plain));
            }
        }
    }
    dx_x0=0;dx_x1=240;
    sa_plate_limit=limit;sa_edge_pixels=edge;
    dx_canvas=canvas;
}
int main(int argc,char **argv)
{
    static uint8_t bank[SG_AMB_BYTES] __attribute__((aligned(4)));
    FILE *media=fopen("tools/signe/ambience/signe_ambience.bin","rb");
    assert(media && fread(bank,1,sizeof bank,media)==sizeof bank && !fclose(media));
    sg_amb_flash=bank;
    assert(sg_amb_here());
    /* CRC of each 240 x 61 crop in LCD byte order before lighting. */
    static const uint32_t approved[]={0x74f353efu,0x30fb7fa6u,0xd606e78bu,0xf1115e46u};
    for(unsigned i=0;i<4;i++) {
        sa_inlay(i);
        assert(sg_crc(sa_backing,240*61*2)==approved[i]);
    }
    if(argc>1 && !strcmp(argv[1],"cover")) {
        memset(host_project_flash,0xff,sizeof host_project_flash);
        memset(sg_flash,0xff,sizeof sg_flash);
        assert(host_init_resources());
        br_app_init();
        fm1_ms=5000;
        check_cover();
        return 0;
    }
    check_cottage();
    check_platform();
    check_fine();
    check_plate_words();
    check_shading();
    check_score_ink();
    check_shorebreak();
    check_dune();
    check_reeds();
    memset(host_project_flash,0xff,sizeof host_project_flash);
    memset(sg_flash,0xff,sizeof sg_flash);
    assert(host_init_resources());
    br_app_init();
    fm1_ms=5000;
    advance_audio(200,0);
    unsigned int checksum=sg_checksum(),serial=sg_store.serial;
    unsigned selected=sg_user.selected;
    uint8_t out[120]={0};
    unsigned ms=argc>1?(unsigned)atoi(argv[1]):3200;
    assert(br_playing && sg.performing==SG_COUNTING);
    /* A refusal must be visible without touching the saved line or
     * silencing the count. Only a read is needed for a preflight. */
    assert(!sa_trial_busy());
    {
        uint8_t request[]={'S','G',1,0};
        sg_tracks[1].count=sg_tracks[1].locked=1;
        assert(sg_display_trial(0,0,out)==sizeof out && out[44]==128 && out[48]==2);
        assert(sg_display_trial(request,4,out)==1 && out[0]==JCP_NOT_ALLOWED);
        assert(!sg_audition && br_playing && sg_tracks[1].locked && sg_tracks[1].count==1);
        sg_tracks[1].count=sg_tracks[1].locked=0;
        sg.guide=1;
        assert(sa_trial_busy()==64);
        sg.guide=0;
        assert(!sa_trial_busy());
    }
    check_traffic();
    check_lamps();
    check_spacing();
    for(unsigned scene=0;scene<4;scene++)for(unsigned page=0;page<3;page++) {
        uint8_t request[]={'S','G',scene,page};
        assert(sg_display_trial(request,4,out)==sizeof out && out[0]==JCP_OK && sg_audition);
        advance_audio(ms,1);
        assert(sg_display_trial(0,0,out)==sizeof out);
        assert(sa_run.count && sa.notes==2 && sa_run.px && sa_run.windows);
        assert(sa_run.state[1]==sa_plate_offset[6]);
        assert(sg_store.serial==serial && !sg_store.changed);
        printf("%u%u %u frames, avg %u max %u pixels, %u windows, %u bytes, attacks",
               scene,page,sa_run.count,sa_run.px/sa_run.count,sa_run.px_max,
               sa_run.windows/sa_run.count,sa_plate_offset[6]);
        for(unsigned p=0;p<4;p++)printf(" %u",sa_run.notes[p]);
        printf(" peaks");
        for(unsigned p=0;p<4;p++)printf(" %u",sa_run.peak[p]);
        puts(""); fflush(stdout);
        for(unsigned p=0;p<4;p++) {
            assert(sa_run.notes[p]>0);
            if(ms>=3200)assert(sa_run.peak[p]>0 && sa_run.sounding[p]>0);
            assert(sa_run.sounding[p]<=sa_run.count);
            assert((unsigned)(out[60+2*p]+256*out[61+2*p])==sa_run.sounding[p]);
        }
        if(scene==SG_TRAIN && page==SG_HOME) {
            /* The lower edge is held in the score's light only while
             * visible. Recover exactly the original platform on SEQ,
             * then put the score back without rebuilding the room. */
            assert(sa_draw.paving && !sa_draw.make);
            for(int k=0;k<4;k++) {
                sg.hidden=!(k&1);
                sg.dirty=1;
                advance_audio(148,1);
                assert(!!sa_draw.paving==!sg.hidden && !sa_draw.make);
            }
        }
        if(scene==SG_WOODS && page==SG_HOME) {
            assert(sa_draw.patches && !sa_draw.make);
            cv_oy=-120;
            sa_draw.dials=0;
            sa_open_band(120);
            assert(sa_draw.x==128 && sa_draw.w==24 && sa_draw.groups==3);
            uint16_t patch[24*24];
            for(unsigned y=0;y<24;y++)
                memcpy(patch+y*24,cv_px+sa_draw.origin+y*sa_row_stride(),48);
            sa_draw.dials=1;
            sa_open_band(120);
            assert(!sa_draw.x && sa_draw.w==240 && sa_draw.groups==5);
            for(unsigned y=0;y<24;y++)
                assert(!memcmp(patch+y*24,cv_px+y*240+128,48));
            cv_oy=0;
        }
        if((scene==SG_SURF && page==SG_HOME) || (scene==SG_WOODS && page==SG_MIX)) {
            /* Repeat the score over one exposure, then exhaust its
             * optional cache. All paths must match the direct image. */
            unsigned saved=sa_word_limit;
            while(sa_draw.resume)advance_audio(1,1);
            cv_oy=-200;
            sa_draw.resume=4;
            sa_open_band(200);
            unsigned mode=sa_plate_offset[SA_BANDS]+2*SA_PIXELS<=sa_word_limit?2:1;
            if(scene==SG_SURF)assert(mode==2);
            assert(sa_draw.foreground==mode);
            uint16_t first[SA_PIXELS];
            memcpy(first,cv_px,sizeof first);
            for(int i=mode;i>=0;i--) {
                if(i!=(int)mode)sa_draw.foreground=0;
                if(i==1 && mode==2)sa_word_limit=sa_plate_offset[SA_BANDS]+2*SA_PIXELS-2;
                if(!i)sa_word_limit=sa_plate_offset[SA_BANDS];
                sa_open_band(200);
                assert(sa_draw.foreground==i);
                assert(!memcmp(first,cv_px,sizeof first));
            }
            sa_draw.resume=0;
            sa_word_limit=saved;
            cv_oy=0;
        }
        /* Sweep through both filter colors, neutral, and the two end
         * stops. Also exercise the held and moving spoon at every angle. */
        int original=sg_user.filter_offset[scene];
        int spoon=scene==SG_SURF && page==SG_FX;
        for(int k=0;k<(spoon?128:8);k++) {
            int filter=spoon?k:(int[]){0,56,63,64,78,127,95,64}[k];
            sg_user.filter_offset[scene]=filter-64;
            if(k==2)sg_hint("FILTER",-1);
            if(k==5)sg.cue=0;
            advance_audio(spoon?61:34,1);
            if(spoon)assert(sa_wood.offset[SA_BANDS]<SA_WOOD);
        }
        sg_user.filter_offset[scene]=original;
        sg.cue=0;
        if(spoon) {
            uint8_t prior[4];
            for(int k=0;k<4;k++)prior[k]=*sg_control(SG_FX,k);
            for(int i=0;i<15;i++) {
                for(int k=0;k<4;k++)*sg_control(SG_FX,k)=
                    i<2?127*(1-i):dx_rand(111*i+k)&127;
                advance_audio(247,1);
            }
            for(int k=0;k<4;k++)*sg_control(SG_FX,k)=prior[k];
        }
        advance_audio(35,1);
    }
    for(unsigned k=0;k<8;k++) {
        uint8_t request[]={'S','G',1,SA_PLACES+(k*3)%4};
        assert(sg_display_trial(request,4,out)==sizeof out && sg.browse==1+(k*3)%4);
        advance_audio(140,0);
        check_place_page();
    }
    for(unsigned scene=0;scene<4;scene++)for(unsigned page=SG_MIDI;page<=SA_GUIDE;page++) {
        uint8_t request[]={'S','G',scene,page};
        assert(sg_display_trial(request,4,out)==sizeof out && out[3]==page);
        advance_audio(360,0);
        assert(!sa_draw.failed && sa_run.count>9 && sa_run.px);
        if(page==SG_MIDI)check_control_surface();
        if(page==SG_LFO) {
            for(unsigned y=0;y<240;y+=40) {
                cv_oy=-(int)y;
                sa_shutter_case(y);
                sa_shutter_live(y,1);
                sa_finish_strip(y,64);
                for(unsigned j=0;j<SA_PIXELS;j++)assert(fb[240*y+j]==swap16(cv_px[j]));
            }
            cv_oy=0;
        }
    }
    interrupt_draws();
    assert(sg_display_trial((uint8_t[]){0},1,out)==sizeof out && !sg_audition);
    advance_audio(220,1);
    assert(sg_checksum()==checksum && sg_user.selected==selected && sg_store.serial==serial);
    assert(!sg_store.changed && sg.performing==SG_COUNTING && br_playing);
    puts("All four parts active. Retained LCD and original journal match.");
    check_controls();
    check_edit_page();
    puts("GLO routing and ALGORITHM shelf updates match complete frames.");
    /* Stop on the beach. No turns, notes or plate invalidations should
     * be needed for white water to cross the open sea left of the sun. */
    sg_stop();
    sg_home();
    sg_scene(SG_SURF-sg.dial.scene);
    advance_audio(250,1);
    assert(!br_playing && sa.scene==SG_SURF && sa.page==SG_HOME);
    for(int i=0;i<3;i++) {
        *sg_control(SG_FX,3)=i*127/2;
        advance_audio(150,1);
        uint16_t prev[14][96];
        for(int y=0;y<14;y++)memcpy(prev[y],fb+240*(81+y),sizeof prev[y]);
        advance_audio(260,1);
        int changed=0;
        for(int y=0;y<14;y++)for(int x=0;x<96;x++)
            changed+=prev[y][x]!=fb[240*(81+y)+x];
        assert(!sa_draw.make && changed>100);
    }
    /* Compare the two masked strips with a direct painting, including
     * light from the truck that reaches past the edge of its hood. */
    for(unsigned i=0;i<64;i++) {
        Dx d=sa_picture;
        dx_clock(&d,i*163,-1);
        for(int k=0;k<4;k++) {
            d.v[k]=i<2?127*i:dx_rand(i*17+k)&127;
            d.meter[k]=dx_rand(i*13+k*33)&127;
        }
        uint16_t direct[SA_PIXELS];
        for(int y=80;y<=120;y+=40) {
            d.pass=DX_ALL;
            dx_paint(SG_SURF,DX_HOME,&d,direct,y,40);
            d.pass=DX_PLATE;
            dx_paint(SG_SURF,DX_HOME,&d,cv_px,y,40);
            d.pass=DX_ACTION;
            dx_paint(SG_SURF,DX_HOME,&d,cv_px,y,40);
            assert(!memcmp(direct,cv_px,sizeof direct));
        }
    }
    puts("Downshore surf moves at rest across the AMBIANCE range.");
    for(unsigned scene=0;scene<4;scene++) {
        sg_scene((int)scene-(int)sg.dial.scene);
        advance_audio(200,1);
        sg.until=fm1_ms;
        advance_audio(40,1);
        for(unsigned lane=0;lane<3;lane++) {
            host_encoder[ENC_PRESETS]=1;
            advance_audio(120,1);
            assert(!sg.cue && sg_shelves() && sa.rise && sa.player==sg_lane());
        }
        advance_audio(SG_RISE,1);
        assert(sa.rise==SA_POP);
        advance_audio(SG_HOLD+SG_FALL,1);
        assert(!sa.rise && !sg_shelves());
        /* Look at every place from here, by either knob, and come back. */
        uint8_t view[4];
        sg_input(1u<<BTN_ENV,0,0);
        advance_audio(260,0);
        sg_display_read(60,view);
        assert(sg.browse==scene+1u && view[1]==3);
        check_place_page();
        host_encoder[ENC_SELECT]=-4;
        advance_audio(140,0);
        assert(sg.browse==1);
        check_place_page();
        for(unsigned k=2;k<=4;k++) {
            host_encoder[k&1?ENC_SELECT:ENC_KNOB1]=1;
            advance_audio(140,0);
            assert(sg.browse==k && sg.dial.scene==scene);
            check_place_page();
        }
        sg_home();
        advance_audio(200,1);
        assert(!sa.browse && sa.scene==scene);
    }
    check_places_kept();
    check_meters();
    check_shutter_mount();
    check_deck();
    check_home_key();
    check_audition_locks();
    return 0;
}
