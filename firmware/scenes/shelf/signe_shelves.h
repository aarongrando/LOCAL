/* SPDX-License-Identifier: GPL-3.0-only */
#include "../../gen/signe_instruments.inc"
_Static_assert(sizeof sa_offset/sizeof *sa_offset==SG_SCENES*3*SG_TONES,"One object for each tone");

/* Byte rANS with a single rolling row. The first 33 cumulative tables
 * describe which of the four neighbours predicts the ink. The last
 * one holds the palette indices when none of those predictions fit. */
static inline __attribute__((always_inline)) unsigned sa_symbol(unsigned *state,const uint8_t **src,unsigned context)
{
    const uint8_t *t=sa_cdf+context*5;
    unsigned v=*state,slot=v&255,lo=0,i=0;
    /* Inclusive right edges keep even the final slot in one byte. */
    while(slot>t[i])lo=t[i++]+1;
    v=(v>>8)*(t[i]+1-lo)+slot-lo;
    if(v<65536) v=(v<<8)|*(*src)++;
    *state=v;
    return i;
}

#include "miniatures.h"

/* Light shafts are cut by the top rail. Paint a row at a time so the
 * soft edges, small reflections and specks continue through each strip. */
static SP_PAINT void sp_light(int x,int y,int w,int slant,int c,int power)
{
    for(int j=0;j<43;j++) {
        if(!sa_visible(y+j,1)) continue;
        int a=x+j*slant/43,b=w+j/8;
        int p=power-j*power/69;
        sa_wash(a-4,y+j,b+8,1,c,p/4);
        sa_wash(a,y+j,b,1,c,p);
        sa_wash(a+1,y+j,2,1,c,p/2);
    }
}
static SP_PAINT void sp_motes(int x,int y,int width,int h,int count,int c)
{
    if(!sa_visible(y,h))return;
    for(int i=0;i<count;i++) {
        unsigned r=sg_roll(i+y*751+x*1787);
        int a=x+r%width,b=y+((r>>12)%h);
        if(sa_visible(b,1))hd_blend(a,b,sa.ink[c],36+(r>>25));
    }
}

/* The four open backs retain the same places as the large views. Low value
 * contrast here leaves the outlines and bright metal on the objects clear. */
static SP_PAINT void sp_window(int y,unsigned part)
{
    /* The light in the mist spills over the cabinet's top rail. */
    if(!sa_visible(y-16,79))return;
    if(sa.scene==SG_PORTER) {
        sa_grad(0,y,240,46,SI_RUST+24,SI_PLUM);
        for(int j=0;j<6;j++)for(int i=0;i<14;i++) {
            int x=19*i-9*(j&1),b=y+j*8;
            unsigned n=sg_roll(j*71+i+127*part);
            int colour=n%7<3?SI_RUST+24:n%7>4?SI_BRICK:SI_BRICK+24;
            sa_tile(x,b,18,7,colour);
            sa_wash(x+1,b,16,1,SI_ORANGE,42);
            sa_wash(x,b+6,18,2,SI,91);
            sa_wash(x+1+(n>>8)%5,b+2+(n>>16)%3,2+(n>>21)%9,1,SI,64);
        }
        /* Low afternoon light from the studio blinds. */
        for(int i=0;i<3;i++) {
            int x=8+i*78+part*7;
            sp_light(x-9,y,9,28,SI_ORANGE,95);
            sp_light(x+7,y,4,28,SI_GOLD,65);
            sp_motes(x+4,y+7,32,32,15,SI_GOLD);
        }
        /* The power lead hangs from a porcelain insulator. */
        for(int k=0;k<3;k++) {
            int x=43+78*k,w=(part+k)%3;
            int h=7+w*5;
            sp_arc(x+14,y-2,19,h,8,16,SI);
            sa_tile(x+28,y+6,4,5,SI);
            sa_tile(x+29,y+7,2,3,SI_SLATE);
            sa_tile(x+29,y+7,1,1,SI_FOG);
            sa_tile(x+27,y+10,5,1,SI_BLUE);
            sa_tile(x+27,y+9,3,1,SI_GOLD);
            sa_glow(x+27,y+10,7,9,SI_ORANGE,128);
        }
    } else if(sa.scene==SG_SURF) {
        sa_grad(0,y,240,15,SI_BLUE+24,SI_RED);
        sa_grad(0,y+15,240,11,SI_PINK,SI_ORANGE);
        int sun=part==1?172:part?95:63;
        sa_glow(sun,y+20,38,21,SI_GOLD,189);
        sa_disc(sun,y+23,9,SI_LIGHT);
        sa_disc(sun,y+23,7,SI_PAPER);
        sa_tile(0,y+25,240,1,SI_LIGHT);
        sa_grad(0,y+26,240,20,SI_MINT,SI_TEAL+24);
        for(int j=0;j<85;j++) {
            unsigned n=sg_roll(j+part*241);
            int x=n%240;
            if(j%3==0) sa_wash(x,y+10+(n>>12)%14,2+(n>>21)%20,1,SI_LIGHT,56);
            sa_tile(x,y+26+(n>>12)%19,2+(n>>22)%10,1,
                    sp_abs(x-sun)<12?SI_GOLD:j&1?SI_TEAL:SI_MINT);
        }
        for(int i=0;i<10;i++)sa_tile(sun-5+sa_wave(i*11),y+26+2*i,4+i/2,1,SI_LIGHT);
        /* Small breakers and a reflected strip interrupt the horizon. */
        for(int a=0;a<240;a+=12) {
            unsigned n=sg_roll(a+27*part);
            int b=y+28+n%12;
            sa_tile(a,b,2+(n>>10)%5,1,SI_FOG);
            sa_tile(a+3,b+2,4,1,SI_TEAL);
        }
        sa_wash(0,y,240,46,SI,66);
    } else if(sa.scene==SG_WOODS) {
        sa_grad(0,y,240,46,SI_MIST+1,SI_MIST+4);
        sa_glow(75+part*47,y+23,79,39,SI_LIGHT,98);
        for(int i=0;i<39;i++) {
            unsigned n=sg_roll(191*part+i);
            int x=(n>>4)%240,top=y+2+(n>>16)%21;
            int c=i<18?SI_MIST+1:i<30?SI_LEAF+2:SI_LEAF;
            sa_tile(x,top,1,y+46-top,c);
            for(int a=3;a+top<y+43;a+=3) {
                int w=1+a/6;
                sp_line(x-w,top+a+2,x,top+a-2,c);
                sp_line(x,top+a-1,x+w,top+a+3,c);
                sa_tile(x-w/2,top+a,w,2,c);
                sa_tile(x-(w>>1),top+a-1,1,1,c+1);
            }
        }
        for(int i=0;i<11;i++)sa_wash(i*23,y,1,44,SI_MIST+3,44);
        for(int i=0;i<3;i++) {
            int x=45+78*i+6*part;
            sp_light(x,y,9,-39,SI_LEAF+8,74);
            sp_light(x+16,y,3,-39,SI_LIGHT,72);
            sa_glow(x-10,y+9,16,18,SI_LEAF+7,104);
            sp_motes(x-36,y+6,42,34,18,SI_LEAF+7);
        }
        for(int i=0;i<17;i++) {
            unsigned n=sg_roll(i+part*371);
            int a=n%240,b=y+36+(n>>11)%7;
            sa_tile(a,b,3,1,SI_LEAF+3);
            sa_tile(a+1,b-1,1,2,SI_LEAF+5);
        }
    } else {
        sa_tile(0,y,240,46,SI);
        for(int j=0;j<6;j++)for(int i=0;i<19;i++) {
            int a=14*i-7*(j&1),b=y+8*j;
            unsigned n=sg_roll(i*41+j+part*211);
            sa_tile(a,b,13,7,n%5?SI_SLATE+24:SI_BLUE+24);
            sa_tile(a,b,13,1,SI_SLATE);
            sa_tile(a,b+1,1,6,SI_BLUE+24);
            if(n%4==0) sa_wash(a+1,b+1,6,1,SI_FOG,48);
        }
        SA_TILES(0,y,
            0,17,240,9,SI, 0,18,240,7,SI_RUST+24, 0,18,240,1,SI_RED,
            0,22,240,1,SI_RUST, 0,24,240,1,SI_ORANGE);
        for(int i=0;i<17;i++) sa_tile(i*14,y+18,1,7,SI_BRICK+24);
        for(int i=0;i<3;i++) {
            int x=9+78*i;
            /* An old glazed wall, lit by a train going through. */
            sa_wash(x,y+19,23,3,SI_ORANGE,59);
            sa_glow(x+8,y+20,19,10,SI_ORANGE,76);
            sa_glow(x+46,y+14,21,19,SI_MINT,74);
            sp_light(x+57,y,4,-17,SI_FOG,47);
            for(int k=0;k<3;k++) {
                int a=x+47+4*k;
                sa_tile(a,y+5,1,11,SI_TEAL);
                sa_tile(a,y+6+k,1,5,SI_MINT);
                sa_tile(a,y+6+k,1,2,SI_FOG);
            }
        }
    }
    sa_wash(0,y,240,46,SI,52);
    sa_wash(0,y,240,5,SI,130);
    sa_wash(0,y+5,240,5,SI,56);
}
/* The front rail is one piece of stock under the three pictures, and
 * again above them when the shelf comes up over another view. */
static SP_PAINT void sp_rail(int y,int wood)
{
    sa_tile(0,y,240,18,SI);
    sa_tile(0,y,240,1,wood+42);
    sa_grad(0,y+2,240,15,wood,wood+24);
    sa_scuff(0,y+2,240,15,61,12,SI_LIGHT);
}
static SP_PAINT void sp_joinery(int y,unsigned part,int wood)
{
    sa_tile(0,y,240,80,SI);
    sp_window(y+11,part);
    sa_grad(0,y+54,240,9,wood+24,wood);
    sa_tile(0,y+56,240,1,wood);
    for(int i=0;i<3;i++) {
        int x=78*i;
        sa_wash(x+7,y+56,65,1,SI_GOLD,54);
        sa_wash(x+6,y+57,68,2,SI,103);
        sa_wash(x+7,y+60,67,1,SI_LIGHT,43);
        sa_scuff(x+7,y+54,65,8,19,7,SI_GOLD);
    }
    sp_rail(y+62,wood);
    /* Continuous stock with a lip of reflected light facing the player. */
    sa_grad(0,y+1,240,8,wood,wood+24);
    sa_tile(0,y+1,240,1,wood+42);
    sa_tile(0,y+7,240,1,SI);
    sa_tile(0,y+8,240,1,wood);
    sa_tile(0,y+9,240,1,wood+24);
    for(int i=0;i<3;i++) {
        int x=78*i;
        sa_wash(x+6,y+1,12,1,SI_LIGHT,113);
        sa_wash(x+6,y+2,16,4,SI_GOLD,32);
        sa_wash(x+9,y+5,14,1,SI_LIGHT,58);
        sa_wash(x+58,y+3,17,2,SI,76);
        sa_wash(x+50,y+6,18,1,SI_GOLD,45);
    }
    if(sa.scene==SG_TRAIN) {
        for(int a=6;a<230;a+=6) {
            sa_tile(a,y+3,3,3,SI);
            sa_tile(a,y+5,3,1,SI_BLUE);
        }
    } else {
        for(int i=0;i<18;i++) {
            unsigned r=sg_roll(i*5+71*part);
            int a=r%235,b=2+(r>>7)%5;
            sa_wash(a,y+b,3+(r>>13)%29,1,SI,110);
        }
    }
    for(int i=0;i<4;i++) {
        int x=i==3?234:i*78;
        sa_tile(x,y+9,6,54,SI);
        sa_tile(x+1,y+10,4,51,wood+24);
        sa_tile(x+1,y+10,1,50,wood+42);
        sa_tile(x+2,y+10,2,48,wood);
        if(sa.scene==SG_SURF) {
            for(int t=0;t<2;t++)for(int k=0;k<4;k++) {
                int a=y+14+t*33+2*k;
                sp_line(x,a+1,x+5,a-1,SI_RUST);
                sp_line(x,a,x+5,a-2,SI_GOLD);
                sa_tile(x+1,a,1,1,SI_LIGHT);
            }
        } else if(sa.scene==SG_TRAIN) {
            for(int a=0;a<42;a+=6) {
                sa_tile(x+2,y+a+14,2,3,SI);
                sa_tile(x+2,y+a+17,2,1,SI_LILAC);
            }
        } else {
            sa_tile(x+3,y+18,1,21,wood+24);
            sa_tile(x+2,y+41,1,12,wood+24);
            sa_tile(x+1,y+11,4,3,SI_BRICK);
            sa_tile(x+1,y+11,4,1,SI_GOLD+24);
            sa_tile(x+2,y+11,1,1,SI_LIGHT);
        }
        sa_screw(x+2,y+4);
        sa_tile(x+1,y+59,4,3,wood+24);
        sa_tile(x+1,y+59,4,1,SI_GOLD+24);
        sa_tile(x+2,y+59,1,1,SI_LIGHT);
    }
}

static SP_PAINT void sp_bay(int x,int y,int on,int hit)
{
    static const uint8_t daylight[]={SI_GOLD,SI_FOG,SI_LEAF+7,SI_FOG};
    int tint=daylight[sa.scene];
    for(int d=-1;d<=1;d+=2) {
        sa_wash(x+d*33-2,y+11,5,43,SI,91);
        sa_wash(x+d*30-2,y+11,5,43,SI,39);
        sp_line(x+d*35,y+61,x+d*29,y+54,SI);
        sp_line(x+d*34,y+62,x+d*28,y+55,SI_SLATE);
    }
    /* A small hood and a lens set into the upper rail. */
    sa_tile(x-16,y+4,32,5,SI);
    sa_tile(x-14,y+4,28,1,SI_GOLD+24);
    sa_tile(x-14,y+5,28,2,SI_SLATE);
    sa_tile(x-13,y+6,26,1,SI);
    sa_tile(x-11,y+7,22,2,on?SI_LIGHT:SI_GOLD+24);
    sa_tile(x-10,y+8,20,1,on?SI_PAPER:SI_ORANGE+24);
    if(!on) {
        sa_glow(x-5,y+23,28,28,tint,44);
        return;
    }
    sa_glow(x,y+10,32,20,SI_GOLD,126);
    sa_glow(x,y+34,35,23,tint,155+hit*14);
    sa_glow(x,y+58,33,5,SI_GOLD,110+hit*20);
    for(int d=-1;d<=1;d+=2) {
        sa_tile(x+d*36,y+11,1,52,SI_PAPER);
        sa_tile(x+d*35,y+11,1,52,SI_SIGN);
        sa_wash(x+d*33-1,y+12,3,50,SI_SIGN,65+hit*12);
        sa_tile(x+d*34,y+12,1,4,SI_LIGHT);
        sa_tile(x+d*34,y+58,1,4,SI_LIGHT);
    }
    sa_tile(x-35,y+11,70,1,SI_PAPER);
    sa_tile(x-35,y+62,70,1,SI_PAPER);
    sa_tile(x-25,y+61,50,1,SI_SIGN);
}
static SP_PAINT void sp_label(int x,int y,int half,int height,int on)
{
    int bottom=y+height-2,mid=y+height/2-1;
    sa_tile(x-half,y,2*half,height,SI);
    sa_tile(x-half+1,y+1,2*half-2,height-2,on?SI_PAPER:SI_PLUM);
    sa_tile(x-half+1,y+1,2*half-2,1,on?SI_LIGHT:SI_GOLD+24);
    if(height==15)sa_tile(x-half+2,y+2,2*half-4,1,on?SI_PAPER:SI_SLATE+24);
    sa_tile(x-half+2,bottom,2*half-4,1,on?SI_SIGN:SI);
    sa_tile(x-30,y+1,19,1,on?SI_LIGHT:SI_GOLD);
    sa_tile(x-30,y+1,6,1,on?SI_PAPER:SI_LIGHT);
    sa_tile(x+15,y+1,13,1,on?SI_GOLD:SI_ORANGE+24);
    sa_tile(x-20,bottom,19,1,on?SI_GOLD:SI_BRICK);
    for(int d=-1;d<=1;d+=2) {
        int a=x+(d<0?2-half:half-6);
        sa_tile(a,y+2,5,height-4,on?SI_LIGHT:SI_BRICK+24);
        sa_tile(a+1,y+2,3,height-4,on?SI_GOLD:SI_GOLD+24);
        sa_tile(a+1,y+3,2,1,on?SI_PAPER:SI_ORANGE);
        sa_tile(a+1,mid,3,3,SI);
        sa_tile(a+1,mid,2,2,on?SI_BRICK:SI_RUST);
        sa_tile(a+1,mid,1,1,on?SI_GOLD:SI_LIGHT);
    }
}
static const uint8_t sp_stock[]={SI_RUST,SI_TEAL,SI_RUST,SI_BLUE};
/* A column takes long enough on the unit for the slide to need a step
 * of its own between the cabinet, the instrument and its fittings. */
#ifdef SA_RETAINED
static void sa_lift(void);
#define SP_STEP() sa_lift()
#else
#define SP_STEP() ((void)0)
#endif
/* Only the playing lane has a shelf on screen. Its lit bay follows the
 * pick latched for this picture, including across strip boundaries. */
static void sa_shelf(unsigned part,unsigned from,unsigned to)
{
    static const uint8_t foot[]={
        23,25,30,28,29,29,23,29,25, 24,21,21,30,28,28,18,25,28,
        16,25,30,28,27,24,21,23,26, 25,28,22,26,24,21,18,26,26
    };
    int y=part*80;
    sp_joinery(y,part,sp_stock[sa.scene]);
    for(unsigned i=from;i<to;i++) {
        unsigned id=(sa.scene*3+part)*SG_TONES+i;
        int x=42+i*78,on=sa_update.choice==i;
        /* Still, so a shelf at rest need not be printed again. */
        int hit=0,top=y+(on?12:14);
        SP_STEP();
        sp_bay(x,y,on,hit);
        sa_shadow(x+1,y+60,foot[id],2);
        sa_wash(x-foot[id]+4,y+60,2*foot[id]-8,1,SI,151);
        if(id==1 || id==10 || id==12)top-=hit/3;
        sp_mount(x-32,top,id);
        sp_model(x-32,top,id,hit);
        SP_STEP();
        sp_details(x-32,top,id,hit);
        if(!on)sa_wash(x-35,y+11,70,51,SI,18);
        sp_label(x,y+64,33,15,on);
        sa_text(x,y+68,sg_tones[sa.scene][part][i].bank.name,on?SI:SI_FOG);
        if(on && sg_tracks[part].locked) sa_padlock(x+23,y+52,SI_PINK);
    }
}
#undef SP_PAINT
