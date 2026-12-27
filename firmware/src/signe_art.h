/* SPDX-License-Identifier: GPL-3.0-only */
/* The four sleeves share a set of printing inks. Each five-byte stamp is
 * x, y, width, height, ink. Only stamps intersecting this LCD strip draw.
 * No scene bitmap, second canvas, trigonometry or audio callbacks. */
enum {
    SI, SI_PLUM, SI_SLATE, SI_BLUE, SI_LILAC, SI_PINK, SI_BRICK, SI_RUST,
    SI_RED, SI_ORANGE, SI_GOLD, SI_LIGHT, SI_PAPER, SI_TEAL, SI_MINT,
    SI_OLIVE, SI_LIME, SI_FOG, SI_LAMP, SI_SIGN, SI_BASS, SI_KEYS, SI_LEAD, SI_DRUM,
    /* 24..59 hold the shade and highlight ramps. */
    SI_LEAF=60, SI_MIST=SI_LEAF+9, SI_JADE=SI_MIST+5, SI_AMBER, SI_ROLL,
    /* The cabinet's wood, and as above its shadow and its light. */
    SI_WOOD=SI_ROLL+4, SI_INKS=SI_WOOD+43
};
/* The wood of each cabinet before its tint. */
static const uint8_t sp_stock[]={SI_RUST,SI_TEAL,SI_RUST,SI_BLUE};
static const uint16_t sg_ink[]={
    RGB(19,18,40),RGB(43,34,64),RGB(63,59,99),RGB(88,97,146),
    RGB(157,131,173),RGB(229,139,166),RGB(84,44,66),RGB(134,59,72),
    RGB(198,72,78),RGB(247,124,83),RGB(255,181,91),RGB(255,222,135),
    RGB(255,245,207),RGB(25,68,82),RGB(77,164,145),RGB(65,111,72),
    RGB(181,204,100),RGB(152,202,205)
};
#define SG_INK sg_ink[SI]
#define SG_BONE sg_ink[SI_PAPER]
static struct {
    uint16_t ink[SI_INKS];
    unsigned last, turns[4], phase, mask;
    uint8_t win[4], needle[4], bloom, meter, player, notes, names, cars;
    uint8_t step, scene, page, focus, beat, rise, browse;
} sa;
/* The shelf and the rail that carries its NOW PLAYING plate. */
enum { SA_RAIL=18, SA_POP=SA_RAIL+80 };
#if (defined(FM1_DEVICE) && BR_PRODUCT_FM1) || defined(SIGNE_FAST_HOST)
/* One strip can take 30 ms. The shelf does not wait for it: the shapes
 * below and the ones in draw.h let it take the step that is due. */
static void sa_breathe(void);
#define DX_POLL() sa_breathe()
#else
#define DX_POLL()
#endif
/* Keep the shared inner loops in instruction RAM. Calls from
 * flash can span more than four MiB: load the function address
 * before the call, as for the interrupt's foreground fallback. */
#ifdef FM1_DEVICE
#define DX_SHARED __attribute__((section(".ram_audio.signe")))
#define DX_CALL(fn,...) __extension__ ({ __typeof__(&fn) volatile call_=fn; call_(__VA_ARGS__); })
#elif !defined(DX_SHARED)
#define DX_SHARED
#define DX_CALL(fn,...) fn(__VA_ARGS__)
#endif
/* A busy core never started its half. A failed one may have already
 * written some of the keys, so change detection needs a separate retry. */
#if defined(FM1_DEVICE) && BR_PRODUCT_FM1
#define DX_SHARE_RETRY(job,run,retry) do { \
    unsigned lent=fm1_cpu1_worker_side_give((void *)(uintptr_t)(job)); \
    DX_CALL(run,job,0); \
    if(!lent || !fm1_cpu1_worker_side_join())DX_CALL(run,job,lent?(retry):1); \
} while(0)
#else
#define DX_SHARE_RETRY(job,run,retry) do { run(job,1); run(job,0); } while(0)
#endif
#define DX_SHARE(job,run) DX_SHARE_RETRY(job,run,1)
static __attribute__((noinline)) void sa_tile(int x,int y,int w,int h,int c)
{
    DX_POLL();
    if(y+cv_oy<(int)cv_h && y+cv_oy+h>0 && x<cv_ox+(int)cv_w && x+w>cv_ox) cv_rect(x,y,w,h,sa.ink[c]);
}
/* Four line phases break up the bands in a small RGB565 ramp. Work on
 * visible rows only. The paper grain stays put as the scene moves. */
static __attribute__((noinline)) void sa_grad(int x,int y,int w,int h,int a,int b)
{
    if(h<=0 || w<=0 || x>=240 || x+w<=0) return;
    int lo=y+cv_oy<0?-cv_oy-y:0,hi=br_clip((int)cv_h-cv_oy-y,0,h);
    int left=x<cv_ox?cv_ox-x:0;
    int right=br_clip(cv_ox+(int)cv_w-x,0,w);
    for(int i=lo;i<hi;i++) {
        int t=i*255/h;
        uint16_t base=hd_mix(sa.ink[a],sa.ink[b],t);
        cv_rect(x,y+i,w,1,base);
        int d=(i&1)?14:-14;
        uint16_t grain=hd_mix(sa.ink[a],sa.ink[b],br_clip(t+d,0,255));
        if(grain!=base) {
            int j=left+((i*3-left)&3);
            if(j>=right)continue;
            uint16_t *row=hd__at(x+j,y+i);
            for(int k=0;k<right-j;k+=4)row[k]=swap16(grain);
        }
    }
}
/* A soft pool of reflected light. Only the area inside the ellipse is
 * shaded. The falloff is quadratic with no floating point or extra buffer. */
static __attribute__((noinline)) void sa_glow(int x,int y,int w,int h,int ink,int power)
{
    if(w<1 || h<1 || power<=0 || y+cv_oy-h>=(int)cv_h || y+cv_oy+h<0) return;
    int wx=65536/(w*w),hy=65536/(h*h);
    int32_t box[]={x-w,y-h,x+w,y+h};
    if(!hd__clip(box))return;
    DX_POLL();
    hd_src_t src=hd_src(sa.ink[ink]);
    for(int j=box[1];j<=box[3];j++) {
        int span=65536-(j-y)*(j-y)*hy;
        uint16_t *p=hd__at(box[0],j);
        for(int i=box[0];i<=box[2];i++,p++) {
            int a=span-(i-x)*(i-x)*wx;
            if(a>0) hd__pp(p,&src,(a*power)>>16);
        }
    }
}
static void sa_stamp(int x,int y,const uint8_t *p)
{
    for(;p[2];p+=5) sa_tile(x+p[0],y+p[1],p[2],p[3],p[4]);
}
/* Store consecutive rectangles in flash as five bytes each. The origin
 * may move. The relative coordinates, size and ink belong to the art. */
#define SA_TILES(x,y,...) do { \
    static const uint8_t tiles[]={__VA_ARGS__,0,0,0}; \
    sa_stamp((x),(y),tiles); \
} while(0)
static void sa_line(int x,int y,int a,int b,int c)
{
    if((y+cv_oy<(int)cv_h || b+cv_oy<(int)cv_h) && (y+cv_oy>=0 || b+cv_oy>=0))
        cv_line(x,y,a,b,sa.ink[c]);
}
/* Share the table lookup and remainder across all the animated views. */
static __attribute__((noinline)) int sa_wave(unsigned n)
{
    static const int8_t value[]={0,1,2,3,4,4,3,2,1,0,-1,-2,-3,-4,-4,-3,-2,-1};
    return value[n%18];
}
static void sa_disc(int x,int y,int r,int c)
{
    if(y+r+cv_oy<0 || y-r+cv_oy>=(int)cv_h || x+r<0 || x-r>=240) return;
    int dx=r, d=1-r;
    for(int dy=0;dy<=dx;dy++) {
        sa_tile(x-dx,y-dy,dx*2+1,1,c); sa_tile(x-dx,y+dy,dx*2+1,1,c);
        sa_tile(x-dy,y-dx,dy*2+1,1,c); sa_tile(x-dy,y+dx,dy*2+1,1,c);
        if(d<0) d+=2*dy+3;
        else { d+=2*(dy-dx)+5; --dx; }
    }
}
static void sa_spark(int x,int y,int n,int c)
{
    sa_tile(x-n,y,2*n+1,1,c);
    sa_tile(x,y-n-1,1,2*n+3,c);
    cv_pset(x,y,SG_BONE);
}

/* Shared by the scene, the shelf proofs and the liner notes. */
#include "signe_materials.h"
static void sa_text(int centre,int y,const char *s,int ink)
{
    br_widget_text(centre-br_widget_text_width(s)/2,y,s,sa.ink[ink]);
}

/* The highlighted place keeps 144 columns of the full-width scene.
 * A still sliver is taken from the middle of each other window. */
enum { SA_SLIVER=32, SA_WINDOW=240-3*SA_SLIVER };
static const uint8_t sa_window_from[]={67,67,54,17};
/* Draw RGB565 strips. */
#if (defined(FM1_DEVICE) && BR_PRODUCT_FM1) || defined(SIGNE_FAST_HOST)
#define SA_RETAINED 1
#include "signe_backdrop.h"
static int sa_edge_pixels;
#define DX_MASK_PIXELS sa_edge_pixels
#define DX_MASK (sa_backing+sa_plate_limit/2)
#endif
#define DX_RGB565 1
#include "../scenes/preview/paint.h"
static Dx sa_picture;
#include "signe_phrase.h"
#include "signe_motion.h"
#include "signe_shutter.h"
/* Read the last completed LCD pass without touching the music, display
 * or inputs. TIMER4 runs at 24 MHz. Sample the longest time between
 * opportunities to service keys as well as the full DMA pass. */
static struct {
    unsigned start,peak,last,strip,count;
    unsigned done,pixels,paint,bursts,gap,misses,full,period;
    unsigned draw_ticks,transmitted,windows,failed,primed;
} sa_timing;
#ifdef SA_RETAINED
/* Keep complete-scene spacing separate from the score and from
 * exact repeats. Neither a skipped transfer nor a score update is a
 * new scene on the LCD. Only the private audition reads these. */
static struct {
    uint32_t still,last,count,late,longest;
    uint32_t held,moving_max;
    uint16_t moving,tardy; /* Fewer than 3100 pictures per timed run. */
} sa_rooms,sa_room_report;
static unsigned sg_shelf_timing(void);
#else
#define sg_shelf_timing() 0u
#endif
static unsigned sg_display_read(unsigned index,uint8_t *out)
{
    if(index==60) {
        out[0]=sa.scene;
        out[1]=sg_cover?6:sa.browse?3:sa.page==SG_EDIT?7:sa.page>=SG_MIDI?sa.page+1:sa.page;
        out[2]=sg_instrument();
        out[3]=(sg.live?1:0)|(br_playing?2:0)|(sg_store.blocked?4:0)|(sg.performing<<3);
        return sa_timing.last;
    }
#if defined(SA_TRACE) && defined(FM1_DEVICE)
    if(index>=100) {
        static unsigned at;
        if(index==100) { at=0; sa_traced=0; return 0; }
        uint32_t v=at<sa_traced?sa_trace[at]:0;
        memcpy(out,&v,4);
        v=at+1<sa_traced?sa_trace[at+1]:0;
        at+=2;
        return v;
    }
#endif
    if(index>61) {
        unsigned word=0,result=0;
        switch(index) {
        case 62: word=sa_timing.done; result=sa_timing.period; break;
        case 63: word=sa_timing.pixels; result=sa_timing.paint; break;
        case 64: word=sa_timing.bursts|sg_shelf_timing(); result=sa_timing.misses; break;
        case 65: word=sa_timing.full; result=sa_timing.failed; break;
        case 66: word=sa_timing.gap;
#ifdef FM1_DEVICE
            result=fm1_lcd_timeouts;
#endif
            break;
#ifndef SA_TRACE /* The trace needs their room. */
        case 67: word=sa_picture.v[4];
#ifdef SA_RETAINED
            result=sa_word_mask;
#endif
            break;
#ifdef SA_RETAINED
        /* Three more pairs of words from the same 0x6f sample. */
        case 73: word=sa_room_report.still; result=sa_room_report.longest; break;
        case 74: word=sa_room_report.count; result=sa_room_report.late; break;
        case 75: word=sa_room_report.moving|((unsigned)sa_room_report.tardy<<16);
                 result=sa_room_report.moving_max; break;
#endif
        case 68: /* Four switches, applied routing and kit state. */
            for(unsigned i=0;i<4;i++) word|=(unsigned)sg_user.midi[i]<<(i*8);
            result=sg_tx | (sg_armed<<8) | (br_part[3].sound.level<<16) |
                   ((unsigned)br_part[3].sound.mute<<24);
            break;
        case 72: /* Distinguish a missing bank from a silent mix on USB. */
            word=sg_amb_here()?SG_AMB_ID:0;
            result=sg_amb.level | (sg_amb.air<<8) | (sg_amb.weight<<16) |
                   (sg_amb_run.active<<24) | ((sg_amb.phase==SG_AMB_COUNT)<<25) | (sg_amb_status()<<28);
#ifdef FM1_DEVICE
            /* An audition can have four active parts and silence at
             * the USB tap when the physical MASTER is at its stop. */
            if(!master_q12)result|=1u<<26;
#endif
            break;
        case 69: /* Mixer, playhead and the quarter under the playhead. */
            for(unsigned i=0;i<4;i++) word|=(unsigned)sg.mix[i]<<(i*8);
            result=br_step_pos[3]&63;
            result|=(br_part[3].step[result&60]&15)<<8 | (br_bpm<<16);
            break;
#if BR_MIDI_SEQ_OUT
        case 70: word=br_midi_out_schedule.write; result=br_midi_out_schedule.read; break;
        case 71:
            for(unsigned i=0;i<4;i++) word|=(unsigned)br_midi_out_schedule.sent[i]<<(i*8);
            result=sg_received[0] | (sg_received[1]<<8);
            break;
#endif
#endif
        }
        for(unsigned i=0;i<4;i++)out[i]=word>>(i*8);
        return result;
    }
    for(unsigned i=0;i<4;i++) out[i]=sa_timing.count>>(i*8);
    return sa_timing.strip;
}
static int sa_value(unsigned k)
{
    int v=*sg_control(sg.page,k);
    if(!sg.page && !k) v=((br_midi_clock_active?(int)br_midi_clock_bpm:sg.pressing?(int)br_bpm:v)-60)*127/160;
    return br_clip(v,0,127);
}
static void sa_palette(void)
{
    static const uint8_t accents[]={SI_GOLD,SI_FOG,SI_LIME,SI_PINK};
    /* Base inks for the instrument cabinet. */
    for(int i=0;i<18;i++) sa.ink[i]=sg_ink[i];
    sa.ink[SI_SIGN]=sa.ink[accents[sa.scene]];
    sa.ink[SI_LAMP]=sa.ink[SI_LIGHT];
    /* Warm and cold light. */
    sa.ink[SI_RED]=hd_mix(sg_ink[SI_RED],sg_ink[SI_ORANGE],sg.space[2]);
    sa.ink[SI_BLUE]=hd_mix(sg_ink[SI_BLUE],sg_ink[SI_LILAC],sg.space[1]/2);
    unsigned ambient=sa.scene==SG_PORTER?72:sg.dial.weight;
    sa.ink[SI_SLATE]=hd_mix(sg_ink[SI_SLATE],sg_ink[SI_TEAL],ambient/2);
    /* Each sleeve has a different shadow temperature and reflected light. */
    static const uint16_t shade[]={RGB(39,17,46),RGB(16,33,63),RGB(5,37,34),RGB(14,13,50)};
    static const uint16_t light[]={RGB(255,189,123),RGB(255,203,145),RGB(224,245,148),RGB(149,220,231)};
    for(int k=0;k<18;k++) {
        sa.ink[k+24]=hd_mix(sa.ink[k],shade[sa.scene],112);
        sa.ink[k+42]=hd_mix(sa.ink[k],light[sa.scene],80);
    }
    /* Plum in the street shadows, deep spruce in the mountains.
     * The last five inks put successive ridges into the mist. */
    static const uint16_t foliage[2][9]={
        {RGB(24,23,48),RGB(31,40,58),RGB(31,61,68),RGB(38,85,74),RGB(66,113,78),
         RGB(114,146,78),RGB(169,176,80),RGB(232,193,98),RGB(255,218,143)},
        {RGB(11,25,40),RGB(14,44,54),RGB(19,66,69),RGB(25,89,80),RGB(42,119,94),
         RGB(82,151,103),RGB(138,185,104),RGB(201,212,121),RGB(255,230,150)}
    };
    static const uint16_t mist[]={RGB(28,64,77),RGB(43,92,100),RGB(65,124,128),
                                  RGB(102,157,157),RGB(144,183,172)};
    memcpy(sa.ink+SI_LEAF,foliage[sa.scene==SG_WOODS],sizeof foliage[0]);
    memcpy(sa.ink+SI_MIST,mist,sizeof mist);
    /* Filter the light with the mix. Warm shadows on low-pass, cold
     * reflections on high-pass. Keep the guide in its original inks. */
    int filter=sg_filter();
    sa.ink[SI_JADE]=RGB(104,248,222);
    sa.ink[SI_AMBER]=RGB(255,192,75);
    /* The roll's notes have the colors of the tracks. The two that are
     * not being played step back. The cabinet's wood only takes a tint. */
    for(unsigned p=0;p<4;p++)
        sa.ink[SI_ROLL+p]=hd_mix(swap16(dx_ink(dx_lane[p])),sg_ink[SI_SLATE],
                                 p==sa.player?0:p==3?50:100);
    for(unsigned k=0;k<43;k+=k?18:24)
        sa.ink[SI_WOOD+k]=hd_mix(sa.ink[sp_stock[sa.scene]+k],
                                 hd_mix(swap16(dx_ink(dx_lane[sa.player])),SG_INK,k==24?170:k?40:110),100);
    if(!sg.guide && !sg_panel(sa.page) && (filter<63 || filter>64)) {
        int low=filter<63;
        /* Half-strength wash. Keep the open detent and full filter travel. */
        unsigned depth=((low?63-filter:filter-64)*3u+1u)>>2;
        uint16_t tint=low?RGB(144,53,28):RGB(50,145,189);
        for(unsigned k=1;k<SI_JADE;k++)
            sa.ink[k]=hd_mix(sa.ink[k],tint,depth);
    }
} /* sa_palette */

/* Remember the bounds only for a complete pass. sg_repaint invalidates
 * an interrupted one. The shelf's pick and travel belong to one picture. */
static struct {
    unsigned palette;
    uint8_t top,bottom,choice,travel;
    int8_t shape;
} sa_update;
/* Ease out. The last rows settle without a visible stop. */
static int sa_ease(unsigned travel)
{
    unsigned short_of=SG_RISE-travel;
    return travel?SA_POP-SA_POP*short_of*short_of*short_of/(SG_RISE*SG_RISE*SG_RISE):0;
}
/* Latch keys, peaks, the transport and all geometry before the first
 * DMA transfer. A long draw cannot split a stride across two poses. */
static void sa_frame(void)
{
    int meter=!sg.guide && sg.page==SG_MIX;
#ifdef SA_RETAINED
    if(sg_audition)meter=1;
#endif
    int fresh=!sg.partial || sa.scene!=sg_view() || sa.page!=sg.page || sa.browse!=sg.browse;
    unsigned now=fm1_ms;
    if(meter!=sa.meter) { sa.meter=meter; br_fx_meter_enable(meter); }
    sa.scene=sg_view();
    sa.page=sg.page;
    sa.browse=sg.browse;
#ifndef SA_RETAINED
    sa.rise=sa_ease(sa_update.travel);
#endif
    if(sa.page==SG_LFO) sa_rotor=br_playing?sg_rotor:0;
    sa.notes=((!br_playing && sg.song!=SG_KEPT) || sg.guide || sg.browse || sg.hidden)?0:
        sg.performing==SG_COUNTING?1:(sg.pressing || sg.hand || sg.ready)?2:0;
    sa.player=sg_lane();
    sa_palette();
    if(sg.taps || sg.flashes) sa.bloom=8;
    else if(sa.bloom) --sa.bloom;
    unsigned flash=sg.flashes;
    sg.flashes=sg.taps=0;
    sa.step=br_playing?sg.pos&15:0;
    sa.beat=br_playing?br_transport_phase:0;
    sa.names=sg.names && !sg.guide && !sg.browse && sa.page<=SG_FX;
    sa.mask=0;
    Dx *d=&sa_picture;
    memset(d,0,sizeof *d);
    if(fresh || !sg.cue) sa.focus=0;
    for(int p=0;p<4;p++) {
        unsigned turn=sg.motion[ENC_KNOB1+p];
        if(sa.turns[p]!=turn) sa.focus=p+1;
        sa.turns[p]=turn;
        unsigned step=br_part[p].step[br_step_pos[p]&63];
        int hit=br_playing && (p==3?(step&15):(step&BR_STEP_ON));
        if(br_part[p].sound.mute && (sg.live || sg.pressing)) sa.mask|=1u<<p;
        if(p==sg_lane() && (sg.hand || flash || !br_playing)) hit=sg.finger || flash;
        if((sa.mask&(1u<<p)) || (!sg.pressing && !sg.mix[p])) sa.win[p]=0;
        else if(hit) sa.win[p]=6;
        else if(sa.win[p]) --sa.win[p];
        sa.ink[SI_BASS+p]=sa.win[p]?sa.ink[SI_LIGHT]:sa.ink[SI_SLATE];
        if(meter) {
            unsigned peak=br_fx_meter_read(p);
            int db=0;
            while(peak>6) { peak=peak*3/4; ++db; }
            sa.needle[p]=(sa.needle[p]+br_clip(db,0,30)*2)/3;
        }
        if(sa.page!=SG_MIX) d->meter[p]=sa.win[p]*127/6;
        /* The waterline follows the ambience level. Knob 4 on HOME controls the note
         * envelope. */
        d->v[p]=!sa.page && p==3?sg.space[1]:sa_value(p);
    }
    d->mute=sa.mask;
    if(sa.page==SG_MIX)
        for(unsigned i=0;i<4;i++) d->meter[i]=sa.needle[i]*127/30;
    d->v[4]=sg.guide?64:sg_filter();
    unsigned dt=sa_clock(d,now-sa.last,(int)sa.focus-1);
    if(!sa.page) d->hit=sa.win[sg_lane()]*127/6;
    if(!sg.guide && !sg_panel(sa.page)) sa_visitors(d,sa.page,dt,fresh);
    sa.last=now;
}
static void sa_title(const char *title)
{
    int w=br_widget_text_width_scaled(title,2);
    sa_tile(6,7,w+17,23,SI);
    sa_tile(5,5,w+16,23,SI_PAPER);
    sa_tile(5,5,4,23,SI_RED);
    sa_tile(5,5,1,23,SI_ORANGE);
    sa_tile(9,27,w+12,1,SI_GOLD);
    sa_tile(w+18,5,3,2,SI_GOLD);
    sa_tile(w+20,7,1,2,SI_LIGHT);
    br_widget_text_2x(13,9,title,SG_INK);
    for(int i=0;i<4;i++)
        sa_tile(11+i*8,26,6,2,i==sa.scene?SI_RED:SI_SLATE);
    SA_TILES(0,0,
        179,5,56,23,SI,  180,5,54,1,SI_SLATE,  181,7,1,19,SI_SIGN,
        183,26,50,1,SI_SLATE,  232,7,1,3,SI_BLUE);
    sa_idea();
    sa_text(208,8,sg.pressing?"REC END":sg.cued?"LOOP":sg.guide?APP_NAME:sg_controls[SG_MIX][sg_lane()],sg.hand?SI_GOLD:SI_PAPER);
    for(int i=0;i<4;i++) {
        int h=1+sa.win[i]/2+sa.bloom/3;
        sa_tile(188+10*i,24-h,7,h,SI_BASS+i);
    }
}
/* The short line under the lit picture. Shape travels outwards from
 * the white dry mark in the middle. */
static void sa_meter(int x,int y,int position,int centred)
{
    int start=centred?32:0;
    int left=position<start;
    int ink=left?SI_JADE:SI_AMBER;
    sa_tile(x-34,y-2,69,5,SI);
    x-=32;
    sa_tile(x,y,65,1,SI_BLUE);
    sa_tile(x+(left?position:start),y,left?start-position:position-start,1,ink);
    if(centred)sa_tile(x+32,y-1,1,3,SI_PAPER);
    sa_tile(x+position-1,y-2,3,5,position==start?SI_PAPER:ink);
}
/* Trace the quarter under the active nameplate, the guide's count
 * lamps and the MIDI clock lamps, even without a score on screen. */
static void sa_beat(int x,int y)
{
    if(!sa_picture.playing)return;
    sa_tile(x,y,48,2,SI_SLATE);
    int at=sa.beat*45;
    sa_tile(x+(at>>7),y,3,2,SI_AMBER);
    sa_wash(x+(at>>7)+3,y,1,2,SI_PAPER,(at&127)*2);
}
static void sa_guide(void)
{
    static const char *const live[][2]={
        {"PRESETS","BASS / KEYS / LEAD"},{"ALGORITHM","INSTRUMENT"},
        {"SELECT","CHARACTER ON HOME"},{"FX SELECT","FILTER"},{"SEL SELECT","INSTRUMENT LEVEL"},
        {"HOME 1-4","BPM RHYTHM DRIFT FEELING"},{"FX 1-4","ECHO REVERB DRIVE AMBIANCE"},
        {"SEL 1-4","BASS KEYS LEAD KIT"},{"LFO","PULSE"},{"GLO","MIDI"},
        {"ENV","PLACES"},{"EDIT","SCALE / HOLD TO RESET"},
        {"WHITE KEYS","PLAY / ADD"},{"BLACK KEYS","MUTES / FX"},{"OCT - +","OCTAVE"},
        {"PLAY","START / STOP"},{"SAVE","LOCK / UNLOCK"},{"SEQ","ROLL / HOLD TO CLEAR"},
        {"ARP","UNDO LAST PLAY"},{"REC","FREEZE / LIVE"}
    };
    static const char *const loop[][2]={
        {"PLAY","STOP / RESTART COUNT"},{"REC","STOP / CUE AT REST"},{"ENV","PLACES"}
    };
    const char *const (*labels)[2]=sg.pressing?loop:live;
    unsigned rows=sg.pressing?sizeof loop/sizeof *loop:sizeof live/sizeof *live;
    sa_wash(10,8,226,230,SI,112);
    sa_tile(8,6,225,228,SI_GOLD);
    sa_grad(6,4,225,228,SI_PAPER,SI_LIGHT+42);
    SA_TILES(0,0,
        8,5,3,226,SI_RED, 77,22,1,202,SI_ORANGE, 6,4,225,1,SI_LIGHT,
        12,20,218,1,SI_RUST, 230,5,1,226,SI_GOLD);
    br_widget_text(17,9,"LINER NOTES",SG_INK);
    sa_beat(91,13);
    br_widget_text(148,9,"RELEASE HOME",sa.ink[SI_RUST]);
    for(unsigned i=0;i<rows;i++) {
        int y=25+i*(sg.pressing?28:10);
        if(!(i&1)) sa_tile(8,y+2,3,4,SI_BRICK);
        br_widget_text(16,y,labels[i][0],sa.ink[SI_RUST]);
        br_widget_text(81,y,labels[i][1],SG_INK);
    }
}

#include "../scenes/shelf/signe_shelves.h"
/* A knob's name on the same plate as NOW PLAYING, with its travel in
 * a strip underneath. Shape and filter grow from the dry mark. */
static void sa_feedback(void)
{
    if(!sg.cue) return;
    char text[96],digits[12];
    sa_case(sg.cue,text);
    if(sg.amount>=0) {
        br_number(digits,sg.amount);
        br_text_append(text,"  ",sizeof text);
        br_text_append(text,digits,sizeof text);
    }
    /* One baseline and one plate, including the three descent rows. */
    const uint8_t *font=sa_knob_font;
    int w=sa_measure(font,text);
    if(w>210) { font=sa_regular; w=sa_measure(font,text); }
    int half=(w+1)/2+12;
    if(half<66)half=66;
    sa_wash(122-half,7,2*half,sg.meter>=0?24:21,SI,117);
    sp_label(120,5,half,21,0);
    sa_print_letters(120-w/2,11+(font==sa_regular),text,sa.ink[SI_PAPER],font);
    if(sg.meter<0) return;
    int start=sg.amount==SG_CENTRED?56:0,at=sg.meter*7/4,left=at<start;
    sa_tile(62,26,116,5,SI);
    sa_tile(64,27,112,3,SI_PLUM);
    sa_tile(64+(left?at:start),27,left?start-at:at-start,3,left?SI_JADE:SI_AMBER);
    if(start) sa_tile(120,26,1,5,SI_PAPER);
}
/* The playing lane's shelf under its rail. Shift the strip so that the
 * shelf's own rows land wherever the rail has reached. Rows that are
 * still below the bottom edge belong to no strip. */
static void sa_print_shelf(int top,unsigned from,unsigned to)
{
    unsigned p=sa.player;
    if(top+cv_oy+SA_RAIL>0) {
        static const char playing[]="NOW PLAYING:";
        const char *lane=sg_controls[SG_MIX][p];
        int w=br_widget_text_width(playing),all=w+5+br_widget_text_width(lane);
        sp_rail(top,SI_WOOD);
        sp_label(120,top+2,all/2+12,15,0);
        br_widget_text(120-all/2,top+6,playing,sa.ink[SI_FOG]);
        br_widget_text(120-all/2+w+5,top+6,lane,sa.ink[SI_PAPER]);
    }
    if(top+cv_oy+SA_RAIL>=(int)cv_h) return;
    int keep=cv_oy,x=42+78*sa_update.choice;
    cv_oy+=top+SA_RAIL-80*(int)p;
    sa_shelf(p,from,to);
    sa_meter(x,p*80+62,32+sa_update.shape,1);
    cv_oy=keep;
}
#ifndef SA_RETAINED
static void sa_lane_shelf(unsigned y)
{
    if(sa.rise && 240-sa.rise<(int)y+40) sa_print_shelf(240-sa.rise,0,SG_TONES);
}
#endif
static int sa_title_visible(void)
{
    return sg.cue==sg_records[sg.dial.scene].name;
}
#include "signe_midi_face.h"
#include "signe_edit_face.h"
static int sa_begin_draw(void)
{
    if(sg.names && (int32_t)(fm1_ms-sg.names)>=0) { sg.names=0; sg.dirty=1; }
    unsigned lapse=fm1_ms-sa.last,travel=sg_shelf_travel();
    if(sg.shelf && !travel && fm1_ms-sg.shelf_touch>=SG_HOLD) sg.shelf=0;
#ifdef SA_RETAINED
    if(!sg.dirty && !br_playing && sg.guide) return 0;
    if(!sg.dirty && !br_playing && lapse<65u) return 0;
#else
    if(travel!=sa_update.travel) sg.dirty=1;
    if(!sg.dirty && lapse<(br_playing?53u:83u)) return 0;
#endif
    int reuse=sg.partial && sa.scene==sg_view() && sa.page==sg.page &&
        sa.browse==sg.browse && !sg.guide;
    unsigned palette=sg_filter() | ((unsigned)sg.dial.weight<<8) |
        ((unsigned)sg.space[1]<<16) | ((unsigned)sg.space[2]<<24);
    if(palette!=sa_update.palette) reuse=0;
    unsigned lane=sg_lane();
    sg.dirty=0;
    sa_update.travel=travel;
    sa_update.choice=sg_user.tone[sg_user.selected][lane];
    sa_update.shape=*sg_shape(sg_user.selected,lane);
    sa_frame();
    if(sa.page==SG_EDIT) sa_edit_keys();
    if(sa.page==SG_MIDI) {
        sa_midi_lamps(reuse);
        sa_picture.hit=br_playing;
        sa_picture.v[4]=br_midi_clock_enabled?(br_midi_clock_active?br_midi_clock_bpm:0):sg.tempo;
    }
    sa_update.palette=palette;
    sa_update.top=0;
    sa_update.bottom=240;
    if(sg.guide && sg.partial)sa_update.bottom=40;
    sg.partial=1;
    return 1;
}
static void sa_finish_strip(unsigned y,unsigned filter)
{
    if(sg.guide) sa_guide();
    else {
        if(y==200 && (sa.notes || sa.names)) sa_phrase(filter);
#ifndef SA_RETAINED
        sa_lane_shelf(y);
#endif
        if(!y) {
            if(sa_title_visible()) sa_title(sg_records[sa.scene].name);
            else sa_feedback();
        }
    }
}

/* ENV: four tall windows. The highlighted place keeps its own moving
 * scene at full size. The other three stand still, set back. Columns are
 * whole LCD tiles so that only a changed window travels over SPI. */
static Dx sa_still;
static unsigned sa_place_x(unsigned place)
{
    return place<sa.browse?SA_SLIVER*place:SA_WINDOW+SA_SLIVER*(place-1);
}
/* Close the strip up to one column of the picture and a dark seam.
 * Marks drawn afterwards use screen coordinates. */
static void sa_column(unsigned from,unsigned w,unsigned x)
{
    for(unsigned j=0;j<40;j++) {
        /* Both clips move left. The odd offsets in the street and
         * beach windows would force a byte at a time in memmove. */
        const uint16_t *src=cv_px+240*j+from;
        uint16_t *dst=cv_px+w*j;
        for(unsigned i=0;i<w-1;i++)dst[i]=src[i];
        dst[w-1]=swap16(SG_INK);
    }
    cv_w=w;
    cv_ox=x;
}
static void sa_here(int x,int y)
{
    sa_tile(x,y,11,11,SI);
    sa_spark(x+5,y+5,2,SI_JADE);
}
static void sa_sliver(unsigned place,unsigned y)
{
    unsigned from=sa_window_from[place]+55;
    int x=sa_place_x(place);
    memset(&sa_still,0,sizeof sa_still);
    for(unsigned k=0;k<5;k++) sa_still.v[k]=sa_picture.v[k];
    dx_x0=from; dx_x1=from+SA_SLIVER;
    dx_paint(place,DX_HOME,&sa_still,cv_px,y,40);
    dx_x0=0; dx_x1=240;
    sa_column(from,SA_SLIVER,x);
    sa_wash(x,y,SA_SLIVER-1,40,SI,115);
    if(place==sg.dial.scene) sa_here(x+10,186);
}
static void sa_place_window(unsigned y)
{
    (void)y;
    sa_column(sa_window_from[sa.scene],SA_WINDOW,sa_place_x(sa.scene));
}
static void sa_place_foot(void)
{
    char text[96];
    unsigned at=sa.browse-1u;
    sa_tile(0,200,240,40,SI);
    for(unsigned p=0;p<SG_SCENES;p++) {
        int on=p==at,x=sa_place_x(p),w=on?SA_WINDOW:SA_SLIVER;
        sa_tile(x,200,w-1,28,on?SI_AMBER:SI_PLUM);
        if(on) {
            sa_case(sg_records[p].name,text);
            sa_print_letters(x+5,202,text,sa.ink[SI],sa_scene_font);
            br_number(text,p==sg.dial.scene?sg.tempo:sg_user.place[p].tempo);
            br_text_append(text," BPM",sizeof text);
            br_widget_text(x+5,219,text,sa.ink[SI_BRICK]);
            if(p==sg.dial.scene) sa_here(x+w-17,208);
        } else {
            text[0]='1'+p; text[1]=0;
            sa_text(x+16,210,text,SI_BLUE);
        }
    }
    static const char go[]="ENV TO GO",here[]="YOU ARE HERE";
    br_widget_text(4,230,"KNOB 1 / SELECT",sa.ink[SI_BLUE]);
    if(at==sg.dial.scene) br_widget_text(236-br_widget_text_width(here),230,here,sa.ink[SI_SLATE]);
    else {
        int w=br_widget_text_width(go);
        sa_tile(232-w,229,w+8,10,SI_AMBER);
        br_widget_text(236-w,230,go,sa.ink[SI]);
    }
}
#ifdef SA_RETAINED
#include "signe_display.h"
#if defined(FM1_DEVICE) && BR_PRODUCT_FM1
void fm1_cpu1_worker_side(void *job)
{
    switch(*(const unsigned *)job) {
    case DX_JOB_GLOW: DX_CALL(dx_halo,job,1); break;
    case DX_JOB_COPY: DX_CALL(sa_crop_half,job,1); break;
    case DX_JOB_CARS: sa_cars_half(job,1); break;
    case DX_JOB_CELLS: DX_CALL(sa_cells_half,job,1); break;
    default: DX_CALL(sa_damage_half,job,1);
    }
}
#endif
#else
/* The browser has room for a second strip. Gather the four columns
 * there and hand back one ordinary 240-pixel strip. */
static void sa_place_strip(unsigned y)
{
    static uint16_t gathered[240*40];
    if(y==200) { sa_place_foot(); return; }
    for(unsigned p=0;p<SG_SCENES;p++) {
        if(p==sa.scene) {
            dx_paint(p,DX_HOME,&sa_picture,cv_px,y,40);
            sa_place_window(y);
        } else sa_sliver(p,y);
        for(unsigned j=0;j<40;j++) memcpy(gathered+240*j+cv_ox,cv_px+cv_w*j,cv_w*2);
        cv_w=240; cv_ox=0;
    }
    memcpy(cv_px,gathered,sizeof gathered);
}
static void sa_paint_strip(unsigned y)
{
    if(sa.browse) { sa_place_strip(y); return; }
    if(sa.page==SG_MIDI) { sa_midi_face(y); return; }
    if(sa.page==SG_EDIT) { sa_edit_face(y); return; }
    int page=sa.page==SG_MIX?DX_MIX:sa.page==SG_FX?DX_FX:DX_HOME;
    if(sa.page==SG_LFO) { sa_shutter_case(y); sa_shutter_live(y,1); }
    else dx_paint(sa.scene,page,&sa_picture,cv_px,y,40);
    sa_finish_strip(y,64);
}
static void sg_draw(void)
{
    if(sg.cue && (int32_t)(fm1_ms-sg.until)>=0) { sg.cue=0; sg.dirty=1; }
#if defined(FM1_DEVICE) && BR_PRODUCT_FM1
    static unsigned sent;
    if(lcd_busy && fm1_ms-sent<24 && !fm1_lcd_done()) return;
#endif
    if(!sg.strip) {
        if(!sa_begin_draw()) return;
        sg.strip=sa_update.top/40;
    }
    unsigned y=sg.strip*40;
#ifdef FM1_DEVICE
    unsigned began=fm1_ticks();
    if(y==sa_update.top) { sa_timing.start=began; sa_timing.peak=0; }
#endif
    cv_begin(240,40,SG_INK);
    cv_oy=-(int)y;
    if(y==200 && sa.notes) sa_timeline();
    sa_paint_strip(y);
    cv_oy=0;
    lcd_blit(0,y,240,40,cv_px);
#if defined(FM1_DEVICE) && BR_PRODUCT_FM1
    sent=fm1_ms;
    unsigned ended=fm1_ticks();
    if(ended-began>sa_timing.peak) sa_timing.peak=ended-began;
    if(y+40==sa_update.bottom) {
        sa_timing.last=ended-sa_timing.start;
        sa_timing.strip=sa_timing.peak;
        sa_timing.count++;
    }
#endif
    sg.strip=y+40==sa_update.bottom?0:sg.strip+1;
}
#endif
#undef SA_TILES
