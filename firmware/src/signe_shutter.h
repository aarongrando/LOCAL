/* SPDX-License-Identifier: GPL-3.0-only */
/* A four-window optical tremolo. Bake the location, enamel, turned
 * brass and scale once. Only the apertures and controls move. */
static unsigned sa_rotor;
/* Loose objects have to clear the case and both pairs of mounting
 * tabs. Keep their paths in wall coordinates, including the needles. */
static void sa_wall_details(unsigned y,int cedar)
{
    if(cedar) {
        hh_limb(-8,47,56,-11,-4,23,0);
        hh_limb(-3,30,21,-3,1,33,0);
        hh_limb(247,61,214,-7,-5,76,0);
        hh_limb(243,36,226,8,1,11,0);
        hh_limb(-8,178,18,229,3,43,0);
        hh_limb(-5,189,57,236,6,9,0);
    } else {
        /* Strands cross the lit side of the hawser in staggered
         * groups, then turn over into the shadow at the edge. */
        for(int j=y;j<(int)y+40;j++) {
            int x=235+ps_rad((j+118)*4/5,15);
            dx_wash(x+3,j,14,1,0x0c1623,135);
            dx_box(x,j,12,1,0x422d31);
            for(int i=1;i<11;i++) {
                static const uint32_t fibre[]={0x593336,0x926044,0xbe8352,0xe7ab66,0xffdb87};
                int twist=(j+(i*3>>2))%6;
                int light=(i<5?i:10-i)/2+(twist>1)+(twist>3);
                dx_px(x+i,j,fibre[twist?light:0]);
            }
        }
    }
}
/* The case hangs flush against a surface, seen straight on. Brick
 * and glazed tile share a running bond. Rotate the grain for cedar. */
static void sa_mount(unsigned y)
{
    int city=sa.scene==SG_TRAIN, cedar=sa.scene==SG_WOODS;
    int brick=sa.scene==SG_PORTER;
    dx_canvas=cv_px;
    dx_strip(&sa_picture,y,40);
    dx_box(0,y,240,40,brick?0x533b3d:0x17182a);
    if(city || brick) {
        int w=brick?41:54,h=brick?15:26;
        for(int j=0;j*h<246;j++) {
            int b=j*h-6;
            if(!dx_clip(b,h))continue;
            for(int x=-9-(j&1)*w/2;x<240;x+=w) {
                unsigned r=dx_rand(37*b+x);
                int band=city && (j==1 || j==7);
                uint32_t base=brick?dx_mix(0x713338,0xc26445,r&255):
                    band?0x1b394d:dx_mix(0x457486,0x9fb3b1,r&127);
                dx_box(x,b,w-2,h-2,base);
                dx_wash(x+1,b,w-4,1,0xffe5ac,brick?62:122);
                dx_wash(x,b+1,1,h-4,0xffdda4,57);
                dx_wash(x+1,b+h-4,w-3,2,0x170d20,95);
                if(band)dx_box(x,b+4,w-2,3,0xd37635);
                for(int i=0;i<(brick?31:6);i++) {
                    r=dx_rand(r);
                    int a=x+1+r%(w-8),v=b+1+(r>>9)%(h-5);
                    dx_wash(a,v,1+((r>>6)&(brick?3:7)),1,r&1?0xffd89b:0x321c30,brick?68:30);
                }
            }
        }
        for(int j=y;j<(int)y+40;j++) {
            int a=city?j/3:((j*3/4)%37);
            if(city) {
                dx_wash(182-a,j,12,1,0x9ffbee,38);
                dx_wash(198-a,j,3,1,0xc2fff9,64);
            } else for(int x=a-37;x<240;x+=37)
                dx_wash(x,j,13,1,0xffab50,56);
        }
    } else {
        for(int b=-13;b<240;b+=43) {
            if(!cedar && !dx_clip(b,43))continue;
            uint32_t grain=cedar?dx_mix(0x603439,0xb57945,dx_rand(b)&255):
                dx_mix(0x244656,0x639492,dx_rand(b)&255);
            dx_box(cedar?b:0,cedar?0:b,cedar?41:240,cedar?240:41,grain);
            for(int i=0;i<175;i++) {
                unsigned r=dx_rand(337*b+i);
                int x=(r&255)-16,v=b+(r>>8)%40,n=1+((r>>17)&31);
                dx_wash(cedar?v:x,cedar?x:v,cedar?1:n,cedar?n:1,
                        r&2048?0xffdb97:0x1c1123,23+(r>>26));
            }
            dx_wash(cedar?b:0,cedar?0:b,cedar?1:240,cedar?240:1,0xffefa0,105);
            int t=dx_rand(b+97)%222+9;
            int u=cedar?b+17:t,v=cedar?t:b+17;
            dx_ring(u,v,cedar?4:10,cedar?11:4,0x392c35);
            dx_oval(u-1,v-1,cedar?2:6,cedar?7:2,0x31212b);
            dx_line(u,v,u+(cedar?1:21),v+(cedar?24:1),0x32252d);
            if(!cedar)sa_screw(15,b+9);
        }
        sa_wall_details(y,cedar);
    }
    dx_glow(28,8,119,104,city?0x96e6ff:0xffb357,68);
    dx_glow(217,219,189,195,0x110c28,167);
    /* Offset contact shadow follows the square corners of the case. */
    for(int i=1;i<=8;i++)
        dx_wash(38+i,36+i,164,165,0x100b1b,65-5*i);
}
static void sa_shutter_case(unsigned y)
{
    /* The case hides columns 42..197 from row 35 to 192. Beside it,
     * paint the two margins and leave out the wall behind. */
    int beside=y>=40 && y<160;
    if(beside)dx_x1=42;
    sa_mount(y);
    if(beside) {
        dx_x0=198; dx_x1=240;
        sa_mount(y);
        dx_x0=0;
    }
    /* A short lead enters from above, clear of the live turn label. */
    if(!y) {
        static const int16_t lead[]={198,-6,198,5,184,7,170,9,170,21};
        mp_cable(lead,2);
        DX_PAINT(163,16,
            DX_BOX(4,0,7,8,MP_NIGHT),DX_BOX(5,1,3,6,0x60414a),
            DX_BOX(2,5,11,10,MP_NIGHT),DX_BOX(3,5,8,9,0x48313c),
            DX_BOX(4,5,2,9,0x955244),DX_BOX(5,6,1,5,0xe8a559),
            DX_BOX(2,11,11,1,0x261526),DX_BOX(1,14,13,3,MP_NIGHT),
            DX_BOX(2,14,10,2,0xad6941),DX_BOX(3,14,4,1,0xffdb84));
    }
    /* Blued steel ears sit behind the case lip, with a brass washer
     * on each fixing. The shadows fall in the same direction. */
    for(int i=0;i<4;i++) {
        int x=i&1?209:30,b=i&2?166:61;
        if(!dx_clip(b-8,19))continue;
        int a=i&1?x-14:x-6;
        dx_wash(a+2,b-4,21,15,0x120e21,140);
        DX_PAINT(a,b-7,
            DX_BOX(0,1,20,13,0x161322),DX_BOX(1,0,18,12,0x55404a),
            DX_BOX(1,0,18,1,0xd08851),DX_BOX(1,2,18,2,0x71505a),
            DX_BOX(1,11,18,1,0x382531));
        dx_disc(x,b,5,0x2d2030);
        dx_ring(x,b-1,4,4,0xcc8445);
        sa_screw(x,b-1);
    }
    DX_PAINT(0,0,
        DX_BOX(42,39,160,166,0x100e1b),DX_BOX(39,42,166,158,0x1a1423),
        DX_BOX(40,34,160,162,0x85503d),DX_BOX(38,37,164,155,0x533339),
        DX_BOX(42,33,155,164,0x322533),DX_BOX(45,32,149,1,0xc98a56),
        DX_BOX(48,32,70,1,0xffd883),DX_BOX(40,37,2,93,0xa26849),
        DX_BOX(42,35,156,158,0x201c2b),DX_BOX(43,35,104,1,0x543645),
        DX_BOX(45,192,149,1,0x46303c),DX_BOX(49,198,53,1,0x573139));
    for(int i=0;i<420;i++){
        unsigned r=dx_rand(i);
        dx_px(40+r%160,34+(r>>9)%160,i%7?0x372937:0x88543a);
    }
    for(int k=0;k<4;k++)sa_screw(k&1?192:48,k&2?135:42);
    if(y>=160)return;
    dx_disc(120,90,55,0x0f0a18);
    dx_ring(120,90,53,53,0x975333);
    /* A pair of narrow reflections, fixed in space as the shutters
     * turn. The grooves follow the squared radius of the lathe. */
    for(int j=(int)y-90;j<(int)y-50;j++)for(int i=-51;i<=51;i++){
        int r=i*i+j*j;
        if(r>51*51)continue;
        int shine=(i*j*140+(j*j-i*i)*82)/(r+1);
        int v=108+shine+((r>>2)&31);
        uint32_t c=dx_mix(0x552323,0xf6a243,dx_clamp(v,0,255));
        if(v>182)c=dx_mix(c,0xffeb96,(v-182)*2);
        dx_px(120+i,90+j,c);
    }
    for(int a=16;a<=80;a+=2){
        int r=a%8?58:62;
        dx_line(120+ps_rad(a,56),90-ps_rad(a+64,56),
                120+ps_rad(a,r),90-ps_rad(a+64,r),a>64?0xf15927:0xe3aa67);
    }
}
static void sa_shutter_live(unsigned y,int knobs)
{
    Dx *s=&sa_picture;
    dx_canvas=cv_px;
    dx_strip(s,y,40);
    if(y<160) {
        int level=sa_rotor>>8;
        int a=36+((level*44)>>8);
        int x=120+ps_rad(a,66),j=90-ps_rad(a+64,66);
        dx_disc(x,j+2,5,0x170c19);
        dx_poly((int[]){x-1,j-4,x+1,j+4,120+ps_rad(a,48),90-ps_rad(a+64,48)},3,0xffdf96);
        dx_disc(x,j,4,0xffdf96);
        sa_screw(x,j);
        for(int k=0;k<4;k++){
            int u=(sa_rotor&255)+k*64;
            int wide=12+(s->v[2]>>4);
            int r=30+(s->v[1]>>3);
            int xy[14];
            for(int i=0;i<7;i++){
                int t=u+(i-3)*wide/2;
                int d=i==0||i==6?16:i==1||i==5?r-2:r+2;
                xy[2*i]=120+ps_rad(t,d);
                xy[2*i+1]=90-ps_rad(t+64,d);
            }
            dx_poly(xy,7,0xffb652);
            for(int i=0;i<14;i+=2)xy[i]++,xy[i+1]--;
            dx_poly(xy,7,0x21141d);
        }
        dx_disc(120,90,15,0x794022);dx_ring(120,90,14,14,0xef9e42);
        dx_disc(120,91,9,0x351828);
        dx_disc(120,90,7,dx_mix(0x84311c,0xffe587,level));
        dx_glow(120,90,23,23,0xff7c14,level/2);
        dx_box(117,86,4,2,0xffe9ae);
    }
    if(knobs && (y==120 || y==160))for(int k=0;k<4;k++) {
        int x=63+38*k;
        Dx knob={.focus=s->focus==k?PS_DRIVE:-1};
        knob.v[PS_DRIVE]=k?s->v[k]:s->v[k]*127/6;
        ps_dial(&knob,PS_DRIVE,x,159,11,0);
        sa_text(x,179,sg_controls[SG_LFO][k],SI_LIGHT);
    }
}
