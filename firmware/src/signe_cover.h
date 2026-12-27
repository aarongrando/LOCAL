/* SPDX-License-Identifier: GPL-3.0-only */
/* The start screen: Local's title over the four places, divided as ENV
 * divides them. It stands for a few seconds after power-on and leaves at
 * the first touch, which plays, turns or opens what it always does. The
 * band is already counting behind it. Nothing here runs a second time. */
#include "../gen/signe_title.inc"
enum { SA_COVER_MS=4000, SA_COVER_W=240/SG_SCENES, SA_COVER_PIECES=SG_SCENES*SA_BANDS,
       SA_FLAGS=1024, SA_TREE=8192 };
_Static_assert(SA_FLAGS+SA_TREE<=SA_PIXELS && 240*240<=SA_CAPACITY,"The title opens in the picture's own memory");

/* The answer to one question of tools/signe/start/pack.py. */
typedef struct { const uint8_t *in; uint32_t range,value; } sa_reader;
static __attribute__((noinline)) unsigned sa_ask(sa_reader *r,uint16_t *odds)
{
    int p=*odds>>4,n=*odds&15,bit=0;
    uint32_t bound=(r->range>>12)*p;
    if(n<4)++n;
    if(r->value<bound) {
        r->range=bound;
        p+=(4096-p)>>n;
    } else {
        bit=1;
        r->value-=bound;
        r->range-=bound;
        p-=p>>n;
    }
    *odds=br_clip(p,31,4065)<<4|n;
    if(r->range<1u<<24) {
        r->range<<=8;
        r->value=r->value<<8|*r->in++;
    }
    return bit;
}
/* 1..SA_LOGO_INKS is the title. Anything above is air, counted in thirds
 * of a pixel from the title's edge. */
static __attribute__((noinline)) unsigned sa_air(const uint8_t *p,int side)
{
    int near=*p;
    static const int16_t step[]={1,240,241,239};
    if(near<=SA_LOGO_INKS)return near;
    for(unsigned k=0;k<4;k++) {
        int n=p[side*step[k]];
        if(n<SA_LOGO_INKS)n=SA_LOGO_INKS;
        n+=k<2?3:4;
        if(n<near)near=n;
    }
    return near;
}
static void sa_cover_open(uint8_t *page)
{
    uint16_t *odds=cv_px;
#ifdef SIGNE_HOST
    sa_reader r={sg_amb_here()?sg_amb_ptr(SG_TITLE):sa_logo,~0u,0};
#else
    sa_reader r={sg_amb_ptr(SG_TITLE),~0u,0};
#endif
    for(unsigned k=0;k<4;k++)r.value=r.value<<8|*r.in++;
    for(unsigned k=0;k<SA_FLAGS+SA_TREE;k++)odds[k]=2048<<4;
    memset(page,0,240*240);
    for(unsigned y=0;y<SA_LOGO_H;y++)for(unsigned x=0;x<SA_LOGO_W;x++) {
        uint8_t *p=page+240*(SA_LOGO_Y+y)+SA_LOGO_X+x;
        unsigned a=p[-1],b=p[-240],c=p[-241],d=p[-239];
        uint16_t *flag=odds+4*((a==b)|(a==c)<<1|(b==c)<<2|(b==d)<<3|(a==p[-2])<<4|(b==p[-480])<<5 |
                                (a<2)<<6|(b<2)<<7);
        unsigned v=a;
        if(sa_ask(&r,flag) && (v=b,b==a || sa_ask(&r,flag+1)) &&
           (v=c,c==a || c==b || sa_ask(&r,flag+2)) &&
           (v=d,d==a || d==b || d==c || sa_ask(&r,flag+3))) {
            unsigned n=1;
            while(n<256)n=2*n+sa_ask(&r,odds+SA_FLAGS+((n+300*b)&(SA_TREE-1)));
            v=n-256;
        }
        *p=v;
    }
    for(unsigned i=0;i<240*240;i++)if(!page[i])page[i]=255;
    /* The title keeps clear of the edges, so the first and the last row
     * need only one of the two passes. */
    for(int i=241;i<240*240;i++)page[i]=sa_air(page+i,-1);
    for(int i=240*239-2;i>=0;i--)page[i]=sa_air(page+i,1);
}
/* The places stand back from the title: 15 percent in the open, 54 close
 * to it, where the dark also turns a little warm. */
static uint16_t sa_set_back(unsigned c,unsigned air)
{
    unsigned k=15+br_clip(54-(int)(air-SA_LOGO_INKS),0,39);
    unsigned r=((c>>11)*(4096-30*k)+29*k+2048)>>12;
    unsigned g=((c>>5&63)*(4096-35*k)+57*k+2048)>>12;
    unsigned b=((c&31)*(4096-36*k)+57*k+2048)>>12;
    return r<<11|g<<5|b;
}
/* One piece of one place, 60 by 40. */
static void sa_cover_piece(unsigned place,unsigned band,const uint8_t *page)
{
    /* The street and its lights, the sunset, the lit house, the train. */
    static const uint8_t from[]={0,126,108,60};
    static const uint8_t dial[]={40,60,70,64,64};
    unsigned left=place*SA_COVER_W,at=from[place];
    memset(&sa_still,0,sizeof sa_still);
    for(unsigned k=0;k<5;k++)sa_still.v[k]=dial[k];
    if(place==SG_WOODS)sa_still.v[0]=50;
    sa_still.t=700;
    dx_x0=at; dx_x1=at+SA_COVER_W;
    dx_paint(place,DX_HOME,&sa_still,cv_px,band*SA_ROWS,SA_ROWS);
    dx_x0=0; dx_x1=240;
    page+=240*SA_ROWS*band+left;
    for(unsigned j=0;j<SA_ROWS;j++)for(unsigned i=0;i<SA_COVER_W;i++) {
        unsigned c=swap16(cv_px[240*j+at+i]),n=page[240*j+i];
        /* The dark seam that ENV draws, shared by two neighbours. */
        if((!i && left) || (i==SA_COVER_W-1 && place+1<SG_SCENES))c=sa_logo_ink[0];
        c=n<=SA_LOGO_INKS?sa_logo_ink[n-1]:sa_set_back(c,n);
        cv_px[SA_COVER_W*j+i]=swap16(c);
    }
    lcd_blit(left,band*SA_ROWS,SA_COVER_W,SA_ROWS,cv_px);
}
/* One piece a turn of the main loop, so a key never waits for a picture.
 * sg_repaint takes the cover down. */
static int sa_cover(void)
{
    static uint32_t since;
    if(!sg_cover)return 0;
    /* The device never enters the picture loop without the verified bank. */
    unsigned piece=sg_cover-1u;
    if(sg.cue || sg_audition || sg.performing==SG_PLAYING ||
       (piece==SA_COVER_PIECES && fm1_ms-since>=SA_COVER_MS)) {
        sg_repaint();
        return 0;
    }
    if(piece<SA_COVER_PIECES) {
        lcd_sync();
        if(!piece)sa_cover_open(sa_background);
        sa_cover_piece(piece/SA_BANDS,piece%SA_BANDS,sa_background);
        ++sg_cover;
        since=fm1_ms;
    }
    return 1;
}
