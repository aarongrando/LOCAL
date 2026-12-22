/* SPDX-License-Identifier: GPL-3.0-only */
/* On the platform, the first horizontal band would draw 63 complete
 * passenger columns before the LCD could receive even a single window.
 * Instead feed the busy middle of the screen to the LCD from left to
 * right. The next group of passengers is painted while the last one
 * travels over SPI. The two edges carry the title and the two bars. */
enum { SA_PLATFORM_RIGHT=216, SA_PLATFORM_TOP=40, SA_PLATFORM_BOTTOM=200,
       SA_TRAIN_FOOT=96,
       SA_RAIL_KEYS=SA_COLS*((SA_PLATFORM_BOTTOM-SA_PLATFORM_TOP)/SA_TILE) };
/* The spare end of the platform holds one more key for each tile
 * between the ceiling and the score. Both views follow one exposure. */
typedef uint32_t sa_rail_key __attribute__((may_alias));
static sa_rail_key *sa_rail_keys(void)
{
    return (sa_rail_key *)(void *)(sa_backing+SA_CAPACITY/2-2*SA_RAIL_KEYS);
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
        if(at+1+n>SA_CAPACITY/2-2*SA_RAIL_KEYS)return 0;
        sa_backing[at++]=x;
        memcpy(sa_backing+at,cv_px+j*240+x,n*2);
        at+=n;
    }
    sa_plate_offset[b+1]=at*2;
    return 1;
}
/* At x=112 the car spans rows 70..182, at x=160 rows 101..146.
 * Round out to complete tiles. The lamp occupies the space above
 * the last window. Keep the full width on the first exposure. */
static const struct { uint8_t x,w,top,bottom; } sa_rail[]={
    {0,56,40,200},{56,56,40,200},{112,48,64,184},{160,56,40,152}
};
static void sa_platform_band(Dx *p,unsigned b)
{
    /* When SEQ hides the notes, recover the original light from
     * the same exposure. Both groups reaching row 200 are redrawn
     * before the next unshaded bottom strip goes to the LCD. */
    if(!b && sa_draw.paving && sa.notes!=2) {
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
    unsigned left=sa_rail[b].x,width=sa_rail[b].w,right=left+width;
    unsigned top=sa_rail[b].top,bottom=sa_rail[b].bottom;
    sa_draw.x=left;
    sa_draw.y=top;
    sa_draw.w=width;
    sa_draw.groups=(bottom-top)/SA_TILE;
    dx_strip(p,top,bottom-top);
    const uint16_t *src=sa_backing+2*SA_PIXELS;
    for(unsigned j=SA_PLATFORM_TOP;j<bottom;j++) {
        unsigned x=*src++;
        unsigned a=x<left?left:x;
        if(j>=top && a<right)memcpy(cv_px+(j-top)*width+(a-left),src+(a-x),2*(right-a));
        src+=SA_PLATFORM_RIGHT-x;
    }
    int doors,travel=ht_motion(p,&doors);
    for(unsigned x=left;x<right && x<178;x++) {
        HtSlice slice=ht_column_at(x);
        int y=ht_y(slice,0),end=ht_y(slice,267);
        if(end>240)end=240;
        ht_slice(p,slice,travel,doors);
        for(;y<SA_PLATFORM_TOP;y++)sa_backing[y*240+x]=dx_scratch.train[y];
        for(;y<SA_PLATFORM_BOTTOM && y<end;y++)
            cv_px[(y-top)*width+x-left]=dx_scratch.train[y];
        /* Only the left bar overlaps the passing carriage. A score
         * update can reuse the other pixels for the entire exposure. */
        for(;y<end;y++)
            sa_backing[SA_PIXELS+(y-SA_PLATFORM_BOTTOM)*240+x]=
                sa_draw.paving?sa_dim_pixel(sa_shade[0],dx_scratch.train[y]):dx_scratch.train[y];
    }
    /* The glow's entire 53-pixel span fits the last group. */
    if(b==3)dx_glow_rows(188-left,59,26,55,0xf5752a,31+p->meter[3]/3,width);
}
