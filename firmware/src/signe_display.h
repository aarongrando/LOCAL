/* SPDX-License-Identifier: GPL-3.0-only */
/* Local's display path. The LCD is persistent. Keep one working strip,
 * a compressed clean plate and an independent DMA area. Only differences
 * in the final composited image (including erasures) travel over SPI. */
#ifndef FM1_DEVICE
#include "signe_lcd.h"
#endif
enum { SA_TILE=8, SA_COLS=240/SA_TILE, SA_GROUPS=SA_ROWS/SA_TILE,
       SA_LAMPS=40*48, SA_TICKS=235200 };
static uint32_t sa_seen[240/SA_TILE][SA_COLS]
#ifdef FM1_DEVICE
    __attribute__((section(".pool"),aligned(4)))
#endif
    ;
static struct {
    unsigned rows[200/SA_TILE];
    uint32_t cost[4],bulbs;
    uint16_t origin;
    uint8_t x,y,w,groups,platform,stride;
    uint8_t valid,make,force,ready,failed,tint;
    uint8_t scene,page,values[5],mute,midi_cue;
    uint8_t dials,focus,resume,foreground,patches,paving,flight,scored;
    /* Places still owed to this strip, then to every strip of this
     * picture. Bit 4 is the highlighted window, painted last. */
    uint8_t slivers,todo,cursor,street,empty;
} sa_draw;
static unsigned sa_row_stride(void) { return sa_draw.stride?sa_draw.stride:sa_draw.w; }
#include "signe_platform.h"
#include "signe_cuts.h"
#include "signe_deck.h"
/* The queue owns its copy of every pixel. The next strip may be drawn
 * as soon as the last window has been published. Its first window must
 * wait until the previous picture has actually arrived on the LCD. */
static struct {
    unsigned start,peak,ticks,pixels,bursts,force,cost[4],room;
} sa_flight;
static void sa_trial_frame(unsigned now);

#ifdef FM1_DEVICE
#define SA_TIME() fm1_ticks()
#else
#define SA_TIME() (fm1_ms*24000u)
#endif
static int sa_waiting(void)
{
#ifdef FM1_DEVICE
    if(sa_pop!=sa_push) {
        if((int32_t)(fm1_ms-sa_ack)<24)return 1;
        /* The longest DMA is under 6 ms. Recover through the LCD's
         * bounded foreground path and repaint the affected picture. */
        ++fm1_lcd_timeouts;
        lcd_sync();
        sg_repaint();
    }
    if(lcd_busy)lcd_sync();
#else
    sa_lcd_tick();
#endif
    return sa_pop!=sa_push;
}

/* The pot needs at most 3514 pixels of edge storage per strip. The
 * remaining space holds opaque runs of wood. Build them in the same
 * scratch strip before restoring the plate, once per spoon angle. */
enum { SA_RIM=3600, SA_WOOD=3072 };
static struct {
    uint16_t offset[SA_BANDS+1];
    uint8_t angle,baking;
} sa_wood;
static void sa_spoon(Dx *p,unsigned band)
{
    uint16_t *base=sa_backing+SA_CAPACITY/2-SA_WOOD;
    if(!band)sa_wood.baking=sa_draw.make || sa_wood.angle!=p->v[4];
    unsigned start=sa_wood.offset[band];
    if(start>=SA_WOOD)return;
    if(sa_wood.baking) {
        dx_canvas=cv_px;
        dx_strip(p,band*SA_ROWS,SA_ROWS);
        memset(cv_px,0,SA_PIXELS*sizeof *cv_px);
        ds_spoon(p,1);
        unsigned at=start;
        for(unsigned i=0;i<SA_PIXELS;) {
            if(!cv_px[i]) { ++i; continue; }
            unsigned j=i++;
            while(i<SA_PIXELS && cv_px[i])++i;
            unsigned n=i-j;
            if(at+2+n>=SA_WOOD) {
                /* A future illustration may need more ink. In that
                 * case the remaining strips draw the outlines live. */
                for(unsigned k=band+1;k<=SA_BANDS;k++)sa_wood.offset[k]=SA_WOOD;
                sa_wood.angle=p->v[4];
                return;
            }
            base[at++]=n;
            base[at++]=j;
            memcpy(base+at,cv_px+j,n*2);
            at+=n;
        }
        base[at++]=0;
        sa_wood.offset[band+1]=at;
        if(band+1==SA_BANDS)sa_wood.angle=p->v[4];
    }
    if(sa_wood.offset[band+1]<SA_WOOD)ds_carved=base+start;
}
/* Hold the exact lighting of each static foreground behind the
 * score. Recreate it from the original exposure on a filter turn,
 * including the needles in the studio and the leaves at our feet.
 * Never cache the playhead or a note in this strip. */
#define sa_foot sa_still /* The places have no score. */
/* Only the first twelve rows of the street have moving reflections.
 * Cache the dimmed pavement below them, then reapply the wash to the
 * moving rows after painting the traffic. */
enum { SA_REFLECTION=HP_ROAD_END-200 };
static __attribute__((noinline)) unsigned sa_store_foot(Dx *p,int page,int street)
{
    static unsigned shade;
    unsigned key=sa.notes==2 && !sg.guide?p->v[4]+1:0;
    if(sg.cue && key!=shade)key=0;
    if(sa_draw.make)sa_foot=*p;
    if(!sa_draw.make && (!shade || shade==key)) {
        sa_restore_band(5,cv_px);
        if(shade==key)return key;
    } else if(sa.page==SG_LFO)sa_shutter_case(200);
    else {
        sa_foot.pass=street?DX_PLATE:DX_ALL;
        dx_layers(sa.scene,page,&sa_foot,cv_px,200,SA_ROWS);
    }
    if(key)sa_shade_rows(key-1,street?SA_REFLECTION:0,SA_ROWS);
    shade=key;
    /* A new encoded length also moves the beginning of the cuts. */
    memset(sa_cut,0,sizeof sa_cut);
    if(!sa_draw.failed && !sa_store_band(5,cv_px)) {
        sa_draw.failed=1;
        ++sa_timing.failed;
    }
    return key;
}
/* The LCD retains the sockets, switches and legends until a route
 * changes. Only the top edge (temporary hints), clock and lamps ever
 * need their paint back. Those three strips fit without compression. */
static void sa_midi_band(unsigned y)
{
    _Static_assert(3*SA_PIXELS*sizeof(uint16_t)<=SA_CAPACITY,"MIDI backing");
    unsigned start=SA_TIME();
    int live=y==0 || y==40 || y==120;
    if(sa_draw.make)sa_midi_deck(y);
    if(live) {
        uint16_t *clean=sa_backing+SA_PIXELS*(y==120?2:y/SA_ROWS);
        if(sa_draw.make) {
            memcpy(clean,cv_px,SA_PIXELS*sizeof *clean);
            sa_plate_offset[SA_BANDS]=3*SA_PIXELS*sizeof *clean;
        } else if(y || sg.cue || sa_draw.midi_cue) {
            memcpy(cv_px,clean,SA_PIXELS*sizeof *clean);
        } else live=0;
    }
    unsigned now=SA_TIME();
    sa_draw.cost[0]+=now-start;
    if(!live) {
        if(!sa_draw.make)sa_draw.groups=0;
        return;
    }
    if(!y)sa_draw.midi_cue=!!sg.cue;
    sa_midi_live(y);
    sa_draw.cost[1]+=SA_TIME()-now;
}
/* Keep clean copies of the two animated strips. The chord label shares
 * the second strip with the inlay. Only knob turns affect the readout. */
static void sa_edit_band(unsigned y)
{
    int make=(sa_draw.make && (sa_draw.force || y>=40)) ||
             (sa_draw.dials && y>=40 && y<200);
    if(make)sa_edit_deck(y);
    if(y>40) {
        if(!make)sa_draw.groups=0;
        return;
    }
    uint16_t *clean=sa_backing+y*240;
    if(make) {
        if(y)memcpy(clean,cv_px,SA_PIXELS*2);
        sa_plate_offset[SA_BANDS]=SA_PIXELS*4;
    } else memcpy(cv_px,clean,SA_PIXELS*2);
    sa_edit_live(y);
}
/* A place stands still in its sliver for as long as ENV is open. Paint
 * it once and keep it behind the plate of the moving window, which needs
 * less room than a whole picture. A sliver that does not fit is painted
 * again, as before. */
enum { SA_HEARTH=24*24, SA_COTTAGE=SA_HEARTH+40*64, SA_SLIVERS=14*1024,
       SA_SHEET=SA_CAPACITY/2-SA_HEARTH-SA_SLIVERS };
static struct { uint16_t at[SG_SCENES*SA_STRIPS],end,tempo; uint8_t here; } sa_sheet;
static void sa_kept_sliver(unsigned place,unsigned y)
{
    uint16_t *at=sa_sheet.at+place*SA_STRIPS+y/SA_ROWS;
    if(*at) {
        sa_unpack(sa_backing+*at,cv_px,SA_SLIVER);
        cv_w=SA_SLIVER;
        cv_ox=sa_place_x(place);
        return;
    }
    sa_sliver(place,y);
    uint16_t *end=sa_pack(sa_backing+sa_sheet.end,sa_backing+SA_SHEET+SA_SLIVERS,cv_px,SA_SLIVER);
    if(!end)return;
    *at=sa_sheet.end;
    sa_sheet.end=end-sa_backing;
}
/* The ENV window only shows columns 17..159 of UNDERCITY. The
 * carriage covers the gap between the ceiling and the paving, and
 * the pulsing lamp lies entirely outside the crop. Keep the two
 * exposed corners when first painting each horizontal strip. */
enum { SA_ROOF=100, SA_FLOOR=148, SA_PAVING=SA_WINDOW/2,
       SA_CORNERS=SA_WINDOW*SA_ROOF+(200-SA_FLOOR)*SA_PAVING,
       SA_ENV_X=240-SA_WINDOW, SA_ENV_COLS=SA_WINDOW/SA_TILE,
       SA_ENV_KEYS=SA_ENV_COLS*(200/SA_TILE) };
/* At the far edge of the crop the train still covers rows 100..147.
 * Store the second set of tile keys between the paving and the slivers. */
_Static_assert(SA_CORNERS+2*SA_ENV_KEYS<=SA_SHEET,"Keep the ENV slivers");
_Static_assert(SA_CORNERS%2==0,"Align the ENV tile keys");
static void sa_keep_corners(unsigned y)
{
    for(unsigned j=0;j<SA_ROWS;j++) {
        unsigned row=y+j;
        if(row<SA_ROOF)memcpy(sa_backing+SA_WINDOW*row,cv_px+SA_WINDOW*j,2*SA_WINDOW);
        else if(row>=SA_FLOOR)
            memcpy(sa_backing+SA_CORNERS-(200-row)*SA_PAVING,
                   cv_px+SA_WINDOW*j+SA_PAVING,2*SA_PAVING);
    }
    sa_plate_offset[SA_STRIPS]=2*SA_CORNERS;
}
/* The nearest columns are the tallest. Send a short leading
 * strip so the LCD can start while the next windows are drawn. */
static const uint8_t sa_train_edge[SA_STRIPS+1]={0,16,48,88,120,SA_WINDOW};
/* Paint each passenger column once, instead of drawing the same
 * carriage up to five times and discarding all but forty rows. */
static void sa_train_window(unsigned b)
{
    unsigned first=sa_train_edge[b],w=sa_train_edge[b+1]-first;
    sa_draw.x=sa_place_x(sa.scene)+first;
    sa_draw.w=w;
    /* Both edges converge towards the right. The first column covers
     * the greatest height of this strip. Round out to complete LCD
     * tiles. The first picture and any new tint repaint the full crop. */
    HtSlice near=ht_column_at(sa_window_from[SG_TRAIN]+first);
    unsigned begin=ht_y(near,0)/SA_TILE*SA_TILE;
    unsigned end=(ht_y(near,267)+SA_TILE-1)/SA_TILE*SA_TILE;
    if(end>200)end=200;
    sa_draw.y=begin;
    sa_draw.groups=(end-begin)/SA_TILE;
    Dx *p=&sa_picture;
    unsigned filter=p->v[4],weight=(dx_filter_depth(filter)+4)>>3;
    if(weight)sa_draw.tint=weight|(filter<63?8:0);
    int doors,travel=ht_motion(p,&doors);
    for(unsigned k=0;k<w;k++) {
        unsigned x=first+k;
        if(x==SA_WINDOW-1) {
            for(unsigned y=begin;y<end;y++)cv_px[(y-begin)*w+k]=swap16(SG_INK);
            continue;
        }
        HtSlice slice=ht_column_at(sa_window_from[SG_TRAIN]+x);
        unsigned top=ht_y(slice,0),bottom=ht_y(slice,267);
        if(bottom>200)bottom=200;
        ht_slice(p,slice,travel,doors);
        unsigned y=begin;
        for(;y<top;y++)cv_px[(y-begin)*w+k]=sa_backing[SA_WINDOW*y+x];
        for(;y<bottom;y++)cv_px[(y-begin)*w+k]=dx_scratch.train[y];
        for(;y<end;y++)cv_px[(y-begin)*w+k]=sa_backing[SA_CORNERS-(200-y)*SA_PAVING+x-SA_PAVING];
    }
}
/* The clean tiles under the Hudson chimney, sill and hearth, then
 * both rows of Porter lamps. A longer plate takes precedence. */
static const struct { uint8_t x,from,w,h; uint16_t back; } sa_patch[]={
    {120,0,40,40,SA_COTTAGE}, {40,32,40,8,SA_HEARTH+40*24},
    {40,0,40,16,SA_HEARTH+40*16}, {128,0,24,24,SA_HEARTH},
    {0,32,40,8,SA_LAMPS}, {0,0,40,40,40*40}
};
/* The intervals in which the sparrow can leave these tiles on the
 * way out and back. The host checks the entire flight against them. */
static int sa_crossing(unsigned b,unsigned t)
{
    static const uint16_t path[4][4]={
        {466,600,909,910}, {423,502,898,995}, {420,423,958,998}, {0,0,0,0}
    };
    const uint16_t *at=path[b];
    return (t>=at[0] && t<at[1]) || (t>=at[2] && t<at[3]);
}
static void sa_open_band(unsigned y)
{
    uint16_t *pixels=cv_px;
    sa_draw.origin=sa_draw.stride=0;
    sa_draw.x=0;
    sa_draw.y=y;
    sa_draw.w=240;
    sa_draw.groups=SA_GROUPS;
    sa_draw.tint=0;
    unsigned b=y/SA_ROWS;
    if(sa.browse) {
        /* The LCD keeps each sliver. Send one narrow window per place,
         * then the moving scene. The legend has no scenery under it. */
        if(y==200) {
            unsigned tempo=sa.scene==sg.dial.scene?sg.tempo:sg_user.place[sa.scene].tempo;
            sa_draw.slivers=0;
            if(sa_draw.force || sa_deck.owed || sa_draw.dials || tempo!=sa_sheet.tempo)
                sa_place_foot();
            else sa_draw.groups=0;
            sa_sheet.tempo=tempo;
            return;
        }
        if(sa_draw.slivers&15u) {
            unsigned place=__builtin_ctz(sa_draw.slivers);
            sa_draw.slivers&=sa_draw.slivers-1u;
            sa_kept_sliver(place,y);
            sa_draw.x=cv_ox; sa_draw.w=cv_w;
            return;
        }
        sa_draw.slivers=0;
        if(sa.scene==SG_TRAIN && !sa_draw.make) {
            unsigned started=SA_TIME();
            sa_train_window(b);
            sa_draw.cost[1]+=SA_TIME()-started;
            return;
        }
        dx_x0=sa_window_from[sa.scene];
        dx_x1=dx_x0+SA_WINDOW;
        /* Keep the crop in the full strip. An odd first column needs
         * one spare pixel so sa_tile_key sees aligned pairs. The train
         * keeps a packed copy for its vertical carriage painter. */
        _Static_assert(CV_STORAGE>SA_PIXELS,"ENV needs one spare pixel");
        if(sa.scene!=SG_TRAIN)pixels+=dx_x0&1;
        if(sa_draw.make)memset(pixels,0,SA_PIXELS*2);
    }
    if(sa.page==SG_MIDI) {sa_midi_band(y);return;}
    if(sa.page==SG_EDIT) {sa_edit_band(y);return;}
    /* HOME is held to read the guide. Keep the room still for the
     * duration of the hold, including the passing carriage. */
    if(sg.guide) {
        if(sa_draw.force) {
            dx_paint(sa.scene,DX_HOME,&sa_picture,cv_px,y,SA_ROWS);
            if(!y)memcpy(sa_backing,cv_px,SA_PIXELS*2);
        } else memcpy(cv_px,sa_backing,SA_PIXELS*2);
        sa_guide();
        return;
    }
    /* Only the sparrow and four lamps can change the upper facade.
     * The bird continues below the sky on its return. Repaint the
     * whole strip once when it leaves, including its old position. */
    int porter=sa.page==SG_HOME && sa.scene==SG_PORTER;
    unsigned wing=sa_picture.t&2047;
    int flying=porter && ((wing>=608 && wing<800) || (wing>=1024 && wing<1248));
    int lamps=porter && (b==1 || b==2);
    if(lamps && b==1) {
        unsigned lit=0;
        for(int i=0;i<4;i++)lit=(lit<<8)|sa_picture.meter[i];
        int clear=!flying && !(wing>=1248 && wing<1600);
        sa_draw.street=0;
        if(clear && !sa_draw.make && !sa_draw.dials && sa_draw.bulbs!=~0u) {
            /* ENV's window begins beyond the lamps. */
            if(sa.browse || sa_draw.bulbs==lit)sa_draw.street=2;
            else if(sa_plate_limit==SA_CAPACITY-2*SA_LAMPS)sa_draw.street=1;
        }
        sa_draw.bulbs=clear?lit:~0u;
    }
    int quiet=0;
    if(porter && b==4) {
        int empty=sa_picture.playing && !sa_picture.road;
        quiet=empty && sa_draw.empty;
        sa_draw.empty=empty;
    }
    if(!sa_draw.make && !sa_draw.dials) {
        int wheel=sa.page==SG_LFO;
        if((lamps && sa_draw.street==2) || quiet ||
           (y==160 && (wheel || (sa.page==SG_HOME && sa.scene==SG_WOODS))) ||
           (!y && !sg.cue && !sa_draw.midi_cue &&
            (wheel || (porter && !flying) || (sa.page==SG_HOME && sa.scene==SG_SURF)))) {
            dx_x0=0; dx_x1=240;
            sa_draw.groups=0;
            return;
        }
        /* The rotor ends at row 137. The controls begin below
         * the last moving tile except when lit by a turn. */
        if(wheel && y==120 && !sa.focus)sa_draw.groups=3;
    }
    int caption=!y && (sg.cue || sa_draw.midi_cue);
    if(!y)sa_draw.midi_cue=sg.cue || flying;
    int page=sa.page==SG_MIX?DX_MIX:sa.page==SG_FX?DX_FX:DX_HOME;
    Dx *p=&sa_picture;
    unsigned then=SA_TIME();
    int vertical=sa_draw.platform && !sa_draw.make;
    int shaded=0;
    int street=b==5 && porter && !sa_draw.foreground;
    /* Only traffic, the beach fire, the glass pendants and the
     * train can move under the score. The shutter has its own case. */
    int fixed=b==5 && (sa.page==SG_HOME?sa.scene==SG_WOODS:
                       sa.page!=SG_MIX || sa.scene!=SG_WOODS);
    /* A still foreground needs only the four beat markers during the
     * count. Remember 0 for bare scenery, 1..4 for the lit beat and
     * 5 for a moving score. A shelf can owe us the entire lower edge. */
    if(fixed || (b==5 && sa_draw.platform)) {
        unsigned mark=sa.notes==1?1+((sg.pos>>2)&3):sa.notes?5:0;
        int held=mark<5 && sa_draw.scored==mark;
        sa_draw.scored=mark;
        if(held && !sa_deck.owed && !sa_draw.make && !sa_draw.dials) {
            if(fixed) {
                sa_draw.groups=0;
                return;
            }
            /* Only columns 0..88 of the train reach row 200. */
            sa_draw.w=SA_TRAIN_FOOT;
            sa_draw.stride=240;
        }
    }
    ds_carved=0;
    if(sa.scene==SG_SURF && sa.page==SG_FX) {
        sa_spoon(p,b);
        if(!b)sa_prepare_food(p);
        ds_prepared=1;
    }
    /* The camp's outline lives above the plate. Keep that mask
     * intact when its dithered sand leaves room for a raw strip. */
    uint16_t *exposure=sa_backing+sa_plate_limit/2-SA_PIXELS;
    int woods=sa.page==SG_HOME && sa.scene==SG_WOODS && !sa.browse && b<4;
    int crop=lamps && sa_draw.street==1;
    if(woods) {
        /* Clear the old silhouette even when the clock jumps ahead. */
        unsigned bit=1u<<b;
        int crossing=sa_crossing(b,p->t&1023);
        crop=sa_draw.patches && !sa_draw.make && !sa_draw.dials &&
             !crossing && !(sa_draw.flight&bit) && !caption;
        sa_draw.flight=(sa_draw.flight&~bit)|(crossing?bit:0);
    }
    unsigned part=lamps?b+3:b;
    unsigned x=sa_patch[part].x,from=sa_patch[part].from,w=sa_patch[part].w,n=sa_patch[part].h;
    uint16_t *wall=sa_backing+SA_CAPACITY/2-sa_patch[part].back;
    uint16_t *tile=cv_px+from*240+x;
    if(crop) {
        for(unsigned j=0;j<n;j++)memcpy(tile+240*j,wall+j*w,w*2);
    } else if(b==5 && sa_draw.foreground) {
        if(sa_draw.foreground==2)memcpy(cv_px,exposure,2*SA_PIXELS);
        else sa_restore_words(SA_BANDS,cv_px);
        shaded=1;
    } else if(fixed || street) {
        shaded=sa_store_foot(p,page,street);
    } else if(sa_draw.make) {
        p->pass=DX_PLATE;
        if(sa.page==SG_LFO)sa_shutter_case(y);
        else dx_paint(sa.scene,page,p,pixels,y,SA_ROWS);
        if(!(sa.browse && sa.scene==SG_TRAIN) && !sa_draw.failed &&
           !(sa_draw.platform?sa_store_platform(b):sa_store_band(b,pixels))) {
            sa_draw.failed=1;
            ++sa_timing.failed;
        }
    } else if(!vertical) {
        sa_restore_band(b,pixels);
    }
    if((woods || lamps) && sa_draw.make && !sa.browse &&
       sa_plate_offset[b+1]<=(unsigned)(wall-sa_backing)*2) {
        for(unsigned j=0;j<n;j++)memcpy(wall+j*w,tile+240*j,w*2);
    }
    /* A filter turn can shorten the encoded strip. The old lamp or
     * cottage tiles are valid only if the full plate preserved them. */
    if(b==5) {
        unsigned space=porter?SA_LAMPS:SA_COTTAGE;
        if(sa_plate_offset[SA_BANDS]>SA_CAPACITY-2*space)sa_draw.patches=0;
        else if(sa_draw.make)sa_draw.patches=1;
    }
    unsigned now=SA_TIME();
    sa_draw.cost[0]+=now-then;
    p->pass=DX_ACTION;
    if(vertical) {
        sa_platform_band(p,b);
        y=sa_draw.y;
    } else if(sa.page==SG_LFO)sa_shutter_live(y,sa_draw.groups==SA_GROUPS);
    else if((!shaded || street) && !fixed) {
        dx_layers(sa.scene,page,p,pixels,y,SA_ROWS);
        if(shaded)sa_shade_rows(p->v[4],0,SA_REFLECTION);
        if(crop) {
            sa_draw.origin=tile-cv_px;
            sa_draw.stride=240;
            sa_draw.x=x; sa_draw.y=y+from; sa_draw.w=w; sa_draw.groups=n/SA_TILE;
        }
        /* Coals, pendants and cars share one exposure. Borrow only
         * unused backing bytes, before drawing any live notes. */
        if(b==5 && sa_draw.resume) {
            if(!shaded)sa_under_notes(p->v[4]);
            if(sa_plate_offset[SA_BANDS]+2*SA_PIXELS<=sa_word_limit) {
                memcpy(exposure,cv_px,2*SA_PIXELS);
                sa_draw.foreground=2;
            } else sa_draw.foreground=sa_store_words(SA_BANDS,cv_px);
            shaded=1;
        }
    }
    /* A filter is constant over a picture. Check the original ink
     * before applying it. Only pixels going to the wire need a blend.
     * Feedback and the guide go over the wash. The ribbon can combine
     * its two shades with the wash in its component tables instead. */
    unsigned filter=p->v[4],ribbon=64;
    /* The filter is a dependency of the platform plate. Keep the
     * shaded paving under both bars, before drawing the first note. */
    if(sa_draw.platform && b==5 && sa.notes==2) {
        if(!sa_draw.paving) {
            sa_under_notes(filter);
            memcpy(sa_backing+SA_PIXELS,cv_px,2*SA_PIXELS);
            sa_draw.paving=1;
        }
        shaded=1;
    }
    if(sg.guide || (sg.cue && !y) || (y==200 && sa.notes==1)) {
        /* A strip that came from the plate has not aimed the canvas. */
        dx_canvas=pixels;
        dx_strip(p,y,SA_ROWS);
        dx_wash(0,y,240,SA_ROWS,dx_filter_ink(filter),dx_filter_depth(filter));
    } else {
        if(y==200 && sa.notes==2)ribbon=shaded?SA_SHADED:filter;
        else {
            unsigned weight=(dx_filter_depth(filter)+4)>>3;
            if(weight)sa_draw.tint=weight|(filter<63?8:0);
        }
    }
    p->pass=DX_ALL;
    ds_carved=0;
    ds_prepared=0;
    then=SA_TIME();
    sa_draw.cost[1]+=then-now;
    if(y==200 && sa.notes) sa_timeline();
    if(sa.browse) {
        dx_x0=0; dx_x1=240;
        if(sa.scene==SG_TRAIN) {
            sa_place_window(y);
            sa_keep_corners(y);
            sa_draw.x=cv_ox; sa_draw.w=cv_w;
        } else {
            sa_draw.x=sa_place_x(sa.scene);
            sa_draw.w=SA_WINDOW;
            sa_draw.stride=240;
            sa_draw.origin=sa_window_from[sa.scene]+(pixels-cv_px);
            for(unsigned j=0;j<SA_ROWS;j++)
                cv_px[j*240+sa_draw.origin+SA_WINDOW-1]=swap16(SG_INK);
        }
    } else sa_finish_strip(y,ribbon);
    sa_draw.cost[2]+=SA_TIME()-then;
}

/* Eight adjacent pixels fit four aligned words. Mix the high and low
 * halves every round, including on the last row. */
static inline __attribute__((always_inline)) unsigned sa_hash(unsigned h,unsigned v)
{
    h=(h^v)*0x9e3779b1u;
#ifdef FM1_DEVICE
    /* Keep one product for both halves. Without the register barrier
     * the size pass duplicates the multiply and outlines 21600 calls
     * per screen instead of selecting the native rotate. */
    h=fm1_keep_product(h);
#endif
    return (h<<7)|(h>>25);
}
static unsigned sa_tile_key(const uint16_t *p,unsigned stride)
{
    typedef uint32_t pair __attribute__((may_alias));
    const pair *q=(const pair *)(const void *)p;
    unsigned h=0x811c9dc5u;
    for(unsigned j=0;j<8;j++) {
        h=sa_hash(h,q[0]); h=sa_hash(h,q[1]);
        h=sa_hash(h,q[2]); h=sa_hash(h,q[3]);
        if(j<7) q+=stride/2;
    }
    return h;
}

static int sa_carriage(void)
{
    /* The last place opens to the right of three still slivers. */
    return sa_draw.y<SA_PLATFORM_BOTTOM &&
           ((sa_draw.platform && sa_draw.y>=SA_PLATFORM_TOP) ||
            (sa.browse==SG_TRAIN+1 && sa_draw.x>=SA_ENV_X));
}
/* A passing door often moves just one edge of a tile. Hash both
 * four-pixel halves in the same pass. The wide initial picture uses
 * one bit per whole tile but primes the same keys as the narrow pass. */
static unsigned sa_car_damage(unsigned *prev,const uint16_t *p,unsigned stride,unsigned row)
{
    typedef uint32_t pair __attribute__((may_alias));
    unsigned mask=0,ink=0x85ebca6bu*sa_draw.tint;
    sa_rail_key *other;
    if(sa.browse) {
        other=(sa_rail_key *)(void *)(sa_backing+SA_CORNERS);
        other+=row*SA_ENV_COLS+(sa_draw.x-SA_ENV_X)/SA_TILE;
    } else other=sa_rail_keys()+(row-SA_PLATFORM_TOP/SA_TILE)*SA_COLS+sa_draw.x/SA_TILE;
    for(unsigned k=0;k<sa_draw.w/SA_TILE;k++) {
        const pair *q=(const pair *)(const void *)(p+k*SA_TILE);
        unsigned a=0x811c9dc5u,b=a;
        for(unsigned j=0;j<8;j++) {
            a=sa_hash(a,q[0]); b=sa_hash(b,q[2]);
            a=sa_hash(a,q[1]); b=sa_hash(b,q[3]);
            if(j<7)q+=stride/2;
        }
        a^=ink; b^=ink;
        unsigned change=(a!=prev[k]) | ((b!=other[k])<<1);
        prev[k]=a;
        other[k]=b;
        if(sa_draw.make)mask|=(unsigned)(sa_draw.force || change)<<k;
        else mask|=change<<(2*k);
    }
    return mask;
}
/* Keep the two queue passes out of the foreground MIDI and button
 * loop. Both operate on a finished strip and reuse the same stack. */
static __attribute__((noinline)) void sa_damage(void)
{
    unsigned dirty=0;
    unsigned stride=sa_row_stride();
    for(unsigned j=0;j<sa_draw.groups;j++) {
        unsigned *prev=sa_seen[sa_draw.y/SA_TILE+j]+sa_draw.x/SA_TILE;
        unsigned mask=0;
        const uint16_t *p=cv_px+sa_draw.origin+j*SA_TILE*stride;
        if(sa_carriage())mask=sa_car_damage(prev,p,stride,sa_draw.y/SA_TILE+j);
        else for(unsigned k=0;k<sa_draw.w/SA_TILE;k++) {
            unsigned key=sa_tile_key(p+k*SA_TILE,stride)^(0x85ebca6bu*sa_draw.tint);
            if(sa_draw.force || key!=prev[k]) mask|=1u<<k;
            prev[k]=key;
        }
        /* The top of the shelf stands on the last three rows of tiles
         * while it is up. They are owed the room's picture afterwards. */
        if(sa_draw.y+j*SA_TILE>=SA_DECK) {
            if(sa_deck.up)mask=0;
            else if(sa_deck.owed)mask=(1u<<(sa_draw.w/SA_TILE))-1;
        }
        sa_draw.rows[j]=mask;
        dirty|=mask;
    }
    if(!sa_deck.up && sa_draw.y+sa_draw.groups*SA_TILE==240)sa_deck.owed=0;
    sa_draw.ready=!!dirty;
}

/* Pack the changed spans into the queue as long as there is room. */
static __attribute__((noinline)) int sa_send(void)
{
    unsigned j=0;
    while(!sa_draw.rows[j]) ++j;
    unsigned first=__builtin_ctz(sa_draw.rows[j]);
    unsigned width=__builtin_ctz(~(sa_draw.rows[j]>>first));
    unsigned mask=((1u<<width)-1)<<first;
    unsigned last=j+1,unit=sa_carriage() && !sa_draw.make?SA_TILE/2:SA_TILE;
    while(last<sa_draw.groups && (sa_draw.rows[last]&mask)==mask &&
          (last+1-j)*width*unit*SA_TILE<=SA_WIRE/2) ++last;
    unsigned x=first*unit,w=width*unit,h=(last-j)*SA_TILE;
    sa_window *slot=sa_reserve(w*h);
    if(!slot)return 0;
    for(unsigned k=j;k<last;k++) sa_draw.rows[k]&=~mask;
    uint16_t *dst=sa_wire+slot->start;
    unsigned stride=sa_row_stride();
    const uint16_t *src=cv_px+sa_draw.origin+j*stride*SA_TILE+x;
    if(sa_draw.tint) {
        unsigned weight=sa_draw.tint&7;
        uint16_t ink=dx_ink(dx_filter_ink((sa_draw.tint&8)?0:127));
        unsigned base=dx_spread(ink)*weight+DX_ROUND_565;
        for(unsigned r=0;r<h;r++) {
            for(unsigned i=0;i<w;i++)
                *dst++=dx_pack(dx_spread(src[i])*(32-weight)+base);
            if(r+1<h)src+=stride;
        }
    } else if(w==stride) memcpy(dst,src,w*h*2);
    else for(unsigned r=0;r<h;r++) memcpy(dst+w*r,src+stride*r,w*2);
    unsigned top=sa_draw.y+j*SA_TILE;
    x+=sa_draw.x;
    slot->axis[0]=(x<<8)|((x+w-1)<<24);
    slot->axis[1]=(top<<8)|((top+h-1)<<24);
    RING_PUBLISH();
    ++sa_push;
    sa_timing.transmitted+=w*h;
    ++sa_timing.windows;
    unsigned pending=0;
    for(unsigned k=j;k<sa_draw.groups;k++)pending|=sa_draw.rows[k];
    sa_draw.ready=!!pending;
    return 1;
}

static void sa_depart(void)
{
    if(sa_draw.make && !sa_draw.failed)sa_draw.valid=1;
    sg.strip=0;
    if(!sa_timing.transmitted)return;
    sa_flight.start=sa_timing.start;
    sa_flight.peak=sa_timing.peak;
    sa_flight.ticks=sa_timing.draw_ticks;
    sa_flight.pixels=sa_timing.transmitted;
    sa_flight.bursts=sa_timing.windows;
    sa_flight.force=sa_draw.force;
    sa_flight.room=!sa_draw.resume;
    memcpy(sa_flight.cost,sa_draw.cost,sizeof sa_flight.cost);
}
static void sa_complete(void)
{
    /* Only count a changed picture after the final DMA acknowledged.
     * Idle shelves and a second pass over identical art do not count. */
    RING_PUBLISH();
    if(sa_acked!=sa_push) {
        /* A synchronous LCD takeover revoked outstanding work. */
        sg_repaint();
    } else {
        unsigned now=sa_landed;
        unsigned gap=now-sa_timing.done;
        if(sa_flight.force) {
            ++sa_timing.full;
            sa_timing.gap=0;
        } else if(sa_timing.primed) {
            if(gap>sa_timing.gap)sa_timing.gap=gap;
            if(gap>400000u)++sa_timing.misses;
        }
        sa_timing.primed=!sa_flight.force;
        sa_timing.period=gap;
        sa_timing.done=now;
        sa_timing.pixels=sa_flight.pixels;
        sa_timing.paint=sa_flight.ticks;
        sa_timing.bursts=sa_flight.bursts;
        sa_timing.last=now-sa_flight.start;
        sa_timing.strip=sa_flight.peak;
        ++sa_timing.count;
        if(sg_audition)sa_trial_frame(now);
    }
    sa_flight.pixels=0;
}

static int sa_begin_picture(void)
{
    unsigned now=SA_TIME();
    if(sg.partial && now-sa_timing.start<SA_TICKS)return 0;
    int stale=!sg.partial;
    int force=stale || sa.scene!=sg_view() || sa.page!=sg.page || sa.browse!=sg.browse;
    /* Keep the world on a single exposure while the score follows
     * the player. A page change cancels the unfinished exposure. */
    if(sa_draw.resume && !force && br_playing && !sg.guide && sa_current()) {
        sg.strip=sa_draw.resume;
        sa_draw.resume=0;
        goto begin;
    }
    sa_draw.resume=0;
    if(!sa_begin_draw())return 0;
    sa_draw.foreground=0;
    Dx *p=&sa_picture;
    /* Bits 0..3 are the four scene dials, 4 is the filter geometry,
     * 5 is mute. A moving needle or lamp never invalidates the room. */
    static const uint8_t fixed[4][3]={
        {0x0f,0,0},{0x0a,0x24,0x04},{0x0f,0,0x1e},{0x1d,0x20,0x12}
    };
    unsigned dependencies=sa.page==SG_LFO?0:sa.page==SG_MIDI?0x0f:sa.page==SG_EDIT?3:fixed[sa.scene][sa.page];
    sa_draw.dials=sa_draw.focus!=sa.focus;
    int refresh=0;
    sa_draw.focus=sa.focus;
    int make=force || !sa_draw.valid || sa_draw.scene!=sa.scene || sa_draw.page!=sa.page;
    for(unsigned k=0;k<5;k++) {
        if(sa_draw.values[k]!=p->v[k]) {
            sa_draw.dials=1;
            if(k)refresh=1; /* Keep thumbnails still through tempo drift. */
        }
        if((dependencies&(1u<<k)) && sa_draw.values[k]!=p->v[k])make=1;
        sa_draw.values[k]=p->v[k];
    }
    if((dependencies&32) && sa_draw.mute!=p->mute)make=1;
    sa_draw.mute=p->mute;
    sa_draw.scene=sa.scene;
    sa_draw.page=sa.page;
    sa_draw.force=force;
    int platform=sa.scene==SG_TRAIN && sa.page==SG_HOME && !sg.guide && !sa.browse;
    sa_draw.make=make || platform!=sa_draw.platform;
    /* Only a sliver between the old and the new highlight has moved. */
    sa_draw.todo=0;
    if(sa.browse) {
        /* A return to ENV can be faster than the first drawing of
         * another page. Drop thumbnails with stale dials or tint. */
        if(refresh || !sa_draw.cursor || sa_sheet.here!=sg.dial.scene) {
            stale=1;
            memset(sa_sheet.at,0,sizeof sa_sheet.at);
            sa_sheet.end=SA_SHEET;
            sa_sheet.here=sg.dial.scene;
        }
        unsigned at=sa.browse-1u,was=stale?at:sa_draw.cursor-1u;
        unsigned lo=was<at?was:at,hi=was<at?at:was;
        if(stale) { lo=0; hi=SG_SCENES-1; }
        sa_draw.todo=16;
        for(unsigned k=lo;k<=hi;k++) if(k!=at) sa_draw.todo|=1u<<k;
    }
    sa_draw.cursor=sa.browse;
    sa_draw.slivers=sa_draw.todo;
    sa_draw.platform=platform;
    int mask=(sa.scene==SG_SURF && (sa.page==SG_FX || sa.page==SG_MIX)) ||
        (sa.scene==SG_WOODS && sa.page==SG_FX);
    sa_edge_pixels=mask?6000:0;
    if(sa.scene==SG_SURF && sa.page==SG_HOME)sa_edge_pixels=HDSEA_MASK;
    sa_plate_limit=SA_CAPACITY-2*sa_edge_pixels;
    if(sa.scene==SG_SURF && sa.page==SG_FX) {
        sa_edge_pixels=SA_RIM;
        sa_plate_limit=SA_CAPACITY-2*(SA_RIM+SA_WOOD);
    }
    if(sa.browse)sa_plate_limit-=2*(SA_CAPACITY/2-SA_SHEET);
    /* The six encoded bands have first claim on this memory. Use
     * the lamp tiles only if the whole plate left room for them. */
    else if(!sa_draw.make && sa.page==SG_HOME && sa.scene==SG_PORTER &&
            sa_draw.patches)
        sa_plate_limit-=2*SA_LAMPS;
    sa_word_limit=sa_draw.failed?0:sa_plate_limit;
    if(sa_word_limit && sa.scene==SG_WOODS)
        sa_word_limit-=sa.page==SG_HOME && !sa.browse?2*SA_COTTAGE:2048;
    if(sa_word_limit && sa.scene==SG_SURF && sa.page==SG_FX)sa_word_limit-=7600;
    if(sa_draw.make)sa_word_mask=0;
    sa_draw.ready=sa_draw.failed=0;
    if(make)sa_draw.valid=0;
    sg.strip=1+sa_update.top/SA_ROWS;
begin:
    sa_deck.turn=1;
    sa_timing.start=now;
    memset(sa_draw.cost,0,sizeof sa_draw.cost);
    sa_timing.peak=sa_timing.transmitted=sa_timing.draw_ticks=sa_timing.windows=0;
    return 1;
}

#include "signe_cover.h"
static void sg_draw(void)
{
    if(sg.cue && (int32_t)(fm1_ms-sg.until)>=0) { sg.cue=0; sg.dirty=1; }
    if(sa_cover())return;
    sa_lift();
    int busy=sa_waiting();
    if(sa_flight.pixels && !busy)sa_complete();
    if(!sa_deck_send())return;
    if(!sg.strip && ((busy && !sg.partial) || !sa_begin_picture()))return;
    unsigned y=(sg.strip-1)*SA_ROWS;
    if(y==sa_update.bottom) {
        if(!sa_flight.pixels)sa_depart();
        return;
    }
    /* On ENV the names answer a turn before the scenery does. */
    if(sa.browse)y=y==0?200:y-SA_ROWS;
    if(!sa_draw.ready) {
        if(sa_deck_work())return;
        unsigned now=SA_TIME();
        cv_w=240; cv_h=SA_ROWS; cv_background=SG_INK;
        cv_ox=0; cv_oy=-(int)y;
        sa_open_band(y);
        cv_w=240; cv_ox=0;
        cv_oy=0;
        unsigned mark=SA_TIME();
        sa_damage();
        sa_draw.cost[3]+=SA_TIME()-mark;
        unsigned dt=SA_TIME()-now;
        sa_timing.draw_ticks+=dt;
        if(dt>sa_timing.peak)sa_timing.peak=dt;
    }
    if(sa_flight.pixels && sa_draw.ready) {
        if(sa_waiting())return;
        sa_complete();
        if(!sg.strip)return;
    }
    while(sa_draw.ready && sa_send()){}
    if(!sa_draw.ready && !sa_draw.slivers) {
        ++sg.strip;
        sa_draw.slivers=sa_draw.todo;
        /* Do not let an expensive room starve a note or a release.
         * Reserve time for the score and last transfer. Resume at the
         * next untouched strip. Never split a plate build, a page
         * transition or the score itself. */
        /* Leave a score update between the open water, the shore
         * and the fire. All three use the same sampled tide. */
        if(sg.strip<=5 && sa.notes==2 && sa.page<SG_MIDI && !sa_draw.make &&
           (sa.scene==SG_SURF && sa.page==SG_HOME ? sg.strip>=3 :
            SA_TIME()-sa_timing.start>=(sa.page==SG_HOME?170400u:187200u))) {
            sa_draw.resume=sg.strip;
            sg.strip=6;
        }
    }
}
