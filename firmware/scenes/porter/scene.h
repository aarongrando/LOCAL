/* SPDX-License-Identifier: GPL-3.0-only */
/* PORTER ST, looking down over the patch leads. Angles increase clockwise.
 * Each box starts at the upper left of the casting, before the front wall
 * drops away. Leave rows 186 onward still for the live phrase. */
/* Two integral shears give each box, its inset and stamped markings the
 * same slant. A horizontal run has one inverse even on a one-pixel step. */
typedef struct {
    int16_t x,y;
    int8_t kx,ky;
} ps_plane;
static int ps_y(const ps_plane *d,int u,int v)
{
    return d->y + v + ((d->ky * u + 32) >> 6);
}
static int ps_x(const ps_plane *d,int u,int v)
{
    return d->x + u + ((d->kx * (ps_y(d,u,v)-d->y) + 32) >> 6);
}
static void ps_face(const ps_plane *d,int u,int v,int w,int h,uint32_t color)
{
    int l=ps_y(d,u,v),r=ps_y(d,u+w-1,v);
    int bottom=(l>r?l:r)+h,top=l<r?l:r;
    if(!dx_clip(top,bottom-top))return;
    int k=d->ky<0?-d->ky:d->ky;
    for(int y=top;y<bottom;y++){
        if(!dx_clip(y,1)) continue;
        int a=u,b=u+w-1;
        if(k) {
            /* Shift the origin to keep division positive at negative angles. */
            int j=(y-d->y-v)*64+31+k*256;
            int high=j/k-256,low=(j-h*64)/k-256;
            int t=d->ky<0?-high:low+1,s=d->ky<0?-low-1:high;
            if(a<t)a=t;
            if(b>s)b=s;
        }
        if(a<=b) dx_box(d->x+a+((d->kx*(y-d->y)+32)>>6),y,b-a+1,1,color);
    }
}
/* Quarter-table interpolation. Keep the two open filter positions on
 * the middle detent. Angle is in 256ths of a turn clockwise from north. */
static int ps_rad(int phase,int radius)
{
    int p=phase&255,a=p>>2,i=p&3;
    int t=dx_wave(a)*(4-i)+dx_wave((a+1)&63)*i;
    return (t*radius+256)>>9;
}
static int ps_phase(int value,int filter)
{
    if(filter && (value==63 || value==64))return 0;
    return (value*192+63)/127-96;
}
/* Follow the bend of a rubber patch lead or a wire in the spring tank.
 * Quadratic segments share their end point. */
static void ps_trace(const int16_t *p,int n,int dx,int dy,uint32_t color)
{
    for(;n>0;n--,p+=4) {
        int l=p[1]<p[3]?p[1]:p[3],r=p[1]>p[3]?p[1]:p[3];
        if(p[5]<l)l=p[5];
        if(p[5]>r)r=p[5];
        if(!dx_clip(l+dy,r-l+1))continue;
        int a=p[0],b=p[1];
        for(int i=1;i<=16;i++) {
            int j=16-i;
            int x=(j*j*p[0]+2*i*j*p[2]+i*i*p[4]+128)>>8;
            int y=(j*j*p[1]+2*i*j*p[3]+i*i*p[5]+128)>>8;
            if(a!=x || b!=y)dx_line(a+dx,b+dy,x+dx,y+dy,color);
            a=x; b=y;
        }
    }
}

enum { PS_ECHO,PS_ROOM,PS_DRIVE,PS_FELT,PS_FILTER };
enum {
    PS_INK=0x100d1b, PS_COAL=0x211725, PS_GRAPE=0x382535, PS_TEA=0x633340,
    PS_HOT=0xffa65b, PS_GOLD=0xffd388, PS_BONE=0xffedca, PS_WHITE=0xfffbdc
};
typedef struct {
    ps_plane d;
    uint8_t w,h,z;
    uint32_t shadow,front,shade,enamel,lip,shine;
} ps_case;
static const ps_case ps_cases[5]={
    {{14,53,10,-7},74,55,11, 0x162032,0x31454a,0x45605f,0x799786,0xd6d59a,0xffefa8},
    {{156,108,-17,9},81,65,10, 0x151628,0x24304c,0x304768,0x496888,0x8493a2,0xfbc186},
    {{13,125,16,-10},45,53,11, 0x331026,0x702337,0x8c2834,0xb84729,0xf3813a,0xffde83},
    {{81,110,-11,9},49,66,7, 0x231329,0x442234,0x5a132e,0x901b33,0xbe3549,0xff8860},
    {{122,22,-18,10},106,67,11, 0x0e0b16,0x1e1120,0x211927,0x2e2430,0x644449,0xf2ac6a}
};
static void ps_round(const ps_plane *d,int u,int v,int w,int h,uint32_t c)
{
    ps_face(d,u+1,v,w-2,h,c);
    ps_face(d,u,v+1,1,h-2,c); ps_face(d,u+w-1,v+1,1,h-2,c);
}
/* Eight bytes per fixed accent in local coordinates, with enough room
 * for the edge of a switch stem left of the stamped position. */
enum { PS_BOX,PS_OVAL,PS_LINE,PS_RING,PS_FACE,PS_ROUND };
typedef struct { uint8_t kind,x,y,w,h,r,g,b; } ps_mark;
#define PS_MARK(op,x,y,w,h,c) {PS_##op,(x)+9,(y)+9,(w)+(PS_##op==PS_LINE?9:0), \
    (h)+(PS_##op==PS_LINE?9:0),(c)>>16,((c)>>8)&255,(c)&255}
#define PS_STAMP(d,x,y,...) do { static const ps_mark marks[]={__VA_ARGS__}; \
    ps_stamp((d),(x)-9,(y)-9,marks,sizeof marks/sizeof marks[0]); } while(0)
static void ps_stamp(const ps_plane *d,int left,int top,const ps_mark *m,unsigned count)
{
    for(;count;count--,m++){
        int x=left+m->x,y=top+m->y,w=m->w,h=m->h;
        uint32_t c=(m->r<<16)|(m->g<<8)|m->b;
        switch(m->kind) {
        case PS_BOX: dx_box(x,y,w,h,c); break;
        case PS_OVAL: dx_oval(x,y,w,h,c); break;
        case PS_LINE: dx_line(x,y,left+w,top+h,c); break;
        case PS_RING: dx_ring(x,y,w,h,c); break;
        case PS_FACE: ps_face(d,x,y,w,h,c); break;
        case PS_ROUND: ps_round(d,x,y,w,h,c); break;
        }
    }
}
static void ps_screw(int x,int y)
{
    PS_STAMP(0,x,y,
        PS_MARK(BOX,-1,-2,3,5,PS_COAL),PS_MARK(BOX,-2,-1,5,3,PS_INK),
        PS_MARK(BOX,-1,-1,3,3,0xad6950),PS_MARK(BOX,-1,-1,2,1,PS_BONE),
        PS_MARK(BOX,-1,0,1,1,PS_HOT),PS_MARK(LINE,-1,1,1,-1,PS_INK),
        PS_MARK(BOX,1,1,1,1,0xd6855a));
}
/* Rolled nickel surrounds, a brushed steel top and a bright reflection
 * of the window on each side of the knurled thread. */
static void ps_stomp(int x,int y)
{
    if(!dx_clip(y-9,17)) return;
    dx_shade(x+3,y+2,7,5,PS_INK,176);
    PS_STAMP(0,x,y,
        PS_MARK(OVAL,0,1,6,5,PS_INK),PS_MARK(OVAL,0,0,6,5,0x96523c),
        PS_MARK(OVAL,0,-1,6,4,PS_GOLD),PS_MARK(OVAL,1,-1,5,4,0x86564e),
        PS_MARK(OVAL,0,-1,5,3,PS_INK),PS_MARK(BOX,-3,-6,7,6,0x4a2830),
        PS_MARK(BOX,-3,-6,2,6,0xab603c),PS_MARK(BOX,-3,-6,1,5,PS_GOLD),
        PS_MARK(BOX,2,-6,1,6,0xd99c6b),PS_MARK(BOX,-4,-6,8,2,PS_INK),
        PS_MARK(OVAL,0,-5,4,3,0x683f38),PS_MARK(OVAL,0,-6,4,3,PS_BONE),
        PS_MARK(OVAL,1,-6,3,3,0xd59b7b),PS_MARK(BOX,-2,-7,5,1,0xffc794),
        PS_MARK(BOX,-3,-7,3,1,PS_WHITE),PS_MARK(BOX,-5,-2,1,3,PS_WHITE),
        PS_MARK(BOX,-3,2,4,1,0xffe5b6),PS_MARK(BOX,5,0,1,1,PS_BONE));
}
/* Patches of flaked enamel on the edges that get knocked together. */
static void ps_wear(const ps_plane *d,int id)
{
    static const int8_t chips[][4]={
        {0,1,10,-7},{0,1,30,-10},{0,6,53,9},{0,38,53,7},{0,53,1,5},
        {0,4,11,-4},{0,25,1,6},{0,8,39,-4},{0,71,23,-4},{0,63,53,5},
        {1,2,19,-8},{1,3,45,-10},{1,2,34,-5},{1,8,62,7},{1,39,63,9},
        {1,42,1,5},{1,56,63,9},{1,76,57,-6},{1,68,3,4},
        {2,6,38,6},{2,3,38,-4},{2,8,51,6},{2,2,6,-8},{2,30,2,5},
        {2,40,30,-6},{2,36,41,6},{2,18,51,12},{2,32,14,4},
        {4,19,65,8},{4,38,65,5},{4,70,65,4},{4,33,1,7},{4,82,1,5}
    };
    for(unsigned i=0;i<sizeof chips/sizeof chips[0];i++){
        const int8_t *p=chips[i];
        if(p[0]!=id)continue;
        int l=p[3],n=l>0?l:-l;
        for(int j=0;j<n;j++){
            unsigned a=dx_rand(i*49+j+1);
            int u=p[1]+(l>0?j:(a&1)),v=p[2]+(l>0?(a&1):j);
            int x=ps_x(d,u,v),y=ps_y(d,u,v);
            uint32_t c=a&128?0xd78240:0x833c2c;
            dx_px(x,y,c);
            if(a&32)dx_px(x,y-1,a&8?0xffd07e:0xf89e56);
            if(!(a&6))dx_px(x+1,y+1,0xa84733);
        }
    }
}
static void ps_casing(const Dx *s,int id)
{
    const ps_case *b=&ps_cases[id];
    const ps_plane *d=&b->d;
    int w=b->w,h=b->h,z=b->z;
    int deep=id==PS_FILTER,rag=id==PS_FELT;
    ps_plane cast=*d;
    cast.x+=5; cast.y+=z+5;
    ps_round(&cast,-1,0,w+3,h+1,0x250e20);
    cast.x-=2;cast.y-=3;
    ps_round(&cast,-1,0,w+1,h,PS_INK);
    /* Project a narrow upright wall beneath the face. */
    for(int i=z;i>0;i--) {
        cast=*d;cast.y+=i;
        int edge=d->kx>=0;
        ps_face(&cast,edge?0:w-3,1,3,h-2,i>=z-1?PS_INK:
            edge?(i>z-3?b->shadow:b->front):b->shadow);
        ps_face(&cast,1,h-1,w-2,1,i>=z-1?PS_INK:i>z-3?b->shadow:b->front);
    }
    cast=*d;cast.y+=z-2;
    ps_face(&cast,1,h-1,w-2,1,dx_mix(b->front,b->lip,44));
    for(int i=0;i<45;i++){
        unsigned n=dx_rand(w*17+i);
        int u=1+n%(w-2),x=ps_x(d,u,h-1),y=ps_y(d,u,h-1)+1+(n>>9)%(z-2);
        if(y+1<s->y0||y>=s->y1) continue;
        dx_px(x,y,(n&128)?b->shadow:dx_mix(b->front,b->lip,50));
        if(!(n&7))dx_px(x,y+1,b->shadow);
    }
    ps_round(d,0,0,w,h,b->shadow);
    ps_round(d,1,0,w-2,h-1,b->lip);
    ps_round(d,1,1,w-2,h-2,b->shade);
    ps_round(d,2,1,w-4,h-3,b->enamel);
    ps_face(d,2,0,w/2,1,b->shine);
    ps_face(d,1,2,1,h-4,dx_mix(b->lip,b->shine,110));
    ps_face(d,2,h-2,w-4,1,dx_mix(b->lip,b->enamel,113));
    /* Oxidised speckle stays put on the casting, with denser blisters
     * and bright grains of bare alloy on the rolled edges. */
    int area=w*h;
    int count=rag?area/3:area/10;
    for(int i=0;i<count;i++){
        unsigned n=dx_rand(307*w+i);
        int u=1+n%(w-2),v=1+(n>>11)%(h-2);
        int y=ps_y(d,u,v);
        if(y+1<s->y0 || y>=s->y1)continue;
        int x=ps_x(d,u,v);
        int edge=u<4 || v<4 || u>w-5 || v>h-5;
        int chip=edge && !(n&0x600);
        uint32_t c=chip?((n&0x40000)?0x8a493d:b->shine):
            dx_mix(b->enamel,n&0x800?b->shadow:b->lip,rag?132:deep?70:84);
        dx_px(x,y,c);
        if((n&0x1c0)==0) {
            dx_px(x+1,y,c);
            dx_px(x+1,y+1,chip?0x63323a:b->shade);
        }
    }
    ps_wear(d,id);
    for(int i=0;i<4;i++) {
        int u=(i&1)?w-5:4,v=(i&2)?h-5:4;
        if(deep)u+=(i&1)?-7:7;
        if(rag && i<2)continue;
        ps_screw(ps_x(d,u,v),ps_y(d,u,v));
    }
}
/* Four cuts in the walnut rails flank the black filter casting. */
static void ps_walnut(const ps_plane *d)
{
    static const uint32_t grain[8]={0x502035,0xcc5932,0xa13e27,0x823422,
        0xb54a24,0x7e2931,0x622336,0x42182a};
    for(int r=0;r<2;r++) {
        int a=r?98:0;
        ps_plane side=*d;
        side.y+=10;
        ps_round(&side,a-1,-1,10,69,PS_INK);
        for(int i=0;i<8;i++) {
            side.y=d->y+9;
            ps_face(&side,a+i,-1,1,69,dx_mix(grain[i],0x321020,r?99:72));
            side.y=d->y-1;
            ps_face(&side,a+i,0,1,68,grain[i]);
        }
        ps_face(d,a+1,-1,5,1,PS_HOT);
        for(int j=0;j<95;j++) {
            unsigned n=dx_rand(86*r+j+101);
            int u=a+n%7,v=(n>>8)%65;
            int sun=(!r && (((v+7)%22)<8));
            ps_face(d,u,v,1,1+(n>>17)%4,sun?(n&4?PS_HOT:0xee672c):
                    (n&16?0x752634:0xe46d35));
        }
        ps_face(d,a+1,0,1,13,PS_GOLD);
        ps_face(d,a+2,65,4,1,r?0xe26433:PS_HOT);
    }
}
static void ps_dial(const Dx *s,int id,int x,int y,int r,int aux)
{
    if(!dx_clip(y-r-12,2*r+30))return;
    const ps_plane *d=&ps_cases[id].d;
    int ivory=id==PS_DRIVE && !aux,silver=aux && (id==PS_ECHO || id==PS_ROOM);
    int light=ivory || silver,hero=r>14;
    int ry=(r*4+2)/5,z=(r+1)/2+1;
    int phase=aux?aux:ps_phase(s->v[id],id==PS_FILTER)-d->kx/2;
    int pointing=!aux && s->focus==id;
    int scale=r+4+2*hero;
    uint32_t graduations=id==PS_ECHO?0x3d2730:hero?0xefbd7c:0xffcf82;
    uint32_t mark=light?0x241626:pointing?PS_WHITE:PS_BONE;
    /* The scale is painted on the surface below the knob. */
    if(pointing)dx_glow(x,y+3,scale+8,scale+5,0xff872d,110);
    if(!aux) {
        int low=hero?16:8;
        for(int k=-low;k<=low;k++){
            int a=k*96/low-d->kx/2;
            int m=scale+((k&3)?0:2);
            if(id==PS_FELT || (id==PS_DRIVE && k>=-2 && k<=2))continue;
            int active=pointing && phase>=a-4 && phase<=a+4;
            dx_line(x+ps_rad(a,scale-1),y+z/3-ps_rad(a+64,(scale-1)*4/5),
                    x+ps_rad(a,m),y+z/3-ps_rad(a+64,m*4/5),
                    active?PS_WHITE:graduations);
        }
        if(hero)dx_ring(x,y+z/3,r+3,ry+3,0xe89858);
        if(id==PS_FELT)dx_oval(x,y+z+1,r+2,ry+1,0xe58a46);
    } else if(id==PS_FILTER) {
        for(int i=0;i<9;i++){
            int a=i*24-90;
            dx_px(x+ps_rad(a,8),y+2-ps_rad(a+64,6),0xffcb81);
        }
    }
    dx_shade(x+r/2,y+z+2,r+1,ry+1,0x0a0715,158);
    dx_oval(x,y+z+1,r+1,ry,PS_INK);
    dx_oval(x,y+z,r,ry,light?0x955336:PS_COAL);
    dx_box(x-r,y,r*2+1,z,PS_INK);
    /* Vertical moulding seams roll with the knob. Copper reflected on
     * the left, blue ink under the overhung rim on the right. */
    int step=aux?16:hero?8:12;
    for(int k=64+(phase&3);k<=192;k+=step) {
        int u=ps_rad(k,r),v=-ps_rad(k+64,ry);
        int warm=k>=158;
        uint32_t high=light?(warm?PS_GOLD:0xba7b50):warm?0xb56539:0x493140;
        uint32_t body=light?(warm?0xe7994b:0x784347):warm?0x602b29:0x291c29;
        dx_box(x+u,y+v,1,z,body);
        if(u+1<r && !aux) dx_box(x+u+1,y+v,1,z-1,high);
    }
    dx_box(x-r,y,1,z-1,light?PS_BONE:0xf38c45);
    if(!aux)dx_box(x-r+1,y+ry/2,1,z-3,light?PS_GOLD:0xb56135);
    /* Small facets break the broad injection-moulded top into a
     * subdued sunburst without softening the 1px outer silhouette. */
    dx_oval(x,y,r,ry,light?0xe1a275:0x392936);
    for(int i=0;i<12;i++) {
        static const uint32_t black[12]={0x352632,0x30222f,0x291d2b,0x382432,
            0x493244,0x513440,0x382433,0x30202d,0x4a3440,0x513941,0x46303b,0x392836};
        int a=i*256/12,b=(i+1)*256/12;
        uint32_t c=light?dx_mix(black[i],silver?0xf5ac82:0xffdd9c,silver?166:216):black[i];
        dx_poly((int[]){x,y,x+ps_rad(a,r),y-ps_rad(a+64,ry),
            x+ps_rad(b,r),y-ps_rad(b+64,ry)},3,c);
    }
    if(!aux) {
        for(int i=0;i<r*2;i++){
            int a=dx_rand(i+31*r)&255;
            int rad=r-(dx_rand(i+21)%r);
            dx_px(x+ps_rad(a,rad),y-ps_rad(a+64,rad*4/5),
                light?0xf2bf88:(a>128?0x593542:0x442b37));
        }
    }
    dx_box(x-r+1,y-ry/2,1,2,light?PS_WHITE:PS_HOT);
    dx_box(x-r/2-1,y-ry+1,r/3+1,1,light?PS_WHITE:0xbb7954);
    dx_box(x-r/3,y+ry,r/3+1,1,light?PS_HOT:0x986455);
    int x0=x+ps_rad(phase,r/5),y0=y-ps_rad(phase+64,ry/5);
    int x1=x+ps_rad(phase,r-1),y1=y-ps_rad(phase+64,ry);
    if(!aux) {
        int ax=ps_rad(phase+64,1),ay=ps_rad(phase,1);
        if(ax && ay) {
            if((x1-x0)*(x1-x0)>(y1-y0)*(y1-y0)) ax=0;
            else ay=0;
        }
        dx_line(x0+ax,y0+ay,x1+ax,y1+ay,ivory?0x5e2a2d:0xffce85);
        if(hero)dx_line(x0-ax,y0-ay,x1-ax,y1-ay,0xc29261);
    }
    dx_line(x0,y0,x1,y1,mark);
    if(pointing) {
        /* A travelling reflection in the milled lip catches the marked
         * end of the pointer, especially across the black dial faces. */
        int xx=x+ps_rad(phase,r+2),yy=y-ps_rad(phase+64,ry+2);
        uint32_t glint=id==PS_FILTER && s->v[id]>64?0x54ffe8:0xffb130;
        dx_glow(xx,yy,8,6,glint,160+s->hit/2);
        dx_box(x1-1,y1-1,2,2,mark);
        dx_box(xx,yy,2,1,PS_WHITE);
    }
}
static void ps_led(const Dx *s,int id,int x,int y)
{
    if(!dx_clip(y-15,31))return;
    int v=s->v[id];
    static const uint32_t lamp[]={0xaaff00,0xff9e00,0xff2400,0xff1730,0xff6500};
    int filter=id==PS_FILTER,pointing=s->focus==id;
    uint32_t color=filter&&v>64?0x71ffe9:lamp[id];
    int level=filter?(v<63?63-v:v>64?v-64:0)*2:v;
    int pulse=id==PS_DRIVE?s->hit:(128+dx_wave((s->t+44-id*11)&63))/2;
    if(id==PS_FELT) pulse=pulse*(190-v)/190;
    int active=level || filter || pointing;
    int r=filter?4:3;
    dx_oval(x,y+1,r+1,r,0x441627);dx_oval(x,y-1,r+1,r,0xba7254);
    dx_oval(x,y,r,r,0x50172a);
    if(active) {
        int power=dx_clamp(69+level/2+pulse*3/4+pointing*64,0,255);
        dx_glow(x,y,r*4,r*3,color,power/2);
        dx_glow(x,y,2*r,2*r,color,power);
        dx_disc(x,y,r-1,dx_mix(0x771220,color,dx_clamp(power+40,0,255)));
        dx_oval(x,y,1+filter,1,dx_mix(color,PS_WHITE,dx_clamp(power+54,0,255)));
        dx_px(x,y,PS_WHITE);
        dx_px(x-1,y-1,PS_WHITE);
        if(pulse>99 || pointing){
            dx_box(x-r+1,y,r*2-1,1,color);
            dx_wash(x-2*r,y,4*r+1,1,color,71);
            dx_box(x,y-1-filter,1,3+2*filter,PS_WHITE);
            dx_box(x-1,y,3,1,PS_WHITE);
        }
    } else dx_box(x-1,y-1,2,1,0xea7257);
}
/* Brass spring box under glass, and the smoked window on the tape loop. */
static void ps_window(const Dx *s,int id)
{
    const ps_plane *d=&ps_cases[id].d;
    int tape=id==PS_ECHO,u=tape?7:8,v=tape?4:5,w=tape?60:65,h=tape?22:23;
    if(!dx_clip(d->y-7,47))return;
    ps_round(d,u-1,v-1,w+2,h+2,PS_GOLD);
    ps_round(d,u,v,w,h,0x7a4127);
    ps_round(d,u+1,v+1,w-2,h-2,PS_INK);
    ps_face(d,u+2,v+2,w-4,h-4,tape?0x452630:0x512112);
    ps_face(d,u+3,v+h-4,w-6,2,0x9a542e);
    ps_face(d,u+3,v+2,w-5,1,0x27101a);
    if(tape) {
        PS_STAMP(d,u,v,
            PS_MARK(FACE,11,4,34,11,0x662c28),PS_MARK(FACE,11,4,34,1,0xffac5e),
            PS_MARK(FACE,14,14,34,1,0xb3653f));
        for(int j=0;j<2;j++) {
            int x=ps_x(d,u+14+j*31,v+10),y=ps_y(d,u+14+j*31,v+10);
            int phase=s->v[0]?(s->t*(j?3:2)>>2):0;
            PS_STAMP(0,x,y,
                PS_MARK(OVAL,0,3,10,8,PS_INK),PS_MARK(OVAL,0,1,10,8,0x7d402f),
                PS_MARK(OVAL,0,0,10,7,0xea9c6a),PS_MARK(OVAL,0,0,9,7,0xb57257),
                PS_MARK(OVAL,0,-1,8,6,0xb77d60));
            for(int i=0;i<3;i++){
                int a=phase+85*i+j*41;
                int xx=x+ps_rad(a,6),yy=y-ps_rad(a+64,5);
                dx_oval(xx,yy,2,2,0xffca82);
                dx_oval(xx,yy-1,2,1,0x522330);
                dx_line(x+ps_rad(a+22,3),y-ps_rad(a+86,3),
                        x+ps_rad(a+22,9),y-ps_rad(a+86,6),0xec9d63);
            }
            PS_STAMP(0,x,y,
                PS_MARK(OVAL,0,1,4,3,0x542733),PS_MARK(OVAL,0,0,3,2,PS_GOLD),
                PS_MARK(OVAL,0,-1,2,2,0x734035),PS_MARK(BOX,-1,-2,1,1,PS_BONE),
                PS_MARK(BOX,-1,-1,1,2,PS_COAL),PS_MARK(BOX,-7,5,5,1,PS_HOT));
            int a=ps_x(d,u+26+7*j,v+17),b=ps_y(d,u+26+7*j,v+17);
            PS_STAMP(0,a,b,
                PS_MARK(OVAL,0,0,3,2,PS_COAL),PS_MARK(OVAL,0,-1,2,2,0x9d7168),
                PS_MARK(BOX,-1,-2,1,1,PS_GOLD));
        }
        for(int i=0;i<5;i++) {
            int x=ps_x(d,u+5+12*i,v+h-3),y=ps_y(d,u+5+12*i,v+h-3);
            dx_box(x,y-2,1,3,0xd58c5c);
        }
    } else {
        for(int j=0;j<2;j++) {
            int l=u+8+j*(w-16);
            ps_face(d,l-1,v+4,3,h-7,0x301225);
            ps_face(d,l,v+4,1,h-7,PS_HOT);
            for(int i=0;i<3;i++) {
                int x=ps_x(d,l,v+4+7*i),y=ps_y(d,l,v+4+7*i);
                dx_oval(x,y,2,1,0xbc6738);dx_px(x-1,y,PS_GOLD);
            }
        }
        for(int j=0;j<2;j++){
            int l=u+13,mid=v+8+7*j;
            int strength=1+s->v[1]/48;
            ps_face(d,u+8,mid,w-16,1,0xffbb5d);
            ps_face(d,l,mid-2,w-26,6,0x2d1114);
            for(int i=0;i<w-26;i++) {
                int phase=(s->t+17*j+2*i)&63;
                int wave=dx_wave(phase)*strength*(18+(s->hit>>1));
                int x=ps_x(d,l+i,mid),y=ps_y(d,l+i,mid)+wave/15600;
                int flare=dx_wave((phase-i)&63);
                dx_box(x,y-2,1,5,(i&1)?0x7e361e:0xf58430);
                dx_px(x,y-2,(i&1)?0xd37524:PS_GOLD);
                dx_px(x,y-1,flare>96?PS_WHITE:(i&1)?0x8b451d:PS_GOLD);
                dx_px(x,y+2,(i&1)?0x3e161b:0xb75920);
            }
            ps_face(d,l,mid-2,1,5,0xffc86d);
        }
        int a=u+34+dx_wave(s->t/4)/9;
        int x=ps_x(d,a,v+h-2),y=ps_y(d,a,v+h-2);
        dx_glow(x,y,10,6,0xff8200,80+s->hit);
        dx_box(x-2,y,5,1,PS_BONE);
    }
    int a=ps_x(d,u+6,v+2),b=ps_y(d,u+6,v+2);
    for(int i=0;i<h-5;i++){
        dx_wash(a+3+i/2,b+i,3,1,PS_BONE,25);
        dx_wash(a+7+i/2,b+i,1,1,PS_BONE,42);
    }
}
static void ps_felt(void)
{
    const ps_plane *d=&ps_cases[PS_FELT].d;
    if(!dx_clip(111,26))return;
    PS_STAMP(d,0,0,
        PS_MARK(ROUND,3,5,43,10,PS_INK),PS_MARK(ROUND,4,4,41,10,0xa65a48),
        PS_MARK(ROUND,4,3,41,9,0xffc381),PS_MARK(FACE,6,3,36,1,PS_BONE));
    for(int i=0;i<125;i++){
        unsigned n=dx_rand(339+i);
        int u=4+n%41,v=3+(n>>18)%9;
        dx_px(ps_x(d,u,v),ps_y(d,u,v),(n&64)?0xe89763:0xffdf9a);
    }
    for(int i=0;i<2;i++)ps_screw(ps_x(d,7+i*34,7),ps_y(d,7+i*34,7));
}
static void ps_instrument(const Dx *s,int id)
{
    /* Light and switch positions are in screen space. Taller knobs stand
     * above the brass nut, whose footprint sits close to the cast face. */
    static const uint8_t parts[][7]={
        {61,84,9, 41,98, 84,96}, {181,154,11, 157,166, 202,177},
        {40,128,9,45,153,50,168}, {101,137,9,98,157,95,171},
        {163,56,16,135,36,183,93}
    };
    static const uint8_t small[][5]={
        {0,33,81,4,29},{0,83,75,4,6},
        {1,154,144,4,30},{1,210,155,4,235},
        {2,30,148,4,244},{2,58,143,4,12},
        {4,129,49,5,36},{4,123,71,5,31},
        {4,201,55,5,245},{4,196,71,5,26}
    };
    const uint8_t *p=parts[id];
    if(dx_still(s)) {
    ps_casing(s,id);
    if(id==PS_FILTER) {
        ps_walnut(&ps_cases[id].d);
        PS_STAMP(0,0,0,
            PS_MARK(OVAL,194,46,4,3,PS_GOLD),PS_MARK(OVAL,194,45,3,2,PS_INK),
            PS_MARK(BOX,193,40,3,6,0x915444),PS_MARK(BOX,193,40,1,6,PS_BONE),
            PS_MARK(BOX,193,40,3,1,PS_GOLD));
    } else if(id==PS_FELT) ps_felt();
    for(unsigned j=0;j<sizeof small/sizeof small[0];j++){
        const uint8_t *k=small[j];
        if(k[0]==id)ps_dial(s,id,k[1],k[2],k[3],k[4]);
    }
    ps_stomp(p[5],p[6]);
    }
    if(!dx_live(s))return;
    if(id==PS_ROOM || id==PS_ECHO)ps_window(s,id);
    ps_dial(s,id,p[0],p[1],p[2],0);
    ps_led(s,id,p[3],p[4]);
}
static int ps_louver(const Dx *s)
{
    return (dx_wave(s->t/8)+126)/96;
}
/* The cut of the light changes height as it crosses a raised enclosure.
 * Only the reflected edge dances, so a hanging knob reads steadily. */
static void ps_light(const Dx *s)
{
    int drift=ps_louver(s),flash=dx_wave(s->t/8);
    if(dx_clip(0,191)){
        for(int x=14;x<82;x++) {
            int top=53-x/9,bottom=108-x/10;
            int width=(83-x)*5/4;
            for(int j=1;j<7;j++){
                int y=x*3/4+j*16+drift-4;
                if(y<top || y+7>bottom || !dx_clip(y,7)) continue;
                dx_wash(x,y,1,5,0xffc255,width);
                dx_wash(x,y,1,1,PS_BONE,width);
                dx_wash(x,y+6,1,1,PS_HOT,width/2);
            }
        }
        dx_glow(106,74,12,16,0xff8211,21+flash/9);
        for(int i=0;i<21;i++){
            unsigned n=dx_rand(i+594);
            int age=(s->t/4+i*18)&127;
            int x=n%98+dx_wave(age/2+i)/16;
            int y=(n>>8)%105+15-age/4;
            int power=dx_wave(age/4);
            if(power>45)dx_wash(x,y,1,1,PS_WHITE,power+24);
        }
    }
}
static void ps_desk(const Dx *s)
{
    static const ps_plane desk={0,198,0,9},keys={96,7,-14,4};
    dx_grad(0,0,240,240,0x24131d,0x611922);
    for(int i=0;i<82;i++){
        unsigned n=dx_rand(i+69);
        int y=n%220,x=(int)((n>>10)%266)-35;
        if(!dx_clip(y,11))continue;
        dx_line(x,y,x+52,y+6,(i&1)?0x431623:0x32101f);
    }
    dx_glow(25,122,40,33,0xb32a11,57);
    dx_glow(146,205,52,25,0xdc3c12,75);
    for(int y=s->y0;y<s->y1 && y<226;y++)for(int i=0;i<8;i++){
        unsigned n=dx_rand(i+19+8*y);
        int x=n%240;
        dx_wash(x,y,1+(n>>20)%9,1,(n&512)?0x160d20:0xff6021,14+(n>>27));
    }
    /* Pool of angled honey light cast by the sash at the left. */
    dx_glow(-4,88,54,132,0xff730e,160);
    int offset=ps_louver(s);
    for(int j=-2;j<13;j++) {
        if(!dx_clip(j*16+3,85))continue;
        for(int x=0;x<97;x++) {
            int base=x*3/4+j*16+3;
            int y=base+(base<177?offset:1);
            if(!dx_clip(y,8)) continue;
            int a=(96-x)*2;
            dx_wash(x,y,1,7,0xff8b20,a);
            dx_wash(x,y+1,1,1,PS_GOLD,a/2);
            dx_wash(x,y+7,1,1,0xf45418,a);
        }
    }
    if(dx_clip(0,64)){
        dx_quad(0,0,25,0,24,45,0,58,0x7b3030);
        for(int i=0;i<9;i++){
            int y=1+i*7;
            for(int j=0;j<5;j++)
                dx_line(0,y+j,22,y+j-11,j==0?0xc56131:
                        j==1?0xffad40:j==2?PS_BONE:j==3?0xffb346:0x963e25);
        }
        dx_line(22,0,22,45,0x321327);
        /* Dusty octave at the back of the desk. */
        ps_face(&keys,0,-25,157,40,0x110b18);
        ps_face(&keys,0,-2,151,11,0x302132);
        ps_face(&keys,0,2,147,1,0x8c483a);
        for(int i=0;i<15;i++){
            int u=4+i*10;
            ps_face(&keys,u,-19,9,20,0x94685a);
            ps_face(&keys,u,-18,9,17,0xe7ad7c);
            ps_face(&keys,u,-7,9,6,0xffcb8d);
            ps_face(&keys,u,-2,8,1,PS_BONE);
            if(i%7!=2 && i%7!=6) {
                ps_face(&keys,u-3,-24,5,17,PS_INK);
                ps_face(&keys,u-2,-24,3,14,PS_GRAPE);
                ps_face(&keys,u+1,-18,1,10,0x734447);
            }
        }
        for(int i=0;i<112;i++){
            unsigned n=dx_rand(334+i);
            int x=99+n%142;
            dx_wash(x,(n>>12)%10+(x-112)/16,1,1,PS_TEA,74);
        }
    }
    if(dx_clip(183,57)){
        for(int y=198;y<240;y++) {
            dx_box(0,y,240,1,PS_INK);
            for(int x=0;x<166;x+=7) {
                unsigned q=dx_rand(x/7+y/3);
                dx_box(x-(y&7),y,2+q%4,1,(q&4)?0x47202b:0x2a1a29);
            }
        }
        /* Varnish rolled over a worn front edge. */
        for(int x=0;x<240;x++){
            int y=ps_y(&desk,x,0);
            unsigned n=dx_rand(x+26);
            dx_box(x,198,1,y-197,(n&8)?0x6a1b23:0x621923);
            dx_box(x,y+1,1,13,0x321122);
            dx_box(x,y,1,2,0x9c3526);
            dx_px(x,y,(n&32)?0xec6f41:0xffad61);
            if(!(n&7)) {
                dx_box(x,y-1,1,2,PS_GOLD);
                dx_box(x,y+1,1,1+(n>>8)%5,0xc25424);
            }
        }
        for(int i=0;i<160;i++){
            unsigned n=dx_rand(i+11);
            int x=n%232,y=ps_y(&desk,x,0)-1-(n>>11)%14;
            dx_wash(x,y,1+(n>>17)%6,1,(n&256)?0xff8b32:PS_COAL,70+(n>>26));
        }
        dx_glow(129,214,15,7,0xffa22e,90);
    }
}
/* Leads lie under the castings. The right-angle plugs sit on top and
 * turn the cable through a quarter turn at the side of the housing. */
static void ps_lead(const int16_t *p,int n)
{
    static const int8_t pen[][2]={{2,3},{1,3},{3,2},{-2,0},{0,-2},{2,0},
        {0,2},{1,1},{-1,-1},{1,-1},{-1,1},{0,0},{-1,0},{0,-1}};
    for(unsigned i=0;i<sizeof pen/sizeof pen[0];i++) {
        uint32_t c=i<3?0x1f0c1b:i<11?0x100d18:i==11?0x211828:i==12?0x7d4850:0x514050;
        ps_trace(p,n,pen[i][0],pen[i][1],c);
    }
}
#define PS_LEAD(...) do { static const int16_t p[]={__VA_ARGS__}; \
    ps_lead(p,(sizeof p/sizeof p[0]-2)/4); } while(0)
static void ps_wires(void)
{
    if(dx_clip(12,88)) {
        PS_LEAD(71,46, 72,28,94,37, 121,50,134,43);
        PS_LEAD(98,70, 73,21,124,30);
        PS_LEAD(148,28, 149,16,161,18, 178,18,186,38);
    }
    if(dx_clip(84,92)) {
        PS_LEAD(10,94, 11,140,-7,151);
        PS_LEAD(17,156, -7,157,-12,183);
        PS_LEAD(71,139, 60,102,89,119);
        PS_LEAD(69,132, 65,122,52,122);
        PS_LEAD(141,144, 138,115,115,107, 104,102,99,116);
        PS_LEAD(129,135, 132,110,162,119);
        PS_LEAD(213,120, 217,100,250,124);
        PS_LEAD(220,157, 241,158,254,166);
    }
    if(dx_clip(146,94))
        PS_LEAD(132,152, 133,194,99,195, 78,196,62,196,
                30,196,39,246);
}
#undef PS_LEAD
static void ps_jack(int x,int y,int vx,int vy,int slope)
{
    if(!dx_clip(y-15,31))return;
    static const uint32_t metal[]={PS_INK,0xf59a53,PS_WHITE,0xdb945e,0x985043,0x432136,PS_INK};
    for(int i=0;i<12;i++) {
        int r=i==0||i==2?4:i>=9?2:3;
        int a=x+i*vx+(vy?slope*i/8:0),b=y+i*vy+(vx?slope*i/8:0);
        for(int j=-r;j<=r;j++) {
            uint32_t c=j==-r||j==r?PS_INK:metal[j+3];
            if(i==1||i==3||i==8||i==10)c=dx_mix(c,PS_INK,154);
            if(i==9)c=PS_COAL;
            dx_px(a+(vy?j:0),b+(vx?j:0),c);
        }
    }
}
static void ps_jacks(void)
{
    static const int16_t plugs[][5]={
        {148,28,0,-1,4},{71,46,0,-1,3},{98,72,0,-1,-2},
        {93,72,1,0,-1},{11,94,0,1,-1},{19,94,-1,0,1},
        {20,155,-1,0,2},{63,140,1,0,-2},{72,138,0,-1,-2},
        {132,153,0,1,-2},{122,152,1,0,2},{139,144,0,-1,1},
        {146,145,-1,0,-2},{213,119,0,-1,3},{225,157,1,0,2}
    };
    for(unsigned i=0;i<sizeof plugs/sizeof plugs[0];i++){
        const int16_t *p=plugs[i];ps_jack(p[0],p[1],p[2],p[3],p[4]);
    }
}
/* The pothos catches the last stripe through the slats. The stems are
 * pinned to the planter. Only the long tips move in the slight draught. */
static void ps_leaf(int x,int y,int w,int h,int lean,int dark)
{
    static const uint8_t curve[16]={7,13,15,16,16,16,15,14,13,11,9,7,6,4,2,1};
    for(int i=0;i<h;i++){
        int c=x+i*lean/h,r=(curve[16*i/h]*w+8)/16;
        int vein=i%(h/3);
        unsigned n=dx_rand(i+y+15*w);
        dx_box(c-r,y+i,2*r+1,1,dark?0x353923:0x747023);
        dx_box(c-r,y+i,r,1,dark?0x62622a:0x9f851b);
        if(i<h/6)dx_box(c-1,y+i,2,1,0x48331c);
        else dx_px(c,y+i,dark?0xbb8730:0xf4c243);
        if(r>2){
            int a=r*vein/(h/3);
            dx_box(c-a-1,y+i,1+(n&1),1,dark?0x918236:0xd4aa27);
            dx_box(c+a,y+i,2,1,dark?0x5b5a27:0x998328);
            if(n&8)dx_px(c+1+(n>>6)%(r-1),y+i,0xc69136);
        }
        dx_box(c-r,y+i,1+(n&1),1,dark?0xd9a138:PS_GOLD);
        dx_px(c+r,y+i,dark?0x74712b:0xffbd3e);
    }
}
static void ps_vine(const Dx *s)
{
    if(!dx_clip(0,67))return;
    int sway=dx_wave(s->t/8)/86;
    if(dx_still(s)){
    dx_oval(64,23,32,14,0x180e18);
    dx_oval(62,20,24,14,0x6d2e24);
    for(int i=0;i<47;i++){
        int x=39+i,y=31-(i-23)*(i-23)/56;
        uint32_t c=dx_mix(i<7?0xb34219:0x913a25,PS_COAL,i*5);
        dx_box(x,0,1,y+1,c);dx_box(x,y,1,3,dx_mix(c,PS_INK,88));
        if(!(i%9))dx_box(x,0,1,y,dx_mix(c,0x7e4434,94));
    }
    dx_glow(44,21,12,24,0xff6c0e,145);
    for(int i=0;i<147;i++){
        unsigned n=dx_rand(i+792);
        int x=40+n%45,y=(n>>10)%25;
        dx_wash(x,y,1,1+(n>>16)%3,n&256?0xffaf51:PS_INK,54);
    }
    static const int16_t runners[]={41,-3,42,28,37,39,35,54,23,58};
    ps_trace(runners,2,1,1,0x512515);ps_trace(runners,2,0,0,0xd79c28);
    dx_line(37,25,52,8,0xf9aa30);dx_line(41,13,31,21,0xb98730);
    ps_leaf(14,-5,5,17,1,0);ps_leaf(34,-6,8,21,-8,0);
    ps_leaf(67,-9,7,16,8,1);
    }
    if(!dx_live(s))return;
    ps_leaf(56,4,11,24,6+sway,1);
    ps_leaf(34,18,5,13,-5+sway,0);ps_leaf(40,31,5,12,5+sway,1);
    ps_leaf(32,37,5,10,-7+sway,0);
    dx_line(24,56,23+sway,61,0xfcc448);dx_line(32,50,34+sway,59,0xc6a327);
}
static void ps_phones(void)
{
    if(!dx_clip(4,122))return;
    static const int16_t band[]={215,37,212,5,247,7};
    for(int i=8;i>=0;i--) {
        ps_trace(band,1,i,i,PS_INK);
        ps_trace(band,1,i,i+1,i==0?0xac5a42:i==1?PS_GRAPE:PS_INK);
    }
    PS_STAMP(0,0,0,
        PS_MARK(BOX,213,19,6,16,PS_INK),PS_MARK(BOX,214,20,1,11,PS_GOLD),
        PS_MARK(BOX,215,20,4,3,0x97604c),PS_MARK(BOX,216,21,2,1,PS_BONE),
        PS_MARK(BOX,215,23,2,9,0x643441),PS_MARK(BOX,215,29,3,2,PS_HOT),
        PS_MARK(OVAL,237,41,19,23,PS_INK));
    for(int i=0;i<6;i++){
        static const uint32_t cups[]={0x412234,0x251423,0xa95d42,0x714134,0x3e2733,0x241625};
        dx_tilt(236-2*i,40+i,15-i,21-i,-5,cups[i]);
    }
    dx_tilt(227,44,8,14,-3,0x392331);
    dx_tilt(222,44,4,10,-2,0x412637);
    PS_STAMP(0,0,0,
        PS_MARK(LINE,220,31,224,30,PS_GOLD),PS_MARK(LINE,228,33,231,38,0xf39057),
        PS_MARK(LINE,233,40,235,50,0x9a5647));
    dx_glow(226,33,9,12,0xffaf65,65);
    for(int i=0;i<18;i++){
        int y=23+i*2,x=238-(i-9)*(i-9)/11;
        dx_line(x,y,x+4,y-2,i<6?0xba6146:0x54303a);
    }
    /* The broad rubber coil relaxes into the desk shadow. */
    for(int i=0;i<15;i++){
        int x=226+i*2-i*i/11,y=62+i*4;
        dx_tilt(x,y,6,4,-2,0x0d0b17);
        dx_tilt(x,y-1,6,3,-2,0x382332);
        dx_tilt(x+1,y,5,2,-2,PS_INK);
        dx_box(x-4,y-2,3,1,i%4==0?0xd8885b:0x935047);
        dx_px(x-2,y-3,0xffbf6e);
    }
}
/* A coffee in a diner mug. A pinprick of window on the dark surface. */
static void ps_mug(void)
{
    PS_STAMP(0,0,0,
        PS_MARK(OVAL,75,233,25,20,0x190e19),PS_MARK(RING,49,236,9,13,0xe5844b),
        PS_MARK(RING,49,236,8,12,PS_BONE),PS_MARK(RING,49,236,7,11,0xffb56c),
        PS_MARK(RING,49,237,6,11,0xba663a),PS_MARK(RING,49,236,5,10,0x844030),
        PS_MARK(RING,49,235,4,9,PS_TEA));
    static const uint32_t clay[]={0xffbd76,0xec9c5e,0xd87745,0xc7633c,0x995034,
        0xa45538,0xa15f41,0x844232,0x63303a,0x482334};
    for(int i=0;i<38;i++){
        int t=(i-19)*(i-19)/54;
        dx_box(52+i,217,1,24,clay[i/4]);
        dx_box(52+i,234-t,1,2,dx_mix(clay[i/4],0x6b1825,144));
    }
    PS_STAMP(0,0,0,
        PS_MARK(OVAL,71,218,19,15,0x6e2f29),PS_MARK(OVAL,71,217,19,14,0xf7843f),
        PS_MARK(OVAL,71,216,18,14,PS_BONE),PS_MARK(OVAL,71,216,17,13,0x8d462d),
        PS_MARK(OVAL,72,217,16,12,0xab6241),PS_MARK(OVAL,69,217,13,12,0x8f462d),
        PS_MARK(OVAL,65,216,10,10,0x68302a),PS_MARK(OVAL,71,220,15,9,0x5b271d),
        PS_MARK(OVAL,71,222,14,7,PS_INK),PS_MARK(OVAL,72,223,11,5,0x201222));
    for(int i=0;i<33;i++){
        int a=-57+i*3;
        int x=71+ps_rad(a,14),y=221-ps_rad(a+64,9);
        unsigned n=dx_rand(i+121);
        dx_px(x,y,n&8?0xe99341:0xb46828);
        if((n&7)==0)dx_oval(x,y+1,1,1,0x351315);
    }
    PS_STAMP(0,0,0,
        PS_MARK(BOX,56,207,1,5,PS_WHITE),PS_MARK(BOX,59,205,4,1,PS_WHITE),
        PS_MARK(BOX,56,220,1,3,PS_HOT),PS_MARK(BOX,59,222,2,1,0xe37d44),
        PS_MARK(BOX,63,228,5,1,PS_BONE),PS_MARK(BOX,73,230,4,1,0xd9774b));
    for(int i=0;i<45;i++){
        unsigned n=dx_rand(i+89);
        dx_wash(53+n%37,232+(n>>11)%9,1,1,PS_COAL,72);
    }
}
static void ps_foreground(void)
{
    if(!dx_clip(184,56))return;
    static const ps_plane paper={191,200,18,-14};
    /* Ragged notebook corner with a partial coffee ring. */
    PS_STAMP(&paper,0,0,
        PS_MARK(FACE,0,0,56,56,0xdb9667),PS_MARK(FACE,2,1,54,54,0xf1b980),
        PS_MARK(FACE,8,1,1,55,0xd68f67));
    for(int i=0;i<7;i++) {
        ps_face(&paper,7,7+7*i,45,1,0xc68f70);
        dx_oval(ps_x(&paper,3,i*6+3),ps_y(&paper,3,i*6+3),1,1,0x512532);
    }
    DX_PAINT(0,207,
        DX_RING(235,5,17,13,0xb87546),DX_RING(234,5,16,12,0xd6965a),
        DX_QUAD(197,29,235,2,249,0,241,49,0xf5c284),DX_LINE(202,31,238,6,0xc68f70));
    /* Amber tortoiseshell plectrum. */
    dx_oval(138,210,8,3,0x31111d);
    dx_poly((int[]){130,203,134,201,142,203,143,206,133,213,130,211},6,0x270f22);
    dx_poly((int[]){130,203,134,201,141,203,142,205,133,211,130,210},6,0x9b2526);
    dx_line(130,203,134,201,PS_HOT);dx_line(131,209,132,211,0xf9682d);
    for(int i=0;i<18;i++){
        unsigned n=dx_rand(i+56);
        dx_box(131+n%6,203+(n>>10)%5,2,1,n&128?0x5e1725:0xe54d1c);
    }
    ps_mug();
}
static void ps_pass(const Dx *s)
{
    if(dx_still(s)){ps_desk(s);ps_phones();ps_wires();}
    if(dx_clip(17,109))ps_instrument(s,PS_FILTER);
    if(dx_clip(40,89))ps_instrument(s,PS_ECHO);
    if(dx_clip(112,85))ps_instrument(s,PS_DRIVE);
    if(dx_clip(105,92))ps_instrument(s,PS_FELT);
    if(dx_clip(103,98))ps_instrument(s,PS_ROOM);
    if(dx_still(s)){
        ps_jacks();
        DX_PAINT(0,0,
            DX_GLOW(16,95,25,64,0xffae25,51),DX_GLOW(106,74,17,32,0xff8211,31),
            DX_GLOW(22,140,28,47,0xff9e11,54),DX_GLOW(58,10,25,37,0xffd429,31),
            DX_GLOW(6,25,20,46,0xffdd43,72),DX_GLOW(152,136,13,31,0xffb240,21));
        ps_foreground();
    }
    ps_vine(s);
    if(dx_live(s))ps_light(s);
}
static void dx_porter(const Dx *s)
{
    if(s->pass!=DX_ALL){ ps_pass(s);return; }
    Dx layer=*s;
    layer.pass=DX_PLATE;ps_pass(&layer);
    layer.pass=DX_ACTION;ps_pass(&layer);
}
#undef PS_STAMP
#undef PS_MARK
