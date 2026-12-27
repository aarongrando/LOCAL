/* SPDX-License-Identifier: GPL-3.0-only */
/* One producer (the draw loop), one consumer (SPI completion with a timer
 * fallback), both on C0. A slot and its pixels remain owned by
 * the display until SPI acknowledges the *last* byte of that window.
 * The audio callback never touches the display. */
/* The carriage sends over a hundred windows of about 56 pixels. Nothing
 * refills the queue during an audio block, and 32 such windows go out in
 * less time than one block takes. */
enum { SA_SLOTS=64, SA_WIRE=240*28 };
static uint16_t sa_wire[SA_WIRE] __attribute__((aligned(4)));
typedef struct {
    uint32_t axis[2];
    uint16_t start, bytes;
    uint32_t landed;
} sa_window;
static sa_window sa_queue[SA_SLOTS];
static volatile unsigned sa_push,sa_pop,sa_ack;
/* A slot keeps the end of its pixel transfer, on the same clock as the
 * renderer. The last window that arrived was number sa_acked-1. */
static volatile unsigned sa_acked;
static unsigned sa_write;
/* The queue owns its copy of every pixel. The next strip may be drawn
 * as soon as the last window has been published. Windows arrive in order,
 * so the next picture follows the one in flight without waiting for it.
 * The window numbered due-1 is the last of the picture in flight. */
static struct {
    unsigned due,start,peak,ticks,pixels,bursts,force,cost[4],room;
} sa_flight;

/* A slot without pixels moves the lower part of the picture. Rows from
 * the named one down show LCD rows SA_DECK onwards, which include the 80
 * the screen never sees. See signe_deck.h. Its four words are the fixed
 * rows above, the moving rows, the fixed rows below and their origin. */
enum { SA_DECK=216 };
static uint32_t sa_deck_row=SA_DECK<<8;

/* A trial build (--define SA_TRACE=1) can log one third of a second of
 * drawing, transfers and audio on a single clock. Reading index 100 arms
 * it, 101 takes the next two events. Low byte: the event. The rest: 3 MHz. */
#if defined(SA_TRACE) && defined(FM1_DEVICE)
enum { SA_TRACE_SIZE=768 };
static uint32_t sa_trace[SA_TRACE_SIZE] __attribute__((section(".pool"),aligned(4)));
static volatile unsigned sa_traced=SA_TRACE_SIZE;
static uint32_t irq_save(void);
static void irq_restore(uint32_t old);
/* Inlined where the timer calls it: that code is in RAM, out of a short
 * call's reach of the flash, the interrupt lock included. An audio block
 * landing inside it costs one event. */
FM1_INLINE void sa_log_here(unsigned what)
{
    unsigned n=sa_traced;
    if(n<SA_TRACE_SIZE) {
        sa_trace[n]=(fm1_ticks()>>3)<<8|what;
        sa_traced=n+1;
    }
}
static __attribute__((noinline)) void sa_log(unsigned what)
{
    uint32_t irq=irq_save();
    sa_log_here(what);
    irq_restore(irq);
}
#define SA_MARK(what) sa_log(what)
#define SA_MARK_HERE(what) sa_log_here(what)
#else
#define SA_MARK(what) ((void)0)
#define SA_MARK_HERE(what) ((void)0)
#endif
static uint8_t sa_lifted,sa_lost;

/* Reserve an unbroken run of pixels. Wrap only into storage which the
 * consumer has already released. The producer cannot lap the reader. */
static inline __attribute__((always_inline)) sa_window *sa_reserve(unsigned n)
{
    unsigned head=sa_push,tail=sa_pop,at=sa_write;
    /* Both a shelf move and the next scene may get here before the
     * foreground reads the previous picture's last timestamp. */
    if(head-tail>=SA_SLOTS || (sa_flight.pixels && head-sa_flight.due>=SA_SLOTS-1))return 0;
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
static uint32_t irq_save(void);
static void irq_restore(uint32_t old);
static volatile unsigned sa_stage;
/* The LCD retains both ranges across writes and scroll commands. */
static uint32_t sa_told[2];
static uint8_t sa_known;
/* Startup, the updater and the fault screen own the polling path. Once
 * pop==push the interrupt cannot start another transfer. lcd_sync will
 * finish the single outstanding command or data block, if any. */
static int sa_lcd_revoke(void)
{
    sa_pop=sa_push;
    /* Even a stalled DMA must leave the next polled command unarmed. */
    fm1_lcd_irq_disable();
    sa_lost=1;
    sa_known=0;
    RING_PUBLISH();
    unsigned pending=sa_stage;
    sa_stage=0;
    return pending!=0;
}

/* The six stages are column command/data, row command/data, write
 * command/pixels. A move has four, the last one numbered six. Poll only
 * the eleven short setup bytes. If they ever take more than 12 us, resume
 * on the next tick. Never spin on pixels or call flash from this path. The
 * foreground handles a stuck bus.
 *
 * SPI1 calls this the moment a window is out. The timer still looks every
 * 100 us, and the foreground when it has filled an empty queue. The two
 * interrupts share one priority, so neither can come inside the other. */
#ifndef SA_STEP_RAM
#define SA_STEP_RAM __attribute__((section(".ram_audio.scanner"),noinline,used))
#endif
SA_STEP_RAM void fm1_lcd_irq(void)
{
    unsigned k=sa_stage;
    if(k && !fm1_lcd_done())return;
    if(k==6)fm1_lcd_irq_disable();
    if(sa_push==sa_pop)return;
    unsigned began=fm1_ticks();
    for(;;) {
        if(k) {
            fm1_lcd_ack();
            fm1_lcd_deselect();
            if(k==6) {
                sa_stage=k=0;
                sa_ack=fm1_ms;
                sa_queue[sa_pop&(SA_SLOTS-1)].landed=began;
                sa_acked=sa_pop+1;
                RING_PUBLISH();
                ++sa_pop;
                SA_MARK_HERE(0x60);
                if(sa_pop==sa_push)return;
            }
        }
        const sa_window *p=&sa_queue[sa_pop&(SA_SLOTS-1)];
        unsigned pixels=p->bytes;
        if(pixels && sa_known)
            while(k<4 && !(k&1) && sa_told[k/2]==p->axis[k/2])k+=2;
        sa_stage=!pixels && k==3?6:k+1;
        if(k==5) {
            sa_told[0]=p->axis[0];
            sa_told[1]=p->axis[1];
            sa_known=1;
            fm1_lcd_send_pixels(sa_wire+p->start,pixels);
            return;
        }
        if(k&1)fm1_lcd_send_data(!pixels && k==3?&sa_deck_row:&p->axis[k>>1],pixels?4:k==1?6:2);
        else fm1_lcd_send_cmd(pixels?0x2a+(k>>1):0x33+2*k);
        k=sa_stage;
        while(!fm1_lcd_done())
            if(fm1_ticks()-began>=12*FM1_TICKS_PER_US)return;
    }
}
/* Start the first window of an empty queue at once. The step is in RAM,
 * out of a short call's reach. */
static __attribute__((noinline)) void sa_lcd_hurry(void)
{
    if(sa_push==sa_pop || (sa_stage && !fm1_lcd_done()))return;
    void (* volatile step)(void)=fm1_lcd_irq;
    uint32_t irq=irq_save();
    step();
    irq_restore(irq);
}
#else
#define sa_lcd_hurry() ((void)0)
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
    sa_queue[sa_pop&(SA_SLOTS-1)].landed=fm1_ms*24000u;
    sa_acked=sa_pop+1;
    ++sa_pop;
}
#endif
