/* SPDX-License-Identifier: GPL-3.0-only */
/* The LCD keeps 320 rows and shows 240. The playing lane's shelf is
 * printed into the rows nobody sees while the room plays on, and the
 * controller lifts it over the picture. A step of the slide is a single
 * command, whatever the place behind it costs to draw. The scenery goes
 * on underneath, so nothing needs rebuilding when the shelf leaves.
 *
 * Row s of the shelf lives in LCD row SA_DECK+s. Its first SA_HEAD rows
 * share the bottom of the visible picture and are printed on the way
 * up. The rest waits below. Each instrument has its own column: a new
 * pick prints the two that changed, one on the wire while the next is
 * being painted. */
enum { SA_HEAD=240-SA_DECK, SA_BAY=240/SG_TONES, SA_BODY=SA_POP-SA_HEAD,
       SA_SLICE=19, SA_UNPRINTED=255 };
_Static_assert(SA_DECK+SA_POP<=320 && !(SA_DECK%SA_TILE),"The shelf fits the LCD's spare rows");
_Static_assert(SA_BAY*SA_POP<=SA_PIXELS && 240*SA_HEAD<=SA_PIXELS,"A column fits the strip");
/* The light, place and lane that a column was printed in, then its
 * shape and lock if it is the lit one. */
typedef struct { uint32_t room; uint8_t lit; } sa_print;
static struct {
    sa_print head[SG_TONES],body[SG_TONES],part;
    uint32_t room,since,moved;
    const uint16_t *from;
    uint16_t row;
    uint8_t x,w,left,lit,bay,done;
    uint8_t up,ready,owed,level,turn;
    uint8_t rose,steps;
} sa_deck={.head={{0,SA_UNPRINTED},{0,SA_UNPRINTED},{0,SA_UNPRINTED}},
           .body={{0,SA_UNPRINTED},{0,SA_UNPRINTED},{0,SA_UNPRINTED}},.level=SA_HEAD};

/* Called up and not yet back down. */
static int sa_called(void)
{
    return sg_shelves() && fm1_ms-sg.shelf_touch<SG_HOLD+SG_FALL;
}
/* The picture was begun with the pick that is playing now. */
static int sa_current(void)
{
    unsigned lane=sg_lane();
    return sa.player==lane && sa_update.choice==sg_user.tone[sg_user.selected][lane] &&
        sa_update.shape==*sg_shape(sg_user.selected,lane);
}
static uint8_t sa_since_touch(void)
{
    unsigned ms=fm1_ms-sg.shelf_touch;
    return ms>255?255:ms;
}
/* Move the shelf to where the clock has it. Cheap enough to call from
 * the middle of a drawing. Only the queue decides the order of a step
 * and the columns it uncovers. */
static void sa_lift(void)
{
    if(sa_lost) {
        sa_lost=0;
        for(unsigned i=0;i<SG_TONES;i++)sa_deck.head[i].lit=sa_deck.body[i].lit=SA_UNPRINTED;
        sa_deck.level=SA_HEAD;
        sa_deck.up=sa.rise=0;
        sa_deck.owed=1;
        sa_deck.bay=SG_TONES;
    }
    if(!sa_deck.up)return;
    unsigned level=SA_HEAD;
    int called=sa_called();
    if(called) {
        /* A new lane shows its name first and slides when it is ready. */
        if(!sa_deck.ready)sg.shelf_since=fm1_ms;
        level=br_clip(sa_ease(sg_shelf_travel()),SA_HEAD,SA_POP);
    }
    if(level!=sa_deck.level) {
        if(called && fm1_ms-sa_deck.moved<8)return;
        sa_window *slot=sa_reserve(0);
        if(!slot)return;
        sa_lifted=1;
        slot->axis[0]=((240-level)<<8)|((80+level)<<24);
        slot->axis[1]=0;
        RING_PUBLISH();
        ++sa_push;
        sa_deck.moved=fm1_ms;
        sa_deck.level=level;
        if(sa_deck.steps<255)++sa_deck.steps;
        if(level==SA_POP && !sa_deck.rose)sa_deck.rose=sa_since_touch();
    }
    sa.rise=level;
    if(!called) {
        /* The room takes its last three rows of tiles back. */
        sa_deck.up=sa.rise=0;
        sa_deck.owed=1;
        sg.dirty=1;
    }
}
/* The next step of a slide that has begun, without leaving a drawing.
 * Starting, ending and recovering belong to sg_draw. */
#ifndef SA_PASS_TIME
#define SA_PASS_TIME()
#endif
static __attribute__((noinline)) void sa_breathe(void)
{
    SA_PASS_TIME();
    if(sa_deck.up && sa_deck.ready && !sa_lost && sa_called())sa_lift();
}
static int sa_deck_send(void)
{
    while(sa_deck.left) {
        unsigned w=sa_deck.w,h=SA_WIRE/2/w;
        if(h>sa_deck.left)h=sa_deck.left;
        sa_window *slot=sa_reserve(w*h);
        if(!slot)return 0;
        memcpy(sa_wire+slot->start,sa_deck.from,w*h*2);
        sa_deck.from+=w*h;
        unsigned top=SA_DECK+sa_deck.row,end=top+h-1;
        slot->axis[0]=(sa_deck.x<<8)|((sa_deck.x+w-1)<<24);
        slot->axis[1]=(top>>8)|((top&255)<<8)|((end>>8)<<16)|((end&255)<<24);
        RING_PUBLISH();
        ++sa_push;
        sa_deck.row+=h;
        sa_deck.left-=h;
    }
    return 1;
}
static void sa_deck_print(unsigned bay,unsigned n,unsigned row,unsigned h)
{
    cv_w=SA_BAY*n; cv_ox=SA_BAY*bay;
    cv_h=h; cv_oy=-(int)row;
    sa_print_shelf(0,bay,bay+n);
    sa_deck.x=cv_ox; sa_deck.w=cv_w;
    sa_deck.row=row; sa_deck.left=h;
    sa_deck.from=cv_px;
    cv_w=240; cv_h=SA_ROWS;
    cv_ox=cv_oy=0;
    sa_deck_send();
}
/* Print one piece, the most urgent first. Nothing to do costs a few
 * comparisons. Called between strips, when the working strip is free. */
static int sa_deck_work(void)
{
    if(sg_panel(sa.page) || sa.browse || sg.guide || sg.pressing ||
       sa.scene!=sg.dial.scene || !sa_current())return 0;
    unsigned p=sa_update.palette,choice=sa_update.choice;
    uint32_t room=(p&127)|((p>>1)&(127u<<7))|((p>>2)&(127u<<14))|((p>>3)&(127u<<21))|
        ((uint32_t)sa.scene<<28)|((uint32_t)sa.player<<30);
    unsigned lit=(unsigned)(sa_update.shape+33)|(sg_tracks[sa.player].locked?128:0);
    if(room!=sa_deck.room || lit!=sa_deck.lit) {
        sa_deck.room=room; sa_deck.lit=lit;
        sa_deck.since=fm1_ms;
    }
    int called=sa_called(),settled=1;
    for(unsigned i=0;i<SG_TONES;i++)
        settled&=sa_deck.body[i].lit!=SA_UNPRINTED && !((sa_deck.body[i].room^room)>>28);
    if(called) {
        if(!sa_deck.up || ((sa_deck.head[0].room^room)>>28)) {
            for(unsigned i=0;i<SG_TONES;i++)sa_deck.head[i]=(sa_print){room,i==choice?lit:0};
            if(!sa_deck.up) {
                sa_deck.ready=0;
                sa_deck.rose=sa_deck.steps=0;
                sa.rise=sa_deck.level;
            }
            sa_deck.up=1;
            sa_deck_print(0,SG_TONES,0,SA_HEAD);
            return 1;
        }
        if(settled)sa_deck.ready=1;
    } else if(!sa_deck.turn || fm1_ms-sa_deck.since<150)return 0;
    /* The lit instrument first. Then whatever the old pick left, and
     * last a change of light alone, one column in a picture. */
    for(unsigned k=0;k<2*SG_TONES;k++) {
        unsigned i=(choice+k)%SG_TONES,want=i==choice?lit:0;
        sa_print *body=sa_deck.body+i,*head=sa_deck.head+i;
        int drawn=body->lit!=SA_UNPRINTED && !((body->room^room)>>28);
        if(drawn && body->lit==want && (k<SG_TONES || (body->room==room && (!called || head->room==room))))continue;
        if(k>=SG_TONES && !sa_deck.turn)return 0;
        if(drawn && body->room==room && body->lit && want && !((body->lit^want)&128)) {
            /* Character moves the mark in the plate and nothing else. */
            body->lit=want;
            sa_deck_print(i,1,SA_RAIL+60,5);
            return 1;
        }
        /* At rest no score is waiting for the strip. */
        if((k>=SG_TONES || !called) && br_playing)sa_deck.turn=0;
        if(called) {
            unsigned row=head->room==room && !head->lit==!want?SA_HEAD:0;
            *head=*body=(sa_print){room,want};
            sa_deck_print(i,1,row,SA_POP-row);
            return 1;
        }
        if(sa_deck.part.room!=room || sa_deck.part.lit!=want || sa_deck.bay!=i || body->lit!=SA_UNPRINTED) {
            sa_deck.part=(sa_print){room,want};
            sa_deck.bay=i;
            sa_deck.done=0;
            body->lit=SA_UNPRINTED;
        }
        unsigned row=SA_HEAD+sa_deck.done,h=SA_BODY-sa_deck.done;
        if(h>SA_SLICE)h=SA_SLICE;
        sa_deck.done+=h;
        if(sa_deck.done==SA_BODY)*body=sa_deck.part;
        sa_deck_print(i,1,row,h);
        return 1;
    }
    return 0;
}
/* Milliseconds from the turn to the raised shelf and the steps of the
 * last slide. */
static unsigned sg_shelf_timing(void)
{
    return (unsigned)sa_deck.rose<<8|(unsigned)sa_deck.steps<<24;
}
