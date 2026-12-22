/* SPDX-License-Identifier: GPL-3.0-only */
/* Art studies. All input is explicit. No dependency on unit or product code. */
#include "draw.h"
#include "../porter/scene.h"
#include "../downshore/scene.h"
#include "../hudson/scene.h"
#include "../undercity/scene.h"
#include "../mixporter/scene.h"
#include "../mixdownshore/scene.h"
#include "../mixhudson/scene.h"
#include "../mixundercity/scene.h"
#include "../homeporter/scene.h"
#include "../homedownshore/scene.h"
#include "../homehudson/scene.h"
#include "../homeundercity/scene.h"
enum { DX_FX, DX_MIX, DX_HOME };
static void dx_paint_home(int scene,Dx *p) {
 switch(scene) {
 case 0:dx_homeporter(p);break;
 case 1:dx_homedownshore(p);break;
 case 2:dx_homehudson(p);break;
 case 3:dx_homeundercity(p);break;
 }
}
static void dx_paint_mix(int scene,Dx *p) {
 switch(scene) {
 case 0:dx_mixporter(p);break;
 case 1:dx_mixdownshore(p);break;
 case 2:dx_mixhudson(p);break;
 case 3:dx_mixundercity(p);break;
 }
}

static void dx_paint_fx(int scene,Dx *p) {
 switch(scene) {
 case 0:dx_porter(p);break;
 case 1:dx_downshore(p);break;
 case 2:dx_hudson(p);break;
 case 3:dx_undercity(p);break;
 }
}

/* Parameters describe the same instant on every strip. The caller owns
 * 240*h pixels in LCD byte order. Tint once, after both layers. */
static void dx_layers(int scene,int page,Dx *s,uint16_t *out,int y,int h)
{
#ifdef DX_RGB565
 dx_canvas=out;
#else
 (void)out;
#endif
 dx_strip(s,y,h);
 if(page==DX_HOME)dx_paint_home(scene,s);
 else if(page==DX_MIX)dx_paint_mix(scene,s);
 else dx_paint_fx(scene,s);
}
static int dx_filter_depth(int filter)
{
 int depth=filter<=63?63-filter:filter-64;
 return (depth*3+1)>>2;
}
static uint32_t dx_filter_ink(int filter)
{
 return filter<63?0x90351c:0x3291bd;
}
static void dx_paint(int scene,int page,Dx *s,uint16_t *out,int y,int h)
{
 dx_layers(scene,page,s,out,y,h);
 int filter=s->v[4];
 if(dx_live(s) && (filter<63||filter>64))
  dx_wash(0,y,240,h,dx_filter_ink(filter),dx_filter_depth(filter));
}
