/* SPDX-License-Identifier: GPL-3.0-only */
/* Cache the opaque middle of each cut, without its shadow, veneer of
 * broth or highlight. Those layers belong to the current position.
 * The cache can only borrow the hole between the last compressed strip
 * and the rim. A draw that does not fit still uses the original art. */
static struct {
    uint16_t at;
    int8_t radius,tilt;
} sa_cut[DS_PIECES];

static int sa_cut_stamp(unsigned k,uint16_t *dst,unsigned space)
{
    /* Every angle fits within the horizontal margin. Let an unusually
     * tall pose fall through to the live painter at either boundary. */
    for(unsigned j=0;j<SA_ROWS;j++)memset(cv_px+240*j,0,54*2);
    const DsPiece *part=ds_pieces+k;
    ds_opaque(k,DS_CX,DS_CY,part->r,part->a);
    unsigned used=0;
    for(unsigned j=0;j<SA_ROWS;j++) {
        const uint16_t *row=cv_px+j*240;
        for(unsigned i=0;i<54;) {
            if(!row[i]) { ++i; continue; }
            unsigned start=i++;
            while(i<54 && row[i])++i;
            unsigned n=i-start;
            if(used+2+n>=space || !j || j==SA_ROWS-1 || !start || i==54)return 0;
            dst[used++]=n;
            dst[used++]=(j<<8)|start;
            memcpy(dst+used,row+start,n*2);
            used+=n;
        }
    }
    dst[used]=0;
    return 1;
}

static void sa_prepare_food(Dx *p)
{
    ds_prepare(p);
    if(sa_draw.make) {
        memset(sa_cut,0,sizeof sa_cut);
        return;
    }
    dx_canvas=cv_px;
    dx_strip(p,0,SA_ROWS);
    unsigned pos=(sa_plate_offset[SA_BANDS]+1)/2;
    unsigned baked=0;
    /* The front rows have the biggest cross sections. Alternate their
     * two materials, then spend remaining space on the smaller cuts. */
    for(unsigned i=0;i<DS_PIECES;i++) {
        unsigned k=(i>>1)+(i&1?8:0);
        DsPiece *piece=ds_pieces+k;
        unsigned r=piece->r;
        unsigned size=2*r*r+13*r+48;
        if(!r || pos+size>sa_plate_limit/2) {
            sa_cut[k].radius=0;
            continue;
        }
        uint16_t *dst=sa_backing+pos;
        if(sa_cut[k].at!=pos || (sa_cut[k].radius!=piece->r && sa_cut[k].radius!=-piece->r)
           || sa_cut[k].tilt!=piece->a) {
            sa_cut[k].radius=0;
            /* Bound rebuild work during a rapid turn of the knob. */
            if(baked<2) {
                ++baked;
                sa_cut[k].at=pos;
                sa_cut[k].tilt=piece->a;
                sa_cut[k].radius=sa_cut_stamp(k,dst,size)?piece->r:-piece->r;
            }
        }
        if(sa_cut[k].radius>0)piece->runs=dst;
        pos+=size;
    }
}
