/* SPDX-License-Identifier: GPL-3.0-only */
/* Each little object gets its own finish, instrument fittings and gesture.
 * Local positions in sp_details match the original drawings before their
 * baselines were aligned. All inks come from the current Local light. */
#if defined(__clang__)
#define SP_PAINT __attribute__((noinline,minsize))
#else
#define SP_PAINT __attribute__((noinline))
#endif
/* Keep the full clipped line rasterizer out of each tiny stroke. */
static SP_PAINT void sp_line(int x,int y,int a,int b,int c)
{
    sa_line(x,y,a,b,c);
}
static int sp_abs(int v) { return v<0?-v:v; }
static SP_PAINT void sp_arc(int x,int y,int w,int h,int phase,int n,int c)
{
    if(!sa_visible(y-h,2*h+1)) return;
    int a=x+sa_rad(phase,w),b=y-sa_rad(phase+8,h);
    while(n--) {
        ++phase;
        int u=x+sa_rad(phase,w),v=y-sa_rad(phase+8,h);
        sp_line(a,b,u,v,c); a=u; b=v;
    }
}

enum {
    SP_WAX, SP_STEEL, SP_LACQUER, SP_PEARL, SP_LINEN, SP_CRYSTAL
};
static const uint8_t sp_finish[36]={
    SP_LACQUER,SP_PEARL,SP_STEEL,SP_STEEL,SP_LACQUER,SP_WAX,SP_LACQUER,SP_STEEL,SP_LINEN,
    SP_CRYSTAL,SP_LINEN,SP_WAX,SP_CRYSTAL,SP_LINEN,SP_STEEL,SP_CRYSTAL,SP_WAX,SP_LACQUER,
    SP_WAX,SP_LACQUER,SP_LINEN,SP_WAX,SP_WAX,SP_LACQUER,SP_WAX,SP_STEEL,SP_WAX,
    SP_STEEL,SP_CRYSTAL,SP_LACQUER,SP_LACQUER,SP_PEARL,SP_PEARL,SP_STEEL,SP_CRYSTAL,SP_STEEL
};

/* Bounce light from the room, a left-facing bevel and a narrow reflection
 * across polished surfaces. Compute the reflection before clipping the strip.
 * No neighbouring canvas pixels are read, even at the DMA seam. */
static uint16_t sp_colour(unsigned finish,int x,int y,int ink,int edges,int hit)
{
    uint16_t c=sa.ink[ink];
    if(ink==SI || ink==SI_PAPER)return c;
    /* Slightly worn steel, wood pores and tiny flecks on the ridges.
     * Stay in the material's hue in the half-lights. */
    unsigned grain=(x*37u+y*97u+x*y*59u)^(x*73u+y*151u);
    int slope=x*2+y;
    int v=69-y*2-x;
    if(!(grain&15))v+=28;
    if((grain&31)==23)v-=33;
    if(ink==SI_PLUM || ink==SI_BRICK) v-=24;
    if(edges&1)v+=22;
    if(edges&2)v+=35;
    int tint=SI_PAPER;
    switch(finish) {
        case SP_WAX:
            v+=((x+y/9)&3)==1?13:-7;
            v+=sp_abs(slope-55)<10?27:0;
            tint=SI_LIGHT;
            break;
        case SP_LINEN:
            v+=((x^y)&1)?12:-10;
            tint=SI_LIGHT;
            break;
        case SP_PEARL:
            v+=((slope+sa_wave(y*2))&15)<4?44:-8;
            tint=SI_PAPER;
            break;
        default: {
            int l=sp_abs(slope-(57+hit*4));
            v+=l<3?70:l<12?33:l<16?-27:l<23?4:0;
            if(finish==SP_STEEL) {
                if(ink==SI_BLUE || ink==SI_SLATE || ink==SI_LILAC)tint=SI_FOG;
                v+=(y&1)?6:-5;
            } else if(finish==SP_CRYSTAL && slope>102 && slope<113) {
                tint=SI_FOG;v+=67;
            }
            break;
        }
    }
    if(ink==SI_RUST || ink==SI_RED || ink==SI_BRICK)tint=SI_ORANGE;
    if(ink==SI_TEAL || ink==SI_MINT)tint=SI_FOG;
    if((ink==SI_GOLD || ink==SI_ORANGE) && slope<72)tint=SI_LIGHT;
    if(hit) v+=hit*3;
    if(v<0) return hd_mix(c,sa.ink[SI],-v);
    if(v>255)v=255;
    return hd_mix(c,sa.ink[tint],v);
}

static void sp_model(int x,int y,unsigned id,int hit)
{
    const uint8_t *p=sa_objects+sa_offset[id], *inks=p+4, *src=inks+p[3];
    uint8_t row[66]={0};
    unsigned state=src[0]+(src[1]<<8)+(src[2]<<16);
    if(y+48+cv_oy<=0)return;
    int finish=sp_finish[id];
    src+=3;
    for(int j=p[1];j<48 && y+j+cv_oy<(int)cv_h;j++) {
        unsigned left=0,corner=0,prior=0;
        for(unsigned i=1;i<=p[2];i++) {
            unsigned up=row[i],right=row[i+1],previous=left;
            unsigned ctx=(left==up)+2*(left==corner)+4*(up==corner)+8*(right==up);
            ctx+=16*(left==prior);
            prior=left;
            if(!(left|up|corner|right)) ctx=32;
            unsigned k=sa_symbol(&state,&src,ctx);
            if(k==4) {
                /* A miss cannot match either of the first two predictions.
                 * Put the absent palette entries back in reverse order. */
                unsigned ink=sa_symbol(&state,&src,33);
                ink+=up!=left && ink>=up-(up>left);
                left=ink+(ink>=left);
            } else left=k==0?left:k==1?up:k==2?corner:right;
            corner=up;
            row[i]=left;
            if(!left || y+j+cv_oy< -2) continue;
            int a=p[0]+(int)i-1,u=x+a,b=y+j;
            if(id==17 && a>39 && j>19) u+=hit*(j-19)/37;
            if((id==18 && a>42) || (id==23 && a>50) ||
               (id==21 && j<31) || (id==25 && j<12)) continue;
            if(id==20) u+=br_clip(32-a,-15,15)*hit/30;
            if(id==31 && a>=14 && a<=33 && j<21)continue;
            if(id==32 && a>=18 && a<=45 && !(a%3) && j>18-sp_abs(4-(a-18)/3) && j<56-a)continue;
            /* A two-pixel shadow falls behind the outline. */
            if(j<46)hd_blend(u+2,b+2,sa.ink[SI],135);
            if(b+cv_oy<0)continue;
            int edge=(previous!=left)+2*(up!=left);
            uint16_t colour=sp_colour(finish,a,j,inks[left-1],edge,hit);
            /* Light on only the exposed lip leaves the far edge in shade. */
            if(!up && a<43 && j<32 && inks[left-1]==SI) {
                int c=sa.scene==SG_TRAIN?SI_FOG:sa.scene==SG_SURF?SI_PINK:SI_GOLD;
                colour=hd_mix(colour,sa.ink[c],119-j*2);
            }
            cv_pset(u,b,colour);
        }
    }
}

/* Stamps use the same five bytes per mark as SA_TILES. Setting the top
 * bit of the ink turns width and height into a line's end point. */
static SP_PAINT void sp_stamp(int x,int y,const uint8_t *p)
{
    for(;p[0]!=255;p+=5) {
        if(p[4]&128) sp_line(x+p[0],y+p[1],x+p[2],y+p[3],p[4]&127);
        else sa_tile(x+p[0],y+p[1],p[2],p[3],p[4]);
    }
}
#define SP_SET(...) do { static const uint8_t marks[]={__VA_ARGS__,255}; sp_stamp(x,y,marks); } while(0)
#define SP_SET_AT(a,b,...) do { static const uint8_t marks[]={__VA_ARGS__,255}; sp_stamp(x+(a),y+(b),marks); } while(0)
#define SP_BAR(a,b,w,h,c) a,b,w,h,c
#define SP_LINE(a,b,u,v,c) a,b,u,v,128+(c)
#define SP_DOT(a,b,c) a,b,1,1,c
#define SP_BOX(a,b,w,h,c) sa_tile(x+(a),y+(b),w,h,c)
#define SP_L(a,b,u,v,c) sp_line(x+(a),y+(b),x+(u),y+(v),c)
#define SP_P(a,b,c) sa_tile(x+(a),y+(b),1,1,c)
#define SP_D(a,b,r,c) sa_disc(x+(a),y+(b),r,c)
#define SP_R(a,b,r,start,n,c) sa_arc(x+(a),y+(b),r,start,n,c)
#define SP_OVAL(a,b,w,h,start,n,c) sp_arc(x+(a),y+(b),w,h,start,n,c)
#define SP_GLOW(a,b,w,h,c,power) sa_glow(x+(a),y+(b),w,h,c,power)
#define SP_SPARK(a,b,n,c) sa_spark(x+(a),y+(b),n,c)
#define SP_TINT(a,b,w,h,c,alpha) sa_wash(x+(a),y+(b),w,h,c,alpha)
#define SP_GRAD(a,b,w,h,c,d) sa_grad(x+(a),y+(b),w,h,c,d)

/* Hardware shared between cabinets, with individually placed rivets, keys,
 * jacks, tuning pegs and cable runs. */
static SP_PAINT void sp_pin(int x,int y,int c)
{
    sa_tile(x,y,2,2,SI);
    sa_tile(x,y,2,1,c);
    sa_tile(x,y,1,1,SI_PAPER);
}
static SP_PAINT void sp_jewel(int x,int y,int c,int hit)
{
    sa_disc(x,y,2,SI);
    sa_disc(x,y,1,c);
    sa_tile(x,y-1,1,1,SI_PAPER);
    if(hit) {
        sa_glow(x,y,6,5,c,hit*27);
        sa_tile(x,y,1,1,SI_PAPER);
    }
}
static SP_PAINT void sp_keys(int x,int y,int count,int h,int hit)
{
    /* A reflected strip on the front of each ivory. The depressed key
     * disappears under the black keys and catches light at the far lip. */
    for(int i=0;i<count;i++) {
        int a=i*3,down=hit && i==count/2+1;
        SP_BOX(a,h-2,2,1,down?SI_GOLD:SI_PAPER);
        SP_BOX(a,h-1,2,1,down?SI_RUST:SI_FOG);
        SP_P(a+2,h-1,SI_SLATE);
        if(down) {
            SP_BOX(a,1,2,h-3,SI_GOLD);
            SP_BOX(a,1,2,1+hit/4,SI_RUST);
            SP_GLOW(a,h-3,6,5,SI_GOLD,hit*20);
        }
    }
}
static SP_PAINT void sp_cone(int x,int y,int r,int hit)
{
    int a=r-2+hit/4;
    SP_D(0,0,r,SI);
    SP_R(0,0,r-1,0,32,SI_SLATE);
    SP_R(0,0,r-1,25,7,SI_FOG);
    SP_R(0,0,r-1,10,4,SI_LILAC);
    SP_D(0,0,a-1,SI_PLUM);
    SP_R(0,0,a-1,17,12,SI_BLUE);
    SP_R(0,0,a-2,18,7,SI_SLATE);
    SP_R(0,0,a-2,1,6,SI_BRICK);
    SP_D(0,0,r/2,SI);
    SP_D(0,-hit/5,r/2-1,SI_SLATE);
    SP_R(0,-hit/5,r/2-1,24,9,SI_FOG);
    SP_R(0,-hit/5,r/2-1,8,8,SI_PLUM);
    if(hit) SP_GLOW(0,0,r,r,SI_PINK,hit*18);
}
static SP_PAINT void sp_strings(int x,int y,int u,int v,int hit)
{
    int a=(u+x)/2,b=(v+y)/2;
    sp_line(x-1,y,u-1,v,SI);
    sp_line(x+1,y+1,u+1,v+1,SI_FOG);
    sp_line(x,y,a,b+hit/3,SI_LIGHT);
    sp_line(a,b+hit/3,u,v,SI_PAPER);
}
static SP_PAINT void sp_mount(int x,int y,unsigned id)
{
    /* The cradle stays below the instrument's waist. */
    if(id==11 || id==24) {
        int a=22;
        for(int i=-1;i<=1;i+=2) {
            SP_L(a,34,a+13*i,45,SI);
            SP_L(a+1,34,a+13*i+1,45,SI_SLATE);
            SP_SET_AT(a+13*i-3,0,
                SP_BAR(0,45,7,3,SI),SP_BAR(1,45,4,1,SI_BLUE));
        }
    }
    if(id==0 || id==6) {
        SP_SET(SP_LINE(46,37,51,37,SI),SP_LINE(51,37,54,40,SI),
            SP_LINE(54,40,54,43,SI),SP_LINE(54,43,51,45,SI),
            SP_LINE(51,45,41,45,SI),SP_LINE(48,36,52,36,SI_FOG),
            SP_LINE(52,36,55,39,SI_BLUE),SP_LINE(55,39,55,43,SI_SLATE));
    }
    if(id==29) {
        SP_SET(SP_LINE(50,23,59,23,SI),SP_LINE(59,23,59,38,SI),
            SP_LINE(59,38,52,43,SI),SP_LINE(50,22,58,22,SI_LILAC),
            SP_LINE(58,22,58,37,SI_SLATE),SP_LINE(58,37,52,42,SI_BLUE));
    }
}

/* A dark fingerboard, frets and a single string drawn on top. The bridge
 * can move independently of the tuning pegs in the original silhouettes. */
static SP_PAINT void sp_frets(int x,int y,int u,int v,int hit)
{
    int w=u-x,h=y-v;
    for(int j=-2;j<=2;j++)SP_L(0,j,w,j-h,j==-2?SI_GOLD+24:j==2?SI_BRICK:SI);
    for(int i=2;i<w-1;i+=4) {
        int b=-(i*h+w/2)/w;
        SP_SET_AT(i-1,b-1,
            SP_LINE(0,0,2,2,SI_BLUE),SP_DOT(2,2,SI_FOG));
    }
    SP_L(0,0,w,-h,SI_FOG);
    if(hit)SP_L(0,1,w/2,-h/2+hit/3,SI_LIGHT);
}

static SP_PAINT void sp_porter(int x,int y,int id,int hit)
{
    switch(id) {
    case 0: /* FINGER */
    case 6: { /* WIRE */
        /* Let the bass strings spread from the nut. The neck passes
         * behind the lamp, with a short shadow from the rail. */
        int n=id?6:4, end=id?33:35;
        SP_BOX(id?25:26,-4,id?15:11,4,SI);
        for(int i=0;i<n;i++) {
            int a=(id?27:28)+2*i,b=27+i*(id?2:3);
            SP_SET_AT(a,-2,
                SP_BAR(0,0,1,4,SI_SLATE),SP_BAR(0,4,1,13,SI_BLUE),
                SP_BAR(0,10,1,3,SI_FOG));
            SP_L(a,15,b,24,SI_FOG);
            SP_BOX(b,24,1,end-24,i%2?SI_FOG:SI_LIGHT);
            if(id)SP_BOX(b,36,1,3,SI_FOG);
            if(hit) {
                int j=hit*3+i*2;
                SP_BOX(b,18+j%11,1,5,SI_PAPER);
            }
        }
        break;
    }
    case 1: /* PICK — scalloped grip, abalone flakes and layered edges. */
        SP_SET(SP_LINE(13,15,17,12,SI_PAPER),SP_LINE(17,12,25,10,SI_LIGHT),
            SP_LINE(13,19,19,26,SI_GOLD),SP_LINE(22,30,26,34,SI_LIGHT),
            SP_LINE(26,34,30,31,SI_ORANGE),SP_LINE(31,36,42,23,SI_PINK),
            SP_LINE(43,24,46,19,SI_RED),SP_LINE(45,34,53,23,SI_FOG),
            SP_LINE(36,42,43,36,SI_LILAC),SP_LINE(43,41,52,30,SI_SLATE));
        for(int j=0;j<3;j++)for(int i=0;i<4-j;i++) {
            int a=19+i*5+j*2,b=18+j*4;
            SP_SET_AT(a-1,b-1,
                SP_BAR(0,1,3,2,SI_ORANGE),SP_BAR(0,3,3,1,SI_LIGHT),
                SP_BAR(0,0,3,2,SI_RUST),SP_DOT(1,1,SI_BRICK));
        }
        for(int i=0;i<6;i++) {
            int a=18+i*3,b=13+sp_abs(i-3)/2;
            SP_BOX(a,b,2,1,i&1?SI_LIGHT:SI_ORANGE);
        }
        if(hit) SP_SPARK(14+hit*4,12+sp_abs(hit-3),1,SI_LIGHT);
        break;
    case 2: /* PULSE — stained ash cheeks, a backlit LCD and pulse width. */
        for(int i=0;i<2;i++) {
            int a=5+50*i;
            SP_GRAD(a,15,4,23,SI_ORANGE,SI_BRICK);
            SP_SET_AT(a,0,
                SP_BAR(0,15,1,20,SI_GOLD),SP_BAR(2,20,1,15,SI_RUST));
            sp_pin(x+a+1,y+16,SI_LIGHT); sp_pin(x+a+1,y+35,SI_FOG);
        }
        SP_SET(SP_BAR(10,8,44,1,SI_FOG),SP_BAR(11,25,42,1,SI_GOLD),
            SP_BAR(35,22,18,1,SI_BLUE),SP_BAR(36,11,16,11,SI),
            SP_BAR(37,12,14,9,SI_TEAL),SP_BAR(37,13,14,1,SI_TEAL+42),
            SP_BAR(12,23,22,1,SI_SLATE));
        for(int i=0;i<4;i++) {
            SP_BOX(12+i*6,19,4,1,i==1?SI_PINK:SI_FOG);
            SP_SET_AT(i*6,0,
                SP_DOT(14,14,SI),SP_DOT(14,12,SI_PAPER));
        }
        if(hit)SP_BOX(12,22,hit*3,1,SI_GOLD);
        SP_SET(
            SP_BAR(37,18,4,1,SI_LIME),SP_BAR(40,14,1,5,SI_LIGHT));
        SP_BOX(40,14,4+hit,1,SI_LIME); SP_BOX(44+hit,14,1,5,SI_LIGHT);
        SP_BOX(44+hit,18,7-hit,1,SI_LIME);
        SP_GLOW(44,16,12,7,SI_MINT,52+hit*20);
        sp_keys(x+11,y+28,14,8,hit);
        break;
    case 3: /* TINES — woven cloth and a small brushed-metal badge. */
        SP_SET(SP_BAR(7,18,49,1,SI_FOG),SP_BAR(10,12,43,1,SI_BLUE),
            SP_BAR(12,11,14,1,SI_PAPER),SP_BAR(11,20,41,1,SI),
            SP_BAR(9,31,46,1,SI_FOG),SP_BAR(11,43,42,1,SI),
            SP_BAR(10,33,44,9,SI_PLUM),SP_BAR(7,21,1,6,SI_BLUE));
        for(int j=0;j<8;j++)for(int a=10+j%2;a<54;a+=2)
            SP_P(a,33+j,(a+j)%4==0?SI_BLUE:SI_SLATE);
        for(int i=0;i<2;i++)sa_screw(x+9+45*i,y+41);
        SP_SET(SP_BAR(26,34,12,6,SI),SP_BAR(27,35,10,3,SI_GOLD),
            SP_BAR(27,35,9,1,SI_PAPER),SP_BAR(29,37,4,1,SI_RUST));
        for(int i=0;i<5;i++)SP_BOX(38+i*2,14,1,2,i*2<hit+1?SI_GOLD:SI_SLATE);
        sp_keys(x+11,y+22,14,6,hit);break;
    case 4: /* REED — green enamel, chrome stays and expression pedal. */
        SP_SET(SP_LINE(12,12,8,18,SI_FOG),SP_BAR(12,10,39,1,SI_MINT+42),
            SP_BAR(10,17,43,1,SI_TEAL),SP_BAR(6,20,51,1,SI_MINT+42),
            SP_BAR(6,21,1,8,SI_FOG),SP_BAR(8,30,47,1,SI_MINT),
            SP_LINE(14,32,23,39,SI),SP_LINE(14,31,23,38,SI_BLUE),
            SP_LINE(50,32,41,39,SI),SP_LINE(50,31,41,38,SI_BLUE),
            SP_BAR(16,36,31,2,SI),SP_BAR(16,36,31,1,SI_SLATE),
            SP_BAR(30,41,9,4,SI),SP_BAR(31,42,7,2,SI_TEAL));
        for(int a=13;a<=42;a+=25)for(int i=0;i<5;i++) {
            SP_BOX(a+i*2,12,1,4,SI_TEAL); SP_P(a+i*2,16,SI_FOG);
        }
        SP_BOX(31,41+hit/4,7,1,SI_FOG);
        sp_jewel(x+51,y+19,SI_RED,hit);
        sp_keys(x+11,y+22,14,6,hit);break;
    case 5: /* CLAV — mahogany case, comb switches and velvet keybed. */
        SP_SET(SP_BAR(10,10,43,1,SI_GOLD),SP_BAR(6,18,51,1,SI_LIGHT),
            SP_BAR(8,19,47,1,SI_BRICK),SP_BAR(8,20,47,1,SI_RED),
            SP_BAR(10,30,43,1,SI_ORANGE),SP_BAR(8,32,48,1,SI_BRICK),
            SP_BAR(8,33,48,1,SI_RUST),SP_BAR(21,34,25,1,SI_RUST),
            SP_BAR(26,13,23,3,SI_PLUM));
        for(int i=0;i<7;i++) {
            int a=25+i*4;
            SP_BOX(a,13,2,2,i<hit?SI_GOLD:SI_BLUE);
            SP_P(a,13,i<hit?SI_PAPER:SI_LILAC);
        }
        for(int i=0;i<2;i++) {
            sp_pin(x+7+47*i,y+22,SI_GOLD);sp_pin(x+7+47*i,y+30,SI_GOLD);
        }
        sp_keys(x+11,y+22,14,6,hit);break;
    case 7: /* SAW — oscilloscope graticule and a phosphor tail. */
        SP_SET(SP_BAR(11,13,42,12,SI),SP_BAR(12,14,40,10,SI_TEAL+24),
            SP_BAR(10,26,44,1,SI_FOG),SP_BAR(7,11,1,28,SI_GOLD),
            SP_BAR(55,11,1,28,SI_RED),SP_BAR(10,39,44,1,SI_BLUE));
        for(int i=0;i<8;i++)SP_BOX(12+i*5,14,1,10,SI_TEAL);
        for(int i=0;i<3;i++)SP_BOX(12,14+i*4,40,1,SI_TEAL);
        for(int i=0;i<40;i++) {
            int t=(i+hit)%10,b=22-t*(7+hit/4)/9;
            SP_SET_AT(i,b,
                SP_DOT(12,1,SI_MINT),SP_DOT(12,0,SI_LIME));
            if(t==9)SP_BOX(i+12,b,1,23-b,SI_FOG);
        }
        SP_GLOW(18+hit*5,18,11,7,SI_MINT,75+hit*22);
        for(int i=0;i<2;i++) {
            SP_R(18+i*27,32,4,24,8,SI_FOG);
            SP_R(18+i*27,32,3,12,8,SI_BLUE);
            SP_P(18+i*27,32,SI_PAPER);
        }
        for(int i=0;i<3;i++) {
            int a=26+5*i,b=29+(i*5+hit)%6;
            SP_SET_AT(a-1,0,
                SP_BAR(0,28,4,10,SI_SLATE),SP_BAR(1,28,2,9,SI));
            SP_SET_AT(a-1,b,
                SP_BAR(0,0,4,2,SI_ORANGE),SP_BAR(0,0,4,1,SI_LIGHT));
        }
        break;
    case 8: /* BARK — two paper cones set in tweed, lit valve head. */
        SP_SET(SP_BAR(10,17,43,1,SI_GOLD),SP_BAR(10,41,43,1,SI_ORANGE),
            SP_BAR(12,19,40,21,SI_BRICK),SP_BAR(14,7,35,1,SI_LIGHT),
            SP_BAR(16,13,32,1,SI_GOLD),SP_BAR(13,15,38,1,SI_BRICK),
            SP_BAR(24,4,16,2,SI_SLATE),SP_BAR(25,3,8,1,SI_PAPER));
        for(int j=0;j<20;j++)for(int a=12+(j%3);a<52;a+=3)SP_P(a,19+j,SI_RUST);
        for(int i=0;i<2;i++) {
            sp_cone(x+22+i*19,y+29,9,hit);
            sa_screw(x+11+41*i,y+19);sa_screw(x+11+41*i,y+40);
        }
        SP_SET(SP_BAR(26,18,12,3,SI),SP_BAR(27,18,10,2,SI_GOLD),
            SP_BAR(27,18,9,1,SI_LIGHT),SP_BAR(30,19,3,1,SI_RUST));
        for(int i=0;i<7;i++)sp_pin(x+18+4*i,y+10,SI_SLATE);
        sp_jewel(x+46,y+11,SI_RED,hit);break;
    }
}

static SP_PAINT void sp_rosette(int x,int y,int r)
{
    SP_D(0,0,r+1,SI_BRICK);
    SP_D(0,0,r,SI_LIGHT);
    SP_D(0,0,r-1,SI_RUST);
    for(int i=0;i<32;i+=4)
        SP_P(sa_rad(i,r-1),-sa_rad(i+8,r-1),SI_LIGHT);
    SP_D(0,0,r-2,SI);
    SP_R(0,0,r-2,10,10,SI_BRICK);
}
static SP_PAINT void sp_spray(int x,int y,int side,int hit)
{
    if(!hit)return;
    int a=side*hit,b=7-hit;
    SP_D(a,b,1,SI_MINT);
    SP_BOX(a,b-1,1,2,SI_PAPER);
    SP_P(a-side,b+2,SI_FOG);
    SP_P(0,b-1,SI_PAPER);
    SP_P(-side*2,b+3,SI_MINT);
}
static SP_PAINT void sp_downshore(int x,int y,int id,int hit)
{
    switch(id) {
    case 9: { /* DEEP — a knurled depth sounder with a sweeping beam. */
        int t=5+hit*3;
        SP_D(32,21,14,SI);
        for(int i=4;i<=12;i+=4) SP_R(32,21,i,0,32,SI_TEAL);
        for(int i=0;i<32;i++) {
            int a=sa_rad(i,17),b=sa_rad(i+8,17);
            SP_P(32+a,21-b,i&1?SI_ORANGE+24:SI_LIGHT);
            if(!(i%2)) SP_P(32+sa_rad(i,13),21-sa_rad(i+8,13),i%4?SI_TEAL:SI_MINT);
        }
        SP_R(32,21,18,24,8,SI_PAPER);
        SP_R(32,21,18,7,7,SI_ORANGE);
        SP_R(32,21,16,15,9,SI_LIGHT);
        SP_SET(
            SP_BAR(20,21,25,1,SI_TEAL+42),SP_BAR(32,9,1,25,SI_TEAL+42));
        for(int i=3;i>=0;i--)
            SP_L(32,21,32+sa_rad(t-i,12),21-sa_rad(t-i+8,12),
                 i>1?SI_TEAL:i?SI_MINT:SI_LIME);
        SP_D(32,21,1,SI_FOG);
        SP_D(26,26,1,SI_GOLD);
        SP_P(26,25,SI_PAPER);
        int a=32+sa_rad(t,9),b=21-sa_rad(t+8,9);
        SP_GLOW(a,b,6,6,SI_LIME,60+hit*22);
        SP_P(a,b,SI_PAPER); SP_P(36,11,SI_FOG);
        for(int i=0;i<2;i++)sa_screw(x+11+41*i,y+21);
        break;
    }
    case 10: /* RUBBER — coiled rope, stitched canvas and wet reflections. */
        for(int i=0;i<32;i++) {
            int a=32+sa_rad(i,21),b=23-sa_rad(i+8,21);
            SP_L(a,b,32+sa_rad(i,22),23-sa_rad(i+8,22),SI_RUST);
            SP_P(a,b,i&1?SI_LIGHT:SI_GOLD);
            int k=i*4;
            if(i>=8)continue;
            SP_P(32+sa_rad(k+1,16),23-sa_rad(k+9,16),SI_PAPER);
        }
        for(int i=0;i<4;i++) {
            int p=i*8;
            SP_R(32,23,19,p-1,2,SI_LIGHT);
            SP_R(32,23,14,p-1,2,SI_FOG);
            SP_R(32,23,12,p-1,2,SI_GOLD);
            SP_R(32,23,17,p+2,4,i>1?SI_LIGHT:SI_ORANGE);
            SP_R(32,23,16,p+3,2,i>1?SI_GOLD:SI_RED);
            SP_R(32,23,13,p+2,4,SI_RUST);
            SP_R(32,23,11,p+2,4,SI_BRICK);
        }
        SP_SET(SP_LINE(17,18,20,14,SI_PAPER),SP_BAR(29,6,6,1,SI_GOLD),
            SP_LINE(21,12,25,10,SI_LIGHT),SP_DOT(25,8,SI_PAPER),
            SP_LINE(44,33,47,29,SI_ORANGE),SP_DOT(44,32,SI_PAPER));
        sp_spray(x+10,y+24,-1,hit);sp_spray(x+54,y+27,1,hit);
        break;
    case 11: /* THUMB — a blond ukulele with a dark wooden bridge. */
        SP_SET(SP_LINE(8,29,13,25,SI_LIGHT),SP_LINE(8,30,7,34,SI_PAPER),
            SP_LINE(9,36,13,41,SI_ORANGE),SP_LINE(11,40,16,43,SI_RUST),
            SP_LINE(14,33,17,37,SI_GOLD),SP_LINE(20,38,24,41,SI_ORANGE),
            SP_LINE(22,39,25,41,SI_RED),SP_LINE(19,22,25,21,SI_LIGHT),
            SP_LINE(23,43,28,38,SI_RUST),SP_LINE(28,37,29,34,SI_RED),
            SP_LINE(12,37,17,42,SI_BRICK),SP_LINE(13,36,18,41,SI),
            SP_LINE(14,36,18,40,SI_PAPER),SP_LINE(44,6,52,1,SI_LIGHT));
        sp_rosette(x+22,y+31,6);
        sp_strings(x+14,y+37,x+27,y+24,hit);
        sp_frets(x+27,y+24,x+46,y+5,hit);
        for(int i=0;i<3;i++) {
            sp_pin(x+44+2*i,y+3-i,SI_GOLD);
            SP_P(50+2*i,8-i,SI_FOG);
        }
        if(hit)SP_SPARK(16+hit,35-hit,1,SI_LIGHT);
        break;
    case 12: /* TIDE — a transparent curl, broken foam and suspended spray. */
        SP_SET(SP_LINE(8,36,15,31,SI_MINT+42),SP_LINE(15,31,20,20,SI_MINT+42),
            SP_LINE(16,34,21,25,SI_FOG),SP_LINE(21,24,25,17,SI_PAPER),
            SP_LINE(20,28,24,19,SI_MINT),SP_LINE(21,32,25,25,SI_TEAL),
            SP_LINE(24,31,26,35,SI_MINT+42),SP_LINE(26,35,31,38,SI_FOG),
            SP_LINE(29,17,34,14,SI_FOG),SP_LINE(33,17,36,15,SI_PAPER),
            SP_LINE(30,21,32,28,SI_TEAL+42),SP_LINE(32,28,38,35,SI_FOG),
            SP_LINE(37,35,44,36,SI_MINT+42),SP_BAR(42,26,9,1,SI_PINK),
            SP_BAR(46,13,5,1,SI_PAPER),SP_BAR(50,21,6,1,SI_LIGHT),
            SP_LINE(11,39,18,38,SI_FOG),SP_LINE(49,39,57,35,SI_MINT+42),
            SP_BAR(29,41,13,1,SI_MINT),SP_BAR(14,41,4,1,SI_PAPER));
        for(int i=0;i<5;i++) {
            int a=20+i*4,b=9+sp_abs(i-2);
            SP_D(a,b-hit/3,2,SI_FOG);
            SP_D(a-1,b-hit/3-1,1,SI_PAPER);
            SP_SET_AT(a-1,b-hit/3,
                SP_DOT(0,2,SI_LIGHT),SP_DOT(3,4,SI_FOG));
        }
        for(int i=0;i<4;i++)SP_BOX(10+i*11+hit,40+i%3,4,1,SI_FOG);
        sp_spray(x+15,y+6,-1,hit);sp_spray(x+41,y+4,1,hit);
        if(hit)SP_SPARK(39+hit,21-hit/2,1,SI_PAPER);
        break;
    case 13: /* VELVET — six hand-sewn buttons, gold piping and fringes. */
        for(int j=0;j<2;j++)for(int i=0;i<3;i++) {
            int a=17+i*14,b=19+j*10;
            SP_SET_AT(a-5,b-3,
                SP_LINE(0,0,5,3,SI_BRICK),SP_LINE(10,0,5,3,SI_BRICK),
                SP_LINE(2,6,5,3,SI_RED),SP_LINE(8,6,5,3,SI_RED));
            SP_L(a-4,b-4,a-1,b-2,j?SI_RED:SI_ORANGE);
            SP_L(a+2,b-2,a+4,b-4,SI_RED);
            SP_D(a,b,1,SI_RUST+24);SP_P(a,b-1,SI_GOLD);
            SP_P(a-2,b+1,SI_PINK);SP_P(a+4,b+2,SI_RED);
            if(hit)SP_GLOW(a,b,7,4,SI_ORANGE,hit*16);
        }
        SP_SET(SP_LINE(8,16,19,13,SI_ORANGE),SP_LINE(19,13,29,11,SI_PINK),
            SP_LINE(10,33,19,36,SI_LIGHT),SP_LINE(20,36,43,37,SI_GOLD),
            SP_LINE(21,37,42,38,SI_RUST),SP_LINE(43,37,55,34,SI_ORANGE));
        for(int i=0;i<2;i++)for(int j=0;j<2;j++) {
            int a=i?57:6,b=j?35:16,d=(i?1:-1)*hit/2;
            SP_D(a,b,2,SI_RUST);SP_D(a,b-1,1,SI_GOLD);SP_P(a,b-2,SI_PAPER);
            SP_L(a-1,b+1,a+d-2,b+6,SI_LIGHT);SP_L(a,b+1,a+d,b+6,SI_GOLD);
            SP_L(a+1,b+1,a+d+2,b+6,SI_ORANGE);
        }
        break;
    case 14: /* TAPE — graphite hubs, oxide band and a printed index. */
        SP_SET(SP_BAR(7,7,50,1,SI_BLUE),SP_BAR(11,10,21,1,SI_PAPER),
            SP_BAR(11,12,3,3,SI_RUST),SP_BAR(12,13,1,2,SI_LIGHT),
            SP_BAR(42,13,4,1,SI_ORANGE),SP_BAR(50,20,4,1,SI_GOLD),
            SP_BAR(9,20,5,1,SI_GOLD),SP_BAR(10,28,44,1,SI_RUST),
            SP_BAR(16,30,31,1,SI_BLUE),SP_BAR(13,37,37,1,SI_SLATE),
            SP_BAR(26,19,12,5,SI_TEAL),SP_BAR(27,20,9,1,SI_MINT));
        for(int i=0;i<2;i++) {
            int a=20+23*i;
            SP_D(a,21,4,SI_SLATE);SP_R(a,21,4,22,12,SI_FOG);
            SP_D(a,21,3,SI);
            for(int j=0;j<32;j+=8) {
                int t=j+hit+i;
                SP_P(a+sa_rad(t,2),21-sa_rad(t+8,2),SI_PAPER);
            }
            SP_P(a,21,SI_LILAC);
            for(int j=0;j<2;j++)sp_pin(x+7+48*i,y+8+j*27,SI_FOG);
        }
        SP_BOX(26,20,3+hit/3,3,SI_SLATE); SP_BOX(36+hit/4,20,2-hit/4,3,SI_SLATE);
        SP_SET_AT(hit/3,0,
            SP_BAR(30,20,1,3,SI_MINT),SP_DOT(30,20,SI_PAPER));
        break;
    case 15: /* GLASS — etched shoulders, facets, a tilting meniscus. */
        SP_SET(SP_BAR(27,3,9,1,SI_LIGHT),SP_BAR(28,5,3,1,SI_RUST),
            SP_BAR(34,4,1,3,SI_ORANGE),SP_BAR(35,8,3,1,SI_MINT),
            SP_BAR(24,9,14,1,SI_LIGHT),SP_BAR(36,12,1,4,SI_TEAL),
            SP_LINE(29,13,29,17,SI_PAPER),SP_LINE(23,19,29,16,SI_PAPER),
            SP_LINE(21,21,26,18,SI_LIGHT),SP_LINE(35,16,42,19,SI_MINT),
            SP_LINE(45,22,48,26,SI_FOG),SP_LINE(24,27,29,19,SI_PAPER),
            SP_LINE(29,19,36,19,SI_FOG),SP_LINE(36,19,41,26,SI_MINT+42),
            SP_LINE(18,29,22,38,SI_MINT),SP_LINE(20,30,23,37,SI_FOG),
            SP_LINE(24,30,27,38,SI_PAPER),SP_LINE(35,38,37,29,SI_FOG),
            SP_LINE(38,39,44,29,SI_MINT),SP_LINE(41,39,46,29,SI_FOG),
            SP_BAR(24,40,17,1,SI_LIGHT),SP_BAR(29,39,6,1,SI_PAPER),
            SP_BAR(25,41,13,1,SI_MINT));
        for(int a=18;a<47;a++) {
            int edge=27+((a-32)*hit)/34;
            if(edge<27)SP_BOX(a,edge,1,28-edge,SI_MINT);
            if(edge>27)SP_BOX(a,27,1,edge-27,SI_FOG);
            SP_P(a,edge,a>34?SI_MINT+42:SI_PAPER);
        }
        for(int i=0;i<3;i++)SP_P(26+4*i,32+(i&1)*4-hit,SI_PAPER);
        SP_SPARK(24,25-hit/2,1,SI_FOG);
        if(hit)SP_GLOW(32,34,12,6,SI_LIGHT,hit*18);
        break;
    case 16: /* KALIMBA — maple body with a rosette and plucked tines. */
        for(int i=0;i<7;i++) {
            int a=16+i*5;
            SP_SET_AT(a-1,0,
                SP_LINE(1,19,0,25,SI_GOLD),SP_LINE(0,28,1,36,SI_ORANGE),
                SP_LINE(2,26,3,34,SI_RUST),SP_DOT(1,37,SI_LIGHT));
        }
        sp_rosette(x+32,y+30,7);
        for(int i=-5;i<=5;i++) {
            int a=32+3*i,b=24-sp_abs(i)*2-hit*(i==0||i==1)/3;
            SP_BOX(a,14,2,b-13,SI_BRICK);
            SP_BOX(a-1,14,2,b-13,SI_BLUE);
            SP_BOX(a-1,14,1,b-15,SI_PAPER);
            SP_BOX(a-1,b,2,1,SI_FOG);
            if(i%3==0)SP_BOX(a-1,16,2,2,SI_RED);
        }
        SP_SET(SP_BAR(14,10,36,1,SI_LIGHT),SP_BAR(14,11,36,1,SI_RUST),
            SP_BAR(13,12,38,1,SI),SP_BAR(14,13,36,1,SI_FOG),
            SP_BAR(17,40,30,1,SI_GOLD+24));
        for(int i=0;i<2;i++) {
            sp_jewel(x+17+i*29,y+33,SI_RUST,0);sp_pin(x+14+i*34,y+10,SI_GOLD);
        }
        if(hit)SP_SPARK(32,24-hit/2,1,SI_LIGHT);
        break;
    case 17: /* FLUTE — polished bamboo and cord with a swinging tassel. */
        SP_SET(SP_LINE(12,33,36,17,SI_LIGHT),SP_LINE(15,35,36,21,SI_RUST),
            SP_LINE(39,15,49,8,SI_LIGHT),SP_LINE(50,7,53,12,SI_GOLD),
            SP_LINE(6,37,8,40,SI_PAPER),SP_LINE(8,37,11,41,SI_RUST),
            SP_LINE(15,34,18,32,SI_GOLD),SP_LINE(40,14,42,18,SI_FOG),
            SP_LINE(54,4,57,9,SI_RUST),SP_LINE(55,4,58,8,SI_PAPER));
        for(int i=0;i<6;i++) {
            int a=16+4*i,b=32-(i*8+1)/3;
            SP_D(a,b,1,SI);SP_BOX(a-1,b+2,2,1,SI_ORANGE);
            if(i<hit)SP_P(a,b-1,SI_LIGHT);
        }
        SP_D(46,12,1,SI);SP_P(45,11,SI_LIGHT);
        if(hit) {
            SP_L(4,38,1,37-hit/2,SI_FOG);SP_L(3,40,0,40,SI_MINT);
            SP_SPARK(42+hit,13-hit/2,1,SI_GOLD);
        }
        break;
    }
}

/* Upright at rest. On the stroke the horsehair crosses the bridge. */
static SP_PAINT void sp_bow(int x,int y,int pair,int hit)
{
    if(!hit) {
        int a=pair?52:44,d=pair?3:5;
        for(int i=0;i<5;i++)
            SP_L(a+i,43,a+d+i,5,
                 i==1?SI_ORANGE:i==3?SI_PAPER:SI);
        SP_SET_AT(a+d,0,
            SP_BAR(0,4,5,2,SI),SP_BAR(1,4,3,1,SI_GOLD));
        SP_SET_AT(a-1,0,
            SP_BAR(0,36,6,6,SI),SP_BAR(1,37,4,1,SI_GOLD),SP_BAR(2,38,2,2,SI_RUST),
            SP_DOT(2,39,SI_PAPER));
    } else {
        int a=(pair?2:4)+2*hit,b=(pair?48:43)+2*hit;
        SP_L(a,32,b,25,SI);
        SP_L(a,31,b,24,SI_GOLD);
        SP_L(a,30,b,23,SI);
        SP_L(a,33,b,26,SI_PAPER);
        SP_SET_AT(a,0,
            SP_BAR(0,30,6,4,SI_BRICK),SP_BAR(0,30,5,1,SI_ORANGE),
            SP_BAR(5,30,1,4,SI_FOG));SP_BOX(b,23,2,4,SI_GOLD);
    }
}
static SP_PAINT void sp_beater(int x,int y,int a,int b,int bronze)
{
    SP_L(0,1,a,b+1,SI);
    SP_L(0,0,a,b,SI_ORANGE);
    SP_L(0,-1,a,b-1,SI_LIGHT);
    SP_D(0,0,5,SI);
    SP_D(0,0,4,bronze?SI_BRICK:SI_SLATE);
    SP_D(-1,-1,3,bronze?SI_RUST:SI_LILAC);
    SP_D(-1,-1,2,bronze?SI_RED:SI_FOG);
    SP_BOX(-2,-2,2,1,bronze?SI_ORANGE:SI_PAPER);
}
static SP_PAINT void sp_hudson(int x,int y,int id,int hit)
{
    switch(id) {
    case 18: /* BOW — flamed maple, carved scroll, bridge and tailpiece. */
        SP_SET(SP_LINE(16,35,18,30,SI_GOLD),SP_LINE(18,30,21,27,SI_LIGHT),
            SP_LINE(18,23,22,18,SI_LIGHT),SP_LINE(22,18,25,17,SI_GOLD),
            SP_LINE(20,38,24,41,SI_ORANGE),SP_LINE(36,18,39,21,SI_RED),
            SP_LINE(35,28,38,30,SI_RUST),SP_LINE(37,36,34,40,SI_RUST),
            SP_LINE(31,40,35,39,SI_RED),SP_LINE(16,37,20,41,SI_RED),
            SP_BAR(26,35,7,1,SI_SLATE),SP_DOT(29,37,SI_GOLD),
            SP_BAR(26,31,7,1,SI_PAPER),SP_BAR(25,32,9,1,SI_GOLD),
            SP_BAR(28,44,2,2,SI_FOG),SP_BAR(27,46,5,1,SI));
        SP_R(29,4,3,23,10,SI_LIGHT);SP_R(29,4,1,12,18,SI_BRICK);
        SP_P(29,4,SI_PAPER);
        for(int d=-1;d<=1;d+=2) {
            int a=29+5*d;
            SP_L(a,25,a+2*d,26,SI);
            SP_L(a+2*d,26,a,32,SI_BRICK);
            SP_L(a,32,a+2*d,33,SI);
            SP_P(a+d,29,SI);SP_P(a+2*d,34,SI_LIGHT);
            SP_L(29+d,10,29+2*d,34,SI_FOG);
            SP_P(29+d,35,SI_GOLD);
            for(int j=0;j<2;j++)sp_pin(x+28+5*d,y+5+3*j,SI_GOLD);
        }
        SP_SET(SP_BAR(27,11,5,15,SI),SP_BAR(28,11,1,15,SI_BLUE),
            SP_BAR(30,11,1,15,SI_FOG),SP_BAR(26,19,1,7,SI_RUST),
            SP_BAR(32,18,1,7,SI_RUST),SP_BAR(29,26,1,5,SI_RUST));
        SP_L(28,25,27+hit/4,32,SI_LIGHT);SP_L(30,25,31,32,SI_FOG);
        sp_bow(x,y,0,hit);break;
    case 19: /* FLOOR — polished cherry shell, tension rods and drumhead. */
        for(int i=0;i<7;i++) {
            int a=15+5*i;
            SP_BOX(a,19,1,13,i<3?SI_ORANGE:SI_RUST);
            SP_L(a,23,a+1,27,i<3?SI_GOLD:SI_RED);
        }
        SP_OVAL(31,30,20,6,8,16,SI_BLUE);
        SP_OVAL(31,31,20,6,9,11,SI_SLATE);
        SP_OVAL(31,29,20,6,13,11,SI_FOG);
        SP_OVAL(31,10,21,7,22,12,SI_PAPER);
        SP_OVAL(31,10,19,6,4,17,SI_BLUE);
        SP_OVAL(31,10,19,6,13,10,SI_LIGHT);
        SP_OVAL(31,11,18,4,23,12,SI_LILAC);
        SP_OVAL(31,12,16,3,23,12,SI_FOG);
        for(int i=0;i<5;i++) {
            static const uint8_t rods[]={11,13,17,17,30,18,44,17,50,13};
            int a=rods[i*2],b=rods[i*2+1];
            SP_SET_AT(a-1,b,
                SP_BAR(1,0,2,17,SI),SP_BAR(1,0,1,16,SI_FOG),SP_BAR(0,5,4,6,SI_SLATE),
                SP_BAR(0,6,3,3,SI_BLUE),SP_BAR(1,6,2,2,SI_PAPER),
                SP_BAR(1,10,2,1,SI_FOG));
            sp_pin(x+a,y+b,SI_FOG);
        }
        if(hit) {
            SP_OVAL(31,12,17-2*hit,4-hit/2,0,32,SI_GOLD);
            SP_OVAL(31,12,13-hit,3-hit/3,8,14,SI_FOG);
            SP_GLOW(31,12,18,6,SI_LIGHT,hit*19);
        }
        break;
    case 20: /* BELLOWS — the ends travel together as each pleat narrows. */
        for(int i=0;i<8;i++) {
            int a=16+4*i;
            a+=br_clip(32-a,-15,15)*hit/30;
            SP_SET_AT(a,0,
                SP_BAR(0,13,1,17,SI_ORANGE),SP_BAR(0,14,1,6,SI_GOLD),
                SP_BAR(1,19,1,8,SI_RED),SP_LINE(0,12,2,13,SI_GOLD),
                SP_LINE(0,37,2,35,SI_ORANGE));
        }
        for(int i=0;i<2;i++) {
            int a=i?47-hit/2:5+hit/2;
            SP_GRAD(a,12,12,24,SI_RED,SI_RUST);
            SP_SET_AT(a,0,
                SP_BAR(0,12,12,1,SI_LIGHT),SP_BAR(0,14,1,18,SI_ORANGE),
                SP_BAR(0,33,12,1,SI_GOLD),SP_BAR(1,15,10,17,SI));
            if(!i) {
                for(int k=0;k<3;k++)for(int j=0;j<5;j++) {
                    int b=16+j*3+k%2;
                    SP_BOX(a+2+3*k,b,2,2,SI_GOLD+24);
                    SP_BOX(a+2+3*k,b,2,1,j==2&&hit?SI_GOLD:SI_PAPER);
                }
            }else {
                for(int j=0;j<8;j++) {
                    SP_BOX(a+2,16+2*j,8,1,j==3&&hit?SI_GOLD:SI_PAPER);
                    if(j%4!=2)SP_BOX(a+2,16+j*2,4,1,SI);
                }
            }
            sp_pin(x+a+2,y+13,SI_GOLD);sp_pin(x+a+8,y+33,SI_GOLD);
        }
        break;
    case 21: /* ROSEWOOD — pinned bars and tuned brass resonators. */
        for(int i=0;i<9;i++) {
            int a=5+i*6,b=11+i;
            SP_BOX(a,b,6,16-i,SI);
            SP_GRAD(a,b,5,14-i,i%2?SI_ORANGE:SI_RED,i%2?SI_RUST:SI_BRICK);
            SP_BOX(a,b,5,1,SI_LIGHT);SP_BOX(a,b,1,12-i,SI_ORANGE);
            SP_SET_AT(a,0,
                SP_DOT(2,21,SI_BRICK),SP_DOT(2,20,SI_GOLD),SP_BAR(1,25,4,1,SI_RUST));
            if(i!=8) {
                SP_BOX(a+4,29,4,10-i,SI_GOLD+24);
                SP_BOX(a+5,29,1,9-i,SI_GOLD);
                SP_BOX(a+6,29,1,8-i,SI_LIGHT);
            }
        }
        sp_beater(x+17,y+4+hit,21,15-hit,0);
        sp_beater(x+44,y+4+hit*2,-23,15-hit*2,0);
        if(hit>4) {SP_SPARK(15,10,1,SI_GOLD); SP_SPARK(47,16,1,SI_GOLD);}
        break;
    case 22: /* FELT — two little pages of music over a strip of red felt. */
        SP_SET(SP_BAR(7,4,49,1,SI_GOLD),SP_BAR(8,4,18,1,SI_LIGHT),
            SP_BAR(9,6,45,1,SI_BRICK),SP_BAR(9,7,1,14,SI_RED),
            SP_BAR(10,9,1,11,SI_ORANGE),SP_BAR(12,19,40,2,SI_BRICK),
            SP_BAR(18,20,28,1,SI_GOLD),SP_BAR(19,21,26,1,SI_RED),
            SP_BAR(19,34,26,1,SI_RED),SP_BAR(20,36,24,1,SI_BRICK),
            SP_BAR(20,37,24,1,SI_RUST),SP_BAR(13,40,38,1,SI_RUST));
        for(int i=0;i<2;i++) {
            int a=22+i*10;
            SP_SET_AT(a,0,
                SP_BAR(0,12,10,8,SI_LIGHT),SP_BAR(0,12,9,7,SI_PAPER));
            SP_L(a,11+i,a+8,12-i,SI_PAPER);
            for(int j=0;j<3;j++) {
                int u=a+1+(7-j*2+3*i)%6;
                SP_BOX(a+1,14+j*2,7,1,SI_GOLD+24);
                SP_BOX(u,13+j*2,1,2,SI_BRICK);
                SP_P(u-1,14+j*2,SI);
            }
            SP_SET_AT(43*i,0,
                SP_BAR(9,33,1,8,SI_GOLD),SP_BAR(10,33,1,8,SI_RUST));
            sp_pin(x+10+43*i,y+42,SI_GOLD);
        }
        for(int i=0;i<3;i++) {
            SP_BOX(28+i*3,39,1,3,SI_ORANGE);
            SP_BOX(28+i*3,42+(hit>3&&i==2),2,1,SI_LIGHT);
        }
        sp_keys(x+8,y+23,16,7,hit);break;
    case 23: /* VIOLAS — two carved bodies, garnet and honey. */
        for(int i=0;i<2;i++) {
            int a=i?40:21,b=i?1:4;
            SP_R(a,b+3,2,25,8,SI_GOLD);
            SP_SET_AT(a,b,
                SP_DOT(0,3,SI_LIGHT),SP_DOT(1,3,SI_RUST));
            SP_R(a,b+21,6,21,9,i?SI_LIGHT:SI_GOLD);
            SP_OVAL(a,b+33,8,7,21,8,i?SI_GOLD:SI_ORANGE);
            SP_OVAL(a,b+33,8,7,8,8,SI_BRICK);
            for(int d=-1;d<=1;d+=2) {
                int u=a+4*d;
                SP_L(u,b+24,u-d,b+29,SI_BRICK);
                SP_P(u,b+24,SI);SP_P(u+d,b+30,SI);
                SP_P(a+3*d,b+8,SI_GOLD);
                SP_P(a+3*d,b+5,SI_LIGHT);
            }
            SP_L(a,b+8,a+hit/4,b+31,SI_LIGHT);
            SP_SET_AT(a-7,b,
                SP_BAR(6,33,3,3,SI_BRICK),SP_BAR(4,28,7,1,SI_PAPER),
                SP_DOT(7,34,SI_GOLD),SP_LINE(0,36,3,38,SI_SLATE));
        }
        sp_bow(x,y,1,hit);break;
    case 24: /* GUT — a pierced rose, ebony bridge and paired strings. */
        SP_OVAL(22,29,16,14,16,12,SI_ORANGE);
        SP_OVAL(22,29,16,14,25,6,SI_LIGHT);
        SP_OVAL(22,29,14,12,11,9,SI_GOLD+24);
        for(int i=0;i<6;i++) {
            int a=12+4*i;
            SP_L(a,21-sp_abs(i-2),a+1,27,SI_GOLD+42);
            SP_L(a+1,30,a+2,33+i%4,SI_ORANGE);
        }
        sp_rosette(x+26,y+24,7);
        for(int i=0;i<4;i++) {
            SP_R(26+sa_rad(i*8,2),24-sa_rad(i*8+8,2),1,0,32,SI_GOLD);
            sp_pin(x+50+2*i,y+1+2*i,SI_GOLD);
        }
        SP_SET(SP_LINE(11,28,20,38,SI_BRICK),SP_LINE(12,28,21,38,SI),
            SP_LINE(13,28,22,38,SI_RUST),SP_LINE(13,28,19,35,SI_PAPER),
            SP_LINE(48,5,56,11,SI_RUST),SP_LINE(49,2,56,9,SI_LIGHT));
        sp_strings(x+14,y+30,x+48,y+5,hit);
        sp_frets(x+33,y+16,x+48,y+5,hit);
        SP_L(16,32,33,20,SI_LIGHT);
        if(hit)SP_SPARK(18+hit,29-hit/2,1,SI_GOLD);
        break;
    case 25: { /* BRONZE — hammered metal on a vermilion cushion. */
        SP_OVAL(31,17,24,6,22,20,SI_GOLD);
        for(int j=-5;j<=5;j++) {
            int w=22-j*j/2;
            SP_BOX(31-w,17+j,w*2+1,1,j<-2?SI_BRICK:j<3?SI_RUST:SI_ORANGE+24);
        }
        SP_OVAL(31,17,23,6,0,32,SI_LIGHT);
        SP_OVAL(31,18,23,6,8,14,SI_GOLD);
        SP_OVAL(31,18,23,6,13,10,SI_PAPER);
        SP_OVAL(31,22,21,7,11,11,SI_ORANGE);
        SP_OVAL(31,26,19,7,10,13,SI_GOLD+24);
        SP_OVAL(31,29,17,7,12,9,SI_GOLD);
        for(int i=0;i<7;i++) {
            int a=16+i*5,b=30-sp_abs(3-i);
            SP_SET_AT(a-2,b-2,
                SP_DOT(2,2,SI_RUST),SP_DOT(3,3,SI_LIGHT),SP_DOT(0,0,SI_ORANGE));
        }
        int a=28+hit*3,b=14+hit;
        sp_beater(x+a,y+b,25-hit*3,-11-hit,1);
        if(hit) {
            SP_OVAL(31,17,29-hit,8+hit/3,24,11,SI_GOLD);
            SP_OVAL(31,17,29-hit,8+hit/3,8,7,SI_LIGHT);
            SP_SPARK(a-3,b+3,1,SI_LIGHT);
        }
        break;
    }
    case 26: /* BREATH — cut bamboo, woven ribbons and rising air. */
        for(int i=0;i<9;i++) {
            int a=10+i*5,h=38-i*3;
            SP_SET_AT(a,0,
                SP_BAR(0,5,4,2,SI_LIGHT),SP_BAR(1,5,2,1,SI_BRICK),
                SP_BAR(1,7,2,2,SI_GOLD),SP_BAR(1,7,1,2,SI_PAPER));
            SP_SET_AT(a,h,
                SP_BAR(1,2,3,1,SI_ORANGE),SP_BAR(0,1,4,1,SI_RUST));
            if(i<6)SP_BOX(a+1,21,1,h-20,SI_LIGHT);
            for(int j=0;j<2;j++) {
                int b=10+j*6;
                SP_BOX(a,b,5,4,SI_BRICK);
                SP_BOX(a,b,5,3,j?SI_RUST:SI_TEAL);
                SP_SET_AT(a,b,
                    SP_DOT(0,1,SI_GOLD),SP_DOT(1,2,SI_LIGHT),SP_DOT(2,1,SI_PAPER),
                    SP_DOT(3,0,SI_GOLD),SP_DOT(4,1,SI_ORANGE));
            }
        }
        if(hit) for(int i=0;i<3;i++) {
            int a=16+10*i,b=5-hit;
            SP_L(a,5,a+1,b+1,SI_FOG);SP_P(a,b-1,SI_PAPER);
            SP_GLOW(a,6,5,6,SI_LIGHT,hit*21);
        }
        break;
    }
}

static SP_PAINT void sp_caps(int x,int y,int hit)
{
    /* A sprung metal foot switch catches a reflection as it moves. */
    SP_D(0,0,5,SI);
    SP_D(0,0,4,SI_LILAC);
    SP_D(0,0,3,SI_SLATE);
    int b=hit/4;
    SP_R(0,0,4,22,12,SI_FOG);
    SP_D(0,b,2,SI_BLUE);
    SP_SET_AT(-2,b-2,
        SP_BAR(1,0,3,1,SI_PAPER),SP_DOT(0,1,SI_FOG),SP_BAR(2,3,2,1,SI_SLATE));
}
static SP_PAINT void sp_undercity(int x,int y,int id,int hit)
{
    switch(id) {
    case 27: /* SUB — a moving rubber surround and spun alloy dust cap. */
        SP_SET(SP_BAR(10,2,44,1,SI_FOG),SP_BAR(9,3,1,39,SI_BLUE),
            SP_BAR(54,3,1,39,SI_SLATE),SP_BAR(11,42,41,1,SI_SLATE),
            SP_BAR(24,42,16,1,SI),SP_BAR(27,42,10,1,SI_RED));
        sp_cone(x+32,y+22,18,hit);
        SP_R(32,22,17,21,12,SI_PINK);
        SP_R(32,22,17,6,9,SI_RED);
        SP_R(32,22,16,8,9,SI_RUST);
        SP_R(32,22,16,24,6,SI_LIGHT);
        SP_R(32,22,14+hit/4,24,8,SI_BLUE);
        SP_R(32,22,13+hit/4,18,4,SI_FOG);
        SP_R(32,22,13+hit/4,9,6,SI_SLATE);
        SP_R(32,22,12+hit/4,25,8,SI_BLUE);
        SP_R(32,22,12+hit/4,26,3,SI_FOG);
        SP_R(32,22,10+hit/4,8,8,SI_SLATE);
        SP_R(32,22,11+hit/4,7,4,SI_LILAC);
        SP_D(32,22,8,SI);SP_D(32,22-hit/5,6,SI_SLATE);
        SP_D(32,22-hit/5,5,SI_PLUM);
        SP_R(32,22-hit/5,5,25,6,SI_BLUE);
        SP_R(32,22-hit/5,5,28,3,SI_FOG);
        SP_R(32,22-hit/5,4,23,5,SI_SLATE);
        SP_R(32,22-hit/5,6,13,9,SI_RUST);
        SP_R(32,22-hit/5,5,9,7,SI);
        for(int i=0;i<2;i++)for(int k=0;k<2;k++)sa_screw(x+12+39*i,y+6+33*k);
        if(hit) {
            SP_GLOW(32,22,19,19,SI_PINK,hit*21);
            SP_BOX(29,42,hit,1,SI_PAPER);
        }
        break;
    case 28: /* KNOCK — smoke-tinted rubber pads with underlighting. */
        SP_SET(SP_BAR(12,5,40,1,SI_FOG),SP_LINE(6,16,11,6,SI_BLUE),
            SP_LINE(53,6,57,16,SI_LILAC),SP_BAR(9,38,30,1,SI_SLATE),
            SP_BAR(9,38,15,1,SI_BLUE),SP_BAR(12,8,14,6,SI),
            SP_BAR(13,9,12,4,SI_TEAL),SP_BAR(46,38,8,1,SI_PINK));
        for(int i=0;i<4;i++) {
            int n=1+(i+hit)%3;
            SP_BOX(14+i*3,13-n,2,n,SI_MINT);
            SP_BOX(14+i*3,13-n,2,1,SI_FOG);
            for(int j=0;j<3;j++) {
                int a=10+i*11,b=15+j*7,on=i==2&&j==1;
                SP_BOX(a,b,10,7,SI);
                SP_GRAD(a+1,b+1,8,5,on?SI_ORANGE:SI_LILAC,on?SI_RUST:SI_SLATE);
                SP_BOX(a+1,b,8,1,on?SI_LIGHT:SI_FOG);
                SP_BOX(a+1,b+1,1,3,on?SI_GOLD:SI_BLUE);
                SP_BOX(a+2,b+4,6,1,on?SI_RED:SI_BLUE);
                if(on) {
                    SP_BOX(a+2,b+1+hit/4,6,2,hit?SI_PAPER:SI_GOLD);
                    SP_GLOW(a+5,b+3,10,8,SI_ORANGE,38+hit*28);
                }
            }
        }
        for(int i=0;i<3;i++) {
            SP_R(32+7*i,10,2,22,10,SI_BLUE);
            SP_SET_AT(7*i,0,
                SP_DOT(31,9,SI_PAPER),SP_DOT(32,10,SI));
        }
        break;
    case 29: /* GRIT — chipped orange paint, knurled dials, jack sockets. */
        SP_SET(SP_BAR(16,9,31,1,SI_LIGHT),SP_BAR(17,10,29,1,SI_GOLD),
            SP_BAR(15,13,1,24,SI_RUST),SP_BAR(16,14,1,20,SI_GOLD),
            SP_BAR(19,25,26,1,SI_RUST),SP_BAR(16,37,31,1,SI_RED),
            SP_BAR(16,39,31,1,SI_RUST),SP_BAR(16,41,31,2,SI_BRICK),
            SP_BAR(21,31,4,1,SI_GOLD),SP_BAR(20,33,5,1,SI_RUST),
            SP_BAR(20,34,4,1,SI_RED),SP_BAR(42,27,4,1,SI_LIGHT),
            SP_BAR(44,28,2,1,SI_GOLD),SP_DOT(19,29,SI_LIGHT),
            SP_DOT(22,28,SI_GOLD),SP_BAR(18,36,3,1,SI_ORANGE),
            SP_LINE(17,37,20,36,SI_FOG),SP_BAR(44,37,3,1,SI_BLUE));
        for(int i=0;i<3;i++) {
            int a=20+i*9;
            SP_SET_AT(a,0,
                SP_BAR(1,2,4,3,SI_SLATE),SP_BAR(1,2,1,3,SI_BLUE),
                SP_BAR(3,2,1,3,SI_BLUE),SP_BAR(1,1,3,1,SI_FOG),SP_DOT(2,1,SI_PAPER),
                SP_DOT(2,11,SI_PAPER));
        }
        for(int i=0;i<8;i++) {
            int a=20+i*3;
            SP_GRAD(a,15,1,9,SI_GOLD,SI_RUST);
            SP_SET_AT(a,0,
                SP_BAR(1,15,1,9,SI_BRICK),SP_BAR(0,17,1,2,SI_LIGHT));
        }
        for(int i=0;i<2;i++) {
            SP_SET_AT(37*i,0,
                SP_BAR(12,17,1,5,SI_SLATE),SP_BAR(10,18,4,1,SI_FOG));
            sp_pin(x+18+26*i,y+38,SI_FOG);
        }
        sp_caps(x+32,y+32,hit);sp_jewel(x+41,y+31,SI_RED,hit);
        break;
    case 30: /* PIANO — an open lid catching the station lights. */
        SP_SET(SP_LINE(8,13,21,10,SI_BLUE),SP_LINE(10,12,19,10,SI_FOG),
            SP_LINE(21,10,33,5,SI_LILAC),SP_LINE(23,11,38,5,SI_SLATE),
            SP_LINE(36,3,46,3,SI_FOG),SP_LINE(45,3,53,6,SI_LILAC),
            SP_LINE(12,15,23,14,SI_SLATE),SP_LINE(26,13,40,9,SI_SLATE),
            SP_LINE(40,9,52,8,SI_SLATE),SP_LINE(52,10,51,18,SI_GOLD),
            SP_LINE(50,21,57,20,SI_BLUE),SP_LINE(57,20,54,27,SI_SLATE),
            SP_LINE(48,30,54,26,SI_PINK),SP_BAR(7,21,41,1,SI_GOLD),
            SP_BAR(7,30,41,1,SI),SP_BAR(7,31,41,1,SI_PINK),
            SP_BAR(9,33,2,7,SI_SLATE),SP_BAR(43,33,1,6,SI_BLUE),
            SP_BAR(51,32,1,6,SI_BLUE),SP_BAR(23,37,10,1,SI_GOLD));
        for(int i=0;i<7;i++) {
            SP_L(13+5*i,20,24+4*i,15,SI_GOLD);
            SP_P(24+4*i,15,SI_PAPER);
        }
        if(hit)SP_L(28,20,36+hit/3,15,SI_PAPER);
        for(int i=0;i<3;i++)SP_P(24+i*3,39+(i==2&&hit),SI_LIGHT);
        sp_keys(x+8,y+23,13,6,hit);
        break;
    case 31: /* BRASS — flared bell, sprung valves and two tuning slides. */
        SP_SET(SP_BAR(4,19,12,1,SI_GOLD),SP_BAR(4,20,12,1,SI_PAPER),
            SP_BAR(6,22,10,1,SI_ORANGE+24),SP_BAR(4,17,2,1,SI_FOG),
            SP_BAR(4,23,2,1,SI_FOG),SP_LINE(33,19,43,16,SI_LIGHT),
            SP_LINE(42,16,50,9,SI_PAPER),SP_LINE(35,21,46,20,SI_GOLD),
            SP_LINE(35,23,44,24,SI_ORANGE),SP_LINE(42,27,51,35,SI_GOLD+24),
            SP_LINE(41,25,47,29,SI_ORANGE),SP_BAR(17,30,22,1,SI_GOLD),
            SP_BAR(18,36,19,1,SI_LIGHT));
        SP_OVAL(53,21,7,16,24,14,SI_PAPER);
        SP_OVAL(53,21,6,15,6,14,SI_GOLD);
        SP_OVAL(54,21,5,13,1,12,SI_ORANGE);
        SP_OVAL(54,21,3,10,26,15,SI_RUST);
        SP_OVAL(53,21,3,10,18,10,SI_BRICK+24);
        SP_OVAL(54,21,4,13,14,5,SI_RED);
        for(int i=0;i<3;i++) {
            int a=16+6*i,b=7+(i==1?hit/4:hit/2);
            SP_SET_AT(a,0,
                SP_BAR(0,12,4,22,SI_GOLD+24),SP_BAR(0,12,3,21,SI_GOLD),
                SP_BAR(0,13,1,19,SI_PAPER),SP_BAR(2,18,1,10,SI_ORANGE),
                SP_BAR(0,17,4,1,SI_RUST),SP_BAR(0,28,4,1,SI_BRICK));
            SP_BOX(a+1,b,2,13-b,SI_BLUE);
            SP_BOX(a+1,b,1,13-b,SI_FOG);
            SP_SET_AT(a-1,b,
                SP_BAR(0,0,6,2,SI_GOLD),SP_BAR(1,0,4,1,SI_PAPER));
            SP_SET_AT(a-1,0,
                SP_BAR(0,12,6,1,SI_LIGHT),SP_BAR(0,33,6,1,SI_ORANGE));
        }
        if(hit)SP_GLOW(54,21,8,18,SI_GOLD,hit*26);
        break;
    case 32: /* STRINGS — cabled gilt column, swept neck and moving strings. */
        SP_SET(SP_LINE(10,7,16,8,SI_GOLD),SP_LINE(18,10,23,13,SI_LIGHT),
            SP_LINE(24,13,33,13,SI_LIGHT),SP_LINE(34,13,45,6,SI_GOLD),
            SP_LINE(33,14,44,8,SI_ORANGE),SP_BAR(10,14,5,24,SI_GOLD),
            SP_BAR(10,14,1,24,SI_ORANGE),SP_BAR(11,14,1,24,SI_LIGHT),
            SP_BAR(14,14,1,24,SI_GOLD+24),SP_BAR(9,13,7,1,SI_ORANGE),
            SP_BAR(9,12,7,1,SI_LIGHT),SP_BAR(9,37,7,1,SI_RUST),
            SP_BAR(9,38,8,1,SI_GOLD),SP_LINE(22,38,50,11,SI_LIGHT),
            SP_LINE(26,39,52,14,SI_RUST),SP_BAR(8,40,21,1,SI_LIGHT),
            SP_BAR(10,42,18,1,SI_ORANGE),SP_BAR(11,43,20,1,SI_GOLD+24));
        for(int i=0;i<5;i++)SP_L(11,15+4*i,14,17+4*i,SI_ORANGE);
        for(int i=0;i<2;i++) {
            SP_R(11+36*i,6,3,25,10,SI_LIGHT);
            SP_R(11+36*i,6,2,6,15,SI_RUST);
            SP_P(11+36*i,6,SI_PAPER);
        }
        for(int i=0;i<10;i++) {
            int a=18+3*i,b=15-sp_abs(4-i),c=39-i*3;
            int ink=i%4==1?SI_PINK:i%4==2?SI_BLUE:SI_FOG;
            int d=(i>1&&i<7)?(i&1?1:-1)*hit/4:0;
            SP_L(a,b,a+d,(b+c)/2,ink);
            SP_L(a+d,(b+c)/2,a,c,ink);
            SP_SET_AT(a,b-1,
                SP_DOT(0,1,SI_PAPER),SP_DOT(1,0,SI_RUST));
        }
        if(hit)SP_SPARK(21+hit*3,24-hit,1,SI_GOLD);
        break;
    case 33: /* VOICE — chrome louvres and a glowing enamel medallion. */
        SP_SET(SP_BAR(22,6,1,18,SI_LILAC),SP_BAR(24,5,3,19,SI_PAPER),
            SP_BAR(27,5,2,20,SI_FOG),SP_BAR(29,4,1,22,SI_BLUE),
            SP_BAR(31,3,1,23,SI_FOG),SP_BAR(32,3,1,22,SI_PAPER),
            SP_BAR(33,4,1,22,SI_BLUE),SP_BAR(39,6,2,18,SI_MINT+42),
            SP_BAR(42,8,1,16,SI_SLATE),SP_BAR(22,31,20,1,SI_FOG),
            SP_BAR(29,34,6,2,SI_SLATE),SP_BAR(30,35,1,6,SI_PAPER),
            SP_BAR(33,35,1,6,SI_BLUE),SP_BAR(27,40,10,1,SI_FOG));
        SP_OVAL(32,7,10,6,24,13,SI_PAPER);
        SP_OVAL(32,24,10,5,9,10,SI_BLUE);
        SP_OVAL(32,42,12,2,8,16,SI_BLUE);
        SP_OVAL(32,42,12,2,19,9,SI_PAPER);
        for(int i=0;i<5;i++) {
            int b=7+i*4;
            SP_SET_AT(0,b,
                SP_BAR(22,0,8,2,SI),SP_BAR(34,0,8,2,SI),SP_BAR(23,2,6,1,SI_FOG),
                SP_BAR(34,2,7,1,SI_BLUE),SP_BAR(23,3,4,1,SI_PAPER),
                SP_BAR(36,3,4,1,SI_FOG));
            if(hit>i) {
                SP_SET_AT(0,b,
                    SP_BAR(25,1,3,1,SI_PINK),SP_BAR(37,1,3,1,SI_PINK));
            }
        }
        for(int i=0;i<2;i++)sa_screw(x+17+30*i,y+16);
        sp_jewel(x+32,y+21,SI_RED,hit);
        break;
    case 34: { /* TALKBOX — sound follows a corrugated translucent hose. */
        SP_SET(SP_BAR(10,26,40,1,SI_FOG),SP_BAR(11,27,39,1,SI_MINT),
            SP_BAR(12,37,36,1,SI_BLUE),SP_BAR(12,39,37,1,SI_SLATE),
            SP_BAR(8,14,5,8,SI_RUST),SP_BAR(8,14,3,8,SI_PINK),
            SP_BAR(8,14,1,8,SI_PAPER),SP_BAR(7,21,6,1,SI_GOLD),
            SP_BAR(13,14,31,1,SI_FOG),SP_BAR(6,12,2,2,SI_BLUE),
            SP_LINE(38,13,43,13,SI_BLUE),SP_LINE(44,13,47,20,SI_TEAL),
            SP_LINE(43,30,47,32,SI_PAPER));
        for(int a=18;a<40;a+=8) {
            SP_R(a,18,2,24,8,SI_FOG);
            SP_SET_AT(a-2,0,
                SP_DOT(2,17,SI_PAPER),SP_DOT(2,18,SI),SP_BAR(0,22,5,1,SI_TEAL),
                SP_BAR(1,23,3,1,SI_FOG));
        }
        for(int i=0;i<8;i++) {
            SP_SET_AT(4*i,0,
                SP_LINE(17,2,16,5,SI_BLUE),SP_DOT(17,2,SI_FOG));
        }
        sp_caps(x+19,y+32,hit);sp_jewel(x+28,y+31,SI_RED,hit);
        static const uint8_t air[]={42,31,54,30,58,17,51,5,35,4,18,4,6,12};
        if(hit) {
            int a=air[hit*2],b=air[hit*2+1];
            SP_GLOW(a,b,8,8,SI_MINT,188);SP_SPARK(a,b,1,SI_FOG);
        }
        break;
    }
    case 35: /* FOLD — a folded wave on a tiny CRT, patched by hand. */
        SP_SET(SP_BAR(9,4,46,1,SI_BLUE),SP_BAR(9,5,46,1,SI_SLATE),
            SP_BAR(9,39,46,1,SI_SLATE),SP_BAR(14,7,36,16,SI),
            SP_BAR(14,23,36,1,SI_TEAL),SP_BAR(16,24,32,1,SI_SLATE));
        for(int i=0;i<9;i++)SP_BOX(16+i*4,8,1,14,SI_TEAL);
        for(int j=0;j<3;j++)SP_BOX(15,10+j*4,34,1,SI_TEAL);
        int prev=15;
        for(int i=0;i<35;i++) {
            int p=(i+hit)%9;
            int b=9+sp_abs(p-4)*(9+hit/2)/4;
            if(i) {
                SP_L(14+i,prev+1,15+i,b+1,SI_RUST);
                SP_L(14+i,prev,15+i,b,SI_PINK);
            }
            if(!p || p==4)SP_P(15+i,b,SI_PAPER);
            prev=b;
        }
        SP_GLOW(17+hit*5,14,11,8,SI_PINK,72+hit*18);
        for(int i=0;i<4;i++) {
            int a=18+i*9-(i>0);
            SP_R(a,27,2,24,9,SI_FOG);
            SP_SET_AT(a,0,
                SP_DOT(0,26,SI_PAPER),SP_DOT(0,27,SI));
            SP_R(a,35,3,23,10,SI_BLUE);
            SP_BOX(a-1,34,2,2,i%2?SI_MINT:SI_GOLD);
            SP_P(a-1,34,SI_PAPER);
        }
        for(int i=0;i<2;i++)for(int j=0;j<2;j++)sp_pin(x+10+42*i,y+7+29*j,SI_FOG);
        break;
    }
}

static SP_PAINT void sp_details(int x,int y,unsigned id,int hit)
{
    /* The original drawings align their lowest point to row 46. */
    static const uint8_t lift[]={
        0,1,7,1,2,8,1,4,3, 5,1,0,3,5,7,4,4,4,
        0,3,4,4,2,1,2,2,3, 2,5,3,4,9,2,0,5,2
    };
    y+=lift[id];
    if(id<9)sp_porter(x,y,id,hit);
    else if(id<18)sp_downshore(x,y,id,hit);
    else if(id<27)sp_hudson(x,y,id,hit);
    else sp_undercity(x,y,id,hit);
}
#undef SP_SET
#undef SP_SET_AT
#undef SP_BAR
#undef SP_LINE
#undef SP_DOT
#undef SP_BOX
#undef SP_L
#undef SP_P
#undef SP_D
#undef SP_R
#undef SP_OVAL
#undef SP_GLOW
#undef SP_SPARK
#undef SP_TINT
#undef SP_GRAD
