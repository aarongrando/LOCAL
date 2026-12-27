/* SPDX-License-Identifier: GPL-3.0-only */
/* On the platform, the first horizontal band would draw 63 complete
 * passenger columns before the LCD could receive even a single window.
 * Instead feed the busy middle of the screen to the LCD from left to
 * right. The next group of passengers is painted while the last one
 * travels over SPI. The two edges carry the title and the two bars. */
enum { SA_PLATFORM_RIGHT=216, SA_PLATFORM_TOP=40, SA_PLATFORM_BOTTOM=200,
       SA_TRAIN_FOOT=96 };
/* The ENV window only shows columns 17..159 of UNDERCITY. The
 * carriage covers the gap between the ceiling and the paving, and
 * the pulsing lamp lies entirely outside the crop. Keep the two
 * exposed corners when first painting each horizontal strip. */
enum { SA_ROOF=100, SA_FLOOR=148, SA_PAVING=SA_WINDOW/2,
       SA_CORNERS=SA_WINDOW*SA_ROOF+(200-SA_FLOOR)*SA_PAVING,
       SA_ENV_X=240-SA_WINDOW };
/* Both views paint the carriage in upright strips, the tall near end
 * first, so the LCD can start while the next one is drawn. HOME has four:
 * at x=112 the car spans rows 70..182, at x=160 rows 101..146, and the lamp
 * occupies the space above the last window. ENV has the other five.
 *
 * A passing sash or door moves a thin upright edge. Nearly half of a tile
 * around it stands still, so look for changes one pixel column and eight
 * rows at a time. Every such piece has a key in the spare end of the
 * backing: down the first column of the strip, then the next. */
enum { SA_RAILS=4, SA_HOME_KEYS=3744, SA_ENV_KEYS=2696,
       SA_HOME_RAIL=SA_CAPACITY/2-2*SA_HOME_KEYS };
typedef uint32_t sa_rail_key __attribute__((may_alias));
static const struct { uint8_t x,w,top,bottom; uint16_t keys; } sa_rail[]={
    {0,56,40,200,SA_HOME_RAIL}, {56,56,40,200,SA_HOME_RAIL+2*1120},
    {112,48,64,184,SA_HOME_RAIL+2*2240}, {160,56,40,152,SA_HOME_RAIL+2*2960},
    {96,16,8,200,SA_CORNERS}, {112,32,16,200,SA_CORNERS+2*384},
    {144,40,40,200,SA_CORNERS+2*1120}, {184,32,64,192,SA_CORNERS+2*1920},
    {216,24,80,168,SA_CORNERS+2*2432}
};
static void sa_open_rail(unsigned i)
{
    sa_draw.rail=i+1;
    sa_draw.x=sa_rail[i].x;
    sa_draw.w=sa_rail[i].w;
    sa_draw.y=sa_rail[i].top;
    sa_draw.groups=(sa_rail[i].bottom-sa_draw.y)/SA_TILE;
}
/* The first column of the wall or paving is one past the last
 * projected column containing this row. Invert the same half-up
 * rounding as ht_y. The roof rises to the left, the sill falls. */
static unsigned sa_wall_start(unsigned y)
{
    unsigned last=y<HT_VY?(y*HT_VX+HT_VX/2-1)/HT_VY:
        ((266-y)*HT_VX+HT_VX/2)/(267-HT_VY);
    return last<178?last+1:178;
}
static int sa_store_platform(unsigned b)
{
    if(b==0 || b==5) {
        /* Reserve both full-width edge strips, including the pixels
         * the car will replace. Never store a title, veil or note. */
        memcpy(sa_backing+(b?SA_PIXELS:0),cv_px,2*SA_PIXELS);
        if(!b)sa_plate_offset[1]=4*SA_PIXELS;
        else {
            sa_still=sa_picture;
            sa_draw.paving=0;
            sa_plate_offset[6]=sa_plate_offset[5];
        }
        sa_word_mask=1u<<6;
        return 1;
    }
    unsigned at=sa_plate_offset[b]/2;
    for(unsigned j=0;j<SA_ROWS;j++) {
        unsigned x=sa_wall_start(b*SA_ROWS+j);
        /* A single uninterrupted span of the wall and paving remains
         * to the right of the train. The last 24 columns beyond the
         * neon reflection stay on the display until the next repaint. */
        unsigned n=SA_PLATFORM_RIGHT-x;
        if(at+1+n>SA_HOME_RAIL)return 0;
        sa_backing[at++]=x;
        memcpy(sa_backing+at,cv_px+j*240+x,n*2);
        at+=n;
    }
    sa_plate_offset[b+1]=at*2;
    return 1;
}
/* Paint each passenger column once, instead of drawing the same carriage
 * up to five times and discarding all but forty rows. The two cores take
 * two columns each in turn, so they never write into the same word. C1
 * paints in the free end of the canvas: the largest strip leaves 640
 * pixels there. */
/* Round the temporary column up to a whole pair of pixels. */
enum { SA_COLUMN=(sizeof dx_scratch.train/sizeof(DxPixel)+1)&~1u };
typedef struct { unsigned kind; const Dx *p; int travel,doors; unsigned from,to; } sa_cars;
/* Stand one finished column up in a picture, four rows to a turn. */
DX_HOT static __attribute__((noinline)) void sa_stand(uint16_t *out,unsigned down,const uint16_t *in,int n)
{
    for(;n>=4;n-=4,in+=4) {
        *out=in[0]; out+=down;
        *out=in[1]; out+=down;
        *out=in[2]; out+=down;
        *out=in[3]; out+=down;
    }
    for(;n>0;n--,out+=down)*out=*in++;
}
DX_HOT static __attribute__((noinline)) void sa_cars_half(const sa_cars *c,unsigned half)
{
    unsigned w=sa_draw.w,top=sa_draw.y;
    DxPixel *to=half?cv_px+SA_PIXELS-SA_COLUMN:dx_scratch.train;
    for(unsigned k=c->from;k<c->to;k++) {
        if((k>>1&1)!=half)continue;
        unsigned x=sa_draw.x+k,i=x-SA_ENV_X;
        HtSlice slice=ht_column_at(sa.browse?i+sa_window_from[SG_TRAIN]:x);
        slice.to=to;
        unsigned y=ht_y(slice,0),end=ht_y(slice,267);
        if(sa.browse && i==SA_WINDOW-1) {
            /* The dark seam at the right of the window. */
            for(y=SA_ROOF,end=y;end<SA_FLOOR;end++)to[end]=swap16(SG_INK);
        } else ht_slice(c->p,&slice,c->travel,c->doors);
        uint16_t *out=cv_px+k;
        if(sa.browse) {
            /* The roof and the paving go straight to the strip. */
            for(unsigned j=top;j<y;j++)out[(j-top)*w]=sa_backing[SA_WINDOW*j+i];
            for(unsigned j=end;j<top+sa_draw.groups*SA_TILE;j++)
                out[(j-top)*w]=sa_backing[SA_CORNERS-(200-j)*SA_PAVING+i-SA_PAVING];
        } else if(y<SA_PLATFORM_TOP) {
            sa_stand(sa_backing+y*240+x,240,to+y,SA_PLATFORM_TOP-y);
            y=SA_PLATFORM_TOP;
        }
        unsigned stop=end<SA_PLATFORM_BOTTOM?end:SA_PLATFORM_BOTTOM;
        sa_stand(out+(y-top)*w,w,to+y,stop-y);
        y=stop;
        /* Only the left bar overlaps the passing carriage. A score
         * update can reuse the other pixels for the entire exposure. */
        for(;y<240 && y<end && !sa.browse;y++)
            sa_backing[SA_PIXELS+(y-SA_PLATFORM_BOTTOM)*240+x]=
                sa_draw.paving?sa_dim_pixel(sa_shade[sa_lit_row(y)],to[y]):to[y];
    }
}
static void sa_paint_cars(const Dx *p)
{
    sa_cars job={DX_JOB_CARS,p,0,0,0,0};
    unsigned w=sa_draw.w;
    if(!sa.browse && sa_draw.x+w>178)w=178-sa_draw.x;
    job.travel=ht_motion(p,&job.doors);
    /* Four columns are the most C1 may hold on to when audio needs it. */
    for(;job.from<w;job.from=job.to) {
        job.to=job.from+8<w?job.from+8:w;
        DX_SHARE(&job,sa_cars_half);
    }
}
static void sa_platform_band(Dx *p,unsigned b)
{
    /* When SEQ hides the notes or the lit lane moves, recover the
     * original light from the same exposure. Both groups reaching row
     * 200 are redrawn before reusing the bottom strip. */
    if(!b && sa_draw.paving && (sa.notes!=2 || sa_draw.paving!=sa_score_light())) {
        dx_layers(SG_TRAIN,DX_HOME,&sa_still,cv_px,200,SA_ROWS);
        memcpy(sa_backing+SA_PIXELS,cv_px,2*SA_PIXELS);
        sa_draw.paving=0;
    }
    dx_canvas=cv_px;
    if(b>=4) {
        /* The live columns have filled their top and bottom ends.
         * Reapply the stationary lamp's pulse over the upper edge. */
        unsigned y=b==4?0:200;
        sa_draw.y=y;
        cv_oy=-(int)y;
        dx_strip(p,y,SA_ROWS);
        memcpy(cv_px,sa_backing+(y?SA_PIXELS:0),2*SA_PIXELS);
        if(!y)dx_glow(188,59,26,55,0xf5752a,31+p->meter[3]/3);
        return;
    }
    if(!b && sa_draw.paving)sa_prepare_shade(p->v[4]);
    sa_open_rail(b);
    unsigned left=sa_draw.x,width=sa_draw.w,right=left+width;
    unsigned top=sa_draw.y,bottom=top+sa_draw.groups*SA_TILE;
    dx_strip(p,top,bottom-top);
    const uint16_t *src=sa_backing+2*SA_PIXELS;
    for(unsigned j=SA_PLATFORM_TOP;j<bottom;j++) {
        unsigned x=*src++;
        unsigned a=x<left?left:x;
        if(j>=top && a<right)memcpy(cv_px+(j-top)*width+(a-left),src+(a-x),2*(right-a));
        src+=SA_PLATFORM_RIGHT-x;
    }
    sa_paint_cars(p);
    /* The glow's entire 53-pixel span fits the last group. */
    if(b==3)dx_glow_rows(188-left,59,26,55,0xf5752a,31+p->meter[3]/3,width);
}
