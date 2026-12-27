/* SPDX-License-Identifier: GPL-3.0-only */
/* LOCAL, GLO. Above the synchronization box, a corner of an electric
 * piano, a single in a worn sleeve, the window and the speaker. The
 * signal path begins behind the keys and ends in a five-pin socket. */
#include "../mixporter/marks.h"
enum {
    MG_PAINT=0x234343,MG_WORN=0xa87146,
    MG_BRASS=0xeead65,MG_IVORY=0xffdda1,
    MG_PLUM=0x382538,MG_CHROME=0xf4c196,MG_MINT=0x67ffca,MG_FIRE=0xff881f
};
static void mg_record(void)
{
    /* Jacket tipped against the monitor. The little gold horn follows
     * the same skew as the printing and the record inside. */
    static const ps_plane sleeve={133,32,15,-11};
    const ps_plane *p=&sleeve;
    ps_face(p,-2,2,65,40,PS_INK);
    ps_face(p,0,0,63,38,MG_WORN);
    ps_face(p,1,1,61,36,0x221424);
    ps_face(p,2,2,22,1,MP_COPPER);
    for(int j=0;j<3;j++)ps_face(p,42,4+2*j,16-3*j,1,j?MG_WORN:MG_CHROME);
    DX_PAINT(0,0,
        DX_OVAL(166,35,6,7,0x512a29),DX_OVAL(164,34,6,7,PS_INK),
        DX_QUAD(154,45,164,39,177,51,145,55,MG_PLUM),DX_LINE(159,30,166,28,MG_CHROME),
        DX_LINE(160,30,167,30,MG_WORN),DX_LINE(166,31,171,35,MG_WORN),
        DX_BOX(168,35,2,2,MG_CHROME),DX_LINE(166,38,170,37,MG_WORN),
        DX_LINE(170,38,181,38,MG_IVORY),DX_LINE(180,38,184,41,MG_BRASS),
        DX_LINE(184,41,181,49,MG_IVORY),DX_LINE(174,44,183,49,MG_BRASS),
        DX_LINE(165,42,175,46,MG_WORN),DX_BOX(182,41,1,1,MP_WHITE),
        DX_LINE(185,46,191,44,MG_CHROME),DX_LINE(185,46,184,50,MG_BRASS),
        DX_LINE(191,44,188,50,MG_WORN));
}
/* The shadow of a slatted shade falls across varnish, paper and enamel. */
static void mg_sun(int left,int row,int n,int width,int heat)
{
    for(int j=0;j<n;j++) {
        int x=left-11*j,y=row+j*7;
        if(!dx_clip(y,9))continue;
        for(int r=0;r<5;r++) for(int i=0;i<width;i++) {
            int v=y+(i>>4)+r,u=x+i-r*3/2;
            if((i>=16 && i<21) || !dx_clip(v,1)) continue;
            unsigned k=dx_rand(u+v*271);
            int intensity=heat+(int)(k>>26)-32;
            dx_wash(u,v,1,1,r==4?0xef5321:r==0?0xffdf73:0xff9a1d,intensity);
        }
    }
}
static void mg_desk(void)
{
    static const ps_plane board={35,6,-20,6};
    const ps_plane *p=&board;
    DX_PAINT(0,0,
        DX_GRAD(0,0,240,70,0x281523,0x9d4524));
    mp_dust(0,0,240,69,1750,0xff9d45,57);
    for(int i=0;i<50;i++) {
        unsigned k=dx_rand(i+98);
        int x=k%225,y=(k>>15)%61;
        dx_wash(x,y,6+(k>>27),1,k&512?0xffb266:MP_NIGHT,50);
    }
    /* The octave is seen across the keyboard's front rail. */
    ps_face(p,0,-38,108,47,MP_NIGHT);
    ps_face(p,0,6,108,1,MP_IRON);
    for(int i=0;i<11;i++) {
        int x=i*9+1;
        ps_face(p,x,-20,8,21,0x926057);
        ps_face(p,x,-20,8,18,0xdf9765);
        ps_face(p,x,-7,1,6,MP_GOLD);
        ps_face(p,x,-2,8,2,MG_IVORY);
        if(i%7!=2 && i%7!=6) {
            ps_face(p,x+6,-22,5,16,MP_NIGHT);
            ps_face(p,x+7,-22,3,13,MP_IRON);
        }
    }
    dx_box(141,0,69,23,MP_WINE);
    for(int j=-1;j<3;j++) {
        int y=j*9-6;
        DX_PAINT(0,y,
            DX_QUAD(142,0,211,5,211,10,142,5,MP_FLAME),DX_LINE(142,1,211,6,MP_HONEY),
            DX_LINE(142,3,211,8,MP_GOLD));
    }
    DX_PAINT(0,0,
        DX_BOX(173,0,3,23,MP_WINE),DX_BOX(141,0,3,24,MP_NIGHT),
        DX_GLOW(157,17,65,45,0xff891a,155));
    mp_speaker();
    mg_record();
    mg_sun(144,22,6,46,194);
    mp_dust(140,25,65,34,157,MP_GOLD,57);
    DX_PAINT(0,0,
        DX_GLOW(115,31,48,19,MP_FLAME,90),DX_GLOW(225,50,23,24,MP_FLAME,72));
}
/* Walnut cheeks flank the worn enamel. */
static void mg_enamel(void)
{
    DX_PAINT(0,0,
        DX_BOX(0,61,240,179,MP_NIGHT),DX_GRAD(0,63,240,175,0x234748,0x08242a),
        DX_BOX(0,63,240,1,0x9a8658),DX_BOX(0,64,240,2,0x426158),
        DX_BOX(0,237,240,1,0x4b4a39));
    for(int j=0;j<2;j++) {
        int x=j?230:0;
        DX_PAINT(x,0,
            DX_BOX(0,58,10,182,MP_NIGHT),DX_GRAD(1,59,8,180,0xa4341e,0x461526),
            DX_BOX(1,60,1,178,0xf5943e),DX_BOX(2,59,6,1,MP_HONEY),
            DX_BOX(4,60,1,178,0xac421e),DX_BOX(7,60,1,178,0x70261c));
        mp_dust(x+1,60,7,178,252,MP_GOLD,50);
        dx_glow(x+4,64,7,31,0xff841d,164);
        mp_screw(x==0?15:224,71);mp_screw(x==0?14:225,232);
    }
    /* Fine grain between the silk screen and the battered bevels. */
    /* The grains are seeded by strip so a switch needn't re-evaluate
     * thousands of flecks outside the current rows. */
    for(int y=65;y<235;y+=34)mp_dust(10+(y&3),y,216,34,640,0xfeb16d,10);
    mp_dust(10,63,218,4,165,MG_BRASS,113);
    mp_dust(10,234,218,4,142,MG_WORN,122);
    for(int i=0;i<2;i++)mp_dust(i?225:10,63,4,170,96,MG_BRASS,96);
    DX_PAINT(0,0,
        DX_BOX(16,87,208,1,0xd9ad6a),DX_BOX(104,86,32,3,MG_PAINT));
    for(int i=0;i<3;i++) {
        DX_PAINT(54*i,0,
            DX_BOX(61,137,1,10,MG_WORN),DX_BOX(61,137,1,2,MG_IVORY));
    }
    mg_sun(81,65,11,46,148);
    mg_sun(248,164,7,33,122);
    DX_PAINT(0,0,
        DX_GLOW(47,84,56,33,MP_FLAME,52),DX_GLOW(226,188,15,24,MP_FLAME,90));
}
/* Vines stay in front of the rear rail, clear of both plug grips. */
static void mg_trail(void)
{
    static const int16_t stem[]={7,-4,3,22,19,24,38,28,42,9,45,-1,58,-4};
    static const int16_t tail[]={9,1,49,16,17,50,13,54,20,72};
    ps_trace(stem,3,1,1,MP_NIGHT);ps_trace(stem,3,0,0,0xe6b943);
    ps_trace(tail,2,1,2,MP_NIGHT);ps_trace(tail,2,0,0,0xb98f29);
    static const int8_t vine[][6]={
        {2,-7,12,33,10,1},{35,-5,9,23,-6,1},{48,1,9,16,12,0},
        {16,11,9,20,11,1},{2,24,8,15,6,0},{34,18,7,17,8,0},
        {19,34,8,20,-12,1},{20,46,6,17,8,0},{18,61,5,17,-6,0},
        {24,-10,10,22,-6,0},{7,2,9,20,-9,0}};
    for(unsigned i=0;i<sizeof vine/sizeof vine[0];i++) {
        const int8_t *v=vine[i]; ps_leaf(v[0],v[1],v[2],v[3],v[4],v[5]);
    }
    dx_glow(24,41,17,26,MP_GOLD,79);
}
static void mg_lead(int k)
{
    /* Each strain relief has its own run. The two inner cables curve
     * around the clock, turning down to meet the backs of the plugs. */
    static const int16_t leads[][18]={
        {14,26,105,40,94,21,89,11,60,23,24,36,34,65,39,81,39,97},
        {87,12,153,19,101,35,33,52,48,69,55,84,76,83,93,83,93,97},
        {210,10,173,9,190,35,217,76,182,82,176,83,164,83,147,83,147,97},
        {247,35,214,37,222,54,232,74,216,76,203,78,202,84,201,89,201,97}
    };
    ps_lead(leads[k],4);
    ps_trace(leads[k]+12,1,-1,-1,0xffba63);
    ps_trace(leads[k]+4,1,-1,-1,0xbd6942);
}
static void mg_din(int x,int y,int on,int in)
{
    if(!dx_clip(y-29,47))return;
    DX_PAINT(x-12,y-10,
        DX_SHADE(14,14,15,12,MP_NIGHT,142),DX_OVAL(12,11,14,12,MP_NIGHT),
        DX_OVAL(12,10,13,12,0x6c463a),DX_OVAL(12,9,13,11,MG_CHROME),
        DX_OVAL(12,10,12,11,0x9e6352),DX_OVAL(12,10,11,10,MP_NIGHT),
        DX_OVAL(12,11,10,9,0x372735),DX_BOX(0,6,1,5,MP_WHITE),
        DX_BOX(4,0,4,1,MP_HONEY),DX_BOX(23,11,2,5,MG_IVORY),
        DX_BOX(8,21,7,1,MG_IVORY));
    mp_screw(x-17,y);mp_screw(x+17,y);
    if(!on) {
        DX_PAINT(x-2,y-10,
            DX_BOX(0,0,5,4,MP_NIGHT),DX_BOX(0,4,5,1,0x614139));
        for(int j=-2;j<=2;j++){
            int u=x+j*5-j*j*j/3,v=y+5-2*j*j;
            DX_PAINT(u-1,v-1,
                DX_DISC(1,2,1,MG_BRASS),DX_BOX(0,0,3,3,0x050213),DX_PX(2,2,MG_WORN));
        }
        return;
    }
    /* The insulating collar sits inside the socket. A rolled barrel and
     * copper braid lead up to the colour-coded flexible boot. */
    uint32_t tint=in?MG_MINT:MG_FIRE;
    DX_PAINT(x-9,y-13,
        DX_SHADE(12,6,12,17,MP_NIGHT,92),DX_OVAL(9,13,10,8,MP_NIGHT),
        DX_OVAL(9,10,9,7,0x774637),DX_BOX(0,0,19,13,MP_NIGHT));
    static const uint32_t chrome[10]={0x321a23,0x5f3430,0xa9684b,0xe49756,0xf6c080,
        0xfff1c3,0xc8865c,0x8c5142,0x683b34,0x452434};
    for(int i=-8;i<=8;i++){
        int r=i*i/18;
        uint32_t c=chrome[(i+11)%10];
        dx_box(x+i,y-18-r,1,23,c);
        for(int j=0;j<5;j++) if((i+j)&1)
            dx_px(x+i,y-10-r+j,dx_mix(c,j&1?MP_INK:MG_IVORY,170));
        dx_box(x+i,y-6-r,1,1,MP_NIGHT);
        dx_box(x+i,y-5-r,1,1,dx_mix(c,MP_WHITE,92));
    }
    DX_PAINT(x-4,y-29,
        DX_BOX(0,0,9,13,MP_NIGHT),DX_BOX(1,1,2,8,MP_IRON),DX_OVAL(4,14,8,4,MP_NIGHT));
    for(int j=0;j<4;j++){
        int a=y-26+4*j;
        dx_oval(x,a,6+(j>>1),3,MP_NIGHT);
        dx_oval(x,a+1,6+(j>>1),2,dx_mix(tint,MP_NIGHT,107));
        dx_box(x-5,a-1,10,3,tint);
        dx_box(x-4,a-1,2,3,MG_IVORY);
        dx_box(x+4,a+1,2,1,tint);
    }
    dx_glow(x,y-17,13,14,tint,68);
}
static void mg_glass(int x,int y,int w,int h)
{
    if(!dx_clip(y,h+2))return;
    mp_cut(x,y+1,w,h+1,0x89563c);
    mp_cut(x,y,w,h,MP_NIGHT);
    mp_cut(x+1,y+1,w-2,h-2,0x462831);
    mp_cut(x+2,y+2,w-4,h-4,0x150f1b);
    dx_box(x+6,y+1,w/3,1,MG_WORN);
    dx_box(x+w-17,y+h,11,1,MG_BRASS);
    for(int j=0;j<h-5;j++) {
        int u=x+11-j/2;
        DX_PAINT(u,y+j,
            DX_WASH(0,2,4,1,0xe7784b,47),DX_WASH(6,2,1,1,MG_BRASS,37));
        dx_wash(u+w-16,y+2+j,2,1,0xb88380,30);
    }
    dx_glow(x+w/2,y+h/2,w/2,11,0xcd2c0d,42);
}
/* A narrow brass flange catches the light below the rubber skirt.
 * The engraved pointer takes discrete positions over its arc. */
static void mg_selector(int x,int value,int n)
{
    int y=169;
    if(dx_clip(145,52)){
        DX_PAINT(x-6,y,
            DX_OVAL(6,12,18,15,MP_NIGHT),DX_OVAL(6,10,17,15,0x784125),
            DX_OVAL(6,9,17,15,MG_BRASS),DX_BOX(0,23,4,2,MP_HONEY));
        /* The face of the Porter pedal has a nine-unit skew. Offset
         * its arc so the centre detent here points straight up. */
        Dx dial={.focus=-1};
        dial.v[PS_FILTER]=12+92*value/n;
        ps_dial(&dial,PS_FILTER,x,y,16,0);
        DX_PAINT(x-10,y-8,
            DX_GLOW(0,0,11,10,0xff8031,65),DX_LINE(23,0,26,6,MG_WORN),
            DX_LINE(24,2,25,4,MG_IVORY));
    }
    mg_glass(x-26,199,53,23);
}
static void mg_plate(unsigned connected)
{
    if(dx_clip(0,63))mg_desk();
    mg_enamel();
    if(dx_clip(0,100)){
        for(int k=0;k<4;k++)if(connected&(1u<<k))mg_lead(k);
        mg_trail();
        mg_glass(58,51,124,27);
        mp_screw(64,64);mp_screw(176,64);
    }
}
#undef MP_D
#undef MP_D_BOX
#undef MP_D_OVAL
#undef MP_D_RING
#undef MP_D_LINE
#undef MP_DRAW
