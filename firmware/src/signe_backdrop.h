/* SPDX-License-Identifier: GPL-3.0-only */
#include "fm1_copy_forward.h"

/* Cache only the stationary layers of the current room. Each strip is
 * independent. The dictionary starts black and a literal replaces one
 * entry. Both ends use the LCD's native byte order, including shadows
 * and gradients. A miss always stores both bytes of the original ink. */
enum { SA_ROWS=40, SA_BANDS=240/SA_ROWS, SA_STRIPS=200/SA_ROWS, SA_PIXELS=240*SA_ROWS,
       SA_DICT=232, SA_CAPACITY=80128, SA_LAMPS=40*48 };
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
static uint16_t *sa_pack_rows(uint16_t *dst,const uint16_t *limit,const uint16_t *src,int w,int rows,int plain)
{
    int stride=w==SA_WINDOW?240:w;
    int lines=w==SA_WINDOW?rows:1;
    int length=w==SA_WINDOW?w:rows*w;
    for(int line=0;line<lines;line++) {
        const uint16_t *first=src+line*stride,*end=first+length;
        const uint16_t *p=first;
        /* Escaped ink is always >= 0xfe00. A smaller escape gives
         * the length of an aligned block of original pixels. */
        if(line<plain) {
            unsigned n=w==SA_WINDOW?w:w*plain;
            if(dst>=limit || limit-dst<n+3)return 0;
            *dst++=0xffff;
            *dst++=n;
            dst+=((uintptr_t)dst>>1)&1u;
            memcpy(dst,p,2*n);
            dst+=n;
            p+=n;
        }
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
static uint16_t *sa_pack(uint16_t *dst,const uint16_t *limit,const uint16_t *src,int w)
{
    return sa_pack_rows(dst,limit,src,w,SA_ROWS,0);
}
/* ENV paints the legend independently. Share the faster word cache
 * among the five strips of scenery and report the same end offset. */
static unsigned sa_plate_bands(void)
{
    return sa.browse?SA_STRIPS:SA_BANDS;
}
/* Three strips of the beach are nearly all literals. On ENV its moving
 * window lies between the rods, so every row is needed every time. Keep
 * those three as they are, and copy them in whole words. */
enum { SA_RAW=SA_WINDOW*SA_ROWS };
static uint8_t sa_raw;
/* Repeats in the lower half must never read the upper half: the audio
 * worker can be restoring them at the same time. For each packed strip
 * keep the word boundary outside the pixels, even with no space to spare. */
_Static_assert(!(SA_ROWS%2) && SA_CAPACITY/2<=UINT16_MAX,"independent half strips");
static uint16_t sa_middle[SA_BANDS+1];
static void sa_unpack_rows(const uint16_t *p,uint16_t *out,int w,int rows);
DX_SHARED static void sa_unpack_bytes(const uint8_t *src,uint16_t *out,unsigned count);
typedef struct {
    unsigned kind;
    uint16_t *dst;
    unsigned to;
    const void *src;
    unsigned from;
    const uint16_t *lower;
} sa_crop;
DX_SHARED static __attribute__((noinline)) void sa_crop_half(const sa_crop *c,unsigned half)
{
    if(!c->to) {
        sa_unpack_bytes((const uint8_t *)c->src+half*c->from,c->dst+half*(SA_PIXELS/2),SA_PIXELS/2);
        return;
    }
    if(c->lower) {
        sa_unpack_rows(half?c->lower:c->src,c->dst+half*(SA_PIXELS/2),c->to,SA_ROWS/2);
        return;
    }
    uint16_t *dst=c->dst+half*c->to;
    const uint16_t *src=(const uint16_t *)c->src+half*c->from;
    for(unsigned j=SA_ROWS/2;j;j--,dst+=2*c->to,src+=2*c->from)
        fm1_copy_forward((unsigned char *)dst,(const unsigned char *)src,2*SA_WINDOW);
}
static void sa_crop_rows(uint16_t *dst,unsigned to,const uint16_t *src,unsigned from)
{
    sa_crop job={1,dst,to,src,from,0};
    DX_SHARE(&job,sa_crop_half);
}
static int sa_store_words(unsigned band,const uint16_t *p)
{
    unsigned start=sa_plate_offset[band];
    if(start>=sa_word_limit)return 0;
    unsigned bands=sa_plate_bands();
    unsigned stop=band>=bands?sa_word_limit:start+(sa_word_limit-start)/(bands-band);
    unsigned at=(start+3)&~3u,raw=0;
    sa_raw&=~(1u<<band);
    if(sa.browse) {
        p+=sa_window_from[sa.scene];
        if(sa.scene==SG_SURF && (band&5))raw=SA_RAW;
        /* The last two Porter strips and Hudson's fourth strip have
         * room for the live window. Leave the final strip its share. */
        if((sa.scene!=SG_SURF && band==3 && at+2*SA_RAW+9000<=sa_word_limit) ||
           (band==4 && sa.scene==SG_PORTER))raw=SA_RAW;
    } else if(sa.page==SG_FX && sa.scene==SG_PORTER && band==3) {
        raw=SA_PIXELS;
    } else if(band==3 && sa.scene==SG_PORTER && sa.page==SG_HOME &&
              at+2*(2*SA_PIXELS+SA_LAMPS)<=sa_word_limit) {
        /* The bird and the roofs share this strip. Keep it ready
         * to copy, leaving one strip between traffic and the score
         * plus the lamp patches. A full plate can still fall back. */
        raw=SA_PIXELS;
    } else if(band==SA_BANDS-1 && sa.page!=SG_HOME &&
              !(sa.page==SG_MIX && sa.scene==SG_WOODS)) {
        /* Every score update needs the same clean strip. Keep it
         * whole when the plate and its reserved sprites leave room.
         * Moving foregrounds need that space for a second exposure. */
        raw=SA_PIXELS;
    }
    if(raw && at+2*raw<=sa_word_limit) {
        uint16_t *dst=sa_backing+at/2;
        if(sa.browse)sa_crop_rows(dst,SA_WINDOW,p,240);
        else memcpy(dst,p,2*SA_PIXELS);
        sa_plate_offset[band+1]=at+2*raw;
        sa_raw|=1u<<band;
        return 1;
    }
    int w=sa.browse?SA_WINDOW:240;
    uint16_t *end=sa_backing+(stop>>1);
    /* Downshore's last strip has space for part of each half.
     * Keep the score and the live window inside the normal budget. */
    int plain=sa.scene==SG_SURF && band+1==bands?(sa.browse?6:sa.page==SG_FX?9:0):0;
    uint16_t *dst;
    for(;;plain=0) {
        dst=sa_pack_rows(sa_backing+((start+1)>>1),end,p,w,SA_ROWS/2,plain);
        if(dst) {
            sa_middle[band]=dst-sa_backing;
            dst=sa_pack_rows(dst,end,p+SA_PIXELS/2,w,SA_ROWS/2,plain);
            if(dst)break;
        }
        if(!plain)return 0;
    }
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
DX_SHARED static void sa_unpack_rows(const uint16_t *p,uint16_t *out,int w,int rows)
{
    int stride=w==SA_WINDOW?240:w;
    int lines=w==SA_WINDOW?rows:1;
    int length=w==SA_WINDOW?w:rows*w;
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
                for(;n>=4;n-=4,dst+=4)dst[0]=dst[1]=dst[2]=dst[3]=c;
                while(n--)*dst++=c;
            } else if(word!=0xffff) {
                unsigned n=word-0xff80+4;
                dst=sa_repeat(dst,stride,n);
            } else if(*p>=0xfe00) *dst++=*p++;
            else {
                unsigned n=*p++;
                p+=((uintptr_t)p>>1)&1u;
                fm1_copy_forward((unsigned char *)dst,(const unsigned char *)p,2*n);
                dst+=n;
                p+=n;
            }
        }
    }
}
static void sa_unpack(const uint16_t *p,uint16_t *out,int w)
{
    DX_CALL(sa_unpack_rows,p,out,w,SA_ROWS);
}
static void sa_restore_words(unsigned band,uint16_t *dst)
{
    if(sa.browse)dst+=sa_window_from[sa.scene];
    if((sa_raw>>band)&1u) {
        const uint16_t *src=sa_backing+((sa_plate_offset[band]+3)&~3u)/2;
        if(sa.browse)sa_crop_rows(dst,240,src,SA_WINDOW);
        else memcpy(dst,src,2*SA_PIXELS);
        return;
    }
    sa_crop job={1,dst,sa.browse?SA_WINDOW:240,sa_backing+((sa_plate_offset[band]+1)>>1),
                 0,sa_backing+sa_middle[band]};
    DX_SHARE(&job,sa_crop_half);
}
static inline __attribute__((always_inline)) unsigned sa_bucket(uint16_t ink)
{
    return ((uint16_t)(40503u*ink)*SA_DICT)>>16;
}
/* 0..231 refer to the dictionary. 232 is a new ink, 233..253 a
 * horizontal run, 254 an extended run, 255 a copy from the row above. */
static uint8_t *sa_pack_bytes(uint8_t *dst,const uint16_t *pixels,unsigned count)
{
    uint16_t dict[SA_DICT]={0};
    const uint8_t *limit=sa_background+sa_plate_limit;
    const uint16_t *end=pixels+count;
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
    return dst;
}
static int sa_store_band(unsigned band,const uint16_t *pixels)
{
    if(sa_store_words(band,pixels)) {
        sa_word_mask|=1u<<band;
        return 1;
    }
    sa_word_mask&=~(1u<<band);
    uint8_t *start=sa_background+sa_plate_offset[band],*dst=0;
    sa_middle[band]=0;
    /* Hudson's dense texture often takes the byte path. Give the
     * lower half its own dictionary and row history. If tight, retry
     * as one stream. The split is relative, in bytes, even if odd. */
    if(sa.page==SG_FX && sa.scene==SG_WOODS && sa_word_limit) {
        uint8_t *mid=sa_pack_bytes(start,pixels,SA_PIXELS/2);
        if(mid) {
            dst=sa_pack_bytes(mid,pixels+SA_PIXELS/2,SA_PIXELS/2);
            if(dst)sa_middle[band]=mid-start;
        }
    }
    if(!dst)dst=sa_pack_bytes(start,pixels,SA_PIXELS);
    if(!dst)return 0;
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
    const uint8_t *start=sa_background+sa_plate_offset[band];
    if(sa_middle[band]) {
        sa_crop job={1,out,0,start,sa_middle[band],0};
        DX_SHARE(&job,sa_crop_half);
    } else DX_CALL(sa_unpack_bytes,start,out,SA_PIXELS);
}
DX_SHARED static void sa_unpack_bytes(const uint8_t *src,uint16_t *out,unsigned count)
{
    /* A zero-initialized encoder can name an unwritten slot only
     * for ink 0. Every other bucket gets a literal before its index.
     * This holds independently at the start of each half. */
    uint16_t dict[SA_DICT];
    dict[sa_bucket(0)]=0;
    const uint16_t *end=out+count;
    while(out<end) {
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
