/* SPDX-License-Identifier: GPL-3.0-only */
/* HUDSON. A spring under the hemlocks. All poses are functions of the
 * captured beat. A row may cross any strip without carrying drawing state. */

#include "../preview/cels.h"
/* A run holds length - 1 and a local ink. Ink 0 shows through. The first
 * byte of each row is its size. Shear lets an ear, a leaf or a tail sway
 * around its root without moving the feet. */
static void hu_cel(int x, int y, const uint8_t *row, const uint32_t *inks, int shear, int mirrored)
{
    int n=0;
    for (; *row; row+=*row, ++n, ++y) {
        if (!dx_clip(y,1)) continue;
        int a=x+shear*n/32;
        uint8_t runs[DX_RUNS];
        for (int i=0,count=dx_cel_row(row,runs); i<count; ++i) {
            int ink=runs[i]&15, run=(runs[i]>>4)+1;
            if (mirrored) a-=run;
            if (ink) dx_box(a,y,run,1,inks[ink-1]);
            if (!mirrored) a+=run;
        }
    }
}

/* Paired leaflets thin to one pixel as a frond bends. */
static void hu_fern(int x, int y, int reach, int h, const DxPixel *ink)
{
    if (!dx_clip(y-h-13,h+22)) return;
    int a=x,b=y;
    for (int i=1;i<=16;++i) {
        int u=x+reach*i*(i+4)/320;
        int v=y-h*i*(31-i)/240;
        dx_line_ink(a,b,u,v,ink[2]);
        if (i>2) {
            int w=1+(16-i)*h/64;
            for (int d=-1; d<=1; d+=2) {
                int p=u+d*w+reach/9, q=v-w/2+d*reach*i/94;
                dx_line_ink(u,v+1,p,q+1,ink[0]);
                dx_line_ink(u,v,p,q,ink[1+(d>0)]);
                dx_line_ink(u,v,p-d*(w/3),q-1,ink[2+(d>0)]);
            }
        }
        a=u;b=v;
    }
}

/* The fawn emerges from behind the hemlock. On the pickup it raises its
 * chin, then listens. Its hooves stay planted during the ear flick. */
static const uint32_t hu_fur[] = {
    0x0e0c20,0x241728,0x492432,0x743526,0x9b4d2b,0xc36829,
    0xea873c,0xffb641,0xffdf82,0xfffbd7,0xb88061,0xedc492,0xe56353
};
/* A leg has a broad upper section and a narrow cannon. In swing the
 * fore knee folds forward and the hock folds back. Keep the narrow rim
 * on screen-right whether the fawn is entering or turning away. */
static void hu_bone(int x,int y,int a,int b,int width,int end,int light)
{
    for (int j=0; j<width; ++j) {
        int c=j==width-1 ? (light ? 6:3) : (j ? (light?4:2) : (light?3:1));
        dx_line(x+j-width/2,y,a+j*end/width-end/2,b,hu_fur[c]);
    }
}

/* Measure in pixels left to the resting mark. During stance the change
 * in body position exactly cancels the change of hoof offset. During
 * swing the toes lift in an arc. The last four landings are staggered,
 * then the legs come to rest. The return uses diagonal pairs. */
static int hu_step(int distance,int leg,int leaving,int *lift)
{
    int phase=leaving ? ((leg==0 || leg==3)?2:0) : 3-leg;
    int step=leaving ? 28:24, last=14+phase*(step/4);
    int plant=phase*2, start=last-7;
    *lift=0;
    if (distance<=plant) return distance;
    if (distance<start) {
        int len=start-plant, p=distance-plant;
        *lift=1+16*p*(len-p)/(len*len);
        return distance-(last*p+len/2)/len;
    }
    int progress=(distance-start)%step;
    if (progress<=14) return progress-7;
    int p=progress-14, len=step-14;
    *lift=(leaving?24:19)*p*(len-p)/(len*len);
    return progress-7-(step*p+len/2)/len;
}

/* A sixteen-tick half-turn is one step around the shoulders. Keep
 * the supporting hooves down as the chest comes round to the viewer. */
static void hu_legs(int x,int y,int distance,int turn,int left)
{
    static const uint8_t rest[]={10,20,2,26};
    for (int i=0;i<4;++i) {
        int fore=i&1, near=i>=2, dir=left?-1:1;
        int foot=x+16+dir*((int)rest[i]-16);
        int floor=115+near*2;
        int joint=x+16+dir*(fore ? 5+4*near : -7-4*near);
        int lift=0;
        if (turn) {
            int pivot=x+16+((near^left)?-4:4);
            int p=dx_clamp(turn-((i*3)&7),0,9);
            foot+=(pivot-foot)*p/9;
            floor+=((fore?119:112)-floor)*p/9;
            lift=p*(9-p)/5;
            joint+=(pivot-joint)*turn/16;
        } else {
            foot+=hu_step(distance,i,left,&lift);
        }
        int toe=floor-lift;
        int top=y+13;
        int stifle=joint+dir*(fore?-1:1)*(16-turn)/16;
        int elbow=top+6-lift/3;
        int knee=(stifle+foot)/2+dir*(fore ? lift : -2-lift/2)*(16-turn)/16;
        int knuckle=(toe+elbow)/2-1;
        int bright=near || (turn>=10 && fore);
        dx_box(foot-2,floor,5,1,0x5d3d25);
        hu_bone(joint,top,stifle,elbow,fore?4:6,fore?2:4,bright);
        hu_bone(stifle,elbow,knee,knuckle,fore?3:4,2,bright);
        hu_bone(knee,knuckle,foot,toe-1,near?3:2,2,bright);
        dx_box(foot-1,toe-1,2,2,0x291622);
        dx_px(foot+dir,toe,0x181328);
    }
}

static void hu_deer(const Dx *s)
{
    if ((!s->deer && s->v[0]<20) || !dx_clip(61,65)) return;
    int t=s->t, u=s->stride;
    if ((s->deer>0 && u==0) || (s->deer<0 && u==127)) return;
    /* Body cels run from one flank through two three-quarter views to
     * the opposite flank. The left-facing drawing has its own light. */
    static const uint8_t fawn[]={
    4,252,96,209,4,252,96,209,4,252,196,218,5,99,170,151,25,5,99,139,
    83,115,9,111,24,73,176,72,57,103,207,10,64,88,71,7,70,70,54,21,
    207,15,32,133,113,10,70,12,37,8,10,119,9,12,53,207,12,16,128,81,
    154,21,22,69,69,37,101,115,13,0,21,83,8,91,239,103,6,195,132,213,
    115,14,97,5,85,91,94,53,10,53,22,12,194,83,207,13,0,117,167,195,
    53,10,21,3,37,83,145,9,12,97,81,147,173,69,81,101,89,22,8,10,
    10,97,155,89,155,81,89,81,83,178,10,246,81,106,68,129,81,117,133,10,
    11,246,83,3,21,81,102,36,53,106,105,10,16,2,83,83,20,189,152,4,
    105,9,157,231,27,232,85,20,6,88,0,
    };
    static const uint8_t quarter[]={
    4,80,170,209,4,80,170,209,5,80,170,81,218,5,80,139,151,25,4,80,
    224,115,8,92,8,73,9,24,91,115,7,48,94,70,70,21,115,9,32,202,
    10,103,10,91,91,115,8,16,91,202,113,132,135,25,8,0,69,91,84,10,
    167,250,9,0,83,103,239,119,129,112,88,8,0,85,132,84,167,112,88,7,
    143,89,167,21,11,250,6,143,122,198,27,105,7,226,85,102,85,160,154,6,
    226,68,155,100,154,7,131,37,211,102,28,193,9,131,83,52,59,12,5,11,
    193,8,64,96,20,43,32,119,9,0,
    };
    static const uint8_t diagonal[]={
    5,80,3,4,115,5,80,3,4,115,5,80,3,120,88,4,125,3,255,5,
    107,3,89,105,6,64,8,41,140,105,6,32,94,146,54,154,7,16,202,10,
    103,54,218,8,0,37,103,84,10,84,250,7,0,106,156,11,5,115,6,0,
    87,167,27,178,6,97,120,129,27,178,7,97,173,69,4,27,178,7,97,89,
    89,4,100,105,5,226,52,160,105,6,96,124,20,100,105,5,196,182,90,105,
    6,131,83,52,90,193,5,224,43,119,9,0,
    };
    static const uint8_t front[]={
    4,139,81,115,4,139,81,115,3,224,178,4,224,110,8,5,131,83,112,88,
    5,131,89,84,105,5,96,4,129,115,7,96,120,175,21,6,88,7,97,120,
    27,44,84,154,8,97,120,27,44,11,5,154,6,143,11,76,11,105,6,143,
    11,60,27,105,6,97,89,11,232,105,5,157,11,232,105,5,226,148,11,105,
    5,226,179,5,105,6,131,89,27,5,105,4,130,124,105,3,139,255,0,
    };
    static const uint8_t turning[]={
    4,96,4,115,4,96,4,115,4,96,120,88,3,157,105,3,226,105,5,157,
    38,40,9,4,226,103,250,6,97,89,146,10,178,8,143,11,5,91,84,10,
    115,6,143,27,69,145,88,6,143,27,84,156,105,6,143,43,21,101,105,6,
    143,160,21,89,105,5,143,160,37,255,6,157,138,5,87,105,5,157,138,87,
    105,6,131,83,123,102,105,5,224,11,102,193,6,170,5,43,119,9,0,
    };
    static const uint8_t away[]={
    3,96,209,3,96,209,3,196,218,3,196,115,3,157,207,7,157,22,24,25,
    72,25,6,157,103,70,54,218,10,157,10,101,10,5,103,10,38,88,8,143,
    91,113,132,7,38,88,9,143,11,53,84,10,21,101,115,8,143,11,129,84,
    10,113,115,8,97,120,11,156,91,146,115,7,143,27,129,101,172,88,8,196,
    43,21,85,89,85,105,7,157,123,5,102,89,255,7,157,138,5,152,106,105,
    9,131,81,160,5,68,102,121,9,8,130,81,123,52,175,172,9,8,139,81,
    32,43,0,85,193,0,
    };
    static const uint8_t leaving[]={
    3,97,209,3,97,209,4,97,81,218,4,97,81,115,3,143,207,10,143,22,
    24,25,72,73,25,72,9,9,0,85,113,70,70,70,71,218,16,0,89,113,
    10,37,239,12,5,140,12,38,119,23,88,10,13,0,89,84,84,6,129,199,
    7,140,22,8,10,14,97,89,156,239,21,4,84,239,91,22,9,194,115,12,
    97,120,53,10,167,8,91,91,101,84,115,11,157,6,129,22,53,91,84,203,
    37,115,11,196,124,10,53,10,53,10,69,37,115,8,131,89,240,230,124,83,
    207,9,131,124,81,83,89,171,81,255,9,130,240,102,68,37,122,6,88,9,
    139,83,68,52,51,36,53,154,10,170,83,52,11,60,27,200,6,88,0,
    };
    static const uint8_t face[]={
    4,25,229,166,6,145,9,80,82,10,8,3,29,7,125,7,13,239,9,142,
    29,7,111,7,13,128,9,10,0,20,13,239,7,112,9,13,105,7,96,13,
    81,112,94,135,5,32,83,112,105,5,131,210,116,193,7,131,238,21,22,1,
    26,7,131,17,219,3,17,9,8,32,11,95,219,86,12,9,7,48,12,81,
    38,12,10,4,64,81,178,5,64,100,90,10,5,64,12,33,25,5,92,2,
    244,10,4,92,90,10,0,
    };
    static const uint8_t nose[]={
    3,32,88,6,32,29,88,48,9,7,32,5,29,193,16,88,6,48,221,23,
    9,193,4,224,145,88,5,64,83,112,88,6,64,120,3,112,8,6,139,81,
    1,238,105,6,139,81,33,5,105,5,224,175,5,250,7,130,172,44,11,5,
    207,7,130,227,11,60,5,17,6,139,227,215,2,17,5,170,255,90,26,4,
    64,196,105,0,
    };
    static const uint8_t home[]={
    3,158,88,5,161,8,13,9,7,64,203,32,6,29,9,8,64,22,8,0,
    6,29,193,5,64,112,82,193,5,48,81,70,154,5,48,210,112,9,7,48,
    121,1,238,5,105,6,32,83,33,5,115,6,16,210,100,21,115,7,0,1,
    172,201,21,178,7,17,81,28,27,37,105,6,2,244,179,83,178,6,0,10,
    100,143,105,4,64,196,105,0,
    };
    static const uint8_t glance[]={
    3,32,88,3,32,115,6,32,221,218,48,88,7,48,221,82,24,39,9,7,
    48,20,54,23,13,9,5,130,81,54,154,4,64,210,178,5,139,238,5,115,
    5,139,17,194,154,6,64,11,95,21,178,6,64,90,5,103,115,5,92,175,
    112,88,6,111,100,22,149,10,5,107,148,149,10,6,107,6,90,25,10,4,
    125,5,115,0,
    };
    static const uint8_t listen[]={
    3,188,9,3,174,88,4,229,128,9,8,177,24,9,111,5,29,8,9,3,
    6,39,9,64,7,29,154,8,97,45,6,176,25,13,164,6,16,81,70,145,
    88,5,48,89,112,9,7,130,5,103,7,22,9,8,130,238,21,6,1,10,
    9,6,130,17,219,17,9,8,48,11,95,219,4,12,9,7,64,12,21,22,
    12,10,4,92,151,10,4,92,215,10,5,92,12,33,9,5,111,2,244,10,
    4,111,90,10,0,
    };
    int left=s->deer<0 && u>16;
    int turn=s->deer<0 && u<32 ? (left?32-u:u):0;
    int opening=(s->v[4]-64)/3;
    /* Shorten the pace as the fawn stops, then gather speed following
     * the pivot. The gait follows distance, keeping every stance locked. */
    int progress=0;
    if (s->deer>0 && u<104) progress=104-u;
    if (s->deer<0 && u>32) progress=((u-32)*104+47)/95;
    int distance=(progress*(156+progress)*(54+opening)+13520)/27040;
    int x=46-distance;
    int y=80+dx_wave(distance*(left?4:5))/110;
    int twitch=(t&255)<23;
    dx_shade(x+15,117,21-turn/2,3,0x211322,154);
    hu_legs(x,y,distance,turn,left);
    int d=left?-1:1;
    if (turn<12) {
        int a=x+16-d*(13-turn/2);
        int raised=left ? 5 : twitch*2;
        for (int i=0;i<5;++i) {
            int b=a-d*(2+raised/2);
            dx_line(a+d*(i/2),y+8+i,b,y+14+i-raised,
                    i<2?0x683428:i==2?0xbc7655:0xffddaa);
        }
    }
    if (turn<4) hu_cel(x,y,left?leaving:fawn,hu_fur,0,0);
    else if (turn<9) hu_cel(x+5,y,left?away:quarter,hu_fur,0,0);
    else if (turn<14) hu_cel(x+7,y,left?turning:diagonal,hu_fur,0,0);
    else hu_cel(x+8,y,front,hu_fur,0,0);

    int lift=dx_wave(t/4+8)/96;
    if (left && turn<4) {
        hu_cel(x-6,y-11-lift,home,hu_fur,0,0);
    } else if (left && turn<9) {
        hu_cel(x+13+turn/2,y-11-lift,glance,hu_fur,0,1);
    } else if (s->deer>0 && u<83) {
        hu_cel(x+21,y-11-lift,nose,hu_fur,0,0);
    } else if (s->deer>0 && u<96) {
        hu_cel(x+21,y-11-lift,glance,hu_fur,0,0);
    } else {
        int a=x+8+d*(14-turn*14/16)+lift;
        int b=y-11-lift;
        int ear=(s->deer>0 && u>=106 && u<121) || ((t+45)&255)<16;
        hu_cel(a+twitch,b-ear,ear?listen:face,hu_fur,-4*twitch,0);
        if ((t&255)>179 && (t&255)<192) {
            dx_box(a+3,b+8,3,2,0x9e4e29);
            dx_box(a+10,b+8,3,2,0xc56a38);
        }
    }
}

/* The red squirrel bounds along the moss. These are world-space keys,
 * one pair for each joint or contact. Repeated toe positions are stance,
 * even while the shoulder travels over the wrist. Vertical coordinates
 * are measured from row 128. Last columns are the two curve handles
 * and tip of the brush, far foot stagger, and the ears folded back. */
static int hu_between(int a,int b,int p,int n)
{
    return a+((b-a)*p+(a<b?n/2:-n/2))/n;
}
static void hu_pose(const int8_t *a,const int8_t *b,int stride,int phase,int8_t *out)
{
    for (int i=1; i<stride; ++i)
        out[i-1]=hu_between(a[i],b[i],phase-a[0],b[0]-a[0]);
}
static const int8_t hu_in[][19]={
 /*    hip   shoulder  eye   hind toe fore toe    brush                 */
 {  0,-46,  8,-29,  6,-21, -2,-55, 17,-21, 12,-61,  2,-72,  8,-83,  3,  6,  3},
 {  8,-29,  3, -9,  4, -1, -3,-47,  8,  2, 10,-42,  6,-59,  0,-68, -7,  5,  3},
 { 16,-13,  3,  8,  7, 17,  0,-32,  6, 20, 15,-36,  3,-44, -9,-52, -6,  4,  4},
 { 23, -3,  6, 17, 13, 26,  6,-15, 11, 30, 24,-26,  2,-30, -8,-41, -4,  4,  4},
 { 29,  6, 10, 24, 20, 33, 12,  2, 18, 35, 35,-11,  7,-22, -8,-34, -6,  4,  3},
 { 34, 12, 14, 29, 22, 38, 16, 14, 26, 35, 35, -6,  5, -8, -9,-25, -9,  4,  3},
 { 40, 19, 19, 32, 23, 41, 16, 29, 33, 35, 35,  5,  5,  6, -9, -9, -9,  4,  2},
 { 45, 22, 21, 33, 22, 42, 15, 29, 33, 35, 35, 11,  7, 13, -8, -4, -9,  4,  1},
 { 50, 25, 18, 36, 18, 44,  9, 29, 33, 39, 29, 10,  6, 14, -7, -2, -8,  3,  2},
 { 56, 28, 14, 43, 11, 50,  3, 29, 33, 49, 23,  9,  9, 10,  0, -6, -5,  3,  3},
 { 62, 30, 11, 48,  9, 56,  1, 22, 25, 56, 23,  8, 15,  6, -3, -9, -4,  5,  3},
 { 68, 32, 10, 51, 12, 60,  3, 18, 15, 61, 24, 14, 15,  3, -2, -7,  1,  5,  4},
 { 75, 34, 15, 51, 20, 61, 12, 23, 18, 61, 35, 12, 12,  7,  0, -4,  4,  4,  4},
 { 81, 36, 21, 52, 28, 62, 20, 33, 27, 58, 45, 18, 10,  8, -1, -1,  4,  4,  3},
 { 86, 39, 26, 54, 30, 64, 24, 43, 36, 58, 45, 24, 10, 12, -5,  4,  2,  4,  2},
 { 91, 41, 30, 55, 32, 64, 26, 48, 41, 58, 45, 34,  9, 11, -7,  7,  5,  4,  1},
 { 96, 41, 31, 53, 31, 62, 24, 48, 41, 58, 45, 39,  5, 16, -2, 10,  6,  4,  0},
 {103, 39, 29, 51, 28, 60, 20, 48, 41, 58, 45, 45,  3, 14, -3, 16, 13,  4,  0},
 {110, 38, 28, 50, 25, 59, 18, 48, 41, 58, 45, 43,  2, 15,  0, 14, 23,  4,  0},
 {118, 38, 28, 50, 26, 59, 20, 48, 41, 58, 45, 40,  3,  9,  0, 10, 18,  4,  0},
 {127, 38, 28, 50, 26, 59, 20, 48, 41, 58, 45, 42,  0, 10,  1, 12, 19,  4,  0}
};
static const int8_t hu_out[][19]={
 {  0, 38, 28, 50, 26, 59, 20, 48, 41, 58, 45, 42,  0, 10,  1, 12, 19,  4,  0},
 {  7, 38, 28, 50, 25, 58, 17, 48, 41, 58, 45, 41,  3, 13,  4, 14, 19,  4,  0},
 { 14, 38, 29, 49, 26, 52, 17, 48, 41, 58, 45, 43,  2, 13,  1, 15, 15,  4,  0},
 { 19, 39, 29, 47, 27, 46, 18, 48, 41, 54, 39, 44,  1, 17, -4, 18, 10,  5,  0},
 { 24, 41, 29, 43, 28, 41, 21, 48, 41, 51, 42, 43, -1, 24, -8, 25,  4,  8,  0},
 { 28, 43, 29, 39, 27, 34, 18, 48, 41, 44, 40, 46, -1, 35, -9, 35,  2,  8,  1},
 { 32, 45, 29, 36, 27, 29, 17, 45, 37, 34, 35, 53, -3, 53, -7, 50,  1,  6,  1},
 { 37, 45, 29, 34, 23, 25, 16, 38, 37, 29, 33, 54,  1, 71, -5, 68,  4,  5,  2},
 { 43, 44, 30, 33, 24, 24, 17, 38, 37, 29, 33, 55,  2, 76,  4, 74, 13,  5,  2},
 { 49, 43, 26, 31, 18, 22,  6, 38, 37, 25, 28, 56,  9, 74,  7, 77, 17,  5,  3},
 { 55, 42, 20, 26, 12, 18,  0, 38, 37, 18, 24, 63, 18, 71,  8, 80, 15,  5,  4},
 { 61, 41, 14, 24,  9, 15, -1, 48, 29, 15, 18, 65, 21, 71,  9, 81, 11,  6,  4},
 { 67, 36, 10, 18,  9,  9,  1, 51, 19,  7, 18, 60, 15, 69,  9, 75,  6,  6,  4},
 { 74, 30, 11, 14, 16,  6, 10, 44, 14,  8, 26, 54, 12, 56,  3, 69,  5,  4,  4},
 { 80, 24, 16, 10, 19,  2, 12, 26, 21,  8, 26, 47,  7, 50, -2, 60,  1,  4,  4},
 { 86, 21, 18,  9, 20,  0, 13, 11, 26,  8, 26, 37,  7, 36, -3, 50, -3,  4,  3},
 { 91, 19, 17,  5, 16, -4,  6, 11, 26,  2, 22, 28,  1, 36, -2, 46,  1,  3,  3},
 { 97, 13, 10, -4,  6,-12, -4, 11, 26,-10, 18, 30,  4, 40, -1, 47,  2,  4,  4},
 {103,  2,  2,-16, -3,-24,-11, 17, 20,-24,  9, 20,  7, 31, -1, 41,  3,  5,  4},
 {110,-12, -2,-31, -1,-40, -9,  6,  6,-38, 12, 10,  7, 17, -2, 28,  0,  6,  4},
 {118,-30, -4,-46,  1,-55, -5,-17,  2,-54, 10, -9, -2, -4, -7,  9, -6,  5,  4},
 {127,-48,  0,-63,  5,-71, -2,-40,  5,-68, 12,-28, -8,-19, -9,-10, -8,  4,  4}
};

/* Union of cross sections. Keeping the top and underside of each column
 * gives a single rim of light across the whole shape, even at a joint. */
typedef struct { int x; uint8_t top[72],bottom[72]; } HuCoat;
static void hu_lobe(HuCoat *c,int x,int y,int rx,int ry)
{
    for(int j=-rx; j<=rx; ++j) {
        int a=x+j-c->x;
        if ((unsigned)a>=72) continue;
        int h=dx_rad(ry,rx,j);
        if (!c->top[a] || c->top[a]>y-h) c->top[a]=y-h;
        if (c->bottom[a]<y+h) c->bottom[a]=y+h;
    }
}
static void hu_pelt(HuCoat *c,int brush)
{
    for(int i=0;i<72;++i) if(c->top[i]) {
        unsigned f=dx_rand(i+brush*71);
        int x=c->x+i, a=c->top[i], z=c->bottom[i], h=z-a+1;
        int tuft=(f&7)==3;
        if(!dx_clip(a-1,h+2))continue;
        dx_box(x,a,1,h,hu_fur[1+(h>6)]);
        dx_box(x,a,1,h*3/4+(f>>5&1),hu_fur[2+(h>9)]);
        dx_box(x,a,1,h/2,hu_fur[3]);
        dx_box(x,a,1,h/3+(f>>6&1),hu_fur[4]);
        dx_box(x,a,1,h/5+(f>>8&1),hu_fur[5]);
        dx_box(x,a,1,h/9+(f>>12&1),hu_fur[6]);
        if(h>4) {
            dx_px(x,a-tuft,hu_fur[6+(f>>4&1)+(h>11)]);
            if (tuft) dx_px(x,a+1,hu_fur[7]);
        }
        if(h>8) {
            int v=a+2+(f>>21)%((h-2)/2);
            dx_px(x,v,hu_fur[4+(f>>12&1)]);
            dx_px(x,z-3-(f>>17&3),hu_fur[2+(f>>9&1)]);
            if (((f>>12)&3)==2) dx_px(x,z+1,hu_fur[2]);
        }
    }
}
static int hu_curl(int a,int b,int c,int d,int i)
{
    int j=16-i;
    return (j*j*j*a+3*i*j*(j*b+i*c)+i*i*i*d+2048)/4096;
}
static void hu_brush(const int8_t *p,int sway,int echo)
{
    static const uint8_t r[17]={5,5,6,6,7,7,8,8,8,8,7,7,6,5,4,3,1};
    int x=p[0]+dx_clamp((p[0]-p[2])/2,-5,5), y=p[1]+129;
    int tx=p[14]+sway, ty=p[15]+128+sway/2;
    HuCoat fur={.x=(tx<x?tx:x)-12};
    int lightx=0, lighty=0;
    for(int i=0;i<=16;++i) {
        int a=hu_curl(x+160,p[10]+160,p[12]+160,tx+160,i)-160;
        int b=hu_curl(y,p[11]+128,p[13]+128,ty,i);
        hu_lobe(&fur,a,b,r[i],r[i]);
        if(i==8){lightx=a;lighty=b-4;}
    }
    hu_pelt(&fur,1);
    dx_glow(lightx,lighty,20,15,0xffb641,echo);
}

static void hu_trunk_fur(int x,int y,int u,int v,int d)
{
    int span=(u-x)*d;
    HuCoat fur={.x=x-34};
    int h=span>16?8:(span<10?11:10);
    hu_lobe(&fur,x,y-1,11,h+1);
    hu_lobe(&fur,(x+u)/2,(y+v)/2-3,span>15?14:11,h);
    hu_lobe(&fur,u,v,9,8);
    hu_pelt(&fur,0);
    dx_tilt(u+d*4,v+4,5,4,-d*3,hu_fur[10]);
    dx_tilt(u+d*5,v+4,4,4,-d*2,hu_fur[11]);
    dx_line(u+d*5,v+6,u+d*8,v+1,hu_fur[8]);
}
static void hu_foot(int x,int y,int toe,int floor,int d,int fore,int near)
{
    int stretch=(x-toe)*d;
    int heel=toe-d*(fore ? 5:dx_clamp(7-stretch,0,8));
    int ankle=floor-(fore?2:4);
    int knee=(x+heel)/2+d*(fore?-3:5), k=(y+ankle)/2;
    if(!fore && stretch>=3)k-=3;
    int bend=near?5:4;
    if(near && floor>=147+toe*93/240)
        dx_box(toe-4,floor+1,7,1,0x230f1c);
    hu_bone(x,y,knee,k,fore?6:8,fore?4:6,near);
    if(!fore && near) {
        int ax=(x+knee)/2, ay=(y+k)/2;
        dx_oval(ax,ay,8,7,hu_fur[2]);
        dx_oval(ax,ay-2,8,6,hu_fur[3]);
        dx_oval(ax+d,ay-3,7,5,hu_fur[3]);
        dx_tilt(ax+d,ay-4,6,3,d*2,hu_fur[4]);
        dx_tilt(ax+2*d,ay-5,3,1,d,hu_fur[5]);
        dx_px(ax+d,ay-6,hu_fur[6]);
        dx_px(ax-3*d,ay-2,hu_fur[5]);
        dx_px(ax+5*d,ay-3,hu_fur[5]);
        dx_px(ax+3*d,ay,hu_fur[4]);
        dx_px(ax+d,ay-1,hu_fur[4]);
        dx_px(ax-5*d,ay-2,hu_fur[4]);
        dx_px(ax+3*d,ay-1,hu_fur[3]);
        dx_px(ax+6*d,ay+2,hu_fur[4]);
    }
    hu_bone(knee,k,heel,ankle,fore?4:5,3,near);
    if(near)
        dx_line(knee+d,k,heel+d,ankle,hu_fur[fore?6:5]);
    dx_line(heel,ankle,toe,floor,hu_fur[1]);
    dx_line(heel,ankle-1,toe,floor-1,hu_fur[bend-1]);
    dx_line(heel+d,ankle-2,toe,floor-2,hu_fur[bend]);
    dx_line(toe-d*3,floor-1,toe+d,floor-1,hu_fur[bend+2]);
    dx_px(toe-2*d,floor-2,hu_fur[bend+3]);
    dx_px(toe+d,floor,hu_fur[1]);
}
/* Keep the two small pelt buffers out of the forest's drawing frame. */
#if defined(__GNUC__)
__attribute__((noinline))
#endif
static void hu_red(const Dx *s)
{
    int echo=s->v[0], state=s->animal[0], t=s->t;
    if ((!state && !echo) || state==1 || state==-128 || !dx_clip(76,115)) return;
    static const uint8_t head[]={
    3,48,8,5,32,135,111,9,6,192,13,23,92,154,8,16,221,203,48,6,
    13,7,9,96,13,4,82,24,84,29,7,8,16,86,5,70,7,21,7,6,
    96,121,71,22,164,6,97,151,84,54,164,9,0,81,22,127,1,5,91,115,
    9,83,84,2,10,17,81,112,8,7,89,127,191,5,112,9,7,21,22,127,
    237,248,9,7,0,89,43,204,39,88,8,0,172,201,38,119,23,88,8,16,
    83,100,27,84,54,133,9,32,81,27,60,27,37,2,222,7,32,4,59,76,
    201,149,8,32,43,44,9,42,41,10,6,48,215,166,0,100,4,64,100,10,
    0,
    };
    static const uint8_t lean[]={
    1,1,6,0,8,82,80,9,7,0,221,23,92,94,9,8,16,221,82,24,
    128,29,7,7,131,5,70,7,21,7,6,96,121,71,22,164,6,97,151,84,
    54,164,9,0,81,22,127,1,5,91,115,9,83,84,2,10,17,81,112,8,
    7,89,127,191,5,112,9,7,21,22,127,237,248,9,7,0,89,43,204,39,
    88,8,0,172,201,38,119,23,88,8,16,83,100,27,84,54,133,9,32,81,
    27,60,27,37,2,222,7,32,4,59,76,201,149,8,32,43,44,9,42,41,
    10,6,48,215,166,0,100,4,64,100,10,0,
    };
    static const uint8_t peek[]={
    3,16,9,5,0,135,107,9,6,142,13,133,92,154,8,0,221,82,40,128,
    13,8,9,96,13,4,82,24,84,13,133,8,16,86,5,70,7,21,7,6,
    96,121,71,22,164,6,97,151,84,54,164,10,0,120,127,1,5,113,6,149,
    9,10,0,83,2,10,17,204,8,238,9,10,0,120,2,237,5,112,2,1,
    9,6,0,181,244,248,88,6,0,83,59,248,88,9,16,81,100,27,22,23,
    123,9,7,16,81,148,27,232,9,7,32,81,27,60,34,8,8,32,4,27,
    76,2,149,8,7,48,27,44,9,42,9,6,64,100,166,0,100,4,92,100,
    10,0,
    };
    static const uint8_t watch[]={
    5,0,8,229,9,5,0,135,80,154,8,142,13,23,107,7,13,8,8,0,
    221,6,71,176,29,8,8,96,13,120,55,84,13,133,6,16,85,112,70,133,
    7,16,151,82,145,145,88,6,0,210,112,82,250,10,0,120,127,1,5,103,
    149,6,88,11,0,83,2,10,17,119,1,10,149,154,9,0,120,2,237,119,
    127,17,154,12,0,181,244,5,110,5,3,4,7,12,9,8,0,83,59,22,
    23,215,9,8,0,83,100,27,6,232,9,8,16,81,148,27,44,11,9,7,
    32,81,175,34,201,9,8,32,4,215,2,149,44,9,7,48,215,238,10,28,
    9,6,64,100,1,28,166,4,92,28,26,0,
    };
    int u=state<0?-state-1:state?state-1:127;
    int8_t p[18];
    const int8_t (*keys)[19]=state<0 ? hu_out:hu_in;
    while(u>keys[1][0])++keys;
    hu_pose(keys[0],keys[1],19,u,p);
    int look=state<0 ? u:0;
    int d=look>25?-1:1;
    int still=dx_clamp(state<0 ? 9-u:u-118,0,9);
    int swish=(dx_wave(t/2)/38+dx_wave(t)/87)*still/9;
    int sniff=(dx_wave(t-8)/109)*still/9;
    int x=p[0], y=p[1]+128, a=p[2], b=p[3]+128;
    int h=p[6], k=p[7]+128, f=p[8], g=p[9]+128;
    int shadow=(x+a)/2;
    int floor=150+shadow*93/240;
    dx_shade(shadow,floor,19,3,0x180e23,dx_clamp(245-8*(floor-y),20,182));
    hu_brush(p,swish,17+(echo?echo:1)+s->hit/12);
    int gap=p[16];
    /* During the pivot the far pair rolls under the breast, so the
     * other two paws can stay planted for a few more frames. */
    int trail=hu_between(gap,-gap,dx_clamp(look-19,0,13),13);
    hu_foot(x,y,h-trail,k-2,d,0,0);
    hu_foot(a,b,f-trail,g-2,d,1,0);
    hu_trunk_fur(x,y,a,b,d);
    dx_tilt(a+d*4,b-2,5,6,-d*3,hu_fur[5]);
    dx_tilt(a+d*6,b,4,6,-d*3,hu_fur[11]);
    hu_foot(a,b+2,f,g,d,1,1);
    hu_foot(x,y,h,k,d,0,1);
    int ex=p[4]+sniff,ey=p[5]+128-2*sniff;
    int front=look>=17 && look<26;
    int three=(look>=11 && look<17) || (look>=26 && look<32);
    const uint8_t *face=front ? watch:three ? peek:p[17]>=2 ? lean:head;
    hu_cel(ex-d*(front?8:7)+(d<0),ey-9,face,hu_fur,0,d<0);
    if (front || three) {
        for (int j=-1;j<=1;j+=2) {
            int nose=ex+d*(front?0:4);
            dx_line(nose+j*4,ey+7,nose+j*12,ey+5,0xd4ba89);
            dx_line(nose+j*4,ey+7,nose+j*11,ey+9,0xe8bf88);
        }
    } else {
        if (still>5 && ((t+52)&255)<12) dx_box(ex-2,ey-1,4,4,0x9a4627);
        dx_line(ex+d*8,ey+7,ex+d*16,ey+6,0xd4ba89);
        dx_line(ex+d*8,ey+8,ex+d*15,ey+10,0xe8bf88);
        dx_line(ex+d*7,ey+8,ex+d*12,ey+12,0xb69175);
    }
}

/* Switch from deep blue through green to the narrow gold edge of a leaf.
 * The other ramps are distant crowns, wet stone, furrowed bark and birch. */
enum { HU_MIST=12, HU_ROCK=20, HU_WOOD=26, HU_PAPER=33, HU_MAPLE=40 };
static const DxPixel hu_ink[]={
    DX_WORD(0x0d0d1c),DX_WORD(0x111c27),DX_WORD(0x142d30),DX_WORD(0x174235),DX_WORD(0x31583a),DX_WORD(0x506929),DX_WORD(0x797d2b),
    DX_WORD(0xaba135),DX_WORD(0xd8bd45),DX_WORD(0xffdc57),DX_WORD(0xffee81),DX_WORD(0xfffad2),
    DX_WORD(0x132439),DX_WORD(0x162f40),DX_WORD(0x1d4150),DX_WORD(0x2b5057),DX_WORD(0x44666f),DX_WORD(0x628a8a),DX_WORD(0x91a291),DX_WORD(0xc8c59c),
    DX_WORD(0x110f21),DX_WORD(0x1c1930),DX_WORD(0x2e3041),DX_WORD(0x414758),DX_WORD(0x5d6872),DX_WORD(0x98a299),
    DX_WORD(0x0f0c1a),DX_WORD(0x211624),DX_WORD(0x3f2530),DX_WORD(0x62403d),DX_WORD(0x92604c),DX_WORD(0xd7884c),DX_WORD(0xffdb7b),
    DX_WORD(0x191425),DX_WORD(0x292034),DX_WORD(0x5a4953),DX_WORD(0x8b7c78),DX_WORD(0xb9a591),DX_WORD(0xe6c288),DX_WORD(0xffedb1),
    DX_WORD(0x391826),DX_WORD(0x70232a),DX_WORD(0xa03d26),DX_WORD(0xd15a23),DX_WORD(0xff8c32),DX_WORD(0xffb449)
};

/* A broken roof of scales. Each group has one continuous shaded underside,
 * then chips of lighter colour on its outward, upper edge. */
static void hu_spray(int x,int y,int w,int h,int ink,unsigned seed)
{
    if (!dx_clip(y-h-3,2*h+8)) return;
    for (int j=0; j<3; ++j) {
        int count=(w+2)*(4-j)/5;
        for (int i=0; i<count; ++i) {
            unsigned r=dx_rand(seed+i+j*997);
            int u=(int)(r&63)-32;
            int a=x+u*w/32;
            int b=y+(h*(u*u/64+(int)(r>>8&15)-j*7))/22-h/3;
            if (!dx_clip(b-1,3)) continue;
            int l=1+(r>>16&3), c=ink+j+((r>>21&3)==0);
            dx_stamp(a,b,l,2-(j>>1),hu_ink[c]);
            if (r&128) dx_stamp(a+l-1,b-1,1+l/3,1,hu_ink[c]);
        }
    }
}

/* Birch bark peels in short dark rings. The old hemlock has long purple
 * channels. The strip controls which cuts are visited. */
static void hu_trunk(const Dx *s,int x,int base,int h,int w,int c,int shift)
{
    int white=c==HU_PAPER;

    for (int j=s->y0; j<h && j<s->y1; ++j) {
        int d=dx_wave(j/2+x)/99;
        int a=x+shift+(base-x)*j/h+d;
        int flare=j>h-24?(j-h+24)*(j-h+24)/90:0;
        int width=w+flare;
        a-=width/2;
        unsigned r=dx_rand(x+29*(j/4));
        if (white) {
            int band=(r&3)?3:2;
            dx_stamp(a,j,width,1,hu_ink[c+band]);
            dx_stamp(a,j,width/3,1,hu_ink[c+band+1]);
            dx_stamp(a,j,1+(j%3==0),1,hu_ink[c+6]);
            int n=(int)(r>>16)%width;
            int run=width-n;
            if (j%4==0) run=run*3/5;
            dx_stamp(a+n,j,run,1,hu_ink[c+((r>>13)&3)]);
            if (!(j%3) || (r&7)==3) {
                int p=(int)(r>>7)%w;
                dx_stamp(a+p/3,j,1+p/2,1,hu_ink[c+1]);
            }
            if (j&1) dx_stamp(a+width-5,j,3,1,hu_ink[c+2]);
        } else {
            dx_stamp(a,j,width,1,hu_ink[c]);
            for (int k=0;k<width;k+=2) {
                unsigned q=dx_rand(x+k*79+67*((j+k)/9));
                int off=k+(int)(q&1);
                int f=(int)(q>>18&1)+off*2/width;
                int glint=off>width-7 && (r&6) && ((j+k/3)&7)<5;
                if (glint && c==HU_WOOD) f+=(int)(q>>8&3);
                dx_stamp(a+off,j,1+(int)(q>>7&1),1,hu_ink[c+f]);
                if ((q+j)%5==1) dx_px_ink(a+off,j,hu_ink[c+1]);
            }
            dx_px_ink(a+width-1,j,hu_ink[c+((r&7)<3 ? 5 : 1)]);
        }
    }
}

/* Upper canopy: receding tiers of trunks, forks, and near-black gaps
 * between leaves. The cool reflected light falls toward the ground. */
static void hu_depth(const Dx *s)
{
    if (!dx_clip(0,128)) return;
    dx_grad(0,0,240,128,0x627573,0x265677);
    int ink=HU_MIST+2;
    int step=13;
    for (int i=-1;i*step<250;++i) {
        unsigned r=dx_rand(i+311);
        int x=i*step+(int)(r&7);
        int y=98+(r>>5&7);
        int lean=(int)(r>>11&31)-15;
        int side=(r&8)?1:-1;
        int w=1+(r>>24&1);
        for (int j=0;j<w;++j)
            dx_line_ink(x+j,y,x+j+lean,0,hu_ink[ink+(j==w-1)]);
        for (int j=0; j<3; ++j) {
            int a=x+lean*(3-j)/4;
            int b=24+j*21+(int)(r>>9&15);
            int u=a+side*(11+(int)(r>>16&15));
            dx_line_ink(a,b,u,b-18,hu_ink[ink]);
            dx_line_ink(u,b-18,u-side,b-33,hu_ink[ink]);
            hu_spray(u,b-23,16,11,ink-1,r+j);
            side=-side;
        }
        hu_spray(x,y-7,step,12,ink-1,r+4);
    }
    hu_spray(95,4,15,7,HU_MIST,108);
    dx_glow(171,34,47,41,0xffbc52,114);
    hu_trunk(s,62,48,112,7,HU_MIST,0);
    hu_trunk(s,97,84,115,7,HU_PAPER,0);
    hu_trunk(s,154,140,108,6,HU_MIST,0);
    hu_trunk(s,173,183,115,4,HU_MIST,0);
    for (int i=0;i<17;++i) {
        int a=12+i*14;
        hu_spray(a,96+dx_wave(i*11)/11,19,10,HU_MIST,31+i);
        if (i%3) hu_spray(a,68+dx_wave(i*9)/9,13,8,HU_MIST+1,105+i);
    }
    dx_glow(141,92,67,23,0x8fc9d0,12+s->v[4]+s->v[1]/2);
}

/* A stone's lower face is in the water, catching only cool light.
 * At the crown are two broken steps of sky and a pad of wet moss. */
static void hu_stone(int x,int y,int w,int h,int light)
{
    if (!dx_clip(y-2*h,2*h+10)) return;
    for (int i=-w;i<=w; ++i) {
        unsigned n=dx_rand(x+y*7+i/2);
        int top=y-h+h*i*i/(w*w)+(int)(n&1);
        int z=y-top+(n>>10&3);
        dx_stamp(x+i,top,1,z,hu_ink[HU_ROCK+(n>>10&1)]);
        int c=HU_ROCK+2+(i>0)+(int)(n>>6&1);
        dx_stamp(x+i,top,1,z/2,hu_ink[c-1]);
        dx_stamp(x+i,top,1,1+(n>>8&3),hu_ink[c]);
        if (!(n&12)) dx_px_ink(x+i,top,hu_ink[c+1]);
        for (int k=0;k<z/3;k++) {
            unsigned q=dx_rand(x+i*17+k);
            if ((q&3)==2) dx_stamp(x+i,top+2*k,1,2,hu_ink[HU_ROCK+1+(q>>16&3)]);
        }
    }
    hu_spray(x-w/4,y-h+2,w*2/3,h/3,light,x+7*y);
}

/* The creek breaks into three little ledges. Above it is cool coiled
 * mist. Downstage the path curls out towards the viewer. */
static void hu_ground(const Dx *s)
{
    if (!dx_clip(84,156)) return;
    dx_grad(0,104,240,136,0x143646,0x100f21);
    for (int j=s->y0<105?105:s->y0;j<s->y1&&j<189;++j) {
        int d=j-106;
        int mid=158-d*7/10+dx_wave(d/2+6)/12;
        int w=5+(d*2/5);
        unsigned n=dx_rand(j);
        dx_box(mid-w,j,w*2,1,0x2b1b23);
        for (int i=0; i<w; ++i) {
            unsigned r=dx_rand(n+i);
            int a=mid-w+(int)(r%((w*2)+7))-3;
            int h=HU_WOOD+1+(int)(r>>10&3);
            if ((r>>6&3)==0 && ((d+11)%29<7 || ((a+2*j)&63)<7)) ++h;
            dx_stamp(a,j,1+(r>>18&3),1,hu_ink[h]);
        }
        if (j>124) continue;
        int z=mid-3+(int)(n&3);
        dx_box(z-w,j,w*2,1,0x37657b);
        for (int i=0; i<6; ++i) {
            unsigned r=dx_rand(i+31*j);
            int a=z-w+(int)(r%(w*2));
            int flash=(dx_wave(s->t+a+j*3)>59);
            dx_stamp(a,j,1+(r>>8&3),1,hu_ink[HU_MIST+2+(r>>6&3)+flash]);
        }
        if (j%6==1) dx_box(z-w+1,j,w*8/5,1,0xffe6b1);
        if (j%6<5) dx_box(z-w/2,j,1+((j+s->t/8)&1),1,0x9cd7dd);
    }
    for (int i=0; i<21;++i) {
        int x=5+i*11;
        int y=107+dx_wave(i*7)/19;
        if (x<155 || x>175) hu_spray(x,y,18,8,HU_MIST+1,61+i);
    }
    static const uint8_t rocks[][5]={
        {152,111,10,4,3},{177,114,8,6,2},{144,117,12,6,2},{170,121,8,6,2},
        {132,123,12,7,3},{110,129,16,7,3},{198,126,23,10,4},{178,132,16,11,2},
        {95,140,24,11,3},{155,159,23,18,2},{79,158,22,12,2},{53,175,25,12,3}
    };
    for (unsigned i=0;i<sizeof rocks/sizeof *rocks;++i) {
        const uint8_t *r=rocks[i];
        hu_stone(r[0],r[1],r[2],r[3],r[4]);
    }
    for (int i=0; i<60; ++i) {
        unsigned n=dx_rand(77+i);
        int y=104+n%74;
        int mid=157-(y-104)*7/10+dx_wave((y-104)/2+6)/12;
        int x=i%2?mid-10-(y-104)*2/5-(int)(n>>10)%82 : mid+18+(y-104)*2/5+(int)(n>>10)%71;
        hu_spray(x,y,10+n%8,6+n%5,1+(i%3),i+66);
    }
    dx_glow(73,114,49,17,0xffb53f,122);
}
/* Shafts share a vanishing point. The white core and reflected light
 * on the creek breathe on the downbeat. */
static void hu_sun(const Dx *s)
{
    if (!dx_clip(0,175)) return;
    int drive=s->v[2],room=s->v[1],opening=s->v[4];
    int x=193-drive/6, y=26-drive/9;
    int r=4+drive/21;
    int pulse=s->hit/10;
    static const int8_t beams[][3]={
        {56,4,6},{65,9,3},{77,4,7},{83,13,4},{104,6,6},{117,13,5}
    };
    for (int j=s->y0<y?y:s->y0; j<s->y1 && j<175; ++j) {
        int d=j-y;
        int a=(176-j)*(56+room+drive/3+opening/2+pulse)/512;
        for (unsigned n=0;n<sizeof beams/sizeof *beams;++n) {
            int b=x-d*beams[n][0]/64;
            int w=2+d*beams[n][1]/128;
            dx_wash(b-w,j,w*2,1,0xffdd82,a*beams[n][2]/5);
            if (n&1) dx_wash(b-2*w,j,w*4,1,0xffd669,a/4);
        }
    }
    dx_glow(x,y,48+room/4,46+room/5,0xffaa38,92+drive+room/4);
    dx_glow(x,y,27+drive/10,23+drive/10,0xffbb41,147+pulse);
    dx_glow(x,y,10+r,10+r,0xffeb9b,182+drive/2);
    dx_disc(x,y,r+1,0xffdf7c);
    dx_disc(x,y,r,0xfffddb);
    dx_glow(69,113,35,11,0xffd46e,118+drive/3+pulse);
    dx_glow(150,112,28,19,0xc1cdcc,room/2);
    dx_glow(137,134,18,5,0xff9534,80+drive/2);
    dx_glow(111,157,21,5,0xff9548,84+drive/3);
    for (int i=0;i<35;++i) {
        unsigned r=dx_rand(i+17);
        int a=i%2 ? 135:112;
        int b=i%2 ? 135:157;
        dx_wash(a-8+(int)(r&15),b-2+(int)(r>>7&3),1+(r>>10&3),1,0xffbf72,40+(r>>12&127));
    }
}

/* A shaft catches the last few inches of each spray of needles. */
static void hu_branch(const Dx *s,int x,int y,int reach,int drop,int light)
{
    if (!dx_clip(y-6,drop+29)) return;
    int w=reach<0 ? -reach:reach, side=reach<0 ? -1:1;
    int bend=dx_wave(s->t/4+reach)/55;
    for (int i=0; i<w; ++i) {
        unsigned n=dx_rand(37*y+i+reach);
        int a=x+side*i;
        int b=y+(drop+bend)*i/w+dx_wave(i*32/w)/42;
        int d=(w-i)*9/w;
        int f=1+((i+2*y)%13)/3+d/3;
        int c=light && i>w/2 ? 3:0;
        dx_stamp(a,b-(int)(n&3),1,2+(n&3)+d/2,hu_ink[c+1]);
        dx_line_ink(a,b,a+side*f/2,b+f+(int)(n>>6&3),hu_ink[c]);
        if ((n&3)==0) {
            dx_line_ink(a,b,a+side*4,b-3,hu_ink[c+2]);
            dx_line_ink(a+side,b-2,a+side*5,b-3,hu_ink[c+3]);
        }
        if (light && n&4 && i>w/2) dx_px_ink(a,b-2,hu_ink[8]);
    }
}

static void hu_banks(const Dx *s)
{
    int shift=(s->v[4]-64)/3;
    int shadow=dx_clamp(64-s->v[4],0,64);
    if (shadow) dx_wash(0,0,240,186,0x080e26,shadow*7/4);
    if (shift<12) {
        dx_stamp(0,0,12-shift,149,hu_ink[1]);
        dx_stamp(238+shift,0,21-shift,149,hu_ink[1]);
        for (int k=0;k<11;++k) {
            hu_spray(-shift-6,2+14*k,15,14,1,k*15);
            hu_spray(248+shift,1+14*k,16,16,1,k*8);
        }
    }
    int breeze=dx_wave(s->t/4)/75;
    hu_trunk(s,25,10,152,31,HU_WOOD,-shift);
    hu_trunk(s,215,235,161,17,HU_PAPER,shift);
    hu_trunk(s,206,216,129,3,HU_WOOD,shift);
    dx_line(211+shift,63,172+shift,25,0x281c24);
    dx_line(217+shift,23,143+shift,0,0x1f1b25);
    static const int8_t boughs[][5]={
        {26, 5,121,24,0},{51,0,58,11,0},{27,24,83,27,1},
        {36,18,57,13,0},{54,26,39,11,1},{33,37,53,25,1},
        {76,15,64,22,0},{91,23,21,26,0},{112,6,46,14,0}
    };
    for (unsigned i=0; i<sizeof boughs/sizeof *boughs; ++i) {
        const int8_t *p=boughs[i];
        hu_branch(s,p[0]-shift,p[1],p[2],p[3],p[4]);
    }
    hu_branch(s,151-shift,-3,-48,11,0);
    hu_branch(s,124-shift,-1,-43,6,0);
    hu_branch(s,215+shift,-1,-52,3,1);
    hu_spray(157+shift,6,13,5,4,98);
    hu_spray(167+shift,22,11,4,5,61);
    hu_spray(186+shift,13,8,4,5,92);
    for (int i=0;i<13;++i) {
        int a=201+shift-(i%3)*14+dx_wave(i*9)/12;
        int y=34+4*i;
        dx_line(208+shift,54+i*4,a,y,0x423633);
        hu_spray(a+breeze,y,11,4,4+(i%3),i+91);
    }
}

/* Suspended flecks on different subdivisions. */
static void hu_motes(const Dx *s)
{
    int room=s->v[1];
    for (int i=0; i<room/2; ++i) {
        unsigned n=dx_rand(341+i);
        int p=(s->t>>(2+i%3))+i*17;
        int x=16+(int)(n%209)+dx_wave(p)/23;
        int y=7+(int)(n>>9)%156+dx_wave(p+13)/15;
        if (!dx_clip(y-6,13)) continue;
        int shine=86+room/3+dx_wave(2*p)/2+s->hit/2;
        if (shine>149) dx_glow(x,y,4,4,0xffd660,shine/2);
        dx_wash(x,y,1+(shine>206),1,0xffffcb,shine);
    }
    /* Maple samaras turn over as they drop. One full turn per beat,
     * eight beats from canopy to litter and four beats before the next. */
    for (int i=0;i<2 && room>30+i*63;++i) {
        int t=(s->t+256*i+64)&511;
        int y=5+t/3;
        if (!dx_clip(y-4,9)) continue;
        int x=114+i*28+dx_wave(t/4)/9+dx_wave(t/2)/21;
        int span=dx_wave(t)/29;
        int rise=dx_wave(t+16)/60;
        dx_line(x-1,y+1,x+span,y+rise,0xb95223);
        dx_line(x,y,x+span,y+rise-1,0xffad42);
        dx_px(x,y-1,0xffed95);
    }
}

/* The hooves pass behind the same blades at all tempos. Keep the opaque
 * pixels as position and ink pairs behind the trunk mask. hu_near uses
 * at most 57 columns for 40 rows, so the first 2304 pixels are its own.
 * Only the retained FX view dedicates exactly HU_MASK pixels to this.
 * A studio painting or a strip that outgrows its share draws directly. */
enum { HU_EDGE=2304, HU_HIGH=1024, HU_LOW=2048, HU_MASK=HU_EDGE+HU_HIGH+HU_LOW };
static void hu_grass(const Dx *s)
{
    if (!dx_clip(95,52)) return;
    int base=dx_y0==120?HU_HIGH:0;
    int room=base?HU_LOW:HU_HIGH;
    int plate=s->pass==DX_PLATE;
    DxPixel *keep=s->pass!=DX_ALL && !dx_x0 && dx_x1==240 && dx_y1-dx_y0==40 &&
        (dx_y0==80 || dx_y0==120) && DX_MASK_PIXELS==HU_MASK?DX_MASK+HU_EDGE+base:0;
    DxPixel *strip=dx_row(dx_y0);
    if (plate) {
        if (!keep) return;
        __builtin_memset(strip,0,240*40*sizeof *strip);
    } else if (keep && *keep) {
        for (int i=1; i<*keep; i+=2) strip[keep[i]]=keep[i+1];
        return;
    }
    for (int i=0; i<150; ++i) {
        unsigned r=dx_rand(15+i);
        int x=23+(int)(r%87), y=116+(x-69)*(x-69)/184+(int)(r>>7&7);
        int h=1+(int)(r>>17&7);
        int c=((x>48 && x<83)?6:3)+(int)(r>>21&3);
        dx_line_ink(x,y,x+(int)(r>>12&3)-1,y-h,hu_ink[c]);
        if (!(i%4)) dx_px_ink(x+1,y-h,hu_ink[c+2]);
    }
    for (int i=0; i<6; ++i)
        hu_spray(24+i*13,125+(i-3)*(i-3),16,7,2+i%3,i+53);
    if (plate) {
        int n=1;
        for (int i=0; i<240*40; ++i) if (strip[i]) {
            if (n+2>room) { n=0; break; }
            keep[n++]=i;
            keep[n++]=strip[i];
        }
        *keep=n;
    }
}

static int hu_slant(int x)
{
    return 148+x*93/240+dx_wave(x/3)/73;
}

static void hu_log(const Dx *s)
{
    if (!dx_clip(126,114)) return;

    for (int i=0;i<30;++i) {
        unsigned n=dx_rand(54+i);
        int a=132+n%110, b=199+(int)(n>>6)%31;
        hu_spray(a,b+5,10,7,i%2?1:HU_WOOD,i+106);
    }
    for (int i=0;i<31;++i) {
        unsigned n=dx_rand(i*47);
        hu_spray(n%239,211+(int)(n>>8)%31,15,7,i%3?HU_WOOD:HU_MAPLE,88+i);
    }
    for (int x=0;x<240;++x) {
        int y=hu_slant(x);
        if (!dx_clip(y-4,60)) continue;
        unsigned q=dx_rand(13+x), u=dx_rand(77+x/5);
        int tip=y-((int)(q&3));
        dx_stamp(x,tip,1,56,hu_ink[HU_WOOD]);
        for (int k=0;k<9;++k) {
            unsigned n=dx_rand((x+k*4)/8+51*k);
            int z=y+k*5+(int)(n&3);
            int c=HU_WOOD+1+(int)(n>>8&1)+(k<3)+(k==5);
            dx_stamp(x,z,1,1+(int)(n>>11&3),hu_ink[c]);
            if ((q>>(k+1)&7)<3) dx_px_ink(x,z,hu_ink[c+1]);
            if ((q>>k&7)==0) dx_px_ink(x,z+3,hu_ink[c+1]);
        }
        if (x>7 && x<202) {
            int h=8+(int)(q>>4&7)+(int)(u&7)-dx_wave(2*x)/29;
            dx_stamp(x,tip,1,h,hu_ink[2+(q>>12&1)]);
            dx_stamp(x,tip,1,h/2,hu_ink[3+(u>>16&3)]);
            dx_stamp(x,tip,1,h/5+1,hu_ink[5+(q>>10&3)]);
            if (x>37 && x<131) dx_px_ink(x,tip,hu_ink[7+(q>>14&3)]);
            if (!(q&8)) dx_stamp(x,y+h/2,1,1+(int)(q>>7&7),hu_ink[3+(q>>18&1)]);
            for (int k=0;k<h;k+=2) {
                int c=6-5*k/h+(int)(q>>k&3);
                dx_px_ink(x,tip+k,hu_ink[c]);
            }
        }
    }
    for (int i=0;i<22;++i) {
        int a=9+i*9, b=hu_slant(a);
        if (i%3) hu_spray(a,b+5,9,7,3+i%3,i+18);
        else hu_spray(a,b+19,7,4,HU_ROCK+1,31+i);
        if (a>44 && a<88) {
            int h=4+i;
            int sway=dx_wave(s->t/4+i*9)/64;
            dx_line(a,b-1,a+2+sway,b-h,0xc08137);
            dx_box(a+1+sway,b-h,3,2,0xe98924);
            dx_px(a+2+sway,b-h-1,0xffee86);
        }
    }
}

/* A chanterelle's cap rolls up and back. The folds continue down
 * the stalk, darkening towards its root rather than stopping at a rim. */
static void hu_cap(int x,int y,int r,int h,int lean)
{
    if (r<3 || !dx_clip(y-h-r,h+r+3)) return;
    static const uint32_t amber[]={
        0x41202a,0x77222a,0x923726,0xbe4e21,0xe16b22,
        0xff942b,0xffbd47,0xffde70,0xfffaac
    };
    int neck=y-h+r+1;
    int stem=x+lean*(y-neck)/h;
    int w=1+r/5;
    for (int j=neck-4; j<=y; ++j) {
        int a=x+lean*(y-j)/h;
        int width=w+(j>y-3);
        dx_box(a-width,j,2*width+1,1,amber[1]);
        dx_box(a-width+1,j,2*width,1,amber[3-(j>y-4)]);
        dx_box(a,j,width,1,amber[5-(j>y-6)]);
        if ((j&3)!=0) dx_px(a+width-1,j,amber[6]);
    }
    for (int k=0;k<=r*2;++k) {
        int i=(k&1)?-(k+1)/2:k/2;
        int a=x+lean+i;
        int slope=lean<0 ? -i/5:i/7;
        int lip=y-h+slope+dx_wave(i*3+x)/86+dx_wave(i*6+y)/109;
        int top=lip+3*i*i/(10*r);
        int roll=lip+r/3+1+(r*r-i*i)/(7*r);
        int d=i<0?-i:i, depth=2+(r-d)*3/5;
        unsigned q=dx_rand(x+i/3);
        dx_box(a,roll,1,depth,amber[1+(i>0)]);
        dx_box(a,top,1,roll-top,amber[2+(q&1)+(d>r*2/3)]);
        dx_box(a,top,1,1+(int)(q>>7&1),amber[4+(q&1)]);
        dx_box(a,roll-1,1,2,amber[5+(i<0)]);
        if ((q+i)&1) dx_px(a,roll-1,amber[7]);
        if (!(q&12)) dx_px(a,top,amber[6]);
        if ((i+30)%3==0)
            dx_line(a,roll+1,stem+i*w/r,neck+1,amber[4+(i>0)]);
    }
}

static void hu_ring(const Dx *s)
{
    int ring=s->v[3];
    if (!dx_clip(89,151)) return;
    int wind=dx_wave(s->t/4)/92;
    for (int i=0;i<29;++i) {
        int x=132+(int)(dx_rand(i)%117);
        int y=151+i*2;
        hu_spray(x,y,22,11,1+i%4,i+901);
    }
    hu_stone(180,153,22,16,3);
    hu_stone(204,182,39,31,3);
    hu_stone(190,200,46,22,3);
    hu_fern(230,171,-32+wind,52+ring/9,hu_ink+3);
    hu_fern(232,170,16+wind,33+ring/7,hu_ink+4);
    hu_fern(163,182,-28+wind,27+ring/7,hu_ink+3);
    hu_fern(164,180,-9+wind,37+ring/7,hu_ink+5);
    hu_fern(159,183,-41+wind,17+ring/6,hu_ink+3);
    for (int k=0;k<3;++k) {
        int x=176+k*11;
        int h=19+k*8+ring/11;
        int a=x+(k-1)*7+wind;
        int b=153-h/2;
        dx_line(x,168,a,b,0x99a03b);
        dx_line(x+1,168,a+1,b,0xfcdc79);
        for (int i=0;i<19;++i) {
            int c=a+(k==1?1:-1)*(6+dx_wave(i*4-16)*(22-i)/470);
            int d=b-dx_wave(i*4)*(22-i)/420;
            dx_box(c-1,d,3,3,0x79762c);
            dx_px(c,d,0xffe292);
        }
    }
    hu_cap(222,166,6+ring/18,11+ring/10,3);
    hu_spray(225,168,13,7,2,34);
    hu_cap(186,198,19+ring/13,36+ring/8,-4);
    hu_cap(215,203,14+ring/14,28+ring/9,6);
    hu_cap(161,198,8+ring/22,17+ring/9,-3);
    hu_cap(199,202,6+ring/19,14+ring/14,-2);
    hu_cap(143,190,ring/13,7+ring/9,3);
    dx_glow(181,162-ring/9,33,14,0xffb644,ring+s->hit/10);
    hu_fern(239,211,-18+wind,19+ring/8,hu_ink+2);
    hu_fern(146,205,-16+wind,15+ring/15,hu_ink+2);
    for (int i=0;i<14;++i) {
        int x=143+i*8;
        int y=193+i+dx_wave(i*7)/34;
        hu_spray(x,y+5,17,9,1+i%4,i+315);
        hu_spray(x,y+12,16,8,i%3?1:HU_MAPLE,i+111);
    }
}

/* Five saw-toothed leaflets and the highlight along the midrib. */
static void hu_leaf(int x,int y,int u,int v,int ink)
{
    int a=x+u,b=y+v;
    int side=u*u>v*v;
    int direction=(side ? u:v)<0 ? -1:1;
    int len=(side ? u:v)*direction;
    for (int k=0;k<=len;++k) {
        int p=x+u*k/len, q=y+v*k/len;
        int w=1+(len-k)*(k+2)/len;
        if (!(k%4)) ++w;
        int c=ink+1+(k>len/2);
        if (side) {
            dx_stamp(p,q-w,1,w*2,hu_ink[c]);
            dx_stamp(p,q-w,1,w,hu_ink[c+1]);
            if ((k&3)==1) dx_px_ink(p,q-w,hu_ink[c+2]);
        } else {
            dx_stamp(p-w,q,w*2,1,hu_ink[c]);
            dx_stamp(p,q,w,1,hu_ink[c+1]);
            if ((k&3)==1) dx_px_ink(p+w-1,q,hu_ink[c+2]);
        }
    }
    for (int k=4;k<len-2;k+=5) {
        int p=x+u*k/len, q=y+v*k/len;
        int w=(len-k)*(k+2)/len;
        dx_line_ink(p,q,p+u/6-(side?0:w),q+v/6-(side?w:0),hu_ink[ink+1]);
        dx_line_ink(p,q,p+u/6+(side?0:w),q+v/6+(side?w:0),hu_ink[ink+3]);
    }
    dx_line_ink(x,y,a,b,hu_ink[ink+4]);
    if (len>23) {
        int p=x+u*2/3, q=y+v*2/3;
        dx_stamp(p-1,q,3,1,hu_ink[ink+1]);
        dx_stamp(p,q-1,2,1,hu_ink[ink+4]);
        dx_px(p,q-1,0xffefa1);
    }
}

static void hu_leafage(const Dx *s)
{
    static const struct { uint8_t x,y; int8_t u,v; uint8_t ink; } leaves[]={
        {45,2,-14,17,HU_MAPLE},{45,2,6,18,HU_MAPLE},{45,2,17,12,HU_MAPLE},
        {13,2,-22,10,HU_MAPLE},{13,2,1,13,HU_MAPLE},
        {13,207,-23,-24,2},{13,207,20,-14,3},{13,207,37,-4,2},
        {13,207,9,27,2},{13,207,-17,14,1},{70,231,-13,-6,HU_MAPLE},
        {70,231,14,-21,HU_MAPLE},{70,231,30,-2,HU_MAPLE},{70,231,27,14,HU_MAPLE},
        {210,220,21,-10,HU_MAPLE},{210,220,33,6,HU_MAPLE},{210,220,-16,18,HU_MAPLE}
    };
    dx_line(40,223,93,238,0xb15f32);
    for (unsigned i=0;i<sizeof leaves/sizeof *leaves;++i) {
        int y=leaves[i].y;
        if (!dx_clip(y-31,63)) continue;
        int sway=y<32 ? dx_wave(s->t/4)/86:0;
        hu_leaf(leaves[i].x,y,leaves[i].u+sway,leaves[i].v,leaves[i].ink);
    }
}

/* Each bird comes in on its own arc. At the stones the primaries flare,
 * the toes reach past the breast, then the legs absorb the landing.
 * The little hop and turn before departure are separate poses. */
static const uint32_t hu_blue[]={
    0x080c22,0x17254d,0x1c3968,0x20599b,0x417bc7,0x74b7e6,0xb4e4f9,0xfffbd8,
    0xb55d3b,0xbc524a,0xe87a3b,0xffb85a,0xffe5ad,0xf3d7b9,0xa58a78
};
static void hu_wing(int x,int y,int d,int pose,int far)
{
    static const uint8_t crest[]={
    3,80,8,4,125,8,6,4,107,94,5,4,111,186,4,5,92,186,20,8,
    6,64,186,86,8,6,7,48,186,86,8,6,2,6,32,169,241,6,2,6,
    32,116,241,18,4,6,16,116,241,127,121,7,16,128,241,5,18,6,7,0,
    116,8,21,3,6,5,0,116,22,86,4,94,101,4,4,116,3,127,4,84,
    3,18,0,
    };
    static const uint8_t sail[]={
    3,174,176,5,158,24,128,3,5,80,24,128,93,6,107,24,116,19,2,8,
    92,24,116,141,8,23,6,7,64,169,254,94,5,2,7,48,169,141,94,5,
    18,8,16,24,116,3,186,18,8,9,0,94,113,82,5,3,8,5,6,169,
    140,86,6,4,5,177,70,168,18,5,0,101,98,2,4,16,86,34,0,
    };
    static const uint8_t level[]={
    5,125,39,56,7,6,64,55,101,93,2,6,32,94,103,93,34,8,16,94,
    132,4,55,6,3,7,0,94,113,83,93,2,6,94,70,81,39,6,6,177,
    70,5,98,2,5,0,101,93,18,4,16,86,34,0,
    };
    static const uint8_t drop[]={
    3,0,186,3,94,103,4,177,54,5,4,0,101,140,5,192,83,54,5,6,
    32,87,7,110,6,6,48,5,172,81,110,8,64,21,20,6,3,4,135,9,
    92,119,3,20,7,19,4,133,8,111,119,141,4,7,3,18,7,107,82,18,
    0,128,2,6,125,94,2,16,94,4,80,7,2,0,
    };
    static const uint8_t sweep[]={
    3,0,186,3,94,103,3,177,140,3,142,146,4,16,81,140,4,16,85,38,
    5,32,168,110,6,4,32,21,151,5,48,119,86,82,5,48,5,180,7,6,
    64,82,3,4,82,5,64,82,86,121,5,92,128,19,7,5,92,133,95,7,
    5,92,94,16,8,3,111,8,0,
    };
    static const uint8_t gather[]={
    3,0,186,3,94,103,4,0,116,91,4,16,84,140,4,32,83,113,5,48,
    168,84,36,4,64,21,136,5,92,121,86,18,5,111,84,19,2,4,107,6,
    127,0,
    };
    static const uint8_t sailback[]={
    3,80,23,4,107,186,4,4,111,128,127,5,92,116,2,4,5,64,116,121,
    2,6,48,23,6,121,4,6,32,23,91,3,7,5,16,7,101,121,5,0,
    116,91,127,3,169,180,4,177,140,127,4,16,180,2,0,
    };
    static const uint8_t tuck[]={
    4,0,8,23,3,94,103,3,177,140,4,16,101,84,5,32,5,87,4,4,
    48,86,114,3,139,18,0,
    };
    static const uint8_t bankup[]={
    3,48,8,3,48,7,3,32,94,3,32,128,4,32,7,5,4,16,128,4,
    4,16,128,4,4,0,116,3,4,177,5,86,3,116,3,3,84,127,3,5,
    141,0,
    };
    static const uint8_t bankwide[]={
    3,107,8,4,111,8,6,4,92,94,2,4,64,94,5,3,48,116,3,32,
    116,4,16,84,127,3,206,4,3,5,86,0,
    };
    static const uint8_t bankflat[]={
    4,92,23,176,5,32,23,91,86,5,0,23,21,254,4,84,81,141,2,254,
    0,
    };
    static const uint8_t bankdrop[]={
    4,0,23,6,3,194,22,4,0,81,120,4,192,85,6,5,48,5,81,7,
    4,64,168,7,3,92,168,0,
    };
    static const uint8_t bankdown[]={
    3,0,186,2,202,3,206,4,3,0,91,4,16,21,6,4,16,168,7,4,
    32,5,7,4,32,4,7,3,48,7,0,
    };
    static const uint32_t dusk[]={0x0a1538,0x122348,0x1c3968,0x20599b,0x3971ad,0x558ac1,0x8dbbdf,0xb4e4f9};
    static const int8_t rise[]={14,10,5,1,1,1,9,1};
    const uint8_t *cel=pose==0?crest:pose==1?sail:pose==2?level:pose==3?drop:
                       pose==4?sweep:pose==5?gather:pose==6?sailback:tuck;
    if(far==2) {
        static const int8_t back[]={11,8,4,1,1,1,8,1};
        cel=pose==0?bankup:pose==2?bankflat:pose==3?bankdrop:pose==4?bankdown:bankwide;
        hu_cel(x-d,y-back[pose]-2,cel,dusk,0,d<0);
    } else hu_cel(x-d,y-rise[pose],cel,far?dusk:hu_blue,0,d<0);
}
/* phase, horizontal distance from the perch, crown height, tail angle,
 * spread, distance from toe to breast and forward reach of the toes. */
static const int8_t hu_creek[][7]={
    {  0,121, 15,-4,0,0,-3}, { 12,107, 21,-6,0,0,-3},
    { 24, 90, 34,-8,1,0,-3}, { 36, 69, 46,-6,1,0,-3},
    { 48, 48, 50,-3,0,0,-3}, { 59, 32, 61,-4,1,0,-3},
    { 70, 19, 78,-7,1,1,-2}, { 77, 11, 85,-1,2,3, 0},
    { 85,  5, 91, 5,3,6, 2}, { 93,  1, 96, 8,3,8, 1},
    {100,  0, 99, 7,2,6, 0}, {105,  0,103, 3,2,2, 0},
    {111,  0,102,-2,1,3, 0}, {119,  0,100, 0,0,5, 0},
    {127,  0,101, 2,0,4, 0}
};
static const int8_t hu_fall[][7]={
    {  0, 13,-24,-8,0,0,-3}, { 12,  5, -5,-8,0,0,-3},
    { 25, -3, 15,-7,1,0,-3}, { 36, -8, 34,-5,1,0,-3},
    { 47,-12, 52,-6,1,0,-3}, { 58,-10, 69,-8,1,0,-2},
    { 68, -3, 84,-6,2,2,-1}, { 76,  7, 94, 1,3,5, 2},
    { 82, 11,100, 7,3,7, 1}, { 88,  9,104, 6,2,6, 0},
    { 93,  9,108, 1,2,2, 0}, { 99,  9,106,-2,1,4, 0},
    {104,  7,103,-1,1,4, 1}, {109,  4,101, 1,1,3, 1},
    {115,  1,104, 3,0,6, 1}, {120,  0,107, 0,0,3, 0},
    {127,  0,106, 2,0,4, 0}
};
static const int8_t hu_push[][7]={
    {  0,  0,101, 2,0,4, 0}, {  8,  0,100, 0,1,5, 0},
    { 14,  0,103,-3,1,2, 0}, { 20,  0, 99,-2,2,6, 0},
    { 26,  3, 97, 1,2,3, 0}, { 33,  5,101, 0,2,4, 0},
    { 38,  5,103,-2,2,2, 0}, { 44,  5, 97, 2,3,8, 0},
    { 52, 10, 87, 7,2,5,-2}, { 60, 18, 73, 7,1,2,-2},
    { 69, 31, 59, 5,0,1,-3}, { 80, 48, 51, 1,1,0,-3},
    { 92, 70, 47, 0,1,0,-3}, {103, 91, 44, 2,0,0,-3},
    {115,113, 47, 4,0,0,-3}, {127,126, 31, 6,0,0,-3}
};
static const int8_t hu_lift[][7]={
    {  0,  0,106, 2,0,4, 0}, {  8,  0,108,-4,1,2, 0},
    { 15,  0,104,-1,2,6, 0}, { 23,  1,101, 1,2,3, 0},
    { 28,  2,107,-1,2,3, 0}, { 33,  2,108,-3,2,2, 0},
    { 39,  2,102, 3,3,8, 0}, { 47,  1, 92, 8,3,5,-1},
    { 55,  0, 81, 8,2,3,-2}, { 64,  0, 68, 8,1,0,-3},
    { 74,  2, 56, 7,1,0,-3}, { 85,  4, 43, 7,0,0,-3},
    { 96,  5, 29, 7,1,0,-3}, {107,  5, 13, 8,0,0,-3},
    {118,  4, -5, 8,0,0,-3}, {127,  2,-25, 8,0,0,-3}
};

static void hu_birds(const Dx *s)
{
    if (!dx_clip(0,133))return;
    static const uint8_t jay[]={
    3,92,176,4,48,176,91,4,16,113,52,6,32,4,191,81,133,6,191,222,
    149,21,203,8,16,149,1,21,3,18,81,7,32,233,7,5,18,241,7,32,
    160,14,120,20,7,8,32,13,138,12,119,98,4,6,48,31,126,28,18,4,
    64,31,123,0,
    };
    static const uint8_t dart[]={
    3,64,236,5,48,94,132,7,6,32,128,53,173,82,8,16,6,4,33,19,
    37,121,7,191,222,1,18,155,4,8,16,149,1,21,3,190,127,6,32,183,
    128,8,141,6,48,134,28,29,6,4,92,15,165,0,
    };
    static const uint8_t flare[]={
    3,92,236,4,48,176,101,4,32,202,102,7,16,6,4,191,81,133,6,191,
    222,149,21,203,8,16,149,1,21,3,18,81,7,32,233,7,5,18,241,7,
    32,160,14,120,4,82,8,32,13,138,12,119,98,5,6,48,31,126,28,118,
    6,64,31,28,27,2,4,92,47,13,0,
    };
    static const uint8_t swivel[]={
    4,48,7,236,4,32,94,132,5,16,94,113,83,8,16,4,17,5,20,17,
    2,7,16,222,1,18,222,149,5,16,18,33,190,7,16,6,90,1,179,7,
    6,0,119,150,28,121,7,0,121,11,45,123,119,7,96,28,13,12,15,86,
    6,48,15,28,15,2,0,
    };
    static const uint8_t rising[]={
    3,48,236,4,32,94,91,5,16,94,37,20,5,142,4,191,120,6,237,222,
    149,21,203,8,0,149,1,21,3,18,81,7,32,175,7,5,18,241,6,32,
    160,14,181,82,8,32,13,138,12,119,86,121,7,48,31,126,28,18,20,6,
    92,31,28,3,118,4,107,47,18,0,
    };
    for(int i=0;i<2;++i){
        int state=s->animal[i+1];
        if((!state && s->v[0]<(i?102:61)) || state==1 || state==-128)continue;
        int u=state<0?-state-1:state?state-1:127;
        int8_t p[6];
        const int8_t (*keys)[7]=state<0 ? (i?hu_lift:hu_push) : (i?hu_fall:hu_creek);
        while(u>keys[1][0])++keys;
        hu_pose(keys[0],keys[1],7,u,p);
        int trip=p[0]+dx_clamp(p[0]-80,0,52);
        int x=i?172+trip:139-trip;
        int y=p[1], slope=p[2],fan=p[3],toe=y+8+p[4];
        int turn=state<0 ? u+(i?5:0):0;
        int diving=i && state>0 && u>=46 && u<79;
        int face=turn>=18 && turn<31;
        int d=(i?1:-1)*(turn>25?-1:1);
        int land=u+(i?12:0);
        int wing=-1, soaring=0, brake=0;
        if(state>0 && land<113) {
            if(land>=106)wing=7;
            else if(land>=102)wing=6;
            else if(land>=97)wing=0;
            else {
                static const uint8_t fold[]={0,1,2,3,4,5,7,6};
                wing=fold[((u*5+i*7)/16)&7];
            }
            soaring=land<77 && !diving;
            brake=!soaring;
        } else if(state<0 && turn>=32) {
            if(turn<36)wing=7;
            else if(turn<40)wing=6;
            else if(turn<45)wing=0;
            else {
                static const uint8_t flight[]={1,2,3,4,5,7,6,0};
                wing=flight[((turn-45)*5/16)&7];
            }
            soaring=turn>55;
            brake=!soaring;
        }
        int still=dx_clamp(state<0?7-u:u-120,0,7);
        int pulse=s->t+32*i;
        y-=dx_wave(pulse+32)*still/(7*106);
        slope+=dx_wave(pulse+19)*still/(7*43);
        if(!dx_clip(y-13,37))continue;

        /* Tail shafts fan to slow the approach. The near leg on the
         * stone is a pixel brighter than the one across the breast. */
        int h=x+d*4, k=y+7, end=x+d*(14-slope*slope/18);
        if(face){h=x;k=y+6;end=x+(25-turn)/2;slope=5;}
        if(diving){h=x;k=y+5;end=x+(u-61)/2;slope=-7+(u-46)/3;}
        if(fan>0)dx_quad(h,k-1,end,k+slope-fan,end,k+slope+fan,h,k+1,hu_blue[2]);
        for(int j=-1;j<=1;++j){
            int z=k+slope+j*(fan+1);
            dx_line(h,k,end,z,hu_blue[3-j]);
            dx_px(end,z,hu_blue[j<0?6:1]);
        }
        if(wing>=0 && wing!=7 && wing!=5)
            hu_wing(x+(soaring?d:-d),y+6,-d,wing,soaring?2:1);
        if(p[4])for(int j=-1;j<=1;j+=2){
            int a=x+j*2;
            int b=a-d*p[5];
            dx_line(a,y+8,b,toe,hu_blue[j==d?1:0]);
            dx_line(b+d,toe,b-d,toe,hu_blue[0]);
            dx_px(b-2*d,toe,hu_blue[10]);
        }
        const uint8_t *body=face||diving?swivel:soaring?(slope>3?rising:dart):brake?flare:jay;
        hu_cel(x-7*d+(d<0),y,body,hu_blue,0,d<0);
        if(wing>=0)hu_wing(x+d*(soaring?1:2),y+6,d,wing,0);
        if(still==7 && ((pulse+62)&255)<8)
            dx_box(x-2*d-1,y+4,3,1,hu_blue[3]);
    }
}

static void hu_near(const Dx *s,int put)
{
    int at=0,shift=(s->v[4]-64)/3;
    for(int y=s->y0<61?61:s->y0;y<s->y1 && y<126;y++) {
        int edge=25-shift-15*y/152+dx_wave(y/2+25)/99+16;
        dx_edge(put,&at,y,0,edge);
    }
}
static void dx_hudson(const Dx *s)
{
    if(dx_still(s)){
        /* Both cached strips are fully covered by the sky and ground. */
        if(s->pass==DX_PLATE)hu_grass(s);
        hu_depth(s);
        hu_ground(s);
        hu_sun(s);
        hu_banks(s);
        hu_ring(s);
        hu_log(s);
    }
    if(!dx_live(s))return;
    if(dx_clip(61,78)){
        int shift=(s->v[4]-64)/3;
        int crossing=s->deer || (s->v[0]>=20 && shift<0);
        if(crossing)hu_near(s,0);
        hu_deer(s);
        if(crossing)hu_near(s,1);
        if(dx_clip(95,52)) {
            hu_grass(s);
            dx_glow(69,117,25,6,0xffba2d,70+s->hit/4);
        }
        int breeze=dx_wave(s->t/4)/75;
        for(int i=0;i<12;i++){
            int a=24-shift/2+(i%4)*5+dx_wave(i*8)/17;
            int y=81+i*5;
            dx_line(30-shift,131,a,y,0x60492b);
            hu_spray(a+breeze,y,8,6,3+i%5,i+89);
        }
        hu_spray(8-shift,106,17,10,0,74);
        hu_spray(13-shift,117,21,9,1,90);
    }
    hu_birds(s);
    hu_red(s);
    hu_leafage(s);
    hu_motes(s);
}
