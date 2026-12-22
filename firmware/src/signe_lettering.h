/* SPDX-License-Identifier: GPL-3.0-only */
/* Moth's rounded type. Keep the small face in the application so every
 * control remains readable even when the media bank is missing. */
#include "../gen/signe_regular.inc"
#include "../gen/signe_labels.inc"
static void sa_case(const char *s,char *out)
{
    static const char *const keep[]={"MIDI","BPM","FX","LFO","ENV","ARP","SEQ","GLO","CH","USB","SEL","REC","ALG","FM"};
    unsigned i=0;
    while(*s && i<94) {
        if(*s<'A'||*s>'Z'){out[i++]=*s++;continue;}
        unsigned n=0,caps=0;
        while(s[n]>='A' && s[n]<='Z')n++;
        for(unsigned k=0;k<sizeof keep/sizeof *keep;k++) {
            unsigned j=0;
            while(j<n && keep[k][j]==s[j])j++;
            if(j==n && !keep[k][j]){caps=1;break;}
        }
        for(unsigned k=0;k<n && i<94;k++)out[i++]=*s+++(k&&!caps?32:0);
    }
    out[i]=0;
}
static const uint8_t *sa_face_data(unsigned face)
{
    static const uint32_t addr[]={0,SG_FONT_1,SG_FONT_2,SG_FONT_3};
    return face && sg_amb_here()?sg_amb_ptr(addr[face]):sa_regular;
}
static unsigned sa_glyph(const uint8_t *font,unsigned c)
{
    const uint8_t *p=font+2+2*(c-32<95?c-32:31);
    return p[0]+(p[1]<<8);
}
static int sa_measure(const uint8_t *f,const char *s)
{
    int w=0;
    while(*s) {
        unsigned n=sa_glyph(f,*s++)&15;
        if(!n)return 999;
        w+=n+f[1];
    }
    return w?w-f[1]:0;
}
/* Rescue, crash and update text can precede flash validation. Preserve
 * upper-case diagnostic codes and double the embedded eight-pixel caps. */
static int32_t sa_system_type(int32_t x,const char *s,uint16_t c,unsigned scale,int draw)
{
    if(!draw)return sa_measure(sa_regular,s)*scale;
    while(*s) {
        unsigned code=sa_glyph(sa_regular,*s++),width=code&15;
        const uint8_t *g=sa_regular+192+(code>>4);
        for(unsigned j=0;j<8*scale;j++)for(unsigned i=0;i<width*scale;i++) {
            if((unsigned)(x+i)>=cv_w)continue;
            unsigned k=j/scale*width+i/scale;
            unsigned b=(g[k>>2]>>(2*(k&3)))&3;
            *hd__at(x+i,j)=swap16(hd_mix(0,c,b*85));
        }
        x+=(width+1)*scale;
    }
    return x;
}
static void sa_print_letters(int x,int y,const char *s,uint16_t fg,const uint8_t *f)
{
    for(unsigned a=0;s[a];a++) {
        unsigned code=sa_glyph(f,s[a]),width=code&15;
        unsigned rows=f[0];
        if(rows&128) {
            rows=(rows&127)+3*(code>>15);
            code&=0x7fff;
        }
        const uint8_t *g=f+192+(code>>4);
        for(unsigned j=0;j<rows;j++) {
            if((unsigned)(y+j+cv_oy)>=cv_h)continue;
            for(unsigned i=0;i<width;i++) {
                unsigned k=j*width+i,b=(g[k>>2]>>(2*(k&3)))&3;
                if(!b || (unsigned)(x+i-cv_ox)>=cv_w)continue;
                uint16_t *p=hd__at(x+i,y+j);
                *p=swap16(hd_mix(swap16(*p),fg,b*85));
            }
        }
        x+=width+f[1];
    }
}
/* A negative y measures only. Centre a string when a width limit is set. */
static int sa_letters(int x,int y,const char *source,uint16_t fg,unsigned face,int limit)
{
    char s[96];
    sa_case(source,s);
    const uint8_t *f=sa_face_data(face);
    int w=sa_measure(f,s);
    int max=limit?limit:face==3 && s[0] && (!s[1]||!s[2]||!s[3]||!s[4])?48:240;
    while(face && w>max) {
        f=sa_face_data(--face);
        w=sa_measure(f,s);
    }
    if(y<0)return w;
    if(limit)x-=w/2;
    sa_print_letters(x,y,s,fg,f);
    return w;
}
#define br_widget_text_width(s) sa_letters(0,-1,s,0,0,0)
#define br_widget_text_width_scaled(s,z) sa_letters(0,-1,s,0,(z)>1?3:0,0)
#define br_widget_text(x,y,s,c) sa_letters(x,(y)-1,s,c,0,0)
#define br_widget_text_2x(x,y,s,c) sa_letters(x,y,s,c,3,0)
