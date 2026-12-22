/* SPDX-License-Identifier: GPL-3.0-only */
/* Keep surface details in the same inks as the scene, including during
 * a filter sweep. Work in object coordinates so the grain travels with
 * its owner. Don't sample another row of the strip for a shadow. */
static int sa_visible(int y,int h)
{
    return y+cv_oy<(int)cv_h && y+cv_oy+h>0;
}
static __attribute__((noinline)) void sa_wash(int x,int y,int w,int h,int ink,int alpha)
{
    int32_t box[]={x,y,x+w-1,y+h-1};
    if(!hd__clip(box))return;
    hd_src_t src=hd_src(sa.ink[ink]);
    for(int j=box[1];j<=box[3];j++) {
        uint16_t *p=hd__at(box[0],j);
        for(int i=box[0];i<=box[2];i++) hd__pp(p++,&src,alpha);
    }
}
/* Short cuts in varnish, stone or cast paint. Restrict each cut to the
 * face that owns it. The dark lip catches a narrow line of stray light. */
static void sa_scuff(int x,int y,int w,int h,int count,int length,int ink)
{
    if(!sa_visible(y,h)) return;
    for(int i=0;i<count;i++) {
        unsigned n=sg_roll(71*w+43*h+i);
        int a=n%w,b=(n>>12)%h;
        if((unsigned)(y+b+cv_oy)>=cv_h) continue;
        int end=a+1+(n>>20)%length;
        for(int k=a;k<end && k<w;k++)
            hd_blend(x+k,y+b,sa.ink[(n&512)?ink:SI],36+(n>>26));
    }
}
/* Elliptical contact patches and cast shadows. */
static void sa_shadow(int x,int y,int rx,int ry)
{
    if(!sa_visible(y-ry,ry*2+1)) return;
    for(int i=-ry;i<=ry;i++) {
        if((unsigned)(y+i+cv_oy)>=cv_h) continue;
        int a=rx-rx*i*i/(ry*ry+ry);
        sa_wash(x-a,y+i,2*a+1,1,SI,i==0?178:114);
    }
}
/* Radii in thirty-seconds of a turn, starting at twelve o'clock. */
static int sa_rad(unsigned phase,int radius)
{
    static const int8_t table[]={0,12,24,36,45,53,59,63,64,63,59,53,45,36,24,12,
                                0,-12,-24,-36,-45,-53,-59,-63,-64,-63,-59,-53,-45,-36,-24,-12};
    int v=table[phase&31]*radius;
    return (v+(v<0?-32:32))/64;
}
static void sa_arc(int x,int y,int r,int start,int n,int c)
{
    if(!sa_visible(y-r,2*r+1)) return;
    int a=x+sa_rad(start,r),b=y-sa_rad(start+8,r);
    for(int i=1;i<=n;i++) {
        int u=x+sa_rad(start+i,r),v=y-sa_rad(start+i+8,r);
        sa_line(a,b,u,v,c);a=u;b=v;
    }
}
static void sa_screw(int x,int y)
{
    SA_TILES(x-2,y-2,
        0,1,5,3,SI,  1,0,3,5,SI,  1,1,3,3,SI_SLATE,
        1,1,2,1,SI_FOG);
    sa_line(x-1,y+1,x+1,y-1,SI);sa_tile(x+1,y+1,1,1,SI_LILAC);
}
/* Soft diagonal bands in polished glass. */
static void sa_glass(int x,int y,int w,int h,int c)
{
    if(!sa_visible(y,h)) return;
    for(int j=0;j<h;j++) {
        if((unsigned)(y+j+cv_oy)>=cv_h) continue;
        int a=w*2/3-j/2;
        for(int k=0;k<6;k++) if(k!=2 && a+k>=0 && a+k<w)
            hd_blend(x+a+k,y+j,sa.ink[c],k==0?94:k<3?60:33);
    }
    sa_wash(x,y,w,1,SI,102);
    sa_wash(x,y+1,1,h-1,SI,71);
    sa_wash(x,y+h-1,w,1,c,58);
}
