/* SPDX-License-Identifier: GPL-3.0-only */
/* Run the device SPI state machine against a delayed, byte-checking LCD.
 * Never substitute host elapsed time for an on-device measurement. */
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#define FM1_DEVICE 1
#define FM1_INLINE static inline __attribute__((always_inline))
#define FM1_TICKS_PER_US 24
#define SA_STEP_RAM
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
static uint32_t fm1_ms,stamp,delay,stage,pictures,batches;
/* The interrupt request of a finished pixel transfer. */
static int armed,skipped;
static void fm1_lcd_ack(void){assert(!delay);}
static void fm1_lcd_irq_disable(void){armed=0;}
static uint32_t fm1_ticks(void){return ++stamp;}
static int fm1_lcd_done(void){if(delay){--delay;return 0;}return 1;}
static void fm1_lcd_deselect(void){assert(!delay);}
static void fm1_lcd_send_cmd(uint8_t c);
static void fm1_lcd_send_data(const void *p,uint32_t n);
static void fm1_lcd_send_pixels(const void *p,uint32_t n);
static uint32_t irq_save(void);
static void irq_restore(uint32_t old);
#include "../firmware/src/signe_lcd.h"

static uint32_t value(unsigned slot,unsigned offset)
{
    return (slot*2719+offset*37)&65535;
}
/* Every fifth slot moves the picture instead of painting it. */
static int moves(unsigned slot) { return slot%5==3; }
static unsigned pixels(unsigned slot)
{
    if(moves(slot))return 0;
    return 64*(1+(slot*73u)%63);
}
/* The LCD keeps the columns and rows it was last told, also through a
 * move. Neighbours share one of them, or both, every few windows. */
static uint32_t told[2],axis_of[2][64];
static unsigned near(unsigned slot,unsigned k)
{
    static const uint8_t back[2][11]={{0,0,1,2,0,0,1},{0,0,0,0,0,1,2}};
    return 4*(slot-back[k][slot%11])+k;
}
static void fm1_lcd_send_cmd(uint8_t c)
{
    assert(!delay && !armed);
    if(moves(pictures)) {
        assert(stage==0 || stage==2);
        assert(c==(stage?0x37:0x33));
    } else {
        /* A command may be left out only if the LCD already has it. */
        while(stage<4 && c!=0x2a+stage/2) {
            assert(!(stage&1) && told[stage/2]==axis_of[stage/2][pictures&63]);
            stage+=2;
            ++skipped;
        }
        assert(c==0x2a+stage/2);
    }
    ++stage;
    delay=pictures%13?5:360;
}
static void fm1_lcd_send_data(const void *data,uint32_t n)
{
    assert(!delay && !armed);
    if(moves(pictures)) {
        const uint8_t *p=data;
        uint32_t next=axis_of[1][pictures&63];
        assert(!((uintptr_t)p&3));
        if(stage==1) {
            assert(n==6 && *(const uint32_t*)data==axis_of[0][pictures&63]);
            assert(p[4]==(next&255) && p[5]==(next>>8&255));
            ++stage;
        } else {
            assert(stage==3 && n==2 && !p[0] && p[1]==SA_DECK);
            ++pictures;
            stage=0;
        }
        delay=pictures%7?26:300;
    } else {
        assert((stage==1 || stage==3) && n==4);
        told[stage/2]=*(const uint32_t*)data;
        assert(told[stage/2]==axis_of[stage/2][pictures&63]);
        delay=pictures%7?26:300;
        ++stage;
    }
}
static void fm1_lcd_send_pixels(const void *data,uint32_t n)
{
    assert(!delay && !armed && !moves(pictures) && stage==5);
    assert(told[0]==axis_of[0][pictures&63] && told[1]==axis_of[1][pictures&63]);
    assert(n==2*pixels(pictures));
    const uint16_t *p=data;
    assert(p>=sa_wire && p+n/2<=sa_wire+SA_WIRE);
    for(unsigned i=0;i<n/2;i++)assert(p[i]==value(pictures,i));
    ++pictures;
    delay=n/99+1;
    stage=0;
    armed=1;
}
static unsigned held;
static uint32_t irq_save(void){return held++;}
static void irq_restore(uint32_t old){held=old;}
static void enqueue(sa_window *p)
{
    for(unsigned k=0;k<2;k++)axis_of[k][batches&63]=p->axis[k]=near(batches,k);
    for(unsigned i=0;i<pixels(batches);i++)sa_wire[p->start+i]=value(batches,i);
    RING_PUBLISH();
    ++sa_push;
    ++batches;
}
static void tick(void)
{
    unsigned t=stamp,tail=sa_pop,previous=sa_queue[sa_pop&(SA_SLOTS-1)].landed;
#define LANDED sa_queue[tail&(SA_SLOTS-1)].landed
    /* The timer, SPI's own interrupt and the foreground all take the
     * same step. SPI only asks when the pixels are out. */
    static unsigned turn;
    switch(turn++%3) {
    case 0: if(armed && !delay)fm1_lcd_irq(); break;
    case 1: sa_lcd_hurry(); break;
    default: if(sa_push!=sa_pop)fm1_lcd_irq();
    }
    assert(!held);
    if(sa_pop!=tail) {
        /* A move is short enough to finish along with its neighbour. */
        assert(sa_pop-tail<=2 && sa_acked==sa_pop);
        assert(LANDED>t && LANDED<=stamp);
    } else assert(LANDED==previous);
    assert(stamp-t<=12*FM1_TICKS_PER_US+1);
    ++fm1_ms;
    assert(fm1_ms<8000000);
}
/* Two neighbouring windows sharing the same column. No timer or
 * foreground step is available between the two completions. */
static void check_chain(void)
{
    pictures=batches=1;
    enqueue(sa_reserve(pixels(1)));
    enqueue(sa_reserve(pixels(2)));
    sa_lcd_hurry();
    assert(armed && delay && pictures==2 && !sa_pop);
    fm1_lcd_irq();  /* a stale request while the first DMA is busy */
    assert(armed && delay && pictures==2 && !sa_pop);
    delay=0;
    fm1_lcd_irq();
    assert(armed && delay && pictures==3 && sa_pop==1 && skipped==1);
    delay=0;
    fm1_lcd_irq();
    assert(!armed && !sa_stage && sa_pop==sa_push && sa_acked==sa_pop);
}
/* Even with the wire idle, a move or the next picture may not use
 * the last window of a picture until its time has been collected. */
static void check_landing(void)
{
    sa_flight.pixels=1;
    sa_flight.due=UINT32_MAX-2;
    sa_pop=sa_push=sa_flight.due+SA_SLOTS-2;
    assert(sa_reserve(0));
    sa_pop=++sa_push;
    assert(!sa_reserve(0) && !sa_reserve(16));
    sa_flight.pixels=0;
    assert(sa_reserve(16)==&sa_queue[(sa_flight.due-1)&(SA_SLOTS-1)]);
    sa_pop=sa_push=0;
}
int main(void)
{
    check_landing();
    check_chain();
    pictures=batches=0;
    skipped=0;
    assert(!sa_lcd_revoke());
    sa_push=sa_pop=UINT32_MAX-157;
    while(batches<50000) {
        sa_window *p=sa_reserve(pixels(batches));
        if(p)enqueue(p);
        if(!p || (batches&7)==0)tick();
    }
    while(sa_push!=sa_pop)tick();
    assert(!sa_stage && !delay && !stage && pictures==batches);
    assert(skipped>12000);
    sa_lost=0;
    assert(!sa_lcd_revoke() && sa_lost && !sa_known);
    while(moves(batches)) { ++batches; ++pictures; }
    enqueue(sa_reserve(pixels(batches)));
    tick();
    assert(sa_stage);
    delay=999999;
    for(unsigned i=0;i<300;i++)tick();
    assert(armed && sa_lcd_revoke() && sa_push==sa_pop && !sa_stage);
    assert(!armed && !sa_known && delay);
    assert(sa_acked!=sa_pop);
    /* A late request must leave completion to lcd_sync. */
    delay=0;
    fm1_lcd_irq();
    assert(!armed && !delay && !sa_stage && sa_push==sa_pop);
    puts("Local LCD: 50000 windows and moves, split commands, wrap, stuck bus and handoff passed.");
}
