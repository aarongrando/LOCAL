/* SPDX-License-Identifier: GPL-3.0-only */
/* EDIT. A 32-colour inlay above an octave of recessed keys. */
/* Latch one chord and tuning for the whole picture. The same degree
 * may be down in several octaves, and black-key effects are not notes.
 * v[2] fits in one byte of the display cache. */
static void sa_edit_keys(void)
{
    unsigned held=0,root=sg_scale_root(),scale=sg_scale[1];
    for(unsigned n=0;n<16;n++) if(sg.note[n]) held|=1u<<(n%7);
    sa_picture.t=fm1_ms/83;
    sa_picture.v[0]=root;
    sa_picture.v[1]=scale;
    sa_picture.v[2]=held;
    sa_picture.meter[0]=sg_scale_notes();
    unsigned lit=0;
    for(unsigned d=0;d<7;d++) if(held>>d&1)
        lit|=1u<<((root+sg_scales[scale].step[d])%12);
    sa_picture.meter[1]=lit;
}
/* Decode the inlay once on entering EDIT. Keep all 61 rows, including
 * the 21 above the chord label, in the page's stationary picture cache. */
#ifndef SA_RETAINED
static uint16_t sa_backing[240*61];
#endif
static void sa_inlay(unsigned place)
{
    static const unsigned addr[]={SG_ART_0,SG_ART_1,SG_ART_2,SG_ART_3};
#ifdef SIGNE_HOST
    /* Host renders can deliberately omit the bank. Device startup
     * enters USB rescue before drawing this page on that failure. */
    if(!sg_amb_here()){memset(sa_backing,0,240*61*2);return;}
#endif
    const uint8_t *models=sg_amb_ptr(SG_ART_MODELS),*p=sg_amb_ptr(addr[place]);
    const uint16_t *palette=(const uint16_t *)(const void *)p;
    unsigned state=sg_rans_start(p+64);
    const uint8_t *src=p+67;
    uint8_t row[242]={0};
    uint16_t *dst=sa_backing;
    for(unsigned j=0;j<61;j++) {
        unsigned left=0,corner=0,prior=0;
        for(unsigned x=1;x<=240;x++) {
            unsigned up=row[x],right=row[x+1];
            unsigned ctx=(left==up)+2*(left==corner)+4*(up==corner)+8*(right==up)+16*(left==prior);
            unsigned k=sg_symbol(&state,&src,models+5*ctx);
            prior=left;
            left=k==0?left:k==1?up:k==2?corner:k==3?right:sg_symbol(&state,&src,models+160+32*left);
            corner=up;
            row[x]=left;
            *dst++=palette[left];
        }
        if(!(j&7))DX_POLL();
    }
}
static void sa_edit_deck(unsigned y)
{
    static const uint8_t white[]={0,2,4,5,7,9,11},black[]={1,3,6,8,10};
    static const uint8_t lamp[]={47,58,71,85,95,119,129,143,156,167,183,191};
    static const uint32_t hue[]={0xff9055,0x63d4cf,0xfba656,0x5bd2ef};
    static const uint32_t edge[]={0xfa6539,0xffb36e,0xb487e1,0xec335b};
    unsigned notes=sa_picture.meter[0],held=sa_picture.meter[1],root=sa_picture.v[0];
    uint32_t tint=hue[sa.scene],rim=edge[sa.scene];
    const uint32_t night=0x080913,mint=0x74ffdb,gold=0xffb24a;
    if(!y) {
        sa_inlay(sa.scene);
        memcpy(cv_px,sa_backing,240*40*2);
        return;
    }
    dx_canvas=cv_px;
    dx_strip(&sa_picture,y,40);
    dx_box(0,61,240,179,night);
    dx_grad(3,63,234,176,0x292932,0x14141f);
    /* Seed the brushed finish by scanline so partial redraws never shimmer. */
    for(int j=dx_y0;j<dx_y1;j++)if(j>=64 && j<239) {
        unsigned grain=133+j;
        for(int k=0;k<12;k++) {
            grain=grain*1664525u+1013904223u;
            dx_wash((grain>>16)%240,j,1+(grain>>8)%33,1,grain&128?0xfff9ef:night,(grain%5)*5/2);
        }
    }
    dx_box(3,62,234,1,0x82766d); dx_box(4,63,232,1,0x504649);
    dx_box(4,236,232,1,0x353039); dx_box(4,237,232,1,0x090b13);
    for(int side=0;side<2;side++) {
        int x=side?230:0,u=side?222:17;
        dx_box(x,61,10,179,night);
        dx_grad(x+1,62,8,177,0x763825,0x2b151c);
        unsigned seed=133+side;
        for(int j=0;j<70;j++) {
            seed=seed*1664525u+1013904223u;
            dx_wash(x+1+(seed>>29),61+(seed>>8)%174,1,3+(seed&31),seed&64?0xf18e47:night,41);
        }
        dx_wash(x+1,62,1,176,0xe6844b,166); dx_wash(x+8,62,1,176,night,128);
        dx_box(x+1,62,8,1,0xfcb769);
        for(int v=70;v<=229;v+=159) {
            dx_box(u-2,v-1,5,4,night); dx_box(u-1,v-2,3,6,night);
            dx_box(u-1,v-2,3,1,0x988e84); dx_box(u-1,v+1,3,1,0x494753);
        }
        for(int v=92;v<=170;v+=3) {
            int i=side?211:16;
            dx_box(i,v,13,1,0x0a0a13); dx_box(i+1,v+1,11,1,0x3c3841);
        }
    }
    dx_glow(40,53,113,47,tint,51); dx_glow(200,59,79,65,rim,48);
    if(y==40) {
        memcpy(cv_px,sa_backing+240*40,240*21*2);
        int count=0;
        for(unsigned n=0;n<12;n++)count+=held>>n&1;
        int line=count>3?79-11*count:46;
        dx_box(36,72,line,1,0x8a7871); dx_box(204-line,72,line,1,0x8a7871);
        if(!held)sa_letters(120,68,"Edit",RGB(225,212,190),1,48);
        int x=131-11*count;
        for(unsigned n=0;n<12;n++)if(held>>n&1) {
            sa_letters(x,68,sg_note_name(n),swap16(dx_ink(n==root?mint:gold)),1,22);
            x+=22;
        }
        return;
    }
    if(y<200) {
        dx_box(33,81,174,106,0x080810); dx_box(35,80,170,1,0x12111a);
        dx_box(33,187,174,1,0x615054); dx_box(35,188,170,1,0x302837);
        dx_box(35,82,170,2,0x783032); dx_box(36,82,168,1,0xba4e3a);
        for(int i=0;i<7;i++) {
            int x=36+i*24,n=white[i],down=held>>n&1,v=down?182:178;
            uint32_t ivory=notes>>n&1?0xffefcf:0xc2b2a5;
            uint32_t base=dx_mix(ivory,0x51373d,down?74:28),lit=dx_mix(ivory,0x81716d,down?69:8);
            dx_grad(x,84,23,18,dx_mix(base,0x352c3d,184),base);
            dx_grad(x,102,23,48,base,lit);
            dx_grad(x,150,23,v-150,lit,dx_mix(base,0xba8a71,41));
            dx_box(x+1,v-1,21,1,0xfff2db); dx_box(x+1,v,21,1,0xc79470);
            dx_grad(x+1,v+1,21,185-v,down?0x73574d:0xab795b,0x563b39);
            dx_wash(x,85,1,v-84,0xfff9cb,97); dx_wash(x+22,85,1,v-84,0x684448,97);
            dx_wash(x+23,95,1,86,0x423643,133);
            for(int j=dx_y0;j<dx_y1;j++)if(j>=90 && j<v) {
                unsigned grain=(j*240+x)*2654435761u;
                dx_wash(x+1+(grain>>16)%21,j,1,1,night,8);
                dx_wash(x+1+(grain&255)%21,j,1,1,night,8);
            }
        }
        for(int j=85;j<178;j++) {
            int x=33+(179-j)*69/100;
            dx_wash(x,j,34,1,tint,33); dx_wash(x+38,j,6,1,tint,38); dx_wash(x+116,j,18,1,rim,26);
        }
        for(int i=0;i<5;i++) {
            int n=black[i],x=lamp[n]-7,v=held>>n&1?142:138;
            for(int j=0;j<6;j++)dx_wash(x-1+j,84+j,16,60,0x312331,38);
            dx_box(x-1,84,16,60,0x070811); dx_box(x,144,14,1,0x4e3841);
            dx_grad(x,84,14,32,0x10111b,0x262637); dx_grad(x,116,14,v-116,0x262637,0x161723);
            dx_box(x,85,1,v-85,0x666170); dx_box(x+1,88,1,v-89,0x403f50);
            dx_box(x+13,85,1,v-85,0x0b0b14); dx_box(x+12,90,1,v-91,0x34313c);
            for(int a=0;a<12;a++) {
                dx_wash(x+1+a,93+a*7/10,1,8,tint,38);
                dx_wash(x+1+a,104+a*7/10,1,1,0xffefcb,46);
            }
            dx_box(x+1,v-1,12,1,0x73616a); dx_box(x+2,v,10,1,0x423641);
            dx_box(x+1,v+1,12,143-v,0x0d0d17); dx_box(x+1,v-1,3,1,0xc1ac95);
        }
        for(unsigned n=0;n<12;n++)if(notes>>n&1) {
            int x=lamp[n],sharp=0x54a>>n&1,down=held>>n&1,v=(sharp?128:166)+4*down;
            uint32_t c=n==root?mint:gold;
            if(n==root)for(int k=0;k<4;k++)dx_box(x-3+k,v-8+k,7-2*k,1,sharp?mint:0x114b49);
            dx_box(x-5,v-1,11,4,sharp?0x080914:0x5a403c);
            dx_box(x-4,v,9,2,0x271e28); dx_box(x-3,v,7,2,c);
            dx_box(x-3,v,7,1,n==root?0xc0fff0:0xffdd76);
            dx_glow(x,v,9,6,c,sharp?74:41);
            if(down) {
                dx_glow(x,v+2,11,13,c,125); dx_box(x-4,v,9,2,0xffffee);
                dx_box(x-6,v+10,13,1,c);
            }
        }
    }
    if(y>=160) {
        dx_box(33,194,174,37,0x524a4c); dx_box(33,193,174,37,0x07090e);
        dx_grad(35,195,170,33,0x151722,0x0c0e17); dx_box(88,199,1,25,0x34333a);
        for(int j=195;j<=227;j++) {
            int x=51+(227-j)*58/100;
            dx_wash(x,j,14,1,0xa7dedc,11); dx_wash(x+17,j,2,1,0xc6efe9,18);
            dx_wash(x+107,j,24,1,0x98a6c4,11);
        }
        sa_letters(61,197,"1 Key",RGB(183,174,161),0,48);
        sa_letters(147,197,"2 Scale",RGB(183,174,161),0,108);
        if(y==200) {
            dx_glow(61,216,22,11,mint,24); dx_glow(147,216,58,11,gold,24);
            sa_letters(61,209,sg_note_name(root),RGB(116,255,219),3,48);
            sa_letters(147,209,sg_scales[sa_picture.v[1]].name,RGB(255,178,74),3,108);
        }
    }
}
/* Latch one 12 fps frame across the two strips. The portrait stays still. */
static void sa_edit_live(unsigned y)
{
    if(y>40)return;
    dx_canvas=cv_px;
    dx_strip(&sa_picture,y,40);
    int t=sa_picture.t;
    if(sa.scene==SG_PORTER) {
        dx_wash(6,33,1,1,0xffca7d,dx_clamp(dx_wave(t%180*64/180)*5,0,204));
    } else if(sa.scene==SG_SURF) {
        dx_wash(25,33,2,1,0xf2fbff,255-32*__builtin_abs((t+8)%112-56));
        dx_wash(158,17,1,1,0xdef7ff,255-23*__builtin_abs((t+51)%112-56));
    } else if(sa.scene==SG_WOODS) {
        int n=t%94,w=n-76,a=255-24*__builtin_abs((n+23)%94-47);
        if(n>=65 && n<77) {
            int v=38+((n-65)*(n-65)*16+60)/121;
            dx_box(123,v,3,2,0xffba23); dx_box(124,v-1,1,2,0xffeeba);
        } else if(w>0 && w<8)dx_wash(124-w,54,w*2,1,0xfec047,255-32*w);
        if(a>0) {
            dx_wash(52,13,3,3,0xfff7d7,a/4);
            if(a>102) {
                dx_wash(52,14,3,1,0xfff7d7,a*7/8);
                dx_wash(53,12,1,5,0xfff7d7,a*3/4);
            }
            if(a>204){dx_wash(51,14,5,1,0xfff7d7,122);dx_wash(53,11,1,7,0xfff7d7,128);}
            dx_wash(53,14,1,1,0xfffef6,dx_clamp(a*9/5,0,255));
        }
    } else {
        int x=t%144*405/144-65;
        for(int j=y;j<(y?56:40);j++) {
            int u=x-j*42/100,g=j<7 || j>49?54:27;
            for(int i=0;i<25;i++)if(u+i>=33 && u+i<=207)
                dx_wash(u+i,j,1,1,0xfff0cd,i==1?g*3/2:i<5?g:g*(25-i)/32);
        }
    }
    if(!y && sg.cue) {
        if(sa_title_visible())sa_title(sg_records[sa.scene].name);
        else sa_feedback();
    }
}
static void sa_edit_face(unsigned y)
{
    sa_edit_deck(y);
    sa_edit_live(y);
}
