/* SPDX-License-Identifier: GPL-3.0-only */
/* Run the device SPI state machine against a delayed, byte-checking LCD.
 * Never substitute host elapsed time for an on-device measurement. */
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#define FM1_DEVICE 1
#define FM1_INLINE static inline __attribute__((always_inline))
#define FM1_TICKS_PER_US 24
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
static uint32_t fm1_ms,stamp,delay,stage,pictures,batches;
static void fm1_lcd_ack(void){assert(!delay);}
static uint32_t fm1_ticks(void){return ++stamp;}
static int fm1_lcd_done(void){if(delay){--delay;return 0;}return 1;}
static void fm1_lcd_deselect(void){assert(!delay);}
static void fm1_lcd_send_cmd(uint8_t c);
static void fm1_lcd_send_data(const void *p,uint32_t n);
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
static void fm1_lcd_send_cmd(uint8_t c)
{
    assert(stage==0 || stage==2 || stage==4);
    if(moves(pictures))assert(!delay && c==(stage?0x37:0x33));
    else assert(!delay && c==0x2a+stage/2);
    ++stage;
    delay=pictures%13?5:360;
}
static void fm1_lcd_send_data(const void *data,uint32_t n)
{
    assert(!delay);
    if(moves(pictures)) {
        const uint8_t *p=data;
        assert(!((uintptr_t)p&3));
        if(stage==1) {
            assert(n==6 && *(const uint32_t*)data==pictures*4);
            assert(p[4]==((pictures*4+1)&255) && p[5]==((pictures*4+1)>>8&255));
            ++stage;
        } else {
            assert(stage==3 && n==2 && !p[0] && p[1]==SA_DECK);
            ++pictures;
            stage=0;
        }
        delay=pictures%7?26:300;
    } else if(stage==5) {
        assert(n==2*pixels(pictures));
        const uint16_t *p=data;
        assert(p>=sa_wire && p+n/2<=sa_wire+SA_WIRE);
        for(unsigned i=0;i<n/2;i++)assert(p[i]==value(pictures,i));
        ++pictures;
        delay=n/99+1;
        stage=0;
    } else {
        assert((stage==1 || stage==3) && n==4);
        assert(*(const uint32_t*)data==pictures*4+stage/2);
        delay=pictures%7?26:300;
        ++stage;
    }
}
static void enqueue(sa_window *p)
{
    p->axis[0]=4*batches;
    p->axis[1]=4*batches+1;
    for(unsigned i=0;i<pixels(batches);i++)sa_wire[p->start+i]=value(batches,i);
    RING_PUBLISH();
    ++sa_push;
    ++batches;
}
static void tick(void)
{
    unsigned t=stamp,tail=sa_pop,previous=sa_landed;
    if(sa_push!=sa_pop)sa_lcd_tick();
    if(sa_pop!=tail) {
        /* A move is short enough to finish along with its neighbour. */
        assert(sa_pop-tail<=2 && sa_acked==sa_pop);
        assert(sa_landed>t && sa_landed<=stamp);
    } else assert(sa_landed==previous);
    assert(stamp-t<=12*FM1_TICKS_PER_US+1);
    ++fm1_ms;
    assert(fm1_ms<4000000);
}
int main(void)
{
    sa_push=sa_pop=UINT32_MAX-157;
    while(batches<50000) {
        sa_window *p=sa_reserve(pixels(batches));
        if(p)enqueue(p);
        if(!p || (batches&7)==0)tick();
    }
    while(sa_push!=sa_pop)tick();
    assert(!sa_stage && !delay && !stage && pictures==batches);
    sa_lost=0;
    assert(!sa_lcd_revoke() && sa_lost);
    while(moves(batches)) { ++batches; ++pictures; }
    enqueue(sa_reserve(pixels(batches)));
    tick();
    assert(sa_stage);
    delay=999999;
    for(unsigned i=0;i<300;i++)tick();
    assert(sa_lcd_revoke() && sa_push==sa_pop && !sa_stage);
    assert(sa_acked!=sa_pop);
    puts("Local LCD: 50000 windows and moves, split commands, wrap, stuck bus and handoff passed.");
}
