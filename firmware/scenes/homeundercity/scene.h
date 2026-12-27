/* SPDX-License-Identifier: GPL-3.0-only */
/* UNDERCITY • HOME. Looking down the platform, after the last rush.
 * The car, lights, paving and glazing all meet at the same point. */
enum {
    HT_VX=194, HT_VY=122,
    HT_BLACK=0x0c0c19, HT_INK=0x161524, HT_INDIGO=0x242236, HT_WINE=0x45232c,
    HT_BRICK=0x863725, HT_ORANGE=0xdb5928, HT_COPPER=0xac592b,
    HT_HONEY=0xed973e, HT_GOLD=0xffc25c, HT_MILK=0xffe196, HT_CORE=0xfff7d3,
    HT_STEEL=0x47536c, HT_FOG=0x85849c, HT_TIN=0x524454, HT_SHADE=0x2d2c3f
};

/* The passing train is painted again for every picture, so its columns
 * stay whole beside the small painters (DX_HOT). */
/* u is the distance along a car, in pixels at the left picture edge.
 * Work down one column at a time so both ends of every rib and sash
 * agree, even where whole windows occupy only two or three pixels. */
/* Two cores can paint a column each. Every slice names its own. */
typedef struct { int x; unsigned scale,origin; DxPixel *to; } HtSlice;
static HtSlice ht_column_at(int x)
{
    /* u/194, exact for 0 <= u < 65536. 5405*194 is 2^20-6.
     * Fold the two constants once for every rib in the same column. */
    return (HtSlice){x,(HT_VX-x)*5405u,(HT_VY*x+HT_VX/2)*5405u+2048u,dx_scratch.train};
}
static inline __attribute__((always_inline)) int ht_y(HtSlice p,int v)
{
    return (v*p.scale+p.origin)>>20;
}
/* Convert the hundreds of constant swatches at compile time. */
#define ht_bar(p,a,b,ink) ht_span(p,a,b,dx_ink(ink))
#define ht_pick(p,a,b,when,one,other) ht_span(p,a,b,(when)?dx_ink(one):dx_ink(other))
DX_HOT static void ht_span(const HtSlice *p,int top,int bottom,DxPixel color)
{
    int a=ht_y(*p,top),b=ht_y(*p,bottom);
    if(a<b)dx_fill(p->to+a,b-a,color);
}
/* The straight parts of the sash and doors have the same section in
 * every column. Project each colour boundary just once, in order.
 * A strip keeps its stops relative to its start. HT_TRIM takes them
 * that way, so a rounded corner can move the whole strip. */
#define HT_EDGE(stop,ink) (stop)-HT_FROM,DX_COLOUR(ink)
#define HT_STRIP_AT(p,at,base,...) do { enum { HT_FROM=base }; \
    static const uint8_t edges[]={__VA_ARGS__,0}; ht_strip(p,at,edges); } while(0)
#define HT_STRIP(p,from,...) HT_STRIP_AT(p,from,from,__VA_ARGS__)
#define HT_TRIM(p,at,...) HT_STRIP_AT(p,at,0,__VA_ARGS__)
DX_HOT static void ht_strip(const HtSlice *p,int start,const uint8_t *edge)
{
    unsigned origin=start*p->scale+p->origin;
    int a=origin>>20;
    DxPixel *to=p->to+a;
    while(*edge) {
        int b=(*edge*p->scale+origin)>>20;
#ifdef DX_RGB565
        DxPixel c=edge[1]|(edge[2]<<8);
        edge+=3;
#else
        DxPixel c=(edge[1]<<16)|(edge[2]<<8)|edge[3];
        edge+=4;
#endif
        if(a<b)to=dx_fill(to,b-a,c);
        a=b;
    }
}
DX_HOT static void ht_reflect(const HtSlice *p,int top,int bottom,DxPixel color,int power)
{
    if(power<=0)return;
    int a=ht_y(*p,top),b=ht_y(*p,bottom);
#ifdef DX_RGB565
    if(power<4)return;
    unsigned w=power>=252?32:(power+4)>>3;
    unsigned base=dx_spread(color)*w+DX_ROUND_565;
    /* A column is a stack of flat bars. Work out the light once
     * for each and keep it until the colour changes. */
    if(a>=b)return;
    DxPixel *to=p->to+a,*end=p->to+b;
    for(unsigned next=*to;;) {
        unsigned old=next,lit=dx_pack(dx_spread(old)*(32-w)+base);
        do {
            *to++=lit;
            if(to==end)return;
            next=*to;
        } while(next==old);
    }
#else
    for(;a<b;a++)p->to[a]=dx_blend(p->to[a],color,power);
#endif
}
DX_HOT static int ht_round(int u,int edge)
{
    static const uint8_t quarter[]={9,6,4,3,2,2,1,1,1};
    int d=u<edge-u?u:edge-u;
    return (unsigned)d<9?quarter[d]:0;
}

/* Winter coat, headphones, a striped scarf and a wool cap. The head
 * has its own nod. Keep the chin, back collar and hat on different
 * contours, even in the silhouette of someone half asleep. */
/* Keep the three interiors out of the column loop. Inlining their
 * drawing commands increases the size of the FM-1 renderer. */
static __attribute__((noinline)) void ht_reader(const HtSlice *p,int u,int style,int nod)
{
    int face=style&1?-1:1;
    int k=(u-47)*face;
    if(k< -46||k>46) return;
    int e=k+6;
    int top=120+(e*e)/106+(k>23?(k-23)/2:0);
    DxPixel cloth=style&2?dx_ink(0x233241):dx_ink(0x302332);
    if(top<161) {
        ht_bar(p,top,162,HT_WINE);
        ht_pick(p,top+1,162,k>26,HT_SHADE,HT_INK);
        ht_span(p,top+3,top+7,cloth);
        if(k<6) {
            ht_bar(p,top+9,top+13,0x42303a);
            if(k> -35) ht_span(p,top+14,top+16,cloth);
        }
        if(k>9&&k<35) ht_bar(p,143+(k-9)/2,147+(k-9)/2,0x67433b);
    }
    if(k< -30||k>26) return;
    int v=k-3-nod;
    if(v>=-22&&v<=22) {
        int h=nod+v/6, b=96+h, l=118+h-(v>16?(v-16)/2:0);
        ht_bar(p,87+h,l,0x251a29);
        if(v>=7&&v<21) {
            ht_bar(p,b-3,l,0x5c322b);
            ht_bar(p,b+2,l-5,0x8b4627);
            if(v>=14) {
                ht_bar(p,b-2,b+2,0x321c24);
                ht_bar(p,b+2,b+3,HT_HONEY);
            }
            if(v>=19) ht_bar(p,b+4,b+8,0xbe6931);
            ht_bar(p,l-3,l,0x44232b);
        }
        if(v>=20) ht_bar(p,b+4+v-20,b+9,0xc47234);
        if(v==18||v==19) ht_bar(p,b+11,b+12,HT_WINE);
        if(v>-18&&v<8) {
            int dist=v<0?-v:v;
            if(dist<=7) {
                int a=dx_rad(10,7,dist);
                ht_bar(p,b-a,b+a+1,0x171626);
                if(a>3) ht_bar(p,b-a+2,b+a-1,HT_STEEL);
                if(a>5) ht_bar(p,b-a+5,b+a-3,HT_INDIGO);
                if(v==3) ht_bar(p,b-3,b,HT_FOG);
            }
        }
    }
    if(v>=-25&&v<=22) {
        int a=68+nod+(v+3)*(v+3)/33;
        int b=88+nod+v/6;
        if(a>b-3) a=b-3;
        DxPixel wool=style&2?dx_ink(0x8f3829):dx_ink(0x352334);
        ht_span(p,a,b+5,wool);
        if(v<13) ht_pick(p,a+2,b,style&2,0x512631,0x221b2b);
        ht_pick(p,a,a+2,v>8,0xe88d38,0x78402c);
        if((v+25)%4==1) ht_bar(p,b-3,b+3,0x191522);
        if(v> -20 && v<17 && v%5==0) ht_bar(p,a+3,b-5,0x432736);
        ht_bar(p,b+4,b+6,HT_INK);
        if(v> -6&&v< -2) ht_bar(p,a,b+2,0x13121e);
        if(v==-2) ht_bar(p,a+1,b,HT_STEEL);
    }
    int c=114+k/5+(k>19?(k-19)/2:0);
    ht_bar(p,c,c+7,0x271b29);
    ht_pick(p,c+2,c+5,style&2,0x6b3831,0x533032);
    if(k> -18&&k<22) {
        ht_bar(p,c+6,c+10,0x8e4330);
        ht_bar(p,c+8,c+10,0x41242e);
    }
    if(k>19&&k<26) ht_bar(p,c+4,c+15+(26-k)*2,0x492738);
}

/* A lit far wall, luggage rail, loop handles and reflected strips of
 * tube light. Keep a broad dark rubber seal on the glass. */
DX_HOT static __attribute__((noinline)) void ht_window(const HtSlice *p,int u,int coach,const Dx *s)
{
    int bend=ht_round(u,105),a=33+bend,b=166-bend;
    int margin=u<105-u?u:105-u;
    HT_TRIM(p,a-2,HT_EDGE(2,HT_TIN),HT_EDGE(8,HT_BLACK),HT_EDGE(11,0x763325));
    HT_TRIM(p,b-6,HT_EDGE(6,HT_BLACK),HT_EDGE(9,0x99816a));
    if(margin<4) { ht_bar(p,a,b,HT_BLACK); return; }
    a+=6;b-=6;
    if(margin<6) { ht_bar(p,a,b,HT_COPPER); return; }
    ht_bar(p,a+3,49,0xc96528);
    HT_STRIP(p,49,HT_EDGE(50,HT_GOLD),HT_EDGE(52,HT_CORE),HT_EDGE(54,HT_GOLD),
        HT_EDGE(55,0xc96528),HT_EDGE(60,0xa04322),HT_EDGE(64,HT_MILK),
        HT_EDGE(70,HT_GOLD),HT_EDGE(74,0xf59832),HT_EDGE(77,HT_COPPER),
        HT_EDGE(79,0xf59832),HT_EDGE(81,HT_MILK),HT_EDGE(120,0xf59832),
        HT_EDGE(121,0xc96528),HT_EDGE(126,0xffbb4c),HT_EDGE(158,0x933821));
    ht_bar(p,158,b,0xc96528);
    if(u>=21&&u<=79) {
        int h=ht_round(u-21,58);
        ht_bar(p,88+h,121-h,HT_WINE);
        if(u>23&&u<77) ht_bar(p,92+h,119-h,0x472131);
    }
    if((u>=12&&u<=16)||(u>=83&&u<=87)) {
        ht_bar(p,50,157,HT_WINE);
        if(u==15||u==86) ht_bar(p,53,154,HT_MILK);
    }
    int j=(u+coach*5+dx_wave(s->t/4)/37)%28;
    if(j<3) ht_bar(p,62,80,0x7c3826);
    if(j<6||j>=24) {
        int d=j>20?j-29:j-1;
        int r=dx_rad(7,5,d);
        if(r>=0) {
            ht_bar(p,81-r,83-r,HT_WINE);
            ht_bar(p,81+r,84+r,HT_WINE);
            if(r<4) ht_bar(p,81-r,83+r,HT_WINE);
        }
    }
    if((coach&3)!=2||s->v[0]>65)
        ht_reader(p,u,coach,dx_wave((s->t>>2)+coach*11)/67);
    /* A fuller car throws a wider pool of amber through the glass.
     * Keep a reading of Weight even between station stops. */
    int spill=s->v[1]+(u*5%43);
    ht_reflect(p,58,82,dx_ink(HT_MILK),spill);
    ht_reflect(p,128,155,dx_ink(HT_HONEY),spill/3);
    if(u>=76&&u<80) {
        ht_bar(p,45,161,0x241d2a);
        if(u==79) ht_bar(p,51,160,0x815044);
    }
    if(u<13||u>91) ht_reflect(p,a,b,dx_ink(0x34192a),89);
    int shine=(p->x*37+33)%97;
    if(shine<4) ht_reflect(p,a,b,dx_ink(0xffcb7d),31);
    int band=(p->x*5+87)%146;
    ht_reflect(p,a+band/2,a+band/2+8,dx_ink(HT_MILK),22);
    HT_TRIM(p,b,HT_EDGE(2,0x675048),HT_EDGE(4,0x231c29));
}

/* Twin leaves slide behind the jambs. Looking through the gap one can
 * see another bench and the fixed brass stanchion down the aisle. */
DX_HOT static __attribute__((noinline)) void ht_doors(const HtSlice *p,int u,int opening,DxPixel metal)
{
    int k=u-59,d=k<0?-k:k,edge=59-d,round=ht_round(u,118);
    int gap=opening/178;
    int jamb=edge<3;
    ht_bar(p,23+round,(jamb?26:30)+round,HT_INK);
    ht_bar(p,jamb?245:d<gap?234:237,246,HT_INK);
    if(jamb) {
        ht_pick(p,26+round,245,edge==1,0x847377,HT_BLACK);
        return;
    }
    if(d<gap) {
        ht_bar(p,23+round,32,HT_INK);
        HT_STRIP(p,32,HT_EDGE(34,0xf6a241),HT_EDGE(40,HT_MILK),
            HT_EDGE(41,0xf6a241),HT_EDGE(52,HT_COPPER),HT_EDGE(55,0xf6a241),
            HT_EDGE(58,HT_MILK),HT_EDGE(78,0xf6a241),HT_EDGE(81,HT_WINE),
            HT_EDGE(124,0x312333),HT_EDGE(129,HT_WINE),HT_EDGE(142,0xd76626),
            HT_EDGE(143,0xf6a241),HT_EDGE(158,0x76222a),HT_EDGE(160,0xf6a241),
            HT_EDGE(164,HT_HONEY),HT_EDGE(187,0x4e282c),HT_EDGE(195,HT_INK),
            HT_EDGE(196,0x965033),HT_EDGE(197,HT_GOLD),HT_EDGE(224,0x965033),
            HT_EDGE(225,0xf6a241),HT_EDGE(228,0x973f24),HT_EDGE(230,0xf6a241),
            HT_EDGE(232,HT_MILK),HT_EDGE(234,0xf6a241));
        int yy=203+d/4;
        ht_bar(p,yy,yy+2,HT_COPPER);
        if(d>17&&d<21)ht_bar(p,74,188,0xae4833);
        if(k> -12 && k< -6)ht_pick(p,35,205,k==-9,HT_MILK,0x6f362b);
    } else {
        int j=d-gap;
        ht_bar(p,30+round,j<3?237:32+round,0x282233);
        if(j>=3)ht_bar(p,236,237,0x282233);
        if(!j) {
            /* The last sliver of window light falls between pixel
             * columns. Carry its coverage into the rubber seal. */
            int edgeLight=(opening%178)*255/178;
            ht_reflect(p,34,83,dx_ink(HT_MILK),edgeLight);
            ht_reflect(p,83,185,dx_ink(HT_BRICK),edgeLight);
            ht_reflect(p,185,222,dx_ink(HT_HONEY),edgeLight);
            return;
        }
        if(j<3) return;
        /* The seals and the window cover the centre of each leaf.
         * Stop the metal at their inside edges, even at full zoom. */
        int side=j<7||j>50,glass=j>=10&&j<=45;
        ht_span(p,32+round,side?35:glass?58:236,metal);
        ht_bar(p,33+round,35+round,0x867376);
        if(side || glass) ht_span(p,side?233:139,236,metal);
        ht_bar(p,233,234,0x896f6a);
        if(side) {
            ht_pick(p,35,233,j==4||j==51,0xa48670,0x372d39);
            return;
        }
        ht_bar(p,225,226,0x94796b);
        ht_bar(p,228,233,HT_TIN);
        if(glass) {
            int r=ht_round(j-10,35),a=49+r,b=148-r;
            int lit=j>=13&&j<43;
            ht_bar(p,a-1,a,0xad805b);
            ht_bar(p,b,b+2,0xad805b);
            ht_bar(p,a,lit?a+5:b,HT_BLACK);
            if(lit) {
                ht_bar(p,b-4,b,HT_BLACK);
                ht_bar(p,a+5,64,0xaa4923);
                HT_STRIP(p,64,HT_EDGE(69,HT_MILK),HT_EDGE(71,0xaa4923),
                    HT_EDGE(76,HT_COPPER),HT_EDGE(81,HT_HONEY),HT_EDGE(84,HT_BRICK),
                    HT_EDGE(89,HT_HONEY),HT_EDGE(94,0x54252c),HT_EDGE(120,0x241f31),
                    HT_EDGE(125,0x54252c),HT_EDGE(137,HT_HONEY));
                ht_bar(p,137,b-4,0xaa4923);
                if(j%19<4)ht_pick(p,a+8,b-4,j%19==1,HT_GOLD,0x683029);
                if(j<17||j>38)ht_reflect(p,a+4,b-4,dx_ink(0x321e26),127);
                ht_bar(p,b-3,b-2,0x674230);
            }
        }
        if((j==13||j==41)&&k<0) ht_bar(p,185,192,HT_INK);
        if(j>11&&j<22&&k>0) {
            ht_bar(p,153,164,0x292535);
            ht_bar(p,154,157,0xd09c69);
            if(j%3)ht_bar(p,159,161,HT_INDIGO);
        }
        if(j==32||j==33)ht_reflect(p,164,224,dx_ink(HT_CORE),21);
    }
}
DX_HOT static int ht_light(int x,int c,int w)
{
    int d=x>c?x-c:c-x;
    return d>=w?0:((w-d)*127/w);
}
DX_HOT static void ht_slice(const Dx *s,const HtSlice *p,int travel,int doors)
{
        int x=p->x;
        int w=x*HT_VX/(HT_VX-x)+travel+1024;
        int u=w&255,coach=(w>>8)&3;
        unsigned n=dx_rand(w&1023);
        /* One lamp per column at most. Each cut is the centre
         * plus the radius of the lamp on its left. */
        static const uint8_t lamps[5][2]={{28,29},{100,16},{138,9},{159,6},{173,4}};
        const uint8_t *lamp=lamps[x<57?0:x<116?1:x<147?2:x<165?3:4];
        int beam=ht_light(x,lamp[0],lamp[1]);
        /* The ribbed shade reflected in the steel is on the platform.
         * Keep that grain still while rivets, chips and doors pass. */
        int bounce=beam/2+((dx_rand(x)>>7)&31);
        DxPixel steel=dx_ink(dx_mix(0x494050,0xebb168,bounce));
        DxPixel rim=dx_ink(dx_mix(0x7a716d,HT_MILK,beam+28));
        HT_STRIP(p,0,HT_EDGE(3,HT_BLACK),HT_EDGE(8,HT_SHADE));
        HT_STRIP(p,249,HT_EDGE(251,HT_BLACK),HT_EDGE(256,HT_TIN),
            HT_EDGE(257,HT_BLACK),HT_EDGE(258,0x635258),HT_EDGE(267,HT_BLACK));
        /* Every window covers rows 42..156, even in the rounded
         * corners. Leave that steel and the doorway unpainted. */
        int bay=u<115 || u>=239;
        ht_span(p,8,u<106?42:bay?247:32,steel);
        if(u<106 || !bay)ht_span(p,u<106?157:245,247,steel);
        ht_bar(p,10,11,HT_FOG);
        HT_STRIP(p,12,HT_EDGE(18,HT_TIN),HT_EDGE(22,HT_INK));
        ht_span(p,22,23,rim);
        ht_bar(p,24,28,HT_SHADE);
        if(u%8==3)ht_bar(p,11,13,HT_BLACK);
        if(bay) {
            HT_STRIP(p,174,HT_EDGE(177,HT_WINE),HT_EDGE(179,0xf68832),HT_EDGE(193,HT_WINE));
            ht_bar(p,179,191,dx_mix(0x843020,0xff9739,beam+s->v[1]));
            ht_span(p,192,193,rim);
            /* Scale never exceeds one pixel per row. Walk the six ribs
             * together. Where edges collapse at distance the last one
             * stays. The row below the ribs keeps its steel. */
            DxPixel shade=dx_ink(HT_SHADE),tin=dx_ink(HT_TIN);
            DxPixel *to=p->to,*foot=to+ht_y(*p,246),keep=*foot;
            unsigned scale=p->scale,edge=198*scale+p->origin;
#define HT_RIB(ink) to[edge>>20]=ink; edge+=scale
            for(int j=6;j;j--) {
                HT_RIB(shade); HT_RIB(shade); HT_RIB(shade); HT_RIB(rim);
                HT_RIB(steel); HT_RIB(tin); HT_RIB(tin); HT_RIB(steel);
            }
#undef HT_RIB
            *foot=keep;
            if(u<106) ht_window(p,u,coach,s);
            if(u>=107&&u<114&&u%3==0) ht_span(p,29,246,u==108?dx_ink(HT_SHADE):rim);
            if(u>=245&&u<252) {
                ht_bar(p,99,137,HT_INK);
                for(int j=0;j<7;j++)ht_bar(p,101+j*5,103+j*5,HT_FOG);
            }
            if(u==254)ht_bar(p,9,246,HT_BLACK);
            if((n&15)==0) ht_bar(p,171,174,HT_INK);
        } else if(u>=118&&u<=236) ht_doors(p,u-118,doors,steel);
        else ht_span(p,23,245,u==116||u==238?rim:dx_ink(HT_SHADE));
        ht_span(p,247,249,rim);
        if(beam>62) {
            ht_reflect(p,7,28,dx_ink(HT_GOLD),beam-24);
            ht_reflect(p,27,167,dx_ink(HT_HONEY),beam/3);
            ht_reflect(p,168,249,dx_ink(HT_HONEY),beam-56);
        }
        if(beam>91||s->hit>80) {
            int spec=dx_clamp(beam-88,0,39);
            ht_reflect(p,8,17,dx_ink(HT_CORE),4*spec);
            ht_reflect(p,174,243,dx_ink(HT_GOLD),(spec*(64+s->v[3]))/62);
            if(s->hit>80) ht_reflect(p,61,95,dx_ink(HT_MILK),(s->hit-80)/2);
        }
        if(n%3==1) {
            int h=(n>>8)%79+166;
            ht_span(p,h,h+1+(n&1),n&16?rim:dx_ink(HT_SHADE));
        }
}

/* The independent painter accepts an arbitrary horizontal clip. */
static void ht_car(const Dx *s,int travel,int doors)
{
    for(int x=dx_x0;x<178&&x<dx_x1;x++) {
        HtSlice p=ht_column_at(x);
        int a=ht_y(p,0),b=ht_y(p,267);
        if(b>240)b=240;
        if(a>=dx_y1)break;
        if(b<=dx_y0)continue;
        int start=a>dx_y0?a:dx_y0;
        int bottom=b<dx_y1?b:dx_y1;
        ht_slice(s,&p,travel,doors);
        DxPixel *src=dx_scratch.train+start;
        for(int y=start;y<bottom;y++) dx_row(y)[x]=*src++;
    }
}

/* The edge and the reflected lights converge at the train's far end.
 * A faint second reflection skips where the terrazzo joints break it. */
static void ht_platform(const Dx *s,int travel)
{
    if(!dx_clip(HT_VY,240-HT_VY)) return;
    DX_PAINT(0,HT_VY,
        DX_GRAD(0,0,240,118,0x16131f,0x3b3343));
    for(int y=dx_clamp(dx_y0,HT_VY,240);y<dx_y1;y++) {
        int d=y-HT_VY;
        int x=HT_VX-d*10/7;
        unsigned n=dx_rand(y*23);
        int shimmer=(int)(n&3)-1;
        int w=d*19/64;
        dx_box(x,y,w+4,1,HT_INK);
        dx_box(x+2,y,w,1,0xa55924);
        dx_box(x+2,y,w*4/5,1,(n&4)?0xffbb41:0xf9942e);
        dx_px(x+2,y,HT_GOLD);
        if(w>=3) {
            int p=(d*3/2-d*d/335)&3;
            if(p<3) for(int i=0;i<5;i++) {
                int k=x+3+w*(2*i+1)/11;
                dx_box(k,y,1+w/17,1,p?0x99451d:HT_MILK);
            }
        }
        x+=w+4;
        if(x>=222)continue;
        int border=dx_clamp((222-x)/2,0,17);
        dx_box(x,y,border,1,0x534351);
        unsigned scatter=n;
        for(int j=0;j<16;j++) {
            int a=x+scatter%150;
            if(a<221) dx_box(a,y,1+(scatter>>12&3),1,
                               (scatter&8)?0x2e2537:0x604e53);
            scatter=scatter*1664525u+1013904223u;
        }
        for(int i=0;i<3;i++) {
            int p=171-i*18-d*(i+2)/17+shimmer;
            if(p<x+4) continue;
            int w1=1+((n>>(i*3+6))&3)+d/21;
            int a=s->v[3]+s->meter[i]/4+(int)((n>>(6*i))&63);
            dx_wash(p-w1,y,w1*2,1,HT_HONEY,a/2);
            dx_wash(p-w1/2,y,w1,1,0xf98d35,a/2);
            if(a>66)dx_wash(p-1,y,1+(n&3),1,HT_GOLD,a);
            if(!(n&3))dx_wash(p,y,1,1,HT_CORE,a+49);
        }
    }
    dx_line(HT_VX,HT_VY,141,239,HT_SHADE);
    dx_line(HT_VX,HT_VY,138,239,0x655058);
    static const uint8_t joints[]={135,139,146,156,172,197,234};
    for(int j=0;j<7;j++) {
        int y=joints[j],x=HT_VX-(y-HT_VY)*10/7;
        dx_line(x,y,236,y+3,0x181827);
        if(j>2) dx_line(x+3,y+1,x+16,y+2,0x83512c);
    }
    /* Broken amber bands from the doors. */
    for(int i=0;i<105;i++) {
        unsigned n=dx_rand(i+441);
        int y=146+n%94;
        int x=198-(y-HT_VY)*8/7+(n>>8&31);
        int light=((x*HT_VX/dx_clamp(HT_VX-x,8,196)+travel+1024)&255);
        if(light>130&&light<219)
            dx_wash(x,y,1+(n>>16&7),1,n&8?0xffae4d:0xf7732f,30+s->v[3]);
    }
}

/* Receding steel and concrete joists, conduit and the hanging lamps
 * reflected in the train. */
static void ht_ceiling(const Dx *s)
{
    if(!dx_clip(0,123))return;
    DX_PAINT(0,0,
        DX_GRAD(0,0,240,123,0x161423,0x090b17));
    static const uint8_t girder[]={4,39,63,78,89,97,103,107,111,114,116,118};
    for(int i=0;i<12;i++) {
        int y=girder[i],h=1+(120-y)/9;
        int x=y*3/2;
        dx_box(x,y,232-x,h,HT_SHADE);
        dx_box(x,y+h-1,236-x,h/2+1,HT_BLACK);
        dx_line(x,y,226,y,0x56434a);
        dx_line(x+5,y+2,219,y+2,HT_INDIGO);
        for(int j=0;j<10;j++) {
            int u=x+(j+1)*(221-x)/12;
            dx_box(u,y+1,1+h/6,h/2,HT_INK);
            if(j%3==1)dx_px(u,y+1,0x876453);
        }
    }
    for(int i=0;i<4;i++) {
        int x=37+i*8;
        dx_line(x-3,0,HT_VX,HT_VY,HT_BLACK);
        dx_line(x-2,0,HT_VX,HT_VY,0x443139);
        dx_line(x-1,0,HT_VX,HT_VY,HT_TIN);
        dx_line(x,0,HT_VX,HT_VY,i==2?0xbc773f:0x735040);
        dx_line(x+1,0,HT_VX,HT_VY,HT_INK);
    }
    for(int i=0;i<5;i++) {
        int x=216+i*4;
        dx_line(x,0,HT_VX,HT_VY,0x523841);
    }
    int air=s->v[3];
    for(int i=0;i<6;i++) {
        static const uint8_t depth[]={124,71,41,23,13,7};
        int d=depth[i],x=HT_VX-d*44/64,y=HT_VY-d+d*s->v[0]/576;
        int w=1+d/13,h=1+d/4,b=1+d/7;
        int power=dx_clamp(22+air+i*4+s->meter[i%4]/4,1,192);
        if(i<4) {
            dx_box(x-w+2,HT_VY-d-4,2,y-(HT_VY-d)+6,HT_BLACK);
            dx_box(x+b+w-2,HT_VY-d+h-8,2,y-(HT_VY-d)+8,HT_BLACK);
            dx_box(x-w+3,HT_VY-d-4,1,y-(HT_VY-d)+4,0x69524d);
        }
        dx_glow(x+b/2,y+h/2,w*4,h,0xff9a4a,power/2);
        dx_quad(x-w-2,y,x+w+1,y,x+b+w,y+h,x+b-w,y+h+1,HT_BLACK);
        dx_line(x-w-2,y,x+b-w,y+h,0x816154);
        for(int k=-1;k<2;k++) {
            int u=x+2*k*w/3;
            dx_line(u,y+1,u+b,y+h-2,HT_GOLD);
            if(w>4)dx_line(u+1,y+1,u+b+1,y+h-3,HT_CORE);
            if(w>6)dx_line(u-1,y+1,u+b-1,y+h-3,0xffffca);
        }
        dx_line(x+b-w+1,y+h,x+b+w-1,y+h,0xb5845e);
        dx_glow(x+b/2,y+h/2,w+air/5,h/2+air/6,0xffc067,power/2);
        dx_glow(x+b/2,y+h/2,w+1,h/2,0xffd18a,43+s->v[0]);
    }
}

/* The near I-beam occludes the far end of the train. The tiles are
 * fixed to the platform side, catching the copper of the painted web. */
static void ht_column(void)
{
    if(!dx_near(207,36))return;
    DX_PAINT(0,0,
        DX_GRAD(215,0,25,240,0x221e2b,0x744141));
    for(int x=215;x<240;x++) {
        int z=x-HT_VX;
        int a=HT_VY-z*5/2,b=HT_VY+z*5/3;
        DX_PAINT(x,a-5,
            DX_BOX(0,0,1,5,HT_INK),DX_BOX(0,3,1,2,0x84442f));
        dx_box(x,a,1,b-a,dx_mix(0x5c3738,0xffd490,(x-214)*8));
        dx_box(x,HT_VY-z/2,1,z/3,HT_INDIGO);
        dx_box(x,b,1,5,HT_BLACK);
        dx_box(x,b+5,1,240-b-5,0x242335);
    }
    for(int j=0;j<11;j++) {
        int n=j*18-108;
        int a=HT_VY+n/2,b=HT_VY+n;
        dx_line(217,a,239,b,HT_WINE);
        if(j!=5)dx_line(217,a+1,239,b+1,0xfcaf6c);
        dx_line(218,HT_VY+n*5/9,218,HT_VY+(n+18)*5/9,0x774341);
        int x=j&1?232:224;
        dx_line(x,HT_VY+n*(x-194)/45,x,HT_VY+(n+18)*(x-194)/45,0x754143);
    }
    DX_PAINT(0,0,
        DX_BOX(178,0,39,226,HT_BLACK),DX_BOX(179,0,35,223,0x472537),
        DX_BOX(181,0,32,216,0x833527),DX_BOX(181,0,4,216,0xb24422),
        DX_BOX(182,0,1,216,0xf18b3a),DX_BOX(186,0,2,215,HT_WINE),
        DX_BOX(188,0,17,215,0xa13c22),DX_BOX(206,0,3,215,0x632029),
        DX_BOX(210,0,2,215,0x2b1b2b),DX_BOX(213,0,1,215,0x95472a));
    for(int j=0;j<2;j++) {
        int y=101+14*j;
        DX_PAINT(0,y,
            DX_BOX(181,0,32,9,0xe5a461),DX_BOX(187,0,18,8,0xffda94),
            DX_BOX(206,0,5,9,0x9f6247),DX_BOX(181,0,6,1,HT_MILK));
    }
    for(int i=0;i<254;i++) {
        unsigned n=dx_rand(i+9140);
        int x=181+n%31,y=(n>>10)%217;
        dx_box(x,y,1,1+(n>>23&3),n&16?0x6a2625:0x923922);
        if((n&12)==0)dx_px(x,y+1,0xe98639);
    }
    for(int j=0;j<8;j++) for(int i=0;i<2;i++) {
        int x=i?203:190,y=9+27*j;
        if(y>95&&y<128)continue;
        DX_PAINT(x-1,y-1,
            DX_DISC(2,2,2,0x471e22),DX_DISC(1,1,2,0x733023),DX_BOX(0,0,2,1,0xe98b3c),
            DX_PX(0,1,HT_COPPER));
    }
    DX_PAINT(0,0,
        DX_WASH(178,0,39,38,HT_INK,112),DX_WASH(177,184,40,30,HT_BLACK,76),
        DX_BOX(178,204,38,8,HT_WINE),DX_BOX(180,205,32,2,0xa24a2a),
        DX_BOX(177,212,41,11,0x2f1d2c),DX_BOX(177,213,35,2,0x78312c),
        DX_BOX(174,222,46,7,HT_BLACK),DX_BOX(174,222,42,1,0x763628),
        DX_LINE(174,229,209,237,0x693538),DX_WASH(181,229,36,11,0x8e3328,73));
}

static int ht_motion(const Dx *s,int *doors)
{
    /* Stop for a bar. The two doors must meet before the car pulls
     * away. Two bays pass the camera in four bars. Hold the adjacent
     * pair of riders through the next stop and wrap after eight bars. */
    int t=s->t&1023;
    int phase=dx_clamp(t-192,0,768);
    int travel=((s->t>>10)&1)*512+phase*phase*(1152-phase)/442368;
    int gap=dx_clamp(t>512?t-966:184-t,0,55);
    if(!s->playing){gap=55;travel=0;}
    *doors=s->v[1]*gap;
    return travel+18+(s->v[2]-68)*3/2;
}
static void dx_homeundercity(const Dx *s)
{
    int doors,travel=ht_motion(s,&doors);
    if(dx_still(s)){
        ht_ceiling(s);
        ht_platform(s,travel);
        ht_column();
        /* A solid backing under the carriage costs one run per row. */
        for(int x=dx_clamp(dx_x0,0,178);x<178&&x<dx_x1;x++) {
            HtSlice column=ht_column_at(x);
            int top=ht_y(column,0);
            dx_box(x,top,1,ht_y(column,267)-top,HT_BLACK);
        }
    }
    if(!dx_live(s))return;
    ht_car(s,travel,doors);
    dx_glow(188,59,26,55,0xf5752a,31+s->meter[3]/3);
}
#undef HT_TRIM
#undef HT_STRIP_AT
#undef ht_pick
#undef HT_EDGE
#undef HT_STRIP
#undef ht_bar
