/* SPDX-License-Identifier: GPL-3.0-only */
/* Summer dusk on Porter Street, looking at the corner from the opposite curb.
 * The building never changes projection. Its awning, lamps, walnut door,
 * winding iron rail and the nearest plane tree are the anchors of the view. */
enum {
    HP_INK,HP_NIGHT,HP_PLUM,HP_WINE,HP_GRAPE,HP_BARK,HP_CLAY,HP_BERRY,
    HP_RED,HP_COPPER,HP_PEACH,HP_PINK,HP_APRICOT,HP_ORANGE,HP_GOLD,HP_LIGHT,
    HP_WHITE,HP_BLUE,HP_SLATE,HP_STEEL,HP_CLOUD,HP_LILAC,HP_SKY,HP_FOG,
    HP_FIR,HP_IVY,HP_JADE,HP_MOSS,HP_LEAF,HP_LIME,HP_LIMB,HP_VINE,
    HP_OLIVE,HP_ROSE,HP_RUST,HP_UMBER,HP_CREAM,HP_BRASS,HP_CHARCOAL,HP_DEEP,
    HP_MULBERRY,HP_SHALE,HP_IRON,HP_CORAL,HP_TEAL,HP_DENIM,HP_CYAN,HP_TAWNY
};
static const uint32_t hp_color[]={
    0x100e20,0x19152b,0x2c1e38,0x391b30,0x512746,0x603340,0x823338,0x9f3d3c,
    0xcd4837,0xd46c45,0xf6a45a,0xeb8295,0xffab82,0xff822c,0xffbb49,0xffdf82,
    0xfff7d3,0x253154,0x36426a,0x51628a,0x8b8eaa,0xc493a3,0x76a9bd,0xb9dae0,
    0x132331,0x173b42,0x225c51,0x417648,0x749847,0xc2bc58,0x453040,0x616232,
    0x917338,0xe94b62,0xaf4937,0x66242e,0xffdda8,0xb77a4e,0x33243a,0x18182b,
    0x542232,0x413c5d,0x2c2945,0xff6c51,0x27536a,0x405478,0x6ce5da,0xb76048
};
/* A five-byte stamp. The low six bits name the pigment. The top pair
 * choose a rectangle, a stroke, a rounded solid or a ring. */
typedef struct { int8_t x,y,a,b; uint8_t c; } hp_mark;
#define HP_R(x,y,w,h,c) {x,y,w,h,HP_##c}
#define HP_L(x,y,u,v,c) {x,y,u,v,64+HP_##c}
#define HP_O(x,y,w,h,c) {x,y,w,h,128+HP_##c}
#define HP_C(x,y,w,h,c) {x,y,w,h,192+HP_##c}
#define HP_COUNT(a) (sizeof(a)/sizeof((a)[0]))
#define HP_STAMP(x,y,dir,...) do { static const hp_mark marks[]={__VA_ARGS__}; \
    hp_paint((x),(y),(dir),marks,HP_COUNT(marks)); } while(0)
static void hp_paint(int x,int y,int dir,const hp_mark *m,int count)
{
    for(;count;count--,m++) {
        int a=x+dir*m->x,b=y+m->y;
        uint32_t c=hp_color[m->c&63];
        if(m->c<64) dx_box(dir>0?a:a-m->a+1,b,m->a,m->b,c);
        else if(m->c<128)dx_line(a,b,x+dir*m->a,y+m->b,c);
        else if(m->c<192)dx_oval(a,b,m->a,m->b,c);
        else dx_ring(a,b,m->a,m->b,c);
    }
}
static void hp_bar(int x,int y,int w,int h,int ink)
{
    dx_box(x,y,w,h,hp_color[ink]);
}
static void hp_tip(int x,int y,int ink){dx_px(x,y,hp_color[ink]);}
static void hp_rule(int x,int y,int a,int b,int ink)
{
    dx_line(x,y,a,b,hp_color[ink]);
}
static void hp_radiance(int x,int y,int w,int h,int color,int power)
{
    dx_glow(x,y,w,h,hp_color[color],dx_clamp(power,0,255));
}
static void hp_streak(int x,int y,int w,int color,int alpha)
{
    dx_wash(x,y,w,1,hp_color[color],alpha);
}
/* The last bands of apricot over the rowhouses. Upper clouds drift more
 * slowly. The overhead wires here are bare. */
static void hp_sky(const Dx *s)
{
    if(!dx_clip(0,139))return;
    DX_PAINT(0,0,
        DX_GRAD(0,0,240,42,0x2f4c7b,0x4f76b1),DX_GRAD(0,42,72,92,0x4f76b1,0xb67b94));

    for(int k=0;k<68;k++){
        unsigned n=dx_rand(k*49+12);
        int y=7+n%73;
        if(!dx_clip(y,3)) continue;
        int x=(int)(((n>>8)+((unsigned)s->t>>(k&1?4:5)))&127)-22;
        int w=6+(n>>17)%25;
        hp_streak(x,y,w,k%3?HP_PINK:HP_BLUE,34+(n>>26));
        hp_streak(x-3,y+1,w/2,y<44?HP_LILAC:HP_LIGHT,63);
    }
    hp_radiance(26,98,52,38,HP_PEACH,94);
    HP_STAMP(0,0,1,
        HP_L(-1,35,27,53,PLUM),HP_L(27,53,71,70,PLUM),HP_L(3,39,43,65,PLUM));
    for(int i=0;i<19;i++){
        unsigned n=dx_rand(i+18);
        int a=n%120,b=15+(n>>10)%38;
        hp_tip(a,b,HP_CREAM);
        if(dx_wave(i*5+s->t/16)>118)hp_radiance(a,b,3,3,HP_WHITE,95);
    }
}
/* A narrow row of houses recedes towards the street tree. The lintels,
 * stoops and damp pavement all follow the same fixed perspective. */
static void hp_side(const Dx *s)
{
    if(!dx_clip(73,99)||!dx_near(36,44))return;
    static const uint8_t pos[]={0,19,32,41,47,53};
    DX_PAINT(0,0,
        DX_GRAD(0,133,71,37,0x354565,0x725969));
    HP_STAMP(0,0,1,
        HP_R(57,84,14,65,BLUE),HP_L(57,85,70,76,SLATE),HP_R(59,81,12,59,BLUE),
        HP_R(61,78,10,66,NIGHT));
    for(int k=0;k<3;k++){
        hp_bar(65,93+k*16,3,9,HP_SHALE);
        hp_bar(66,98+k*16,1,4,k?HP_PEACH:HP_LILAC);
    }
    hp_radiance(67,118,6,14,HP_ORANGE,88);
    HP_STAMP(0,0,1,
        HP_R(66,116,2,5,LIGHT),HP_R(65,115,4,1,NIGHT));
    DX_PAINT(0,0,
        DX_GRAD(0,137,71,33,0x634e64,0x252237));
    for(int j=0;j<5;j++){
        int x=pos[j],w=pos[j+1]-x;
        int top=81+x,base=160-x*3/8,h=base-top;
        int ink=j&1?HP_MULBERRY:HP_BARK;
        /* Slate cornice, a narrow vertical strip of shade at each party
         * wall, stretcher bond and a door topped by a glowing transom. */
        for(int i=0;i<w;i++){
            int a=x+i,b=top+i,c=base-i*3/8;
            hp_bar(a,b,1,c-b,ink);
            hp_bar(a,b,1,3,HP_PLUM);hp_tip(a,b,HP_COPPER);
            hp_bar(a,c-4,1,5,HP_PLUM);
        }
        for(int i=4;i<h-4;i+=4){
            unsigned n=dx_rand(x*17+i);
            int u=x+1+n%(w-2);
            hp_streak(u,top+i,1+(n>>8)%3,n&32?HP_BARK:HP_TAWNY,86);
        }
        hp_bar(x,top,1,h,HP_WINE);
        hp_bar(x+1,top+1,1,h-3,HP_UMBER);
        hp_rule(x,top+3,x+w-1,top+w+2,HP_NIGHT);
        if(!j){
            HP_STAMP(0,0,1,
                HP_R(10,84,4,8,PLUM),HP_R(10,84,4,1,TAWNY));
        }
        for(int k=0;k<(j<=2?4:2);k++){
            int low=k&1,front=k<2;
            int w0=j<3?(w-6)/2:2,h0=dx_clamp(h/4-1,4,28);
            int a=x+2+(front?0:w/2),b=low?base-h0-10:top+6;
            if(!low && !front)b+=w/2;
            if(low && !front)b-=1;
            if(low && front){
                hp_bar(a-1,b-2,w0+2,h0+8,HP_INK);
                hp_bar(a,b,w0,h0+5,HP_IRON);
                hp_bar(a,b,w0,h0/5+1,HP_GOLD);
                hp_bar(a,b+h0/5+1,w0,1,HP_PLUM);
                hp_bar(a,b+h0/5+3,1,h0*3/4,HP_SLATE);
                hp_tip(a+w0-1,b+h0/2+3,HP_BRASS);
                for(int i=0;i<3;i++){
                    int f=base-6+i*2;
                    hp_bar(a-1,f,w0+2+i,2,HP_NIGHT);
                    hp_bar(a-1,f,w0+i,1,i?HP_DENIM:HP_BRASS);
                }
            } else {
                uint32_t lo=low && j!=1?0xad5a34:0x3c405f;
                uint32_t hi=low && j!=1?0xf5b64b:0x626981;
                for(int i=0;i<w0;i++){
                    int v=b+(low?0:i*3/4);
                    hp_bar(a+i,v-1,1,h0+3,HP_INK);
                    hp_tip(a+i,v-2,low?HP_TAWNY:HP_LILAC);
                    dx_box(a+i,v+1,1,h0/2,lo);
                    dx_box(a+i,v+h0/2+1,1,h0/2-1,hi);
                    hp_tip(a+i,v+h0/2,HP_PLUM);
                    hp_tip(a+i,v+h0+1,HP_STEEL);
                }
                hp_bar(a,b,1,h0,HP_NIGHT);
                hp_rule(a,b+h0+1,a+w0,b+h0+1+(low?0:w0/2),HP_LILAC);
                if(w0>4)hp_bar(a+1,b+2,1,h0/2-2,low?HP_GOLD:HP_STEEL);
            }
        }
        int lamp=x+2,b=base-h/4-11;
        HP_STAMP(lamp,b,1,
            HP_R(-1,-2,3,7,NIGHT),HP_R(0,0,1,3,LIGHT));
        hp_radiance(lamp,b+1,7-j,13-2*j,HP_ORANGE,103+s->v[3]);
        hp_bar(lamp,b,1,2,HP_WHITE);
        if(j<=2){
            int h0=10-j*2,u=x+w-1;
            for(int i=0;i<4;i++)hp_bar(u-i*3,base-h0-1+i,1,h0,HP_INK);
            HP_STAMP(u,base-h0,1,
                HP_L(-9,2,0,-1,INK),HP_L(-9,1,0,-2,BRASS));
        }
    }
    /* Distant rain collecting in the shallow gutter. */
    HP_STAMP(0,155,1,
        HP_L(-1,6,52,-14,STEEL),HP_L(-1,8,52,-14,SLATE),HP_L(14,14,53,-14,NIGHT),
        HP_L(15,14,53,-14,SKY));
    for(int i=0;i<61;i++){
        unsigned n=dx_rand(147+i);
        int a=n%56,b=141+(54-a)*2/5+(n>>8)%11;
        hp_streak(a,b,1+(n>>16)%6,n&64?HP_SKY:HP_BLUE,137);
        if(a<32 && a%13<7)hp_streak(a,b+1,1+(n>>21)%4,HP_GOLD,135);
    }
    HP_STAMP(0,138,1,
        HP_R(40,1,1,10,INK),HP_R(38,0,5,3,NIGHT),HP_R(39,0,1,2,GOLD));
    hp_radiance(39,139,6,8,HP_ORANGE,117);
}
/* Each course turns a different mix of red and brown. Draw the mortar
 * first. The small horizontal glints sit on projecting brick edges. */
static void hp_house(const Dx *s)
{
    if(!dx_clip(13,168))return;
    DX_PAINT(0,0,
        DX_GRAD(71,23,169,151,0x401728,0x451624));
    for(int row=0;row<31;row++) {
        int y=27+4*row;
        if(!dx_clip(y,4)) continue;
        for(int j=0;j<20;j++){
            unsigned n=dx_rand(261+47*row+j);
            int x=72+9*j-4*(row&1);
            if(x<71)x=71;
            if(!dx_near(x+4,6))continue;
            int d=x-140;
            int shade=(d*d>>7)+(row<5?(5-row)*13:0);
            int warm=dx_clamp(136+(int)(n>>25)-shade,18,255);
            uint32_t clay=dx_mix(0x421c2b,0xb6442d,warm);
            dx_box(x,y,8,3,clay);
            dx_box(x,y+3,8,1,dx_mix(0x3c1522,clay,126));
            if(n&8)dx_box(x+1,y,3+(n&3),1,dx_mix(clay,0xf48443,48));
            if(n&16)hp_streak(x+1,y+2,(n>>8)%6+1,HP_BARK,98);
            if(n&256)hp_tip(x+2+n%4,y+1,n&64?HP_BARK:HP_TAWNY);
            if((n&7)==3)hp_bar(x+4,y+2,2,1,HP_UMBER);
            if(!(n&15))hp_tip(x+(n>>8)%8,y+3,HP_BARK);
        }
    }
    /* Last light and the shadow of the drooping branch at the corner. */
    hp_bar(71,27,2,138,HP_WINE);
    DX_PAINT(0,0,
        DX_WASH(74,29,3,122,0x1b1226,84),DX_WASH(78,29,1,122,0xe97441,69),
        DX_WASH(205,32,35,114,0x17162c,106));
    for(int i=0;i<106;i++){
        unsigned n=dx_rand(39+i);
        int x=(n&32)?177+n%53:76+n%34,y=32+(n>>11)%89;
        if(!dx_clip(y,4))continue;
        x+=dx_wave(s->t/16+i)/98;
        int w=4+(n>>21)%10;
        dx_wash(x,y,w,2,0x100d1f,62);
        hp_streak(x+3,y+2,w-1,HP_INK,58);
    }
    if(dx_clip(15,24)){
        hp_bar(68,18,172,14,HP_INK);hp_bar(69,18,171,1,HP_DENIM);
        hp_bar(71,17,169,1,HP_SKY); hp_bar(73,22,167,1,HP_BLUE);
        hp_bar(73,29,167,1,HP_IRON);hp_bar(73,32,167,2,HP_WINE);
        hp_bar(72,34,168,1,HP_COPPER);
        for(int x=76;x<240;x+=17){
            HP_STAMP(x,21,1,
                HP_R(0,0,6,10,INK),HP_R(0,0,5,2,PLUM),HP_R(1,1,3,7,IRON),
                HP_R(1,1,3,1,LILAC),HP_R(2,3,1,3,DENIM),HP_R(0,7,4,2,BLUE),
                HP_R(2,7,2,1,BRASS),HP_R(3,12,3,3,WINE),HP_R(11,12,4,3,WINE));
        }
    }
    if(dx_clip(143,32)){
        DX_PAINT(0,0,
            DX_GRAD(72,143,168,29,0x322334,0x20182b));
        hp_bar(72,143,168,2,HP_INK);hp_bar(73,143,167,1,HP_TAWNY);
        for(int j=0;j<20;j++){
            int x=73+j*9;
            hp_bar(x,147,8,5,j%4?HP_WINE:HP_GRAPE);
            hp_bar(x-2,153,8,5,j&1?HP_CHARCOAL:HP_PLUM);
        }
        HP_STAMP(175,147,1,
            HP_R(1,0,29,25,INK),HP_R(0,1,31,2,BARK));
        DX_PAINT(0,0,
            DX_GRAD(180,152,21,16,0xa04420,0xffb842));
        hp_radiance(186,161,16,11,HP_ORANGE,84+s->v[3]);
        for(int j=0;j<6;j++) hp_bar(179+j*4,151,1,18,HP_INK);
        HP_STAMP(188,160,1,
            HP_R(-9,-2,23,1,NIGHT),HP_R(-9,3,23,1,NIGHT),HP_R(12,-8,2,17,WINE),
            HP_R(-11,9,26,1,WINE));
    }
}
/* Each window looks into a different room. Levelling the blades from
 * bottom to top lets a single-pixel highlight catch fine tempo changes. */
static void hp_window(const Dx *s,int x,int y,int room)
{
    if(!dx_clip(y-8,58)||!dx_near(x+11,30))return;
    int upper=room<2,left=!(room&1);
    int air=s->v[3],pulse=s->meter[room];
    int heat=dx_clamp(air*3/2+97+pulse/2,0,255);
    int rise=upper?s->v[0]*28:0,blind=rise/127;
    HP_STAMP(x,y,1,
        HP_R(-2,0,27,40,WINE),HP_R(-1,0,26,39,INK),HP_R(-2,0,26,2,BARK),
        HP_R(0,1,23,2,UMBER),HP_R(-1,2,24,1,NIGHT),HP_R(1,4,21,32,CHARCOAL),
        HP_R(-2,38,27,3,NIGHT),HP_R(-2,38,26,1,BRASS),HP_R(-1,39,24,1,BARK));
    for(int k=0;k<6;k++) hp_bar(x+k*4,y,1,2,HP_MULBERRY);
    int a=x+2,b=y+4;
    uint32_t lo=dx_mix(0x202240,0xeb6f1e,heat);
    uint32_t mid=dx_mix(0x623948,0xffc24f,heat);
    dx_grad(a,b,19,32,lo,mid);
    hp_radiance(a+10,b+19,15,21,HP_ORANGE,94+air/2+pulse/3);
    hp_radiance(x+11,y+20,26,28,HP_ORANGE,air/2+pulse/4);
    /* Curtains, the side of the bookcase, lamplight on a ceiling. */
    DX_PAINT(a,b,
        DX_WASH(0,0,2,32,0x4d2031,112),DX_WASH(17,0,2,32,0x70242b,112));
    hp_streak(a,b+3,19,HP_GOLD,84);
    /* Narrow muntins shadow the ceiling. */
    for(int k=0;k<3;k++)dx_wash(a+3+k*6,b,1,14,0x622539,95);
    hp_streak(a,b+2,19,HP_WINE,83);
    hp_streak(a,b+13,19,HP_PEACH,86);
    if(room==2)for(int r=0;r<3;r++){
        HP_STAMP(a,b+r*7,1,
            HP_R(0,11,7,6,UMBER),HP_R(0,10,7,1,ORANGE));
        for(int j=0;j<3;j++)hp_bar(a+1+j*2,b+12+r*7,1,5-j%2,j==r?HP_BRASS:HP_BARK);
    }
    /* A shaded table lamp and a plant at the sash. */
    int lx=a+(left?13:5),ly=b+(room==1?24:20);
    if(room!=3){
        hp_radiance(lx,ly+2,11,13,HP_GOLD,heat+22);
        HP_STAMP(lx,b,1,
            HP_R(-4,28,8,4,PLUM),HP_R(-5,27,10,1,BARK));
        hp_bar(lx,ly,1,b+28-ly,HP_WINE);hp_bar(lx-2,b+26,5,1,HP_WINE);
        dx_quad(lx-2,ly-3,lx+2,ly-3,lx+4,ly+2,lx-4,ly+2,dx_mix(0xb8602c,0xfff9a4,heat));
        HP_STAMP(lx,ly,1,
            HP_R(-4,2,9,1,ORANGE),HP_R(-2,1,5,1,WHITE),HP_R(-1,3,3,1,LIGHT),
            HP_R(-2,-1,1,2,GOLD),HP_R(1,0,1,1,LIGHT),HP_R(-1,-2,2,3,LIGHT));
        hp_streak(lx-3,ly+4,7,HP_ORANGE,110);
        HP_STAMP(lx,b,1,
            HP_R(-3,29,1,1,TAWNY),HP_R(2,29,1,1,TAWNY));
    } else {
        /* A drawn-back curtain and a tall plant above the basement. */
        for(int j=0;j<28;j++){
            int u=a+dx_clamp((18-j)/3,0,6);
            hp_streak(a,b+j,u-a,HP_WINE,128);
            hp_tip(u,b+j,j%3?HP_TAWNY:HP_PEACH);
        }
        hp_radiance(a+8,b+23,11,18,HP_LIGHT,heat);
        HP_STAMP(a,b,1,
            HP_R(0,28,13,4,BARK),HP_R(4,24,2,4,PLUM),HP_R(6,23,2,5,UMBER),
            HP_R(9,25,2,4,CHARCOAL));
    }
    int px=a+(left?4:14),py=b+30;
    HP_STAMP(px,py,1,
        HP_R(-2,-3,5,4,WINE),HP_R(-3,-3,6,1,UMBER));
    for(int i=0;i<(left?4:8);i++){
        int u=px+(i*2+room*5)%8-3,v=py-6-(i*7+room)%(left?6:13);
        hp_rule(px,py-3,u,v,HP_INK);
        hp_bar(u-1,v-1,2+i%2,2,i&1?HP_NIGHT:HP_IVY);
        hp_tip(u-1,v-1,HP_MOSS);
    }
    dx_wash(a+1,b,1,30,0xffce8e,68);
    for(int k=0;k<6;k++)hp_streak(a+3+k/2,b+k,2,HP_FOG,55);
    HP_STAMP(a,b,1,
        HP_R(0,14,19,2,WINE),HP_R(0,14,19,1,TAWNY),HP_R(3,14,7,1,PEACH));
    hp_streak(a,b+16,19,HP_UMBER,86);
    hp_bar(a+9,b,1,15,HP_BARK);
    if(upper) {
        hp_bar(a,b,19,blind+1,HP_BARK);
        for(int k=0;k<blind;k+=3){
            HP_STAMP(a,b+k,1,
                HP_R(0,0,19,1,BRASS),HP_R(1,1,17,1,TAWNY));
        }
        hp_bar(a,b+blind,19,1,HP_APRICOT);
        hp_streak(a,b+blind,19,HP_BARK,rise%127);
        hp_streak(a,b+blind+1,19,HP_NIGHT,48+(rise%127));
        HP_STAMP(a,b+blind,1,
            HP_R(16,1,1,3,CREAM),HP_R(16,4,1,1,GOLD));
    }
    dx_wash(a,b,19,32,0x19223b,dx_clamp(72-air-pulse/2,0,127));
    hp_bar(x,y+35,1,3,HP_TAWNY);
    hp_streak(x+4,y+37,10,HP_PEACH,118);
    hp_streak(x+2,y+39,12,HP_TAWNY,93);
    HP_STAMP(x,y,1,
        HP_R(21,5,1,18,UMBER),HP_R(-1,3,1,29,WINE),HP_R(1,36,19,1,INK),
        HP_R(3,38,1,1,PEACH));
}
static void hp_lantern(const Dx *s,int x,int index)
{
    int air=s->v[3],spark=s->meter[index]+s->hit/3;
    int reach=9+air/9+spark/22;
    hp_radiance(x,110,reach,reach+7,HP_ORANGE,112+air/2+spark/3);
    for(int r=0;r<12+air/6;r++){
        int w=2+r/4;
        hp_streak(x-w,114+r,w*2,HP_ORANGE,dx_clamp(47+air-r*4,0,168));
    }
    HP_STAMP(x,109,1,
        HP_R(-1,-9,3,19,INK),HP_R(-3,-4,7,10,NIGHT),
        HP_R(-4,-5,9,2,INK),HP_R(-2,-7,5,3,INK),
        HP_R(-2,-5,4,1,BRASS),HP_R(-2,-3,5,7,ORANGE),
        HP_R(-1,-3,3,7,LIGHT),HP_R(0,-2,1,5,WHITE),
        HP_R(-2,4,5,1,BARK),HP_R(-2,6,5,1,INK),HP_R(0,8,1,1,COPPER));
    hp_radiance(x,109,8,10,HP_LIGHT,112+spark/2);
    HP_STAMP(x,0,1,
        HP_R(0,107,1,5,WHITE),HP_R(-1,101,3,1,BARK),HP_R(0,101,1,1,GOLD),
        HP_R(-4,106,1,6,INK),HP_R(4,106,1,6,INK),HP_R(1,114,1,1,BRASS));
}
static void hp_entry(const Dx *s)
{
    if(!dx_clip(70,90))return;
    /* Recess, narrow transom and pressed hood. The frame is a dull cobalt,
     * the raised mouldings reflect the lamplight and the blue sky. */
    HP_STAMP(143,100,1,
        HP_R(-15,-7,33,62,WINE),HP_R(-14,-7,30,62,INK),
        HP_R(-13,-7,27,58,IRON),HP_R(-10,-7,21,59,NIGHT),
        HP_R(-9,-6,19,5,UMBER),HP_R(-7,-6,15,4,BRASS),
        HP_R(-6,-6,2,5,WINE),HP_R(5,-6,2,5,WINE),HP_R(0,-6,1,5,WINE),
        HP_R(-15,-8,31,2,INK),HP_R(-12,-8,25,1,STEEL),
        HP_R(-16,-6,3,9,INK),HP_R(14,-6,3,9,INK),
        HP_R(-14,-1,29,3,INK),HP_R(-12,1,25,1,CLOUD),
        HP_R(-11,3,23,48,INK),HP_R(-10,4,21,46,BLUE),
        HP_R(-9,4,19,44,NIGHT),HP_R(-7,5,15,38,INK),
        HP_R(-9,6,1,36,BARK),HP_R(9,6,1,36,IRON),
        HP_R(-13,4,2,46,SLATE),HP_R(-13,7,1,41,CLOUD),
        HP_R(12,3,2,48,INK),HP_R(12,4,1,45,BARK),
        HP_R(-14,47,3,4,INK),HP_R(11,47,4,4,INK),
        HP_R(-8,40,16,1,BARK),HP_R(-4,40,9,1,BRASS),
        HP_R(-8,42,7,6,IRON),HP_R(2,42,7,6,IRON),
        HP_R(-7,43,6,5,INK),HP_R(3,43,6,5,INK));
    for(int k=-14;k<=14;k++){
        int top=84+k*k/23;
        hp_bar(143+k,top,1,94-top,HP_NIGHT);
        hp_bar(143+k,top+1,1,1,HP_DENIM);
        if(!(k&3))hp_bar(143+k,top+2,1,93-top-2,HP_IRON);
    }
    HP_STAMP(142,0,1,
        HP_L(-11,92,1,87,SLATE),HP_L(13,92,1,87,SLATE),HP_R(0,86,3,7,INK),
        HP_R(0,86,2,1,LILAC),HP_R(-12,92,26,1,IRON),HP_R(-12,93,26,1,INK),
        HP_R(-10,95,1,3,CLOUD),HP_R(11,95,1,3,BRASS),HP_R(-5,94,13,1,NIGHT),
        HP_R(-4,98,10,1,GOLD),HP_R(0,96,1,1,LIGHT),HP_R(4,97,1,1,ORANGE),
        HP_R(-2,90,1,3,BARK),HP_R(4,90,1,3,BARK));
    /* Leaded oval. The little diamond and paired leaves stay visible even
     * when the darker glass beyond the glass changes colour. */
    int heat=76+s->v[3]+s->meter[1]/3;
    DX_PAINT(0,0,
        DX_OVAL(143,122,8,17,0x573022),DX_OVAL(143,122,7,17,0xe3812a),
        DX_OVAL(143,122,6,16,0x321520));
    dx_oval(143,122,5,15,dx_mix(0xb8441c,0xffcf4a,heat));
    hp_radiance(143,121,6,15,HP_LIGHT,175);
    for(int d=-1;d<=1;d+=2) {
        hp_rule(143,109,143+5*d,122,HP_UMBER);
        hp_rule(143+5*d,122,143,135,HP_UMBER);
        hp_rule(143,113,143+3*d,122,HP_BARK);
        hp_rule(143+3*d,122,143,131,HP_BARK);
        hp_rule(143+3*d,116,143,122,HP_COPPER);
        hp_rule(143+3*d,128,143,122,HP_COPPER);
        hp_tip(143+4*d,122,HP_LIGHT);
    }
    HP_STAMP(147,0,1,
        HP_R(-4,119,1,7,GOLD),HP_R(-4,121,1,1,WHITE),HP_R(4,125,2,8,UMBER),
        HP_R(4,126,1,6,BRASS),HP_R(4,127,2,2,LIGHT),HP_R(4,127,1,1,WHITE));
    hp_lantern(s,121,1);hp_lantern(s,165,2);
}
static void hp_planter(const Dx *s,int x,int y,int size)
{
    if(!dx_clip(y-26,32))return;
    int w=size;
    dx_shade(x,y+1,w+4,2,0x100c21,147);
    dx_quad(x-w,y-10,x+w,y-10,x+w-2,y,x-w+2,y,0x341528);
    hp_bar(x-w+2,y-8,2*w-4,8,HP_UMBER);
    hp_bar(x-w+2,y-8,w,7,HP_TAWNY);
    hp_bar(x-w+3,y-8,2,5,HP_PEACH);
    hp_bar(x-w-1,y-11,2*w+2,3,HP_BARK);
    hp_bar(x-w-1,y-11,2*w,1,HP_ORANGE);
    hp_bar(x-w+2,y-10,w,1,HP_PEACH);
    for(int j=0;j<18;j++){
        unsigned n=dx_rand(j+x*11);
        int a=x-9+n%19,b=y-11-(n>>7)%11;
        a+=dx_wave(s->t/8+j)/99;
        hp_rule(x,y-11,a,b,HP_IVY);
        hp_bar(a-2,b,5,2,HP_FIR);
        hp_bar(a,b-1,3,2,j%3?HP_MOSS:HP_JADE);
        hp_tip(a-1,b-1,HP_LEAF);
        if(n&64) {
            hp_bar(a-1,b-3,3,2,j%4?HP_ROSE:HP_CREAM);
            HP_STAMP(a,b,1,
                HP_R(0,-4,1,3,APRICOT),HP_R(0,-3,1,1,LIGHT));
        }
    }
}
/* Brownstone stoop. The low stone cheek on the left supports the projecting
 * landing, with one short flight down to the curb. The black rails are set
 * into the stone at each end. */
static void hp_steps(const Dx *s)
{
    if(!dx_clip(120,61))return;
    dx_shade(137,172,53,4,0x120f22,162);
    HP_STAMP(0,151,1,
        HP_R(95,1,69,19,INK),HP_R(94,0,27,20,WINE));
    for(int i=0;i<4;i++)for(int k=0;k<4;k++){
        int x=94+k*7,y=155+i*4;
        unsigned n=dx_rand(i*15+k);
        hp_bar(x,y,6,3,n&1?HP_BARK:HP_CHARCOAL);
        hp_tip(x+1+n%4,y+1,HP_UMBER);
        if(n&16)hp_bar(x+1,y,4,1,HP_GRAPE);
    }
    /* Pale stone projects just past the face of the brick. */
    HP_STAMP(114,152,1,
        HP_R(-21,-2,74,5,INK),HP_R(-21,-2,73,3,SHALE),HP_R(-20,-1,71,1,LILAC),
        HP_R(4,-2,44,1,APRICOT),HP_R(22,-2,15,1,CREAM),HP_R(10,0,40,1,BARK),
        HP_R(-19,2,26,1,NIGHT),HP_R(-18,2,1,16,BARK),HP_R(-17,3,1,14,GRAPE));
    /* Every tread has a worn edge, the shadow under the nosing and
     * chips in the paint. The pool of light moves with Weight. */
    for(int j=0;j<5;j++){
        int y=153+j*4,x=123-j,w=41+2*j;
        hp_bar(x,y,w,4,HP_INK);
        hp_bar(x,y,w,1,HP_TAWNY);hp_bar(x+1,y+1,w-2,1,HP_BARK);
        hp_bar(x+1,y+2,w-2,2,HP_WINE);
        hp_bar(x+4,y+2,w-9,1,HP_UMBER);
        hp_bar(x+4,y+3,w-7,1,HP_CLAY);
        int r=3+s->v[1]/9;
        hp_bar(143-r,y,2*r,1,HP_PEACH);
        hp_streak(143-r,y+2,2*r-2,HP_RED,37+s->v[1]);
        hp_streak(145-r,y+3,2*r-3,HP_COPPER,50+s->v[1]/2);
        hp_bar(140+j%3,y,5,1,HP_LIGHT);
        for(int k=0;k<6;k++){
            unsigned n=dx_rand(2741+j*6+k);
            int a=x+2+n%(w-4);
            hp_tip(a,y+2,HP_BERRY);
            if(n&256)hp_bar(a,y,1+(n&1),1,HP_BARK);
            if(n&128)hp_tip(a+1,y+3,HP_UMBER);
        }
    }
    HP_STAMP(122,172,1,
        HP_R(-6,0,55,3,NIGHT),HP_R(-6,0,55,1,STEEL),HP_R(-5,1,53,1,SHALE),
        HP_R(7,0,30,1,TAWNY));
    /* Uprights, two rows of collars, curled finials and a handrail. */
    for(int k=0;k<6;k++){
        int x=97+k*5;
        HP_STAMP(x,139,1,
            HP_R(0,-7,1,19,INK),HP_R(-1,-2,3,2,INK),HP_R(0,-2,1,1,BRASS),
            HP_R(-1,8,3,2,NIGHT),HP_R(0,8,1,1,STEEL));
    }
    HP_STAMP(128,138,1,
        HP_R(-32,-6,28,3,INK),HP_R(-32,-6,28,1,APRICOT),HP_R(-31,7,26,1,INK),
        HP_R(33,-6,5,3,INK),HP_R(33,-6,5,1,BRASS));
    for(int d=-1;d<=1;d+=2){
        int x=143+21*d;
        for(int k=0;k<4;k++){
            int a=x+3*k*d,b=132+7*k;
            hp_bar(a,b,k==3?2:1,20,HP_INK);
            hp_bar(a-1,b+4,3,2,HP_INK);hp_tip(a,b+4,HP_TAWNY);
            hp_bar(a-1,b+18,3,2,HP_INK);
            if(k==3) {
                HP_STAMP(a,b,1,
                    HP_R(-1,0,4,3,INK),HP_R(0,0,2,1,PEACH),HP_R(0,-1,1,1,LILAC),
                    HP_R(-1,17,4,2,SLATE));
            }
        }
        for(int i=0;i<3;i++)hp_rule(x,132+i,x+9*d,153+i,i?HP_INK:HP_LILAC);
        hp_rule(x,144,x+9*d,165,HP_INK);
    }
    hp_planter(s,99,150,6);
    hp_planter(s,86,172,6);
    hp_planter(s,181,172,6);
}
/* The moving light is broken only by the puddles. A heavy beat brings
 * the two pools of porch light further towards the opposite curb. */
static void hp_roadbed(const Dx *s)
{
    if(!dx_clip(144,96))return;
    DX_PAINT(0,0,
        DX_GRAD(0,169,240,15,0x65505d,0x2a263c));
    hp_bar(0,178,240,3,HP_NIGHT);
    hp_bar(0,177,240,1,HP_STEEL);
    for(int i=0;i<12;i++){
        int x=i*21-5;
        HP_STAMP(x,174,1,
            HP_L(0,-4,-2,3,IRON),HP_R(0,4,15,1,STEEL));
        hp_streak(x,177,10,HP_CLOUD,118);
    }
    int weight=s->v[1],air=s->v[3];
    hp_radiance(145,176,22+weight/5,10,HP_ORANGE,83+air/2);
    if(dx_clip(169,12)){
        for(int i=0;i<50;i++){
            unsigned n=dx_rand(213+i);
            int x=n%240,y=170+(n>>11)%9;
            hp_streak(x,y,1+(n>>23)%5,n&128?HP_INK:HP_CLOUD,83);
            if((n&28)==0)hp_tip(x+2,y-1,HP_TAWNY);
        }
        for(int i=0;i<17;i++){
            int x=122+i*3;
            unsigned n=dx_rand(93+i);
            hp_streak(x,175+(n%3),2+n%5,HP_GOLD,41+weight+(n>>27));
        }
    }
    DX_PAINT(0,0,
        DX_GRAD(0,181,240,59,0x27304a,0x161427));
    int lo=s->y0<181?181:s->y0;
    for(int y=lo;y<s->y1;y++){
        int z=y-181;
        unsigned n=dx_rand(y+472);
        if(z<3)hp_streak(0,y,240,HP_INK,194-z*50);
        for(int i=0;i<10;i++){
            unsigned k=dx_rand(n+i);
            int x=k%240;
            hp_streak(x,y,2+(k>>13)%17,k&0x400?HP_INK:HP_DENIM,41+(k>>25));
        }
        for(int i=0;i<4;i++){
            unsigned k=dx_rand(n+77*i);
            int span=4+(int)(k%9)+weight/13;
            int reach=(i==0?16:6)+weight*42/127;
            int center=i==0?144:i==1?118:i==2?163:35;
            int x=center+(int)((k>>8)%9)-4;
            if(z>=reach)continue;
            hp_streak(x-span,y,span*2,HP_ORANGE,dx_clamp(28+weight/2-z,0,120));
            hp_streak(x-span/2,y,span,HP_PEACH,dx_clamp(64+air/2+weight/2-z*2,0,172));
            if((k&32) && i!=3)hp_streak(x-2,y,2+(k&7),HP_LIGHT,
                dx_clamp(76+weight+(int)(k>>26)-z*3,0,226));
            if((k&3)==0)hp_streak(x-5,y,8,HP_SLATE,114);
            if((k&13)==5)hp_streak(x+4,y,1+(k>>30),HP_CREAM,169-z*3);
        }
    }
    /* The side street reaches the wet road between two curb returns. */
    if(dx_clip(169,15)){
        for(int d=0;d<15;d++){
            int y=169+d,a=dx_clamp(15-d*3/2,0,15),b=46+d*d/16;
            dx_box(a,y,b-a,1,dx_mix(0x252237,0x27304a,d*18));
            unsigned n=dx_rand(88+y);
            hp_streak(a+2,y,1+(n&7),HP_SLATE,135);
            hp_streak(b-16,y,12,HP_DENIM,34+(n>>26));
            hp_streak(a+6+(n>>8)%19,y,4+n%8,HP_INK,115);
            if(d&2)hp_streak(31+(n>>8)%9,y,1+(n&3),HP_COPPER,89);
        }
        HP_STAMP(0,169,1,HP_L(14,0,-4,12,INK),HP_L(14,1,-2,12,SKY),
            HP_L(46,0,48,7,INK),HP_L(48,7,54,11,INK),HP_L(47,3,52,8,STEEL));
    }
    if(dx_clip(212,17)){
        HP_STAMP(67,221,1,HP_O(0,1,19,5,INK),HP_O(0,0,18,5,SLATE),
            HP_O(0,0,16,4,INK),HP_R(-10,-5,17,1,CLOUD),HP_R(10,3,4,1,STEEL));
        for(int j=0;j<4;j++)for(int k=0;k<8;k++)hp_bar(55+k*3+(j&1),218+j*2,2,1,HP_SHALE);
    }
}
/* Hang the cable and distant lamps before the tree. Only the four
 * exposed bulbs pulse with the instruments, one per meter. */
static void hp_festoons(const Dx *s,int pulse)
{
    if(!dx_clip(62,65))return;
    static const uint8_t peg[]={3,12,20,27,34,40,46,52,58,64,70};
    int x=-4,y=73,n=pulse?4:HP_COUNT(peg);
    for(int j=0;j<n;j++){
        int a=peg[j],k=a+4;
        int r=(254+s->v[2]*20)*k*(84-k)/1764;
        int b=73+25*k/84+r/127;
        if(!pulse)hp_rule(x,y,a,b,HP_INK);
        x=a;y=b;
        if(!pulse && j<4)continue;
        int cy=y+8-j/2;
        hp_bar(a,y,1,cy-y,HP_INK);
        hp_bar(a-1,cy-3,3,2,HP_NIGHT);
        int lum=s->v[3]+(pulse?s->meter[j]/2:0);
        hp_radiance(a,cy,9-j/2,10-j/2,HP_ORANGE,100+lum);
        hp_radiance(a,cy,4,5,HP_GOLD,85+lum);
        hp_bar(a-1,cy-1,j<5?3:2,j<4?4:3,HP_GOLD);
        hp_bar(a,cy-1,1,j<4?3:2,HP_WHITE);
        hp_streak(a-1,cy+2,3,HP_WHITE,r%127);
        hp_streak(a-1,cy-1,3,HP_UMBER,r%127);
    }
    if(!pulse){
        hp_rule(x,y,80,98,HP_INK);
        HP_STAMP(80,98,1,HP_R(0,-2,3,5,INK),HP_R(1,-2,2,1,TAWNY),
            HP_R(1,0,1,2,BRASS),HP_R(-2,-1,2,1,STEEL));
    }
}
/* Plane trees. Long scars follow the life of the branch, and patches of
 * pale bark face the nearest lamp. Narrow twigs extend beyond the crown. */
typedef struct { uint8_t x,y,a,b,r,t; } hp_branch;
static void hp_limbs(void)
{
    static const hp_branch wood[]={
        {62,173,57,153,10,7},{57,153,52,125,7,7},{52,125,50,105,7,6},
        {50,105,41,81,6,6},{41,81,36,52,6,4},{36,52,41,35,4,4},
        {41,35,55,15,4,3},{55,15,66,0,3,3},
        {44,89,25,70,4,3},{25,70,6,54,3,2},{6,54,0,32,2,1},
        {30,75,26,54,2,1},{26,54,31,30,1,0},
        {42,41,33,25,3,2},{33,25,15,7,2,1},{19,12,2,6,1,0},
        {55,16,53,2,2,1},{37,51,54,38,2,1},{54,38,60,16,1,1},
        {50,115,59,85,4,3},{59,85,65,59,3,2},{65,59,63,35,2,1},
        {63,35,84,10,1,1},{84,10,93,0,1,0},
        {58,86,50,61,1,1},{63,75,75,59,1,1},
        {219,173,215,158,10,8},{215,158,217,125,8,7},{217,125,216,94,7,7},
        {216,94,212,75,7,6},{212,75,209,48,6,5},{209,48,194,28,5,4},
        {194,28,191,7,4,4},{191,7,187,0,4,3},
        {212,70,199,51,4,3},{199,51,181,36,3,2},{181,36,174,21,2,1},
        {174,21,146,13,1,1},{155,16,149,0,1,0},
        {212,74,220,46,4,3},{220,46,230,31,3,2},{230,31,237,7,2,2},
        {215,98,231,75,5,4},{231,75,241,61,4,3},
        {221,86,222,65,2,1},{231,76,241,43,2,1},
        {195,32,202,22,2,2},{202,22,206,0,2,1},
        {183,38,156,30,1,1},{156,30,143,18,1,0}
    };
    for(unsigned i=0;i<HP_COUNT(wood);i++){
        const hp_branch *p=wood+i;
        int h=p->y-p->b;
        if(!dx_clip(p->b,h+1))continue;
        int dir=p->x<100?1:-1;
        int top=dx_clamp(dx_y0,p->b,p->y+1),bottom=dx_clamp(dx_y1,p->b,p->y+1);
        for(int y=top;y<bottom;y++){
            int u=p->y-y;
            int x=p->x+(p->a-p->x)*u/h;
            int r=p->r+(p->t-p->r)*u/h;
            unsigned n=dx_rand((y>>2)+35*i);
            int scar=(n&7)<4;
            int w=r+(r>4 && n&8);
            hp_bar(x-w,y,2*w+1,1,HP_INK);
            if(r>1){
                hp_bar(x-r+1,y,2*r-1,1,HP_CHARCOAL);
                hp_bar(x-r/2+dir,y,r,1,HP_PLUM);
                hp_bar(x-dir*r/2-1,y,r/2,1,HP_NIGHT);
                hp_tip(x+dir*(r-1),y,scar?HP_BARK:HP_BRASS);
                if(r>3) {
                    int j=x+dir*(r-2-(int)((n>>5)%3));
                    hp_bar(j,y,1+(n&1),1,scar?HP_TAWNY:HP_LIMB);
                    if(n&128)hp_tip(x+dir*(r-3),y,HP_BRASS);
                    if((n&35)==3){
                        hp_bar(j,y,2,1,HP_BRASS);
                        hp_tip(x+dir*(r-3),y,HP_PEACH);
                    }
                    hp_tip(x-dir*(r-2),y,n&16?HP_SHALE:HP_INK);
                    if(n&4)hp_tip(x+dir*r,y,HP_COPPER);
                }
            }
        }
    }
    /* Fine amber light reaches the inside of the lower forks. */
    HP_STAMP(115,96,1,
        HP_L(-59,6,-69,-20,BRASS),HP_L(-69,-21,-76,-47,BARK),
        HP_L(-57,-5,-53,-15,COPPER),HP_L(-55,44,-51,61,COPPER),
        HP_L(-51,61,-46,75,BRASS),HP_L(-62,66,-67,75,NIGHT),HP_L(-60,-56,-44,-65,INK),
        HP_L(-44,-65,-34,-77,INK),HP_L(-88,-21,-113,-29,INK),
        HP_L(-112,-29,-115,-37,INK),HP_L(95,25,94,49,BRASS),HP_L(94,49,95,63,COPPER),
        HP_L(95,63,89,77,BARK),HP_L(105,66,116,77,NIGHT),HP_L(100,-1,102,-22,BARK),
        HP_L(102,-22,104,-37,TAWNY),HP_L(81,-43,57,-53,INK),HP_L(57,-53,42,-52,INK),
        HP_L(56,-53,48,-39,INK));
}
/* No leaf sprites. Irregular strokes fan out from each split, with a
 * shaded understorey, warm crest and occasional glint at the outer tip. */
typedef struct {int16_t x; uint8_t y,r,light;} hp_spray;
static void hp_clump(const Dx *s,const hp_spray *v,int count)
{
    static const uint32_t shade[]={0x0c1a27,0x111f2b,0x143333,0x264832,
        0x506331,0x71812e,0xada72c,0xebc247};
    for(int j=0;j<count;j++){
        int x=v[j].x,y=v[j].y,r=v[j].r,h=r*3/5,light=v[j].light;
        if(!dx_clip(y-h-6,h*2+13)||!dx_near(x,r*4/3+9))continue;
        unsigned seed=1539u*j+x+107*y;
        int wind=dx_wave(s->t/8+x)/90;
        /* Four tiered sprays grow from a fork, not a circular canopy. */
        for(int k=0;k<6;k++){
            unsigned n=dx_rand(seed+k);
            int a=x+(int)(n%(r*2))-r,b=y+(int)((n>>12)%(2*h))-h;
            int side=k&1?1:-1;
            hp_rule(x,y+1,a,b,HP_FIR);
            int len=r/3+2;
            if(!dx_clip(b-5,13)) continue;
            for(int i=0;i<len;i++){
                unsigned q=dx_rand(n+i);
                int u=a+side*i,vv=b+(int)((q>>8)%6)-3;
                if(i+3>=len)u+=wind;
                int hot=(int)((q>>13)&3)+light-(b>y?2:0);
                int t=dx_clamp(hot,0,5);
                if(!dx_clip(vv-2,6))continue;
                dx_box(u-1,vv,4,2+(q&1),shade[t>>1]);
                dx_box(u,vv-1,2,2,shade[t]);
                if(q&128){
                    dx_px(u+side,vv-2,shade[t+2]);
                    if(t>=4)dx_px(u,vv-1,shade[t+1]);
                }
                if(!(q&3))dx_px(u-side,vv+3,shade[t+1]);
            }
        }
    }
}
static void hp_trees(const Dx *s)
{
    static const hp_spray far[]={
        {12,36,12,1},{29,38,12,1},{20,54,15,1},{11,65,12,0},
        {53,52,18,1},{30,61,15,1},{56,72,14,1},{66,92,12,0},
        {51,79,14,0},{57,102,10,1},{64,118,6,1},{65,137,6,1},
        {187,25,18,2},{211,20,21,1},{231,35,14,2},{230,58,18,1}
    };
    static const hp_spray near[]={
        {-3,5,19,2},{12,5,19,1},{29,7,18,2},{43,1,19,3},
        {23,21,16,3},{5,23,18,1},{3,35,11,1},{27,36,11,2},
        {78,6,17,2},{95,0,18,2},{111,9,14,2},{123,2,11,3},
        {52,24,11,1},{59,13,13,2},{68,28,12,3},{78,36,9,2},
        {45,46,9,1},{57,51,9,2},{25,59,7,1},{10,62,7,1},
        {139,6,14,1},{145,19,12,2},{164,13,18,3},{180,4,18,2},
        {205,8,17,2},{222,3,19,1},{239,17,20,3},{206,25,15,2},
        {231,41,15,3},{190,32,10,2},{171,32,13,3},{154,41,10,3},
        {147,48,7,2},{197,49,12,1},{216,52,11,1},{232,62,14,3},
        {207,69,10,2},{222,73,9,3},{237,85,9,2},{201,117,9,2},
        {198,135,9,2},{206,142,7,1},{198,104,6,1},
        {131,3,15,2},{113,1,12,1},{165,32,12,3},{72,0,10,2},
        {219,0,13,3},{215,18,11,3},{193,38,10,2},{211,61,9,2},
        {34,19,10,3},{72,32,10,2},{54,60,9,1},{66,72,10,1}
    };
    if(!dx_clip(0,178))return;
    hp_clump(s,far,HP_COUNT(far));
    DX_PAINT(0,0,
        DX_SHADE(62,173,18,3,0x100c1c,170),DX_SHADE(219,172,20,3,0x100c1c,183));
    hp_limbs();
    /* Thin roots and a few damp leaves at the edge of the tree pits. */
    for(int k=0;k<2;k++){
        int x=k?219:62,d=k?-1:1;
        HP_STAMP(x,173,d,HP_L(-5,-5,-11,1,INK),HP_L(-4,-4,-10,1,PLUM),
            HP_L(4,-6,10,1,BARK),HP_L(10,1,17,1,NIGHT),HP_L(7,-2,12,1,TAWNY),
            HP_R(0,1,8,1,INK),HP_R(-4,0,3,1,PLUM));
        for(int i=0;i<18;i++){
            unsigned n=dx_rand(134+k*20+i);
            int a=x-18+n%37,b=171+(n>>6)%6;
            hp_bar(a,b,1+(n&1),1,n&16?HP_VINE:HP_BARK);
            if(n&8)hp_tip(a,b-1,HP_OLIVE);
        }
    }
    hp_clump(s,near,HP_COUNT(near));
}
/* Each half-bar opens a possible arrival. Keep the bit that admitted the
 * car for its full six beats, including across the end of the phrase. */
static int hp_road(int t,int weight)
{
    static const uint8_t threshold[]={
          1,115,  0, 79,103,  0, 45,121,
          0, 88,109,  0, 96,  0, 26,106,
         73,  0, 92,118,  0,125, 54,100,
         84,112,  0, 65,127,  0,123,  0
    };
    int bits=0;
    for(int i=0;i<3;i++){
        int n=threshold[((t>>7)-i)&31];
        if(n && weight>=n)bits|=1<<i;
    }
    return bits;
}
static void hp_wheel(int x,int y,int spin)
{
    if(!dx_clip(y-7,15))return;
    DX_PAINT(x,y,
        DX_DISC(0,0,7,0x0b0b19),DX_DISC(0,0,5,0x211d33),DX_DISC(0,0,4,0x6a7192),
        DX_DISC(0,0,3,0x22243e));
    for(int j=0;j<5;j++){
        int a=x+dx_wave(spin+j*13)*3/120,b=y-dx_wave(spin+j*13+16)*3/120;
        hp_rule(x,y,a,b,b>y?HP_STEEL:HP_CLOUD);
    }
    hp_bar(x-1,y-1,2,2,HP_STEEL);
    hp_tip(x-1,y-1,HP_FOG);hp_bar(x-1,y-4,3,1,HP_APRICOT);
    hp_bar(x-2,y+4,3,1,HP_SLATE);
}
/* The passing wagon, the work truck and the pale compact share a chassis.
 * Lit windows slide in the side glass, and headlamps pick out the wet curb. */
static void hp_car(const Dx *s,int x,int type,int spin)
{
    /* The tail reflection reaches seven pixels left of the car.
     * Keep the original departure at x=243 even for a full width. */
    if(x>242 || x>=dx_x1+7 || x<dx_x0-98)return;
    int moving=s->playing,truck=type==1;
    int y=161,back=truck?28:type?11:4;
    static const uint32_t paint[][4]={
        {0x131327,0x242c4d,0x344570,0x6381a5},
        {0x1f1726,0x4d2231,0x863334,0xe67a48},
        {0x282337,0x53465b,0x8d8190,0xd2b8ad}
    };
    const uint32_t *p=paint[type];
    dx_shade(x+38,192,42,4,0x0b0a18,196);
    /* The moving lights and dark reflection are two rows apart. */
    for(int k=0;k<19 && k+191<dx_y1;k++){
        if(k+193<dx_y0)continue;
        int j=(int)(dx_rand(k)%9)-4;
        hp_streak(x+6+j,193+k,66,HP_INK,115-5*k);
        hp_streak(x+11+j,193+k,8,HP_INK,151-6*k);
        hp_streak(x+57-j,193+k,10,HP_INK,151-6*k);
        if(moving){
            hp_streak(x+71-j,191+k,12,HP_ORANGE,172-7*k);
            hp_streak(x+75-j,191+k,4,HP_LIGHT,207-10*k);
            hp_streak(x+1+j,191+k,8,HP_RED,143-7*k);
        }
    }
    /* The score strip sees only reflections. The strip above the
     * road sees the tall roofs, but no glass, wheels or headlights. */
    if(dx_y0>192)return;
    if(dx_y1>y){
        hp_bar(x+2,y+12,74,13,HP_INK);
        hp_bar(x+7,y+23,61,4,HP_INK);
        /* Green-blue dusk and two reflected porches under the roof. */
        dx_quad(x+back,y+12,x+back+6,y+1,x+44,y+1,x+61,y+12,p[0]);
        hp_bar(x+back+6,y,37-back,1,HP_STEEL);
        hp_bar(x+back+8,y,13,1,HP_SKY);
        for(int k=0;k<9;k++){
            int a=x+back+7-k/2,b=x+43+k*3/2;
            dx_box(a,y+3+k,b-a,1,k<4?0x45597e:0x2d3e5b);
            if(k==2 || k==3)hp_streak(a+1,y+3+k,b-a-2,HP_SKY,126);
            if(k>3)hp_bar(b-7,y+3+k,4,1,HP_SLATE);
            hp_bar(x+43+k,y+2+k,2,1,HP_INK);
            if(k<7)hp_tip(x+43+k,y+3+k,HP_CLOUD);
            for(int i=0;i<3;i++){
                int m=x+((185+23*i-x+(k>>2))&63);
                if(m>=a && m+3<b)hp_streak(m,y+3+k,i+1,HP_PEACH,180-k*11);
            }
        }
        /* Two dark seats sit behind the moving reflections. */
        HP_STAMP(x,y,1,HP_R(34,6,4,5,BLUE),HP_R(33,7,6,4,NIGHT),
            HP_R(35,6,2,1,SLATE),HP_R(40,10,5,1,NIGHT),
            HP_L(45,10,47,9,PLUM),HP_L(46,6,49,8,CLOUD));
    }
    if(!truck){
        hp_bar(x+21,y+7,5,4,HP_NIGHT);
        hp_bar(x+22,y+6,3,1,HP_SLATE);
        hp_bar(x+29,y+2,3,10,HP_INK);
        hp_bar(x+28,y+3,1,8,HP_SLATE);
        if(type==0){
            hp_rule(x+15,y+1,x+13,y+11,HP_INK);
            hp_bar(x+6,y-2,38,1,HP_INK);
            hp_bar(x+8,y-2,17,1,HP_STEEL);
            hp_bar(x+12,y-1,2,2,HP_NIGHT);hp_bar(x+39,y-1,2,2,HP_NIGHT);
        }
    } else {
        HP_STAMP(x,y,1,HP_R(2,-2,2,16,INK),HP_R(3,-1,1,10,SLATE),
            HP_R(28,-2,2,16,INK),HP_R(29,0,1,10,STEEL),HP_R(44,-2,2,3,INK),
            HP_R(-1,-5,60,3,BERRY),HP_R(-1,-5,60,1,COPPER),HP_R(-1,-3,60,1,UMBER),
            HP_R(2,8,28,4,PLUM),HP_R(0,10,30,3,IRON),HP_R(1,10,27,1,STEEL));
        for(int k=0;k<10;k++)hp_bar(x+2+6*k,y-4,2,2,HP_NIGHT);
    }
    if(dx_y1<=y)return;
    /* Sill, door handles, a bumper, side mirror and the lit front corner. */
    dx_box(x+1,y+12,72,10,p[2]); dx_box(x+2,y+18,73,5,p[1]);
    dx_box(x+2,y+21,72,3,p[0]); dx_box(x+1,y+12,65,1,p[3]);
    dx_box(x+2,y+14,63,1,p[1]); dx_box(x+2,y+18,66,1,p[2]);
    hp_streak(x+4,y+13,18,HP_FOG,108);
    hp_streak(x+42,y+13,29,HP_FOG,108);
    hp_streak(x+23,y+19,23,HP_NIGHT,114);
    hp_streak(x+7,y+16,7,HP_INK,86);
    for(int k=0;k<6;k++){
        int a=x+5+((119-x+k*11)&63),u=1+((71-x)&3);
        hp_streak(a,y+13,u,HP_APRICOT,122);
        hp_streak(a+1,y+15,u+1,HP_PEACH,74);
        hp_streak(a+1,y+16,u,HP_PEACH,76);
        hp_streak(a,y+18,u+1,HP_LILAC,113);
    }
    for(int i=0;i<2;i++){
        int m=30+i*20;
        dx_box(x+m,y+13,1,10,p[0]);
        hp_bar(x+m-6,y+15,4,1,HP_NIGHT);
        hp_bar(x+m-6,y+14,3,1,HP_CLOUD);
    }
    HP_STAMP(x,y,1,
        HP_R(4,11,48,1,NIGHT),HP_R(5,12,33,1,CLOUD),HP_R(51,11,5,1,SLATE),
        HP_R(47,9,5,3,INK),HP_R(47,9,4,1,STEEL),HP_R(53,12,9,1,SKY),
        HP_R(58,11,7,1,STEEL),HP_R(64,12,7,1,CLOUD),
        HP_R(32,18,10,1,SLATE),HP_R(26,20,13,1,NIGHT),
        HP_R(71,14,4,5,INK),HP_R(67,14,7,3,BRASS),HP_R(68,14,5,1,LIGHT),
        HP_R(75,17,2,4,INK),HP_R(74,17,2,1,SLATE),HP_R(70,20,8,3,INK),
        HP_R(71,20,6,1,CLOUD),HP_R(1,13,4,5,UMBER),HP_R(1,14,3,2,RED),
        HP_R(1,17,4,1,COPPER),HP_R(-1,20,9,4,INK),HP_R(0,20,6,1,STEEL),
        HP_R(20,22,34,1,SLATE),HP_R(28,23,20,1,BLUE));
    for(int k=0;k<2;k++){
        int q=x+15+46*k;
        hp_bar(q-5,y+17,11,1,HP_SLATE);
        hp_bar(q-3,y+16,7,1,HP_STEEL);
        hp_rule(q-6,y+19,q-4,y+17,HP_STEEL);
        hp_tip(q-6,y+19,HP_CLOUD);
        hp_streak(q+1,y+16,3,HP_PEACH,127);
        hp_wheel(q,y+24,spin);
    }
    if(moving){
        hp_radiance(x+3,y+15,8,7,HP_RED,188);
        hp_bar(x+1,y+14,3,1,HP_APRICOT);
        hp_radiance(x+78,y+16,18,10,HP_GOLD,126+s->v[1]/2);
        hp_radiance(x+72,y+15,9,7,HP_LIGHT,234);
        hp_bar(x+68,y+14,6,2,HP_WHITE);
        hp_bar(x+68,y+16,6,1,HP_GOLD);
        hp_bar(x+71,y+20,4,1,HP_LIGHT);
        hp_streak(x-7,y+15,8,HP_RED,93);
    }
}
enum { HP_ROAD_END=212 };
static void hp_traffic(const Dx *s)
{
    if(!dx_clip(156,HP_ROAD_END-156))return;
    if(!s->playing){
        hp_car(s,58,0,0);hp_car(s,190,1,0);
        return;
    }
    int t=s->t,bits=s->road<0?hp_road(t,s->v[1]):s->road;
    for(int k=2;k>=0;k--)if(bits&(1<<k)){
        int slot=((t>>7)-k)&31,age=(t&127)+128*k;
        int x=age*15/16-96;
        hp_car(s,x,slot==6 || slot==22 || slot==9?1:(slot&3?2:0),x*3/2);
    }
}
/* A sparrow visits every eight bars. Downstrokes carry the pulse, and
 * the entrance is independent of the page change. */
static void hp_wing(int x,int y,int d,int frame,int far)
{
    /* Shoulder, wrist, first and last primaries, trailing edge. */
    static const int8_t pose[][8]={
        {-3,-6,-11,-15,-11,-7,-5,-3},
        {-4,-5,-16,-10,-14,-3,-6,-1},
        {-4, 0,-17, -3,-14, 4,-6, 2},
        {-3, 4,-12,  8, -9,11,-5, 5},
        { 1, 5, -4, 13, -6,10,-3, 4},
        { 0, 3, -8,  9, -8, 6,-4, 2},
        {-1,-3, -9,  2, -7, 4,-5, 0},
        {-2,-5,-10, -8, -9,-4,-4,-1}
    };
    const int8_t *p=pose[frame&7];
    int x1=x+d*p[0],y1=y+p[1];
    int x2=x+d*p[2],y2=y+p[3];
    int x3=x+d*p[4],y3=y+p[5];
    int x4=x+d*p[6],y4=y+p[7];
    dx_quad(x,y,x1,y1,x2,y2,x3,y3,far?0x1b1626:0x191425);
    dx_quad(x,y,x1,y1,x3,y3,x4,y4,far?0x372639:0x685063);
    for(int k=0;k<4;k++){
        int a=x2+(x3-x2)*k/3,b=y2+(y3-y2)*k/3;
        hp_rule(x1,y1,a,b,far?HP_PLUM:k?HP_SHALE:HP_CLOUD);
        hp_tip(a,b,far?HP_NIGHT:HP_INK);
    }
    hp_rule(x,y,x1,y1,far?HP_SHALE:HP_CREAM);
    if(!far) {
        hp_rule(x-d,y,x1-d,y1+1,HP_TAWNY);
        hp_rule(x1-d,y1,x4,y4,HP_APRICOT);
        hp_rule(x-2*d,y,x4,y4,HP_BARK);
    }
}
static void hp_sparrow(const Dx *s)
{
    int t=s->t&2047;
    if(t>=800 && t<1024)return;
    int x=134,y=150,d=1,walk=-1,hop=0,bow=0,fly=0,spread=0,peck=0;
    if(t<128){
        if(t>=68 && t<100)peck=dx_wave(t-68)*8/127;
    } else if(t<256){
        walk=t-128;
    } else if(t<320){
        x=146;d=t<286?1:-1;
        bow=dx_clamp((t-305)/5,0,2);
    } else if(t<448){
        int u=(t-320)&63;
        d=-1;x=146-9*((t-320)/64)-dx_clamp((u*9+23)/48,0,9);
        hop=u<48?u*(48-u)/75:0;
        bow=u>=48?2-(u-48)/6:0;
    } else if(t<608){
        x=128;d=-1;
        if(t>=474 && t<506)peck=dx_wave(t-474)*8/127;
        bow=dx_clamp((t-586)/6,0,3);
    } else if(t<800){
        int u=t-608;
        d=-1;x=128-u*(u+152)/420;y=150-u*(300-u)/192;
        fly=1;spread=dx_clamp(4-u/5,0,4);
    } else if(t<1248){
        int u=1248-t;
        x=105-u*(u+160)/685;y=132-u*(300-u)/198;
        fly=1;spread=dx_clamp(5-u/6,0,4);
    } else if(t<1304){
        x=105;y=132;bow=dx_clamp(3-(t-1248)/7,0,3);
    } else if(t<1432){
        x=105;y=132;walk=t-1304;
    } else if(t<1504){
        x=117;y=132;
        bow=dx_clamp((t-1486)/5,0,3);
    } else if(t<1600){
        int u=t-1504;
        x=117+(11*u+48)/96;
        y=132+u*18/96-u*(96-u)/173;
        fly=1;spread=dx_clamp(4-(u<48?u:96-u)/5,0,4);
    } else if(t<1664){
        x=128;bow=dx_clamp(3-(t-1600)/7,0,3);
    } else if(t<1728){
        x=128;walk=t-1664;
    } else if(t<1792){
        int u=t-1728;
        hop=u<48?u*(48-u)/94:0;
        bow=u>=48?2-(u-48)/6:0;
    } else if(t>=1870 && t<1902)peck=dx_wave(t-1870)*8/127;
    int phase=(walk<0?0:walk&31);
    if(walk>=0)x+=(walk*3+16)/32;
    int a=x,b=y-7-hop+bow+peck/4-(phase>=9&&phase<=22);
    if(!dx_clip(b-18,35) || a<-18)return;
    if(!fly)dx_shade(x,y,7-hop/3,1,0x100c1b,151-hop*12);
    /* On alternate eighths, the weight stays on the planted foot while
     * the free foot starts behind it, comes through and then touches down. */
    for(int k=0;k<2;k++){
        int q=k?1:-1,ankle=x+q,ground=y-hop,lift=0;
        if(fly){
            ankle=x+d*(q+spread-3);ground=b+3+spread;
        } else if(walk>=0){
            int plant=((walk>>5)&1)==k;
            if(plant)ankle=x+2-(phase*3+16)/32;
            else {
                ankle=x-1+(phase*3+16)/32;
                lift=phase>5&&phase<27?2:1;
            }
        } else if(hop){
            ankle=x+q*2-d;lift=hop/4;
        }
        hp_rule(x+d*q,b+2,ankle,ground-lift,HP_INK);
        hp_rule(x+d*q,b+3,ankle,ground-lift-1,HP_BRASS);
        hp_rule(ankle-d,ground-lift,ankle+2*d,ground-lift,HP_INK);
        hp_tip(ankle,ground-lift-1,HP_BRASS);
        hp_tip(ankle+d,ground-lift-1,HP_PEACH);
    }
    int frame=(t/5)&7;
    if(t>=276 && t<298){
        /* Turn through a foreshortened pose before hopping back. */
        HP_STAMP(a,b,d,
            HP_O(0,0,5,5,INK),HP_O(0,0,4,4,BARK),HP_O(0,0,3,4,PEACH),
            HP_R(-2,1,5,3,CREAM),HP_R(-4,-2,1,4,BRASS),HP_R(4,-2,1,4,BRASS),
            HP_O(0,-5,4,4,INK),HP_R(-2,-8,5,1,APRICOT),
            HP_R(-3,-7,6,2,TAWNY),HP_R(-3,-4,7,2,CREAM),
            HP_R(-2,-5,1,1,WHITE),HP_R(2,-5,1,1,WHITE),
            HP_R(-1,-4,3,1,COPPER),HP_R(0,-3,1,1,ORANGE),
            HP_R(-1,-2,3,2,PLUM));
        return;
    }
    if(fly)hp_wing(a+d,b-1,-d,frame+1,1);
    int tail=b-1+dx_wave(t/2)/99-peck/2+(fly?2:0);
    for(int j=0;j<3;j++)
        hp_rule(a-4*d,b+j-1,a-(11-j)*d,tail+j,j?HP_PLUM:HP_LILAC);
    hp_tip(a-10*d,tail,HP_CREAM);
    /* A chestnut back, the black bib, cream belly and wing bars. */
    HP_STAMP(a,b,d,
        HP_O(0,0,6,4,INK),HP_O(0,0,5,3,TAWNY),
        HP_O(2,0,4,3,PEACH),HP_R(4,-2,2,4,CREAM),
        HP_R(1,2,4,1,CREAM),HP_R(-2,3,5,1,APRICOT),
        HP_R(-4,2,3,1,BRASS),HP_R(-1,-5,5,2,BARK),
        HP_R(-1,3,5,1,CREAM),HP_R(3,2,2,1,WHITE));
    if(!fly){
        HP_STAMP(a,b,d,HP_O(-2,-1,5,3,NIGHT),HP_R(-6,-2,7,2,BARK),
            HP_L(-6,-2,-2,-4,BRASS),HP_R(-4,-2,4,1,LIGHT),HP_R(-1,-1,2,1,TAWNY),
            HP_R(-5,0,4,1,CLOUD),HP_L(-7,0,-5,-1,STEEL),HP_R(-4,1,3,1,PLUM));
    }
    int look=fly?2:(walk>=0 || hop?1:0),chirp=s->hit>48 || ((t+72)&255)<11;
    int head=a+d*(4+peck/2+look),eye=b-(fly?2:5)+peck-(chirp&&!peck);
    HP_STAMP(head,eye,d,
        HP_O(0,0,4,4,INK),HP_R(-2,-3,5,1,BRASS),HP_R(-3,-2,6,2,TAWNY),
        HP_R(-2,-3,3,1,CLOUD),HP_R(0,-2,3,1,PEACH),
        HP_R(-2,-4,4,1,CLOUD),HP_L(-3,-3,-4,-1,BRASS),HP_R(2,-2,1,1,CREAM),
        HP_R(-3,0,6,2,INK),HP_R(-2,1,3,2,CREAM),HP_R(-2,-1,2,1,BRASS),HP_R(-3,1,2,1,PEACH),
        HP_R(2,2,2,2,NIGHT),HP_R(3,0,4,1,PEACH),HP_R(4,1,2,1,COPPER));
    if((t+19)%153>6 || fly){
        hp_tip(head+d,eye-1,HP_INK);hp_tip(head+d,eye+1,HP_INK);
        hp_tip(head+d,eye,HP_WHITE);
    }
    if(chirp)hp_rule(head+4*d,eye+2,head+5*d,eye+3,HP_GOLD);
    if(fly)hp_wing(a,b,d,frame,0);
}
static void dx_homeporter(const Dx *s)
{
    if(dx_still(s)) {
        hp_sky(s);hp_side(s);hp_house(s);
        hp_window(s,100,44,0);hp_window(s,165,44,1);
        hp_window(s,91,98,2);hp_window(s,177,98,3);
        hp_entry(s);hp_roadbed(s);hp_steps(s);hp_festoons(s,0);hp_trees(s);
    }
    if(!dx_live(s))return;
    hp_festoons(s,1);
    hp_traffic(s);
    hp_sparrow(s);
}
#undef HP_R
#undef HP_O
#undef HP_L
#undef HP_C
#undef HP_STAMP
#undef HP_COUNT
