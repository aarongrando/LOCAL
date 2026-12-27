/* SPDX-License-Identifier: GPL-3.0-only */
/* Downshore.  All movement is sampled from the same sixteen-bar transport.
 * Positions are absolute LCD pixels.  No history or secondary image. */
enum {
    DS_INK=0x11132b, DS_PLUM=0x352847, DS_BLUE=0x313e63, DS_STEEL=0x5c7d99,
    DS_SEA=0x729dae, DS_FOG=0xbadadc, DS_WHITE=0xfffbd5, DS_CREAM=0xffe1a0,
    DS_HONEY=0xffb236, DS_OIL=0xe77a22, DS_RUSSET=0xa03a22, DS_WINE=0x631d2b
};

/* Sixteen subdivisions per entry keep small movements smooth at the
 * far edge of the pan. This is also the arc followed by the spoon. */
static int ds_sine(int u)
{
    int p=u&1023;
    return (dx_wave(p/16)*(16-p%16)+dx_wave(1+p/16)*(p%16))/16;
}

#if defined(__GNUC__) || defined(__clang__)
#define DS_DRAW static __attribute__((noinline)) void
#else
#define DS_DRAW static void
#endif

/* Tilt a short reflected arc into the plane of the cut or of the water. */
static void ds_arc(int x,int y,int rx,int ry,int tilt,int a,int n,uint32_t c)
{
    int px=x,py=y;
    for(int i=a;i<=a+n;i+=2) {
        int u=dx_wave(i+16);
        int p=x+u*rx/127,q=y+(dx_wave(i)*ry+u*tilt)/127;
        /* A small arc often stays on its last pixel. */
        if(i==a+2 || (i>a && (p!=px || q!=py))) dx_line(px,py,p,q,c);
        px=p; py=q;
    }
}

/* A cut is thick on the water side. Graded layers of sheathing and a
 * slit in one of the outer leaves keep the cross section intelligible. */
static void ds_leek(int x,int y,int r,int tilt,int leaf)
{
    int h=(r*5+4)/8, depth=1+r/5, width=1+r/8;
    dx_tilt(x,y+depth,r,h,tilt,0x383d23);
    dx_tilt(x,y+depth-1,r,h,tilt,leaf?0x747728:0x296438);
    /* Ribbed skin of the lower stalk, brighter on the fire side. */
    for(int i=-r+1;i<r;i+=2) {
        int j=y+tilt*i/r+h-i*i*h/(r*r+2);
        dx_box(x+i,j,1,depth-1,i<0?0xb2ad38:0x606d21);
    }
    dx_tilt(x,y,r,h,tilt,leaf?0x53691c:0x2a6018);
    dx_tilt(x,y,r-1,h-1,tilt,leaf?0xdac74d:0x82c827);
    ds_arc(x,y,r-1,h-1,tilt,31,24,0xffe572);
    ds_arc(x,y+depth-1,r-1,h-1,tilt,2,12,0x93922a);
    int a=r-width,b=h-width;
    while(a>=3 && b>=2) {
        dx_tilt(x,y,a,b,tilt,leaf?0x998526:0x56851d);
        dx_tilt(x,y,a-1,b-1,tilt,leaf?0xffe775:0xd3e954);
        a-=width+1; b-=width; tilt=tilt*2/3;
    }
    if(leaf==1) dx_tilt(x,y,r/4,h/4,0,0xc29e21);
    else {
        dx_tilt(x,y,r/3,h/3,0,0x816320);
        dx_tilt(x,y+1,r/3-1,h/3,0,DS_HONEY);
    }
    dx_box(x-r/2,y-h-tilt/2,3,1,DS_WHITE);
    dx_box(x+r/3,y+h+tilt/3+depth,3,1,0xffde64);
}

/* A ham shoulder cut by hand. The bevels, band of fat and little flecks
 * of cured meat all follow the same oblique plane as the slice turns. */
DS_DRAW ds_ham(int x,int y,int r,int tilt,int cut)
{
    static const int8_t bevel[][2]={
        {-16,-6},{-7,-9},{6,-10},{14,-5},{15,1},{12,3},{12,7},{-3,5},{-12,8}
    };
    static const int8_t tears[][9]={
        {1,1,3,-5,0,2,-1,1,0},
        {-1,-4,1,2,0,2,-2,2,0},
        {3,-2,3,-4,-1,1,-1,-3,-1}
    };
    int flip=(cut&1)?-1:1;
    int p[18],d=2+r/4;
    for(int i=0;i<9;i++) {
        int a=bevel[i][0]*flip;
        p[2*i]=x+a*r/16;
        p[2*i+1]=y+((bevel[i][1]+tears[cut%3][i])*r+tilt*a)/16;
    }
    for(int i=3;i<9;i++) {
        int j=(i+1)%9;
        int a=p[i*2],b=p[i*2+1],c=p[j*2],e=p[j*2+1];
        dx_quad(a,b,c,e,c,e+d,a,b+d,(i==5||i==6)?0xbd3e46:0x882734);
        dx_line(a,b+d,c,e+d,0x92251f);
        if(i>=5 && i<8) dx_line(a,b+1,c,e+1,0xff9371);
        if(i>=5 && i<8) for(int j=1;j<5;j++) {
            int u=a+(c-a)*j/5,v=b+(e-b)*j/5;
            dx_box(u,v+2,1,d-j%2-1,j&1?0xe36956:0x8c312f);
        }
    }
    dx_poly(p,9,cut&1?0xd95852:0xc84948);
    dx_quad(p[0],p[1],p[2],p[3],p[4],p[5],x,y,0xf57665);
    for(int i=0;i<r+5;i++) {
        uint32_t k=dx_rand(i+89);
        int a=(int)(k%r)-r/2;
        int b=(int)((k>>8)%(r*2/3))-r/3;
        int u=x+a, v=y+b+tilt*a/r;
        dx_line(u,v,u+flip*((int)(k>>23)%5),v+1,i&1?0xff9480:0xb73b44);
    }
    for(int i=0;i<3;i++) {
        int a=p[i*2],b=p[i*2+1],c=p[i*2+2],e=p[i*2+3];
        dx_quad(a,b,c,e,c,e+2+r/6,a,b+1,0xffae78);
        dx_line(a,b,c,e,0xffe6b7);
    }
    /* A folded strip of ivory fat down the outer corner. */
    dx_quad(p[0],p[1],p[0]+flip*r/3,p[1]+1,p[16]+flip*r/6,p[17]-d,p[16],p[17]+2,0xffae79);
    dx_line(p[0],p[1],p[16],p[17]-1,0xffdeb0);
    dx_box(p[0],p[1],2,1,DS_WHITE);
    dx_line(p[6],p[7],p[8],p[9],0x923436);
    if(r>10) {
        dx_line(p[6]-flip,p[7]+1,p[8]-flip,p[9],0xff8160);
        dx_line(p[6]-flip*3,p[7]+2,p[8]-flip*5,p[9]+r/4,0xa83843);
        dx_line(p[2],p[3]+1,p[0],p[1],0xffecbf);
    }
    dx_line(p[14],p[15],p[12],p[13],0xffc684);
    dx_box(x-r/3,y+r/2+d,4,1,DS_CREAM);
}

/* Sunrise seen through the open side of a tent. A single long swell
 * runs into a little broken line of foam and pulls away again. */
DS_DRAW ds_shore(int t)
{
    dx_grad(0,0,240,14,0xb37098,0xffb386);
    dx_grad(0,13,240,15,0x544873,0x257185);
    dx_grad(0,27,240,31,0xc88981,DS_BLUE);
    dx_glow(49,11,70,27,0xff814c,180);
    for(int i=0;i<36;i++) {
        uint32_t k=dx_rand(i+55);
        int x=k%162, y=(int)((k>>10)%13)-2;
        int w=2+(k>>17)%11;
        dx_oval(x,y,w,1+(i&1),x<77?0xe47874:0x976289);
        dx_box(x-w,y+1,w+4,1,x<77?0xff9a63:0xd17b88);
    }
    DX_PAINT(0,0,
        DX_GLOW(48,10,23,13,0xffb945,208),DX_DISC(48,10,4,DS_WHITE),
        DX_BOX(32,9,28,1,DS_CREAM),DX_BOX(0,13,154,1,0x523d60));
    for(int x=0;x<146;x++) {
        int phase=t/4+x/2;
        int y=29-x/10+dx_wave(phase)/95+dx_wave(t/8)/53;
        uint32_t h=dx_rand(x/2);
        dx_box(x,y-6,1,6,0x244965);
        dx_box(x,y-3,1,3,0x647f9c);
        int foam=(h>>7)%3;
        dx_box(x,y-foam,1,2+foam,dx_wave(phase*2)>17?DS_FOG:0x947f99);
        dx_px(x,y-foam-1,DS_WHITE);
        dx_px(x,y+3,0xfcb88d);
    }
    for(int i=0;i<160;i++) {
        uint32_t k=dx_rand(i+624);
        int x=k%159, y=14+(k>>9)%21;
        int j=dx_wave(t/2+i*11)/54;
        dx_box(x+j,y,1+(k>>16)%8,1,(i&1)?0xad7888:0x856b88);
    }
    dx_glow(48,24,23,19,0xff7132,167);
    for(int i=0;i<29;i++) {
        uint32_t k=dx_rand(i+289);
        int x=47+(int)(k%14)-7+dx_wave(t/2+i*17)/38;
        dx_box(x,13+(k>>8)%22,2+(i%6),1,i%3?DS_CREAM:DS_WHITE);
    }
    /* Guy rope, pole, seams and the windward fly. */
    dx_quad(179,0,239,0,239,57,168,18,0x0b1b31);
    for(int i=0;i<7;i++) {
        int x=182+i*10,y=16+i*4;
        dx_quad(x,0,x+9,0,x-9,y,x-14,y-2,i&1?0x17405a:0x12314b);
        dx_line(x,0,x-14,y,DS_STEEL);
        dx_line(x-1,0,x-15,y,0x274c69);
    }
    for(int i=0;i<4;i++) {
        dx_line(162+i,0,145+i,31,i==0?0xffad6d:DS_PLUM);
        dx_line(172+i,0,165+i,34,i==0?0xe37c4a:DS_INK);
    }
    for(int i=0;i<4;i++) dx_line(167,11+i,175,14+i,i&1?0x7e3c31:0xe39a66);

    /* Old steel flask, reflecting the warm beach in its silver cap. */
    DX_PAINT(0,0,
        DX_BOX(213,29,31,55,0x111e2a),DX_BOX(214,29,11,45,0x3c524b),
        DX_BOX(215,29,3,40,0xc87843),DX_BOX(221,29,4,40,0x596354),
        DX_BOX(215,9,29,19,DS_INK));
    for(int i=0;i<9;i++) {
        int x=216+3*i;
        uint32_t m=(uint32_t[]){0xd86c39,0xffb265,0xffda98,0x93555c,0x626181,
                                  0x4c405d,0x332e46,0x455070,0x8b7992}[i];
        dx_box(x,9,3,15,m);
        dx_line(x,10,x,22,dx_mix(m,DS_INK,70));
    }
    DX_PAINT(0,0,
        DX_OVAL(231,9,15,4,DS_FOG),DX_OVAL(232,9,12,3,DS_BLUE),
        DX_OVAL(233,10,11,2,DS_INK),DX_BOX(218,10,6,1,DS_WHITE),
        DX_LINE(216,22,228,25,DS_CREAM),DX_LINE(218,26,233,29,0xa36743));
    for(int i=0;i<28;i++) {
        uint32_t k=dx_rand(i+300);
        dx_px(214+k%26,30+(k>>8)%24,i&1?0xf5b667:DS_BLUE);
    }
}

DS_DRAW ds_beach(const Dx *s)
{
    dx_grad(0,55,240,185,0x54485c,0x20192e);
    if(dx_clip(0,85)) ds_shore(s->t);
    /* Wet stones and grains of quartz at the edge of the coals. */
    for(int i=0;i<330;i++) {
        uint32_t k=dx_rand(i+425);
        int y=35+(k>>12)%210;
        if(!dx_clip(y-7,15)) continue;
        int x=k%49;
        if(k&2048) x=239-x;
        int d=1+(k>>19)%5;
        if(y<88 && x>215) continue;
        if(y>218) d+=2;
        dx_oval(x-1,y+1,d+2,d/2+1,DS_INK);
        dx_oval(x,y,d,d/2+1,(k&128)?DS_PLUM:DS_BLUE);
        dx_oval(x-1,y-1,d*2/3,d/4,(k&64)?0x805867:DS_STEEL);
        dx_box(x-d/2,y-d/2,1+d/3,1,(k&256)?0xfab98c:DS_FOG);
    }
    if(!dx_clip(155,85)) return;
    DX_PAINT(0,0,DX_OVAL(122,208,103,55,DS_INK),DX_GLOW(114,226,104,48,0xea3011,222));
    /* Coals appear and gutter in pockets, staggered by three sixteenths. */
    for(int i=0;i<58;i++) {
        uint32_t k=dx_rand(i+160);
        int x=25+k%190, r=x-120;
        int y=242-r*r/159+(int)((k>>12)%16)-6;
        int u=dx_wave((s->t*(1+(i&1)))/2+i*17);
        int w=3+(k>>8)%6,h=9+u/22+s->v[2]/15;
        dx_oval(x,y,w,h,0xcd210f);
        dx_quad(x-w/2,y,x+u/32,y-h-8,x+w/2,y-3,x+w,y+2,0xff7614);
        dx_quad(x-w/2,y+2,x+u/22,y-h-4,x+w/2,y-2,x,y+6,0xffc42a);
        if(k&16) dx_line(x,y,x-u/47,y-h/2,0xfff57d);
        if(i%3==1) dx_box(x+u/24,y-h-3,1,3,DS_CREAM);
    }
    for(int i=0;i<4;i++) {
        int x=10+i*73;
        for(int j=0;j<7;j++)
            dx_line(x+j,240,64+i*36+j,142,j==0?0xab4735:j==2?0x35203c:DS_INK);
    }
    for(int i=0;i<8;i++) {
        dx_line(0,180+i,142,252+i,i==1?0x8c473c:DS_INK);
        dx_line(108,252+i,239,193+i,i==1?0x773635:DS_INK);
    }
    for(int i=0;i<45;i++) {
        uint32_t k=dx_rand(i+750);
        int x=k%97,y=213+x/3+(k>>7)%9;
        if(k&128) x=239-x;
        int r=3+(k>>12)%10;
        dx_oval(x,y,r,r*2/3,DS_INK);
        dx_oval(x-1,y-2,r-2,r/2,i%3?DS_PLUM:0x412934);
        dx_box(x-r/2,y-r/2-2,r,1,i%4?0x8c4a3f:0xeb7a49);
    }
    DX_PAINT(0,0,DX_GLOW(31,201,44,49,0xff4517,105),DX_GLOW(203,223,34,38,0xff4e20,93));
    /* Quartz catches both the blue sky and the embers. */
    dx_poly((int[]){5,224,12,214,25,212,34,222,30,228,15,230},6,0x6e5260);
    DX_PAINT(0,0,
        DX_QUAD(10,221,16,214,25,212,20,222,0xd4b1ac),
        DX_QUAD(20,222,25,212,34,222,27,225,0xe78761),
        DX_LINE(15,215,24,213,DS_CREAM),DX_BOX(17,216,4,2,DS_FOG));
    for(int i=0;i<60;i++) {
        uint32_t k=dx_rand(i+1051);
        int x=k%82, y=211+x/3+(k>>7)%23;
        if(k&128) x=239-x;
        dx_box(x,y,1+i%3,1,i%4?0x915149:0xd9855b);
    }
}

/* The enamel, its rolled lip and the curved firelit foot are cross
 * sections of the same ellipse. One byte per column of the near half. */
static const uint8_t ds_edge[120]={76,76,76,76,76,76,76,76,76,76,76,76,76,76,75,75,75,75,75,75,75,75,75,75,74,74,74,74,74,74,74,73,73,73,73,73,72,72,72,72,72,71,71,71,71,70,70,70,70,69,69,69,68,68,68,67,67,67,66,66,66,65,65,65,64,64,63,63,62,62,62,61,61,60,60,59,59,58,58,57,56,56,55,55,54,53,53,52,51,51,50,49,48,48,47,46,45,44,43,43,42,41,40,38,37,36,35,34,32,31,30,28,26,25,23,21,18,15,12,7};
static const uint8_t ds_inset[113]={69,69,69,69,69,69,69,69,69,69,69,69,69,69,68,68,68,68,68,68,68,68,68,68,67,67,67,67,67,67,66,66,66,66,66,66,65,65,65,65,64,64,64,64,63,63,63,63,62,62,62,61,61,61,61,60,60,59,59,59,58,58,58,57,57,56,56,55,55,54,54,54,53,52,52,51,51,50,50,49,48,48,47,47,46,45,44,44,43,42,41,41,40,39,38,37,36,35,34,33,32,30,29,28,26,25,23,21,19,17,14,11,6};
static const uint8_t ds_foot[107]={67,67,67,67,67,67,67,67,67,67,67,67,67,66,66,66,66,66,66,66,66,66,66,65,65,65,65,65,65,64,64,64,64,64,63,63,63,63,63,62,62,62,62,61,61,61,60,60,60,59,59,59,58,58,58,57,57,57,56,56,55,55,54,54,54,53,53,52,52,51,50,50,49,49,48,48,47,46,46,45,44,43,43,42,41,40,39,39,38,37,36,35,34,33,31,30,29,28,26,25,23,21,19,17,14,11,6};

DS_DRAW ds_pot(const Dx *s)
{
    for(int x=1;x<240;x++) {
        int d=x<120?120-x:x-120;
        int back=98-ds_edge[d],front=98+ds_edge[d];
        int base=d<=106?165+ds_foot[d]:165-(d-106)*5;
        uint32_t k=dx_rand(x+302),grain=dx_rand(x/3+240);
        if(base-front>4 && dx_clip(front,base-front+1)) {
            /* The outside is scoured teal, soot-black where the flame
             * has licked the side. Put the orange reflection under it. */
            int h=base-front;
            int q=(grain>>9)%29+(k>>7)%15;
            uint32_t copper=dx_mix(0x173447,0x46817b,q+dx_clamp(125-x/2,0,110));
            if(x>172) copper=dx_mix(copper,DS_INK,78+(x-173)*2);
            int heat=dx_clamp(9+(int)(k%11)+(102-x)/5+dx_wave(x*2)/19,3,h-1);
            int soot=dx_clamp((x-116)/3+(int)(grain%10)+dx_wave(x)/26+dx_wave(x*3)/24,1,h-1);
            int flick=dx_wave(s->t/2+x/3)+dx_wave(s->t/4+x);
            dx_box(x,front,1,h+1,0x150e23);
            dx_box(x,front+3,1,h-5,copper);
            dx_box(x,base-heat,1,heat-1,dx_mix(copper,0xe54c21,92+flick/7));
            dx_box(x,base-heat/2,1,heat/2,dx_mix(0xb23317,0xff9628,123+flick/3));
            dx_box(x,base-soot,1,soot-1,dx_mix(0x160f22,0x4b2432,q*3));
            dx_box(x,front+4,1,dx_clamp(3+grain%6,1,h-4),dx_mix(copper,DS_INK,88));
            if(d<100 && grain%6==0)
                dx_wash(x,front+8,1,7+k%11,0xb14b29,90);
            if(x<37) dx_wash(x,front+2,1,h-5,0xf3682d,dx_clamp(229-5*x,0,210));
            if(x%5==1) dx_box(x,base-soot-2,1,2,0x652e2c);
            if(k&32) dx_box(x,base-1,1,1,0xf64a18);
        }
        if(!dx_clip(back,front+5-back)) continue;
        int start=d<=112?98-ds_inset[d]:98;
        int end=d<=112?98+ds_inset[d]:98;
        /* Backlit white enamel with a thin tea stain inside the rim. */
        dx_box(x,back,1,front+5-back,DS_INK);
        if(d<=112) {
            int q=dx_clamp(x-126,0,106);
            uint32_t wall=dx_mix(0x987260,0xffc485,q*2+(k%20));
            dx_box(x,start,1,end-start+1,wall);
            dx_box(x,start,1,2+(k%4),dx_mix(wall,0x553037,60));
            dx_box(x,start+9,1,2,dx_mix(wall,0x682c25,62));
            if(k%5==1) dx_box(x,start+1,1,1+(k>>4)%6,0x502931);
            if(k&16) dx_px(x,start+5+k%8,0x733828);
            if(k%11==0) dx_box(x,start+8,1,2,0xfab87e);
        }
    }
    /* Scratches, pinholes and islands of rust. */
    if(dx_clip(123,112)) for(int i=0;i<360;i++) {
        uint32_t k=dx_rand(210+i);
        int x=19+k%201,d=x<120?120-x:x-120;
        int a=106+ds_edge[d], b=160+ds_foot[d], height=b-a;
        if(height<=0) continue;
        int y=a+(k>>10)%height;
        if(!dx_clip(y-3,10)) continue;
        int w=1+(int)((k>>7)%3)+(i%8==6);
        uint32_t c=i%5?0x28202a:0x9c4530;
        dx_box(x,y,w,1,c);
        if(i%5==1) {
            dx_box(x+1,y-1,w-1,3,c);
            dx_box(x+2,y-2,1,w+4,0x673636);
            dx_px(x+1,y-1,0xbe6944);
        } else if(i&1) dx_box(x,y-2,1,2,0x588386);
    }
    /* The heat brightens the blue-black rim from underneath. */
    dx_glow(54,208,48,29,0xff4e20,66+s->v[2]);
    dx_glow(98,225,31,31,0xff821a,104+dx_wave(s->t/2)/4+s->hit/6);
}

/* A floating slice can disappear just behind the front lip. */
DS_DRAW ds_rim(void)
{
    if(!dx_clip(20,160)) return;
    for(int x=1;x<240;x++) {
        int d=x<120?120-x:x-120;
        int back=98-ds_edge[d],front=98+ds_edge[d];
        int start=d<=112?98-ds_inset[d]:98;
        int end=d<=112?98+ds_inset[d]:98;
        uint32_t k=dx_rand(x+302);
        /* Two bright filaments and broken chips in the dark blue roll. */
        for(int side=0;side<2;side++) {
            int u=side?end+1:back,v=side?front+3:start-1;
            if(!dx_clip(u,v-u+1)) continue;
            dx_box(x,u,1,v-u+1,DS_INK);
            uint32_t n=dx_rand((x+side*173)/4);
            uint32_t light=side?0x81b6ba:0xf9b380;
            int a=u+(v-u)/3;
            dx_box(x,u+1,1,v-u-2,(n&32)?0x182440:0x202e48);
            dx_box(x,u+1,1,1,dx_mix(0x496380,light,88+n%163));
            if(k%4) dx_px(x,a,0x375173);
            if((n%4==1 || (n&4 && k%5==0)) && v-u>=4) {
                dx_box(x,u+1,1,1+(k>>4)%4,side?0xe6c6b7:0xf69565);
                dx_px(x,u,DS_CREAM);
            }
            if((n&16) && (k%4)) dx_px(x,u,side?0xff9954:DS_CREAM);
            if(side && k%5) dx_px(x,v,x<115?0xb14829:0x543034);
        }
        if(d>112) {
            dx_box(x,94,1,10,dx_mix(0x182440,0x34415b,k%87));
            if(d==118) dx_box(x,90,1,17,0xb1735a);
        }
    }
    /* Cool chips through the blue enamel, undercut by a hairline of
     * rust. The triangular wear marks run along, not across, the lip. */
    static const uint8_t scars[]={21,35,52,63,72,78,110,124,155,161,177,197,213};
    for(int i=0;i<13;i++) {
        for(int j=0;j<4+i%5;j++) {
            int x=scars[i]+j,d=x<120?120-x:x-120;
            int y=99+ds_inset[d];
            int h=1+dx_rand(i*6+j)%4;
            dx_box(x,y,1,h,i&1?0xe0bda9:0xbba5a1);
            if(j==0 || j==2) dx_box(x,y,1,1,DS_WHITE);
            if(h<3) dx_px(x,y+h,0xad6443);
        }
    }
}

/* The hinge axis is a chord across the near left face. Each bracket
 * follows the tangent of the cup at its own rivet. The rolled edge is
 * a full row of enamel above the bracket even at the steeper end. */
static void ds_mount(int x,int y,int slope)
{
    dx_shade(x+1,y+3,9,12,0x150d22,132);
    for(int i=0;i<3;i++) {
        int w=6-i,h=9-i;
        dx_quad(x-w,y-h-slope,x+w,y-h+slope,x+w,y+h+slope,x-w,y+h-slope,
                i==0?0x150e20:i==1?0x98513b:0x412637);
    }
    dx_line(x-5,y-8-slope,x+4,y-8+slope,0xe38348);
    dx_line(x+5,y-6+slope,x+5,y+6+slope,0x1a1326);
    /* Rivets and a collar behind the bent end of the arm. */
    for(int j=-1;j<=1;j+=2) {
        int v=y+5*j;
        dx_disc(x+2,v,2,0x171527);
        dx_disc(x+2,v-1,1,0xa46549);
        dx_px(x+1,v-2,0xffc683);
    }
    DX_PAINT(x-5,y-4,
        DX_OVAL(3,4,6,5,0x151325),DX_OVAL(2,4,5,4,0x855447),DX_BOX(0,0,5,1,0xd6b891),
        DX_DISC(2,4,3,0x1a1929));
}

/* Rounded cylinders. The arms project at about 45 degrees and the
 * grip is parallel to the two hinge pins in the plane of the stove. */
static void ds_pipe(int x,int y,int a,int b,int r,uint32_t col)
{
    int v=(x-a)*(y-b)<0, u=v?(3*r+2)/4:-(r+1)/2;
    int h=v?u:r;
    dx_quad(x-u,y-h,x+u,y+h,a+u,b+h,a-u,b-h,col);
    dx_disc(x,y,r,col);
    dx_disc(a,b,r,col);
}

DS_DRAW ds_handle(int far)
{
    /* Rotate the pair 180 degrees about the pot axis. The grip drops
     * four pixels on either side of the pan as the handles fold. The
     * far brackets and most of their steel arms hide behind the rim. */
    if(!dx_clip(far?28:150,far?50:74)) return;
    if(!far) {
        ds_mount(32,169,3);
        ds_mount(79,190,1);
    }
    /* One continuous U of steel, rounded where it turns into the
     * sleeve. Third column gives the drop from the hinge in elevation. */
    static const uint8_t bend[][3]={
        {29,169,0},{12,187,3},{11,191,4},{14,194,4},
        {52,211,4},{56,211,4},{60,208,3},{76,190,0}
    };
    int x=0,y=0,a=0,b=0;
    for(int r=4;r>=2;r--) {
        uint32_t col=r==4?0x120e21:r==3?(far?0x5c4144:0xb6532d):0x576175;
        for(int i=0;i<8;i++) {
            a=far?240-bend[i][0]:bend[i][0];
            b=(far?240+2*bend[i][2]-bend[i][1]:bend[i][1])-(r==2);
            if(i) ds_pipe(x,y,a,b,r,col);
            x=a; y=b;
        }
    }
    for(int i=0;i<7;i++) {
        x=far?240-bend[i][0]:bend[i][0];
        y=far?240+2*bend[i][2]-bend[i][1]:bend[i][1];
        a=far?240-bend[i+1][0]:bend[i+1][0];
        b=far?240+2*bend[i+1][2]-bend[i+1][1]:bend[i+1][1];
        dx_line(x-2,y-1,a-2,b-1,far?0x9e99a2:0xffcf99);
        dx_line(x,y,a,b,0x252940);
        dx_line(x+2,y+1,a+2,b+1,far?0x543246:0xff8436);
    }
    if(!far) for(int i=0;i<2;i++) {
        int u=29+47*i,v=169+21*i;
        DX_PAINT(u-1,v-2,
            DX_DISC(1,2,3,0x211a29),DX_DISC(1,1,2,0x926054),DX_BOX(0,0,2,1,0xffdc99),
            DX_BOX(1,3,2,1,0xcd7136));
    }
    x=far?223:17; y=far?53:195;
    a=far?191:49; b=far?39:209;
    /* A broad chipped enamel grip. A cool edge catches the sky, the
     * opposite edge picks up the light of the stove under the pot. */
    ds_pipe(x,y,a,b,7,0x100d1f);
    ds_pipe(x,y,a,b,6,far?0x3a2940:0x873427);
    ds_pipe(x,y-1,a,b-1,5,0x324056);
    ds_pipe(x,y+1,a,b+1,4,0x11152b);
    dx_line(x+2,y-4,a+2,b-4,far?0x7c8297:0x9da3aa);
    dx_line(x,y-1,a,b-1,0x23344c);
    dx_line(x-2,y+4,a-2,b+4,far?0x332033:0xb15534);
    if(!far) {
        DX_PAINT(0,0,
            DX_LINE(21,192,24,193,0xeec69f),DX_BOX(40,200,2,1,0xb78d84),
            DX_PX(41,201,0x854536),DX_LINE(32,206,37,208,0xf6772e));
    }
    for(int i=0;i<2;i++) {
        int u=i?a:x,v=i?b:y;
        DX_PAINT(u-4,v-6,
            DX_LINE(7,0,1,12,0x100f1e),DX_LINE(6,0,0,12,0x523445),
            DX_LINE(6,0,4,4,0xdca576),DX_LINE(2,9,1,11,0xff8447));
    }
}

DS_DRAW ds_stock(const Dx *s)
{
    int t=s->t,heat=s->v[2];
    DX_PAINT(0,0,
        DX_OVAL(120,105,107,64,0x663721),DX_OVAL(120,106,106,62,0x874016),
        DX_OVAL(120,107,103,60,0x994f18),DX_OVAL(120,109,100,55,0xaf641d),
        DX_GLOW(117,118,100,49,0xffb81c,174),DX_GLOW(80,78,61,28,0xff9858,160),
        DX_GLOW(155,75,55,30,0x7c3919,111),DX_SHADE(82,78,38,13,0xc58ea2,82),
        DX_SHADE(68,89,35,12,0xb68e94,48));
    /* Below the floating slick, bobbing away in the current. */
    for(int i=0;i<44;i++) {
        uint32_t k=dx_rand(653+i);
        int r=27+k%66;
        int x=120+r*dx_wave(i*19+4)/128+dx_wave(t/8+i*9)/27;
        int y=106+r*dx_wave(i*19+20)/233+dx_wave(t/16+i*5)/34;
        dx_shade(x,y,4+k%10,2+(k>>8)%4,(i&1)?0x802814:0xffc761,38+(k>>4)%28);
    }
    /* Long curving wakes of oil, then short strokes of reflected sky. */
    for(int i=0;i<17;i++) {
        int a=i*19;
        int x=109+dx_wave(i*9)/9+ds_sine(t+i*140)/26;
        int y=107+dx_wave(i*12)/11+ds_sine(2*t+i*98)/48;
        int w=24+i*4,h=w*4/7;
        ds_arc(x,y,w,h,-3,a,10+i%5*2,i%3?0xd78719:0xb46017);
        ds_arc(x,y,w,h,-3,a+2,4,i%3?0xffbd26:DS_CREAM);
        if(i%3==1) ds_arc(x,y,w-6,h-3,-4,a-2,8,0xf0941b);
    }
    for(int i=0;i<42;i++) {
        uint32_t k=dx_rand(917+i);
        int row=k%22, x=48+(int)(k>>11)%40;
        int y=64+row;
        int u=dx_wave(t/2+i*17)/34;
        int w=(k>>8)%11+2;
        if(x<60) y+=5;
        dx_box(x+u,y,w,1,i%4?0xdb8c73:0xffbd79);
        if(i%3==1) dx_box(x+u+2,y-1,w/2+1,1,i%2?0xffed98:0xffbe45);
    }
    dx_glow(79,68,28,12,0xff9934,120);
    for(int j=0;j<10;j++) {
        int x=78+dx_wave(t/2+j*13)/19;
        int y=63+j*2;
        dx_line(x-7,y,x+2,y-1,j&1?0xff8e4b:DS_HONEY);
        dx_box(x,y-1,2+j%5,1,j%3?0xffda6b:DS_WHITE);
    }
    /* The outside meniscus catches light in little broken lines. */
    for(int i=0;i<156;i++) {
        uint32_t k=dx_rand(29+i);
        int r=96+k%10;
        int x=120+dx_wave(i*19)*r/128;
        int y=106+dx_wave(i*19+16)*r/222;
        if(!dx_clip(y-3,7)) continue;
        dx_oval(x,y,1+(k>>8)%3,i&1,(i&4)?0x94491c:0xf39023);
        if(i%3==2) dx_box(x,y-1,1+i%2,1,DS_CREAM);
    }
    /* Pools of glistening fat slowly follow the simmer. */
    for(int i=0;i<32;i++) {
        unsigned k=dx_rand(i+32);
        int a=i*272+ds_sine(t+i*16)/2+ds_sine(t/4)/3;
        int r=28+(k%65), d=1+(k>>19)%5;
        int x=120+ds_sine(a)*r/128, y=107+ds_sine(a+256)*r/222;
        if(!dx_clip(y-6,11)) continue;
        dx_oval(x,y,d,d*2/3,0xb2570c);
        dx_oval(x,y,d-1,d/2,0xe3780b);
        dx_box(x-d/2,y-d/2,d,1,(i&1)?DS_CREAM:0xffbf34);
        dx_box(x+d/2,y+d/2,2,1,DS_HONEY);
        if(i%2 && heat) dx_px(x+d+1,y-1,DS_WHITE);
    }
}

static void ds_spice(const Dx *s)
{
    int v=s->v[1],t=s->t;
    if(!v || !dx_clip(51,102)) return;
    int x=117+ds_sine(t)/16, y=101+ds_sine(2*t+288)/34;
    int w=6+v*5/21, h=4+v*2/19;
    dx_glow(x,y,w+4,h+5,0x8e2115,98+v);
    for(int i=0;i<4;i++) {
        int a=x+dx_wave(18*i+5)*w/224;
        int b=y+dx_wave(19*i)*h/260;
        dx_shade(a,b,w*2/5,h/2,i&1?0xbb2911:0xeb4217,138);
    }
    /* Flecks, broken peppercorns and tiny chilli seeds. Close up the
     * red bloom in the centre and scatter fewer flecks at its edges. */
    for(int i=0;i<2*v+5;i++) {
        uint32_t k=dx_rand(1045+i);
        int r=8+(k%150);
        if(i%5==1) r+=74;
        int u=i*368+ds_sine(t+i*16)/3;
        int a=ds_sine(u)*w*r/16384;
        int b=ds_sine(u+256)*h*r/16384-a/5;
        int p=x+a,q=y+b;
        if(!dx_clip(q-2,5)) continue;
        int size=1+((k>>9)&1)+(v>85 && i%5==3);
        uint32_t col=i%6==1?0x411925:i%3==0?0x941f11:i%5==3?0xff6515:0xc6310b;
        dx_box(p,q,size,1+(i%3==2),col);
        if(i%6==1) {
            dx_box(p,q-1,size,2,0x431c24);
            dx_px(p,q-1,0x955034);
        } else if(i%5==2) dx_px(p,q-1,0xffc74a);
    }
}

/* The moving cuts keep their angles for several frames at a time.
 * A retained renderer can supply horizontal runs of the opaque part.
 * Always paint the translucent shadow and the stock at the new pose. */
enum { DS_PIECES=15, DS_CX=26, DS_CY=18 };
typedef struct {
    int16_t x,y;
    int8_t r,a;
    const DxPixel *runs;
} DsPiece;
static DsPiece ds_pieces[DS_PIECES];
static int ds_prepared;
static void ds_prepare(const Dx *s)
{
    /* The three groups stay well separated through a long stir. */
    static const int8_t leeks[][4]={
        {-34,-16,17,-3},{-74,25,16,-2},{22,43,18,5},{56,-1,13,2},
        {47,-39,16,4},{-7,24,9,1},{-53,-37,9,1},{72,12,10,-2}
    };
    static const int8_t cuts[][4]={
        {-50,7,19,3},{49,26,19,-5},{68,-19,15,-3},{0,-39,13,3},
        {-56,37,12,-4},{-89,-5,9,-2},{-25,45,11,2}
    };
    int t=s->t,heat=s->v[2];
    int phase=ds_sine(t/4)/3+ds_sine(t)/6;
    int cos_a=ds_sine(256+phase),sin_a=ds_sine(phase);
    for(int type=0;type<2;type++) {
        int v=s->v[type?3:0];
        const int8_t (*p)[4]=type?cuts:leeks;
        for(int i=0;i<(type?7:8);i++) {
            DsPiece *piece=ds_pieces+type*8+i;
            piece->r=0;
            piece->runs=0;
            int f=dx_clamp(v+63-i*18,0,128);
            if(i && f<49) continue;
            int u=p[i][0],v0=p[i][1];
            int x=120+(u*cos_a*4-v0*sin_a*7)/(4*127);
            int y=106+(u*sin_a*4+v0*cos_a*7)/(7*127);
            int r=p[i][2]*(56+f*3/2)/248;
            int a=p[i][3];
            int turn=ds_sine(t/2+i*32+type*48+v);
            int eddy=ds_sine(t*2+i*368+type*304);
            int bob=dx_wave(t/2+i*9+type)*heat/7540;
            x-=v0*turn/1960;
            y+=u*turn/3700;
            x+=eddy/66; y+=bob+dx_wave(t/4+i*7)/82;
            if(i && f<69) r=5+(r-5)*(f-49)/20;
            if(r<5) r=5;
            a=a*f/120+eddy/85+sin_a/35;
            piece->x=x; piece->y=y; piece->r=r; piece->a=a;
        }
    }
}
static void ds_opaque(int k,int x,int y,int r,int a)
{
    if(k>=8)ds_ham(x,y,r,a,k-8);
    else ds_leek(x,y,r,a,k%3==1);
}
DX_HOT static __attribute__((noinline)) void ds_copy(DxPixel *to,const DxPixel *from,int n)
{
    for(;n>=4;n-=4,to+=4,from+=4) {
        to[0]=from[0]; to[1]=from[1]; to[2]=from[2]; to[3]=from[3];
    }
    while(n-->0)*to++=*from++;
}
static void ds_ingredient(int k,int x,int y,int r,int a)
{
    if(!dx_clip(y-r-3,2*r+10))return;
    if(k>=8)dx_shade(x+1,y+2+r/4,r+3,r*3/5+2,DS_WINE,124);
    else dx_shade(x+1,y+2+r/5,r+2,(r*5+4)/8+2,DS_WINE,118);
    const DxPixel *p=ds_pieces[k].runs;
    if(!p) {
        ds_opaque(k,x,y,r,a);
        return;
    }
    while(*p) {
        int n=*p++,point=*p++;
        int j=y+(point>>8)-DS_CY;
        if(j>=dx_y1)break;
        if(j>=dx_y0) {
            int u=x+(point&255)-DS_CX;
            int first=u<0?-u:0,end=u+n>240?240-u:n;
            ds_copy(dx_row(j)+u+first,p+first,end-first);
        }
        p+=n;
    }
}
DS_DRAW ds_food(const Dx *s)
{
    if(!ds_prepared)ds_prepare(s);
    for(int type=0;type<2;type++) {
        int v=s->v[type?3:0];
        for(int i=0;i<(type?7:8);i++) {
            int k=type*8+i;
            const DsPiece *piece=&ds_pieces[k];
            int x=piece->x,y=piece->y,r=piece->r,a=piece->a;
            if(!r)break;
            if(!dx_clip(y-r-7,2*r+16)) continue;
            if(!type) {
                /* A strip of grained dark green stalk, still curved
                 * after the rest of its ring has floated free. */
                if((i==2 || i==3) && v>36) {
                    int ex=x-r-5,ey=y-r/2;
                    int w=dx_clamp(v/11,4,9);
                    dx_quad(ex-w,ey,ex+w,ey-4,ex+w-2,ey+2,ex-w+3,ey+5,0x42601a);
                    for(int j=0;j<4;j++) {
                        int u=ey-j+2;
                        dx_line(ex-w+2,u,ex+w-1,u-4,j%2?0x68a226:0x839d1c);
                    }
                    dx_box(ex-w+2,ey-1,2,1,0xffdc62);
                }
            }
            ds_ingredient(k,x,y,r,a);
            /* The stock rises over the submerged side of each piece. */
            dx_glow(x+1,y+2,r+7,r+5,0xc46d0f,142-v);
            dx_shade(x,y+r*2/3+3,r+2,3,0xf39322,130-v*2/3);
            ds_arc(x,y+1,r+1,r*3/4,a,6,12,0xffc252);
            dx_box(x+r-2,y+r/3+a,3,1,DS_CREAM);
        }
    }
}

static void ds_boil(const Dx *s)
{
    int v=s->v[2], t=s->t;
    if(!dx_clip(40,135)) return;
    /* Bursts gather at distinct vents, leaving eddies of empty stock.
     * Each vent retains its phase when Drive changes. */
    static const int8_t vents[][2]={
        {11,-25},{-15,-45},{35,18},{-65,-15},{-16,24},{83,-2},{24,1},
        {-55,23},{61,-31},{2,46},{-75,-6},{-44,-35},{-2,-17},{1,16}
    };
    int vents_on=3+v*11/127;
    for(int i=0;i<vents_on;i++) {
        int a=120+vents[i][0]+dx_wave(t/8+i*9)/25;
        int b=106+vents[i][1]+dx_wave(t/4+i*21)/48;
        if(!dx_clip(b-22,47)) continue;
        for(int j=0;j<5+v/32;j++) {
            uint32_t k=dx_rand(i*29+j+443);
            int u=(t*(1+(j&1))+(int)(k&127))&127;
            int x=a+(int)((k>>7)%19)-9+dx_wave(u/2+i*19)/57;
            int y=b+(int)((k>>13)%12)-6;
            int size=j<2?4+v/19-(j&1):1+(int)(k>>18)%3;
            int r=1+dx_clamp(u*size/63,0,size);
            /* Enough for a full bubble and its highest drop. */
            if(!dx_clip(y-r-11,2*r+22))continue;
            if(u>101) {
                if(size<3) continue;
                int q=u-101;
                r+=q/4;
                ds_arc(x,y,r,1+r/2,0,2+i,20,q<12?DS_CREAM:0xffbf37);
                if(q<18) dx_box(x+q/5,y-4-q*(18-q)/12,1,2,DS_WHITE);
            } else {
                int h=(r*4+2)/5;
                dx_shade(x,y-1,r,h,0x853b24,70+v/3);
                dx_ring(x,y-1,r,h,0xd86621);
                if(r>3) dx_shade(x-1,y-2,r-2,h-1,0xffbd91,77);
                ds_arc(x,y-1,r,h,0,26,29,0xffd490);
                dx_box(x-r/2,y-h,1+r/2,1,DS_WHITE);
                if(r>2) {
                    dx_px(x-r+1,y-2,DS_WHITE);
                    dx_box(x,y+h-2,r/2+1,1,0xffbd50);
                    if(u>61) dx_px(x+1,y-h+1,DS_CREAM);
                    if(r>4) {
                        dx_box(x-r/2,y-h+1,2,2,DS_WHITE);
                        ds_arc(x,y-1,r-1,h-1,0,63,12,0xffb66a);
                        dx_px(x+r-1,y+1,DS_WHITE);
                    }
                }
            }
        }
    }
}


/* The spoon is one piece of carved wood resting diagonally on the lip.
 * Its local axes are projected into the pot's foreshortened top plane.
 * Turning SELECT slides the contact point along the roll of enamel. */
typedef struct { int x,y,c,d; } DsSpoon;
static void ds_wood(const DsSpoon *w,const int8_t *shape,int count,int scale,int y,uint32_t c)
{
    int p[24];
    for(int i=0;i<count;i++) {
        int a=shape[i*2],b=shape[i*2+1];
        p[i*2]=w->x+(a*w->c-b*w->d)*scale/(127*32);
        p[i*2+1]=w->y+y+(a*w->d+b*w->c)*scale/(172*32);
    }
    dx_poly(p,count,c);
}
static void ds_grain(const DsSpoon *w,int a,int b,int length,int bend,uint32_t col)
{
    int x=w->x+(a*w->c-b*w->d)/127;
    int y=w->y+(a*w->d+b*w->c)/172;
    dx_line(x,y,x+(length*w->c-bend*w->d)/127,
                 y+(length*w->d+bend*w->c)/172,col);
}
/* The opaque carving stays rigid while the broth moves through its
 * shadow. A caller retaining the carving can supply runs of original
 * colors for this strip. The stand-alone painting uses the outlines. */
static const DxPixel *ds_carved;
DS_DRAW ds_spoon(const Dx *s,int carving)
{
    int p=(s->v[4]-28)*13/4;
    int c=ds_sine(p+256),d=ds_sine(p);
    int x=120+(82*d-38*c)/127,y=98-(58*c+26*d)/127;
    int tip=y+127*d/172;
    if(!dx_clip((tip<y?tip:y)-25,51+(tip<y?y-tip:tip-y)))return;
    DsSpoon w={x,y,c,d};
    static const int8_t handle[]={9,-10,34,-5,118,-8,124,-7,127,-3,
        127,3,124,7,118,8,34,5,9,10};
    static const int8_t bowl[]={-25,0,-23,-8,-16,-14,-4,-17,9,-15,21,-10,
        29,-5,29,5,15,14,0,17,-13,15,-22,9};
    if(!carving) {
        dx_shade(x+2,y+7,23,13,DS_INK,112);
        if(ds_carved) {
            const DxPixel *src=ds_carved;
            while(*src) {
                int n=*src++,offset=*src++;
                ds_copy(dx_row(dx_y0)+offset,src,n);
                src+=n;
            }
            return;
        }
    }
    ds_wood(&w,handle,10,32,4,0x33131e);
    ds_wood(&w,handle,10,32,2,0x7c2b1a);
    ds_wood(&w,handle,10,32,0,0xce7236);
    for(int i=0;i<44;i++) {
        uint32_t k=dx_rand(i+809);
        int a=19+k%84,b=(int)((k>>7)%11)-5;
        ds_grain(&w,a,b,4+(k>>15)%16,i%3-1,b<0?0xffac5b:0x9b4c2b);
    }
    ds_grain(&w,18,-5,102,-2,0xffce7b);
    ds_grain(&w,24,5,72,1,0x83402a);
    ds_wood(&w,bowl,12,32,4,0x321720);
    ds_wood(&w,bowl,12,32,2,0x81371f);
    ds_wood(&w,bowl,12,32,0,0xe07d36);
    ds_wood(&w,bowl,12,30,-1,0xffad54);
    ds_wood(&w,bowl,12,28,-1,0x441c25);
    ds_wood(&w,bowl,12,25,0,0x61232a);
    ds_wood(&w,bowl,12,22,1,0x793122);
    for(int i=0;i<24;i++) {
        uint32_t k=dx_rand(i+709);
        ds_grain(&w,(int)(k%23)-14,(int)((k>>7)%15)-7,
                 1+(k>>11)%6,1-(i%3),i&1?0x943c28:0x52212b);
    }
    dx_oval(x+2,y+4,7,3,0xa84a12);
    dx_box(x,y+6,6,1,0xff9942);
    dx_box(x-3,y+4,3,1,DS_CREAM);
    dx_px(x-5,y+5,DS_WHITE);
    ds_grain(&w,-18,-11,9,-3,DS_CREAM);
    ds_grain(&w,11,13,9,-4,0xffb058);
}

#ifdef DX_RGB565
/* A wisp never crosses a scanline. All three of its inks are known at
 * compile time. */
DX_HOT static __attribute__((noinline)) void ds_mist(DxPixel *row,int x,int w,int alpha)
{
    /* The body, its bright middle and the lit left edge. The last two
     * never meet, so each pixel has at most two layers. Lay both before
     * packing it. */
    unsigned a=(alpha/2+4)>>3,b=(alpha/3+4)>>3;
    if(!a)return;
    unsigned body=dx_spread(dx_ink(0xffd9be))*a+DX_ROUND_565;
    unsigned core=dx_spread(dx_ink(0xfff1dd))*b+DX_ROUND_565;
    unsigned edge=dx_spread(dx_ink(0xfff9e8))*a+DX_ROUND_565;
    int i=x-w<0?0:x-w,end=x+w<240?x+w+1:240;
    int stop[4]={x-w+1+w/3,x-w/2,x-w/2+1+w,end};
    for(int k=0;k<4;k++) {
        /* A second layer of nothing leaves the first as it is. */
        unsigned keep=k==0?32-a:k==2?32-b:32,base=k==0?edge:k==2?core:DX_ROUND_565;
        for(int to=stop[k]<end?stop[k]:end;i<to;i++) {
            uint32_t v=dx_spread(row[i])*(32-a)+body;
            row[i]=dx_pack((((v>>3)&DX_FIELDS)>>2)*keep+base);
        }
    }
}
#endif
static void ds_steam(const Dx *s)
{
    /* The same ribbon tapers and folds back as it climbs. Wind and
     * convection are slow counter-rhythms, all seamless after 16 bars. */
    static const uint8_t vapor[][3]={{62,88,99},{93,73,99},{124,89,112},{158,114,132}};
    int t=s->t;
    for(int i=0;i<4;i++) {
        int b=vapor[i][1],n=vapor[i][2];
        if(!dx_clip(b-n,n+1)) continue;
        int first=dx_clamp(b-s->y1+1,0,n);
        int last=dx_clamp(b-s->y0+1,0,n);
        for(int j=first;j<last;j++) {
            int phase=i*19-t/4+j;
            int a=dx_wave(phase),d=dx_wave(j/2-t/8+i*13);
            int x=vapor[i][0]+j/3+(a*(16+j/2)+d*j)/710;
            int w=2+(j*(140+d/2)+600)/1020;
            int alpha=dx_clamp((n-j)*(j+6)*(90+a/4+s->v[2]/3)/(n*n/4),1,128);
            int y=b-j;
#ifdef DX_RGB565
            ds_mist(dx_row(y),x,w,alpha);
#else
            dx_wash(x-w,y,w*2+1,1,0xffd9be,alpha/2);
            dx_wash(x-w/2,y,1+w,1,0xfff1dd,alpha/3);
            dx_wash(x-w,y,1+w/3,1,0xfff9e8,alpha/2);
#endif
        }
    }
}

/* Clip ingredients to the same inner ellipse as the enamel. The
 * handle and all of the worn rim can then stay in the clean plate. */
static void ds_lip(const Dx *s,int put)
{
    int at=0,lo=0;
    for(int y=s->y0;y<s->y1 && y<177;y++) {
        if(y<37)continue;
        int d=y>98?y-98:98-y;
        /* The rim moves a column or two between rows. */
        while(lo<113 && ds_inset[lo]>=d)lo++;
        while(lo && ds_inset[lo-1]<d)lo--;
        int left=lo?121-lo:120,right=120+lo;
        dx_edge(put,&at,y,0,left);
        /* Keep both copies of a row on the same half of a word. One that
         * is out of step goes byte by byte on the instrument. */
        at+=(at^right)&1;
        dx_edge(put,&at,y,right,240-right);
    }
}
static void dx_downshore(const Dx *s)
{
    if(dx_still(s)) {
        ds_beach(s);
        ds_handle(1);
        ds_pot(s);
        if(dx_clip(37,140))ds_stock(s);
        ds_rim();
        ds_handle(0);
    }
    if(!dx_live(s))return;
    if(dx_clip(37,140)) {
        ds_lip(s,0);
        ds_spice(s);
        ds_food(s);
        ds_boil(s);
        ds_lip(s,1);
    }
    ds_spoon(s,0);
    ds_steam(s);
}

#undef DS_DRAW
