/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef SIGNE_DI_DRAW_H
#define SIGNE_DI_DRAW_H
#include <stdint.h>
typedef struct {
 int v[5],t,hit,focus,y0,y1,deer,stride,meter[4],mute;
 /* Each visitor can arrive or leave independently. Zero asks for the
  * settled pose. Positive runs 1..128 in, negative -1..-128 out. */
 int animal[4],playing,road,pass;
} Dx;
/* The complete image is also the two calls PLATE then ACTION. Static
 * detail can be retained while traffic, wildlife and meters advance. */
enum { DX_ALL, DX_PLATE, DX_ACTION };
static int dx_still(const Dx *s){return s->pass!=DX_ACTION;}
static int dx_live(const Dx *s){return s->pass!=DX_PLATE;}
static int dx_y0,dx_y1=240;
/* A narrow window needs its own columns only. Anything a scene writes
 * beside them without the shapes below is discarded by the caller. */
static int dx_x0,dx_x1=240;
#ifdef DX_RGB565
/* Bind the caller's current strip. Store the LCD's byte order so the
 * last pixel can go straight out without a conversion pass. */
typedef uint16_t DxPixel;
static DxPixel *dx_canvas;
/* Firmware uses -Oz. Keep the address and color arithmetic inside the
 * scan loops, even when the optimizer would prefer a call per pixel. */
#define DX_INLINE static inline __attribute__((always_inline))
DX_INLINE DxPixel *dx_row(int y) { return dx_canvas+240*(y-dx_y0); }
DX_INLINE DxPixel dx_swap(DxPixel v) { return (v>>8)|(v<<8); }
DX_INLINE DxPixel dx_ink(uint32_t c) {
 return dx_swap(((c>>8)&0xf800u)|((c>>5)&0x7e0u)|((c>>3)&31u));
}
/* The LCD sends the high byte first. Repeat that word and the
 * split green field joins across the middle. Separate red, green
 * and blue by five guard bits each. The shifted products fit in
 * 32 bits, with no byte reversal in either half of the blend. */
enum { DX_FIELDS=(31u<<3)|(63u<<13)|(31u<<24),
       DX_ROUND_565=(16u<<1)|(16u<<11)|(16u<<22) };
DX_INLINE uint32_t dx_spread(DxPixel v){
 uint32_t c=v;
 return ((c|(c<<16))&DX_FIELDS)>>2;
}
DX_INLINE DxPixel dx_pack(uint32_t sum){
 uint32_t v=(sum>>3)&DX_FIELDS;
 return v|(v>>16);
}
DX_INLINE DxPixel dx_blend(DxPixel old,DxPixel ink,int opacity){
 /* Five-bit opacity leaves enough space for the three products in one
  * register. Round to nearest in each channel before packing the word. */
 if(opacity>=252)return ink;
 if(opacity<4)return old;
 unsigned a=(opacity+4)>>3;
 uint32_t x=dx_spread(old),b=dx_spread(ink);
 return dx_pack((x<<5)+(b-x)*a+DX_ROUND_565);
}
#undef DX_INLINE
#else
/* High precision reference. Only the comparison harness uses this RAM. */
typedef uint32_t DxPixel;
static DxPixel dx_pixels[240*240];
static inline DxPixel *dx_row(int y) { return dx_pixels+240*y; }
static inline DxPixel dx_ink(uint32_t c) { return c; }
#define dx_blend dx_mix
#endif
/* A train column is copied out before painting its light. The two
 * operations never nest, so the glow can reuse the column storage. */
static union {
 DxPixel train[267];
 uint16_t square[240];
} dx_scratch;
/* Save the near edge from a clean plate, paint behind it and put the
 * edge back. Only the tent flaps, the lip of the pot and the trunk
 * need this. Firmware lends unused space at the far end of the plate.
 * The independent renderer can receive all 240 rows in one request. */
#ifndef DX_MASK
enum { DX_MASK_PIXELS=18000 };
static DxPixel dx_edge_memory[DX_MASK_PIXELS];
#define DX_MASK dx_edge_memory
#endif
static void dx_edge(int put,int *at,int y,int x,int n){
 if(n<=0 || *at+n>DX_MASK_PIXELS)return;
 DxPixel *row=dx_row(y)+x,*stash=DX_MASK+*at;
 *at+=n;
 if(put)__builtin_memcpy(row,stash,n*sizeof *row);
 else __builtin_memcpy(stash,row,n*sizeof *row);
}
static int dx_clamp(int x,int lo,int hi){return x<lo?lo:(x>hi?hi:x);}
static int dx_clip(int y,int h){return h>0&&y<dx_y1&&y+h>dx_y0;}
/* Half extents around a centre that can reach the window. */
static int dx_near(int x,int rx){return x+rx>=dx_x0&&x-rx<dx_x1;}
static uint32_t dx_rand(uint32_t x){
 x=(x^(x>>16))*0x7feb352du;
 x=(x^(x>>15))*0x846ca68bu;
 return x^(x>>16);
}
static int dx_wave(int t){
 static const int8_t wave[64]={0,12,25,37,49,60,71,81,90,98,106,112,117,122,125,126,127,126,125,122,117,112,106,98,90,81,71,60,49,37,25,12,0,-12,-25,-37,-49,-60,-71,-81,-90,-98,-106,-112,-117,-122,-125,-126,-127,-126,-125,-122,-117,-112,-106,-98,-90,-81,-71,-60,-49,-37,-25,-12};
 return wave[t&63];
}
static uint32_t dx_mix(uint32_t a,uint32_t b,int alpha){
 if(alpha<=0)return a;
 if(alpha>=255)return b;
 unsigned v=alpha,w=255-v;
 /* Each product plus rounding fits a halfword. Multiply red
  * and blue together. Keep the green result in the middle byte. */
 const uint32_t mask=0xff00ffu;
 uint32_t rb=(a&mask)*w+(b&mask)*v+0x7f007fu;
 uint32_t g=((a>>8)&255)*w+((b>>8)&255)*v+127;
 rb+=0x10001u+((rb>>8)&mask);
 return ((rb>>8)&mask)|((g+1+(g>>8))&0xff00u);
}
/* The firmware moves its shelf from the middle of a long drawing. */
#ifndef DX_POLL
#define DX_POLL()
#endif
static void dx_px(int x,int y,uint32_t c){
 if(x>=dx_x0&&x<dx_x1&&y>=dx_y0&&y<dx_y1)dx_row(y)[x]=dx_ink(c);
}
static void dx_wash(int x,int y,int w,int h,uint32_t c,int alpha){
 DX_POLL();
 int b=y+h,r=x+w;
 if(y<dx_y0)y=dx_y0;
 if(x<dx_x0)x=dx_x0;
 if(b>dx_y1)b=dx_y1;
 if(r>dx_x1)r=dx_x1;
 if(r<=x||b<=y||alpha<1)return;
 DxPixel ink=dx_ink(c);
 /* Most spans are opaque. For a veil the ink and its weight are
  * constant over all its rows. Keep them out of the inner loop. */
#ifdef DX_RGB565
 if(alpha<4)return;
 if(alpha<252){
  unsigned a=(alpha+4)>>3,base=dx_spread(ink)*a+DX_ROUND_565;
  for(int j=y;j<b;j++){
   DxPixel *p=dx_row(j);
   for(int i=x;i<r;i++)p[i]=dx_pack(dx_spread(p[i])*(32-a)+base);
  }
  return;
 }
#else
 if(alpha<255){
  for(int j=y;j<b;j++){
   DxPixel *p=dx_row(j);
   for(int i=x;i<r;i++)p[i]=dx_blend(p[i],ink,alpha);
  }
  return;
 }
#endif
 for(int j=y;j<b;j++){
  DxPixel *p=dx_row(j);
  for(int i=x;i<r;i++)p[i]=ink;
 }
}
/* Opaque stamps dominate the scenery. Do not enter the compositing
 * loop for a stroke, an etched mark or a single pixel. */
static void dx_rect(int x,int y,int w,int h,uint32_t c){
 int end=y+h,right=x+w;
 if(y<dx_y0)y=dx_y0;
 if(end>dx_y1)end=dx_y1;
 if(x<dx_x0)x=dx_x0;
 if(right>dx_x1)right=dx_x1;
 if(y>=end || x>=right)return;
 DxPixel ink=dx_ink(c);
 for(;y<end;y++){
  DxPixel *p=dx_row(y);
  for(int i=x;i<right;i++)p[i]=ink;
 }
}
/* The short horizontal strokes in the surf and on the platform have
 * a known colour. Pass the LCD word in the fourth argument register. */
static void dx_dash(int x,int y,int w,DxPixel ink){
 if(y<dx_y0||y>=dx_y1)return;
 int right=x+w;
 if(x<dx_x0)x=dx_x0;
 if(right>dx_x1)right=dx_x1;
 DxPixel *p=dx_row(y);
 for(;x<right;x++)p[x]=ink;
}
static inline __attribute__((always_inline)) void dx_box(int x,int y,int w,int h,uint32_t c){
 if(__builtin_constant_p(h) && h==1 && __builtin_constant_p(c))dx_dash(x,y,w,dx_ink(c));
 else dx_rect(x,y,w,h,c);
}
static void dx_line(int x0,int y0,int x1,int y1,uint32_t c){
 if((y0<dx_y0&&y1<dx_y0)||(y0>=dx_y1&&y1>=dx_y1)||
    (x0<dx_x0&&x1<dx_x0)||(x0>=dx_x1&&x1>=dx_x1))return;
 int sx=x0<x1?1:-1,sy=y0<y1?1:-1,xx=(x1-x0)*sx,yy=(y0-y1)*sy,e=xx+yy;
 DxPixel ink=dx_ink(c);
#ifdef DX_RGB565
 /* A stroke wholly inside the strip cannot leave it. Walk the
  * longer axis once, taking a diagonal on the same ties as below.
  * This keeps the clip and the row address out of the pixel loop. */
 if((unsigned)(x0-dx_x0)<(unsigned)(dx_x1-dx_x0) &&
    (unsigned)(x1-dx_x0)<(unsigned)(dx_x1-dx_x0) &&
    (unsigned)(y0-dx_y0)<(unsigned)(dx_y1-dx_y0) &&
    (unsigned)(y1-dx_y0)<(unsigned)(dx_y1-dx_y0)){
  int flat=xx>=-yy,major=flat?xx:-yy,minor=flat?-yy:xx;
  int step=flat?sx:sy*240,turn=flat?sy*240:sx;
  DxPixel *p=dx_row(y0)+x0;
  int error=major/2;
  *p=ink;
  for(int n=0;n<major;n++){
   error+=minor;
   if(error>=major){error-=major;p+=step+turn;}
   else p+=step;
   *p=ink;
  }
  return;
 }
#endif
 for(;;){
  if(x0>=dx_x0 && x0<dx_x1 && (unsigned)(y0-dx_y0)<(unsigned)(dx_y1-dx_y0))
   dx_row(y0)[x0]=ink;
  if(x0==x1&&y0==y1)break;
  int de=2*e;
  if(de>=yy){e+=yy;x0+=sx;}
  if(de<=xx){e+=xx;y0+=sy;}
 }
}
static void dx_grad(int x,int y,int w,int h,uint32_t a,uint32_t b){
 if(!dx_clip(y,h)||w<1)return;
 DX_POLL();
 static const int8_t k[16]={-4,0,-3,1,2,-2,3,-1,-3,1,-4,0,3,-1,2,-2};
 int bottom=dx_clamp(y+h,dx_y0,dx_y1),r=dx_clamp(x+w,dx_x0,dx_x1);
 x=dx_clamp(x,dx_x0,dx_x1);
 if(x>=r)return;
 for(int j=dx_clamp(y,dx_y0,dx_y1);j<bottom;j++){
  int f=h>1?(j-y)*255/(h-1):0;
  DxPixel colors[4];
  for(int i=0;i<4;i++)colors[i]=dx_ink(dx_mix(a,b,f+k[(j&3)*4+i]));
  DxPixel *p=dx_row(j);
  for(int i=x;i<r;i++)p[i]=colors[i&3];
 }
}
static int dx_root(unsigned v){
 unsigned a=0,b=1u<<(30-(__builtin_clz(v|1u)&~1));
 while(b){
  if(v>=a+b){v-=a+b;a=(a>>1)+b;}else a>>=1;
  b>>=2;
 }
 return (int)a;
}
static int dx_rad(int xr,int yr,int d){
 if(d>yr||d< -yr)return -1;
 if(!yr)return xr;
 /* Each radius fits in one byte. The product stays below 2^32. */
 return dx_root((unsigned)xr*xr*(yr*yr-d*d)/(yr*yr));
}
static void dx_shade(int x,int y,int rx,int ry,uint32_t c,int alpha){
 if(rx<0||ry<0||!dx_near(x,rx)||!dx_clip(y-ry,ry*2+1))return;
 /* Starting at the equator, the span can only get narrower.
  * Keep w*w*ry*ry <= rx*rx*(ry*ry-d*d). With byte radii both
  * sides fit in one word. */
 unsigned xx=rx*rx,yy=ry*ry;
 int w=rx,from=y-dx_y0,to=dx_y1-y-1;
 int a=from<0?-from:to<0?-to:0,b=to>from?to:from;
 if(b>ry)b=ry;
 for(int d=a;d<=b;d++){
  unsigned span=xx*(yy-d*d);
  while(w*w*yy>span)w--;
  if(d<=to)dx_wash(x-w,y+d,2*w+1,1,c,alpha);
  if(d && d<=from)dx_wash(x-w,y-d,2*w+1,1,c,alpha);
 }
}
static void dx_oval(int x,int y,int rx,int ry,uint32_t c){dx_shade(x,y,rx,ry,c,255);}
static void dx_disc(int x,int y,int r,uint32_t c){dx_oval(x,y,r,r,c);}
static void dx_ring(int x,int y,int rx,int ry,uint32_t c){
 if(rx<1||ry<1){dx_oval(x,y,rx,ry,c);return;}
 if(!dx_near(x,rx)||!dx_clip(y-ry,ry*2+1))return;
 int bottom=dx_clamp(y+ry+1,dx_y0,dx_y1);
 for(int j=dx_clamp(y-ry,dx_y0,dx_y1);j<bottom;j++){
  int w=dx_rad(rx,ry,j-y),h=dx_rad(rx-1,ry-1,j-y);
  dx_box(x-w,j,w-h,1,c);dx_box(x+h+1,j,w-h,1,c);
 }
}
static void dx_tilt(int x,int y,int rx,int ry,int delta,uint32_t c){
 int extent=ry+(delta<0?-delta:delta);
 if(!dx_clip(y-extent,extent*2+1))return;
 if(rx<=0||!delta){dx_oval(x,y,rx,ry,c);return;}
 for(int i=dx_clamp(x-rx,dx_x0,dx_x1);i<=x+rx&&i<dx_x1;i++){
  int h=dx_rad(ry,rx,i-x),m=(i-x)*delta;
  dx_box(i,y+(m+(m<0?-rx/2:rx/2))/rx-h,1,h*2+1,c);
 }
}
static void dx_poly(const int *xy,int n,uint32_t c){
 if(n<3||n>12)return;
 int ya=xy[1],yb=ya,xa=xy[0],xb=xa;
 for(int k=1;k<n;k++){
  int xx=xy[k*2],yy=xy[k*2+1];
  if(xx<xa)xa=xx;
  if(xx>xb)xb=xx;
  if(yy<ya)ya=yy;
  if(yy>yb)yb=yy;
 }
 if(ya>=dx_y1||yb<dx_y0||xa>=dx_x1||xb<dx_x0)return;
 DX_POLL();
 ya=dx_clamp(ya,dx_y0,dx_y1);yb=dx_clamp(yb,dx_y0,dx_y1);
 for(int y=ya;y<yb;y++){
  int p[12],m=0;
  for(int i=0,j=2*n-2;i<2*n;j=i,i+=2){
   int xi=xy[i],yi=xy[i+1],xj=xy[j],yj=xy[j+1];
   if((yi<=y)==(yj<=y))continue;
   int x=xi+(xj-xi)*(y-yi)/(yj-yi),k=m++;
   while(k&&x<p[k-1]){p[k]=p[k-1];--k;}
   p[k]=x;
  }
  for(int i=1;i<m;i+=2)dx_box(p[i-1],y,p[i]-p[i-1]+1,1,c);
 }
 for(int i=0,j=2*n-2;i<2*n;j=i,i+=2)dx_line(xy[i],xy[i+1],xy[j],xy[j+1],c);
}
static void dx_quad(int x1,int y1,int x2,int y2,int x3,int y3,int x4,int y4,uint32_t c){
 dx_poly((int[]){x1,y1,x2,y2,x3,y3,x4,y4},4,c);
}
#ifdef DX_RGB565
/* Lay out the visible half of the falloff once. A clipped glow
 * can visit the row in either direction, including both ends of
 * a narrow carriage slice. Only walk the occupied part of the row. */
static __attribute__((noinline)) void dx_glow_span(DxPixel *row,const uint8_t *weight,
                                                   int n,uint32_t ink,int dir){
 /* The glow's colour is constant across the span. Interpolate back
  * toward each pixel by its remaining weight, in unsigned arithmetic. */
 uint32_t base=(ink<<5)+DX_ROUND_565;
 for(int i=0;i<n;i++){
  unsigned v=weight[i*dir],src=dx_spread(row[i]);
  row[i]=dx_pack(base+(src-ink)*v);
 }
}
#endif
static void dx_glow_rows(int x,int y,int rx,int ry,uint32_t c,int alpha,int stride){
 if(alpha<=0||!dx_clip(y-ry,ry*2+1))return;
 DX_POLL();
 int bottom=dx_clamp(y+ry+1,dx_y0,dx_y1);
 int limit=stride<dx_x1?stride:dx_x1;
 int start=dx_clamp(x-rx,dx_x0,limit),end=dx_clamp(x+rx+1,dx_x0,limit);
 if(start>=end)return;
 /* Positive distance times this reciprocal gives the exact quotient
  * after the shift for all radii here. Pay for one divide per glow. */
 unsigned slope=((1u<<28)+rx-1)/rx;
 DxPixel ink=dx_ink(c);
#ifdef DX_RGB565
 /* A horizontal distance has the same square in every row. Distances
  * below rx give b <= 255. Start at the near edge of the clip so an
  * off-screen centre still needs at most one screen width. */
 int first=x<start?start-x:x>=end?1+x-end:0;
 int last=x-start>=end-x?x-start+1:end-x;
 if(last>rx)last=rx;
 for(int k=first;k<last;k++) {
  unsigned b=(k*slope)>>20;
  dx_scratch.square[k-first]=b*b;
 }
#endif
 int top=dx_clamp(y-ry,dx_y0,dx_y1);
 for(int j=top;j<bottom;j++){
  int a=(j-y)*256/ry;
  DxPixel *row=dx_row(dx_y0)+(j-dx_y0)*stride;
#ifdef DX_RGB565
  int other=2*y-j;
  if(other>=top && other<j)continue;
  DxPixel *pair=other>j && other<bottom?row+(other-j)*stride:0;
  uint8_t weight[240];
  int i=first;
  for(;i<last;i++){
   int v=256-((a*a+dx_scratch.square[i-first])>>8);
   if(v<=0)break;
   unsigned w=(((unsigned)alpha*v*v>>16)+4)>>3;
   if(!w)break;
   weight[i-first]=32-(w>32?32:w);
  }
  if(i==first)continue;
  uint32_t spread=dx_spread(ink);
  int left=x+1-i>start?x+1-i:start,right=x+i<end?x+i:end;
  int count=(x<end?x:end)-left;
  int forward=right-(x+first);
  if(count>0) {
   const uint8_t *fall=weight+(x-left-first);
   dx_glow_span(row+left,fall,count,spread,-1);
   if(pair)dx_glow_span(pair+left,fall,count,spread,-1);
  }
  if(forward>0){
   dx_glow_span(row+(x+first),weight,forward,spread,1);
   if(pair)dx_glow_span(pair+(x+first),weight,forward,spread,1);
  }
#else
  for(int i=start;i<end;i++){
   int b=((unsigned)(i>=x?i-x:x-i)*slope)>>20;
   int v=256-((a*a+b*b)>>8);
   if(v>0){
    DxPixel *p=row+i;
    *p=dx_blend(*p,ink,(unsigned)alpha*v*v>>16);
   }
  }
#endif
 }
}
static void dx_glow(int x,int y,int rx,int ry,uint32_t c,int alpha){
 if(rx<1||ry<1)dx_shade(x,y,rx,ry,c,alpha);
 else dx_glow_rows(x,y,rx,ry,c,alpha,240);
}
static void dx_clock(Dx *s,int t,int focus){
 s->t=t&4095;s->hit=dx_clamp(127-4*(t&63),0,127);s->focus=focus;
}
/* A rectangle's width doubles as its opcode. Reserve the top eight
 * values for the other strokes. The LCD keeps two bytes per ink,
 * the full-precision renderer keeps three. */
#ifdef DX_RGB565
#define DX_COLOUR(c) (((c)>>16)&248)|(((c)>>13)&7), (((c)>>5)&224)|(((c)>>3)&31)
#else
#define DX_COLOUR(c) (c)>>16,((c)>>8)&255,(c)&255
#endif
static void dx_strokes(int u,int v,const uint8_t *p)
{
    while(*p){
        int op=*p,x=u+p[1],y=v+p[2],a=op;
        p+=3;
        if(op>=248) {
            a=*p++;
            op-=246;
        } else op=1;
        int b=*p++;
#ifdef DX_RGB565
        unsigned ink=(p[0]<<8)|p[1];
        uint32_t c=((ink&0xf800)<<8)|((ink&0x7e0)<<5)|((ink&31)<<3);
        p+=2;
#else
        uint32_t c=(p[0]<<16)|(p[1]<<8)|p[2];
        p+=3;
#endif
        switch(op){
        case 1: dx_box(x,y,a,b,c);break;
        case 2: dx_line(x,y,u+a,v+b,c);break;
        case 3: dx_oval(x,y,a,b,c);break;
        case 4: dx_quad(x,y,u+a,v+b,u+p[0],v+p[1],u+p[2],v+p[3],c);p+=4;break;
        case 5: dx_tilt(x,y,a,b,*p++-128,c);break;
        case 6: dx_glow(x,y,a,b,c,*p++);break;
        case 7: dx_ring(x,y,a,b,c);break;
        case 8: dx_wash(x,y,a,b,c,*p++);break;
        case 9: dx_shade(x,y,a,b,c,*p++);break;
        }
    }
}
#define DX_DATA(t,x,y,a,b,c) 246+(t),x,y,a,b,DX_COLOUR(c)
#define DX_WIDTH(w) ((w)+0*sizeof(char[(w)>0 && (w)<248?1:-1]))
#define DX_BOX(x,y,w,h,c) DX_WIDTH(w),x,y,h,DX_COLOUR(c)
#define DX_LINE(x,y,a,b,c) DX_DATA(2,x,y,a,b,c)
#define DX_OVAL(x,y,w,h,c) DX_DATA(3,x,y,w,h,c)
#define DX_QUAD(x,y,a,b,u,v,r,s,c) DX_DATA(4,x,y,a,b,c),u,v,r,s
#define DX_TILT(x,y,w,h,d,c) DX_DATA(5,x,y,w,h,c),128+(d)
#define DX_GLOW(x,y,w,h,c,g) DX_DATA(6,x,y,w,h,c),g
#define DX_RING(x,y,w,h,c) DX_DATA(7,x,y,w,h,c)
#define DX_WASH(x,y,w,h,c,g) DX_DATA(8,x,y,w,h,c),g
#define DX_SHADE(x,y,w,h,c,g) DX_DATA(9,x,y,w,h,c),g
#define DX_PX(x,y,c) DX_BOX(x,y,1,1,c)
#define DX_DISC(x,y,r,c) DX_OVAL(x,y,r,r,c)
#define DX_PAINT(x,y,...) do { static const uint8_t strokes[]={__VA_ARGS__,0}; \
    dx_strokes((x),(y),strokes); } while(0)

static void dx_strip(Dx *s,int y,int h){
 s->y0=dx_y0=y;s->y1=dx_y1=y+h;
}
static uint32_t dx_rgba(unsigned r,unsigned g,unsigned b){
 return 0xff000000u|((b<<3|b>>2)<<16)|((g<<2|g>>4)<<8)|(r<<3|r>>2);
}
#ifndef DX_RGB565
static uint32_t *dx_output(void){
 for(int i=0;i<240*240;i++){
  uint32_t v=dx_pixels[i];
  dx_pixels[i]=dx_rgba((v>>19)&31,(v>>10)&63,(v>>3)&31);
 }
 return dx_pixels;
}
#endif
#endif
