/* SPDX-License-Identifier: GPL-3.0-only */
/* Four selectors across the front of the desktop interface. The collars
 * follow signal direction. A bare socket is always off. */
static void sa_midi_lamps(int reuse)
{
    static uint8_t last[4],route[4],hold[4];
    for(unsigned i=0;i<4;i++) {
        unsigned v=sa_picture.v[i],count=0;
#if BR_MIDI_SEQ_OUT
        count=br_midi_out_schedule.sent[i];
#endif
        if(i>=2 && v==SG_IN) count=sg_received[i-2];
        if(!reuse || v!=route[i]) hold[i]=0;
        else if(last[i]!=count) hold[i]=i==SG_TRANSPORT?6:3;
        else if(hold[i]) --hold[i];
        last[i]=count;
        route[i]=v;
        sa_picture.meter[i]=hold[i];
    }
}
#include "../scenes/midi/scene.h"

static int sa_midi_connected(unsigned k)
{
    return sa_picture.v[k]!=(k<SG_CLOCK?0:SG_OFF);
}
static void sa_midi_deck(unsigned y)
{
    Dx *s=&sa_picture;
    dx_canvas=cv_px;
    dx_strip(s,y,40);
    unsigned connected=0;
    for(unsigned k=0;k<4;k++)connected|=sa_midi_connected(k)<<k;
    mg_plate(connected);
    sa_text(120,83,"MIDI",SI_LIGHT);
    for(unsigned k=0;k<4;k++){
        int x=36+56*k,v=s->v[k],in=k>=SG_CLOCK && v==SG_IN;
        int on=connected&(1u<<k);
        mg_din(39+54*k,113,on,in);
        mg_selector(x,v,sg_midi_max(k));
        sa_text(k==3?201:x,138,sg_controls[SG_MIDI][k],SI_LIGHT);
        if(y==200) {
            const char *label=sg_midi_name(k,v);
            if(on) dx_glow(x,210,25,12,in?0x14ffa4:0xff6b00,68);
            br_widget_text_2x(x-br_widget_text_width_scaled(label,2)/2,204,label,
                              on?(in?RGB(136,255,212):RGB(255,206,84)):RGB(170,177,171));
        }
    }
    sa_text(36,226,"CH 1-3",SI_PAPER);
    sa_text(92,226,"CH 4-7",SI_PAPER);
    sa_text(141,226,"IN",SI_JADE);
    sa_text(173,226,"OFF",SI_FOG);
    sa_text(207,226,"OUT",SI_AMBER);
}
static void sa_midi_tempo(unsigned bpm)
{
    char digits[12];
    br_number(digits,bpm);
    dx_glow(87,64,24,13,0xff4209,92);
    br_widget_text_2x(86-br_widget_text_width_scaled(digits,2)/2,57,digits,RGB(255,189,87));
}
static void sa_midi_live(unsigned y)
{
    Dx *s=&sa_picture;
    dx_canvas=cv_px;
    dx_strip(s,y,40);
    if(!y && sg.cue) {
        if(sa_title_visible()) sa_title(sg_records[sa.scene].name);
        else sa_feedback();
    }
    if(y==40){
        if(s->v[4]) {
            sa_midi_tempo(s->v[4]);
            sa_text(114,64,"BPM",SI_AMBER);
        } else {
            sa_text(90,55,"WAIT",SI_AMBER);
            sa_text(90,65,"CLOCK",SI_AMBER);
        }
        sa_text(147,55,s->hit?"PLAYING":sg_armed?"ARMED":s->v[3]==SG_IN?"WAIT START":"STOPPED",SI_JADE);
        for(int j=0;j<4;j++){
            int lit=s->hit && (sa.step>>2)==j;
            if(lit) dx_glow(129+12*j,70,8,6,0x5effac,137);
            dx_box(127+12*j,68,4,4,lit?MG_MINT:0x365449);
        }
        sa_beat(123,74);
    }
    if(y==120)for(int k=0;k<4;k++){
        int x=39+54*k,on=sa_midi_connected(k);
        int pulse=s->meter[k];
        uint32_t c=k>=SG_CLOCK && s->v[k]==SG_IN?MG_MINT:MG_FIRE;
        dx_disc(x,131,4,MP_NIGHT);
        dx_disc(x,130,3,MG_WORN);
        dx_disc(x,130,2,on?c:MG_PLUM);
        dx_px(x-1,129,MP_HONEY);
        if(on && pulse){
            dx_glow(x,130,12,10,c,pulse>=3?210:52+53*pulse);
            dx_disc(x,130,pulse==1?1:2,MP_WHITE);
        }
    }
}
static void sa_midi_face(unsigned y)
{
    sa_midi_deck(y);
    sa_midi_live(y);
}
