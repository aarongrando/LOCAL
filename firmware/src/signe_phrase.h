/* SPDX-License-Identifier: GPL-3.0-only */
/* A spread stays open for two complete bars, including while the
 * foreground is revising both predictions under the right hand. */
enum { SA_BAND, SA_HAND, SA_LOCK, SA_REST };
static void sa_padlock(int x,int y,int ink)
{
    sa_tile(x-1,y,9,9,SI);
    sa_tile(x+1,y,5,5,SI_PAPER);
    sa_tile(x+2,y+1,3,4,SI);
    sa_tile(x,y+3,7,5,ink);
    sa_tile(x,y+3,5,1,SI_PAPER);
    sa_tile(x+3,y+5,1,2,SI);
}
static unsigned sa_side(void)
{
    if(sg.pressing
#ifdef SA_RETAINED
       || sg_audition
#endif
    ) return (sg.pos>>4)&1;
    return sg.right;
}
/* The first and last LCD strips can straddle a step or a page turn.
 * Take the head and the live offsets together when painting the
 * timeline. A step from the start of a frame moves every live key back
 * a cell for one frame each time the capture clock advances. */
static void sa_timeline(void)
{
    sa.step=sg.pos&15;
    if(sa.notes!=2) return; /* The count only needs the beat. */
    unsigned pos,elapsed,duration,unit;
    br_engine_record_position(0,&pos,&elapsed,&duration,&unit);
    sa.phase=32*sa.step+(pos==sg.pos && duration?elapsed*32/duration:br_playing?31:0);
}
/* Use the same joined squares and diamonds at both scales. An open
 * set of squares invites a repeat. A filled line stays with the place. */
static void sa_join(int x,int y,int a,int b,int ink)
{
    sa_line(x,y+2,a,b+2,SI);
    sa_line(x,y+1,a,b+1,ink==SI_AMBER?SI_RUST:SI_TEAL);
    sa_line(x,y,a,b,ink);
}
static void sa_knot(int x,int y,int ink,int open)
{
    if(ink==SI_JADE) {
        sa_tile(x-3,y-1,7,3,ink);
        sa_tile(x-2,y-2,5,5,ink);
        sa_tile(x-1,y-3,3,7,ink);
        sa_tile(x,y-1,1,3,SI_TEAL);
    } else {
        sa_tile(x-2,y-2,5,5,ink);
        sa_tile(x-2,y+2,5,1,SI_ORANGE);
        sa_tile(x-2,y-2,3,1,SI_PAPER);
        if(open) sa_tile(x-1,y-1,3,3,SI);
    }
}
static void sa_idea(void)
{
    const sg_idea *a=sg_favourite();
    int ask=!a->gap[0];
    if(ask) a=sg_ear.recent;
    if(!a->gap[0] || sg.pressing || sg.cued || sg.guide || !sg.dial.drift) return;
    unsigned lane=sg.now.bar&16?1:2;
    int sing=!ask && sa.notes==2 && sg_taught(&sg.now) && (sg.now.twist[3]&15) &&
        sa.step>=(sg.now.twist[1]>>4) && !(sa.mask&(1u<<lane)) && br_part[lane].sound.level &&
        (br_part[lane].step[(sg.pos&48)+(sg.now.twist[1]>>4)]&BR_STEP_ON);
    int width=ask?19:32,ink=sing?SI_JADE:SI_AMBER;
    int x[]={137,137+3+(width-6)*a->gap[0]/(a->gap[0]+a->gap[1]),137+width};
    int low=a->note[0],high=low;
    for(int i=1;i<3;i++) {
        if(a->note[i]<low) low=a->note[i];
        if(a->note[i]>high) high=a->note[i];
    }
    int y[3];
    sa_tile(131,6,45,22,SI);
    sa_tile(132,6,43,1,SI_SLATE);
    sa_tile(132,26,43,1,SI_PLUM);
    for(int i=0;i<3;i++) {
        y[i]=16+(high+low-2*a->note[i])*5/(high-low+1);
        if(i) sa_join(x[i-1],y[i-1],x[i],y[i],ask?SI_SLATE:ink);
    }
    for(int i=0;i<3;i++) sa_knot(x[i],y[i],ink,ask);
    if(ask) br_widget_text(161,12,"2X",sa.ink[SI_PAPER]);
}
/* Lead over Keys over Bass. The one being played has a tall row, where
 * its line can rise and fall. The other two are thin and only keep time.
 * The two bars share a narrow spine. */
enum { SA_LEFT=6, SA_PAGE=116, SA_TALL=20, SA_THIN=5 };
static int sa_row(unsigned p)
{
    return 203+(2-(int)p)*SA_THIN+(p<sa.player?SA_TALL-SA_THIN:0);
}
static int sa_height(unsigned p,int note)
{
    if(p!=sa.player) return sa_row(p)+1;
    return sa_row(p)+15-br_clip((note-sg_tonic(&sg.dial,p))*14/26,0,14);
}
/* The roll is painted only on the full 240 by 40 strip. The note
 * ends are clipped in sa_mark and the drum cells lie inside the bars.
 * Keep each shelf poll, without clipping these boxes twice. */
static __attribute__((noinline)) void sa_score_box(int x,int y,int w,int h,int ink)
{
    DX_POLL();
    uint16_t c=swap16(sa.ink[ink]);
    for(int j=0;j<h;j++) {
        uint16_t *d=cv_px+240*(y-200+j)+x;
        for(int i=0;i<w;i++) d[i]=c;
    }
}
/* The elliptical reflection on a sounding note is always 9 by 6
 * in radius, at power 100. Mirror its six rows of coverage. The rim
 * rounds to zero, as do the four corners. */
static __attribute__((noinline)) void sa_note_glow(int x,int y,int ink)
{
    static const uint8_t weight[6][17]={
        { 20, 39, 55, 69, 80, 88, 95, 98,100, 98, 95, 88, 80, 69, 55, 39, 20},
        { 18, 36, 52, 66, 77, 86, 92, 95, 97, 95, 92, 86, 77, 66, 52, 36, 18},
        {  9, 28, 44, 58, 69, 77, 83, 87, 88, 87, 83, 77, 69, 58, 44, 28,  9},
        {  0, 14, 30, 44, 55, 63, 70, 73, 75, 73, 70, 63, 55, 44, 30, 14,  0},
        {  0,  0, 11, 24, 35, 44, 50, 54, 55, 54, 50, 44, 35, 24, 11,  0,  0},
        {  0,  0,  0,  0, 10, 19, 25, 29, 30, 29, 25, 19, 10,  0,  0,  0,  0},
    };
    DX_POLL();
    /* In LCD byte order the six green bits meet across the seam
     * between two copies. Keep red at bit 3 and lift blue to bit 16. */
    unsigned c=swap16(sa.ink[ink]),rb=(c&0xf8)|((c&0x1f00)<<8),g=(c|(c<<16))&0x7e000;
    int left=x<8?8-x:0,end=x>231?248-x:17;
    for(int j=-5;j<=5;j++) {
        const uint8_t *row=weight[j<0?-j:j];
        uint16_t *d=cv_px+240*(y-200+j)+x-8+left;
        for(int i=left;i<end;i++) {
            /* Blend red and blue together. At most 31*256 in either
             * channel before shifting red back into place. The low product
             * (31*8*256) still fits below blue.
             * Below 128 the weight is exactly hd__pp's multiplier. */
            unsigned v=*d,a=row[i];
            unsigned u=(v&0xf8)|((v&0x1f00)<<8),l=(v|(v<<16))&0x7e000;
            unsigned q=(u<<8)+(rb-u)*a,m=(l<<8)+(g-l)*a;
            unsigned green=(m>>8)&0x7e000;
            *d++=((q>>8)&0xf8)|((q>>16)&0x1f00)|green|(green>>16);
        }
    }
}
static void sa_cursor(int x,int alpha)
{
    hd_src_t paper=hd_src(sa.ink[SI_PAPER]);
    for(int j=2;j<34;j++) hd__pp(cv_px+240*j+x,&paper,alpha);
}
/* The instrument tinges the note. Your notes are solid with a lit edge.
 * The clock fills the band's open notes. */
static void sa_mark(int x,int end,unsigned p,int note,int gate,int role,int head)
{
    int y=sa_height(p,note),ink=role==SA_REST?SI_SLATE:SI_ROLL+p,h=p==sa.player?4:3;
    if(x>end-4) x=end-4;
    int w=br_clip((gate*7+8)>>4,4,end-x)-1;
    int on=role!=SA_REST && x<=head && head<=x+w;
    sa_score_box(x-1,y-1,w+2,h+2,SI);
    sa_score_box(x,y,w,h,on?SI_PAPER:ink);
    if(role==SA_BAND) { if(x>head && w>3) sa_score_box(x+2,y+1,w-3,h-2,SI); }
    else if(h>3) sa_wash(x,y,w,1,SI_PAPER,150);
    if(on) sa_note_glow(x+1,y+2,ink);
}
/* A sustain crossing the seam is one continuous amber stroke. Its
 * head stays at the real attack. Read the preceding performance bars
 * because their audio buffers may already hold a different forecast. */
static void sa_sustain(int column,int next,int head)
{
    if(sg.restored) return;
    unsigned count=sg.pressing?sg_current()->count:br_clip(sg.size+next,0,4);
    for(unsigned d=1;d<=count && d<=4;d++) {
        const sg_bar *b;
        sg_bar loop;
        if(sg.pressing) {
            loop=sg_loop(((sg.pos>>4)+next+count-d)%count);
            b=&loop;
        } else b=d==next?&sg.now:&sg.memory[(sg.slot+next+4-d)&3];
        if(!b->played) return;
        for(int i=15;i>=0;i--) {
            unsigned value=b->pitch[i],lane=sg_performer(value);
            if(value==SG_BAND_STEP || !b->gate[i]) continue;
            if((sa.mask&(1u<<lane)) || !br_part[lane].sound.level) return;
            int note=value<128?value:24+(value&63);
            int y=sa_height(lane,note);
            int left=(int)sg_duration(b->gate[i],b->detail.extra)+b->phase[i]-16*(16*(int)d-i);
            int x=SA_LEFT+SA_PAGE*column-4*column;
            int w=br_clip((left*7+8)>>4,0,112)+4*column;
            if(!next && sg.hand && sg.finger && sg.held_bars==d) w=head+2-x;
            else if(left<=0) return;
            sa_tile(x,y,w,lane==sa.player?4:3,SI_ROLL+lane);
            return;
        }
    }
}
/* The spine of the two bars doubles as four memory lights. Show only
 * a voice that's actually in the arrangement. A frozen take owns its
 * notes, never today's identities. */
static unsigned sa_response(const sg_bar *b)
{
    unsigned p=b->bar&16?1:2;
    if(!(b->detail.tail.accent&SG_PERSONAL) || !sg_saved.bank[b->scene][b->course.order&3].weight ||
       sg.pressing || sg.cued ||
       !sg.dial.drift || br_part[p].sound.mute || !br_part[p].sound.level ||
       sg_tracks[p].count || sg_tracks[p].cleared ||
       sg.performing!=SG_PLAYING || !(b->bar&15) || (sg.hand && sg_lane()==p)) return 0;
    return (b->course.order&3)+1;
}
static unsigned sg_return_light(void) { return sa_response(&sg.now); }
/* The ink beneath the two bars is fixed. Resolve the original washes
 * once for each possible value of each RGB565 component. The second
 * wash is rounded after the first one, just like the composited art. */
static uint16_t sa_shade[4][128]
#ifdef FM1_DEVICE
    __attribute__((section(".pool"),aligned(4)))
#endif
    ;
static inline __attribute__((always_inline)) uint16_t sa_dim_pixel(const uint16_t *a,uint16_t pixel)
{
    unsigned v=swap16(pixel);
    return a[v>>11]|a[32+((v>>5)&63)]|a[96+(v&31)];
}
/* Each half of the score has two versions, with and without the
 * player's light. Do the third rounding after both washes. A strip
 * holding the knob names has no player light, even over the score. */
static unsigned sa_score_light(void) { return sa.names?1:2+sa.player; }
static unsigned sa_lit_row(unsigned y)
{
    return !sa.names && y-(unsigned)sa_row(sa.player)<SA_TALL?2:0;
}
static void sa_prepare_shade(unsigned filter)
{
    static unsigned last=~0u;
    unsigned light=sa.ink[SI_ROLL+sa.player];
    unsigned key=(light<<8)|filter;
    if(last!=key) {
        hd_src_t ink=hd_src(SG_INK),lane=hd_src(light);
        DxPixel dye=dx_ink(dx_filter_ink(filter));
        int opacity=dx_filter_depth(filter);
        for(unsigned k=0;k<128;k++) {
            unsigned mask=k<32?0xf800:k<96?0x7e0:31;
            unsigned col=k<32?k<<11:k<96?(k-32)<<5:k-96;
            uint16_t src=swap16(col),c=dx_blend(src,dye,opacity);
            for(int j=0;j<2;j++) {
                hd__pp(&c,&ink,j?85:183);
                sa_shade[j][k]=c&swap16(mask);
                uint16_t lit=c;
                hd__pp(&lit,&lane,18);
                sa_shade[2+j][k]=lit&swap16(mask);
            }
        }
        last=key;
    }
}
static void sa_shade_rows(unsigned filter,unsigned first,unsigned end)
{
    sa_prepare_shade(filter);
    for(unsigned y=first;y<end;y++) {
        uint16_t *d=cv_px+y*240;
        unsigned light=sa_lit_row(y+200);
        for(unsigned half=0;half<2;half++) {
            const uint16_t *a=sa_shade[light+half];
            for(unsigned i=half?121:119;i;i--,d++) *d=sa_dim_pixel(a,*d);
        }
    }
}
static void sa_under_notes(unsigned filter)
{
    sa_shade_rows(filter,0,40);
}
enum { SA_SHADED=128 };
/* Which knob is which, on HOME, SEL and FX. The knob being turned is lit. */
static void sa_print_names(void)
{
    sa_tile(0,206,240,34,SI);
    sa_tile(0,206,240,1,SI_GOLD);
    for(int k=0;k<4;k++) {
        int x=60*k,on=k+1==sa.focus,v=*sg_control(sa.page,k);
        if(!sa.page && !k) v=(br_clip(br_midi_clock_active?(int)br_midi_clock_bpm:v,60,220)-60)*4/5;
        char number[]={'1'+k,0};
        if(on) sa_tile(x+1,207,59,33,SI_PLUM);
        else if(k) sa_tile(x,210,1,26,SI_PLUM);
        sa_text(x+30,210,number,on?SI_AMBER:SI_FOG);
        sa_text(x+30,221,sg_controls[sa.page][k],SI_PAPER);
        sa_tile(x+6,234,48,2,SI_SLATE);
        sa_tile(x+6,234,v*48/127,2,SI_AMBER);
    }
}
static void sa_phrase(unsigned filter)
{
    if(sa.names) {
        if(sa.notes==2 && filter!=SA_SHADED)sa_under_notes(filter);
        sa_print_names();
        return;
    }
    if(sa.notes==1) {
        /* During the count the scenery keeps the whole foreground. */
        for(int j=0;j<4;j++) {
            int a=96+16*j,hit=j==(sa.step>>2);
            sa_tile(a-5,230,11,6,SI);
            sa_tile(a-4,231,9,4,hit?SI_AMBER:SI_SLATE);
            sa_tile(a-3,231,7,1,hit?SI_PAPER:SI_BLUE);
        }
        return;
    }
    int side=sa_side(),head=SA_LEFT+SA_PAGE*side+br_clip((sa.phase*7)>>5,0,111);
    if(filter!=SA_SHADED)sa_under_notes(filter);
    SA_TILES(0,0, 119,203,2,31,SI_SLATE);
    /* A column can last several pictures at a slow tempo. Carry the
     * fractional position across the two neighbouring columns. */
    int fraction=(sa.phase*7&31)*5;
    sa_cursor(head,166-fraction);
    if(fraction)sa_cursor(head+1,fraction);
    sa_score_box(head-1,201,3,2,SI_PAPER);
    /* Memory lights live on the spine. Draw ties over them so a
     * sustain remains continuous when its figure enters the bank. */
    const sg_theme *bank=sg_saved.bank[sa.scene];
    int pins=sg_tracks[0].locked || sg_tracks[1].locked || sg_tracks[2].locked;
    if(!pins && bank[0].weight && !sg.pressing && !sg.cued && sg.dial.drift) {
        unsigned light=sg_return_light();
        for(unsigned i=0;i<SG_THEMES;i++) {
            int y=207+8*i;
            int lit=light==i+1;
            sa_score_box(118,y-1,4,4,lit?SI_LIGHT:SI);
            sa_score_box(119,y,2,2,lit?SI_PAPER:bank[i].weight?SI_FOG:SI_SLATE);
        }
    }
    for(int column=0;column<2;column++) {
        int next=column-side,x=SA_LEFT+SA_PAGE*column;
        unsigned start=((sg.pos&48)+16*next)&63;
        if(start>=br_part[0].length) continue;
        for(int j=0;j<4;j++) {
            int a=x+j*28;
            int hit=!next && j==(sa.step>>2);
            int c=hit?SI_PAPER:br_part[3].step[start+4*j]?SI_ROLL+3:next>0?SI_BLUE:SI_FOG;
            sa_score_box(a-1,235,4,3,c);
            if(!hit && j) sa_score_box(a,236,2,1,SI);
            for(int k=1;k<4;k++) {
                unsigned drums=br_part[3].step[start+4*j+k];
                sa_score_box(a+7*k,drums?235:236,drums?3:1,drums?3:1,drums?SI_ROLL+3:SI_SLATE);
            }
        }
        if(next>0 && !sg.ready && !sg.pressing) continue;
        sg_bar loop;
        const sg_bar *bar=next<0?&sg.memory[(sg.slot+3)&3]:next?&sg.next:&sg.now;
#ifdef SA_RETAINED
        if(sg_audition) bar=&sg.memory[start>>4];
#endif
        if(sg.pressing && !sg.restored && (start>>4)<sg_current()->count) {
            loop=sg_loop(start>>4);
            bar=&loop;
        }
        sa_sustain(column,next,head);
        for(unsigned p=0;p<3;p++) {
            if((sa.mask&(1u<<p)) || !br_part[p].sound.level) continue;
            int lock=!sg.pressing && (sg.cued || sg_tracks[p].locked)?
                (sg_monitor[p] && !next?SA_REST:SA_LOCK):0;
            for(unsigned i=0;i<16;i++) {
                unsigned at=start+i, word=br_part[p].step[at], raw=bar->pitch[i];
                int mine=bar->played && raw!=SG_BAND_STEP && sg_performer(raw)==p;
                int role=lock?lock:mine?SA_HAND:SA_BAND,a=x+7*i;
                if(!(word&BR_STEP_ON)) {
                    /* The first half can still be a live take, so read
                     * its heard attacks before consulting the forecast. */
                    if(next<0 && mine && bar->gate[i])
                        sa_mark(a+(bar->phase[i]*7+7)/15,x+112,p,
                                raw<128?raw:24+(raw&63),bar->gate[i],role,head);
                    continue;
                }
                unsigned phase=sg_step_phase[p][at];
                if(phase&SG_EVENT) {
                    const volatile sg_hit *list=sg_hits[start>>4][p];
                    for(unsigned j=phase&31;j<SG_STRIKES && list[j].step==i;j++)
                        sa_mark(a+((list[j].phase*7+128)>>8),x+112,p,list[j].note,
                                list[j].gate,lock?lock:SA_HAND,head);
                } else
                    sa_mark(a+(phase*7+7)/15,x+112,p,BR_STEP_NOTE(word),
                            br_seq_synth_length[p][at],role,head);
            }
        }
        /* A live player owns the lane. Draw the actual fingers from
         * the raw history instead of inventing a backing note. */
        if(!next && !sg.pressing && sg.tape.on && sg.take.count && !sg_tracks[sg_kept()].cleared &&
           (sg.hand || sg.since<=sa.step)) {
            int last=sg.take.hit[sg.take.count-1].step;
            unsigned p=sg_kept();
            int base=sg_tonic(&sg.now.recipe,p);
            for(unsigned i=0;i<sg.take.count;i++) {
                const sg_hit *h=&sg.take.hit[i];
                int step=sa.step-sg.since-last+h->step;
                int held=sg.finger && i+1==sg.take.count;
                if(step<0 || step>15) continue;
                int a=x+step*7+((h->phase*7+128)>>8);
                sa_mark(a,x+112,p,base+sg_pitch(h->note),held?(head-a+1)*16/7:h->gate,
                        sg_tracks[p].locked?SA_LOCK:SA_HAND,head);
            }
        }
    }
    if(!sg.pressing) for(unsigned p=0;p<3;p++) if(sg_tracks[p].locked) {
        sa_padlock(116,sa_row(p)+(p==sa.player?5:-2),SI_ROLL+p);
    }
    if(sg_monitor[sa.player] && !sg.pressing) for(int n=0;n<16;n++) if(sg.note[n])
        sa_mark(head-2,240,sa.player,sg.note[n],10,SA_HAND,head);
    /* On a long take, show which pair is on the glass. Never move the
     * printed bars to accommodate the counter. Pink follows a lock. */
    if(!sg.pressing && !sg.restored) {
        const sg_track *t=&sg_tracks[sa.player];
        unsigned bars=sg.cued?sg_current()->count:t->count?t->bars:
                      sa.player==sg_kept() && sg.take.count?sg_phrase_bars():0;
        if(bars>2) {
            unsigned now=sg.cued?(sg.cued+bars-2)%bars:t->count?t->bar:
                         sg.tape.round?(sg.cursor+bars-1)%bars:sg_live_bar()%bars;
            for(unsigned j=0;j<bars;j++) {
                int x=120-3*bars+j*6;
                sa_tile(x-1,237,5,3,SI);
                sa_tile(x,238,3,2,j==now?SI_PAPER:j/2==now/2?SI_ROLL+sa.player:SI_SLATE);
            }
        }
    }
    sa_score_box(head-1,234,3,5,SI_FOG);
    sa_score_box(head,234,1,4,SI_PAPER);
    sa_score_box(0,sa_row(sa.player),2,SA_TALL,SI_ROLL+sa.player);
}
