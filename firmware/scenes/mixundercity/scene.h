/* SPDX-License-Identifier: GPL-3.0-only */
/* The route plate. The four ceramic locators always sit at the printed
 * volume. Live sound illuminates a second strip under the enamel. */
#define UM_BOX DX_BOX
#define UM_LINE DX_LINE
#define UM_OVAL DX_OVAL
#define UM_QUAD DX_QUAD
#define UM_TILT DX_TILT
#define UM_GLOW DX_GLOW
#define UM_PAINT(...) DX_PAINT(0,0,__VA_ARGS__)

static int um_left(int i,int y)
{
    static const uint8_t bends[][3]={{53,53,22},{95,66,23},{133,89,20},{165,107,14}};
    const uint8_t *b=bends[i];
    return b[0]-dx_clamp(y-b[1],0,b[2]);
}

static void um_chart(void)
{
    /* The east and west banks, a few squares, fine lines of the blocks
     * and two older avenues which cut across the grid. */
    static const uint8_t parks[][4]={
        {17,39,14,8},{36,23,9,15},{77,35,10,10},{61,48,12,6},{118,47,7,22},
        {122,53,8,12},{15,107,6,17},{98,92,7,7},{107,74,8,8},{109,118,7,11},
        {86,111,7,6},{100,124,5,6},{29,147,9,9},{63,161,7,12},{166,132,9,12},
        {95,135,11,16},{41,184,18,5},{159,75,8,6},{22,113,5,8}
    };
    if(!dx_clip(0,193))return;
    DX_PAINT(0,0,
        DX_GRAD(0,0,190,193,0x975338,0xefab65),DX_GLOW(85,111,154,127,0xffebaf,202),
        DX_GLOW(153,71,73,107,0x718c7d,115));
    for(unsigned i=0;i<sizeof parks/sizeof parks[0];i++) {
        const uint8_t *p=parks[i];
        dx_wash(p[0],p[1],p[2],p[3],0x686e37,103);
    }
    for(int x=12;x<185;x+=6){
        unsigned r=dx_rand(x);
        int t=x<54?64:32;
        dx_wash(x,t+(r&15),1,163-(int)(r>>5&15),0x665344,x%24?44:69);
        if(!(r&3))dx_wash(x+3,68+(r>>7&31),1,24,0x825c44,41);
    }
    for(int j=2;j<31;j++) {
        int y=j*6;
        int end=y+(121-y)/6;
        int w=(j<12 || j>26)?28:8;
        int offset=(dx_rand(j)&15);
        dx_line(9+w,y,185-offset,end,j%4?0xc1925c:0xb67f50);
        if(j%4==0)dx_line(9+w,y+1,185-offset,end+1,0xf4c987);
    }
    UM_PAINT(
        UM_LINE(12,150,134,37,0xb78660),
        UM_LINE(12,151,134,38,0xf7d695),
        UM_LINE(17,47,149,134,0xb8875f),
        UM_LINE(16,47,148,134,0xf5c989),
        UM_LINE(39,189,168,64,0xba9164),
        UM_LINE(40,190,169,65,0xffd69a)
    );
    /* A switchback in the northern reach, and the long bend south
     * to the docks. The old piers read as teeth in the west bank. */
    for(int y=4;y<194;y++) {
        if(!dx_clip(y,1) || (y>70 && y<88))continue;
        int south=y>=88;
        int x=south?136+dx_clamp(124-y,0,40)+dx_wave(y/2+3)/21:
            88-y-dx_clamp(y-32,0,16)+dx_wave(y)/18;
        int w=south?10+(y-88)/18:6;
        dx_box(x-1,y,w+2,1,0xb19770);
        dx_box(x,y,w,1,south?0x596d72:0x655f57);
        if(y%4==0)dx_box(x-1,y,4,1,0xb49c75);
        if(y%7==0)dx_box(x+3,y,2,1,0x958d6d);
        for(int k=y&3;k<w;k+=4)dx_px(x+k,y,0x857768);
    }
}

static uint32_t um_ink(int i)
{
    /* Blue, amber, red and forest green: the glass in Hudson in subway colors. */
    static const uint32_t paint[]={0x183983,0xc8690a,0xc0181e,0x137022};
    return paint[i];
}

static void um_route(const Dx *s,int i,int live)
{
    int mute=s->mute>>i&1,m=mute||!live?0:s->meter[i];
    if(live && (!m || !dx_clip(165-m,m+18)))return;
    int top=5+11*um_left(i,0)/64,base=192-um_left(i,192)/18;
    if(!dx_clip(top,base-top+1))return;
    uint32_t color=um_ink(i);
    uint32_t ink=mute?dx_mix(0x594942,color,56):color;
    uint32_t edge=dx_mix(ink,0x0d0f28,112);
    static const uint32_t light[]={0x288ee6,0xffab1a,0xff4a28,0x3cc83c};
    uint32_t fire=light[i];
    int start=dx_clamp(s->y0,top,base),end=dx_clamp(s->y1,top,base);
    for(int y=start;y<end;y++) {
        if(live && (y<=175-m || y>=176))continue;
        int x=um_left(i,y),r=3+(x!=um_left(i,y-1));
        int lit=m && y>175-m && y<176;
        dx_box(x-r,y,r*2+1,1,edge);
        dx_box(x-r+1,y,r*2-1,1,ink);
        if(lit){
            int q=(y+(s->t>>1)+7*i)&31;
            dx_box(x-r+1,y,r*2-1,1,fire);
            if(q<14 || y<=178-m)dx_box(x-1,y,3,1,
                q<6 || y<=178-m?0xffffd5:dx_mix(fire,0xffefb7,128));
        }
    }
    if(m){
        int peak=176-m;
        dx_glow(um_left(i,peak),peak,9,10,fire,131);
    }
    for(int y=172;y>top+3;y-=12){
        if(!dx_clip(y-3,7) || (live && y<172-m))continue;
        int x=um_left(i,y);
        unsigned r=dx_rand(631*i+y);
        int w=5+(r&3);
        dx_box(x+6,y-1,w,2,0x29243a);
        if(r&8)dx_box(x+6,y+2,w-3,1,0x634446);
        uint32_t hole=mute?0x948371:m&&y>175-m?0xfff6b5:0xf7c790;
        dx_box(x-3,y-1,7,3,0x211628);
        dx_box(x-2,y-2,5,5,0x211628);
        dx_box(x-1,y-3,3,7,0x211628);
        dx_box(x-2,y-1,5,3,hole);
        dx_box(x-1,y-2,3,5,hole);
    }
}

static void um_pearl(const Dx *s,int i)
{
    int y=172-s->v[i],x=um_left(i,y);
    int mute=s->mute>>i&1,picked=s->focus==i;
    if(!dx_clip(y-22,45))return;
    uint32_t c=um_ink(i);
    int power=mute?0:s->meter[i];
    dx_glow(x,y,20,21,mute?0x1a1727:0xffb541,mute?83:91+power);
    dx_disc(x+1,y+1,8,0x482338);
    dx_disc(x,y,8,picked?0xffe484:0x23142a);
    dx_disc(x,y,7,mute?0x735c58:c);
    dx_disc(x,y,6,mute?0x2b2539:0xffb737);
    dx_disc(x,y,5,mute?0x63586a:0xffef9f);
    dx_disc(x,y-1,5,mute?0x514c61:0xffffff);
    dx_box(x-3,y-4,3,1,mute?0xaa9696:0xffffff);
    dx_px(x-4,y-3,0xffe9b5);
    if(!mute)dx_glow(x,y,10,10,0xfffbc7,73+power/2);
}


/* Rolled edges of the sign, reflecting three station lamps. */
static uint32_t um_bronze(int q)
{
    int z=q-32;
    if(q>58)z=q>128?q-148:q-108;
    int gleam=dx_clamp(238-z*z*5,0,236);
    return dx_mix(0x533239,q>132?0x78d9cb:0xfdaa44,gleam);
}
static void um_edge(int x,int y,uint32_t c,unsigned r)
{
    dx_box(x,y,1,13,0x150f20);
    dx_box(x,y+1,1,10,c);
    dx_box(x,y+2,1,1,dx_mix(c,0xffc973,112));
    dx_box(x,y+9,1,1,dx_mix(c,0xffe8ab,77));
    dx_box(x,y+10,1,1,0x361b2d);
    dx_px(x,y+4+(r&3),dx_mix(c,r&8?0xffdb83:0x200f1d,64));
}
static void um_fastener(int x,int y)
{
    DX_PAINT(x-1,y-1,
        DX_DISC(1,1,2,0x1a1427),DX_BOX(0,0,3,3,0x856152),DX_BOX(0,0,2,1,0xffc679),
        DX_LINE(0,2,2,0,0x281525));
}
static void um_case(void)
{
    if(dx_clip(0,42) || dx_clip(176,64))for(int x=0;x<190;x++){
        int a=5+x*11/64,b=192-x/18;
        unsigned r=dx_rand(860+x);
        uint32_t c=um_bronze(x);
        int crack=x%11==1;
        uint32_t enamel=dx_mix(0xc08149,0xd39c62,(dx_rand(x/11)&127)+(r&31));
        uint32_t tile=crack?0x371f2c:enamel;
        uint32_t jade=crack?0x142226:dx_mix(0x0d313b,0x157771,r&31);
        if(dx_clip(0,42)){
            dx_box(x,0,1,a,tile);
            dx_box(x,a-22,1,11,jade);
            DX_PAINT(x,a-32,
                DX_PX(0,0,0x412331),DX_PX(0,9,0x4e2e2d));
            if(r&4)dx_px(x,a-18,0x22514b);
            um_edge(x,a-12,c,r);
            DX_PAINT(x,a,
                DX_BOX(0,1,1,1,0x764532),DX_WASH(0,2,1,3,0x351326,77));
        }
        if(dx_clip(176,64)) {
            dx_box(x,b,1,62,tile);
            dx_box(x,b+9,1,13,jade);
            DX_PAINT(x,b,
                DX_BOX(0,13,1,4,0x0d252b),DX_PX(0,22,0x47262b),DX_PX(0,34,0x43272c));
            if(r&8)dx_px(x,b+23,0xe2ae71);
            if((r&63)<11)dx_box(x,b+24+(r>>16&3),1,1+(r>>11&3),0x955232);
            if(x%11==2)dx_box(x,b+24,1,9,0xe2a95c);
            um_edge(x,b,c,r>>6);
            DX_PAINT(x,b-4,
                DX_BOX(0,3,1,1,0xffbe6f),DX_WASH(0,0,1,3,0xf57627,68));
        }
    }
    for(int i=0;i<2;i++) {
        int x=i?180:0;
        DX_PAINT(x,0,
            DX_BOX(0,0,10,199,0x1b1425),DX_BOX(1,0,7,199,0x613334),
            DX_BOX(2,0,1,199,0x916142),DX_BOX(7,0,1,199,0x9e603b));
        for(int j=0;j<46;j++){
            unsigned r=dx_rand(j+227);
            dx_wash(x+2+(r&3),r%190,1,1+(r>>9&7),0xd88a4f,59);
        }
    }
    for(int i=0;i<3;i++){
        int x=i==0?6:i==1?109:184;
        um_fastener(x,11*x/64);
        um_fastener(x,198-x/18);
    }
}

static void um_glass(void)
{
    if(!dx_clip(0,207))return;
    for(int i=0;i<7;i++){
        dx_wash(10+i,9+i/5,1,182-i/7,0x321d2c,78-11*i);
        dx_wash(179-i,37,1,145,0x432032,73-10*i);
    }
    for(int j=0;j<470;j++){
        unsigned r=dx_rand(j+195);
        int x=r%179+5,y=22+(r>>10)%161;
        dx_wash(x,y,1+(r>>22&1),1,(r&64)?0xffefb6:0x412a26,55);
        if(j%53==0)dx_line(x,y,x+7,y-8,0xffd798);
    }
    UM_PAINT(
        UM_GLOW(147,42,44,16,0x4fffee,121),
        UM_GLOW(38,17,27,23,0xff971d,179),
        UM_GLOW(40,19,10,13,0xffef9a,180),
        UM_GLOW(29,196,16,10,0xff9626,125),
        UM_GLOW(9,115,12,34,0xffae4e,155),
        UM_GLOW(174,91,18,21,0xffa833,156),
        UM_GLOW(31,181,37,15,0xff8c2d,101)
    );
    for(int j=0;j<43;j++){
        int x=133+j,y=34+j/5;
        int light=224-j*3;
        dx_wash(x,y,1,2,0xb7fffa,light);
        dx_wash(x-3,y+4,1,3,0xa1fcff,light);
        dx_wash(x-2,y+5,1,1,0xffffff,134-j*2);
    }
    for(int j=0;j<24;j++) {
        unsigned r=dx_rand(130+j);
        int x=8+(r&3),y=72+(r>>7&63);
        dx_wash(x-3,y,1+(r>>13&3),1+(r>>17&3),0xffbe62,121);
        dx_wash(185-x/2,2*y-115,1,1+(r>>18&7),0xffad57,89);
    }
    for(int j=0;j<3;j++) {
        int x=j==0?19:j==1?159:12,y=j==0?33:j==1?99:172;
        DX_PAINT(x,y-17,
            DX_LINE(0,17,22,0,0xfed484),DX_LINE(3,21,15,10,0xffe4aa));
    }
}


/* Across the wet platform, a little of the last silver car in the light
 * of a chipped enamel pendant. Amber and red catch in its ribbed sides. */
static void um_station(const Dx *s)
{
    dx_box(190,0,50,240,0x120d20);
    if(dx_clip(0,123)){
        for(int j=0;j<5;j++){
            int y=41+j*18;
            DX_PAINT(0,y-10,
                DX_LINE(192,10,239,0,0x462237),DX_LINE(192,11,239,1,0x392136),
                DX_LINE(192,18,239,8,0x22162e));
        }
        UM_PAINT(
            UM_LINE(210,93,239,86,0x517a77),
            UM_LINE(210,92,239,85,0x9ac89c),
            UM_LINE(210,91,239,84,0xf4ffc9),
            UM_GLOW(225,89,31,9,0x53f8ca,115),
            UM_BOX(220,0,3,34,0x402133),
            UM_BOX(220,0,1,27,0x8d4237),
            UM_BOX(219,9,5,3,0x682835),
            UM_BOX(217,27,9,12,0x742635),
            UM_BOX(218,28,6,2,0xd95535),
            UM_OVAL(221,48,15,15,0x861d30),
            UM_OVAL(217,47,11,13,0xb0312a),
            UM_OVAL(213,46,5,9,0xd44424),
            UM_BOX(205,49,31,14,0x1f1224),
            UM_BOX(206,53,30,9,0x100c1f),
            UM_LINE(206,46,232,43,0x89222b),
            UM_BOX(216,37,2,4,0xa9462a),
            UM_BOX(223,40,1,6,0xb93b2b),
            UM_BOX(209,41,2,1,0x7e1f2a),
            UM_BOX(226,44,3,2,0x431830),
            UM_BOX(227,41,1,3,0x581931),
            UM_TILT(221,51,17,5,-2,0x361020),
            UM_TILT(221,52,15,4,-2,0xff782d),
            UM_TILT(221,52,13,3,-2,0xffb34e),
            UM_TILT(221,51,7,2,-1,0xfffbbb),
            UM_BOX(211,39,2,5,0xff8d42),
            UM_GLOW(220,56,33,25,0xff6723,101),
            UM_GLOW(221,51,11,6,0xffec7c,121)
        );
    }
    if(dx_clip(102,76)){
        for(int x=194;x<240;x++) {
            int y=114-(x-194)/8,d=x-224;
            int f=dx_clamp(221-d*d*2,0,221);
            uint32_t side=dx_mix(0x705861,0xffaf5b,f);
            dx_box(x,y,1,47,side);
            DX_PAINT(x,y,
                DX_BOX(0,2,1,1,0x301629),DX_BOX(0,5,1,1,0x31182c));
            dx_px(x,y+4,dx_mix(0x99604b,0xffed98,f));
            dx_px(x,y+7,dx_mix(0xc39571,0xfde99d,f));
            for(int j=0;j<5;j++){
                int a=145+j*3+(x-194)/19;
                dx_px(x,a,dx_mix(0x966b60,0xffd184,f));
                dx_px(x,a+1,dx_mix(0x281629,0x874129,f));
            }
            dx_box(x,160+(x-194)/11,1,6,0x0e0c18);
        }
        UM_PAINT(
            UM_BOX(195,120,14,36,0x4c2c35),
            UM_BOX(197,121,1,34,0xbc8855),
            UM_BOX(208,121,1,35,0xb58259),
            UM_BOX(203,121,1,35,0x1e1126),
            UM_BOX(198,146,4,1,0xd78b5b),
            UM_BOX(204,146,4,1,0xd78b5b)
        );
        for(int i=0;i<4;i++){
            int x=i<2?198+i*6:213+(i-2)*18,w=i<2?4:15,y=124-i;
            dx_box(x-1,y-1,w+2,22,0xca8762);
            dx_box(x,y,w,20,0x100c1d);
            dx_box(x,y,w,1,0x592f32);
            dx_box(x+1,y+2,w-2,1,0xfca345);
            dx_box(x+1,y+3,1,13,0x462231);
            if(i<2)continue;
            dx_box(x,y+6,w,1,0x9b5c3b);
            DX_PAINT(x,y,
                DX_BOX(3,2,4,1,0xfff48b),DX_BOX(8,9,1,10,0x40243a),
                DX_LINE(7,7,3,14,0x552a36),DX_BOX(2,17,10,1,0x482334),
                DX_BOX(4,2,6,1,0xffd071));
        }
        DX_PAINT(0,0,
            DX_DISC(211,148,2,0x341527),DX_BOX(210,147,3,3,0xee3226),
            DX_PX(210,147,0xffd17a),DX_GLOW(222,118,14,13,0xff9d33,142),
            DX_GLOW(227,147,15,10,0xf2aa66,65));
    }
    if(!dx_clip(164,76))return;
    DX_PAINT(0,0,
        DX_GRAD(194,166,46,74,0x572934,0x23172b));
    for(int y=166;y<240;y++){
        unsigned r=dx_rand(y+77);
        int a=222+(int)(r%5)-2,b=dx_wave(s->t/4+y*11)/96;
        dx_wash(a-4,y,10,1,0xff873c,36+(r&63));
        dx_wash(a-2+b,y,5,1,0xffcc66,43+(r&127));
        dx_wash(a-11,y,4+(r&3),1,0xf52624,61+(r&63));
        if((r&3)==0)dx_box(a,y,1+(r>>5&3),1,0xffdb86);
    }
    for(int y=180;y<240;y+=15)dx_line(194,y,239,y+5,0x231023);
    for(int x=194;x<240;x++){
        int y=166+(x-194)/8;
        DX_PAINT(x,y,
            DX_BOX(0,0,1,6,0xea8121),DX_PX(0,0,0xffc348));
        dx_px(x,y+2+(x&1),0x954324);
        dx_px(x,y+5,0xac5024);
    }
}

static void um_column(void)
{
    UM_PAINT(
        UM_BOX(189,0,6,240,0x0e1627),
        UM_BOX(190,0,4,240,0x164141),
        UM_BOX(191,0,1,240,0x486453)
    );
    for(int i=0;i<12;i++){
        int y=31+i*18;
        DX_PAINT(0,y-1,
            DX_DISC(192,1,2,0x131021),DX_BOX(191,0,2,2,0x744539),
            DX_PX(191,0,0xf6a861));
    }
    if(!dx_clip(0,34))return;
    for(int y=0;y<33;y++){
        int w=8+(32-y)*(32-y)/59;
        dx_box(183,y,w,1,0x412137);
        dx_box(185,y,w-4,1,0x9f6241);
        DX_PAINT(w,y,
            DX_BOX(179,0,1,1,0xf5bb6f),DX_BOX(177,0,1,1,0x593531));
        DX_PAINT(w/2,y,
            DX_PX(184,0,0x593531),DX_PX(183,0,0xe1a25d));
    }
    DX_PAINT(0,0,
        DX_BOX(181,24,15,4,0x3e2030),DX_BOX(181,25,15,1,0xf2a85c));
}


/* The ledge with a folded bag, a paper cup and three tokens. */
static void um_ledge(void)
{
    if(!dx_clip(199,41))return;
    for(int x=0;x<169;x++){
        int y=229-x/9;
        unsigned r=dx_rand(379+x);
        uint32_t c=um_bronze(x);
        int d=x>159?x-159:0;
        dx_box(x,y+d/2,1,23-d,0x160e21);
        dx_box(x,y+d/2,1,15-d/2,dx_mix(c,0x381e31,109));
        dx_box(x,y+16,1,5-d/3,c);
        dx_px(x,y+15,dx_mix(c,0xffdb95,174));
        dx_px(x,y+17,0x482138);
        for(int j=0;j<2;j++)dx_px(x,y+4+(r>>(4*j)&7),c);
    }
    dx_oval(63,232,16,3,0x2e1725);
    for(int j=0;j<24;j++) {
        int w=9-j/8;
        dx_box(62-w,207+j,2*w+1,1,0x6d3a36);
        dx_box(64-w,207+j,w+3,1,0xd78850);
        dx_box(64,207+j,w-3,1,0xf8af63);
        if(j>6&&j<12)dx_box(63-w,207+j,w*2,1,0x0b5d60);
    }
    UM_PAINT(
        UM_OVAL(62,231,7,1,0x8d4d43),
        UM_OVAL(62,209,11,3,0x59333c),
        UM_OVAL(62,207,11,3,0xeab673),
        UM_OVAL(62,205,10,3,0xffcb8e),
        UM_OVAL(62,205,8,2,0x955137),
        UM_BOX(63,204,5,1,0x3a2131),
        UM_BOX(67,213,1,15,0xf9b770),
        UM_BOX(57,214,1,14,0x95533b),
        UM_BOX(55,212,14,1,0x46263b),
        UM_BOX(57,213,13,1,0xffd89e),
        UM_BOX(58,216,5,2,0x0c3842),
        UM_BOX(62,219,6,1,0xea9252),
        UM_BOX(65,221,1,8,0xffcf75),
        UM_BOX(55,208,14,1,0x9a5941),
        UM_OVAL(25,237,23,2,0x2e1427),
        UM_QUAD(8,216,42,212,50,233,4,237,0x6e2c27),
        UM_QUAD(8,216,28,209,47,214,34,226,0xa55631),
        UM_QUAD(8,216,28,209,30,210,25,222,0xec8740),
        UM_QUAD(34,226,47,214,51,230,40,236,0xce6a29),
        UM_QUAD(34,226,40,236,31,232,8,216,0xeb8e3d),
        UM_QUAD(9,218,25,229,8,233,5,235,0x3c1721),
        UM_QUAD(44,217,48,221,50,230,42,225,0x793431),
        UM_QUAD(24,222,31,211,33,213,35,225,0x883426),
        UM_QUAD(34,226,40,219,44,218,39,233,0xda7436),
        UM_QUAD(8,235,23,229,33,230,16,236,0x983a22),
        UM_LINE(10,216,32,225,0xffb953),
        UM_LINE(39,233,44,219,0x9d3c24),
        UM_LINE(30,210,46,214,0xeca64a)
    );
    for(int i=0;i<3;i++){
        int x=92+i*7,y=227+dx_wave(i*22)/35;
        DX_PAINT(x-2,y-2,
            DX_OVAL(2,3,5,2,0x4f2225),DX_OVAL(2,2,5,2,0xc27b37),DX_OVAL(2,2,3,1,0x6d412f),
            DX_BOX(0,0,4,1,0xffdf86));
    }
}

static void dx_mixundercity(const Dx *s)
{
    if(dx_still(s)) {
        dx_box(0,0,240,240,0x161225);
        um_chart();
        for(int i=0;i<4;i++)um_route(s,i,0);
        um_case();
        um_glass();
        um_station(s);
        um_column();
        um_ledge();
    }
    if(!dx_live(s))return;
    dx_glow(211,148,7,7,0xff211d,122+s->hit/2);
    for(int i=0;i<4;i++)um_route(s,i,1);
    for(int i=0;i<4;i++)um_pearl(s,i);
}

#undef UM_BOX
#undef UM_LINE
#undef UM_OVAL
#undef UM_QUAD
#undef UM_TILT
#undef UM_GLOW
#undef UM_PAINT
