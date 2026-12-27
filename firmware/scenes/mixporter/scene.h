/* SPDX-License-Identifier: GPL-3.0-only */
/* PORTER ST — four moving-coil meters in the afternoon sun.
 * The escutcheons sit upright. The four fader tracks on the sloping
 * deck splay out gently toward the musician. */
enum {
    MP_NIGHT=0x100d19, MP_INK=0x1d1220, MP_WINE=0x371e29,
    MP_BARK=0x56282b, MP_IRON=0x393039, MP_COPPER=0x9a5033,
    MP_BRASS=0xe18b4a, MP_FLAME=0xff831c, MP_CORAL=0xd03222,
    MP_GOLD=0xffbd64, MP_HONEY=0xffdf88, MP_BONE=0xffebc0, MP_WHITE=0xfffedc
};
/* Fixed engravings, hardware and reflections are small stamps relative
 * to a moving origin. Always paint into the current strip. */
#include "marks.h"
static void mp_screw(int x,int y)
{
    if(!dx_clip(y-2,5))return;
    MP_DRAW(x,y,
        MP_D(BOX,-2,-1,5,3,MP_NIGHT), MP_D(BOX,-1,-2,3,5,MP_NIGHT),
        MP_D(BOX,-1,-1,3,3,0x975646), MP_D(BOX,-1,-1,2,1,MP_HONEY),
        MP_D(LINE,1,-1,-1,1,MP_INK),MP_D(BOX,1,1,1,1,0xd0734b));
}
/* A round corner cut into the bakelite frame, with 1px steps. */
static void mp_cut(int x,int y,int w,int h,uint32_t c)
{
    dx_box(x+3,y,w-6,h,c);
    for(int i=0;i<3;i++) {
        int r=i?3-i:4;
        dx_box(x+i,y+r,1,h-2*r,c);
        dx_box(x+w-1-i,y+r,1,h-2*r,c);
    }
}
static void mp_dust(int x,int y,int w,int h,int n,uint32_t c,int strength)
{
    if(!dx_clip(y,h))return;
    for(int i=0;i<n;i++){
        unsigned k=dx_rand(w*29+x*71+i);
        int r=y+(k>>14)%h;
        if(dx_clip(r,1)) dx_wash(x+k%w,r,1+(int)((k>>10)&1),1,
                k&0x1000?MP_NIGHT:c,strength+(int)(k>>27));
    }
}
static int mp_arc(int u){return 81+(u*u+24)/49;}
static void mp_meter(const Dx *s,int x,int i,int live)
{
    if(!dx_clip(66,50))return;
    int mute=(s->mute>>i)&1,signal=mute?0:s->meter[i],focus=s->focus==i;
    if(!live) {
    /* Corners screwed into a common steel bridge. Top lip catches sky.
     * Each paper dial has a rolled lower edge and a lamp just out of sight. */
    MP_DRAW(x,68,
        MP_D(BOX,-28,0,56,45,MP_NIGHT), MP_D(BOX,-27,0,54,44,0x795043),
        MP_D(BOX,-27,1,54,42,0x341e24), MP_D(BOX,-27,2,1,40,0x573139),
        MP_D(BOX,-24,43,45,1,0x93503a),MP_D(BOX,-24,0,16,1,0xb58265));
    mp_cut(x-26,70,52,41,MP_NIGHT);
    mp_cut(x-25,71,50,39,0x754121);
    mp_cut(x-24,72,48,37,0xc46823);
    mp_cut(x-23,73,46,35,0xfa8e26);
    dx_grad(x-21,74,42,33,0xce651a,0xffbe31);
    dx_glow(x,93,26,20,0xffbd40,177);
    dx_glow(x+1,99,22,14,0xffe65e,147);
    dx_glow(x,103,8,6,0xfffd9b,199);
    mp_dust(x-21,75,42,29,98,MP_HONEY,4);
    MP_DRAW(x,104,
        MP_D(BOX,-22,0,44,1,0xf99919),MP_D(BOX,-20,1,40,1,0xffd456),
        MP_D(BOX,-20,2,6,1,0xffe87a),MP_D(BOX,11,2,9,1,0xffbf3a),
        MP_D(BOX,-19,-2,4,1,0xffc032),MP_D(BOX,12,-2,6,1,0xffc53d));
    /* Fine arc, cinnabar overload band and etched gate marks. */
    for(int u=-20;u<=20;u++){
        int y=mp_arc(u),red=u>=8;
        uint32_t c=red?0xad1911:0x481d16;
        dx_box(x+u,y,1,1+red,c);
        int t=u+20;
        if(t%5==0){
            int out=u< -8?-1:u>8?1:0;
            dx_line(x+u+out,y-3,x+u,y+1,c);
        } else if(t%5==2)dx_box(x+u,y-1,1,2,c);
    }
    return;
    }
    if(signal)dx_glow(x+1,99,22,14,0xffe65e,signal/2);
    /* A blade and its displaced shadow. No scene clock in the movement.
     * A channel at rest holds its fader even when this needle falls. */
    int reach=(signal*10240+63)/127-5120;
    int tip=(reach+128)>>8;
    int height=108-mp_arc(tip);
    dx_line(x+1,105,x+tip+2,106-height,0xd68419);
    for(int j=0;j<=height;j++){
        int u=(reach*j)/height,q=(u+128)>>8;
        int partial=u-q*256,edge=168-j*160/height;
        dx_px(x+q,105-j,MP_NIGHT);
        dx_wash(x+q-1,105-j,1,1,MP_INK,dx_clamp(edge-partial,0,255));
        dx_wash(x+q+1,105-j,1,1,MP_INK,dx_clamp(edge+partial,0,255));
    }
    MP_DRAW(x,106,
        MP_D(OVAL,0,0,4,3,0x8b451d),MP_D(OVAL,0,0,3,3,MP_INK),
        MP_D(BOX,-2,-2,2,1,MP_COPPER),MP_D(BOX,-1,-1,1,2,0x864438),
        MP_D(BOX,-3,2,6,1,MP_NIGHT));
    if(mute) {
        dx_wash(x-25,71,50,39,0x181228,196);
        dx_wash(x-23,73,46,35,0x393342,51);
    }
    /* Reflection of the crossbars in the window opposite. */
    for(int r=0;r<8;r++){
        int a=x-16+i-r/2;
        if(r==3 || !dx_clip(74+r,1)) continue;
        int sky=dx_wave(s->t/16+i*3)/12;
        dx_wash(a,74+r,r<6?3:2,1,0xf3ebfa,mute?56:186-10*r+sky);
        dx_wash(a+4,74+r,r<4?4:2,1,0xe2edff,mute?43:165-12*r+sky);
        dx_wash(a+9,74+r,1,1,MP_BONE,mute?29:92-10*r);
    }
    if(!mute) {
        dx_glow(x,108,23,7,MP_FLAME,38+signal/3);
        dx_box(x-16,107,6,1,0xffb533);
        dx_box(x+12,107,5,1,MP_HONEY);
        dx_box(x-20,106,2,1,0xffe162);
    }
    for(int k=0;k<4;k++)mp_screw(x+((k&1)?24:-25),k<2?71:109);
    if(focus)dx_glow(x,110,24,6,MP_GOLD,mute?48:104);
}
/* All four tracks share a single vanishing point. */
static int mp_track(int i,int y)
{
    return 31+56*i+(((2*i-3)*(y-120)+16)>>5);
}
static void mp_cap(int x,int y,int focus,int fraction)
{
    if(!dx_clip(y-17,34))return;
    dx_shade(x+3,y+6,10,7,MP_NIGHT,186);
    if(focus)dx_glow(x,y,16,15,MP_GOLD,133);
    MP_DRAW(x,y,
        MP_D(BOX,-6,-7,13,17,MP_NIGHT),MP_D(BOX,-7,-6,15,15,MP_WINE),
        MP_D(BOX,-6,-6,13,15,0x9d5436),MP_D(BOX,-7,-6,1,13,0xbb6339),
        MP_D(BOX,-6,-7,13,12,0xf0a665),MP_D(BOX,-6,-7,12,1,MP_BONE),
        MP_D(BOX,-6,-5,13,1,0xb87646),MP_D(BOX,-6,-4,13,1,MP_BONE),
        MP_D(BOX,-6,-3,13,1,0xe89353),MP_D(BOX,-6,-2,13,1,MP_HONEY),
        MP_D(BOX,-6,0,13,5,0xffd798),MP_D(BOX,-6,4,12,1,MP_BONE),
        MP_D(BOX,-6,-6,1,12,MP_HONEY),MP_D(BOX,-6,6,13,2,0xb8663b),
        MP_D(BOX,-5,5,11,1,0xeb8a4b),MP_D(BOX,6,-5,1,13,0x995037),
        MP_D(BOX,-5,7,2,1,MP_COPPER),MP_D(BOX,-2,3,1,1,0xe7ac69));
    dx_box(x-6,y,13,1,dx_mix(0xa44629,0xffcd85,fraction));
    dx_box(x-6,y+1,13,1,dx_mix(0xffcd85,0xa44629,fraction));
    MP_DRAW(x,y,MP_D(BOX,-7,-5,1,4,MP_GOLD),MP_D(BOX,5,-5,1,2,0x935641),
        MP_D(BOX,-5,-7,4,1,MP_WHITE),MP_D(BOX,-4,-1,2,1,0xffcf92),
        MP_D(BOX,3,4,2,1,0xffbe67),MP_D(BOX,1,5,1,1,0xaa5330));
    if(focus){
        dx_glow(x-3,y-4,9,6,0xffefae,106);
        dx_box(x-6,y-7,10,1,MP_WHITE);
        dx_box(x-6,y-6,1,4,MP_WHITE);
    }
}
static void mp_trim(int x,int y,int i)
{
    if(!dx_clip(y-7,24))return;
    DX_PAINT(x-6,y,
        DX_SHADE(7,7,9,6,MP_NIGHT,157),DX_OVAL(6,6,8,6,MP_NIGHT),
        DX_OVAL(6,5,8,6,0x925135),DX_OVAL(6,5,7,6,MP_NIGHT),
        DX_BOX(0,0,13,7,MP_NIGHT));
    for(int k=-6;k<=6;k+=2) {
        int h=6-k*k/7;
        dx_box(x+k,y+h,1,4,k< -1?0x9d5534:0x5a3130);
        dx_px(x+k,y+h+4,k< -1?MP_BRASS:MP_COPPER);
    }
    MP_DRAW(x,y,
        MP_D(OVAL,0,0,7,6,MP_INK),MP_D(OVAL,0,0,6,5,0xb77a53),
        MP_D(OVAL,1,0,5,5,0x956046),MP_D(BOX,-5,-2,1,4,MP_GOLD),
        MP_D(LINE,-4,3,3,-4,0x754444),MP_D(LINE,-3,3,4,-3,0xec9a5d),
        MP_D(LINE,-4,-3,4,3,0xc98757),MP_D(BOX,-2,4,4,1,MP_HONEY),
        MP_D(BOX,-2,-5,3,1,MP_BONE));
    dx_line(x,y,x+(i%3-1)*3,y-4,MP_NIGHT);
}
static void mp_button(int x,int y,int on,int power,uint32_t hue)
{
    if(!dx_clip(y-10,21))return;
    MP_DRAW(x,y,
        MP_D(BOX,-6,-5,12,11,MP_NIGHT),MP_D(BOX,-5,-4,10,9,0x601f19),
        MP_D(BOX,-4,-4,8,7,0x832f18),MP_D(BOX,-5,-4,1,8,MP_COPPER),
        MP_D(BOX,-5,5,10,1,MP_BRASS),MP_D(BOX,-3,-4,4,1,0xc16d3b));
    if(!on)return;
    uint32_t pale=dx_mix(hue,MP_WHITE,100);
    dx_box(x-4,y-3,8,6,hue);
    dx_glow(x,y,10,9,hue,47+power/2);
    dx_glow(x,y,6,5,pale,40+power/2);
    dx_box(x-4,y-3,1,4,pale);
    dx_box(x-1,y-1,2,2,power>80?MP_WHITE:MP_HONEY);
}
static void mp_strip(const Dx *s,int i,int live)
{
    if(!dx_clip(112,78))return;
    int muted=(s->mute>>i)&1,signal=muted?0:s->meter[i];
    int focus=s->focus==i;
    int level=(127-s->v[i])*49;
    int y=124+level/127;
    if(!live) {
    /* Two slim brass rules are engraved on the deck either side
     * of the slot. The centre hairline moves with the cap alone. */
    for(int r=117;r<178;r++){
        int a=mp_track(i,r);
        if(!dx_clip(r,1))continue;
        dx_box(a-2,r,5,1,MP_NIGHT);
        dx_px(a-2,r,0x361e26);
        dx_px(a+2,r,0xcb8152);
        if(r==117||r==177)dx_box(a-2,r,5,1,0x905944);
    }
    for(int k=0;k<13;k++){
        int j=119+(k*56+6)/12,x=mp_track(i,j);
        int len=(k%3?4:8);
        uint32_t color=k%3?0xad7560:0xf8bd82;
        dx_box(x-5-len,j,len,1,color);
        dx_box(x+5,j,len/2+1,1,color);
    }
    int at=mp_track(i,123)+18;
    mp_trim(at,123,i);
    int xx=mp_track(i,171)+18;
    dx_oval(xx,169,3,3,MP_INK);
    dx_oval(xx,168,2,2,MP_COPPER);
    dx_box(xx-1,167,3,1,MP_HONEY);
    mp_screw(xx,176);
    mp_screw(mp_track(i,119)-16,119);
    mp_screw(mp_track(i,176)-18,176);
    return;
    }
    for(int j=0;j<2;j++){
        int h=144+13*j;
        mp_button(mp_track(i,h)+18,h,!muted,j?91:signal,dx_lane[i]);
    }
    int x=mp_track(i,y);
    mp_cap(x,y,focus,(level%127)*2);
    /* The track's color is painted across the cap. */
    dx_box(x-6,y+2,13,2,dx_lane[i]);
    dx_box(x-6,y+4,13,1,dx_mix(dx_lane[i],MP_WINE,110));
}
static void mp_housing(const Dx *s)
{
    if(!dx_clip(44,159))return;
    DX_PAINT(0,0,
        DX_GRAD(0,59,240,144,0x824136,0x461822),DX_BOX(0,58,240,133,MP_NIGHT),
        DX_GRAD(7,59,226,12,0x766165,0x3d2b34),DX_BOX(8,59,224,1,0xb47a53),
        DX_BOX(8,60,224,1,0x8f6d60),DX_BOX(7,67,226,1,0xce7648));
    for(int i=0;i<2;i++){
        int x=i?231:0;
        DX_PAINT(x,0,
            DX_GRAD(0,59,9,128,0x9a3f21,0x52212c));
        for(int k=0;k<9;k++) {
            unsigned n=dx_rand(k+69*i);
            dx_wash(x+k,60,1,120,n&128?MP_INK:MP_GOLD,16+(n>>26));
        }
        dx_box(x+(i?1:6),59,1,120,0xcf6233);
        dx_box(x+(i?0:7),59,1,120,0x602433);
    }
    DX_PAINT(0,0,
        DX_BOX(7,113,226,2,0x985336),DX_BOX(8,114,224,1,MP_NIGHT));
    if(dx_clip(115,69)) {
        DX_PAINT(0,0,
            DX_GRAD(2,115,236,67,0x3d272b,0x695055));
        for(int i=0;i<5;i++) {
            int x=8+i*56,u=2+i*59;
            dx_line(x,115,u,180,MP_NIGHT);
            dx_line(x+1,115,u+1,180,0x9d5a44);
        }
        DX_PAINT(0,0,
            DX_GLOW(43,141,42,26,0xc7804c,59),DX_GLOW(161,165,50,16,0xffb279,86),
            DX_GLOW(225,135,36,20,0x311522,118));
        mp_dust(3,116,234,64,738,0xffb876,17);
    }
    DX_PAINT(0,0,
        DX_GRAD(0,181,240,8,0x7a5652,0x50313b),DX_BOX(0,180,240,1,MP_INK),
        DX_BOX(0,181,240,1,MP_BRASS),DX_BOX(0,188,240,1,0xc9814b));
    for(int i=0;i<10;i++) {
        unsigned n=dx_rand(i+458);
        int x=n%240;
        for(int h=0;h<2;h++){
            int y=h?182:60;
            if(!dx_clip(y,7))continue;
            for(int k=0;k<7;k++)
                dx_wash(x-k/3,y+k,2+n%10,1,h?MP_HONEY:0xffd6bb,36+(n>>27));
        }
    }
    mp_dust(3,60,233,7,145,MP_HONEY,26);
    mp_dust(3,182,232,6,107,MP_HONEY,20);
    for(int k=0;k<7;k++){
        if(dx_clip(60+k,1)){
            DX_PAINT(-k/3,k,
                DX_WASH(75,60,21,1,0xd7eeff,61),DX_WASH(86,60,3,1,0xffd2a0,153));
            DX_PAINT(-k/2,k,
                DX_WASH(118,60,7,1,0xdcdafa,91),DX_WASH(122,60,2,1,0xe6faff,129));
            DX_PAINT(-k/3,k,
                DX_WASH(159,60,5,1,0xf28a28,105),DX_WASH(170,60,4,1,0xffa745,157));
        }
    }
    DX_PAINT(0,0,
        DX_GLOW(169,60,28,16,MP_FLAME,133),DX_GLOW(85,62,12,11,MP_HONEY,115),
        DX_GRAD(0,189,240,14,0x65201c,0x331322),DX_BOX(0,189,240,1,0xe66325),
        DX_BOX(0,190,240,1,0x8e381f));
    mp_dust(0,189,240,13,178,0xff9a44,23);
}
static void mp_bridge(const Dx *s,int live)
{
    for(int i=0;i<4;i++){
        mp_meter(s,36+56*i,i,live);
        mp_strip(s,i,live);
    }
}
/* From the chair. Rowhouse cornice and summer tree across the alley. */
static void mp_window(const Dx *s)
{
    DX_PAINT(0,0,
        DX_GRAD(21,0,112,54,0x699bd9,0xffdc9f));
    for(int i=0;i<47;i++) {
        unsigned n=dx_rand(i+673);
        int x=40+n%83,y=11+(n>>11)%11;
        dx_box(x,y,2+n%8,1+(n>>20)%3,(n&256)?0xffe3b9:0xf8e4ce);
    }
    dx_quad(40,35,98,22,98,53,40,53,0xcb6e50);
    for(int j=0;j<5;j++) {
        static const uint32_t roof[]={0x653541,0xffbd84,0x7b4243,0x813e3c,0xf3a173};
        dx_line(38,33+j,99,21+j,roof[j]);
    }
    mp_dust(54,35,41,15,83,0xffc38f,42);
    for(int j=0;j<4;j++){
        int x=48+j*13,y=39-j*3;
        MP_DRAW(x,y,
            MP_D(BOX,0,0,7,16,0x913d3d), MP_D(BOX,1,1,5,14,0x474058),
            MP_D(BOX,1,2,4,5,0x776277),MP_D(BOX,1,8,3,6,0x75667a),
            MP_D(BOX,4,2,1,12,0xffb581),MP_D(BOX,-1,-1,8,2,0xffce94),
            MP_D(BOX,1,6,4,1,0xffd8b0),MP_D(BOX,2,-9,2,2,MP_BARK),
            MP_D(BOX,-2,-8,2,3,0x674045));
    }
    DX_PAINT(0,0,
        DX_BOX(72,24,3,10,0x924040),DX_BOX(71,24,5,1,MP_BONE),
        DX_BOX(74,24,1,7,0xf4a367),DX_BOX(62,27,2,4,0x8e4c43),
        DX_BOX(101,25,2,27,MP_IRON),DX_LINE(102,38,91,23,MP_IRON),
        DX_LINE(102,33,108,16,MP_IRON));
    for(int i=0;i<113;i++){
        unsigned n=dx_rand(i+401);
        int x=90+n%22,y=12+(n>>10)%36;
        if(x<96 && y>29)continue;
        static const uint32_t leaf[]={0x50503e,0x343746,0x7c713a,0xab8f48,0x524530};
        dx_box(x,y,1+(n>>24)%5,2+(n>>20)%4,leaf[(n>>17)%5]);
        if(n&32)dx_px(x+1,y,0xffcc68);
    }
    /* Sash bars and the separate edges of the venetian slats. */
    for(int i=0;i<3;i++){
        int x=i==0?41:i==1?80:111;
        DX_PAINT(x,0,
            DX_BOX(0,0,5,54,MP_WINE),DX_BOX(0,0,1,53,0xd77049),DX_BOX(2,0,1,52,0x684043),
            DX_BOX(5,0,1,52,MP_HONEY));
    }
    MP_DRAW(117,0,
        MP_D(BOX,0,0,9,54,0x87462a),MP_D(BOX,2,0,1,52,MP_GOLD),
        MP_D(BOX,5,0,2,51,MP_BARK),MP_D(BOX,9,0,7,58,MP_INK),
        MP_D(BOX,11,0,1,53,0x68352b),
        MP_D(BOX,-82,49,88,6,MP_WINE),MP_D(BOX,-82,49,87,1,0xffbb6f),
        MP_D(BOX,-82,54,88,2,MP_BARK),MP_D(BOX,-82,56,88,1,MP_BRASS));
    for(int i=0;i<5;i++){
        int y=i*6-17;
        for(int k=0;k<4;k++){
            static const uint32_t louver[]={0x9e5339,0x6b3831,0x49232c,0xffb777};
            dx_line(28,y+k,125,y+k+14,louver[k]);
        }
        DX_PAINT(0,y,
            DX_BOX(64,5,1,5,MP_WINE),DX_BOX(106,11,1,5,MP_WINE));
    }
    dx_glow(69,24,44,30,0xffd58c,27+dx_wave(s->t/16)/12);
}
static void mp_lamp(void)
{
    /* Parallel links and the spring on the counterarm. */
    MP_DRAW(167,42,
        MP_D(LINE,25,21,28,0,MP_NIGHT),MP_D(LINE,27,20,30,1,MP_NIGHT),
        MP_D(LINE,26,21,28,3,0x963d20),MP_D(LINE,31,1,4,-20,MP_NIGHT),
        MP_D(LINE,31,2,4,-19,0x9b4928),MP_D(LINE,29,4,2,-17,MP_NIGHT),
        MP_D(LINE,28,4,1,-17,MP_NIGHT),MP_D(OVAL,28,2,3,3,MP_INK),
        MP_D(OVAL,28,2,2,2,0x6d3022),MP_D(BOX,27,1,2,1,MP_GOLD),
        MP_D(OVAL,8,-15,2,3,MP_NIGHT),MP_D(BOX,-3,-20,7,8,MP_INK),
        MP_D(BOX,-2,-19,1,5,0xa85129),MP_D(BOX,-4,-19,1,5,MP_WINE),
        MP_D(BOX,0,-18,1,6,0x7e4221));
    for(int j=0;j<14;j++){
        int w=14-(13-j)*(13-j)/16;
        dx_box(167-w,27+j,w*2+1,1,MP_INK);
        dx_box(168-w,27+j,w,1,0x572d24);
        dx_box(168-w,27+j,1,1,j<9?0xf7a337:0xc76223);
        dx_box(163+j/4,27+j,1+(j>>3),1,0x8c3c1c);
    }
}
static void mp_backwall(const Dx *s)
{
    DX_PAINT(0,0,
        DX_GRAD(0,0,240,62,0x3b1c28,0x9b3d28));
    for(int k=-1;k<8;k++){
        int y=8*k;
        for(int i=0;i<5;i++){
            int x=127+19*i+9*(k&1);
            unsigned n=dx_rand(i+5*k+21);
            uint32_t c=dx_mix(0x56202a,0x9a4534,44+(n>>25));
            dx_box(x,y,18,7,c);
            dx_box(x+1,y,16,1,dx_mix(c,0xb76751,68));
        }
    }
    mp_dust(122,0,90,59,310,0xef9b5e,35);
    for(int j=0;j<4;j++){
        for(int x=136;x<189;x++){
            int y=10+j*7+(x-145)/2;
            if((x+2*j)%23<2)continue;
            dx_wash(x,y,1,4,0xff7e22,156);
            dx_wash(x,y,1,1,MP_HONEY,144);
        }
    }
    /* A scrap of woven rug hangs on the wall behind the lamp. */
    dx_box(176,0,36,23,0x2e151e);
    for(int j=0;j<12;j++){
        int x=176+3*j;
        dx_box(x,0,2,21,j%3?0x651a23:0xb86743);
        dx_box(x,20,1,4+dx_rand(j+2)%6,0xd18959);
        dx_box(x+1,20,1,5,0x764132);
    }
    dx_box(176,16,30,2,MP_NIGHT);
    mp_window(s);
    mp_lamp();
    DX_PAINT(0,0,
        DX_GLOW(167,46,35,20,0xff6f0d,98),DX_OVAL(167,41,14,4,0x62202a),
        DX_OVAL(167,41,14,3,0xe57b21),DX_OVAL(167,40,12,2,0xffb128),
        DX_OVAL(167,40,4,3,MP_HONEY),DX_OVAL(167,40,2,2,MP_WHITE),
        DX_GLOW(167,40,14,8,0xffdd46,108),DX_BOX(167,39,2,2,MP_WHITE),
        /* Latches of the tape case and a couple of tape boxes on the sill. */
        DX_BOX(102,48,37,12,MP_NIGHT),DX_BOX(99,51,4,10,MP_IRON),
        DX_BOX(103,48,34,1,0x765053),DX_BOX(104,49,3,10,0x79554c),
        DX_BOX(104,49,1,9,0xc79360),DX_BOX(108,50,30,10,MP_INK),
        DX_BOX(115,46,12,2,MP_NIGHT),DX_BOX(116,46,8,1,0xac7252),
        DX_BOX(112,53,4,1,MP_BRASS),DX_BOX(113,54,2,3,MP_COPPER),
        DX_BOX(130,53,4,1,MP_BRASS),DX_BOX(131,54,2,3,MP_COPPER),
        DX_BOX(139,45,6,15,0x702230),DX_BOX(145,46,5,14,0xf7a646),
        DX_BOX(150,51,6,10,0x64351e),DX_BOX(146,48,2,1,MP_WINE));
}
static void mp_speaker(void)
{
    /* One cropped nearfield monitor. Cloth, rubber roll, paper cone. */
    DX_PAINT(0,0,
        DX_QUAD(202,9,210,0,239,0,239,59,MP_WINE),DX_BOX(203,10,36,49,0x3a2731),
        DX_BOX(206,5,4,54,0x4e3637),DX_BOX(208,4,1,54,0x79534b),
        DX_BOX(209,2,31,57,MP_NIGHT),DX_BOX(211,1,29,57,0x211a28),
        DX_BOX(211,1,29,1,0x6e575b));
    mp_dust(211,2,29,56,234,0xe6bea0,9);
    MP_DRAW(240,38,
        MP_D(OVAL,0,0,28,29,MP_NIGHT), MP_D(OVAL,0,0,26,27,0x322331),
        MP_D(OVAL,0,0,24,25,0x0e0b13),MP_D(RING,0,0,22,23,0x533438),
        MP_D(OVAL,0,0,19,20,0xa46542),MP_D(OVAL,1,1,18,19,0xd29c69),
        MP_D(OVAL,4,4,17,16,0xdfac72),MP_D(OVAL,2,0,10,11,0xad714d),
        MP_D(OVAL,1,0,8,9,0x442a2a),MP_D(OVAL,2,0,8,8,MP_INK),
        MP_D(OVAL,0,-2,5,5,MP_IRON),MP_D(BOX,-3,-4,3,1,0x8b6060),
        MP_D(BOX,-18,-6,1,6,0xeeac72),MP_D(BOX,-17,-8,1,2,0xe7956a));
    mp_dust(222,20,18,36,107,0xf5a363,15);
    mp_screw(215,6);mp_screw(223,18);mp_screw(216,52);
}
static void mp_leaf(int x,int y,int r,int h,int drift,int warm)
{
    static const uint8_t width[]={4,7,8,8,8,7,7,6,5,4,3,2};
    if(!dx_clip(y,h))return;
    for(int j=0;j<h;j++){
        int w=(r*width[12*j/h]+4)/8;
        int a=x+drift*j/h,b=y+j;
        unsigned n=dx_rand(j+71*h);
        int sun=warm || (j<h/3);
        dx_box(a-w,b,2*w+1,1,sun?0x74702c:0x40482a);
        dx_box(a-w,b,w,1,sun?0x8f7d27:0x5e642f);
        dx_px(a,b,j<2?0x2c2724:0xac9134);
        dx_px(a+w,b,sun?0xffb638:0xb38b30);
        if(w>2){
            int v=j%(h/3);
            int l=w*v/(h/3);
            dx_box(a-l-1,b,1+(n&1),1,sun?0xffbf3c:0xa6822a);
            dx_box(a+l,b,1,1,sun?0xb38b2d:0x665528);
        }
        dx_px(a-w,b,sun?0xffdb70:0xba8626);
    }
}
static int mp_sway(int t) { return dx_wave(t/8)/81; }
static void mp_pothos(const Dx *s)
{
    static const int8_t leaves[][6]={
        {4,-5,6,16,-2,0},{27,-6,6,13,4,0},{44,-3,6,17,-4,0},{46,-8,8,19,7,1},
        {15,11,7,13,-1,0},{29,13,8,15,-6,0},{57,20,5,10,4,0},
        {10,21,8,15,-5,1},{45,27,6,12,-3,1},{52,29,5,12,-5,0},
        {4,44,4,9,-6,1},{59,41,4,8,5,0},{42,52,6,13,5,1},
        {72,49,4,8,5,1},{14,58,6,11,6,0},{4,78,4,8,-5,0},
        {8,90,4,9,6,1},{3,114,4,8,-5,1},{9,126,5,12,4,0}
    };
    if(!dx_clip(0,141))return;
    int sway=mp_sway(s->t);
    if(dx_still(s) && dx_clip(0,64)) {
        DX_PAINT(0,0,
            DX_BOX(0,0,37,59,MP_INK),DX_QUAD(2,32,33,32,28,57,6,57,0x702426),
            DX_BOX(0,31,34,9,0x81302a),DX_BOX(2,32,27,6,0x9c3b22),DX_BOX(0,40,33,1,MP_INK),
            DX_GLOW(29,37,11,26,0xff6c0e,144),DX_LINE(31,35,28,54,0xfda539));
        mp_dust(0,31,33,26,125,0xffb351,23);
        for(int i=0;i<6;i++)
            dx_line(19+i,32,2+i*10,-3,i%2?0x7f6924:0xba9126);
        DX_PAINT(0,0,
            DX_LINE(26,9,40,19,0x8e6c20),DX_LINE(40,19,54,21,0xa67c20),
            DX_LINE(35,18,42,40,MP_BRASS),DX_LINE(42,40,62,51,0x988134),
            DX_LINE(62,51,74,52,MP_HONEY),DX_LINE(43,39,45,52,0xc08d30));
    }
    if(!dx_live(s))return;
    int last=13;
    for(int j=0;j<14;j++){
        int a=j<3?12-j*3:5+dx_wave(6*j)/52;
        dx_line(last,j*8+28,a,j*8+36,0x89671e);
        dx_line(last+1,j*8+28,a+1,j*8+36,0xd29c3e);
        last=a;
    }
    for(unsigned j=0;j<sizeof leaves/sizeof leaves[0];j++) {
        const int8_t *p=leaves[j];
        mp_leaf(p[0],p[1],p[2],p[3],p[4]+(j%3?sway:0),p[5]);
    }
}
/* The cassette lies askew against a loop of the headphone lead. */
static void mp_shell(int u,int v,int w,int h,uint32_t c)
{
    int x=u-9+v/3,y=212+v-u/6;
    dx_quad(x,y,x+w,y-w/6,x+w+h/3,y+h-w/6,x+h/3,y+h,c);
}
static void mp_cassette(void)
{
    mp_shell(1,2,54,30,MP_NIGHT);
    mp_shell(0,0,54,30,0x784339);
    mp_shell(1,1,52,27,0x3a2532);
    mp_shell(2,2,50,18,0xdf9e68);
    mp_shell(3,3,48,14,0xfac386);
    mp_shell(2,8,48,3,0xb33426);
    mp_shell(7,6,38,8,0x995039);
    mp_shell(8,7,36,6,0x39202b);
    mp_shell(20,7,12,6,MP_NIGHT);
    mp_shell(24,8,5,4,0xa45a3c);
    mp_shell(1,21,51,1,MP_BRASS);
    mp_shell(4,23,47,4,MP_BARK);
    mp_shell(4,28,48,1,MP_COPPER);
    for(int k=0;k<2;k++) {
        int x=6+25*k,y=220-4*k;
        DX_PAINT(x-3,y-2,
            DX_OVAL(3,2,5,4,MP_GOLD),DX_OVAL(3,2,4,3,MP_WINE),DX_OVAL(3,2,3,2,MP_NIGHT),
            DX_BOX(1,0,2,1,MP_BRASS),DX_BOX(5,2,1,2,MP_HONEY),DX_PX(0,2,MP_HONEY));
    }
    for(int k=0;k<6;k++)mp_shell(6+7*k,23,3,2,MP_NIGHT);
    mp_screw(42,207);mp_screw(51,230);
    mp_dust(0,212,45,23,113,MP_HONEY,43);
}
static void mp_cable(const int16_t *xy,int sections)
{
    static const int8_t pen[][2]={{1,2},{0,2},{2,1},{-2,0},{0,-2},
        {1,0},{0,1},{-1,0},{0,-1},{-1,-1},{0,0}};
    for(unsigned k=0;k<sizeof pen/sizeof pen[0];k++){
        int a=pen[k][0],b=pen[k][1];
        uint32_t c=k<7?MP_NIGHT:k==9?0x654043:k==10?MP_INK:0x3d2939;
        for(int i=0;i<sections;i++){
            const int16_t *p=xy+4*i;
            int x=p[0],y=p[1];
            for(int t=1;t<=12;t++){
                int r=12-t;
                int u=(r*r*p[0]+2*r*t*p[2]+t*t*p[4]+72)/144;
                int v=(r*r*p[1]+2*r*t*p[3]+t*t*p[5]+72)/144;
                dx_line(a+x,b+y,a+u,b+v,c);
                x=u;y=v;
            }
        }
    }
}
static void mp_notes(void)
{
    DX_PAINT(0,0,
        DX_QUAD(118,223,176,204,249,210,246,253,0x884839),
        DX_QUAD(125,221,187,203,246,226,145,249,0xeea76d),
        DX_QUAD(131,221,182,205,239,226,155,246,0xffc087));
    for(int j=0;j<6;j++){
        int x=128+4*j,y=223+4*j;
        DX_PAINT(x,y-16,
            DX_OVAL(0,16,2,1,MP_WINE),DX_LINE(7,15,57,0,0xc7886a));
        for(int i=0;i<2;i++){
            int a=x+13+i*19,b=y-3-i*6;
            for(int k=0;k<14;k++){
                int z=dx_rand(j*113+k*7+i)%4;
                dx_box(a+k,b-k/3-z,1,z/2+1,0x93594b);
            }
        }
    }
    /* Sharpened pencil resting on a sheet of cue marks. */
    MP_DRAW(164,221,
        MP_D(LINE,0,0,12,6,MP_BARK),MP_D(LINE,2,0,12,4,MP_BRASS),
        MP_D(LINE,3,1,13,4,0xd37536),MP_D(LINE,0,0,3,1,MP_NIGHT),
        MP_D(LINE,9,5,48,21,0xa65429),MP_D(LINE,9,6,48,22,0xaa4423),
        MP_D(LINE,9,4,48,20,0xff961b),MP_D(LINE,9,3,48,19,MP_HONEY),
        MP_D(LINE,9,2,48,18,0xe5811b),MP_D(LINE,44,16,42,20,MP_NIGHT),
        MP_D(LINE,45,16,43,20,MP_COPPER),MP_D(LINE,46,16,44,20,MP_BONE));
}
static void mp_desk(void)
{
    if(!dx_clip(176,64))return;
    DX_PAINT(0,0,
        DX_GRAD(0,203,240,37,0x451724,0x904029));
    mp_dust(0,203,240,37,501,0xff985c,36);
    for(int j=0;j<114;j++){
        unsigned n=dx_rand(j+9);
        dx_wash(n%240,203+(n>>10)%37,4+(n>>22)%17,1,n&512?MP_NIGHT:0xf47319,72);
    }
    dx_glow(76,235,23,21,0xff7915,110);
    static const int16_t loop[]={-5,202,28,194,48,215, 91,247,96,221,
        100,203,56,224, 12,245,92,238};
    static const int16_t lead[]={95,245,106,216,120,213, 143,208,214,198};
    mp_cable(loop,4);mp_cable(lead,2);
    MP_DRAW(118,213,
        MP_D(LINE,-4,-1,15,-5,MP_NIGHT),MP_D(LINE,-4,0,15,-4,MP_NIGHT),
        MP_D(LINE,-4,1,15,-3,MP_NIGHT),MP_D(LINE,-4,-1,12,-4,0xcf7551),
        MP_D(LINE,-1,-2,12,-5,MP_BONE),MP_D(LINE,-2,0,10,-3,MP_BRASS),
        MP_D(LINE,-4,2,12,-1,MP_BARK),MP_D(LINE,-2,-2,-1,3,MP_COPPER),
        MP_D(LINE,7,-5,8,0,MP_INK),MP_D(LINE,12,-4,22,-6,MP_GOLD),
        MP_D(LINE,15,-4,22,-5,0xa75a37));
    mp_cassette();mp_notes();
    /* The coffee cup just enters frame at right, below the fourth cap. */
    DX_PAINT(0,0,
        DX_OVAL(238,222,22,10,MP_WINE),DX_GRAD(219,184,21,39,0xe59055,0x8d4935),
        DX_OVAL(239,221,20,7,0xbc6837),DX_BOX(220,184,3,38,MP_GOLD),
        DX_BOX(224,184,1,41,0xfbb575),DX_OVAL(238,183,19,6,0xff9f57),
        DX_OVAL(238,182,18,6,MP_BONE),DX_OVAL(239,182,17,5,0x763123),
        DX_OVAL(240,183,16,4,0x28101c),DX_BOX(225,183,6,1,0x974024),
        DX_BOX(224,178,6,1,MP_WHITE));
    mp_dust(219,190,21,32,62,MP_HONEY,52);
}
static void dx_mixporter(const Dx *s)
{
    if(dx_still(s)){
        DX_PAINT(0,0,
            DX_GRAD(0,0,240,240,0x532531,0x371720));
        if(dx_clip(0,70)){mp_backwall(s);mp_speaker();}
        mp_housing(s);
        mp_bridge(s,0);
        mp_desk();
    }
    if(dx_live(s))mp_bridge(s,1);
    mp_pothos(s);
}
#undef MP_D
#undef MP_D_BOX
#undef MP_D_OVAL
#undef MP_D_RING
#undef MP_D_LINE
#undef MP_DRAW
