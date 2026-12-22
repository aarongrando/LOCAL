/* SPDX-License-Identifier: GPL-3.0-only */
/* One producer (the draw loop), one consumer (the existing timer after
 * it scans input), both on C0. A slot and its pixels remain owned by
 * the display until SPI acknowledges the *last* byte of that window.
 * The audio callback never touches the display. */
enum { SA_SLOTS=32, SA_WIRE=240*28 };
static uint16_t sa_wire[SA_WIRE] __attribute__((aligned(4)));
typedef struct {
    uint32_t axis[2];
    uint16_t start, bytes;
} sa_window;
static sa_window sa_queue[SA_SLOTS];
static volatile unsigned sa_push,sa_pop,sa_ack;
/* The end of the last pixel transfer, on the same clock as the
 * renderer. Read only when the consumer has drained the queue. */
static volatile unsigned sa_landed,sa_acked;
static unsigned sa_write;
/* A slot without pixels moves the lower part of the picture. Rows from
 * the named one down show LCD rows SA_DECK onwards, which include the 80
 * the screen never sees. See signe_deck.h. Its four words are the fixed
 * rows above, the moving rows, the fixed rows below and their origin. */
enum { SA_DECK=216 };
static uint32_t sa_deck_row=SA_DECK<<8;
static uint8_t sa_lifted,sa_lost;

/* Reserve an unbroken run of pixels. Wrap only into storage which the
 * consumer has already released. The producer cannot lap the reader. */
static sa_window *sa_reserve(unsigned n)
{
    unsigned head=sa_push,tail=sa_pop,at=sa_write;
    if(head-tail>=SA_SLOTS)return 0;
    RING_PUBLISH();
    if(head!=tail) {
        unsigned begin=sa_queue[tail&(SA_SLOTS-1)].start;
        if(at<=begin) {
            if(at+n>begin)return 0;
        } else if(at+n>SA_WIRE) {
            if(n>begin)return 0;
            at=0;
        }
    } else {
        at=0;
        sa_ack=fm1_ms;
    }
    sa_window *slot=&sa_queue[head&(SA_SLOTS-1)];
    slot->start=at;
    slot->bytes=2*n;
    sa_write=at+n;
    return slot;
}

#ifdef FM1_DEVICE
static volatile unsigned sa_stage;
/* Startup, the updater and the fault screen own the polling path. Once
 * pop==push the interrupt cannot start another transfer. lcd_sync will
 * finish the single outstanding command or data block, if any. */
static int sa_lcd_revoke(void)
{
    sa_pop=sa_push;
    sa_lost=1;
    RING_PUBLISH();
    unsigned pending=sa_stage;
    sa_stage=0;
    return pending!=0;
}

/* The six stages are column command/data, row command/data, write
 * command/pixels. A move has four, the last one numbered six. Poll only the eleven short setup bytes. If they ever
 * take more than 12 us, resume on the next tick. Never spin on pixels
 * or call flash from this path. The foreground handles a stuck bus. */
FM1_INLINE void sa_lcd_tick(void)
{
    unsigned k=sa_stage;
    if(k && !fm1_lcd_done())return;
    unsigned began=fm1_ticks();
    for(;;) {
        if(k) {
            fm1_lcd_ack();
            fm1_lcd_deselect();
            if(k==6) {
                sa_stage=k=0;
                sa_ack=fm1_ms;
                sa_landed=began;
                sa_acked=sa_pop+1;
                RING_PUBLISH();
                ++sa_pop;
                if(sa_pop==sa_push)return;
            }
        }
        const sa_window *p=&sa_queue[sa_pop&(SA_SLOTS-1)];
        unsigned pixels=p->bytes;
        sa_stage=!pixels && k==3?6:k+1;
        if(k==5) {
            fm1_lcd_send_data(sa_wire+p->start,p->bytes);
            return;
        }
        if(k&1)fm1_lcd_send_data(!pixels && k==3?&sa_deck_row:&p->axis[k>>1],pixels?4:k==1?6:2);
        else fm1_lcd_send_cmd(pixels?0x2a+(k>>1):0x33+2*k);
        k=sa_stage;
        while(!fm1_lcd_done())
            if(fm1_ticks()-began>=12*FM1_TICKS_PER_US)return;
    }
}
#else
/* Exercise exactly the same wrap and lifetime rules on the host LCD,
 * with the controller's spare rows and the point the picture moves from. */
static uint16_t sa_spare[240*80];
static unsigned sa_fixed=SA_DECK;
static uint16_t sa_lcd_pixel(unsigned x,unsigned y)
{
    if(y>=sa_fixed) {
        y+=SA_DECK-sa_fixed;
        if(y>=320)y-=320-sa_fixed;
    }
    return y<240?fb[240*y+x]:sa_spare[240*(y-240)+x];
}
static void sa_lcd_tick(void)
{
    if(sa_pop==sa_push)return;
    const sa_window *p=&sa_queue[sa_pop&(SA_SLOTS-1)];
    unsigned a=p->axis[1];
    unsigned x=(p->axis[0]>>8)&255,y=((a&255)<<8)|((a>>8)&255);
    unsigned w=1+(p->axis[0]>>24)-x,h=1+(((a>>8)&0xff00)|(a>>24))-y;
    if(!p->bytes)sa_fixed=x;
    else {
        unsigned seen=y>=240?0:y+h>240?240-y:h;
        if(seen)lcd_blit(x,y,w,seen,sa_wire+p->start);
        for(unsigned j=seen;j<h;j++)for(unsigned i=0;i<w;i++)
            sa_spare[240*(y-240+j)+x+i]=swap16(sa_wire[p->start+w*j+i]);
    }
    sa_ack=fm1_ms;
    sa_landed=fm1_ms*24000u;
    sa_acked=sa_pop+1;
    ++sa_pop;
}
#endif
