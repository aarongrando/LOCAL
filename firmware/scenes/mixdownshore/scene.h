/* SPDX-License-Identifier: GPL-3.0-only */
/* Downshore, GLO. Watching the beach from the foot of the sleeping bag.
 * Cast distance, the flock's flight level, the sun and the smoke hold
 * their positions. The four envelopes animate details in those poses. */
#if defined(__GNUC__) || defined(__clang__)
#define MD_DRAW static __attribute__((noinline)) void
#else
#define MD_DRAW static void
#endif
enum {
    MD_INK=0x111123, MD_PLUM=0x271d38, MD_STEEL=0x425779, MD_FOG=0xadb0bf,
    MD_PEARL=0xffefd0, MD_GOLD=0xffc568, MD_TANGERINE=0xff8541,
    MD_BLUE=0x263655, MD_SKY=0xeed5cb, MD_RUST=0x8c4143, MD_TEAL=0x1a3548
};

#define MD_PEN DX_LINE
#define MD_DAB DX_BOX
#define MD_SPOT DX_OVAL
#define MD_MARKS DX_PAINT

static int md_level(const Dx *s,int lane)
{
    return s->mute&(1<<lane)?0:s->meter[lane];
}
static int md_wave(int n)
{
    int a=n&1023,i=a/16;
    return (dx_wave(i)*(16-a%16)+dx_wave(i+1)*(a%16))/16;
}

/* Dark bellies and coral edges of long clouds. Dabs gather on a
 * sloping front with a slow inland drift. */
MD_DRAW md_sky(const Dx *s)
{
    int v=s->v[2],m=md_level(s,2),dim=s->mute&4;
    int sy=95-v*60/127;
    dx_grad(0,0,240,73,0x3b476f,0xb5758d);
    dx_grad(0,73,240,23,0xb5758d,0xe39486);
    dx_glow(148,82,101,62,0xff875c,dim?40:141);
    static const uint8_t banks[][4]={
        {72,5,68,8},{138,17,68,8},{30,36,83,6},{153,46,81,6},
        {83,60,55,4},{0,66,73,5},{149,75,86,4},{50,85,88,3},
        {197,15,49,5},{196,66,36,3}
    };
    for(int i=0;i<10;i++) {
        int x=banks[i][0]+md_wave(s->t/4+71*i)/16;
        int y=banks[i][1],w=banks[i][2],h=banks[i][3];
        if(!dx_clip(y-2*h-13,4*h+27)) continue;
        uint32_t base=dx_mix(0x434165,0xab697e,y*2);
        for(int j=0;j<35;j++) {
            uint32_t k=dx_rand(97+i*50+j);
            int d=(int)(k%(2*w))-w;
            int a=x+d,b=y-d/9+(int)((k>>9)%(2*h))-h;
            int width=2+((k>>17)%19);
            uint32_t c=dx_mix(base,0x727a9a,(k>>11)%90);
            int hh=1+(k>>24)%h;
            dx_oval(a,b,width,hh,c);
            if(j%3==2) {
                uint32_t warm=dx_mix(c,0xff936c,y+41);
                dx_box(a-width/2,b+hh,width,1,warm);
                dx_box(a+width/2,b+hh-1,3,1,warm);
                dx_px(a+width/2+4,b+hh-1,warm);
            }
        }
    }
    /* Broken silver edges face the morning light. */
    for(int i=0;i<130;i++) {
        uint32_t k=dx_rand(i+817);
        int x=65+k%135,y=15+(k>>8)%74;
        int w=1+(k>>16)%14;
        dx_line(x,y,x+w,y-w/8,dx_mix(0x7b6990,0xff9c78,y+(k>>11)%81));
    }
    /* Long ragged strips of pink light on the lower cloud deck. */
    for(int i=0;i<109;i++) {
        uint32_t k=dx_rand(3524+i);
        int x=89+k%101;
        int y=48+(int)((k>>8)%6)*7-(x-90)/8+(int)((k>>6)%5);
        int w=1+(k>>17)%8;
        dx_box(x,y,w,1,i%3?0xd9797f:0xf99470);
        if(i%4==3) dx_box(x+w,y-1,2,1,0xffad7d);
    }
    /* The disk stays on its setting. Signal opens the brilliant aureole
     * and lights the bank of spray almost out to the viewer. */
    int power=dim?27:149+m/2;
    dx_glow(149,sy,41+m/4,29+m/7,0xff7950,power);
    dx_glow(149,sy,16+m/5,15+m/6,0xffb135,dim?35:120+m);
    dx_glow(149,sy,28,22,dim?0x635983:0xffbd50,dim?31+v:74+v);
    dx_disc(149,sy,9,dim?0xa78497:0xffab56);
    dx_disc(149,sy,8,dim?0xc29ca0:0xffdf79);
    dx_disc(149,sy-1,7,dim?0xd3acaa:dx_mix(0xffdf7a,0xfffcca,55+v+m/2));
    for(int j=0;j<3;j++) {
        int x=125+dx_wave(j*17+24)/12+md_wave(s->t/4+49*j)/25;
        int y=sy+2+j*3;
        dx_wash(x,y,32+j*4,1,0xd65d6b,dim?155:102);
        dx_box(x+11,y,5+j*2,1,dim?0xa8778e:0xffb357);
    }
    if(dim) {
        dx_wash(117,sy-3,65,6,0x645b84,162);
        dx_wash(109,sy,69,3,0x815c75,128);
    }
    dx_wash(0,89,240,7,0x78789d,68);
    dx_wash(0,93,240,3,0x9e93b8,73);
}

/* Each bank of surf grows, crests and falls along its length. Its white
 * edge is broken up into packets of salt spray by the wind. */
MD_DRAW md_breaker(int y,int bank,int t)
{
    if(!dx_clip(y-18,30)) return;
    for(int x=0;x<240;x+=2) {
        uint32_t k=dx_rand(x/2+137*bank);
        int u=t/8+bank*21;
        int c=dx_wave(x/2+u)+dx_wave(x*2-u)/4;
        int b=y+dx_wave(x/3-u)/81+dx_wave(t/4+bank*17)/55;
        int w=1+dx_clamp((c+56)*(bank+2)/116,0,7);
        int h=(int)(k%3)+w;
        dx_box(x,b-h,2,h+1,0x273859);
        dx_box(x,b-h,2,1+h/2,0x31536b);
        dx_box(x,b-1,2,2,0x4b6781);
        if(c>0 || (k&3)==2) {
            int f=h/3+(k>>8)%3;
            dx_box(x,b-h-1,2,f+1,0x768ca3);
            dx_box(x,b-h-1,2,f/2+1,k&64?0xc2bfca:0x95a9c3);
            if(k&32) dx_box(x,b-h-2,1+(k&1),1,MD_SKY);
            if(c>64 && k&4) dx_px(x+1,b-h-2-(k>>5)%3,MD_PEARL);
        }
        if(k&8) dx_box(x,b+1,3+(k%6),1,0x7593a6);
    }
}

MD_DRAW md_beach(const Dx *s)
{
    int t=s->t, m=md_level(s,2);
    dx_grad(0,96,240,42,0x485072,0x293c5d);
    dx_grad(0,138,240,102,0x9b6d72,0x323350);
    dx_box(0,96,240,1,0x5c5875);
    if(dx_clip(95,48)) {
        for(int i=0;i<278;i++) {
            uint32_t k=dx_rand(235+i);
            int y=97+(k>>15)%41;
            int x=(int)(k%251)-9+dx_wave(t/4+i*7)/45;
            dx_box(x,y,2+(k>>8)%15,1,i&1?0x314160:0x596788);
        }
        md_breaker(109,0,t);
        md_breaker(120,1,t);
        md_breaker(131,2,t);
        for(int x=0;x<240;x+=2) {
            uint32_t k=dx_rand(129+x);
            int u=139-x/20+dx_wave(x/2+t/8)/67+dx_wave(t/8)/55;
            dx_box(x,u,2,143-u,0x82677e);
            dx_box(x,u-3,2,3,0x576080);
            dx_box(x,u-1,2,1,k%3?0xcaabb0:MD_FOG);
            if(k&8) dx_box(x,u-3,2,1,0x9998b5);
        }
    }
    if(dx_clip(129,111)) {
        for(int i=0;i<360;i++) {
            uint32_t k=dx_rand(1840+i);
            int y=137+(k>>8)%68,x=(int)(k%258)-14;
            int w=2+(k>>15)%16;
            if(!dx_clip(y-2,4)) continue;
            dx_line(x,y,x+w,y-w/11,dx_mix(0x363755,0xc68673,(k>>16)%203));
            dx_px(x+3,y-1,k%4?0x595574:0xe79e7d);
        }
        for(int i=0;i<80;i++) {
            uint32_t k=dx_rand(1510+i);
            int x=k%241,y=145+(k>>9)%56;
            int w=1+(k>>16)%3;
            dx_box(x-w*2,y+1,w*3,1,MD_PLUM);
            dx_oval(x,y,w,1,i%3?MD_BLUE:0x9f7b76);
            dx_box(x,y-1,w,1,i%3?0xae8078:MD_SKY);
        }
    }
    if(!(s->mute&4) && dx_clip(90,103)) {
        int length=27+m*50/127;
        dx_glow(149,131,19+m/5,34,0xff7248,79+m);
        dx_glow(150,153,52,37,0xff7e3a,40+m/3);
        for(int i=0;i<52;i++) {
            uint32_t k=dx_rand(i+1931);
            int y=137+(k>>6)%30,x=117+k%57;
            int w=3+(k>>16)%11;
            dx_wash(x,y,w,1,0xffb65e,54+m/3);
        }
        for(int i=0;i<2*length;i++) {
            uint32_t k=dx_rand(1202+i);
            int d=i/2,y=97+d;
            int w=5+d/5+m/19;
            int x=149+(int)(k%(w*2))-w+dx_wave(t/2+i*9)/31;
            uint32_t c=i%3?0xfc8f59:0xffbf5b;
            dx_box(x-5,y,2+(k>>11)%15,1,c);
            if(i%3==1) dx_box(x-3,y,1+(k>>16)%6,1,MD_PEARL);
        }
    }
}

/* Rod and fly line share the tip. A fader sets the reach of the cast,
 * independently of the changing flex, reel and backswing of the man. */
static void md_cast(const Dx *s,int hx,int hy,int pull,int reach)
{
    int v=s->v[0],m=md_level(s,0),quiet=s->mute&1;
    int fx=56+v*67/127,fy=125-v*19/127;
    int tx=dx_clamp(hx+10+v*6/127+reach/15-pull/3,31,64);
    int ty=dx_clamp(hy-22-v*17/127-m/46+reach/12,43,84);
    int cx=(hx+tx)/2-4-reach/17+pull/15,cy=(hy+ty)/2-6-reach/19;
    for(int wire=0;wire<2;wire++) {
        int x0=wire?tx:hx,y0=wire?ty:hy,x2=wire?fx:tx,y2=wire?fy:ty;
        int x1=wire?tx+(fx-tx)*2/3+m/24:cx;
        int y1=wire?(quiet?(ty+fy)/2+13:ty+(fy-ty)/4-m/9-pull/8):cy;
        /* The rod itself stays within rows 42 to 99. */
        if(!wire && !dx_clip(42,58)) continue;
        int lastx=x0,lasty=y0;
        for(int j=1;j<=16;j++) {
            int h=16-j;
            int x=(h*h*x0+j*2*h*x1+j*j*x2+128)/256;
            int y=(h*h*y0+j*2*h*y1+j*j*y2+128)/256;
            if(wire) {
                uint32_t color=quiet?0x76668b:dx_mix(0xe6a07e,0xffecd1,m+j*4);
                if(!quiet && j==(s->t/4&15)) color=MD_PEARL;
                dx_line(lastx,lasty,x,y,color);
            } else {
                if(j<11) dx_line(lastx-1,lasty,x-1,y,0x3f2c41);
                dx_line(lastx,lasty,x,y,MD_INK);
                if(j<8) dx_line(lastx+1,lasty,x+1,y,0x784951);
                if(j%3==1) {
                    dx_box(x-1,y,3,1,MD_PLUM);
                    dx_px(x+1,y-1,quiet?MD_STEEL:MD_GOLD);
                }
            }
            lastx=x;lasty=y;
        }
    }
    /* The little stem of the float stays put even in the backswing. */
    int f=m?(s->t&63)/9:1;
    dx_glow(fx,fy,15,8,quiet?MD_INK:0xff9363,14+v+m*7/8);
    dx_ring(fx,fy+2,3+f,1+f/4,quiet?MD_STEEL:0xb1adc0);
    dx_oval(fx,fy+1,3,1,MD_INK);
    dx_box(fx-1,fy-4,3,5,quiet?MD_STEEL:0xe44930);
    dx_box(fx-1,fy-2,3,1,quiet?MD_FOG:MD_PEARL);
    dx_px(fx,fy-5,quiet?MD_BLUE:MD_GOLD);
}

/* Waders, hood, a leather creel pulled across the back, two gloved
 * hands and the small brass spool just below the cork handle. */
MD_DRAW md_fisher(const Dx *s)
{
    if(!dx_clip(16,129)) return;
    int v=s->v[0],m=md_level(s,0),quiet=s->mute&1;
    int swing=md_wave(4*s->t-224)*m/127;
    int reach=dx_clamp(swing,0,127),pull=dx_clamp(-swing,0,127);
    int x=31+(reach-pull)/30;
    int y=86+reach/65-m/72;
    int hx=42+v/31+reach/19-pull/21,hy=95-v/13-m/17-pull/34+reach/26;
    int ex=40+reach/25-pull/26,ey=98-m/21-v/30;
    md_cast(s,hx,hy,pull,reach);
    if(!dx_clip(73,70)) return;
    /* Reflections break across the shallows. */
    if(dx_clip(104,34)) for(int j=0;j<2;j++) {
        int boot=25+j*14, hip=28+j*8;
        for(int k=0;k<6;k++) {
            int u=boot-k+dx_wave(s->t/4+k*9)/56;
            dx_wash(u-3,132+k,6+k,1,MD_INK,162-k*21);
        }
        dx_quad(hip-5,104,hip+5,104,boot+4,128,boot-3,128,MD_INK);
        dx_quad(hip-4,108,hip+4,108,boot+3,120,boot-3,120,0x393447);
        dx_line(hip+4,107,boot+3,119,quiet?MD_STEEL:0xb26956);
        dx_line(hip+3,110,boot,116,0x66505d);
        MD_MARKS(boot-4,0,
            MD_PEN(1,117,6,119,MD_BLUE), DX_QUAD(0,118,8,118,7,131,1,131,MD_INK),
            MD_DAB(2,120,2,8,MD_BLUE), MD_DAB(7,119,1,9,0x6e586a),
            MD_DAB(2,124,4,1,0x33344e), MD_DAB(1,129,9,3,MD_INK),
            MD_DAB(1,118,7,1,MD_STEEL));
        for(int k=0;k<8;k++) {
            int u=dx_wave(k*21+s->t/4)/14;
            dx_box(boot+u,131+k%3,2+k%3,1,k&1?0x8ca2b4:MD_SKY);
        }
    }
    if(!dx_clip(73,40)) return;
    /* Lean into the line from the planted boots. */
    dx_quad(x-7,y+3,x+7,y+2,42,108,23,110,MD_INK);
    dx_quad(x-6,y+4,x+6,y+3,40,106,24,108,MD_TEAL);
    dx_quad(x-5,y+5,x+1,y+4,32,105,25,106,0x29475b);
    dx_line(x+6,y+4,40,105,0x697176);
    MD_MARKS(0,0,
        MD_PEN(25,108,40,106,0x544350), MD_PEN(30,104,38,100,0x122538),
        MD_PEN(30,102,35,100,0x466073));
    MD_MARKS(x-11,y+4,
        MD_PEN(5,0,0,9,MD_INK), DX_QUAD(5,0,2,1,1,11,6,8,0x253349),
        MD_PEN(2,2,1,9,MD_INK));
    /* Side-lit cheek, wool hat with a rolled band and a raised hood. */
    dx_oval(x+1,y-3,5,6,MD_INK);
    dx_box(x+3,y-5,4,6,quiet?MD_STEEL:0xb35f47);
    dx_px(x+7,y-3,MD_GOLD);
    dx_oval(x+1,y-6,5,5,quiet?MD_BLUE:0xa3542d);
    dx_oval(x+2,y-7,4,3,quiet?MD_STEEL:0xe99638);
    for(int j=-2;j<5;j+=2) dx_line(x+j,y-9,x+j-1,y-5,quiet?MD_PLUM:0xb3652a);
    dx_box(x-5,y-6,12,3,quiet?MD_BLUE:0x894227);
    dx_box(x-3,y-6,10,1,quiet?MD_STEEL:0xf8a33d);
    dx_box(x+3,y-9,3,1,quiet?MD_FOG:MD_GOLD);
    MD_MARKS(x-5,y-1,
        MD_SPOT(5,3,8,5,0x132235), MD_SPOT(5,2,7,3,0x284258),
        MD_PEN(0,1,9,0,MD_STEEL), MD_PEN(0,3,3,5,0x496179));
    /* Satchel. */
    dx_line(x+5,y+3,25,103,0x935937);
    dx_line(x+6,y+3,26,103,0xc28446);
    dx_line(x+7,y+3,27,103,MD_INK);
    MD_MARKS(0,0,
        MD_DAB(20,101,11,10,MD_INK), MD_DAB(21,102,9,8,0x694539),
        MD_DAB(21,102,8,4,0x946249), MD_DAB(21,102,8,1,0xbb7f51),
        MD_PEN(22,106,29,105,MD_PLUM), MD_DAB(25,105,2,4,0x4a3140),
        MD_DAB(25,106,1,1,MD_GOLD));
    /* Sleeve and reel rise in the backswing. */
    dx_quad(x+5,y+3,x+9,y+2,ex+3,ey,ex-2,ey+3,MD_INK);
    dx_quad(x+6,y+3,x+9,y+3,ex+2,ey-1,ex-2,ey+1,0x28435a);
    dx_quad(ex-3,ey,ex+2,ey+2,hx+3,hy,hx-2,hy-1,0x112137);
    dx_quad(ex-2,ey-1,ex+1,ey,hx+2,hy,hx-2,hy,0x34536a);
    dx_line(hx+2,hy,ex+2,ey,quiet?MD_STEEL:0xffb765);
    dx_line(ex-1,ey-4,ex+2,ey-2,MD_TEAL);
    dx_line(hx-2,hy-1,hx-4,hy+8,0x201d31);
    dx_box(hx-2,hy-1,5,4,MD_PLUM);
    dx_box(hx-1,hy-1,4,2,quiet?MD_STEEL:0xba6543);
    dx_disc(hx+1,hy+4,3,MD_INK);
    dx_ring(hx+1,hy+4,2,2,quiet?MD_STEEL:0xb5763f);
    dx_px(hx+2,hy+3,quiet?MD_FOG:MD_GOLD);
    dx_box(hx-4,hy+5,4,3,0x30263b);
}

/* The flock follows a tilted oval. A positive depth means a bird is
 * on the near arc, moving right. The radial and tangent vectors also
 * turn the wings, bill and tail through the ends of the oval. */
typedef struct {
    int16_t x,y;
    int8_t radial,depth,span,stroke,tip,z;
} MdGull;
static int md_round(int d)
{
    return (d+(d<0?-64:64))/128;
}
static int md_project(int k,int n)
{
    return md_round(k*n);
}
static MdGull md_flight(const Dx *s,int i,int m)
{
    static const uint16_t phase[]={35,250,561,776};
    static const uint8_t radius[]={40,33,35,38};
    static const int8_t climb[]={-1,-3,3,1};
    int t=s->t;
    /* Six laps in sixteen bars. Let the birds gain on one another a
     * little without breaking formation when the 4096-tick clock wraps. */
    int a=3*t/2+phase[i]+md_project(19,md_wave(t/2+263*i));
    int radial=md_wave(a),depth=md_wave(a+256);
    int drift=md_wave(t+193*i);
    int x=96+md_round(radius[i]*radial+4*drift);
    /* Thirds keep all 128 altitude settings distinct even in a glide. */
    int y=79+climb[i]-(s->v[1]+i%3)/3
        +md_round(17*depth-4*radial+3*md_wave(3*t+i*237));
    int z=depth,r=14+md_project(3,depth);
    /* Fly through the tent opening to join the circle. Carry the
     * velocity of that approach into the heading and the wingbeat. */
    int leg=s->animal[i],away=leg>0?128-leg:leg<0?-leg-1:0;
    if(away) {
        int side=leg>0?-1:1;
        x+=side*(away*away*215/16129);
        y-=away*(100+away)/512;
        r-=away/30;
        int vx=depth+away*5,vy=radial+side*away;
        int length=dx_root(vx*vx+vy*vy)+1;
        depth=vx*127/length;
        radial=vy*127/length;
    }
    /* Short bursts of two wingbeats per beat and long coasts. The
     * primaries trail the wrist by an eighth of a stroke. */
    int beat=32*t+289*i;
    int power=dx_clamp(md_wave(4*t+211*i)+25+m/3+away,0,110);
    int stroke=md_project(power,md_wave(beat));
    int tip=md_project(power,md_wave(beat-128));
    return (MdGull){x,y,radial,depth,r,stroke,tip,z};
}

/* Sweep the wrists forwards and the tips back. The inside wing drops
 * as the bird banks. The short dark fingers are the outer primaries. */
static void md_wing(const MdGull *g,int side,int dim,int m)
{
    int r=g->span,u=g->radial,d=g->depth,x=g->x,y=g->y;
    int roll=side*(d*2/3-12-u*u/360);
    int spread=r-md_project(r,g->tip*g->tip/416);
    int a=x+md_project(r/2,side*u-d/6);
    int b=y+md_project(r/2,roll-54-g->stroke*3/5);
    int c=x+md_project(spread,side*u-d*2/3);
    int e=y+md_project(spread,roll+u/5-g->tip*3/4);
    int h=2+r/10;
    int tx=-md_project(h,d),ty=1+md_project(h,u/3);
    uint32_t top=dim?0x79738a:dx_mix(side>0?0xc8b7b4:0x9996ac,0xffefd2,m+24);
    uint32_t under=dim?MD_BLUE:dx_mix(0x474365,0x9794ae,m);
    uint32_t rim=dim?0x92879a:dx_mix(0xffdbc2,0xffffdc,m+46);
    dx_poly((int[]){x,y-1,a,b-1,c,e,a+tx,b+ty+h,x,y+2},5,under);
    dx_quad(x,y-1,a,b-1,c,e,a+tx,b+ty,top);
    dx_line(x,y-1,a,b-1,rim);
    dx_line(a,b-1,c,e,dim?MD_STEEL:MD_SKY);
    int k=(a+c)/2,l=(b+e)/2;
    dx_line(k,l,c,e,dim?MD_BLUE:0x49476b);
    dx_line(k+tx/2,l+ty,c+(a-c)/5+tx/2,e+(b-e)/5+ty,MD_BLUE);
    if(r>=12) dx_line(k+tx,l+ty+1,k+(c-k)/2+tx,l+(e-l)/2+ty+1,under);
    dx_px(a,b-1,rim);
}

static void md_gull(MdGull g,int dim,int m)
{
    int x=g.x,y=g.y,d=g.depth,u=g.radial,r=g.span;
    int h=2;
    int nx=x+md_project((r+2)/3,d),ny=y-1-md_project(3,u);
    int tx=x-md_project((r+1)/2,d),ty=y+1+md_project(4,u);
    int fan=md_project(h,u),fall=md_project(h,d);
    uint32_t breast=dim?0x958b98:MD_PEARL;
    uint32_t shade=dim?MD_STEEL:dx_mix(0x757793,0xd6c7c2,m);
    int far=d<0?1:-1;
    md_wing(&g,far,dim,m);
    dx_quad(tx-fan,ty+fall,x-fan,y+fall,x+fan,y-fall,tx+fan,ty-fall,shade);
    dx_line(tx-fan,ty+fall,x,y+2,dim?MD_PLUM:0x4c4968);
    dx_line(tx+fan,ty-fall,x,y-1,dim?MD_STEEL:MD_SKY);
    dx_oval(x,y,(r+1)/4,h,shade);
    md_wing(&g,-far,dim,m);
    dx_quad(x,y-1,nx,ny-1,nx,ny+h,x,y+h,breast);
    dx_line(x,y+h,nx,ny+h,shade);
    dx_oval(nx,ny,h,r>=13?2:1,breast);
    dx_line(nx+md_project(h,d),ny,nx+md_project(h+2,d),ny+1-md_project(1,u),dim?MD_PLUM:0xd87539);
    dx_px(nx,ny-(r>=13),MD_INK);
}

/* Collect the birds near this strip, the farthest first. */
static int md_flock(const Dx *s,MdGull *birds)
{
    if(!dx_clip(0,136)) return 0;
    int m=md_level(s,1),n=0;
    for(int i=0;i<4;i++) {
        if(!s->v[1]&&!s->animal[i]) continue;
        MdGull g=md_flight(s,i,m);
        if(!dx_clip(g.y-28,57)||g.x< -24||g.x>=264) continue;
        /* Draw the nearest bird last at wing crossings. */
        int j=n++;
        while(j&&birds[j-1].z>g.z) {birds[j]=birds[j-1];j--;}
        birds[j]=g;
    }
    return n;
}

static void md_smoke(const Dx *s,int m,int dim)
{
    int t=s->t,v=s->v[3];
    int h=24+v*97/127;
    int first=dx_clamp(144-s->y1+1,0,h);
    int last=dx_clamp(144-s->y0+1,0,h);
    DxPixel c=dim?dx_ink(0xb69b97):dx_ink(0xddd3d8);
    for(int j=first;j<last;j++) {
        int y=144-j;
        int a=md_wave(j*28-t*5),b=md_wave(j*13-t*3+410);
        int curl=a*(21+j/4)+b*j/2;
        int x=197-j/16+curl/651;
        int w=2+j/14+m/29+(b+128)/93;
        int alpha=dx_clamp((h-j)*(130+v/4+m/2)/h+20,8,215);
        int half=alpha/2,third=alpha/3,wisp=1+w/4;
        dx_wash_ink(x-w,y,2*w+1,1,dx_ink(0x9c889f),half);
        dx_wash_ink(x-w/2,y,w+1,1,c,half);
        dx_wash_ink(x-w/2+a*w/170,y,1+w/3,1,dx_ink(0xffdecb),third);
        dx_wash_ink(x+b*w/126,y,wisp,1,c,half);
        int eddy=x+md_wave(j*45-t*6)*w/104;
        dx_wash_ink(eddy,y,wisp,1,dx_ink(0xffead4),third);
        dx_wash_ink(eddy-1,y,1,1,dx_ink(0xfff2de),alpha/4);
        if(j<24) dx_wash(x-2,y,4,1,MD_PEARL,third);
    }
}

/* A ring of beach stones. Far side, then near side. */
static __attribute__((noinline)) void md_stones(int pass)
{
    for(int i=0;i<9;i++) {
        int u=32+pass*32+i*4;
        int x=197+dx_wave(u+16)*28/127;
        int y=155+dx_wave(u)*8/127;
        uint32_t k=dx_rand(453+pass*30+i);
        int r=4+k%4,q=2+(k>>8)%4;
        if(!dx_clip(y-q-2,2*q+5)) continue;
        dx_oval(x,y,r,q+2,MD_INK);
        dx_oval(x-1,y-1,r-1,q,MD_BLUE);
        dx_oval(x-2,y-2,r/2,q/2,MD_STEEL);
        dx_box(x-r/2,y-q-1,r/2,1,pass?0xcc856a:MD_FOG);
        dx_px(x+1,y-2,0x836676);
    }
}

/* The fire's hollow in the sand. Nothing that moves passes below it. */
static void md_hearth(void)
{
    if(!dx_clip(138,33)) return;
    MD_MARKS(0,0,
        DX_SHADE(189,161,36,9,MD_INK,158), MD_SPOT(197,156,30,9,0x44263b));
    md_stones(0);
    dx_oval(197,154,24,6,MD_INK);
}

MD_DRAW md_fire(const Dx *s)
{
    int v=s->v[3],m=md_level(s,3),dim=s->mute&8,t=s->t;
    md_smoke(s,m,dim);
    if(!dx_clip(110,61)) return;
    /* Only sparks climb above the stones and driftwood. */
    int low=dx_clip(138,33);
    if(low) {
        /* The far stones and their bed belong to the plate. Smoke ends at
         * row 144 and passes behind the tops. Put only those back over it. */
        if(dx_y0<145) {
            int end=dx_y1;
            if(end>145)dx_y1=145;
            md_stones(0);
            dx_y1=end;
        }
        if(dim) {
            /* The cold ash stays visible under the plume with the
             * charcoal out. Its pale centre follows the fuel level. */
            dx_glow(197,150,27,10,0x767088,29+v);
        } else {
            dx_glow(197,154,32,15,0xff4016,98+v);
            dx_glow(197,153,25,9,0xff7925,103+m);
            if(dx_clip(150,10)) for(int i=0;i<69;i++) {
                uint32_t k=dx_rand(380+i);
                int x=178+k%39,y=150+(k>>7)%9;
                int a=dx_clamp(39+m+v/2+dx_wave(t/2+i*11)/2,0,255);
                dx_box(x,y,1+k%4,1+(i&1),dx_mix(0x6e1625,i%3?0xff5212:MD_GOLD,a));
            }
        }
        if(dx_clip(138,22)) for(int j=0;j<3;j++) {
            int x=j==2?179:180+j*6,y=j==2?140:156;
            int z=j==2?210:214-j*6,w=j==2?155:144-j*4;
            for(int k=-2;k<=3;k++) {
                uint32_t c=k==-2?MD_STEEL:k==-1?MD_PLUM:MD_INK;
                dx_line(x,y+k,z,w+k,c);
            }
            dx_line(x+3,y,z-3,w,0x503044);
            for(int k=1;k<13;k++) {
                int a=x+(z-x)*k/14,b=y+(w-y)*k/14;
                dx_box(a,b-2+k%2,1+k%2,1,k%3?0x686178:0x8e7c7c);
                dx_box(a+1,b+1,1,2,k%3 || dim?0x3c2a3b:0xe54b1a);
            }
            if(!dim) {
                dx_line((x+z)/2,(y+w)/2+3,z-3,w+3,0xbd3825);
                dx_px(x+2,y-2,MD_GOLD);
            }
        }
        if(!dim) dx_glow(198,151,19+m/13,7+m/23,0xff3917,58+m);
    }
    if(!dim) {
        for(int j=0;j<1+m/9;j++) {
            int l=(t/2+19*j)&63;
            int x=195+dx_wave(j*25+l/5)/10-l/8;
            int y=150-l*(12+m/5)/64;
            dx_box(x,y,1,1+(l<20),l<30?MD_GOLD:MD_TANGERINE);
        }
    }
    if(low) md_stones(1);
}

/* Marram, wind-laid, with a few of the pale panicles still attached. */
static void md_grass(int x,int y,int size,int t)
{
    if(!dx_clip(y-size-6,size+12)) return;
    dx_shade(x-4,y+2,size,3,MD_PLUM,130);
    for(int i=0;i<32;i++) {
        uint32_t k=dx_rand(i+82*x);
        int a=x+(int)(k%size)-size/2;
        int h=4+(int)((k>>11)%size);
        int u=md_wave(t+i*43)*h/700;
        int b=a+(int)((k>>6)%(size+8))-6+u;
        int c=a+(b-a)/5,e=a+(b-a)/2;
        uint32_t col=i%5?0x37283b:0xd77843;
        dx_line(a,y,c,y-h/2,col);
        dx_line(c,y-h/2,e,y-3*h/4,col);
        dx_line(e,y-3*h/4,b,y-h,col);
        if(i%4==1) {
            dx_line(c+1,y-h/2,e+1,y-h*3/4,0x9e5d44);
            dx_line(e+1,y-h*3/4,b+1,y-h,0xc77b4b);
            dx_line(b,y-h,b+3,y-h-2,MD_GOLD);
        }
    }
}

MD_DRAW md_foreground(const Dx *s)
{
    if(!dx_clip(124,116)) return;
    /* Driftwood and kelp at high water. */
    for(int j=0;j<9;j++) {
        dx_line(176,182+j,225,167+j,j==0?MD_SKY:j<4?0x806779:j==7?MD_PLUM:0x48384d);
    }
    MD_MARKS(0,0,
        MD_PEN(175,184,194,178,0xb67c65), MD_PEN(193,180,220,172,0xb98b70),
        MD_PEN(207,173,216,165,0x43384b), MD_PEN(208,174,216,166,MD_FOG),
        MD_SPOT(176,186,4,5,MD_INK), MD_SPOT(175,185,3,3,0x815561),
        MD_DAB(175,185,1,1,MD_INK));
    for(int i=0;i<22;i++) {
        uint32_t k=dx_rand(i+508);
        int x=124+k%44,y=172+(k>>7)%8;
        dx_ring(x,y,2+k%5,1+k%2,0x40263c);
        dx_box(x,y-2,3,1,0x9c5650);
    }
    md_grass(50,169,27,s->t);
    md_grass(17,163,19,s->t);
    md_grass(111,159,15,s->t);
    md_grass(95,176,14,s->t);
    md_grass(37,208,31,s->t);
    md_grass(156,208,22,s->t);
    md_grass(224,202,15,s->t);
    /* A broken fan shell just outside the door. */
    dx_oval(82,190,8,2,MD_PLUM);
    for(int i=-5;i<=5;i++) {
        dx_line(85,190,85+i,185+i*i/12,i&1?0xb38b94:MD_SKY);
    }
}

/* The rolled canvas pulls away at the brass toggle. A row of individual
 * zip teeth leads the eye around the tent opening. */
MD_DRAW md_door(const Dx *s)
{
    for(int y=s->y0;y<s->y1;y++) {
        int a=y<57?66-y*9/10:y<115?15-(y-57)/5:4+(y-115)/6;
        int b=y<99?42-y/3:9+(y-99)/8;
        for(int j=0;j<2;j++) {
            int w=j?b:a;
            int x=j?240-w:0,edge=j?x:w-1;
            int sign=j?1:-1;
            uint32_t k=dx_rand(y/2+13*j);
            dx_box(x,y,w,1,0x1a162c);
            dx_box(j?x:0,y,w*2/3,1,0x29203b);
            dx_box(j?x+w/2:0,y,w/2,1,(k%4==0)?0x302039:0x23192f);
            if(w>9) {
                dx_box(edge+sign*(w*2/3),y,2,1,j?0x713a44:0x4c3044);
                dx_box(edge+sign*(w/2),y,1,1,0x57303e);
                if(y%4<2) dx_px(edge+sign*6,y,0xae6b55);
            }
            if(w>20) {
                int a=edge+sign*(w*2/3);
                dx_wash(a-3,y,6,1,0xc96635,41+(k>>8)%30);
                dx_px(a+sign*5,y,y%5?0x35203c:0xb25a41);
                dx_px(a-3+k%5,y,0x612b38);
            }
            dx_box(j?x:w-3,y,3,1,MD_INK);
            if(y%3==2) dx_box(j?x:w-3,y,3,1,y%9==2?MD_TANGERINE:0x995039);
            dx_px(edge,y,y%5?0xce6a3f:MD_GOLD);
            if(w>=18 && k%4==1) dx_box(edge+sign*14,y,2,1,0x69414d);
        }
    }
    if(dx_clip(0,75)) {
        MD_MARKS(0,0,
            DX_QUAD(38,0,52,0,4,73,0,72,0x56293c),
            MD_PEN(47,0,1,68,0xcd633a), MD_PEN(44,0,0,61,0x8b4040),
            MD_PEN(31,0,3,55,0x7f4749), MD_PEN(220,0,239,64,0x754041),
            MD_PEN(223,0,239,53,0xa4533f));
        for(int j=0;j<6;j++)
            dx_line(10,19+j,29,22+j,j==0?MD_GOLD:j<3?0xb26938:0x552737);
        MD_MARKS(0,0,
            MD_DAB(18,18,4,11,MD_INK), MD_DAB(18,18,2,10,0x996337),
            MD_PEN(20,27,17,49,0xe69250), MD_PEN(21,27,18,49,0x703748),
            MD_DAB(16,45,4,6,0x894431), MD_DAB(16,45,2,5,MD_TANGERINE));
    }
    if(dx_clip(87,85)) {
        /* Peg, knot, cord and long diagonal shadow. */
        MD_MARKS(0,0,
            MD_PEN(3,102,27,162,MD_INK), MD_PEN(4,102,28,162,0xb4724f),
            MD_PEN(5,102,29,162,MD_GOLD),
            DX_QUAD(23,170,28,171,33,155,28,154,MD_PLUM),
            MD_PEN(28,154,24,169,0xba6848));
        for(int i=0;i<4;i++) dx_line(24,159+i,32,161+i,i&1?0x794a48:MD_GOLD);
        /* Zipper slider with a pierced pull and leather tab. */
        MD_MARKS(0,0,
            MD_DAB(227,93,9,15,MD_INK), MD_DAB(228,94,7,12,0xa46643),
            MD_DAB(229,95,5,10,0xf3b763), MD_DAB(230,96,3,7,MD_PLUM),
            MD_DAB(229,95,5,1,MD_PEARL), MD_DAB(230,101,2,4,MD_INK),
            MD_DAB(228,102,4,9,0x934d33), MD_DAB(229,103,2,6,MD_PLUM),
            MD_PEN(228,103,227,108,0xffb964),
            DX_QUAD(228,108,233,109,230,126,225,125,0x49222c),
            MD_PEN(229,108,226,124,0xbd6331),
            MD_PEN(231,110,229,123,0x8c4130));
    }
}

MD_DRAW md_quilt(void)
{
    if(!dx_clip(184,56)) return;
    dx_box(0,209,240,31,MD_INK);
    /* Deep wine-coloured baffles and the last light on each seam. */
    for(int j=0;j<2;j++) for(int i=0;i<6;i++) {
        int x=5+i*46+j*13,y=216+j*23+dx_wave(19*i+7*j)/27;
        DX_PAINT(x-7,y-19,
            DX_TILT(7,19,36,19,-7,0x190e26),DX_TILT(7,17,33,16,-7,0x51223a),
            DX_TILT(7,19,32,14,-7,0x31172f),DX_TILT(11,22,24,11,-6,0x25132a),
            DX_LINE(0,3,16,0,0xa04238),DX_LINE(6,2,15,0,0xf87942),
            DX_LINE(15,0,26,1,0x96363e),DX_GLOW(18,6,15,8,0xfb592f,59));
        for(int k=0;k<7;k++) {
            dx_box(x-k*4,y-14+k*2,2,1,0x71313d);
            dx_box(x+12+k*3,y-16+k*k/5,2,1,0x773443);
        }
    }
    /* Knurled cup on the flask. */
    MD_MARKS(0,0,
        MD_DAB(198,209,28,31,0x0e1322), MD_DAB(199,211,22,29,0x172b31),
        MD_DAB(201,211,8,29,0x474036), MD_DAB(202,213,2,26,0xa8582b),
        MD_DAB(218,212,5,28,0x0d1a27), MD_DAB(210,211,2,29,0x263239),
        MD_SPOT(212,212,13,3,0x1f282d), MD_DAB(201,212,7,1,0xd16c3b));
    for(int j=0;j<19;j++) {
        uint32_t k=dx_rand(j*43+5);
        dx_px(201+k%13,214+(k>>8)%24,j%4?0x81412b:0xdb8146);
    }
    dx_box(200,196,24,13,MD_INK);
    static const uint32_t metal[]={0xbb6136,0xffa454,0x87504a,0x61516a,0x38354e,0x24243e};
    for(int i=0;i<6;i++) {
        dx_box(200+i*4,196,4,11,metal[i]);
        dx_box(201+i*4,196,1,11,dx_mix(metal[i],MD_SKY,66));
    }
    MD_MARKS(0,0,
        MD_SPOT(212,196,12,3,MD_FOG), MD_SPOT(213,196,10,2,0x715a69),
        MD_DAB(203,194,8,1,MD_PEARL), MD_DAB(202,197,2,9,MD_GOLD),
        MD_DAB(207,199,2,5,0xeb9872), MD_PEN(201,207,215,208,MD_GOLD));
    /* Plaid wool and loose cream fringe. */
    for(int y=188;y<240;y++) {
        int n=dx_clamp((y-188)*2,0,51);
        dx_box(0,y,n,1,0x23182c);
        for(int x=0;x<n;x+=3) {
            int u=(x+y/4)%19,v=(y-x/4)%17;
            if(u<5||v<5) dx_box(x,y,3,1,u<5&&v<5?0x995244:0x592637);
        }
    }
    for(int j=0;j<8;j++) {
        int x=25+j*3,b=225+j+(j*17%5);
        dx_line(x,208+j,x+6,214+j,0x68404a);
        dx_line(x,208+j,x+5,214+j,0xbd826b);
        dx_line(x+5,214+j,x+5+j%3,b,0x68404a);
        dx_line(x+6,214+j,x+6+j%3,b,j&1?0xad776a:0x9a6259);
    }
}

/* Everything but the birds stays clear of the left flap. */
static void md_flaps(const Dx *s,int put,int birds)
{
    int at=0;
    for(int y=s->y0;y<s->y1 && y<188;y++) {
        int a=y<57?66-y*9/10:y<115?15-(y-57)/5:4+(y-115)/6;
        int b=y<99?42-y/3:9+(y-99)/8;
        if(y>=93 && y<127 && b<15)b=15;
        if(birds) dx_edge(put,&at,y,0,a);
        dx_edge(put,&at,y,240-b,b);
    }
}
static void dx_mixdownshore(const Dx *s)
{
    if(dx_still(s)){
        if(dx_clip(0,96)) md_sky(s);
        md_beach(s);
        md_foreground(s);
        md_hearth();
        md_door(s);
        md_quilt();
    }
    if(!dx_live(s))return;
    MdGull birds[4];
    int n=md_flock(s,birds);
    md_flaps(s,0,n);
    /* Cast sunlight through the birds and smoke on the live channel. */
    if(!(s->mute&4))dx_glow(148,95-s->v[2]*60/127,22,21,MD_GOLD,s->meter[2]);
    for(int i=0;i<n;i++) md_gull(birds[i],s->mute&2,md_level(s,1));
    md_fisher(s);
    md_fire(s);
    md_flaps(s,1,n);
}
#undef MD_PEN
#undef MD_DAB
#undef MD_SPOT
#undef MD_MARKS
#undef MD_DRAW
