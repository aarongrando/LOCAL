/* SPDX-License-Identifier: GPL-3.0-only */
/* HUDSON mixer. Through the four glass drops, across the living room. */

/* Walnut and ochre, parchment, denim, the hillside, banana leaves,
 * velour, rug. The much brighter colours of the glass have separate inks. */
static const uint32_t mh_ink[]={
    0x100d1c,0x221321,0x39202a,0x532831,0x703931,0x995035,0xc97037,0xec954a,
    0xffb961,0xffd98c,0xfff5cb,0x9c6256,0xba8062,0xe6a674,0x835052,0xf1c28a,
    0x111529,0x1a1d30,0x24293c,0x394356,0x5c6171,0x978683,0xc49772,0xe6c290,
    0x132635,0x203c48,0x315664,0x476a75,0x718c87,0xa4ad96,0xd9c499,0xffdb9e,
    0x132023,0x263321,0x465027,0x687629,0xa3902e,0xd2b342,0xfade6d,0xffed95,
    0x170e1b,0x310d1d,0x4d1021,0x721223,0x991a28,0xbe2931,0xe74836,0xff8e4d,
    0x30172c,0x4f2131,0x6a3136,0x8e423e,0xb05c47,0xe58b53,0xffb75f,0xffd68b
};

/* Compact interior drawings. Four brushes use a six-bit palette.
 * All coordinates are in the 240-square picture. */
#define MH_LINE(c) (64+(c))
#define MH_OVAL(c) (128+(c))
#define MH_PLANE(c) (192+(c))
#define MH_PAINT(...) do { static const uint8_t marks[]={__VA_ARGS__}; \
                           mh_paint(marks,marks+sizeof marks); } while(0)
static void mh_paint(const uint8_t *p,const uint8_t *end)
{
    while (p<end) {
        uint32_t c=mh_ink[*p&63];
        int op=*p++>>6;
        if (op==0) dx_box(p[0],p[1],p[2],p[3],c);
        if (op==1) dx_line(p[0],p[1],p[2],p[3],c);
        if (op==2) dx_oval(p[0],p[1],p[2],p[3],c);
        if (op==3) {
            dx_quad(p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7],c);
            p+=4;
        }
        p+=4;
    }
}

/* Close-laid ceiling planks run back to the ridge. Warmth reflected off
 * the floor catches the underside of each round log. */
static void mh_beam(int x,int y,int end,int dy,int r)
{
    for (int i=-r;i<=r;i++) {
        int z=y+i;
        if (!dx_clip(z,dy+2)) continue;
        int f=(i+r)*247/(2*r);
        uint32_t c=dx_mix(0x291421,0xe57935,(f*f)>>8);
        if (i==r) c=0x642c2d;
        dx_line(x,z,end,z+dy,c);
        dx_line(x,z+1,end,z+dy+1,c);
        for (int k=0;k<12;k++) {
            unsigned n=dx_rand(i*71+k+dy);
            int a=(int)(n%(end-x-11));
            int b=a+1+(n>>13&7);
            dx_line(x+a,z+dy*a/(end-x),x+b,z+dy*b/(end-x),
                    dx_mix(c,(n&16)?0x351528:0xffb94f,23+(n>>14&31)));
        }
    }
}

static void mh_ceiling(void)
{
    if (!dx_clip(0,69)) return;
    MH_PAINT(
        MH_PLANE(2),14,0,240,0,240,39,162,63,
        MH_PLANE(3),14,0,240,0,162,63,14,34
    );
    for (int i=0;i<11;i++) {
        int x=i*23+18;
        dx_line(x,0,x-21,32+i,0x542328);
        dx_line(x+1,0,x-20,32+i,0x301521);
    }
    for (int i=0;i<5;i++) {
        int a=17+i*47, b=33+i*5;
        dx_quad(a,b,a+6,b+1,a+55,0,a+42,0,0x29131e);
        dx_line(a+7,b+1,a+56,0,0x75392c);
    }
    MH_PAINT(
        MH_PLANE(2),15,30,164,53,164,66,15,38,
        MH_PLANE(1),164,56,240,34,240,44,164,67,
        MH_LINE(5),166,65,239,43,MH_LINE(5),81,47,162,60
    );
    DX_PAINT(194,42,DX_OVAL(0,0,6,13,0x572429),DX_OVAL(0,0,4,11,0x793b2a));
    mh_beam(13,-1,195,43,13);
    mh_beam(93,-20,241,43,15);
    MH_PAINT(
        MH_LINE(4),174,18,171,25, 4,168,22,5,4, MH_OVAL(8),169,26,2,1,
        10,169,26,1,1
    );
}

/* Two faces of the corner window share one horizon. The pines and
 * ochre leaves are only a few pixels wide on the far side of the valley. */
static void mh_window(void)
{
    if (!dx_clip(38,133)) return;
    dx_grad(84,39,141,120,0xd99f65,0xffebbc);
    for (int i=0;i<4;i++) {
        int c=28-i;
        for (int a=84; a<225; a+=2) {
            unsigned r=dx_rand(a+151*i);
            int b=77+i*12+dx_wave(a/2+11*i)/25+(r&3);
            dx_box(a,b,2,156-b,mh_ink[c]);
            if (i>0) {
                dx_box(a,b+1,1,2+(r>>8&3),mh_ink[c-1]);
                if (r&8) dx_box(a,b+5,2,1,mh_ink[c+1]);
            }
        }
    }
    /* Through the window, one close tree and several banks of leaves.
     * Only the edges of the crowns see the sun. */
    MH_PAINT(
        MH_PLANE(24),207,57,210,56,217,150,213,150,
        MH_LINE(25),210,81,198,59,
        MH_LINE(27),212,97,221,71,
        MH_LINE(26),212,109,197,83
    );
    for (int i=0;i<720;i++) {
        unsigned r=dx_rand(i+501);
        int x=84+r%138,y=48+(int)(r>>9)%97;
        if (!dx_clip(y-1,4)) continue;
        if (x<197 && y>67 && y<85) continue;
        if (x>=197 && y>65 && y<92 && (r&5)==0) continue;
        int c=(r&12)?25+(r>>19&3):34+(r>>21&3);
        dx_box(x,y,1+(r>>25&1),1+(r>>28&1),mh_ink[c]);
        if (r&32) dx_px(x+1,y-1,mh_ink[c+1]);
    }
    dx_glow(147,81,57,27,0xffd795,80);
    MH_PAINT(
        MH_PLANE(3),83,48,165,59,165,65,83,55,
        MH_PLANE(3),165,59,226,43,226,49,165,65,
        2,81,45,4,114, 4,84,55,1,103, 3,123,56,4,97, 6,126,60,1,93,
        2,162,61,5,85, 5,164,65,2,80, 3,186,56,3,94, 7,188,58,1,91,
        4,222,47,2,109, 3,85,117,138,3, 6,85,117,137,1,
        MH_PLANE(3),83,154,165,143,165,146,83,158,
        MH_PLANE(3),165,143,225,152,225,156,165,146,
        MH_LINE(8),166,143,222,151
    );
}

/* Low sun on the oxblood rug and amber parquet. */
static void mh_floor(void)
{
    if (!dx_clip(143,97)) return;
    MH_PAINT(
        MH_PLANE(5),0,176,165,144,240,154,239,239,
        MH_PLANE(4),0,176,239,239,0,239,0,176
    );
    for (int i=0;i<9;i++) {
        int y=183+12*i;
        int end=i==0?133:i==1?201:239;
        dx_line(0,y,end,y-end*57/239,0x4b2528);
        dx_line(0,y+1,end,y+1-end*57/239,0xb36742);
    }
    for (int i=0;i<12;i++) {
        int x=12+i*21, y=179+(int)(dx_rand(i)%52);
        dx_line(x,y,x+26,y+7,0x5a2b28);
    }
    MH_PAINT(
        MH_PLANE(6),0,203,137,155,144,157,0,218,
        MH_PLANE(7),0,209,142,156,144,157,0,214,
        MH_PLANE(7),21,193,135,155,142,155,34,193,
        MH_PLANE(8),53,184,127,159,132,159,62,184,
        MH_PLANE(53),33,222,163,155,172,159,48,221,
        MH_PLANE(49),63,188,151,151,232,167,112,210,
        MH_PLANE(51),64,186,151,151,232,167,112,207,
        MH_LINE(53),64,186,148,153,
        MH_PLANE(48),0,236,78,216,106,239,0,239,
        MH_LINE(20),8,239,81,219,MH_LINE(19),22,239,86,223,
        MH_LINE(53),47,239,90,227,MH_LINE(18),62,239,96,230
    );
    for (int i=0;i<280;i++) {
        unsigned n=dx_rand(i+151);
        int x=n%116;
        int y=177-x/6+(int)(n>>8)%71;
        if (!dx_clip(y,1)) continue;
        dx_wash(x,y,2+(n>>4&7),1,(n&4)?0x39172a:0xef993c,32);
    }
    dx_glow(34,197,51,18,0xff9c37,69);
    for (int i=0;i<125;i++) {
        unsigned n=dx_rand(i);
        int x=67+n%81;
        int y=186-(x-65)*2/5+(int)(n>>9&15);
        dx_box(x,y,2,1,mh_ink[49+(n>>20&3)]);
    }
}

static void mh_room(void)
{
    dx_grad(0,0,240,240,0x492737,0xe88b57);
    dx_grad(0,36,82,143,0x80414a,0xb37252);
    dx_grad(14,36,68,130,0x7a474a,0xdd945b);
    dx_grad(224,38,16,132,0x784453,0xdb8b60);
    DX_PAINT(0,0,DX_GLOW(16,82,30,59,0xffb45c,121),DX_GLOW(75,84,29,45,0xffca6e,72));
    for (int i=0;i<33;i++) {
        int x=46+i,y=84-i*2/3;
        dx_wash(x,y,1,2,0xffb859,64+i*2);
        dx_wash(x,y-6,1,3,0xfab366,33+i*2);
        dx_wash(x,y+6,1,3,0xff874a,56+i);
    }
    mh_window();
    mh_ceiling();
    mh_floor();
}

/* Furniture in the far corner. Lamplight lands on the print, with the
 * little sideboard keeping a deep shadow against the sunny window. */
static void mh_corner(void)
{
    if (!dx_clip(39,149)) return;
    dx_glow(9,116,46,62,0xffb24a,113);
    MH_PAINT(
        MH_PLANE(4),20,48,60,51,60,61,20,58,
        MH_PLANE(14),21,46,60,49,60,58,21,56,
        MH_LINE(11),22,47,59,50,MH_LINE(3),24,54,58,56,
        MH_LINE(12),24,55,58,57,
        2,14,117,40,32, 12,16,119,36,28,
        MH_PLANE(1),17,120,25,120,40,138,31,137,
        MH_PLANE(2),17,128,29,135,31,145,17,142,
        MH_PLANE(2),34,122,39,120,49,132,46,143,
        MH_LINE(1),27,119,45,145, MH_LINE(4),22,124,22,132,
        MH_PLANE(3),57,78,69,74,69,158,57,162,
        MH_PLANE(5),65,74,88,75,88,156,65,160,
        2,67,78,19,40, 4,68,79,17,37,
        3,68,80,16,10, 3,68,93,16,10, 3,68,106,16,10,
        6,66,90,20,1, 6,66,103,20,1, 6,66,116,20,1,
        4,74,119,1,38, 2,71,122,1,4, 2,77,122,1,4,
        4,85,119,2,36, 6,66,119,2,36,
        MH_OVAL(6),74,86,3,3, 7,73,81,2,4, 8,74,83,1,3,
        MH_OVAL(5),77,99,5,3, 7,72,97,10,1, 4,73,98,8,1,
        18,70,107,2,9, 11,72,108,2,8, MH_LINE(7),74,106,76,115,
        MH_OVAL(1),80,114,3,2,
        MH_OVAL(4),10,181,12,3,MH_OVAL(11),10,180,11,2,
        7,8,113,3,66, 8,10,114,1,64,
        MH_PLANE(5),0,100,18,99,20,114,0,116,
        MH_PLANE(7),0,100,15,99,16,114,0,115,
        MH_LINE(8),0,100,17,99, MH_LINE(9),0,115,19,114
    );
    for (int x=1;x<16;x+=3) dx_box(x,101,1,13,0xd97c3b);
    for (int i=0;i<61;i++) {
        unsigned r=dx_rand(i+811);
        int a=68+r%17, b=128+(r>>8&15);
        dx_box(a,b,1,1+(r>>18&7),r&1 ? 0x83442c:0xb2622e);
    }
    dx_glow(12,111,26,31,0xffc15b,108);
    /* Bent tube chair and matching footrest, brass and leather. */
    MH_PAINT(
        MH_OVAL(3),42,172,33,4,
        MH_LINE(0),17,156,21,172, MH_LINE(1),21,173,43,171,
        MH_LINE(1),43,171,46,154, MH_LINE(7),17,157,21,170,
        MH_PLANE(0),11,139,34,136,43,155,22,160,
        MH_PLANE(18),13,139,34,137,40,153,22,157,
        MH_LINE(19),14,139,32,137,MH_LINE(21),15,139,21,155,
        MH_PLANE(0),17,154,51,151,55,161,21,165,
        MH_PLANE(18),18,154,49,151,54,157,21,160,
        MH_LINE(20),22,154,44,152, MH_LINE(4),18,151,37,149,
        MH_LINE(6),18,150,37,148, MH_LINE(1),37,149,39,161,
        MH_LINE(2),48,151,54,155, MH_LINE(7),39,164,54,162,
        MH_LINE(0),53,162,55,173,MH_LINE(1),55,173,68,170,
        MH_LINE(1),68,170,71,159, MH_LINE(7),70,168,72,159,
        MH_PLANE(0),49,157,71,154,74,160,52,164,
        MH_PLANE(18),48,157,69,153,74,157,52,160,
        MH_LINE(20),49,157,67,154, MH_LINE(7),52,164,72,160
    );
    for (int i=0;i<22;i++) {
        unsigned r=dx_rand(i+713);
        dx_box(19+r%14,139+(r>>9&7),1+(r>>19&3),1,0x3b3746);
    }
    dx_glow(34,151,22,8,0xd79058,39);
}

/* Banana leaves grow from a folded midrib, divided into narrow ribs.
 * The side facing the window catches little stripes of amber. */
static void mh_banana(void)
{
    if (!dx_clip(30,122)) return;
    MH_PAINT(
        MH_OVAL(4),104,145,14,4, MH_PLANE(3),94,125,114,125,111,145,97,145,
        MH_PLANE(5),97,125,114,125,111,145,103,145,
        MH_PLANE(7),108,125,114,125,111,145,107,145,
        4,92,124,24,5, 6,93,124,23,3, 8,110,124,6,2,
        MH_OVAL(2),104,123,11,2
    );
    static const int8_t leaves[][6]={
        /* base, tip, arch, half width */
        {103,84, 10,-43, 5, 7}, {104,90, 18,-21, 8, 5},
        {102,91,-17,-15, 8, 6}, {103,88, 30, 12,13, 5},
        {102,94,-16, 20,16, 5}, {105,92, 14, 20, 8, 7},
        {103,100, 24, 11,12, 4}, {103,96, -7, 20, 6, 6}
    };
    for (unsigned k=0;k<sizeof leaves/sizeof *leaves;k++) {
        const int8_t *l=leaves[k];
        int stem=104+(k&3)-2;
        dx_line(stem,124,l[0],l[1],mh_ink[33+k%3]);
        dx_line(stem+1,124,l[0]+1,l[1],0x93872e);
        for (int i=0;i<=64;i++) {
            int q=dx_wave(i/2);
            int x=l[0]+l[2]*i/64;
            int y=l[1]+l[3]*i/64-l[4]*q/127;
            int w=1+l[5]*q/128;
            if ((i+k*3)%11==4) w=w*3/4;
            int c=33+(k%3==2)+(i>40);
            int sun=c+1+((i&6)==0);
            if (l[2]>17 || l[2]<-12) {
                dx_box(x,y-w,1,w,mh_ink[c-1]);
                dx_box(x,y,1,w+1,mh_ink[sun]);
            } else {
                dx_box(x-w,y,w,2,mh_ink[c-1]);
                dx_box(x,y,w+1,2,mh_ink[sun]);
            }
            dx_px(x,y,mh_ink[c+2]);
            if ((i&7)==5) dx_line(x,y,x+w,y+2,mh_ink[36]);
        }
    }
}

/* The chair at the window, a woven cushion, the slatted walnut table,
 * a bowl and a cutting in a water glass. */
static void mh_table(void)
{
    if (!dx_clip(116,60)) return;
    MH_PAINT(
        2,114,138,2,18,2,142,137,2,15,
        1,118,119,28,23, 18,119,120,26,20, 19,120,120,24,1,
        2,122,126,22,13, 22,123,127,20,11, 18,124,128,18,9,
        16,113,138,32,8, 18,114,138,31,5, 20,115,138,26,1,
        0,115,146,28,2, 6,116,145,1,9,
        MH_PLANE(3),126,152,182,147,180,162,127,172,
        2,124,152,3,19, 5,125,153,1,16, 2,174,149,3,16,
        MH_PLANE(4),116,150,164,143,183,150,135,158,
        MH_PLANE(6),117,150,164,144,181,149,135,156,
        MH_PLANE(5),135,156,182,149,182,153,135,160,
        MH_LINE(8),135,156,181,149
    );
    for (int i=0;i<3;i++) {
        int x=124+6*i;
        dx_box(x,129,4,2,mh_ink[23]);
        dx_box(x+3,129,1,6,mh_ink[23]);
        dx_box(x+3,134,4,1,mh_ink[23]);
    }
    for (int i=0;i<5;i++) dx_line(120+i*3,151+i,164+i*3,144+i,0x81352c);
    MH_PAINT(
        MH_OVAL(3),145,151,9,2, MH_OVAL(7),144,148,7,2,
        MH_OVAL(5),144,147,7,1, MH_LINE(8),139,147,148,147,
        1,153,137,8,12, 18,154,138,6,10, 20,155,138,3,10, 9,159,138,1,8,
        MH_LINE(35),157,138,154,124, MH_LINE(36),157,138,164,122,
        MH_LINE(34),157,138,165,130, MH_LINE(36),157,138,148,130
    );
}

/* The cushions sit just inside the back. Curved welts catch the long
 * strip of sunlight from the window and pinch at the seams. */
static void mh_cushion(int x,int y,int w,int k)
{
    static const uint8_t roll[]={6,3,2,1,1,0};
    if (!dx_clip(y-17,36)) return;
    for (int j=0;j<w;j++) {
        int edge=j<w-j-1?j:w-j-1;
        int u=x+j, fall=(5*j+3)/16;
        int fold=edge<6?roll[edge]:0;
        int a=y-fall+fold+(j>6+k && j<w-9 && k!=1);
        int b=y+14-fall;
        unsigned n=dx_rand((unsigned)u);
        dx_box(u,a,1,b+1-a,edge<2?0x460f21:0x7d1125);
        if (!edge) continue;
        dx_box(u,a,1,2,edge<4?0xb92b2a:0xdb4030);
        dx_box(u,a+2,1,2+(n&1),edge<5?0x891423:0xac1a29);
        if (edge<4) dx_box(u,a+4,1,b-a-4,0x5e0d21);
        if (j>3 && j<w-4) {
            dx_px(u,a-1,(j<9 || j==w-9)?0xffb255:0xe55633);
            dx_box(u,a+6,1,b-a-6,0x6b1225);
            if ((n&3)==0) dx_px(u,a+4,0xbf2127);
        }
        if (edge==4 || j==w-12) {
            dx_line(u,a+1,u+2,a+3,0xd3442e);
            dx_line(u,a+2,u+2,a+5,0x8c1223);
        }
    }
}

/* Low walnut-framed couch seen from behind. The arm, seat and back
 * share a corner, with clear floor under the rails between the feet. */
static void mh_sofa(void)
{
    if (!dx_clip(126,114)) return;
    MH_PAINT(
        MH_PLANE(3),99,209,130,194,230,184,142,232,
        MH_PLANE(2),105,203,189,167,233,185,138,230,
        MH_LINE(4),103,213,136,233, MH_LINE(3),136,233,225,192,
        MH_PLANE(1),106,194,218,154,226,180,137,223,
        /* Legs and the far arm. */
        MH_PLANE(2),103,194,110,196,110,208,103,211,
        5,103,195,3,14, 6,103,201,1,7, 4,106,198,2,10,
        MH_PLANE(3),225,176,232,174,231,190,226,193,
        MH_PLANE(44),196,138,201,135,232,146,231,154,
        MH_LINE(47),201,135,231,146,
        /* Folded kilim pillow on the window end. */
        MH_PLANE(2),192,157,204,136,217,127,222,155,
        MH_PLANE(50),194,156,205,136,216,127,219,151,
        MH_LINE(7),196,149,205,136, MH_LINE(8),205,136,216,127,
        MH_LINE(4),216,129,219,149, MH_LINE(1),208,138,217,130,
        MH_LINE(5),205,141,206,145, MH_LINE(6),206,145,214,135,
        MH_LINE(4),214,135,216,141, MH_LINE(1),215,138,209,146,
        MH_LINE(3),214,132,202,144, 7,209,139,2,2,
        /* Sunlit corner of the seat between the arm and back. */
        MH_PLANE(42),104,168,197,140,227,148,134,185,
        MH_PLANE(44),107,167,143,157,150,172,133,179,
        MH_LINE(46),111,166,150,155, MH_LINE(47),114,165,127,161,
        MH_LINE(43),119,167,135,163, MH_LINE(42),124,171,137,172
    );
    mh_cushion(197,141,32,2);
    mh_cushion(164,152,35,1);
    mh_cushion(128,164,38,0);
    /* Burgundy velour: a broad darker back, pooled light at the far
     * right, creases at the two seams and a narrow rolled upper edge. */
    for (int u=0;u<96;u++) {
        int x=137+u;
        int a=181-(u*11+8)/32,b=220-(u*7+7)/16;
        unsigned n=dx_rand(773+u);
        dx_box(x,a,1,b-a+2,0x260e1d);
        dx_box(x,a+1,1,b-a-1,0x430f21);
        dx_box(x,a+1,1,5,0x681527);
        dx_box(x,a+1,1,2,0x901826);
        if (u<77) dx_px(x,a,0xba2a28);
        if (u%32<2 || (n&15)==1)
            dx_box(x,a+5,1,3+(n&7),0x390e20);
        if (u%32==2) dx_box(x,a+1,1,5,0x721324);
        for (int i=0;i<4;i++,n>>=6) {
            int v=a+6+(n&31);
            if (v<b-2) dx_box(x,v,1,1+(n>>5&1),n&32?0x511221:0x3b1020);
        }
    }
    dx_glow(215,177,51,24,0xb81429,114);
    /* Near arm. Separate the plane facing the light from the side
     * facing the room. Round the leading corner before turning down. */
    MH_PAINT(
        MH_PLANE(40),102,169,138,183,138,222,102,199,
        MH_PLANE(42),103,168,138,182,138,218,103,198,
        MH_PLANE(43),103,167,137,180,137,193,103,181,
        MH_PLANE(44),103,166,110,164,141,178,135,184,
        MH_PLANE(46),104,166,111,165,139,178,133,180,
        MH_LINE(8),105,166,110,165, MH_LINE(47),109,165,136,177,
        MH_LINE(47),103,168,134,181, MH_LINE(45),104,170,131,181,
        MH_LINE(43),103,173,103,195, MH_LINE(44),104,170,104,185,
        MH_LINE(41),105,198,134,216,
        MH_PLANE(41),127,183,137,186,137,217,130,213
    );
    for (int i=0;i<62;i++) {
        unsigned n=dx_rand(i+786);
        int j=n%26,a=174+j/2;
        dx_box(105+j,a+(n>>8&15),1,1+(n>>16&3),(n&2)?0x501121:0x621225);
    }
    dx_glow(117,172,25,10,0xf43d21,78);
    /* Mortised corner and a little reflected colour in the boards. */
    MH_PAINT(
        MH_PLANE(1),134,183,143,181,143,231,136,234,
        MH_PLANE(4),135,184,142,182,142,230,136,232,
        MH_PLANE(5),135,184,138,185,138,232,135,230,
        MH_LINE(6),135,184,135,214, MH_LINE(3),139,190,139,230,
        MH_LINE(2),142,184,142,229,
        MH_PLANE(6),134,183,139,181,142,182,138,184,
        MH_LINE(8),134,183,139,181, MH_LINE(7),135,184,138,184,
        9,138,182,2,1, 6,137,190,1,11, 5,140,186,1,8,
        4,137,211,1,11, MH_LINE(3),138,234,138,239
    );
}
static void mh_plant(void)
{
    if (!dx_clip(145,95)) return;
    MH_PAINT(
        MH_PLANE(21),193,217,239,197,239,239,194,239,
        MH_PLANE(22),193,217,231,200,239,207,239,233,
        MH_PLANE(23),193,217,214,208,228,213,209,222,
        MH_LINE(9),193,217,232,230,
        MH_OVAL(2),231,219,13,5,
        MH_PLANE(1),218,199,238,199,236,219,221,219,
        MH_PLANE(4),219,202,223,202,225,218,221,217,
        5,221,204,1,8, 3,225,205,1,13, 18,229,205,1,12,
        MH_OVAL(2),228,200,10,3, MH_OVAL(1),228,199,9,2,
        MH_LINE(6),219,201,224,203
    );
    /* Long leaves start upright, then droop past the rim. */
    static const uint8_t blade[][4]={
        {194,142,183,170},{214,141,202,151},{230,143,224,145},
        {246,138,251,165},{202,151,193,188},{200,165,181,198},
        {220,151,208,174},{218,154,190,206},{255,133,253,198},
        {213,159,209,209},{226,166,216,220},{241,163,242,214}
    };
    for (int i=0;i<12;i++) {
        const uint8_t *p=blade[i];
        int x=228,y=200;
        for (int j=1;j<=12;j++) {
            int a=12-j,b=2*a*j;
            int u=(228*a*a+p[0]*b+p[2]*j*j+72)/144;
            int v=(200*a*a+p[1]*b+p[3]*j*j+72)/144;
            int l=33+(i%3)+(j>4 && j<9);
            dx_line(x,y,u,v,mh_ink[l]);
            if (j<11) dx_line(x+1,y+1,u+1,v+1,mh_ink[l-1]);
            if (j>=3 && j<7) dx_line(x-1,y,u-1,v,mh_ink[l+1]);
            x=u;y=v;
        }
    }
}

/* Five stops per piece. The last two rows are the amethyst and
 * champagne spacer beads. */
static const uint32_t mh_glass[][5]={
    {0x080f20,0x002441,0x005c98,0x00ced8,0xa9fff0},
    {0x341020,0x82300a,0xda6a00,0xffbd18,0xfff8ab},
    {0x21091c,0x710321,0xe1081c,0xff480d,0xffcf4e},
    {0x0c121a,0x1b3005,0x3f730c,0xa0ca0e,0xf4fc73},
    {0x200e23,0x422044,0x83445c,0xcf8885,0xffde9e},
    {0x351923,0x8c4234,0xc77b48,0xffbd70,0xffeed3}
};

/* Tarnished brass spacers and blown beads. The cord can be seen
 * through the transparent centre of each bead. */
static void mh_bead(int x,int y,int r,int type,int mute)
{
    if (!dx_clip(y-r,r*2+1)) return;
    const uint32_t *c=mh_glass[type];
    dx_disc(x,y,r,0x230f1c);
    uint32_t top=mute ? 0x36293b:c[1];
    uint32_t lower=mute ? 0x715162:c[3];
    dx_disc(x,y,r-1,top);
    dx_oval(x,y+1,r-1,r-2,mute ? 0x493448:c[2]);
    dx_wash(x,y-r+1,1,2*r-1,mute?0x221829:c[1],144);
    dx_box(x-r+2,y,1,r-2,lower);
    dx_box(x+1,y+1,1,r-2,lower);
    dx_box(x-1,y+r-2,r/2,1,lower);
    dx_box(x-r/2,y-r+1,r/2,1,mute ? 0xbe8a71:0xffedb0);
    dx_px(x+1,y+r-2,mute?0x91616c:c[4]);
    dx_px(x+r-1,y-1,mute?0x906054:0xffb24f);
    if (!mute) {
        dx_px(x-r+2,y-1,c[4]);
        dx_px(x+r-2,y-r/2,0xffe791);
        dx_px(x+1,y-2,c[3]);
        dx_px(x-1,y+1,c[3]);
    }
}
static void mh_brass(int x,int y)
{
    if (!dx_clip(y-2,5)) return;
    DX_PAINT(x-3,y-2,
        DX_BOX(1,0,5,5,0x28111e),DX_BOX(0,1,7,3,0x46201f),DX_BOX(1,1,5,2,0x995125),
        DX_BOX(1,1,2,1,0xffda7d),DX_PX(5,2,0xfc9828));
}

/* The field within a drop contains a twisted ribbon of colour. The
 * illuminated area spreads from a small bright pool at the foot up
 * through the body. Fresnel reflections stay on the outer curve. */
#if defined(__GNUC__)
__attribute__((noinline))
#endif
static void mh_lens(const Dx *s,int x,int y,int index,int power,int tilt,int mute)
{
    static const uint8_t radii[][2]={{18,22},{19,21},{17,20},{18,20}};
    int w=radii[index][0],h=radii[index][1];
    if (!dx_clip(y-h-5,2*h+11)) return;
    const uint32_t *c=mh_glass[index];
    /* Seventeen inks, each also weighted once for the glass. */
    int opacity=215+power/5,clear=mute?0:326;
    DxPixel ink[17];
#ifdef DX_RGB565
    uint32_t veil[17],weight=(opacity+4)>>3;
#define MH_TINT(old,v) dx_pack(dx_spread(old)*(32-weight)+veil[v])
#else
#define MH_TINT(old,v) dx_blend(old,ink[v],opacity)
#endif
    for (int i=0;i<=16;i++) {
        int k=i<16 ? i/4 : 3;
        uint32_t value=dx_mix(c[k],c[k+1],(i-k*4)*64);
        ink[i]=dx_ink(mute ? dx_mix(0x160e20,dx_mix(value,0x767085,158),39+i*7):value);
#ifdef DX_RGB565
        veil[i]=dx_spread(ink[i])*weight+DX_ROUND_565;
#endif
    }
    int gleam=s->focus==index;
    /* Across a bead every row shares the same refraction, swirl and
     * waterline at a given x. Keep integer rounding at the old points. */
    struct {int16_t square;int8_t x,tone,arc,light;} col[39];
    for(int i=-w;i<=w;i++){
        int rx=i*22/w,u=rx+tilt+2*index;
        col[i+w].x=rx;
        col[i+w].square=rx*rx;
        col[i+w].tone=5+rx/11;
        col[i+w].arc=u/2+dx_wave(u+index*13)/44;
        col[i+w].light=18-(power*36)/127-u/3+dx_wave(u+7)/50;
    }
    for (int j=-h;j<=h;j++) {
        if (!dx_clip(y+j,1)) continue;
        int ry=j*22/h, k=ry<0?-ry:ry;
        int r=dx_root(((w*w+13)*h*h-j*j*w*w)/(h*h));
        int a=x+(tilt*j)/y+dx_wave(j+index*7)/116;
        int row=y+j;
        /* The outline is opaque, and so is all of the first and last row. */
        if (k==22) {
            dx_stamp(a-r,row,2*r+1,1,ink[0]);
            continue;
        }
        DxPixel *dest=dx_row(row)+a;
        dest[-r]=dest[r]=ink[0];
        int lit=ry/7;
        /* The centre column darkens near both poles. */
        col[w].tone=5-(k>13);
        /* dx_rand of consecutive numbers below 65536. Its first product
         * goes up by the same step for each pixel. */
        unsigned seed=((j+27)*67-r+index*531)*0x7feb352du;
        DxPixel *to=dest+1-r;
        for (int i=w+1-r;i<w+r;i++,to++) {
            int depth=col[i].square+ry*ry;
            int v=lit+col[i].tone,swirl=ry+col[i].arc;
            if ((unsigned)(swirl-1)<6) v+=2;
            if (swirl>12 || (unsigned)(swirl+12)<3) ++v;
            int water=ry-col[i].light,late=0;
            if (water>=0) v+=water<2?5:3;
            /* Fresnel light belongs to the outer curve only. */
            if (depth>274) {
                int rx=col[i].x;
                if (water>=0) {
                    if (depth>=405) v-=3;
                    if (water<2 && depth>=380) v-=2;
                }
                if (depth>325) v+=ry>0?1:-1;
                if (depth>391) v-=3;
                if (depth>279 && ry< -9 && rx< -3 && rx> -13) late=3;
                if (depth<320 && ry>0 && rx<7) ++late;
                if (depth>352 && rx>11 && ry< -6) late+=4;
            }
            seed+=0x7feb352du;
            unsigned n=(seed^(seed>>15))*0x846ca68bu;
            n^=n>>16;
            if ((n&15)<2) {
                if ((n&15)==0) v-=2;
                else if ((n&31)==1) v+=2+(n>>6&3);
                else if ((n&127)==17) v=14;
            }
            v+=late;
            if (v<0) v=0;
            if (v>16) v=16;
            *to=depth<clear?MH_TINT(*to,v):ink[v];
        }
#undef MH_TINT
        int l=a-r+1, b=a+r-1;
        dx_px_ink(l,row,ink[ry>0?13:7]);
        dx_px_ink(b,row,ink[ry>0?5:10]);
        if (k>15) {
            dx_px_ink(l+1,row,ink[ry>0?16:10]);
            dx_px_ink(b-1,row,ink[ry<0?15:9]);
        }
    }
    if (mute) {
        dx_line(x-w/2-2,y+h-5,x-w/2+1,y+h-3,0x977b73);
        dx_box(x+w/2,y-h+4,2,1,0xa59082);
        return;
    }
    dx_glow(x-3,y+9-power/10,13,10,c[3],power*2/3);
    /* Late sunlight rims the glass opposite the window. */
    int p=x-w*2/3+tilt*(h*2/3)/y, q=y+h*2/3;
    int a=x+w*2/3-tilt*(h*2/3)/y, b=y-h*2/3;
    dx_glow(p,q,9,8,c[3],96+power);
    dx_glow(a,b,6,6,0xffc34b,104+power);
    dx_line(p-2,q-3,p+2,q+1,c[4]);
    dx_line(p-2,q-2,p+2,q+2,0xfffce0);
    DX_PAINT(a-2,b-2,DX_LINE(0,0,4,3,0xffedb3),DX_BOX(1,1,2,2,0xfffdf2));
    dx_px(p+3,q-1,c[4]);
    dx_px(p+2,q-2,0xffffff);
    dx_px(a-5,b-1,c[4]);
    /* Pinholes of trapped air and the glint of the high transom. */
    for (int j=0;j<4;j++) {
        unsigned n=dx_rand(index*427+j+11);
        int u=x-10+(int)(n%21),v=y-11+(int)(n>>10)%23;
        dx_px(u,v-1,c[1]);
        dx_px(u+1,v,c[2]);
        dx_px(u-1,v,c[4]);
        dx_px(u,v+1,c[3]);
    }
    dx_line(x-10,y-h+6,x-7,y-h+4,c[3]);
    dx_px(x-8,y-h+5,c[4]);
    if (power>94 || gleam) {
        DX_PAINT(p-2,q-3,DX_LINE(2,0,2,6,0xffface),DX_BOX(0,3,5,1,0xffffff));
    }
}

/* An oblique footprint of coloured light lands on a wall or the floor.
 * Its sweep follows that strand's motion and its breadth follows sound. */
static void mh_pool(int i,int swing,int height,int power)
{
    static const uint8_t cast[][2]={{12,77},{56,188},{88,204},{232,78}};
    int x=cast[i][0]-swing,y=cast[i][1]+(height-108)/6;
    if (!dx_clip(y-31,64)) return;
    const uint32_t *c=mh_glass[i];
    int w=15+power/10;
    dx_glow(x,y,w+6,17,c[3],42+power/2);
    for (int j=-w;j<w;j++) {
        int b=y-(2*j)/3+dx_wave(j+9)/41;
        /* The slant leaves most columns out of any one strip. */
        if (!dx_clip(b-4,13) || !dx_near(x+j,0)) continue;
        int a=(w*w-j*j)*(power+48)/(w*w);
        int gap=(w*w-j*j)*4/(w*w);
        dx_wash(x+j,b-gap,1,2*gap+1,c[3],a/3);
        dx_wash(x+j,b-gap,1,2,c[3],a);
        dx_wash(x+j,b+gap,1,1,c[4],a*2/3);
        dx_wash(x+j,b+gap+3,1,2,c[2],a/2);
    }
}

/* Three threads hang side by side. They lean by the same amount at any
 * height, on the same ties as dx_line, and never share a pixel. */
static void mh_cord(int x,int lean,int h,int mute)
{
    int side=lean<0?-1:1,wide=lean*side,bottom=h<dx_y1-1?h:dx_y1-1;
    int error=h/2+dx_y0*wide;
    DxPixel *p=dx_row(dx_y0)+x+side*(error/h);
    DxPixel gold=mute?dx_ink(0x7d5a43):dx_ink(0xd69142);
    error%=h;
    for (int y=dx_y0;y<=bottom;y++,p+=240) {
        p[-1]=dx_ink(0x271320);
        p[0]=gold;
        p[1]=dx_ink(0x382126);
        error+=wide;
        if (error>=h) {error-=h;p+=side;}
    }
}

static void mh_strand(const Dx *s,int i,int foreground)
{
    int anchor=37+55*i;
    int mute=(s->mute>>i)&1;
    int power=mute ? 0:s->meter[i];
    int y=168-s->v[i];
    int swing=dx_wave(s->t/2+13*i+5)*power/1940;
    int x=anchor+swing;
    int h=22-(i>1?2:i);
    if (!foreground) {
        if (!mute) mh_pool(i,swing,y,power);
        if (s->focus==i) dx_glow(x,y,28,32,mh_glass[i][3],66);
        return;
    }
    if (!dx_clip(0,y+h+31)) return;
    int knot=anchor+swing*(y-h)/y;
    if (dx_y0<=y-h) mh_cord(anchor,knot-anchor,y-h,mute);
    dx_line(x+swing*h/y,y+h,x+swing*(h+27)/y,y+h+27,0xf6b648);
    static const uint8_t shades[][5]={
        {5,4,0,0,0},{5,2,3,5,1},{1,4,2,4,2},{4,1,0,1,3}
    };
    for (int k=0;k<5;k++) {
        int r=k==4?4:k==1?6:5;
        int offset=k<3 ? -h-10-k*14:h+9+(k-3)*13;
        int b=y+offset;
        int a=anchor+swing*b/y;
        mh_bead(a,b,r,shades[i][k],mute);
        int z=b+(k<3?7:-7);
        mh_brass(anchor+swing*z/y,z);
    }
    mh_brass(x+swing*(h+27)/y,y+h+27);
    mh_lens(s,x,y,i,power,swing,mute);
}

static void dx_mixhudson(const Dx *s)
{
    if(dx_still(s)){
        mh_room();
        mh_corner();
        mh_banana();
        mh_table();
        mh_sofa();
        mh_plant();
    }
    if(!dx_live(s))return;
    for (int i=0;i<4;i++) mh_strand(s,i,0);
    for (int i=0;i<4;i++) mh_strand(s,i,1);
}
#undef MH_LINE
#undef MH_OVAL
#undef MH_PLANE
#undef MH_PAINT
