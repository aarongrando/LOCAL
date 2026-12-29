/* SPDX-License-Identifier: GPL-3.0-only */
/* Downshore. First light on the strand, viewed from the dunes.
 * The four gestures stoke the fire, catch the wind in the canvas,
 * pay out the two casts and bring the sea up the beach. */
#if defined(__GNUC__) || defined(__clang__)
#define HDSEA_DRAW static __attribute__((noinline)) void
#else
#define HDSEA_DRAW static void
#endif
/* What moves is painted again for every picture. Keep it beside the
 * small painters, whole. The still layers may share pieces. */
#define HDSEA_LIVE DX_HOT HDSEA_DRAW
enum {
    HDSEA_INK=0x121223, HDSEA_NIGHT=0x211b34, HDSEA_BLUE=0x253249,
    HDSEA_BOAT=0x384362, HDSEA_SILVER=0xb9c8db, HDSEA_PEARL=0xfff3d5,
    HDSEA_AMBER=0xffb452, HDSEA_CORAL=0xf66c39, HDSEA_RUST=0x96423c,
    HDSEA_PLUM=0x532f43, HDSEA_MINT=0x75c4ac, HDSEA_TEAL=0x24505a
};

/* Short brush strokes on the truck, its cargo and the camp hardware. */
#define HDSEA_L DX_LINE
#define HDSEA_B DX_BOX
#define HDSEA_O DX_OVAL
#define HDSEA_MARKS DX_PAINT

/* Per column, the call costs as much as the lookup. */
static inline __attribute__((always_inline)) int hdsea_swell(int a)
{
    /* One quarter of dx_wave at sixteenth steps, linearly interpolated
     * and rounded towards zero. Three banks sample it for each column. */
    static const int8_t quarter[257]={
        0,0,1,2,3,3,4,5,6,6,7,8,9,9,10,11,
        12,12,13,14,15,16,16,17,18,19,20,20,21,22,23,24,
        25,25,26,27,28,28,29,30,31,31,32,33,34,34,35,36,
        37,37,38,39,40,40,41,42,43,43,44,45,46,46,47,48,
        49,49,50,51,51,52,53,53,54,55,55,56,57,57,58,59,
        60,60,61,62,62,63,64,64,65,66,66,67,68,68,69,70,
        71,71,72,72,73,74,74,75,76,76,77,77,78,79,79,80,
        81,81,82,82,83,83,84,84,85,86,86,87,87,88,88,89,
        90,90,91,91,92,92,93,93,94,94,95,95,96,96,97,97,
        98,98,99,99,100,100,101,101,102,102,103,103,104,104,105,105,
        106,106,106,107,107,107,108,108,109,109,109,110,110,110,111,111,
        112,112,112,112,113,113,113,114,114,114,115,115,115,116,116,116,
        117,117,117,117,118,118,118,119,119,119,120,120,120,121,121,121,
        122,122,122,122,122,122,123,123,123,123,123,124,124,124,124,124,
        125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,125,
        126,126,126,126,126,126,126,126,126,126,126,126,126,126,126,126,
        127,
    };
    int i=a&511;
    int v=quarter[i>256?512-i:i];
    return a&512?-v:v;
}
DX_HOT static __attribute__((noinline)) int hdsea_wave(int a) { return hdsea_swell(a); }

/* Grass, rods and driftwood are short strokes that often cross into the
 * next strip. Walk the pixels of dx_line and test one address for each,
 * instead of both coordinates. On ENV a stroke may run beside the window. */
DX_HOT static __attribute__((noinline)) void hdsea_stroke(int x0,int y0,int x1,int y1,DxPixel ink)
{
    int high=dx_y1-dx_y0;
    if((x0<dx_x0 && x1<dx_x0) || (x0>=dx_x1 && x1>=dx_x1))return;
    if((unsigned)x0>=240 || (unsigned)x1>=240) {
        dx_line_ink(x0,y0,x1,y1,ink);
        return;
    }
    y0-=dx_y0;y1-=dx_y0;
    if((y0<0 && y1<0) || (y0>=high && y1>=high))return;
    DxPixel *row=dx_row(dx_y0);
    int at=y0*240+x0,step=1,turn=240,major=x1-x0,minor=y1-y0;
    if(major<0) { major=-major;step=-1; }
    if(minor<0) { minor=-minor;turn=-240; }
    if(major<minor) {
        int swap=major;major=minor;minor=swap;
        swap=step;step=turn;turn=swap;
    }
    unsigned size=high*240;
    int error=(major-1)>>1;
    for(int n=major+1;n;n--) {
        if((unsigned)at<size)row[at]=ink;
        at+=step;
        error-=minor;
        if(error<0) { error+=major;at+=turn; }
    }
}
#define HDSEA_STROKE(a,b,c,d,ink) hdsea_stroke(a,b,c,d,dx_ink(ink))

/* An opaque oval, a dash for each row. */
DX_HOT static __attribute__((noinline)) void hdsea_oval(int x,int y,int rx,int ry,DxPixel ink)
{
    int xx=rx*rx,yy=ry*ry,w=rx;
    for(int d=0;d<=ry;d++) {
        int span=xx*(yy-d*d);
        while(w*w*yy>span)w--;
        dx_dash(x-w,y+d,2*w+1,ink);
        if(d)dx_dash(x-w,y-d,2*w+1,ink);
    }
}
#define HDSEA_OVAL(x,y,a,b,ink) hdsea_oval(x,y,a,b,dx_ink(ink))

/* A long bank of cirrus. The bottom of each tuft catches a thin
 * sliver of light. The bank drifts more slowly than the foam. */
HDSEA_DRAW hdsea_cloud(int x,int y,int w,int h,int slant,int seed)
{
    if(!dx_clip(y-h*2-10,h*4+22)) return;
    uint32_t top=dx_mix(0x48406a,0xba7087,y*2);
    uint32_t rim=dx_mix(0xac6282,0xff9968,46+y*3);
    for(int i=0;i<37;i++) {
        uint32_t k=dx_rand(seed+i);
        int z=(int)(k%(w*2))-w;
        int a=x+z,b=y+z*slant/w+(int)((k>>13)%h)-h/2;
        int u=3+(k>>9)%(w/4);
        int v=1+(k>>20)%h;
        if(!dx_clip(b-v,2*v+5)||!dx_near(a,u+6)) continue;
        uint32_t body=dx_mix(top,0x9e90af,(k>>10)%66);
        dx_oval(a,b,u,v,body);
        if(k&4) {
            int edge=b+v;
            int light=hdsea_wave(a*21+b*11)/3;
            uint32_t color=dx_mix(rim,0xffbf78,light+63);
            dx_oval(a,edge,u/2+1,v/3+1,rim);
            dx_box(a+u/2,edge-1,u/3+1,2,rim);
            dx_box(a-u/2-3,edge+1,1+u/2,1,rim);
            dx_box(a-u/2,edge+2,2+u/3,1,color);
            if(k&32) {
                dx_box(a+1,edge+1,u/2,2,color);
                dx_px(a+3,edge+3,color);
            }
        }
    }
}

/* The clean band of honey between the low cloud and the water. */
HDSEA_DRAW hdsea_sky(const Dx *s)
{
    const int sun=134;
    int air=s->v[3],t=s->t,wind=s->v[1],note=s->meter[2];
    int sy=76-air/15;
    dx_grad(0,0,240,44,0x514e7b,0xb67997);
    dx_grad(0,44,240,23,0xb67997,0xff8265);
    dx_grad(0,67,240,13,0xff8265,0x865d7d);
    static const int8_t cloud[][5]={
        {12,5,54,8,6},{46,19,48,6,5},{97,4,32,6,-4},
        {108,20,55,6,-6},{12,27,44,5,5},{37,41,46,3,4},
        {106,39,61,5,-5},{14,53,64,4,3},{106,56,36,3,-2},
        {23,64,51,3,1},{113,64,57,3,-1}
    };
    for(int i=0;i<11;i++){
        const int8_t *p=cloud[i];
        int d=hdsea_wave(t/4+i*131)*(33+wind)/1850;
        hdsea_cloud(2*p[0]+d,p[1],p[2],p[3],p[4],89*i+44);
    }
    for(int i=0;i<104;i++) {
        uint32_t k=dx_rand(1982+i);
        int x=(int)(k%263)-18,y=31+(k>>10)%47;
        int w=1+(k>>18)%19;
        int dx=(x-sun)/55;
        int shift=hdsea_wave(t/4+y*9)/19;
        dx_line(x+shift,y,x+w+shift,y-w*dx/15,
                dx_mix(0x655886,0xff9269,(y-19)*3+(k>>11)%76));
    }
    for(int i=0;i<20;i++){
        uint32_t k=dx_rand(357+i);
        int x=k%240,y=(k>>12)%40;
        int z=(dx_wave(t/8+i*11)+128)/2;
        dx_px(x,y,dx_mix(0x6a6b99,HDSEA_PEARL,z+y+note/4));
        if(i%11==0&&z>112) {
            dx_line(x-1,y,x+1,y,HDSEA_SILVER);
            dx_line(x,y-1,x,y+1,HDSEA_PEARL);
        }
    }
    dx_glow(sun,sy,115,62,0xff7746,88+air);
    dx_glow(sun,sy,53+air/7,37,0xffaf52,88+air);
    dx_glow(sun,sy,27,21,0xffdf7c,51+note+air/3);
    dx_disc(sun,sy,11,0xffce6c);
    dx_disc(sun,sy,10,0xffec9c);
    dx_disc(sun,sy-1,9,0xffffdc);
    for(int i=0;i<4;i++){
        int x=sun-28+dx_wave(i*17+t/16)/21;
        int y=sy+3+i*3;
        dx_wash(x,y-1,34+i*11,1,0xe9774f,146);
        dx_box(x+8,y,12-i*2,1,0xffcd7d);
    }
}

/* The foam is always two pixels wide on an even column, bright above
 * and blue below. Clip once instead of rechecking every dot. */
DX_HOT static void hdsea_foam(int x,int y,int f,DxPixel ink)
{
    int blue=y+f/2,end=y+f+2;
    if(y<dx_y0)y=dx_y0;
    if(end>dx_y1)end=dx_y1;
    DxPixel *p=dx_row(y)+x;
    for(;y<end;y++,p+=240){
        if(y>blue)ink=dx_ink(0x899db6);
        p[0]=p[1]=ink;
    }
}

/* The crest spans -100..280. Round lift/divisor up once in Q22.
 * At 280 the added fraction is still less than 1/9836, the
 * smallest step of either quotient. Negative rises clamp to zero. */
static int hdsea_factor(int lift,int bank)
{
    int divisor=bank?6256:9836;
    return ((lift<<22)+divisor-1)/divisor;
}

/* From the bright lip to the trough, two bits per row. Add one
 * shade after each quarter-height boundary. The tallest face is
 * twelve pixels plus three rows under the wave. */
#define HDSEA_RAMP(j) (0x55555555u << (2*((j)/4+1)))
#define HDSEA_FACE(n) (HDSEA_RAMP(n)+HDSEA_RAMP(2*(n))+HDSEA_RAMP(3*(n)))
static const uint32_t hdsea_face[]={
    0,HDSEA_FACE(1),HDSEA_FACE(2),HDSEA_FACE(3),HDSEA_FACE(4),
    HDSEA_FACE(5),HDSEA_FACE(6),HDSEA_FACE(7),HDSEA_FACE(8),
    HDSEA_FACE(9),HDSEA_FACE(10),HDSEA_FACE(11),HDSEA_FACE(12)
};
#undef HDSEA_FACE
#undef HDSEA_RAMP

/* The truck and the tent cover the sea from these rows down, whatever the
 * wind. One row for every eight columns, with room for a mark that starts
 * three columns to the left or ends eight to the right. */
static const uint8_t hdsea_shore[]={
    122,113,104,104,97,96,96,97,103,119,119,121,147,147,147,
    147,142,131,118,114,114,123,135,146,147,147,147,147,147,147
};

/* The short dashes pointing right start on the canvas even for
 * a crop. None reaches past seven pixels. Clip against the strip
 * and its right edge only. */
static inline __attribute__((always_inline)) void hdsea_span(int x,int y,int w,DxPixel ink)
{
    if((unsigned)(y-dx_y0)>=(unsigned)(dx_y1-dx_y0))return;
    if(w>240-x)w=240-x;
    DxPixel *p=dx_row(y)+x;
    if(w&4){p[0]=p[1]=p[2]=p[3]=ink;p+=4;}
    if(w&2){p[0]=p[1]=ink;p+=2;}
    if(w&1)*p=ink;
}

/* Long oblique swells. A peaked wave carries light through the face,
 * collapses into streaks of foam, then spends itself on wet sand. */
HDSEA_LIVE hdsea_surf(const Dx *s,int bank,int base)
{
    if(!dx_clip(base-24,32)) return;
    int wind=s->v[1],t=s->t,drum=s->meter[3];
    int surf=bank?1:0;
    int phase=t*(5-bank)+bank*187;
    int reach=hdsea_wave(phase)/49;
    DxPixel foam=dx_ink(dx_mix(0x9eb3d0,HDSEA_PEARL,35+wind/2+drum));
    /* Foam can reach six columns to the right, spray three
     * to the left. Keep whole pairs for the two edges of ENV. */
    int from=dx_x0<6?0:(dx_x0-5)&~1;
    int until=dx_x1+3<240?dx_x1+3:240;
    int factor=hdsea_factor(36+wind+24*surf+drum/3,bank);
    /* The wave centre is within two rows of base+reach. The
     * highest crest has c=127+63 and the farthest droplet is
     * halfway through its flight. Most banks never reach the sky. */
    int peak=2+surf+dx_clamp(280*factor>>22,0,9);
    int spray=1+64*(45+wind)/1732;
    int crest=base+reach-2-peak-(spray<3?3:spray);
    if(crest>=dx_y1 || base+reach+5<dx_y0) return;
    const DxPixel ink[]={dx_ink(0x537e9e),dx_ink(0x376583),
                         dx_ink(0x294863),dx_ink(0x192d4c)};
    for(int x=from;x<until;x+=2){
        int shore=hdsea_shore[x>>3];
        if(shore>dx_y1)shore=dx_y1;
        if(crest>=shore)continue;
        uint32_t h=dx_hash(76*bank+x+124);
        int run=hdsea_swell(phase+x*10+bank*139);
        int back=hdsea_swell(phase*2-x*14+bank*397);
        int c=run+((back+(back<0))>>1);
        /* hdsea_wave reaches 92 at phase 132 and leaves it at
         * 380. The lower half of the cycle has the opposite sign. */
        int q=x*6-phase/2;
        int y=base+reach;
        if(x>=179)y++;
        if(x<=41)y--;
        if(((q-132)&511)<=248)y+=((q-132)&512)?-1:1;
#ifdef FM1_DEVICE
        /* Keep the rounded position in one register on PI32. */
        __asm__("" : "+r"(y));
#endif
        int rise=dx_clamp((c+90)*factor>>22,0,9);
        int swell=1+rise+(h&1)+surf;
        int top=y-swell;
        if(top-7>=shore || y+3<dx_y0) continue;
        int spill=(c>=55)+(c>=110)+(c>=165);
        /* Lay down each pair once, from the bright lip to the trough. */
        int first=top<dx_y0?dx_y0-top:0;
        int end=y+3>shore?shore-top:swell+3;
        unsigned bits=hdsea_face[swell]>>(2*first);
        for(int j=first;j<end;j++) {
            DxPixel *p=dx_row(top+j)+x;
            p[0]=p[1]=ink[bits&3];
            bits>>=2;
        }
        hdsea_span(x,y+1,3+(h>>5)%5,dx_ink(0x5286a4));
        if(c>0||(h&8)) {
            int d=(int)((h>>5)%3)-1,f=spill+surf+(h&1);
            hdsea_foam(x,top+d-1,f,foam);
            if((h&32) && (unsigned)(top+d-2-dx_y0)<(unsigned)(dx_y1-dx_y0)) {
                DxPixel *p=dx_row(top+d-2)+x;
                if(x)p[-1]=dx_ink(0xe1e5e4);
                if(h&1)p[0]=dx_ink(0xe1e5e4);
            }
            if((h&64) && (unsigned)(top+d+f+1-dx_y0)<(unsigned)(dx_y1-dx_y0)) {
                DxPixel *p=dx_row(top+d+f+1)+x;
                p[1]=dx_ink(0xadccdc);
                if(x<238)p[2]=p[3]=dx_ink(0xadccdc);
            }
            if(c>98-drum/2 && h&16){
                int u=(t/4+x*19)&15;
                int b=top-u*(16-u)*(45+wind)/1732;
                dx_px_ink(x+u*wind/300,b-1,foam);
                dx_wash(x-u*wind/510,b-1,1,2,HDSEA_PEARL,drum*2);
            }
        }
        if(h&2) hdsea_span(x,y+3,1+(h>>11)%6,dx_ink(0x6b82a4));
    }
}

HDSEA_DRAW hdsea_sand(void)
{
    /* The water covers rows 80..101 on every exposure. Keep the
     * underlying plate deterministic even in the compressed strips. */
    dx_box(0,80,240,22,HDSEA_BLUE);
    dx_grad(0,102,240,85,0xa57b82,0x765a69);
    dx_grad(0,187,240,53,0x765a69,0x15172e);
    if(dx_clip(102,111)){
        for(int i=0;i<465;i++){
            uint32_t k=dx_rand(995+i);
            int y=112+(k>>10)%99,x=(int)(k%251)-7;
            if(!dx_clip(y-2,5)) continue;
            int w=1+(k>>20)%6+(y<137?6:0);
            uint32_t c=dx_mix(0x36344f,0xf4ab83,(k>>18)%195);
            dx_line(x,y,x+w,y-(w>8),c);
            if(k&2) dx_px(x+1,y-1,k&16?0xb59191:0x625671);
        }
        for(int i=0;i<100;i++){
            uint32_t k=dx_rand(476+i);
            int y=143+(k>>11)%63,x=k%240;
            if(!dx_clip(y-2,6)) continue;
            int w=1+(k>>8)%3;
            dx_box(x-w*2,y+1,w*3,1,HDSEA_NIGHT);
            dx_oval(x,y,w,1,HDSEA_BOAT);
            dx_box(x,y-1,w,1,k&16?0xa88080:0x767691);
            if(k&8) dx_px(x+1,y-1,0xfac797);
        }
    }
}

#ifdef DX_RGB565
/* The whole path stays within the strip. Narrow views discard
 * off-window columns, just as for the two-pixel surf strokes. */
#define HDSEA_VEIL(x,y,w,c,alpha) dx_veil(dx_row(y)+(x),w,dx_spread(dx_ink(c)),(unsigned)((alpha)+4)>>3)
#else
#define HDSEA_VEIL(x,y,w,c,alpha) dx_wash(x,y,w,1,c,alpha)
#endif

/* AIR places the waterline. The three banks travel independently
 * on the scene clock, which keeps running between turns and at STOP. */
HDSEA_LIVE hdsea_water(const Dx *s)
{
    if(!dx_clip(62,85)) return;
    int air=s->v[3],wind=s->v[1],t=s->t;
    int tide=112+air*23/127;
    int lap=hdsea_wave(t*3)/42;
    if(dx_y0<tide-2 && dx_clip(81,52)) for(int i=0,until=dx_y1<tide-2?dx_y1:tide-2;i<270;i++) {
        uint32_t k=dx_hash(91+i);
        int y=81+(k>>11)%52;
        if((unsigned)(y-dx_y0)>=(unsigned)(until-dx_y0))continue;
        int x=(int)(k%257)-17+dx_wave(t/4+i*9)/34;
        int w=2+(k>>21)%17;
        /* The second glint can extend one pixel past a short ripple. */
        if(x>=dx_x1 || x+w<dx_x0)continue;
        /* Both marks share one row. Clip them to the window here. */
        DxPixel *row=dx_row(y);
        int left=x<dx_x0?dx_x0:x,right=x+w>dx_x1?dx_x1:x+w;
        if(left<right)dx_fill(row+left,right-left,i%3?dx_ink(0x334965):dx_ink(0x5c7292));
        if(i%5==1) {
            int shine=(128+dx_wave(t/4+i*13))*s->meter[3]/128;
            dx_wash(x,y,w/3,1,0xe5eef5,shine);
        }
        if(k&16) {
            left=x+1<dx_x0?dx_x0:x+1;right=x+3+w/3;
            if(right>dx_x1)right=dx_x1;
            if(left<right)dx_fill(row+left,right-left,k&32?dx_ink(0x243a5b):dx_ink(0x8d9fb1));
        }
    }
    /* The falling edge of a receding wave leaves small scalloped
     * pools. The front advances over them, exposing dark wet sand. */
    int from_x=dx_x0<5?0:(dx_x0-4)&~1;
    if(dx_clip(tide-24,38)) for(int x=from_x;x<dx_x1;x+=2){
        uint32_t k=dx_hash(173+x);
        int roll=hdsea_swell(t*3-x*14)/61;
        int edge=tide+lap+roll+(x-98)/54+hdsea_swell(45*x+t*3)/86;
        int f=2+(k&3)+wind/58;
        int shore=hdsea_shore[x>>3];
        if(shore>dx_y1)shore=dx_y1;
        if(edge+3<dx_y0 && tide<dx_y0)continue;
        if(edge-f-8>=shore)continue;
        /* The dark lip sits in front of the foam, with the wet sand
         * exposed behind it. Clip once and choose the visible ink
         * for each pair of pixels. */
        int first=edge-f-8,last=edge+2>tide+1?edge+2:tide+1;
        if(first<dx_y0)first=dx_y0;
        if(last>shore)last=shore;
        int white=1+(k>>4)%3;
        int water=edge-f;
        int deep=water<last?water:last,y=first;
        for(;y<deep;y++) {
            DxPixel *p=dx_row(y)+x;
            p[0]=p[1]=dx_ink(0x3f5f7f);
        }
        for(;y<last;y++){
            DxPixel *p=dx_row(y)+x;
            DxPixel ink;
            if(y<edge-1)ink=(unsigned)(y-water-1)<(unsigned)white?dx_ink(0xc7d5db):dx_ink(0x80a4b9);
            else if(y<edge)ink=dx_ink(0xded8d6);
            else ink=y<edge+2?dx_ink(0x685779):dx_ink(0x89677c);
            p[0]=p[1]=ink;
        }
        if(k&16) dx_box(x,edge+2,2+(k>>14)%5,1,0xa897ab);
        if(k&32) dx_px(x+1,edge+3,0xf1cfb9);
    }
    hdsea_surf(s,0,93);
    hdsea_surf(s,1,99+air/14);
    hdsea_surf(s,2,tide-7);
    /* The broken path of light crosses open water and wet sand. */
    dx_glow(134,98,38,36,0xff8a41,9+air/6+s->meter[3]);
    int from=dx_y0>80?dx_y0-80:0;
    int until=dx_y1-80<tide-71?dx_y1-80:tide-71;
    for(int i=2*from;i<2*until;i++) {
        uint32_t k=dx_hash(3955+i);
        int d=(unsigned)i/2,u=6+(unsigned)d/4;
        int x=134+(int)(k%(2*u))-u+dx_wave(t/2+11*i)/31;
        int w=2+(k>>9)%15;
        int y=80+d;
        x-=w/2;
        DX_POLL();
        if(i%3) {
            HDSEA_VEIL(x,y,w,0xffb354,222-d*2);
            HDSEA_VEIL(x+1,y,w/2,HDSEA_PEARL,256-d*2);
        } else HDSEA_VEIL(x,y,w,0xff7d41,222-d*2);
    }
}
#undef HDSEA_VEIL

/* Treads, off-white pinstripe, six lugs and a chrome axle cap.
 * Looking obliquely down the side of the truck, the near face of
 * each tyre is offset from the tread under the truck. */
HDSEA_DRAW hdsea_wheel(int x,int y,int r,int d)
{
    int w=r*3/5;
    dx_oval(x-d,y,w+1,r,0x0f1120);
    for(int i=0;i<9;i++){
        int a=x-d+dx_wave(3*i+16)*w/127;
        int b=y+dx_wave(3*i)*r/127;
        dx_line(a-2,b,a+d,b+1,HDSEA_NIGHT);
    }
    dx_oval(x,y,w+1,r,0x131425);
    dx_ring(x,y,w,r-1,0x292434);
    dx_ring(x,y,w-1,r-2,0x18162a);
    for(int j=0;j<18;j++){
        int u=j*64/18;
        int a=x+dx_wave(u+16)*w/127,b=y+dx_wave(u)*(r-1)/127;
        dx_px(a,b,j>12?0x645057:0x3b3248);
    }
    dx_oval(x,y,w-2,r-4,0x6c5360);
    dx_oval(x+1,y,w-3,r-5,0xc29677);
    dx_oval(x+1,y-1,w-4,r-6,0x45333d);
    dx_oval(x+2,y-2,w-4,r-7,0x171323);
    dx_line(x+3,y+3,x+1,y+r-6,0xffd190);
    dx_line(x-2,y-r+6,x,y-r+5,0xe3b594);
    for(int k=0;k<6;k++){
        int u=k*64/6+1;
        int a=x+1+(w-4)*dx_wave(u+16)/127,b=y+dx_wave(u)*(r-8)/127;
        dx_px(a,b,0xb5a29d);
    }
    dx_oval(x+2,y,2,3,HDSEA_BOAT);
    dx_line(x+1,y-2,x+3,y-2,0xffdfa4);
    dx_box(x+3,y-1,1,3,0xa88479);
}

/* Behind the open bed. Cool reflections on the back glass, a pair of
 * headrests and the thin steering wheel seen through a quarterlight. */
HDSEA_DRAW hdsea_cab(const Dx *s)
{
    DX_OUTLINE(11,HDSEA_INK,23,123,24,102,27,97,31,96,66,96,74,98,
                    78,102,84,118,86,123,76,134,25,128);
    DX_OUTLINE(7,0x25545c,24,123,26,101,29,98,63,97,71,100,75,121,72,130);
    DX_OUTLINE(6,HDSEA_MINT,66,98,74,99,78,104,83,119,84,125,71,125);
    DX_OUTLINE(6,HDSEA_INK,27,118,28,103,30,101,64,101,67,103,69,118);
    DX_PAINT(0,0,
        DX_QUAD(30,103,64,103,66,116,29,116,0x344769),
        DX_QUAD(31,104,63,104,65,110,30,112,0x536785),
        DX_QUAD(69,102,75,103,82,119,71,119,HDSEA_INK),
        DX_QUAD(71,104,75,105,79,116,72,117,0x73677b));
    HDSEA_MARKS(0,0,
        HDSEA_L(30,98,62,97,0x74968b), HDSEA_L(62,97,74,99,0xffbf69),
        HDSEA_L(71,100,74,100,HDSEA_PEARL),HDSEA_L(75,100,79,107,0xffbb5a),
        HDSEA_L(79,107,82,116,0xffdf97),HDSEA_L(70,103,72,117,0x9fd3b0),
        HDSEA_L(27,104,26,113,0x689893), HDSEA_L(27,103,29,100,0x9abd9a),
        HDSEA_B(43,98,8,2,HDSEA_NIGHT),HDSEA_B(45,98,4,1,0xce5837),
        HDSEA_B(30,103,34,1,0x17253a), HDSEA_L(30,104,42,104,0x8698a0),
        HDSEA_B(45,103,2,14,0x1a2239),HDSEA_B(47,103,1,14,0x787c91),
        HDSEA_B(42,111,12,3,0x242838), HDSEA_O(59,110,4,3,HDSEA_INK),
        HDSEA_B(57,111,5,5,HDSEA_BLUE),HDSEA_B(56,108,5,1,0x855657),
        HDSEA_L(32,111,37,105,0x8093a6),HDSEA_L(36,109,39,105,0x70829a),
        HDSEA_L(52,106,55,104,0xbda6a1),HDSEA_L(61,105,63,105,0xd4a798),
        HDSEA_L(73,105,75,111,HDSEA_SILVER), HDSEA_L(75,116,78,113,HDSEA_INK),
        HDSEA_L(72,117,80,117,0xefa775),HDSEA_B(80,114,5,3,HDSEA_NIGHT),
        HDSEA_B(84,109,5,8,HDSEA_INK), HDSEA_B(85,109,3,6,0x5f6b80),
        HDSEA_B(87,109,1,5,HDSEA_PEARL),HDSEA_L(85,117,82,119,HDSEA_BLUE));
    dx_wash(73,108,2,7,0xf6a969,37+s->meter[1]);
}

/* Rucksacks and the rolled bed mat lashed against the cab. */
HDSEA_DRAW hdsea_load(void)
{
    HDSEA_MARKS(0,0,
        HDSEA_B(0,122,69,5,HDSEA_INK), HDSEA_B(2,113,24,13,HDSEA_INK),
        HDSEA_B(3,114,22,11,0x493841),HDSEA_B(4,114,20,1,0x986854),
        HDSEA_O(49,119,17,7,HDSEA_INK),HDSEA_O(48,117,13,5,0x664537),
        HDSEA_L(51,113,57,114,0xc98345),HDSEA_L(56,114,61,118,0xffbe6f),
        HDSEA_O(21,111,15,7,HDSEA_INK),HDSEA_B(13,104,24,14,HDSEA_INK),
        HDSEA_O(36,111,8,6,HDSEA_INK),HDSEA_O(36,111,6,5,0x6c563d),
        HDSEA_B(12,105,25,12,0x69533e),HDSEA_B(14,106,22,3,0x977047),
        HDSEA_B(17,105,18,1,0xb9884c),HDSEA_B(21,106,11,1,0xdd9953),
        HDSEA_B(10,112,28,5,0x433538),HDSEA_O(13,111,6,6,0x453736),
        HDSEA_O(13,111,4,5,0x70523b),HDSEA_O(13,112,3,3,0x392d32),
        HDSEA_B(11,109,4,1,0xb17944),HDSEA_B(12,113,3,1,0x806141));
    for(int i=0;i<4;i++){
        int x=21+i*11,y=i>1?112:104;
        DX_PAINT(x-1,y,
            DX_LINE(1,0,4,5,HDSEA_INK),DX_LINE(0,0,3,5,0x402834),
            DX_LINE(4,5,3,12,HDSEA_INK),DX_BOX(4,5,1,3,0xab7543),DX_PX(1,0,HDSEA_AMBER));
    }
    /* Enamel cooler with a steel handle and lid catch. */
    HDSEA_MARKS(0,0,
        HDSEA_B(15,113,31,14,HDSEA_INK),HDSEA_B(16,117,29,9,0x803341),
        HDSEA_B(30,117,14,8,0xb84632),HDSEA_B(31,118,12,2,0xe57439),
        HDSEA_B(16,114,28,3,0xe3c2ab), HDSEA_B(17,114,25,1,0xffefc5),
        HDSEA_B(29,115,2,11,0x502439),HDSEA_B(30,114,1,2,HDSEA_PEARL),
        HDSEA_B(36,117,3,4,HDSEA_INK),HDSEA_B(37,117,2,2,0xffc370),
        HDSEA_B(18,118,2,4,HDSEA_NIGHT),HDSEA_B(26,118,2,4,HDSEA_NIGHT),
        HDSEA_B(18,121,10,2,HDSEA_INK),HDSEA_B(19,121,8,1,0xc5a89d),
        HDSEA_B(6,115,2,10,HDSEA_NIGHT), HDSEA_B(7,115,1,2,HDSEA_SILVER));
}

HDSEA_DRAW hdsea_truck(const Dx *s)
{
    if(!dx_clip(92,88)||!dx_near(50,62)) return;
    DX_PAINT(0,0,
        DX_SHADE(48,159,58,8,HDSEA_NIGHT,175),DX_OVAL(47,157,58,6,HDSEA_NIGHT),
        DX_LINE(27,171,58,170,HDSEA_BLUE),DX_OVAL(41,168,19,4,HDSEA_INK),
        DX_OVAL(88,158,14,3,HDSEA_INK),DX_QUAD(0,145,98,133,98,145,0,163,HDSEA_INK),
        DX_BOX(0,152,16,12,HDSEA_INK),DX_OVAL(8,163,7,6,HDSEA_INK));
    if(dx_clip(96,36)) {
        hdsea_cab(s);
        hdsea_load();
    }
    /* The tailgate, the rail of the bed and a worn rocker panel. */
    DX_PAINT(0,0,DX_QUAD(0,123,30,125,31,155,0,155,HDSEA_INK),
        DX_QUAD(0,125,29,126,29,154,0,153,0x24505b));
    DX_OUTLINE(8,HDSEA_INK,26,124,70,121,73,119,99,119,104,121,106,142,
                    103,145,30,157);
    DX_OUTLINE(8,0x336263,29,125,74,122,74,120,99,120,103,122,104,141,
                    101,143,31,154);
    DX_PAINT(0,0,DX_QUAD(29,125,102,120,103,129,30,136,0x519a8b),
        DX_QUAD(30,134,103,127,103,138,31,149,0x387b71),
        DX_QUAD(31,145,102,137,100,142,31,154,0x305f61));
    HDSEA_MARKS(0,0,
        HDSEA_L(30,125,70,122,HDSEA_MINT), HDSEA_L(31,126,69,123,0x214253),
        HDSEA_L(31,127,70,124,0x234b56), HDSEA_L(32,128,69,125,0xb9dbc1),
        HDSEA_L(70,122,72,147,HDSEA_INK),HDSEA_L(71,122,73,146,0x81a589),
        HDSEA_L(83,121,85,144,HDSEA_TEAL), HDSEA_L(73,122,100,120,0xf9d986),
        HDSEA_L(86,119,101,119,0xffdd8c),HDSEA_L(97,120,103,122,HDSEA_AMBER),
        HDSEA_L(31,134,67,131,0x71ba9f),HDSEA_L(40,133,65,131,0xffbf6d),
        HDSEA_L(51,132,61,131,HDSEA_PEARL), HDSEA_L(68,131,83,129,0x88bfa4),
        HDSEA_L(86,128,103,127,0xfcc778), HDSEA_L(88,127,100,126,0x89cdb7),
        HDSEA_B(74,126,5,2,HDSEA_TEAL),HDSEA_B(74,126,4,1,HDSEA_PEARL),
        HDSEA_L(57,148,86,144,0x9a5940), HDSEA_L(57,149,85,145,0x461f2c),
        HDSEA_L(59,151,85,147,0x5d5e6a),HDSEA_L(57,152,84,148,HDSEA_INK),
        HDSEA_B(103,124,2,7,HDSEA_NIGHT), HDSEA_B(104,125,2,5,HDSEA_AMBER),
        HDSEA_B(104,125,1,4,HDSEA_PEARL), HDSEA_B(101,140,6,4,HDSEA_INK),
        HDSEA_B(102,140,5,2,0x7e7482),HDSEA_B(103,140,4,1,HDSEA_PEARL),
        HDSEA_L(0,123,29,124,0xb4bba8),HDSEA_L(0,125,24,126,0x2d6871),
        HDSEA_L(0,128,22,129,0x101f31),HDSEA_L(0,129,21,130,0x68938b),
        HDSEA_B(0,132,21,13,0x295961), HDSEA_B(0,145,22,2,0x1b3547),
        HDSEA_B(0,148,20,1,0x698887),HDSEA_B(1,131,7,3,0x133047),
        HDSEA_B(2,131,5,1,0xa5b8b4),HDSEA_L(23,127,24,153,HDSEA_BLUE),
        HDSEA_L(22,127,23,153,0x192a38), HDSEA_L(29,126,30,151,0x76b9a9));
    /* Salt freckles and iron oxide collecting along the seams. */
    for(int i=0;i<112;i++) {
        uint32_t k=dx_rand(652+i);
        int x=k%103,y=147+(int)((k>>9)%7)-x/9;
        if(i%3) y-=(k>>17)%17;
        if(y<129-x/13) continue;
        uint32_t c=i%3?0x29605e:0x945341;
        dx_box(x,y,1+(k&1),1,c);
        if(k&32) dx_px(x,y-1,k&16?0x82a995:0xc48b58);
    }
    for(int i=0;i<2;i++){
        int x=i?95:50,y=i?146:155,r=i?12:15;
        int w=i?9:12;
        dx_oval(x-2,y,w+2,r+3,HDSEA_INK);
        for(int j=-w-2;j<=w;j++){
            int a=x+j,b=y-r-3+dx_clamp((j*j*2-w*w)/21,0,8);
            dx_box(a,b,1,7,HDSEA_INK);
            dx_box(a,b-3,1,3,0x31625f);
            dx_px(a,b-2,(j>1-w)?0x86b393:0x507773);
            if(j>1) dx_px(a,b-2,0xffbe70);
        }
        hdsea_wheel(x,y,r,i?4:6);
    }
    /* Stacked tail lights and an old chrome bumper. */
    HDSEA_MARKS(0,0,
        HDSEA_B(24,132,6,16,HDSEA_INK),HDSEA_B(25,133,4,13,0x7c262e),
        HDSEA_B(25,133,3,6,0xe12f22), HDSEA_B(26,134,2,3,0xff833b),
        HDSEA_B(25,140,4,1,HDSEA_NIGHT),HDSEA_B(25,142,3,2,HDSEA_SILVER),
        HDSEA_B(25,144,4,1,HDSEA_RUST), HDSEA_B(25,150,5,2,0x845241),
        HDSEA_B(0,152,32,7,HDSEA_INK),HDSEA_B(0,153,29,4,0x5d657c),
        HDSEA_B(0,153,28,1,0xb5b5b1),HDSEA_B(0,155,28,1,HDSEA_BOAT),
        HDSEA_B(27,153,5,5,0xab9186), HDSEA_B(28,153,4,1,HDSEA_PEARL),
        HDSEA_L(32,153,36,152,HDSEA_AMBER), HDSEA_L(32,154,36,153,0x6a5b68),
        HDSEA_B(1,152,12,6,HDSEA_NIGHT),HDSEA_B(2,153,10,4,0xb29772),
        HDSEA_B(3,154,8,2,0x876354),HDSEA_B(21,154,3,1,HDSEA_SILVER),
        HDSEA_B(18,158,4,2,0x6b594f), HDSEA_B(23,159,6,2,0x222638));
    dx_glow(27,136,6,8,0xff4a14,18+s->meter[1]);
}

HDSEA_DRAW hdsea_lantern(const Dx *s,int x,int y)
{
    int note=s->meter[1];
    dx_glow(x,y,25,26,0xff8623,63+note);
    dx_glow(x,y,13,15,0xffbb29,78+note);
    DX_PAINT(x-2,y-5,
        DX_RING(2,0,3,4,HDSEA_NIGHT),DX_OVAL(2,5,5,7,HDSEA_INK),DX_OVAL(2,5,3,5,0xed6522),
        DX_BOX(0,2,5,7,HDSEA_AMBER),DX_OVAL(2,5,2,3,0xffffbf));
    dx_glow(x,y,9,8,0xffb132,63+note/2);
    DX_PAINT(x-4,y-6,
        DX_LINE(0,4,0,9,HDSEA_PLUM),DX_BOX(1,0,7,2,HDSEA_INK),DX_BOX(0,10,9,3,HDSEA_NIGHT),
        DX_BOX(2,10,4,1,0xf07b26),DX_LINE(3,8,4,4,HDSEA_PEARL));
}

/* The front flap opens onto a low cot. Ropes, pegs and bottom corners
 * stay down while the crosswind runs along the loose edge of the fly. */
HDSEA_DRAW hdsea_tent(const Dx *s)
{
    if(!dx_clip(83,101)) return;
    int wind=s->v[1],t=s->t;
    int sway=hdsea_wave(4*t)*wind/5710;
    int peak=143-sway,back=178-sway;
    int flap=wind*12/127;
    HDSEA_MARKS(0,0,DX_SHADE(151,166,60,8,HDSEA_NIGHT,183),
        DX_QUAD(106,166,205,158,210,163,111,173,HDSEA_NIGHT));
    dx_glow(140,169,48,14,0xff7829,100+wind/4);
    dx_line(peak,113,92,174,HDSEA_NIGHT);
    dx_line(peak+1,113,93,174,0xcf925c);
    dx_line(back,115,220,164,HDSEA_NIGHT);
    dx_line(back+1,114,221,164,0xe79c53);
    HDSEA_MARKS(0,0,
        HDSEA_B(91,171,3,6,HDSEA_INK),HDSEA_B(91,171,3,1,HDSEA_SILVER),
        HDSEA_B(218,161,3,6,HDSEA_INK),HDSEA_B(218,161,2,1,HDSEA_AMBER));
    /* Ridge and the side facing water. Each row of canvas shears a
     * little, with longer folds converging on the two corner stakes. */
    dx_quad(peak,114,back,114,210,163,174,169,HDSEA_NIGHT);
    for(int j=0;j<53;j++){
        if(!dx_clip(109+j,7)) continue;
        int fold=hdsea_wave(4*t-j*20)*wind*j*(52-j)/3000000;
        int a=peak+(174-peak)*j/52+fold;
        int b=back+(210-back)*j/52+fold;
        int y=114+j,d=5*j/52;
        uint32_t base=dx_mix(0x884638,0xd57532,j*3+wind/3);
        dx_line(a,y,b,y-d,base);
        dx_line(a+1,y+1,b-1,y-d+1,base);
        dx_line(a+1,y,a+5+j/6,y-d/3,dx_mix(base,0x5b2930,115));
        dx_line(a+7+j/6,y-d/2,b-6,y-d,dx_mix(base,0xffab4f,67));
        dx_line(b-5,y-d,b,y-d,0x703036);
        if(j>6) {
            int x=a+13+j*2/5+hdsea_wave(t*3+j*7)*wind/7100;
            dx_box(x-5,y-d+1,4,1,dx_mix(base,0x602b31,77));
            dx_box(x-1,y-d+1,1,1,0xe89945);
        }
        dx_px(b-1,y-d,0xffad54);
        dx_px(b,y-d,HDSEA_NIGHT);
        dx_px(a+3,y,0xe48a40);
        if(j%4==0)dx_px(a+4,y,0xffb54c);
    }
    /* Reinforced corners, the ridge seam and creases in the fly. */
    DX_PAINT(0,0,
        DX_LINE(173,166,207,161,HDSEA_PLUM),DX_LINE(175,168,209,162,HDSEA_NIGHT),
        DX_LINE(173,164,207,159,0xe39242),DX_LINE(174,165,180,149,0x612a2e),
        DX_LINE(175,164,180,153,HDSEA_AMBER),DX_LINE(205,160,191,152,0x762f31),
        DX_LINE(199,156,189,151,0xf59d3b));
    dx_line(peak,114,back,114,HDSEA_INK);
    dx_line(peak,115,back,115,0xffbb56);
    HDSEA_MARKS(peak+2,0,
        HDSEA_L(0,116,17,119,0x692d32),HDSEA_L(0,117,21,131,0x733135),
        HDSEA_L(0,118,21,132,0xd58440));
    dx_line(peak+19,119,back,115,HDSEA_PLUM);
    HDSEA_MARKS(back-3,0,
        HDSEA_L(3,116,0,131,0x643137),HDSEA_L(4,117,6,129,0xd7893b));
    /* Front opening. The left side is rolled farther back as the
     * wind rises. A second, narrower fold lets the interior show. */
    for(int j=0;j<=52;j++) {
        int y=115+j;
        if(!dx_clip(y,1)) continue;
        int a=peak-(peak-106)*j/52;
        int b=peak+(174-peak)*j/52;
        int mid=peak-(peak-141)*j/52;
        int ripple=hdsea_wave(5*t-j*19)*wind*j*(52-j)/4194304;
        int w=j*(15+flap)/52;
        int x=mid-w+ripple,z=mid+j*(11+flap)/52+ripple/2;
        uint32_t cream=dx_mix(0xb05832,0xffbd50,j*3+wind/3);
        dx_box(a,y,b-a+1,1,cream);
        dx_box(a,y,(x-a)*2/3+1,1,0x93412f);
        dx_px(a,y,HDSEA_NIGHT);
        if(j>6) dx_box(a+2,y,(x-a)/4+1,1,0xd67934);
        if(j>10) dx_box(x-4,y,2,1,0xe18a37);
        dx_box(x-1,y,z-x+3,1,HDSEA_PLUM);
        dx_box(x+1,y,z-x-1,1,dx_mix(0x813430,0xfd8929,j*4));
        dx_box(x+2,y,w/3,1,0x79302b);
        dx_box(z-w/5,y,w/5+1,1,0x6d302e);
        dx_px(x-2,y,j%4?0xffd86d:HDSEA_CORAL);
        dx_px(z+2,y,HDSEA_AMBER);
        dx_px(b,y,HDSEA_NIGHT);
        dx_px(b-1,y,0x6d3029);
        dx_px(a+1,y,j%5?0xd67c42:HDSEA_AMBER);
    }
    DX_PAINT(peak-1,0,
        DX_LINE(1,111,1,116,HDSEA_INK),DX_LINE(2,111,2,116,HDSEA_AMBER),
        DX_LINE(1,116,0,157,HDSEA_NIGHT),DX_LINE(2,116,1,157,0xc57839));
    /* A camp trunk, rolled blanket, small brass lamp and boots. */
    HDSEA_MARKS(0,0,
        HDSEA_L(111,168,173,168,HDSEA_INK),HDSEA_L(112,167,171,167,0x864335),
        HDSEA_B(142,158,21,8,HDSEA_NIGHT),HDSEA_B(143,160,19,5,0x5b2832),
        HDSEA_B(143,160,18,1,0xd67836),HDSEA_B(140,157,22,2,HDSEA_INK),
        HDSEA_B(141,157,17,1,0x9e5738), HDSEA_B(146,161,2,4,HDSEA_INK),
        HDSEA_B(158,161,2,4,HDSEA_INK), HDSEA_B(151,161,2,2,HDSEA_AMBER),
        HDSEA_O(134,155,6,7,HDSEA_INK), HDSEA_O(134,155,5,6,0x673337),
        HDSEA_L(133,150,137,154,0xd17c3a),HDSEA_B(131,153,1,6,HDSEA_NIGHT),
        HDSEA_B(127,157,15,10,HDSEA_INK), HDSEA_B(128,158,13,7,0x512c33),
        HDSEA_B(128,158,12,2,0x9b5332),HDSEA_B(136,158,2,7,0x311d28),
        HDSEA_B(137,158,1,2,HDSEA_AMBER),HDSEA_B(119,161,4,6,HDSEA_NIGHT),
        HDSEA_B(124,160,3,6,HDSEA_INK),HDSEA_B(119,165,10,3,HDSEA_INK),
        HDSEA_B(124,160,2,1,0xd37c37));
    hdsea_lantern(s,151,150);
    /* The loose pennant pulls taut in a gust. */
    int len=6+wind*17/127;
    dx_box(back-1,99,2,17,HDSEA_INK);
    dx_px(back-1,98,HDSEA_AMBER);
    for(int k=1;k<=len;k++){
        int lift=k*(127-wind)/113;
        int flutter=hdsea_wave(9*t-k*37)*k*(45+wind)/131072;
        int x=back-1-k,y=100+lift+flutter;
        int h=1+7*(len-k)/len;
        dx_box(x,y,1,h+1,HDSEA_NIGHT);
        dx_box(x,y,1,h,k<4?HDSEA_AMBER:0xd54032);
        dx_px(x,y,k<5?HDSEA_PEARL:0xff9640);
    }
}

/* Two spring-steel blanks. The fixed rod butts do not belong to the
 * cast. Only the loose line beyond each tip and the floats travel. */
HDSEA_LIVE hdsea_rod(const Dx *s,int i)
{
    if(!dx_clip(42,144)) return;
    int drift=s->v[2],wind=s->v[1],t=s->t;
    int note=s->meter[2],air=s->v[3];
    int x=i?230:201,y=i?170:174;
    int tx=(i?214:172)+hdsea_wave(3*t+473*i)*wind/8200;
    int ty=(i?53:42)+note/62;
    if(dx_clip(42,73)) {
        int end=i?207*128-(drift+3)*14:157*128-drift*69;
        int bx=(end+64)/128;
        int by=(i?102:97)-drift*(i?10:12)/127+air/48;
        int rocking=hdsea_wave(t*5+i*418);
        by+=rocking*(wind+52)/8950-note/63;
        int cx=(128*tx+end)/2-256+hdsea_wave(t*3+i*147)*wind/41;
        if(i)cx=dx_clamp(cx,0,128*(tx-5));
        int cy=(ty+by)/2+6+wind/33;
        int ax=tx,ay=ty;
        /* The line descends from the tip. Stop at the bottom
         * of the strip and leave the float to its own clipping. */
        uint32_t above=dx_mix(0x572d43,0xc06548,drift);
        uint32_t below=dx_mix(0xb3a8bb,HDSEA_PEARL,drift+note/2);
        for(int j=1;j<=19 && ay<dx_y1;j++){
            int v=19-j;
            int a=(v*v*tx*128+2*j*v*cx+j*j*end+180*128)/(361*128);
            int b=(v*v*ty+2*j*v*cy+j*j*(by-5)+180)/361;
            if(b>=dx_y0)dx_line(ax,ay,a,b,b>=81?below:above);
            ax=a;ay=b;
        }
        /* Floats with painted cork, a wire stem and a broken wake. */
        int rad=5+((t/8+3*i)&7);
        HDSEA_OVAL(bx,by+1,6,1,0x264261);
        dx_wash(bx-rad,by,5,1,0xe3dad1,108+drift);
        dx_wash(bx+rad-4,by+1,5,1,HDSEA_PEARL,110+drift);
        dx_box(bx-3,by+2,5,1,0x81b3c2);
        dx_line(bx,by-5,bx+rocking/80,by-9,HDSEA_INK);
        dx_px(bx+rocking/80,by-9,HDSEA_AMBER);
        HDSEA_OVAL(bx,by-3,4,4,HDSEA_INK);
        HDSEA_OVAL(bx,by-3,3,3,i?0xf08224:0xe53c27);
        dx_box(bx-3,by-3,7,2,HDSEA_PEARL);
        dx_box(bx-2,by-5,2,1,HDSEA_AMBER);
        dx_px(bx-1,by-5,HDSEA_PEARL);
        dx_glow(bx,by-2,10,8,0xff6822,8+note+drift/4);
    }
    /* The blank bows through the ferrules. Each joint narrows a
     * little toward the tip. The line is paid through steel eyes. */
    /* The blank rises to the left. The eyes reach two pixels
     * left of its tip and one row below the joint. */
    if(tx-2>=dx_x1)return;
    int ax=x,ay=y,cx=(x+tx)/2+3,cy=(y+ty)/2;
    for(int j=1;j<=17 && ay+1>=dx_y0;j++){
        int v=17-j;
        int a=(v*v*x+2*j*v*cx+j*j*tx+144)/289;
        int b=(v*v*y+2*j*v*cy+j*j*ty+144)/289;
        if(b>=dx_y1){ax=a;ay=b;continue;}
        if(j<=6)HDSEA_STROKE(ax+1,ay,a+1,b,0x512d3c);
        if(j<12)hdsea_stroke(ax-1,ay,a-1,b,j<5?dx_ink(0x79473b):dx_ink(0xab785e));
        HDSEA_STROKE(ax,ay,a,b,HDSEA_INK);
        if(j<4)HDSEA_STROKE(ax+1,ay,a+1,b,HDSEA_INK);
        if(j%3==2){
            dx_box(a-2,b,4,2,HDSEA_INK);
            dx_px(a-2,b,HDSEA_AMBER);
            dx_px(a,b+1,0xb68f76);
        }
        ax=a;ay=b;
    }
    if(!dx_clip(y-44,56)) return;
    /* Bail, spool, crank and cork grip just above the sand spike. */
    int a=x-(i?7:9),b=y-26;
    DX_PAINT(a-7,b-3,
        DX_DISC(7,3,5,HDSEA_INK),DX_DISC(7,3,4,0x7d5a58),DX_RING(7,3,3,3,HDSEA_NIGHT),
        DX_OVAL(6,2,2,3,0xa57953),DX_BOX(5,0,3,1,HDSEA_PEARL),DX_LINE(6,4,1,7,HDSEA_INK),
        DX_BOX(0,6,2,3,HDSEA_NIGHT),DX_PX(1,6,HDSEA_AMBER));
    dx_line(a+3,b-1,x-3,y-37,HDSEA_INK);
    dx_line(a+3,b-3,a+6,b-3,HDSEA_AMBER);
    DX_PAINT(x-4,y-13,
        DX_LINE(4,13,17,18,HDSEA_NIGHT),DX_LINE(3,13,14,18,0x433247),
        DX_BOX(2,1,4,12,HDSEA_INK),DX_BOX(2,2,1,10,0x7e8294),DX_BOX(1,0,6,2,HDSEA_NIGHT),
        DX_BOX(1,0,4,1,HDSEA_SILVER),DX_OVAL(4,13,6,1,0x624a5e),DX_BOX(0,12,3,1,0xc99e89),
        DX_BOX(5,12,3,1,0x867989));
}

static const DxPixel hdsea_inks[]={
    DX_WORD(HDSEA_INK),DX_WORD(HDSEA_NIGHT),DX_WORD(0x39314b),DX_WORD(HDSEA_PLUM),
    DX_WORD(0x554255),DX_WORD(0x572936),DX_WORD(0x6f5461),DX_WORD(0x827082),
    DX_WORD(HDSEA_RUST),DX_WORD(0x9b2f23),DX_WORD(0xa88479),DX_WORD(0xc38561),
    DX_WORD(0xe45421),DX_WORD(0xf64415),DX_WORD(HDSEA_CORAL),DX_WORD(0xff5921),
    DX_WORD(HDSEA_AMBER)
};

/* The ring of granite, the coals and the crossed sticks never move.
 * Lay down only what shows, once, in row order. The low three bits hold
 * a length less one. Above them is an ink, a gap or a gap of 25s.
 * Under the flames, leave out what the near side of the ring covers.
 * The facets looking into the coals take the light of the moment.
 * Every run stays inside columns 129..191, so only rows need a clip.
 * See fire.c for the drawing and how to regenerate these runs. */
/* First pixel at 174*240+155. */
static const uint8_t hdsea_bed[]={
    40,0,72,0,7,8,15,41,114,17,72,2,72,4,7,7,15,88,
    136,0,64,1,41,80,74,114,40,72,112,17,72,40,6,89,5,15,
    42,136,24,64,89,64,40,136,80,72,104,74,41,80,72,104,72,114,
    1,91,25,2,72,15,42,81,27,64,88,136,89,64,75,40,152,80,
    76,88,64,88,136,28,40,72,112,17,72,40,4,7,7,14,42,80,
    73,144,24,48,28,64,89,64,72,136,40,80,74,89,65,24,136,29,
    72,80,74,112,72,113,7,7,14,41,112,41,80,41,72,129,25,48,
    24,144,26,64,24,136,91,64,88,136,64,31,129,72,80,40,73,112,
    17,112,72,40,4,7,14,40,81,73,43,0,57,130,26,48,26,90,
    65,24,136,26,48,24,144,131,40,152,80,40,73,80,75,115,2,7,
    14,47,3,98,131,89,64,24,136,64,28,48,24,130,96,1,96,0,
    97,40,72,80,73,104,75,41,3,7,14,103,2,96,0,96,89,28,
    136,26,48,24,144,128,90,64,88,136,3,97,2,79,40,24,2,7,
    14,103,2,91,31,48,130,27,94,103,47,24,2,7,7,14,89,31,
    48,24,144,133,29,4,7,31,15,25,48,130,4,96,131,48,7,7,
    31,1,7,15,135,24,
};
/* First pixel at 181*240+136. */
static const uint8_t hdsea_ring[]={
    40,0,72,7,8,15,42,114,17,73,3,8,15,42,80,75,115,0,
    7,121,25,0,7,49,3,7,72,1,72,3,7,14,42,80,73,104,
    77,5,122,25,33,6,25,1,50,153,2,40,73,112,17,112,72,40,
    112,73,40,6,14,41,80,73,79,152,1,40,120,72,25,137,32,2,
    7,24,33,24,0,51,40,73,80,75,118,4,14,41,80,41,72,79,
    40,24,72,113,17,72,3,40,0,72,4,72,3,34,25,41,72,80,
    78,41,72,42,4,14,43,58,77,25,112,152,72,115,41,114,17,72,
    41,112,17,41,3,32,72,40,152,80,72,79,40,24,41,25,2,14,
    24,44,78,40,26,40,76,24,80,74,115,72,80,73,114,73,80,112,
    17,112,73,40,77,42,28,2,14,24,46,72,42,26,40,25,75,152,
    24,78,24,75,41,24,80,76,115,56,75,41,28,3,14,25,40,47,
    31,74,40,24,78,152,24,75,40,25,78,42,74,42,27,5,14,28,
    40,26,31,75,25,78,40,24,74,42,24,58,45,25,43,27,7,14,
    30,31,75,40,26,56,76,25,57,72,41,25,47,27,41,27,1,7,
    14,28,31,41,72,41,26,40,76,40,26,72,42,27,40,29,31,6,
    7,14,24,1,26,46,27,42,72,41,26,72,43,25,31,31,3,7,
    7,14,28,40,30,44,27,43,25,31,31,5,7,7,14,28,31,40,
    30,40,29,2,24,5,24,2,15,24,31,31,31,1,7,7,15,24,
    4,30,0,30,2,8,15,24,6,24,
};
static const uint8_t hdsea_coal[]={0,2,8,10,11,12,16,19,29,32,34,54,57,61,68,};
HDSEA_LIVE hdsea_stones(const uint8_t *run,int left,int at,int energy)
{
    DxPixel glint=dx_ink(dx_mix(0xb97354,0xffde86,energy)),*row=dx_row(dx_y0);
    at-=dx_y0*240;
    unsigned size=(dx_y1-dx_y0)*240;
    do {
        int n=(*run&7)+1,c=*run>>3;
        if(c==1)n*=25;
        else if(c && (unsigned)at<size) {
            DxPixel ink=c==2?glint:hdsea_inks[c-3],*p=row+at;
            int k=n;
            do *p++=ink;
            while(--k);
        }
        at+=n;
        run++;
    } while(--left);
}

DX_HOT static __attribute__((noinline)) void hdsea_ember(int x,int y,int w,uint32_t c)
{
    dx_dash(x,y,w,dx_ink(c));
}

HDSEA_LIVE hdsea_fire(const Dx *s)
{
    if(!dx_clip(112,115)) return;
    int t=s->t,tempo=s->v[0],wind=s->v[1];
    int power=tempo+s->hit/5+s->meter[0]/3;
    int energy=dx_clamp(50+power+hdsea_wave(t*11)/10,0,255);
    if(dx_clip(157,54))
        dx_glow(160,185,55+tempo/4,24,0xf27432,energy);
    if(dx_clip(172,28)){
        /* The ring and the driftwood cover the rest of this shadow. */
        int right=dx_x1;
        if(right>141)dx_x1=141;
        dx_shade(157,190,31,7,HDSEA_NIGHT,180);
        dx_x1=right;
        dx_wash(170,196,3,1,HDSEA_NIGHT,180);
        /* The coals that show between the sticks. */
        for(unsigned j=0;j<sizeof hdsea_coal;j++){
            int i=hdsea_coal[j];
            uint32_t k=dx_rand(i+930);
            int a=143+k%35,b=181+(k>>6)%9;
            int z=energy+hdsea_wave(t*8+i*27);
            uint32_t c=dx_mix(0x741627,0xffaf30,z);
            dx_box(a,b,1+(k>>16)%4,1+(k&1),c);
        }
        hdsea_stones(hdsea_bed,sizeof hdsea_bed,174*240+155,energy);
    }
    dx_glow(160,181,39+tempo/9,22+tempo/7,0xff5217,34+energy/4+s->hit);
    dx_glow(160,182,20+tempo/7,14+tempo/10,0xff7e1e,71+energy/2);
    if(dx_y0>=200)return;
    /* The foot of each tongue stays over its own hot coal. The
     * tip peels off with the gust. A narrow inner tongue follows. */
    if(dx_y1>151)for(int j=-3;j<=3;j++){
        int d=j<0?-j:j;
        int span=9+power/9+hdsea_wave(t*13+j*134)/23;
        int h=dx_clamp(4+span*(5-d)/5,4,30);
        int foot=161+j*(3+tempo/84),y=184-(d&1)*3;
        if(!dx_clip(y-h,1+h)) continue;
        int first=y>=dx_y1?y-dx_y1+1:0;
        for(int i=first;i<h && y-i>=dx_y0;i++){
            int z=i*255/h;
            int bend=hdsea_wave(i*51-t*9+j*183);
            int a=foot+bend*(i+3)/530-wind*i*i/(587*h);
            int w=1+((h-i)*(h-i)*(2+power/62))/(h*h);
            hdsea_ember(a-w,y-i,z<211?1:2*w,dx_mix(0xffb325,0xef3921,z));
            if(z<211)hdsea_ember(a-w+1,y-i,2*w-1,dx_mix(0xfffa84,0xff7a0e,z));
            if(z<117)dx_dash(a-w/2,y-i,w,dx_ink(0xffffda));
        }
    }
    if(dx_clip(175,28))hdsea_stones(hdsea_ring,sizeof hdsea_ring,181*240+136,energy);
    dx_glow(159,184,22,13,0xff7a1f,15+tempo/2+s->meter[0]);
    if(!dx_clip(118,67)) return;
    /* Detached embers leave the bed and cool before the pennant. */
    for(int i=0;i<12+tempo/8;i++){
        int age=(t/2+i*37)&63;
        int h=age*(39+tempo/5)/64;
        if(!dx_clip(181-h,2))continue;
        uint32_t k=dx_rand(921+i);
        int a=153+k%17+hdsea_wave(t*4+i*17)/22-h*wind/261;
        int b=181-h;
        uint32_t c=i%3?0xff9d32:HDSEA_PEARL;
        dx_wash(a,b,1,1+(age<29),c,253-age*3);
        if(k&2)dx_wash(a+1,b+1,1,1,0xff4020,130-age*2);
    }
}

/* The steep parts of each blade climb one row per step. Combine
 * the row and column in one Q15 offset. Bias the slope away from
 * zero to take exact half-pixel ties in the direction of travel.
 * At most 19 steps (32/2 plus three rows of foot jitter). The
 * error is at most 19*19/32768, less than the smallest nonzero
 * distance to a tie (1/38). Leave shallow strokes and edge clips to the pen. */
HDSEA_LIVE hdsea_blade(int x,int y,int b,int top,DxPixel ink)
{
    int n=y-top,d=b-x;
    if((unsigned)x>=240 || (unsigned)b>=240 || (unsigned)(n-1)>=19 || d>n || d< -n){
        dx_line_ink(x,y,b,top,ink);
        return;
    }
    if(top>=dx_y1 || y<dx_y0)return;
    /* floor(32768/n)+1 for each possible rise. */
    static const uint16_t pitch[]={
        0,32769,16385,10923,8193,6554,5462,4682,4097,3641,
        3277,2979,2731,2521,2341,2185,2049,1928,1821,1725
    };
    int step=d*pitch[n]-240*32768;
    unsigned at=((y-dx_y0)*240+x)*32768+16384;
    unsigned size=(dx_y1-dx_y0)*240*32768;
    DxPixel *p=dx_row(dx_y0);
    for(;n>=1;n-=2){
        if(at<size)p[at>>15]=ink;
        at+=step;
        if(at<size)p[at>>15]=ink;
        at+=step;
    }
    if(n==0 && at<size)p[at>>15]=ink;
}

/* Wind-bent marram and seed heads on the near side of the dune. */
HDSEA_LIVE hdsea_grass(const Dx *s,int tuft)
{
    static const uint8_t clump[][3]={
        {6,189,33},{18,203,25},{36,203,34},{48,209,27},{65,209,27},{84,223,28},{230,217,31}
    };
    int x=clump[tuft][0],y=clump[tuft][1],size=clump[tuft][2];
    int direction=tuft==6?-1:1;
    if(!dx_clip(y-size-9,size+16) || !dx_near(x,size+size/2+10)) return;
    int wind=s->v[1];
    dx_shade(x,y+2,size/2,3,HDSEA_NIGHT,120);
    for(int i=0;i<26;i++){
        uint32_t k=dx_rand(i+41*x+829);
        int a=x+(int)(k%size)-size/2;
        int base=y+(int)((k>>21)%8)-4;
        int h=size/4+(k>>12)%(size*3/4);
        if(y-h-2>=dx_y1 || y+3<dx_y0) continue;
        int gust=hdsea_wave(s->t*3+a*6+i*14)*wind/3930;
        int spread=((int)((k>>8)%36)-10)*direction;
        int b=a+spread*h/34-wind*h/491+gust;
        if((a+5<dx_x0 && b+5<dx_x0) || (a-5>=dx_x1 && b-5>=dx_x1))continue;
        int u=a+(b-a)/4,v=a+(b-a)*3/5;
        DxPixel c=i%4==0?dx_ink(0xc77c46):i%4==1?dx_ink(0x734448):dx_ink(HDSEA_NIGHT);
        if(base<dx_y1 || y-h/2<dx_y1)hdsea_blade(a,base,u,y-h/2,c);
        if(y-h/2<dx_y0 && i%7!=0)continue;
        hdsea_blade(u,y-h/2,v,y-5*h/6,c);
        if(y-5*h/6>=dx_y0)hdsea_blade(v,y-5*h/6,b,y-h,c);
        if(i%7==0) {
            int left=b<a?-1:1;
            hdsea_blade(u+1,y-h/2,v+1,y-5*h/6,dx_ink(0xeca553));
            HDSEA_STROKE(v+1,y-5*h/6,b,y-h,0xffce7f);
            /* The five seed strokes cover the spine through x+4. */
            dx_px(b+left*5,y-h-1,0x63333e);
            for(int j=0;j<5;j++){
                int wx=b+left*j,wy=y-h-(j>0)-(j==2 || j==3);
                if((unsigned)wx>=240)continue;
                DxPixel *p=dx_row(dx_y0);
                unsigned at=(wy-dx_y0)*240+wx,size=(dx_y1-dx_y0)*240;
                if(at<size)p[at]=j&1?dx_ink(0xffdb7b):dx_ink(0xffab42);
                if(at+240<size)p[at+240]=dx_ink(0xc97e34);
                if(at+480<size)p[at+480]=dx_ink(0xc97e34);
            }
        }
    }
}

/* Heel marks, driftwood and the near lip belong to the plate. The fire and
 * the rods stay above row 209 and clear of the lip. */
HDSEA_DRAW hdsea_dune(int still)
{
    if(!dx_clip(165,75)) return;
    /* A line of heel marks that bends around the ashes. */
    for(int j=0;j<10;j++){
        int x=107+j+(j%2?5:-5)+dx_wave(39-j*3)/19;
        int y=171+j*5+j*j/5;
        if(y+6<dx_y0 || y-6>=dx_y1) continue;
        dx_tilt(x,y,2+j/4,2+j/5,j%2?1:-1,0x936c67);
        dx_tilt(x,y-1,2+j/4,1+j/5,j%2?1:-1,0x423342);
        dx_box(x-1,y+1,3,1,0xc28968);
        dx_box(x-2,y-3,3,1,0x553c4d);
        dx_px(x+3,y-2,0xba846c);
    }
    /* Salt-bleached driftwood. */
    for(int j=0;j<3;j++) {
        int x=189+j*5,y=190+j*6;
        int end=223+11*j,to=176+j*8;
        if(to>=dx_y1 || y+9<dx_y0 || x-4>=dx_x1)continue;
        for(int k=0;k<9;k++){
            DxPixel c=k<1?dx_ink(0xb79282):k<4?dx_ink(0x695161):k<6?dx_ink(0x372539):dx_ink(HDSEA_NIGHT);
            hdsea_stroke(x,y+k,end,to+k,c);
        }
        HDSEA_STROKE(x+4,y+3,end-7,to+6,0x3e2a3e);
        HDSEA_STROKE(x+7,y+1,end-13,to+6,0xe89952);
        DX_PAINT(x-1,y,
            DX_OVAL(1,4,3,4,HDSEA_INK),DX_OVAL(1,3,2,3,0x794840),DX_PX(0,2,HDSEA_AMBER),
            DX_PX(1,4,HDSEA_INK));
    }
    HDSEA_MARKS(0,0,HDSEA_L(209,184,215,176,HDSEA_NIGHT),HDSEA_L(210,184,216,176,0x976351));
    /* A low lip of loose sand runs down into the picture. */
    if(still) for(int x=dx_x0&~1;x<118 && x<dx_x1;x+=2){
        uint32_t k=dx_rand(115+x);
        int y=185+x/5+x*x/480+dx_wave(x*3)/52+(k%3);
        if(y>=dx_y1)continue;
        dx_box(x,y,2,240-y,0x302238);
        dx_box(x,y,2,4+(k>>8)%5,0x483046);
        dx_box(x,y,2,1+(k>>10)%2,0x795362);
        if(k&8) dx_box(x,y,2,1,0xa56856);
        dx_box(x,y+12+(k>>8)%19,2,1,HDSEA_NIGHT);
        dx_px(x+1,y+8+(k>>12)%5,0x75414b);
    }
}

/* Only rows 96..146 can contain both open water and the camp.
 * While making the plate, compare the drawing with the bare sand
 * one strip at a time. Keep just the covered spans and their colours.
 * Leave the cab in front of the second strip's work area. */
enum { HDSEA_RUNS=256, HDSEA_CAB=2160, HDSEA_MASK=2*HDSEA_RUNS+HDSEA_CAB+27*240 };
#ifdef DX_RGB565
/* The firelight and rods pass behind the footprints and driftwood.
 * On HOME, save both strips at the end of the packed camp. On ENV,
 * the plate itself needs that space. The truck is cropped, so keep
 * the one visible strip in the spare part of its cab instead. */
enum {
    HDSEA_UPPER=880, HDSEA_LOWER=349, HDSEA_PRINT=HDSEA_UPPER+HDSEA_LOWER,
    HDSEA_CAB_READY=HDSEA_RUNS-1, HDSEA_READY=2*HDSEA_RUNS-1
};
HDSEA_DRAW hdsea_marks(DxPixel *ink,int save)
{
    /* Skip then copy in row order, from rows 168 and 200. check_dune
     * compares both silhouettes with hdsea_dune on contrasting grounds. */
    static const uint8_t upper[]={
        96,3,239,4,236,3,235,4,236,4,237,2,10,3,237,3,2,1,234,3,
        238,4,101,2,5,2,126,4,100,2,4,4,118,3,6,2,101,2,1,7,
        120,4,105,11,120,3,105,12,118,4,104,14,118,4,102,16,119,2,100,19,
        130,3,86,21,9,2,119,3,2,1,80,22,7,6,119,3,81,22,6,9,
        120,4,77,21,6,12,120,4,74,22,4,16,121,2,73,22,3,19,194,21,
        3,22,112,3,78,20,1,26,114,1,1,2,74,18,1,29,113,5,74,46,
        6,1,106,6,74,43,5,6,106,5,76,39,3,11,107,1,1,1,77,36,
        2,15,188,31,1,20,119,3,67,2,1,48,118,5,1,1,67,48,
        0,0
    };
    static const uint8_t lower[]={
        118,6,67,49,119,6,67,48,119,6,67,47,121,4,69,41,127,1,1,1,
        70,2,1,32,122,3,1,1,81,28,127,5,79,24,131,6,80,19,134,6,
        81,14,
        0,0
    };
    int bottom=dx_y0==200;
    const uint8_t *run=bottom?lower:upper;
    if(bottom)ink+=HDSEA_UPPER;
    DxPixel *row=dx_row(bottom?200:168);
    while(run[1]) {
        int len=run[1];
        row+=run[0];
        if(save)__builtin_memcpy(ink,row,len*sizeof *row);
        else __builtin_memcpy(row,ink,len*sizeof *row);
        row+=len;
        ink+=len;
        run+=2;
    }
}
#endif
static void dx_homedownshore(const Dx *s)
{
    int start=dx_y0<96?96:dx_y0,end=dx_y1>147?147:dx_y1;
    int n=(end-start)*240;
    int overlap=(dx_y0==80 || dx_y0==120) && dx_y1-dx_y0==40 &&
        s->pass!=DX_ALL && DX_MASK_PIXELS>=HDSEA_MASK;
    DxPixel *runs=overlap?DX_MASK+(dx_y0==120?HDSEA_RUNS:0):0;
    DxPixel *saved=overlap?DX_MASK+2*HDSEA_RUNS+(dx_y0==120?HDSEA_CAB:0):0;
    DxPixel *row=overlap?dx_row(start):0;
    if(dx_still(s)){
        if(dx_clip(0,80))hdsea_sky(s);
        hdsea_sand();
    }
    if(!dx_live(s) && (overlap || n<=0)) {
        if(overlap)__builtin_memcpy(saved,row,n*sizeof *row);
        hdsea_truck(s);
        hdsea_tent(s);
        if(overlap) {
            int k=0,covered=0;
            for(int i=0;i<n;){
                if(row[i]==saved[i]) { ++i; continue; }
                int a=i++;
                while(i<n && row[i]!=saved[i])++i;
                covered+=i-a;
                if(k+2>=HDSEA_RUNS || (dx_y0==80 && covered>HDSEA_CAB)) {k=0;break;}
                runs[k++]=i-a;
                runs[k++]=a;
            }
            runs[k]=0;
#ifdef DX_RGB565
            /* k is even, so the last odd word is never a run. */
            runs[HDSEA_RUNS-1]=k && (dx_y0==80?
                covered<=HDSEA_CAB-HDSEA_UPPER:covered<=n-HDSEA_PRINT);
#endif
            if(!k)__builtin_memcpy(row,saved,n*sizeof *saved);
            else {
                DxPixel *out=saved;
                for(int j=0;j<k;j+=2) {
                    __builtin_memcpy(out,row+runs[j+1],runs[j]*sizeof *row);
                    out+=runs[j];
                }
            }
        }
    }
    /* Air fixes the waterline until the plate changes. Lay in the
     * gradient once, after finding the camp against its original sand. */
    if(dx_still(s)) {
        dx_grad(0,80,240,33+s->v[3]*23/127,0x415472,0x12314b);
        dx_box(0,80,240,1,0x4d4767);
    }
    if(dx_live(s))hdsea_water(s);
    if(overlap && *runs) {
        while(*runs){
            int length=*runs++,a=*runs++;
            __builtin_memcpy(row+a,saved,length*sizeof *saved);
            saved+=length;
        }
    } else if(dx_live(s) && (dx_still(s) || n>0)) {
        hdsea_truck(s);
        hdsea_tent(s);
    }
    if(dx_still(s))hdsea_dune(1);
#ifdef DX_RGB565
    DxPixel *stamp=0;
    if((dx_y0==160 || dx_y0==200) && dx_y1-dx_y0==40 &&
       s->pass!=DX_ALL && DX_MASK_PIXELS>=HDSEA_MASK) {
        if(!dx_x0 && dx_x1==240 && DX_MASK[HDSEA_READY])
            stamp=DX_MASK+HDSEA_MASK-HDSEA_PRINT;
        else if(dx_y0==160 && dx_x1-dx_x0==144 && DX_MASK[HDSEA_CAB_READY])
            stamp=DX_MASK+2*HDSEA_RUNS+HDSEA_CAB-HDSEA_UPPER;
        if(stamp && dx_still(s))hdsea_marks(stamp,1);
    }
#endif
    if(!dx_live(s))return;
    /* The headlamp spills onto the water beyond the hood. */
    dx_glow(100,123,10,8,0xffcb58,44+s->v[3]/2);
    hdsea_rod(s,0);hdsea_rod(s,1);
    hdsea_fire(s);
#ifdef DX_RGB565
    if(stamp)hdsea_marks(stamp,0);
    else
#endif
    if(dx_y0<209) {
        /* A preview strip can start below the driftwood. Never
         * let the temporary bottom edge precede its top. */
        int bottom=dx_y1;
        if(bottom>209)dx_y1=209;
        hdsea_dune(0);
        dx_y1=bottom;
    }
    if(dx_y1>147)for(int i=0;i<7;i++)hdsea_grass(s,i);
}
#undef HDSEA_DRAW
#undef HDSEA_LIVE
#undef HDSEA_L
#undef HDSEA_O
#undef HDSEA_B
#undef HDSEA_MARKS
