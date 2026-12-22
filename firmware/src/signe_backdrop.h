/* SPDX-License-Identifier: GPL-3.0-only */
#include "fm1_copy_forward.h"

/* Cache only the stationary layers of the current room. Each strip is
 * independent. The dictionary starts black and a literal replaces one
 * entry. Both ends use the LCD's native byte order, including shadows
 * and gradients. A miss always stores both bytes of the original ink. */
enum { SA_ROWS=40, SA_BANDS=240/SA_ROWS, SA_STRIPS=200/SA_ROWS, SA_PIXELS=240*SA_ROWS,
       SA_DICT=232, SA_CAPACITY=69024 };
_Alignas(uint32_t) static uint16_t sa_backing[SA_CAPACITY/2]
#ifdef FM1_DEVICE
    __attribute__((section(".pool"),aligned(4)))
#endif
    ;
#define sa_background ((uint8_t *)(void *)sa_backing)
/* One optional extra strip holds the exposed foreground between
 * score updates. Its contents expire with the current room pass. */
static unsigned sa_plate_offset[SA_BANDS+2];
static unsigned sa_plate_limit=SA_CAPACITY;
static unsigned sa_word_limit=SA_CAPACITY,sa_word_mask;

/* Most words go straight to the LCD. 0xff00..7f repeats one pixel,
 * 0xff80..fe copies the row above and 0xffff escapes a literal.
 * A 0xfexx run repeats four inks, the period of a dithered gradient.
 * Dense texture that exceeds the strip's share gets the byte codec. */
/* A highlighted ENV window stays on a 240-pixel stride for painting.
 * Stop its runs at each edge. A full strip or a packed sliver can run
 * straight across all forty rows. */
static uint16_t *sa_pack(uint16_t *dst,const uint16_t *limit,const uint16_t *src,int w)
{
    int stride=w==SA_WINDOW?240:w;
    int lines=w==SA_WINDOW?SA_ROWS:1;
    int length=w==SA_WINDOW?w:SA_ROWS*w;
    for(int line=0;line<lines;line++) {
        const uint16_t *first=src+line*stride,*end=first+length;
        const uint16_t *p=first;
        while(p<end) {
            if(dst>=limit)return 0;
            uint16_t c=*p;
            if(p!=first && c==p[-1] && end-p>1 && c==p[1]) {
                unsigned n=2;
                while(n<129 && n<end-p && p[n]==c)++n;
                *dst++=0xff00+n-2;
                p+=n;
            } else if(p-src>=stride && p[-stride]==c && end-p>=4 && p[1-stride]==p[1] &&
                      p[2-stride]==p[2] && p[3-stride]==p[3]) {
                int n=4;
                while(n<130 && n<end-p && p[n]==p[n-stride])++n;
                *dst++=0xff80+n-4;
                p+=n;
            } else if(p-first>=4 && p[-4]==c && end-p>=4 &&
                      p[-3]==p[1] && p[-2]==p[2] && p[-1]==p[3]) {
                int n=4;
                while(n<259 && n<end-p && p[n]==p[n-4])++n;
                *dst++=0xfe00+n-4;
                p+=n;
            } else {
                if(c>=0xfe00u) {
                    *dst++=0xffff;
                    if(dst>=limit)return 0;
                }
                *dst++=*p++;
            }
        }
    }
    return dst;
}
/* ENV paints the legend independently. Share the faster word cache
 * among the five strips of scenery and report the same end offset. */
static unsigned sa_plate_bands(void)
{
    return sa.browse?SA_STRIPS:SA_BANDS;
}
static int sa_store_words(unsigned band,const uint16_t *p)
{
    unsigned start=sa_plate_offset[band];
    if(start>=sa_word_limit)return 0;
    unsigned bands=sa_plate_bands();
    unsigned stop=band>=bands?sa_word_limit:start+(sa_word_limit-start)/(bands-band);
    if(sa.browse)p+=sa_window_from[sa.scene];
    uint16_t *dst=sa_pack(sa_backing+((start+1)>>1),sa_backing+(stop>>1),p,sa.browse?SA_WINDOW:240);
    if(!dst)return 0;
    sa_plate_offset[band+1]=(dst-sa_backing)*2;
    return 1;
}
/* A long run can cross its own source. Keep copying forward so new
 * pixels become the next row or four-ink pattern. Both distances are
 * even and large enough for the aligned word copies. A short run fits
 * a three-instruction loop and saves the setup. */
static inline __attribute__((always_inline))
uint16_t *sa_repeat(uint16_t *dst,unsigned back,unsigned n)
{
    const uint16_t *src=dst-back;
    if(n>=24) {
        fm1_copy_forward((unsigned char *)dst,(const unsigned char *)src,2*n);
        return dst+n;
    }
    do { *dst++=*src++; } while(--n);
    return dst;
}
static void sa_unpack(const uint16_t *p,uint16_t *out,int w)
{
    int stride=w==SA_WINDOW?240:w;
    int lines=w==SA_WINDOW?SA_ROWS:1;
    int length=w==SA_WINDOW?w:SA_ROWS*w;
    for(int line=0;line<lines;line++) {
        uint16_t *dst=out+line*stride;
        const uint16_t *end=dst+length;
        while(dst<end) {
            unsigned word=*p++;
            if(word<0xfe00) *dst++=word;
            else if(word<0xff00) {
                unsigned n=word-0xfe00+4;
                dst=sa_repeat(dst,4,n);
            } else if(word<0xff80) {
                unsigned n=word-0xff00+2;
                uint16_t c=dst[-1];
                do { *dst++=c; } while(--n);
            } else if(word!=0xffff) {
                unsigned n=word-0xff80+4;
                dst=sa_repeat(dst,stride,n);
            } else *dst++=*p++;
        }
    }
}
static void sa_restore_words(unsigned band,uint16_t *dst)
{
    if(sa.browse)dst+=sa_window_from[sa.scene];
    sa_unpack(sa_backing+((sa_plate_offset[band]+1)>>1),dst,sa.browse?SA_WINDOW:240);
}
static inline unsigned sa_bucket(uint16_t ink)
{
    return ((uint16_t)(40503u*ink)*SA_DICT)>>16;
}
/* 0..231 refer to the dictionary. 232 is a new ink, 233..253 a
 * horizontal run, 254 an extended run, 255 a copy from the row above. */
static int sa_store_band(unsigned band,const uint16_t *pixels)
{
    if(sa_store_words(band,pixels)) {
        sa_word_mask|=1u<<band;
        return 1;
    }
    sa_word_mask&=~(1u<<band);
    uint16_t dict[SA_DICT]={0};
    unsigned start=sa_plate_offset[band];
    uint8_t *dst=sa_background+start;
    const uint8_t *limit=sa_background+sa_plate_limit;
    const uint16_t *end=pixels+SA_PIXELS;
    for(const uint16_t *p=pixels;p<end;) {
        if(limit-dst<3) return 0;
        uint16_t c=*p;
        if(p!=pixels && p[-1]==c) {
            const uint16_t *q=p+1;
            while(q<end && q-p<277 && *q==c) ++q;
            unsigned n=q-p;
            if(n<=21) *dst++=232+n;
            else { *dst++=254; *dst++=n-22; }
            p=q;
            continue;
        }
        if(p-pixels>=240 && p[-240]==c) {
            const uint16_t *q=p+1;
            while(q<end && q-p<260 && q[-240]==*q) ++q;
            if(q-p>=5) {
                *dst++=255; *dst++=(q-p)-5;
                p=q;
                continue;
            }
        }
        unsigned index=sa_bucket(c);
        if(dict[index]==c) *dst++=index;
        else {
            dict[index]=c;
            *dst++=232; *dst++=c; *dst++=c>>8;
        }
        ++p;
    }
    sa_plate_offset[band+1]=dst-sa_background;
    return 1;
}
/* Only called on a complete strip emitted by sa_store_band. Nothing in
 * this buffer can come from a user file, USB, or the audio processor. */
static void sa_restore_band(unsigned band,uint16_t *out)
{
    if((sa_word_mask>>band)&1u) {
        sa_restore_words(band,out);
        return;
    }
    uint16_t dict[SA_DICT]={0};
    const uint8_t *src=sa_background+sa_plate_offset[band];
    const uint8_t *end=sa_background+sa_plate_offset[band+1];
    while(src<end) {
        unsigned n=*src++;
        if(n<SA_DICT) *out++=dict[n];
        else if(n==232) {
            uint16_t c=src[0]+(src[1]<<8);
            src+=2;
            dict[sa_bucket(c)]=c;
            *out++=c;
        } else if(n==255) {
            n=(*src++) + 5;
            out=sa_repeat(out,240,n);
        } else {
            uint16_t c=out[-1];
            n=n==254?(*src++) + 22:n-232;
            do { *out++=c; } while(--n);
        }
    }
}
