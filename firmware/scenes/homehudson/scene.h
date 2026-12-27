/* SPDX-License-Identifier: GPL-3.0-only */
/* HUDSON. Dusk on the gravel drive. Coordinates are in the glass, even
 * when only one strip is present. Every shadow follows the same clock. */

static int hh_abs(int x) { return x<0?-x:x; }

/* A row of distant spires, then long bare trunks crossing the light.
 * Draw only the portions of the stand above or beside the rooftops. */
static void hh_woods(const Dx *s)
{
    if (!dx_clip(0,142)) return;
    DX_PAINT(0,0,
        DX_GRAD(0,0,240,129,0x3d6381,0x9cb7be));
    int air=s->v[3],draft=dx_wave(s->t>>5)/16;
    for (int layer=0;layer<2;layer++) {
        int step=layer?17:11;
        for(int i=-6;i<248;i+=step) {
            unsigned h=dx_rand(8731+i+layer*4);
            int x=i+(int)(h%7);
            int y=layer?-20+(int)((h>>9)%19):-17+(int)((h>>9)%41);
            int bottom=x<70 || x>188?121:x<121?51:69;
            int d=(int)((h>>15)%11)-5;
            uint32_t ink=dx_mix(layer?0x2d4d63:0x597b97,
                                layer?0x50748c:0x7598af,h>>24);
            if(!dx_clip(y-10,bottom-y+21)||!dx_near(x,24+layer*6))continue;
            int w=1+layer*2;
            for(int k=0;k<w;k++)dx_line(x+k,y,x+d+k,bottom,ink);
            for (int k=y+3;k<bottom;k+=layer?9:6) {
                if(!dx_clip(k-9,16))continue;
                int a=x+d*(k-y)/(bottom-y);
                for(int dir=-1;dir<=1;dir+=2) {
                    unsigned z=dx_rand(k*431+h+dir);
                    int len=dx_clamp((k-y)/3,1,layer?16:10)+(int)(z%6);
                    int b=k+(int)((z>>9)&3);
                    dx_line(a,b+2,a+dir*len,b-2,ink);
                    for(int j=1;j<=len;j+=2) {
                        int u=a+dir*j,v=b+1-j*4/len;
                        int l=(z>>(j&15))&3;
                        if (l)dx_box(u-1,v-l,3,l+1,ink);
                        if (l&1)dx_px(u+dir,v-l-2,ink);
                    }
                }
            }
        }
    }
    dx_glow(114+draft,49,117,61,0xaacde0,32+air);
    for(int j=0;j<13;j++){
        int x=30+(j*37)%166;
        unsigned r=dx_rand(438+j);
        int d=(int)((r>>7)&7)-4;
        uint32_t ink=dx_mix(0x345772,0x7091a4,35+(r&127));
        dx_line(x,-2,x+d,68,ink);
        if(j%3)dx_line(x+1,-2,x+1+d,68,ink);
        for(int i=0;i<7;i++){
            int a=x+d*i/6,b=(int)((r>>(i*3))&7)+i*10;
            int dir=(i+j)%2?-1:1;
            int k=a+dir*(6+i%3);
            dx_line(a,b,k,b-6,ink);
            dx_line(k,b-6,k+dir*4,b-7,ink);
            dx_px(k-dir,b-8,ink);
            dx_px(k+dir*2,b-9,ink);
        }
    }
    for(int i=0;i<2;i++) {
        int x=i?212:33;
        dx_glow(x,86,44,55,0x91bed2,32+air/3);
        dx_grad(i?197:0,116,43,13,0x334d5c,0x151f28);
    }
}
/* Charred, vertical cedar under a folded steel cap. */
static void hh_boards(int x,int y,int w,int h,int light)
{
    if (!dx_clip(y,h)) return;
    dx_box(x,y,w,h,0x0a101c);
    for (int i=1;i<w-2;i+=3) {
        unsigned z=dx_rand(i+x*7);
        uint32_t color=dx_mix(0x0b101c,0x475572,light+(z&31));
        dx_box(x+i,y,2,h,color);
        dx_box(x+i,y,1,h,dx_mix(color,0x6f8593,39));
        for (int j=0;j<4;j++)
            dx_wash(x+i+(j&1),y+((z>>(j*5))&31)%(h-3),1,2,0x090d18,75);
    }
    dx_wash(x,y,w,4,0x020611,149);
    dx_wash(x,y+4,w,3,0x070b15,74);
    dx_box(x+1,y,1,h,0x455467);
}
static void hh_eave(int x,int y,int w)
{
    dx_box(x,y,w,6,0x070a16);
    dx_box(x,y,w,1,0x7087a0);
    dx_box(x+1,y+1,w-2,2,0x182337);
    dx_box(x+2,y+1,w-4,1,0x344359);
    dx_box(x+3,y+5,w-6,2,0x0a0d19);
    for(int i=2;i<w-3;i+=12){
        DX_PAINT(x+i,y,
            DX_BOX(0,1,1,2,0x111522),DX_PX(1,1,0x51677e),DX_BOX(4,5,5,1,0x1d1a23));
    }
}
static void hh_pendant(int x,int y,int cord,int pulse)
{
    dx_box(x,y,1,cord,0x3e1b26);
    y+=cord;
    dx_glow(x,y+1,14,12,0xffb533,143+pulse/3);
    DX_PAINT(x-3,y-1,
        DX_BOX(1,0,5,3,0x6b3024),DX_BOX(0,1,7,2,0xf28d22),DX_BOX(1,1,5,2,0xffe788),
        DX_BOX(0,3,7,1,0xffc34b),DX_BOX(2,2,3,3,0xfff8c0));
    dx_glow(x,y+2,7,6,0xffdb59,86+pulse/2);
    dx_box(x-1,y+2,3,1,0xfffee2);
}
static void hh_sprig(int x,int y,int height,uint32_t ink)
{
    for (int i=0;i<6;i++) {
        int a=x+(int[]){-5,-3,1,4,5,2}[i];
        int b=y-height+(int[]){4,1,0,2,6,4}[i];
        dx_line(x,y,a,b,ink);
        dx_box(a-1,b,3,2,ink);
        dx_px(a-1,b-1,0xf8b037);
    }
    DX_PAINT(x-3,y-1,
        DX_BOX(1,0,5,3,0x682527),DX_BOX(0,0,7,1,0x451925));
}
/* Separate pools of incandescent light behind the three bays. */
static void hh_room(int x,int y,int w,int h)
{
    dx_box(x-2,y-2,w+4,h+4,0x050816);
    dx_grad(x,y,w,h,0x80301e,0xe05920);
    dx_grad(x+1,y+4,w-2,h-5,0xf9a22c,0xc65422);
    dx_glow(x+w/2,y+h*3/5,w/2,h*2/5,0xffcf57,205);
    dx_box(x+1,y,w-2,2,0x371621);
    for(int i=-1;i<=1;i++) {
        int a=x+w/2+(w/3)*i;
        dx_line(a-2*i,y+4,a,y,0x612126);
        dx_line(a-2*i+1,y+4,a+1,y,0x984022);
    }
    dx_box(x,y+5,w,1,0x732824);
    dx_box(x,y+6,w,1,0xffb748);
    dx_box(x+3,y+7,1,h-9,0xe78122);
    dx_box(x+w-6,y+6,2,h-7,0xa64a22);
    dx_box(x+1,y+h-3,w-2,2,0x8c3525);
}
static void hh_rooms(const Dx *s)
{
    if (!dx_clip(49,95)) return;
    /* The high bay. A reading light, an exposed rafter and books. */
    hh_room(69,52,27,76);
    DX_PAINT(0,0,
        DX_BOX(69,77,27,6,0x351a24),DX_BOX(69,78,27,1,0x9d4c26),
        DX_BOX(71,82,24,1,0xf6982e),DX_LINE(85,53,92,65,0x723020),
        DX_LINE(86,53,93,65,0x983923),DX_LINE(84,53,91,65,0xffbe52),
        DX_BOX(72,73,13,2,0x682523),DX_BOX(74,74,1,4,0x2c1922),DX_BOX(80,74,1,3,0x571625),
        DX_BOX(73,70,2,3,0x9a4025),DX_BOX(73,70,2,1,0xffefb1),DX_PX(75,71,0xffd56d),
        DX_BOX(76,70,4,2,0xe3a742));
    hh_pendant(89,53,14,s->meter[0]);
    for(int i=0;i<3;i++) {
        int y=88+i*6;
        for(int k=0;k<7;k++){
            int h=2+dx_rand(23*i+k)%3;
            dx_box(70+k,y-h,1,h,(uint32_t[]){0x52202b,0xa9391c,0xffca5e,0x793227}[(k+i)&3]);
        }
        dx_box(69,y,9,1,0x5e2322);
    }
    hh_sprig(88,98,10,0x401d1f);
    DX_PAINT(0,0,
        DX_BOX(80,100,15,2,0x65212c),DX_BOX(87,102,2,8,0x802527));
    /* The shadow under each tread stops short of the stile. */
    hh_room(112,71,29,59);
    DX_PAINT(0,0,
        DX_BOX(114,78,9,10,0x6f2724),DX_BOX(115,79,7,8,0xf8ad47),
        DX_RING(118,83,3,3,0x94371d),DX_BOX(114,90,10,3,0x8b291d),
        DX_LINE(113,90,123,88,0xf4b445));
    for(int j=0;j<6;j++) {
        DX_PAINT(0,j*3,
            DX_BOX(113,93,10,2,0x712022),DX_BOX(113,93,9,1,0x9c3d20));
        dx_line(123+j*3,91+j*3,123+j*3,98+j*2,0x933528);
        dx_px(124+j*3,91+j*3,0xffdb7d);
    }
    DX_PAINT(0,0,
        DX_LINE(123,90,140,106,0x823526),DX_BOX(133,77,7,10,0x9a3820),
        DX_BOX(134,78,5,8,0xee9022),DX_BOX(133,87,8,2,0x70202c),
        DX_BOX(136,80,2,5,0xe7bd72));
    /* The kitchen table beneath the corner glass and a scarlet sofa. */
    hh_room(169,71,28,60);
    DX_PAINT(0,0,
        DX_BOX(171,78,7,12,0xa44420),DX_BOX(172,79,5,10,0xe98928),
        DX_BOX(172,80,3,4,0xffc454),DX_BOX(169,95,27,3,0x431425),
        DX_BOX(169,95,26,1,0x6f3122));
    hh_sprig(190,93,10,0x401921);
    hh_pendant(179,72,14,s->meter[1]);
    DX_PAINT(0,0,
        DX_BOX(171,116,24,2,0x591c25),DX_BOX(173,118,1,9,0x511224),
        DX_BOX(187,118,1,8,0x511224),DX_BOX(172,113,3,3,0x954719),DX_PX(172,113,0xffde83),
        DX_BOX(189,107,5,8,0x873424),DX_BOX(190,108,3,6,0xe98629),
        DX_BOX(191,109,2,2,0xffc357));
    hh_pendant(183,98,9,s->meter[2]);
    DX_PAINT(0,0,
        DX_BOX(178,120,17,7,0x682139),DX_BOX(180,119,12,5,0xa72a29),
        DX_BOX(180,119,12,1,0xf85b29),DX_BOX(182,120,4,3,0xef923f),
        DX_BOX(180,121,2,2,0xf6cc69),DX_BOX(191,118,4,6,0x64222b),
        DX_BOX(175,124,8,2,0x411327),DX_BOX(176,126,1,4,0x482129));
}
/* A pair of pleated linen drapes is drawn from the sides of each room.
 * Fractional edges matter at this scale. Pleats retain the window light. */
static void hh_drapes(int x,int y,int w,int h,int v)
{
    if(!dx_clip(y,h)) return;
    for(int side=0;side<2;++side){
        int n=side?w/2:(w+1)/2;
        int travel=128+(n-1)*v*128/127;
        for(int i=0;i<n && i*128<travel;i++){
            int a=side?x+w-1-i:x+i;
            int phase=(travel-i*128)/4;
            int tone=dx_wave(phase/2);
            uint32_t c=dx_mix(0x762038,0xffc263,129+tone*7/8);
            int alpha=dx_clamp(2*(travel-i*128),0,220);
            dx_wash(a,y,1,h-1,c,alpha);
            dx_wash(a,y+1,1,2,0x71191d,alpha/3);
            dx_wash(a,y+h-3,1,1,0xffefc2,alpha/2);
            dx_wash(a,y+h-2,1,1,0x71312f,alpha/2);
            if(i>1 && i*128+128>=travel)dx_wash(a,y,1,h-3,0x722736,alpha*2/3);
        }
    }
}
/* Thin reflections in the glass. Oblique strips catch the cold sky. */
static void hh_panes(int x,int y,int w,int h,int seam)
{
    if(!dx_clip(y-1,h+3))return;
    for(int j=0;j<3;j++) {
        int u=x+(j==0?0:j==1?w/3:w*2/3);
        for(int k=0;k<5;++k)
            dx_wash(u+1+k,y+1,1,(h-7)/3-k+(j==0?3:1),0xbdd7ea,k==1?32:13);
        dx_wash(u+2,y+2,1,h-3,0xffedb6,28);
        for(int k=0;k<7;k++){
            int a=u+1+k,b=y+9+(j%2)*5-k;
            if(k!=2 && k!=4)dx_wash(a,b,1,2,0xaac9de,41);
            if(k%3)dx_px(a,b+12,0xffc261);
        }
        dx_wash(u,y+h-6,w/3,5,0x1b1731,45);
    }
    for(int i=0;i<=3;++i) {
        int a=x+i*(w+1)/3-1;
        dx_box(a,y,1,h,0x201523);
        dx_wash(a+1,y,1,h,0x642223,110);
        dx_wash(a-1,y+3,1,h-5,0xffcf6c,85);
        if(i==0 || i==3)dx_box(a+(i?1:-1),y,1,h,0x070a13);
    }
    dx_box(x-1,seam,w+2,2,0x1a1321);
    dx_box(x-1,seam-1,w+2,1,0x6f2a24);
    dx_box(x+2,seam+1,w/3-3,1,0x422a2a);
    dx_box(x,y-1,w,2,0x140e1c);
    dx_box(x-1,y+h-1,w+2,2,0x120f21);
    dx_wash(x,y+1,w,2,0x080913,98);
}
static void hh_step(int x,int y,int w)
{
    dx_box(x,y,w,4,0x0a0f1e);
    dx_box(x+1,y,w-2,2,0x464457);
    dx_box(x+2,y+1,w-3,1,0xb48c78);
    dx_wash(x+2,y+2,w-3,1,0x435067,134);
    for(int i=6;i<w;i+=13)dx_box(x+i,y,1,2,0x2a2635);
    DX_PAINT(0,y,
        DX_WASH(116,0,17,1,0xe08127,158),DX_WASH(118,1,13,1,0xffcf58,158));
}
static void hh_smoke(const Dx *s)
{
    if(!dx_clip(0,36))return;
    for(int j=0;j<18;j++){
        int i=((s->t>>2)+j*37)&127;
        int x=126+i/14+dx_wave((s->t>>3)+i/3)*i/2300;
        int y=35-i/4;
        dx_wash(x,y,3+i/12,y==35?1:2,0xc7dce7,77-i*3/5);
    }
}
static void hh_house(const Dx *s)
{
    if (!dx_clip(4,142)) return;
    int air=s->v[3],v=s->v[0];
    if (dx_clip(4,50)) {
        DX_PAINT(0,0,
            DX_BOX(125,37,6,10,0x0e111e),DX_BOX(125,38,2,7,0x414864),
            DX_BOX(127,40,3,5,0x1a263b),DX_BOX(123,36,10,3,0x0c1221),
            DX_BOX(123,36,10,1,0x627f8e));
    }
    if (!dx_clip(32,114))return;
    hh_boards(46,65,25,64,102);
    hh_boards(64,50,75,78,69);
    hh_boards(98,51,35,16,152);
    hh_boards(102,70,100,62,86);
    DX_PAINT(0,0,
        DX_BOX(135,52,4,13,0x080b14),DX_BOX(101,69,4,65,0x0d1426),
        DX_BOX(102,71,1,58,0x354056),DX_BOX(44,64,21,2,0x070c13),
        DX_BOX(44,63,21,1,0x647987),DX_BOX(98,71,2,60,0x0b0a12),
        DX_BOX(141,72,3,59,0x130f17),DX_BOX(166,71,2,60,0x0c0f18),
        DX_BOX(199,69,3,62,0x040910),DX_BOX(201,71,1,54,0x475666));
    hh_rooms(s);
    hh_drapes(69,53,27,46,v);
    hh_drapes(112,72,29,36,v);
    hh_drapes(169,71,28,59,v);
    hh_panes(69,53,27,74,77);
    hh_panes(112,72,29,58,90);
    hh_panes(169,72,28,59,95);
    DX_PAINT(0,0,
        DX_BOX(67,99,30,2,0x231422),DX_BOX(67,101,30,1,0x0c111b),
        DX_BOX(110,109,32,22,0x090c16),DX_BOX(113,111,26,19,0x753429),
        DX_BOX(113,112,26,17,0xba5a29),DX_BOX(118,110,15,22,0x211222),
        DX_BOX(119,111,13,20,0x913427),DX_GRAD(120,112,10,18,0xffdf98,0xdf936c),
        DX_BOX(128,112,2,18,0xaf5842),DX_BOX(120,113,2,16,0x9a4635),
        DX_BOX(120,119,2,6,0x281423),DX_BOX(120,119,1,5,0xffc956),
        DX_BOX(124,113,1,16,0xffdec8),DX_BOX(114,114,2,13,0xdf8b37),
        DX_BOX(116,111,1,18,0x46242b),DX_BOX(133,117,1,12,0x592325),
        DX_BOX(136,125,2,3,0xf4b657),DX_BOX(118,129,14,1,0x422435),
        DX_BOX(132,110,1,20,0x441322),DX_BOX(111,107,30,3,0x110e1a),
        DX_BOX(111,108,30,1,0x422431),DX_BOX(169,108,28,2,0x211628),
        DX_BOX(169,107,28,1,0x6c3927));
    hh_eave(57,45,86);
    hh_eave(94,64,116);
    /* A round porch sconce and a narrow gallery by the corner glass. */
    dx_box(133,110,6,3,0x492327);
    int glow=air/2+s->meter[3]/3;
    dx_glow(136,114,22,21,0xff890b,117+glow);
    DX_PAINT(0,0,
        DX_DISC(136,114,3,0xdf7824),DX_DISC(136,114,2,0xffefc3));
    dx_glow(136,114,9,9,0xffc235,170+glow/2);
    DX_PAINT(0,0,
        DX_BOX(135,113,3,3,0xfffee5),DX_BOX(135,110,3,1,0x7e401c));
    for(int i=0;i<3;i++){
        int x=(int[]){83,124,182}[i],y=i?92:80;
        dx_glow(x,y,23+air/9,34+air/10,0xff8e00,15+air/3+s->meter[i]/6);
    }
    DX_PAINT(0,0,
        DX_BOX(93,132,110,3,0x0a0e17),DX_BOX(96,132,107,1,0x625347),
        DX_BOX(102,133,97,1,0x292331));
    hh_step(105,134,60);
    hh_step(103,137,63);
    hh_step(101,140,67);
}
/* The wheel tracks flare toward the viewer. A crushed-stone centre
 * catches the porch light. The ruts take more of the evening blue. */
static void hh_path(const Dx *s)
{
    if (!dx_clip(114,126)) return;
    int air=s->v[3];
    DX_PAINT(0,0,
        DX_GRAD(0,127,240,113,0x101c26,0x070c13));
    int bottom=dx_clamp(dx_y1,127,240);
    for(int y=dx_clamp(dx_y0,127,240);y<bottom;y++){
        int d=y-127;
        int mid=125-d/17+dx_wave(4+d/2)/53;
        int half=19+d*9/10;
        unsigned z=dx_rand(819+y);
        uint32_t earth=dx_mix(0x585060,0x212433,dx_clamp(d*3,0,250));
        dx_box(mid-half,y,half*2,1,earth);
        for(int j=-1;j<=1;j+=2) {
            int u=mid+j*half*3/5;
            int w=3+d/8+(z&1);
            dx_wash(u-w-2,y,2*w+4,1,0x1d263a,78);
            dx_wash(u-w,y,2*w,1,0x0d172b,57);
            int edge=mid+j*half;
            for(int k=0;k<7;k++){
                unsigned h=dx_rand(11*k+z+j);
                dx_box(edge+(int)(h%13)-6,y,1+(h>>6)%6,1,
                     (uint32_t[]){0x172330,0x324344,0x101829,0x211d2b}[(h>>10)&3]);
            }
        }
        int count=11+half*2/3;
        for(int i=0;i<count;i++) {
            unsigned h=dx_rand(y*207+i);
            int a=(int)(h%(half*2))-half;
            int x=mid+a;
            int w=1+(int)((h>>15)&3)*d/113;
            int groove=hh_abs(hh_abs(a)-half*3/5)<3+d/8;
            static const uint32_t chalk[]={
                 0x80839b,0x626077,0x302938,0x4b526a,0x37364b,0x1c2033,0x77717c,0x615463,
                 0x3b4357,0x1d2030,0x101828,0x4c485a,0x131a28,0x292e42,0x1f2132,0x494259};
            dx_box(x,y,w,1,chalk[((h>>7)&7)+groove*8]);
            if(i%14==0)dx_px(x,y,0x9b94a5);
            if(i%11==3 && hh_abs(a)*3>half*2)dx_box(x,y,w+1,1,i%2?0x945b38:0xc98939);
        }
        int dist=y-139,reach=8+air*2/3;
        if(dist>=0 && dist<reach){
            int a=mid-9-dist/3,w=8+dist/5;
            for(int j=0;j<2;j++){
                int alpha=(117+air/3+(int)((z>>(7*j))&31))*(reach-dist)/reach;
                dx_wash(a+j*(w+2),y,w,1,0xfc9131,alpha);
                dx_wash(a+j*(w+2)+(int)((z>>(6*j))&7),y,3,1,0xffdf83,alpha/2);
            }
        }
    }
    dx_glow(125,142,28+air/4,10+air/7,0xffb34e,14+air);
}
/* Shadow to sunlit edge on the three kinds of foliage. */
static const uint32_t hh_teal[6]={
    0x07141e,0x0c2428,0x183936,0x295547,0x497f5b,0x89a970};
static const uint32_t hh_moss[6]={
    0x0b151b,0x182623,0x2f4323,0x526321,0x9caa2d,0xdabd49};
static const uint32_t hh_honey[6]={
    0x21161a,0x343116,0x63501a,0x99781d,0xe4ac30,0xffda57};

/* Overlapping little sets of leaves. The upper edge collects the sky,
 * the interior breaks into deep pockets of shadow between stems. */
static void hh_clump(int x,int y,int w,int h,int seed,const uint32_t *p)
{
    if(!dx_clip(y-h-4,2*h+8)||!dx_near(x,w+3))return;
    dx_oval(x,y,w,h,p[0]);
    int n=w*h/5+8;
    for(int i=0;i<n;i++){
        unsigned a=dx_rand(i+seed*19);
        int u=(int)(a%(2*w+1))-w;
        int v=(int)((a>>11)%(2*h+1))-h;
        if(!dx_clip(y+v-2,4)||u*u*h*h+v*v*w*w>h*h*w*w)continue;
        int t=dx_clamp(2-v*2/h-(int)((a>>18)&1),1,4);
        int d=a&256?1:-1;
        dx_box(x+u-1,y+v,3,2,p[t-1]);
        dx_box(x+u-1,y+v-1,3,1,p[t]);
        dx_px(x+u+2*d,y+v-2,p[t+1]);
        dx_px(x+u,y+v-2,p[t+((a>>27)&1)]);
        dx_px(x+u-d,y+v+1,p[0]);
    }
}

/* Virginia creeper. The leaves alternate as the vine reaches for the
 * light. Paler ribs are one pixel wide, even on the smallest plant. */
static void hh_vine(int x,int y,int d,int len,const uint32_t *p,int seed)
{
    if(!dx_clip(y-4,len+13)||!dx_near(x,9))return;
    for(int k=0;k<len;k+=3) {
        unsigned z=dx_rand(seed+k);
        int a=x+d*dx_wave(seed+3*k)/61;
        int b=y+k;
        int side=(k&1)?d:-d;
        int w=1+(int)((z>>6)&1);
        int c=3-(int)((z>>8)&1);
        dx_box(a,b,1,4,p[2]);
        dx_line(a,b+3,x+d*dx_wave(seed+3*k+9)/61,b+4,p[2]);
        a+=2*side;
        dx_box(a-w,b,w*2+1,3,p[c-1]);
        dx_box(a-w,b,2*w+1,1,p[c]);
        dx_box(a-1,b+2,3,2,p[c]);
        dx_px(a,b+4,p[c-1]);
        dx_line(a-side,b,a,b+2,p[c+1]);
        dx_px(a+side*w,b-1,p[c+1]);
        if((z&7)==0)dx_px(a,b+1,p[5]);
    }
}

/* Fan a spray of drooping branchlets out from the twig. The crossed
 * stems and sprays leave breathing room between adjacent boughs. */
static void hh_needles(int x,int y,int d,int rise,int length,unsigned seed,int level)
{
    if(!dx_clip(y-9,length+20)||!dx_near(x+d*length/2,length/2+6))return;
    static const uint32_t bough[]={
        0x060c19,0x091821,0x10292e,0x1a3f3c,0x315448,0x537648,0x849742};
    int end=x+d*length;
    dx_line(x,y,end,y+rise,bough[level]);
    for(int j=0;j<=length;++j){
        int a=x+d*j,b=y+rise*j/length;
        int n=(length-j)/3;
        unsigned h=dx_rand(seed+j);
        int down=1+n+((h>>11)&3),up=1+((h>>14)&1);
        if(!dx_clip(b-3,down+5))continue;
        int c=level+(int)((h>>6)&1);
        if(j%3) {
            dx_line(a,b,a+d*down/2,b+down,bough[c]);
            dx_line(a,b+1,a+d*(down/2+1),b+down,bough[c+1]);
        }
        if((h&7)!=0)dx_line(a,b,a+d*up,b-up,bough[c+1]);
        if((h&7)<3)dx_px(a+d*up,b-up-1,bough[c+2]);
        if((h&31)==1 && level>0)dx_px(a+d*up,b-up-1,bough[6]);
        if((h&7)==6)dx_px(a+d*down/2,b+down+1,bough[c+1]);
    }
}
static void hh_limb(int x,int y,int a,int b,int bow,int seed,int sway)
{
    int lo=y<b?y:b,hi=y>b?y:b;
    int len=hh_abs(a-x), d=a<x?-1:1;
    if(!dx_clip(lo-15,hi-lo+bow+40)||!dx_near((x+a)/2,len/2+20)) return;
    int u=x,v=y;
    for(int j=1;j<=len;j++){
        int px=x+d*j;
        int py=y+(b-y+sway)*j/len+4*bow*j*(len-j)/(len*len);
        dx_line(u,v,px,py,0x090e19);
        if(j<len*2/3)dx_box(px,py-1,1,3,0x0b1119);
        if(j<len/3)dx_px(px,py-1,0x393039);
        u=px;v=py;
        if(j%4 || j<len/7)continue;
        unsigned h=dx_rand(seed*17+j);
        int rise=(h>>6)%6;
        int drop=4+(h>>9)%6;
        int length=6+(h&7),level=(h>>15)&1;
        hh_needles(px,py,d,drop,length,h,level);
        if(j%12!=4)hh_needles(px,py-1,d,-rise,length-2,h+1,1+level);
    }
}
/* One split trunk on the left, a younger hemlock on the right. */
static void hh_bark(int x,int y,int u,int v,int top,int base,int d)
{
    if(!dx_clip(y,v-y+1)||!dx_near((x+u)/2,(hh_abs(u-x)+base)/2+4))return;
    for(int i=dx_clamp(dx_y0,y,v); i<dx_clamp(dx_y1,y,v); ++i){
        int w=top+(base-top)*(i-y)/(v-y);
        unsigned h=dx_rand(x+57*(i/4));
        int a=x+(u-x)*(i-y)/(v-y)-w/2;
        int l=(h>>7)&1;
        dx_box(a-l,i,w+l,1,0x060b17);
        int edge=d>0?a+w-2:a+1;
        for(int j=1;j<w-1;j++) {
            unsigned z=dx_rand((i/(6+j%4))*21+j*7+x);
            int grade=j<3?2:0;
            if((z&7)<5)grade++;
            if(j<4 && (h&7)<4)grade++;
            if(j<=1 && (z&15)<6)grade+=2;
            static const uint32_t bark[]={0x080b17,0x12131c,0x261c22,0x412830,0x71402a,0xa25927,0xcb7d30};
            dx_px(edge-d*(j-1),i,bark[grade]);
        }
        if(i%5==1)dx_px(edge-d*3,i,0x1a1623);
        if((h&16) && i%3)dx_px(edge+d,i,d>0?0xbc772c:0x6d4331);
        if((h&12)==4 && (i%4)!=3) {
            dx_px(edge-d,i,0x9f652b);
            dx_px(edge-d*2,i,0x63412f);
        }
        if((h&32)&&i%5<4)dx_box(a+w/3,i,2,1,0x1d2830);
    }
}
static void hh_frame(const Dx *s)
{
    if(!dx_clip(0,160))return;
    static const int8_t left[][5]={
        {32,20,5,6,2},{36,23,82,20,3},{46,13,87,3,4},
        {55,1,102,-6,3},{32,47,61,41,5},{29,63,-7,38,5},
        {19,83,53,70,4},{12,104,-8,79,4},{18,96,41,85,5},
        {21,62,9,48,2},{5,33,37,13,4},{-10,103,38,89,7},
        {9,0,58,-6,7},{0,58,30,38,1}};
    int breeze=dx_wave(s->t>>3);
    for(unsigned i=0;i<sizeof(left)/sizeof(*left);++i) {
        const int8_t *a=left[i];
        hh_limb(a[0],a[1],a[2],a[3],a[4],i+17,(breeze+dx_wave(i*10+(s->t>>4)))/143);
    }
    hh_bark(59,-6,32,29,6,8,1);
    hh_bark(23,-7,32,31,9,10,1);
    hh_bark(32,29,22,82,11,15,1);
    hh_bark(22,82,4,151,16,22,1);
    hh_bark(9,36,24,62,3,5,1);
    hh_bark(219,-4,226,44,7,9,-1);
    hh_bark(226,44,224,91,9,10,-1);
    hh_bark(224,91,238,145,10,15,-1);
    hh_bark(249,34,225,68,4,5,-1);
    static const uint8_t right[][5]={
        {222,15,171,26,2},{221,12,153,2,7},{229,30,249,13,4},
        {228,36,201,19,4},{226,53,182,42,3},{235,62,249,40,6},
        {226,85,206,74,3},{223,70,245,61,6},{230,106,207,100,2},
        {245,8,207,4,4},{223,103,249,84,4}};
    for(unsigned i=0;i<sizeof(right)/sizeof(*right);++i){
        const uint8_t *a=right[i];
        hh_limb(a[0],a[1],a[2],a[3],a[4],i+37,(breeze+dx_wave(i*15+(s->t>>4)))/142);
    }
    hh_limb(2,3,36,16,0,106,0);
    hh_limb(-4,48,21,34,2,124,0);
    hh_limb(239,50,211,48,3,127,0);
    for(int j=0;j<14;j++){
        unsigned h=dx_rand(497+j);
        int x=j<7?(int)(h%20)+7:227+(int)(h%13);
        int y=4+(h>>15)%116;
        hh_clump(x,y,4+h%6,2+(h>>7)%3,j*21,hh_moss);
        if(j%4==2)hh_vine(x,y,1,9,hh_teal,87+j);
    }
}
static void hh_pot(int x,int y,int w,int h)
{
    dx_oval(x,y+1,w+2,1,0x0b0c18);
    dx_box(x-w+1,y-h,w*2-2,h,0x232335);
    dx_box(x-w+1,y-h+1,1,h-2,0x946342);
    dx_box(x-w+2,y-h+1,2,h-1,0x514552);
    dx_box(x+1,y-h+1,w-2,h-1,0x111627);
    dx_box(x-w,y-h,w*2,2,0x372733);
    dx_box(x-w,y-h,w*2,1,0xb17e45);
}
static void hh_terrace(const Dx *s)
{
    if(!dx_clip(65,80))return;
    int bend=dx_wave(s->t>>3)/93;
    dx_glow(150,116,19,32,0xff9514,72+s->v[3]/3);
    for (int j=0;j<14;j++) {
        unsigned h=dx_rand(j+1294);
        int x=152+(int)(h%31)-15+bend;
        int y=83+(int)((h>>7)%28);
        if(y>101 && x<144)x+=7;
        int a=(x+151)/2,b=(y+137)/2;
        dx_line(151,129,a,b,0x100f14);
        dx_line(a,b,x,y,0x292323);
        if(j%2)dx_line(150,128,a-1,b,0xac7427);
        if(j%3)dx_line(a-1,b,x-1,y,0x676126);
        hh_clump(x,y,3+j%4,2+j%3,j*8,j%4?hh_moss:hh_teal);
        for(int k=0;k<5;k++) {
            unsigned leaf=dx_rand(h+k);
            int u=x+(int)(leaf%12)-6,v=y+(int)((leaf>>11)%12)-6;
            dx_box(u,v,2,1,k%2?0x6d7a24:0x4e651f);
            dx_px(u+1,v-1,k%2?0xc6b23c:0x779638);
        }
    }
    dx_glow(146,111,15,16,0xffb717,48+s->meter[2]/4);
    hh_pot(151,134,6,8);
    hh_pot(107,134,5,6);
    hh_clump(106,125,6,5,7,hh_teal);
    hh_clump(102,123,5,3,329,hh_moss);
    hh_pot(162,133,4,6);
    hh_clump(162,124,6,4,217,hh_teal);
    DX_PAINT(0,0,
        DX_BOX(135,131,8,1,0x211724),DX_BOX(136,130,6,3,0x281925),
        DX_BOX(134,129,10,2,0x0e0d17),DX_BOX(135,129,8,1,0xe87e24));
}
static void hh_flame(const Dx *s)
{
    if(!dx_clip(119,19))return;
    int flicker=dx_wave(s->t>>1);
    for(int j=0;j<5;j++){
        int h=2+(j==2?3:0)+dx_wave(s->t+j*15)/90;
        dx_box(137+j,129-h,1,h,0xff9616);
        dx_box(137+j,130-h/2,1,h/2,0xffed91);
    }
    dx_glow(139,128,10,9,0xff7e0d,143+flicker/4+s->hit/4);
    dx_box(138,128,2,1,0xfff9c1);
    dx_wash(137,132,5,1,0xff8920,121+s->hit/2);
}
/* The large slab left by the ice has a continuous sheared ridge,
 * planted crevices and a dark, undercut foot. */
static void hh_stone(int x,int y,int w,int h,int seed)
{
    if (!dx_clip(y-7,h+13)||!dx_near(x+w/2,w/2+6))return;
    dx_oval(x+w/2,y+h,w/2+4,4,0x080d17);
    for(int j=0;j<h;j++){
        if (!dx_clip(y+j,1)) continue;
        unsigned a=dx_rand(j/3+seed),b=dx_rand(j+seed);
        int roof=dx_clamp(h/3-j,0,h), foot=dx_clamp(j-h*3/4,0,h);
        int curve=dx_clamp(h/7-j,0,h/7);
        int left=x+roof+curve*2+foot/2+(a&1),right=x+w-roof*5/4-curve-foot-(int)((a>>12)&3);
        int ridge=x+w/2-j/7+(int)((a>>4)&3);
        int crack=x+w*3/4+(j-h/2)/4+(int)((a>>15)&3);
        for(int i=left;i<=right;i++) {
            unsigned c=dx_rand(911*(j/2)+i*7+seed);
            int k= i<ridge?3:i<crack?2:1;
            int lip=3+(i-x)/7+(int)((c>>8)&1)+(i<ridge?0:2);
            if(j<lip)k+=2;
            if(j>h*2/3)k--;
            if(i>right-3)k--;
            if(i==ridge||i==crack)k-=2;
            if(i==ridge+1 && j<h/2)k+=2;
            if(i<ridge && (i+j)%27<3)k++;
            if((j+3-((i-x)/3))%15==0)k--;
            if((c&7)==0)k++;
            if((c&7)>5)k--;
            if(((b>>(i%20))&15)==0)k--;
            static const uint32_t colors[]={
                0x090f1d,0x161925,0x292936,0x454457,0x595769,0x716775,0x838193,0xb19488};
            dx_px(i,y+j,colors[dx_clamp(k,0,7)]);
        }
    }
    for(int i=0;i<w*2;i++){
        unsigned u=dx_rand(seed*7+i);
        int a=x+w/5+(int)(u%(w*3/5));
        int crown=hh_abs(x+w/2-a);
        int b=y+dx_clamp((crown-w/10)*3/5,0,h/3)+(int)((u>>10)%5);
        if(i%12==0){
            int len=3+((u>>13)&7);
            dx_box(a,b,1,len,hh_moss[1]);
            dx_box(a-1,b,1,len/2,hh_moss[3]);
            dx_px(a+1,b+len-1,hh_moss[3]);
        }
        dx_box(a,b,1+((u>>12)&3),1,hh_moss[dx_clamp(5-(b-y)+(int)((u>>24)&1),1,5)]);
    }
}
static void hh_banks(void)
{
    if(!dx_clip(74,166))return;
    for(int side=-1;side<=1;side+=2)for(int i=0;i<20;i++){
        unsigned a=dx_rand(335+i+side*63);
        int x=side<0?a%39:205+(a%36);
        int y=99+(int)((a>>8)%41);
        hh_clump(x,y,8+(a>>18)%11,6+(a>>26)%6,i*7,i%4?hh_teal:hh_moss);
    }
    hh_stone(25,94,66,45,852);
    hh_stone(14,110,26,31,62);
    hh_stone(53,121,40,23,148);
    hh_stone(196,123,32,22,47);
    hh_vine(43,100,-1,14,hh_moss,124);
    hh_vine(62,96,1,7,hh_moss,327);
    hh_vine(77,102,1,10,hh_teal,341);
    for(int j=0;j<2;j++)for(int k=0;k<48;++k){
        unsigned z=dx_rand(313*j+k);
        int y=125+2*k+(int)(z%13);
        int edge=96-(y-130)*3/5;
        int x=(int)((z>>8)%edge);
        if(k%4==0)x=edge;
        if(k%5==3)x+=5;
        if(j)x=250-x;
        hh_clump(x,y,9+(z>>15)%10,5+(z>>21)%6,73*j+k,k%5?hh_teal:hh_moss);
    }
}
/* Leaflets get shorter toward the tip. Each stalk has an independent
 * curve and bends with the same slow draft as the high branches. */
static void hh_frond(int x,int y,int reach,int height,int droop,const uint32_t *color,int light)
{
    if(!dx_clip(y-height-11,height+droop+18)||
       !dx_near(x,hh_abs(reach)+(height+hh_abs(reach))/7+4))return;
    int u=x,v=y;
    int dir=reach<0?-1:1;
    int n=dx_clamp(height/3+hh_abs(reach)/6,6,16);
    for(int i=1;i<=n;i++){
        int a=x+reach*i*(i+n)/(2*n*n);
        int b=y-height*i*(2*n-i)/(n*n)+droop*i*i/(n*n);
        int k=dx_clamp(light+2*i/n,1,4);
        dx_line(u,v+1,a,b+1,color[0]);
        dx_line(u,v,a,b,color[k]);
        if(i>1 && i<n){
            int width=1+(n-i)*(height+hh_abs(reach))/(n*7);
            int flat=dx_clamp(hh_abs(reach)*i/n*8/height,0,8);
            for(int side=-1;side<=1;side+=2){
                int dx=(side*(8-flat)+5*flat/8)*width/8;
                int dy=(side*flat-6+flat/2)*width/9;
                int tip=a+dir*dx,g=b+dy;
                int c=side<0?k+1:k;
                dx_line(a,b+1,tip,g+1,color[0]);
                dx_line(a,b,tip,g,color[c]);
                dx_px(tip,g-1,color[dx_clamp(c+1,1,5)]);
                if(side<0)dx_px(a,b,light>1?0xfebb48:0x78945b);
                if(width>=4)dx_line(a,b-1,(a+tip)/2,(b+g)/2-1,color[k-1]);
            }
        }
        u=a;v=b;
    }
}
static void hh_fern(int x,int y,int h,int d,int seed,const Dx *s,int lit)
{
    int v=s->v[1];
    if(!dx_clip(y-h-12,h+20))return;
    for(int i=0;i<7;i++){
        unsigned a=dx_rand(seed*9+i);
        int lag=(a>>9)&31;
        int size=11+(h-11)*(v*3+lag)/412;
        int reach=(int[]){-10,7,1,-5,11,-13,5}[i]*(11+(h-11)*(v*3+31-lag)/412)/15;
        int cap=(int[]){11,13,16,14,11,7,9}[i];
        int tall=4+size*cap/16;
        int draft=dx_wave((s->t>>3)+seed+i*2)*size/2130;
        int droop=hh_abs(reach)/3;
        const uint32_t *ink=lit?(i%3?hh_moss:hh_honey):(i%4?hh_teal:hh_moss);
        hh_frond(x+(i%3)-1,y,d*reach+draft,tall,droop,ink,lit?2:1);
    }
}
static void hh_bracken(const Dx *s)
{
    for(int d=-1;d<=1;d+=2){
        hh_fern(120+d*97,147,29,-d,4+d,s,0);
        hh_fern(120+d*67,149,51,-d,38+d,s,1);
        hh_fern(120+d*49,158,36,d,71+d,s,0);
        hh_fern(120+d*104,163,40,d,105+d,s,1);
        hh_fern(120+d*58,182,38,-d,16+d,s,0);
        hh_fern(120+d*82,198,28,-d,80+d,s,0);
    }
}
/* A right angle is 2048 units at the hinge. Retain the
 * subpixel component for glints as the angle changes. */
static int hh_sin(int phase)
{
    int i=phase>>7,f=phase&127;
    return (dx_wave(i)*(128-f)+dx_wave(i+1)*f+4)/8;
}
/* One gate leaf in perspective. All rails, the hinge stiles and the
 * bottom shadows share this projection. The vanishing point is just
 * behind the staircase. The leaves sweep in toward the house. */
static void hh_gate(int side,int turn,int air)
{
    if(!dx_clip(124,83))return;
    int theta=turn*2048*(381-turn)/(127*254);
    int sn=hh_sin(theta),cs=hh_sin(2048-theta);
    uint8_t x[13],hi[13],lo[13];
    for(int j=0;j<=12;j++){
        int den=12*2048+sn*j*2/5;
        x[j]=120+side*((73*12*2048-72*j*cs+den/2)/den);
        hi[j]=101+(54*12*2048+den/2)/den;
        lo[j]=101+(96*12*2048+den/2)/den;
    }
    dx_quad(x[0],lo[0],x[12],lo[12],x[12]-side*4,lo[12]+4,x[0]-side*9,lo[0]+6,0x11111c);
    int lit=air+turn/2;
    for(int j=1;j<12;j++) {
        int a=x[j],n=hi[j],b=lo[j];
        dx_box(a-1,n,3,b-n,0x090d17);
        dx_box(a,n,1,b-n,0x331e20);
        uint32_t gleam=dx_mix(0x5b2d20,0xffb65b,dx_clamp(230-j*18+lit/5,0,255));
        dx_box(a+side,n+2,1,b-n-6,dx_mix(0x171221,gleam,85));
        dx_box(a+side,n+3,1,dx_clamp(15-j,1,12),gleam);
        dx_px(a+side,b-3,0x996144);
        if(j<5)dx_box(a,n+6,1,11-j*2,0x834728);
    }
    int w=hh_abs(x[12]-x[0]);
    for(int j=0;j<2;j++){
        int a=x[0],b=x[12];
        int y=j?lo[0]-3:hi[0],z=j?lo[12]-3:hi[12];
        for(int k=0;k<6;k++){
            uint32_t c=k==0?dx_mix(j?0x6e3923:0xcf8051,0xffe095,lit):
                       k==1?dx_mix(0x371b24,0xb96030,lit):
                       k==2?0x3a1b21:0x090d17;
            dx_line(a,y+k,b,z+k,c);
        }
        for(int k=0;k<w;k+=3) {
            int m=y+(z-y)*k/w;
            dx_px(a-side*k,m+1,0x9b5f40);
            dx_px(a-side*k,m+3,0x211522);
        }
    }
    for(int j=0;j<2;j++){
        int a=x[12*j],y=hi[j*12],z=lo[j*12];
        dx_box(a-2,y-1,5,z-y+4,0x080e16);
        dx_box(a-1,y,3,z-y+1,0x31181d);
        dx_box(a+side,y,1,z-y,0x854a32);
        DX_PAINT(a-2,y-2,
            DX_BOX(0,0,5,2,0x131220),DX_BOX(0,0,5,1,0xd88449));
        for(int i=0;i<2;++i){
            int v=i?z-6:y+5;
            if(!j) {
                dx_box(a-4,v,9,3,0x070b13);
                dx_box(a-3,v,7,1,0x465265);
                dx_px(a-2*side,v,0xe2ac74);
            } else dx_px(a+side,v+1,0xcc8546);
        }
        if(j) {
            dx_box(a-2,(z+y)/2,5,4,0x111520);
            dx_box(a-1,(z+y)/2,3,1,0xb36b39);
            dx_px(a,(z+y)/2+1,0xd88341);
        }
    }
}
/* A lamp over a pier of local stone. The foot is in shadow while
 * the sill and the edge of each block catch the lamp inside the gate. */
static void hh_lantern(int x,int d,const Dx *s)
{
    if(!dx_clip(102,116)||!dx_near(x,44))return;
    int air=s->v[3];
    DX_PAINT(x-10,0,
        DX_OVAL(10,200,18,5,0x090e18),DX_BOX(0,150,21,48,0x090c15));
    for(int j=0;j<4;j++){
        int y=151+12*j;
        int left=x-10+(j%2);
        DX_PAINT(left,y,
            DX_BOX(0,0,20,11,0x1c1d2b),DX_BOX(1,2,18,8,0x393746),DX_BOX(2,2,14,2,0x4d4c57),
            DX_BOX(3,1,13,1,0x625d67));
        dx_box(x+d*8,y+1,1,9,0x9d5832);
        dx_box(x+d*9,y+2,1,8,0xffac4a);
        dx_box(x+d*7,y+3,1,7,0x75412c);
        for(int i=0;i<38;i++){
            unsigned a=dx_rand(j*349+i+x);
            int u=x-9+(int)(a%18),v=y+1+((a>>8)%9);
            uint32_t c=(uint32_t[]){0x141721,0x28283b,0x464051,0x7c6f6a}[(a>>17)&3];
            dx_box(u,v,1+(a>>11)%2,1+(a>>12)%2,c);
        }
        dx_box(x-8,y+10,16,1,0x141520);
        if(j%2==1)hh_clump(x-d*8,y+1,7,4,j+x,hh_moss);
    }
    DX_PAINT(x-13,0,
        DX_BOX(0,146,27,7,0x080d15),DX_BOX(1,147,25,4,0x342c35),
        DX_BOX(1,146,25,2,0x72503d),DX_BOX(2,146,23,1,0xf5a344),
        DX_BOX(5,145,16,1,0xffc452),DX_BOX(3,148,20,1,0x916144));
    for(int j=0;j<14;j++){
        unsigned r=dx_rand(112+j+x);
        int a=x+d*(4+(int)(r%9)),b=145+(r>>8)%4;
        dx_box(a,b,2,2,hh_honey[1+j%4]);
        dx_box(a,b,2,1,hh_honey[5]);
        if(j%4==0)dx_box(a,b+1,1,2+j%7,hh_honey[3]);
    }
    dx_glow(x,141,21+air/6,23+air/7,0xff9916,59+air/2);
    DX_PAINT(x-6,0,
        DX_BOX(1,131,11,15,0x14101c),DX_BOX(0,130,13,2,0x110f1b),
        DX_BOX(1,129,11,2,0x2a2634),DX_BOX(2,128,9,1,0x5d534d),DX_BOX(4,127,5,1,0x362b2c),
        DX_BOX(0,144,13,2,0x0a0d17),DX_BOX(1,144,11,1,0x462320),
        DX_BOX(2,132,9,10,0x713621),DX_BOX(3,133,7,8,0xffcc44),DX_BOX(4,134,5,6,0xfffcc8));
    dx_box(x+d*2,133,1,8,0x984419);
    dx_box(x-4,135,9,1,0xd56318);
    dx_glow(x,137,11+air/19,12+air/18,0xff9814,36+air/3+s->meter[(d+1)/2]/7);
    DX_PAINT(x-2,0,
        DX_GLOW(2,137,6,7,0xffd33d,165),DX_BOX(0,134,4,6,0xfffbc4));
    dx_box(x+d*2,133,1,8,0xaa4d1d);
    dx_box(x-d*3,133,1,8,0xffbf45);
    DX_PAINT(x-3,0,
        DX_BOX(0,134,7,1,0xffdf6d),DX_BOX(2,135,2,5,0xffffef),
        DX_BOX(0,142,7,1,0xef7922));
}
static void hh_entrance(const Dx *s)
{
    if(!dx_clip(102,138))return;
    for(int side=-1;side<=1;side+=2) {
        int air=s->v[3];
        int x=120+side*84;
        dx_glow(x-side*30,203,30+air/5,17+air/8,0xf78925,36+air/2);
        for(int j=0;j<95;j++){
            unsigned r=dx_rand(349+207*side+j);
            int b=174+(int)((r>>10)%66);
            int z=hh_abs(b-202);
            int a=x-side*(11+z/3+(int)(r%(65-z/2)));
            if(j%5==0)a-=side*14;
            if(!dx_clip(b-1,3))continue;
            int w=1+((r>>26)%3);
            dx_box(a,b+1,w+1,1,0x201827);
            dx_box(a,b,w,1,j%4?0xb76a34:0xe59142);
            if(j%3==0)dx_px(a+1,b-1,0xffbe58);
        }
        hh_gate(side,s->v[2],air);
        hh_lantern(x,-side,s);
        hh_vine(x+side*9,149,side,28,hh_moss,14+side*9);
        hh_vine(x+side*2,148,-side,6,hh_honey,117-side*5);
        hh_vine(x+side*4,180,side,12,hh_teal,17+side*7);
        for(int i=0;i<5;i++)
            hh_clump(x+side*14,156+i*11,8+i,4+i,24*i+side,hh_teal);
        hh_fern(x+side*21,206,42,side,9+side,s,0);
        hh_fern(x-side*10,239,37,-side,27+side,s,0);
        int size=14+s->v[1]/5;
        hh_frond(x+side*26,206,-side*size,size,8,hh_teal,2);
        hh_frond(x+side*26,206,-side*size/2,size+4,3,hh_moss,1);
        hh_frond(x+side*27,209,-side*(size+4),size-7,7,hh_teal,2);
    }
}
/* The sparrow crosses the clearing every sixteen beats. The wrist leads
 * the tips on the downstroke, then draws the flight feathers in toward
 * the body on recovery. Four pairs describe wrist, first and last
 * primary, and elbow. Their endpoints meet the folded pose on landing. */
static void hh_wing(int x,int y,int phase,int spread,int far)
{
    static const int8_t poses[8][8]={
       {-1,-9,-8,-15,-10,-10,-6,-5},
       { 1,-6,-8,-12,-10, -7,-6,-4},
       { 2,-1,-9, -5,-10, -1,-6,-1},
       { 1, 4,-8,  5,-10,  7,-6, 4},
       {-1, 6,-7, 11,-10,  8,-6, 5},
       {-3, 3,-9,  9,-11,  4,-6, 3},
       {-4,-2,-9,  1,-10,  4,-7, 1},
       {-2,-6,-9, -7,-11, -3,-6,-2}
    };
    static const int8_t folded[8]={-2,-2,-7,1,-6,3,-4,3};
    if(far && spread<5)return;
    int16_t p[8];
    int i=(phase>>5)&7,f=phase&31;
    for(int k=0;k<8;k++){
        int n=poses[i][k]*(32-f)+poses[(i+1)&7][k]*f;
        n=(n*spread+folded[k]*32*(16-spread));
        int v=(n+(n<0?-256:256))/512;
        p[k]=(k&1)?y+v:x+v+(far?(k==2||k==4?6:3):0);
    }
    uint32_t edge=0x090b1a,base=far?0x202331:0x5a4137;
    int wx=p[0],wy=p[1],tx=p[2],ty=p[3],sx=p[4],sy=p[5],ex=p[6],ey=p[7];
    dx_quad(x+1,y-1,wx,wy,tx,ty,ex,ey,edge);
    dx_quad(wx,wy,tx,ty,sx,sy,ex,ey,edge);
    dx_quad(x+1,y,wx,wy,ex,ey,x-2,y+2,base);
    dx_line(wx,wy,tx,ty,far?0x352939:0x906349);
    dx_line(wx-1,wy+1,sx,sy,far?0x352939:0x38506a);
    dx_line(ex,ey,sx,sy,0x182139);
    if(!far){
        dx_line(x,y-1,wx,wy,0xb0703d);
        dx_line(x,y,ex,ey,0x383446);
        dx_line(x-2,y-1,wx-2,wy+1,0xe39a50);
        dx_line(ex,ey-1,(tx+ex)/2,(ty+ey)/2,0x8c9aad);
        dx_px(x-1,y-1,0xffce7b);
    }
}
static void hh_sparrow(const Dx *s)
{
    int t=s->t&1023;
    if(t>=628 && t<870)return;
    int x=53,y=88,spread=0,feet=3,tilt=0,nod=0,pitch=0,fold=1;
    int stroke=(t*11)&255;
    if(t<416) {
        for(int i=0;i<2;i++){
            int k=t-(86+130*i);
            if(k>21)x+=8;
            else if(k>=0){
                x+=(8*k+10)/21;
                y-=k*(21-k)/18;
                feet=k<4||k>16?3:1;
                tilt=(k-10)/4;
                spread=3;
            }
            if((k>=-5&&k<0)||(k>21&&k<27)) {y++;feet=2;}
        }
        int head=hh_abs(t-157);
        if(head<16)nod=(16-head)/4;
        if(t>398) {
            y+=(t-398)/7;
            feet=91-y;
            spread=(t-398)/3;
            stroke=216;
            tilt=-1;
        }
    } else if(t<628) {
        int i=t-416;
        x=69+(i*(132+i)+160)/320;
        y=88-(i*(300-i)+170)/353+dx_wave(i/2)/55;
        if(i<12)y+=2-i/5;
        pitch=dx_clamp((i-130)/38,-1,1);
        feet=i<3?1+i:dx_clamp(4-i/3,0,3);
        spread=dx_clamp(6+i,0,16);
        /* A short glide across the high roof between wingbeats. */
        stroke=(i<76?(i-4)*11:i<111?24+(i-76)/2:41+(i-111)*11)&255;
        tilt=dx_wave(stroke>>2)/84;
        fold=0;
    } else {
        int k=1008-t;
        if(k>0){
            x=53-(k*(k+61)+141)/305;
            y=88-(k*(k+95)+220)/620+dx_wave(k/2)/65-dx_clamp(k/5,0,3);
            spread=dx_clamp(k,0,16);
            stroke=k>15?((15-k)*12)&255:6;
            feet=dx_clamp(4-k/8,0,3);
            tilt=k<25?1:-1;
            pitch=k<27?-1:1;
            fold=0;
        } else if(k>-7){y++;feet=2;}
    }
    if(x<=-13 || x>252 || !dx_clip(y-18,34))return;
    if(y>=80 && x>40 && x<78)dx_shade(x-2,94,7,1,0x060b15,16*(y-80));
    if(!fold)hh_wing(x,y-1,stroke,spread,1);
    /* The feet tuck in for flight, reach forward for landing. */
    for(int k=-1;k<=1;k+=2) {
        int b=y+3+feet;
        dx_line(x+k,y+2,x+2*k,b,0x291a22);
        dx_box(x+k*2-1,b,3,1,0x24141a);
        dx_px(x+k*2+1,b,0xd48648);
    }
    int tail=y+2+tilt+dx_wave(t>>1)/100-pitch;
    dx_line(x-1,y+1,x-11,tail,0x0a101d);
    dx_line(x-2,y+1,x-10,tail+1,0x40516a);
    dx_line(x-2,y+2,x-9,tail+2,0x151426);
    dx_px(x-10,tail,0xb5b1a1);
    DX_PAINT(x-1,y,
        DX_OVAL(1,0,5,4,0x0a0f1b),DX_OVAL(2,1,4,3,0xd0682b),DX_BOX(0,3,5,1,0xe9ad6e),
        DX_BOX(1,4,3,1,0xffdda1),DX_BOX(4,1,2,2,0xffaf54),DX_BOX(6,0,1,2,0xfcb271));
    int a=x+3+nod/2,b=y-3+nod+pitch;
    if(fold && t<391 && nod==0)b+=dx_wave(t>>1)/115;
    DX_PAINT(a-3,b-3,
        DX_BOX(0,1,7,5,0x0c101c),DX_BOX(1,0,5,1,0x24151e),DX_BOX(1,1,5,1,0xa44929),
        DX_BOX(2,0,3,1,0xd97d39),DX_BOX(0,3,4,2,0xe3c597),DX_BOX(1,3,3,1,0xfff4ca),
        DX_BOX(4,4,2,2,0x271825),DX_PX(5,1,0xffdda7));
    if((t&127)<53 || (t&127)>56)dx_px(a+1,b-1,0xf9fbec);
    dx_px(a+1,b,0x06060e);
    dx_box(a+3,b,4,1,0x241620);
    dx_box(a+3,b,3,1,0xffb448);
    dx_px(a+3,b+1,0xd66b22);
    hh_wing(x,y,stroke,spread,0);
}
static void dx_homehudson(const Dx *s)
{
    if(dx_still(s)) {
        hh_woods(s);
        hh_path(s);
        hh_house(s);
        hh_terrace(s);
        hh_frame(s);
        hh_banks();
        hh_bracken(s);
        hh_entrance(s);
    }
    if(!dx_live(s))return;
    hh_smoke(s);
    hh_flame(s);
    hh_sparrow(s);
}
