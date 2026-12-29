/* SPDX-License-Identifier: GPL-3.0-only */
/* Editable art for the fixed part of Downshore's fire. From this directory:
 *   cc -O2 fire.c -o /tmp/downshore-fire && /tmp/downshore-fire
 * The output replaces the two runs and coal list in scene.h. Match the
 * offset of each first run in hdsea_fire. If changing the footprint of
 * the fire, revisit its clipped shadow and the driftwood in front. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../preview/draw.h"
#include "scene.h"

/* Colours above RGB24 label pixels whose light changes during play. */
enum { GLINT=0x2000001, COAL=0x3000000, CLEAR=0x4000000, N=240*240 };
static DxPixel bed[N],ring[N];

static void stones(int near)
{
    for(int i=0;i<8;i++){
        uint32_t k=dx_rand(144+i+near*33);
        int angle=34+near*32+i*4;
        int x=160+dx_wave(angle+16)*24/127;
        int y=185+dx_wave(angle)*7/127;
        int r=5+k%3,h=3+(k>>6)%3;
        int d=x<160?1:-1;
        if(!dx_clip(y-h,2*h+4))continue;
        HDSEA_OVAL(x,y+2,r+1,h+1,HDSEA_INK);
        HDSEA_OVAL(x-1,y,r,h,0x39314b);
        HDSEA_OVAL(x+d,y-1,r-2,h-1,0x6f5461);
        dx_line(x-r+1,y,x-2,y-h+1,0x827082);
        dx_line(x-2,y-h+1,x+r-2,y-h+2,0xc38561);
        dx_box(x+d,y-h+1,2,1,GLINT);
        dx_px(x+d*(r-1),y-1,HDSEA_AMBER);
        dx_box(x-r/2,y+1,3,1,0x554255);
        if(k&2)dx_px(x-1,y-2,0xa88479);
    }
}

static void paint(void)
{
    for(int i=0;i<N;i++)dx_pixels[i]=CLEAR;
    HDSEA_OVAL(160,185,25,8,HDSEA_INK);
    stones(0);
    HDSEA_OVAL(160,185,20,5,0x9b2f23);
    for(int i=0;i<69;i++){
        uint32_t k=dx_rand(i+930);
        int a=143+k%35,b=181+(k>>6)%9;
        uint32_t c=COAL+i;
        dx_box(a,b,1+(k>>16)%4,1+(k&1),c);
    }
    /* A crossed pair of blackened sticks, orange fissures below. */
    for(int i=0;i<2;i++) {
        int y=178+i*9,u=187-i*9;
        for(int j=-2;j<=2;j++)
            hdsea_stroke(145,y+j,175,u+j,j==-2?dx_ink(HDSEA_RUST):j==2?dx_ink(0xf64415):dx_ink(HDSEA_INK));
        for(int j=0;j<13;j++){
            int a=145+j*2,b=y+j*(u-y)/14;
            dx_px(a,b+1,j%3?HDSEA_PLUM:0xff5921);
            dx_line(a,b-1,a+1,b-2,j%3?0x572936:HDSEA_CORAL);
        }
    }
    memcpy(bed,dx_pixels,sizeof bed);
    for(int i=0;i<N;i++)dx_pixels[i]=CLEAR;
    DX_PAINT(0,0,
        DX_LINE(145,187,155,183,HDSEA_INK),DX_LINE(146,187,155,184,HDSEA_NIGHT),
        DX_LINE(147,185,153,183,0xe45421), DX_LINE(163,184,175,187,HDSEA_INK),
        DX_LINE(165,183,175,186,HDSEA_PLUM),DX_LINE(166,185,175,188,HDSEA_NIGHT),
        DX_BOX(170,184,2,1,HDSEA_AMBER), DX_BOX(151,185,2,1,HDSEA_CORAL));
    stones(1);
    memcpy(ring,dx_pixels,sizeof ring);
}

/* Find the shortest sequence of runs. Where the front stones hide
 * the bed, either a gap or the adjacent colour will do. Among equal
 * sizes favour fewer painted runs and then a shorter first step. */
enum { HIDDEN=-1, GAP=0, LONG=1, HOT=2 };
static int index_of(DxPixel c)
{
    if(c==GLINT)return HOT;
    if(c>=COAL)return GAP;
    for(unsigned j=0;j<sizeof hdsea_inks/sizeof *hdsea_inks;j++)
        if(c==hdsea_inks[j])return 3+j;
    fprintf(stderr,"Add 0x%06x to hdsea_inks\n",c);
    return -1;
}
static int length(int op) { return (1+(op&7))*((op>>3)==LONG?25:1); }
static void encode(const char *name,const DxPixel *layer)
{
    static int color[N],op[N],cost[N+1];
    int a=N,z=0;
    for(int i=0;i<N;i++) {
        color[i]=layer==bed && ring[i]!=CLEAR?HIDDEN:index_of(layer[i]);
        assert((color[i]>=0 || (layer==bed && ring[i]!=CLEAR)) && color[i]<32);
        if(color[i]>0){if(i<a)a=i;z=i+1;}
    }
    assert(a<z);
    cost[z]=0;
    for(int i=z-1;i>=a;i--){
        int c=HIDDEN;
        cost[i]=0x7fffffff;
        for(int j=1;j<=200 && i+j<=z;j++) {
            int next=color[i+j-1];
            if(next!=HIDDEN){
                if(c!=HIDDEN && c!=next)break;
                c=next;
            }
            if(j>8 && (c>0 || j%25))continue;
            int ink=j>8?LONG:c>0?c:GAP;
            /* One byte costs more than all the painted runs combined. */
            int score=cost[i+j]+N+(ink>=HOT);
            if(score>=cost[i])continue;
            cost[i]=score;
            op[i]=ink*8+(j>8?j/25:j)-1;
        }
    }
    printf("/* First pixel at %d*240+%d. */\nstatic const uint8_t hdsea_%s[]={",a/240,a%240,name);
    for(int i=a,k=0;i<z;k++) {
        int n=length(op[i]),c=op[i]>>3;
        if(c>=HOT)assert(i/240==(i+n-1)/240);
        for(int j=0;j<n;j++)assert(color[i+j]==HIDDEN || color[i+j]==(c==LONG?GAP:c));
        if(!(k%18))printf("\n    ");
        printf("%d,",op[i]);
        i+=n;
    }
    puts("\n};");
}

int main(void)
{
    paint();
    encode("bed",bed);
    encode("ring",ring);
    int visible[69]={0};
    for(int i=0;i<N;i++)
        if(bed[i]>=COAL && bed[i]<CLEAR && ring[i]==CLEAR)visible[bed[i]-COAL]=1;
    printf("static const uint8_t hdsea_coal[]={");
    for(int i=0;i<69;i++)if(visible[i])printf("%d,",i);
    puts("};");
}
