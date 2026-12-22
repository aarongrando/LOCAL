/* SPDX-License-Identifier: GPL-3.0-only */
/* A spread stays open for two complete bars, including while the
 * foreground is revising both predictions under the right hand. */
enum { SA_BED, SA_REPLY, SA_HAND, SA_LOCK, SA_REST };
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
 * Take the head, live offsets and arrivals together when painting the
 * timeline. A step from the start of a frame moves every live key back
 * a cell for one frame each time the capture clock advances. */
static struct { uint8_t pitch,fall; } sa_float[3][32];
static void sa_timeline(void)
{
    sa.step=sg.pos&15;
    if(sa.notes!=2) return; /* The count only needs the beat. */
    unsigned pos,elapsed,duration,unit;
    br_engine_record_position(0,&pos,&elapsed,&duration,&unit);
    sa.phase=32*sa.step+(pos==sg.pos && duration?elapsed*32/duration:31);
    unsigned start=((sg.pos&48)-16*sa_side())&63;
    for(unsigned p=0;p<3;p++) for(unsigned i=0;i<32;i++) {
        unsigned w=br_part[p].step[(start+i)&63];
        unsigned note=w&BR_STEP_ON?BR_STEP_NOTE(w):0;
        unsigned was=sa_float[p][i].pitch,age=sa_float[p][i].fall;
        if(note && was!=note) { was=note; age=5; }
        else if(!note && was && was<128) { was|=128; age=5; }
        else if(age && !--age && !note) was=0;
        sa_float[p][i].pitch=was;
        sa_float[p][i].fall=age;
    }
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
typedef struct { int x,y,count; } sa_path;
static void sa_mark(int x,int end,int pitch,int gate,int role,int head,int change,sa_path *link)
{
    int y=230-br_clip(pitch*3/4,0,24);
    if(x>end-4) x=end-4;
    int w=br_clip((gate*7+8)>>4,4,end-x);
    if(role==SA_BED) {
        sa_tile(x,y,w,1,SI_BLUE);
        sa_tile(x,y-1,2,2,SI_LILAC);
        return;
    }
    int playing=x<=head && head<x+w;
    int pinned=role==SA_LOCK || role==SA_REST;
    int body=pinned?SI_RUST:role==SA_HAND?SI_ORANGE:SI_MINT;
    int light=pinned?(role==SA_LOCK?SI_PINK:SI_LILAC):role==SA_HAND?SI_AMBER:SI_JADE;
    if(role==SA_REST) playing=0;
    int face=playing?SI_PAPER:light;
    /* The hand leaves a flat stroke. The other player has a diamond
     * at the front of the note. The clock fills the open shapes. */
    sa_tile(x-1,y-3,w+2,7,SI);
    sa_tile(x,y-2,w,4,body);
    sa_tile(x,y-2,w-1,2,light);
    if(x>head) sa_tile(x+2,y-1,w-3,2,SI);
    if(pinned) {
        sa_tile(x,y-2,3,4,face);
        sa_tile(x+1,y-1,1,2,SI);
        sa_tile(x,y-3,3,1,playing?SI_PAPER:light);
    } else if(role==SA_HAND) {
        sa_tile(x,y-2,3,4,face);
        sa_tile(x,y-2,2,1,SI_PAPER);
        if(change) {
            int b=y+(change>0?-4:3);
            sa_tile(x-1,b,5,1,SI_PINK);
            sa_tile(x,b+(change>0?-1:1),3,1,SI_PINK);
            sa_tile(x+1,b+(change>0?-2:2),1,1,SI_PAPER);
        }
    } else {
        sa_tile(x-1,y-1,5,2,face);
        sa_tile(x,y-2,3,4,face);
        sa_tile(x+1,y-3,1,6,face);
        sa_tile(x+1,y-1,1,2,SI_TEAL);
    }
    if(link) {
        if(link->count && x>link->x+2) sa_join(link->x,link->y,x+1,y,light);
        sa_knot(x+1,y,light,0);
        link->x=x+1; link->y=y;
        link->count=(link->count+1)%3;
    }
    if(playing) {
        sa_glow(x+1,y,10,7,light,116);
        sa_tile(x-1,y-1,5,2,SI_PAPER);
    }
}
/* A sustain crossing the seam is one continuous amber stroke. Its
 * head stays at the real attack. Read the preceding performance bars
 * because their audio buffers may already hold a different forecast. */
static void sa_sustain(int column,int next,int low,int head)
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
            int pitch=note+12*sg_octave(sa.scene,lane)-low;
            int y=230-br_clip(pitch*3/4,0,24);
            int left=(int)sg_duration(b->gate[i],b->detail.extra)+b->phase[i]-16*(16*(int)d-i);
            int x=column?118:0;
            int w=br_clip((left*7+8)>>4,0,112)+7;
            if(!next && sg.hand && sg.finger && sg.held_bars==d) w=head+2-x;
            else if(left<=0) return;
            int lock=(sg.cued || sg_tracks[lane].locked) && !sg.pressing;
            sa_tile(x,y-2,w,4,lock?SI_RUST:SI_ORANGE);
            sa_tile(x,y-2,w,2,lock?SI_PINK:SI_AMBER);
            if(next>0) sa_tile(x+2,y-1,w-3,2,SI);
            else if(!next && head<x+w) sa_tile(head-1,y-2,3,4,SI_PAPER);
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
static uint16_t sa_shade[2][128];
static inline uint16_t sa_dim_pixel(const uint16_t *a,uint16_t pixel)
{
    unsigned v=swap16(pixel);
    return a[v>>11]|a[32+((v>>5)&63)]|a[96+(v&31)];
}
static void sa_prepare_shade(unsigned filter)
{
    static uint8_t last=255;
    if(last!=filter) {
        hd_src_t ink=hd_src(SG_INK);
        DxPixel dye=dx_ink(dx_filter_ink(filter));
        int opacity=dx_filter_depth(filter);
        for(unsigned k=0;k<128;k++) {
            unsigned mask=k<32?0xf800:k<96?0x7e0:31;
            unsigned col=k<32?k<<11:k<96?(k-32)<<5:k-96;
            uint16_t c=dx_blend(swap16(col),dye,opacity);
            for(int j=0;j<2;j++) {
                hd__pp(&c,&ink,j?85:183);
                sa_shade[j][k]=c&swap16(mask);
            }
        }
        last=filter;
    }
}
static void sa_shade_rows(unsigned filter,unsigned first,unsigned end)
{
    sa_prepare_shade(filter);
    for(unsigned y=first;y<end;y++) {
        uint16_t *d=cv_px+y*240;
        for(unsigned half=0;half<2;half++) {
            const uint16_t *a=sa_shade[half];
            for(unsigned i=0;i<120;i++,d++) *d=sa_dim_pixel(a,*d);
        }
    }
}
static void sa_under_notes(unsigned filter)
{
    sa_shade_rows(filter,0,40);
}
enum { SA_SHADED=128 };
static void sa_phrase(unsigned filter)
{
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
    int side=sa_side(),head=7+118*side+br_clip((sa.phase*7)>>5,0,111);
    if(filter!=SA_SHADED)sa_under_notes(filter);
    SA_TILES(0,0,
        119,202,1,33,SI_SLATE, 120,202,1,33,SI,
        119,202,2,3,SI_FOG, 119,234,2,3,SI_BLUE);
    /* A column can last several pictures at a slow tempo. Carry the
     * fractional position across the two neighbouring columns. */
    int fraction=(sa.phase*7&31)*5;
    sa_wash(head,202,1,32,SI_PAPER,166-fraction);
    if(fraction)sa_wash(head+1,202,1,32,SI_PAPER,fraction);
    sa_tile(head-1,201,3,2,SI_PAPER);
    /* Memory lights live on the spine. Draw ties over them so a
     * sustain remains continuous when its figure enters the bank. */
    const sg_theme *bank=sg_saved.bank[sa.scene];
    int pins=sg_tracks[0].locked || sg_tracks[1].locked || sg_tracks[2].locked;
    if(!pins && bank[0].weight && !sg.pressing && !sg.cued && sg.dial.drift) {
        unsigned light=sg_return_light(),next=sg.ready?sa_response(&sg.next):0;
        for(unsigned i=0;i<SG_THEMES;i++) {
            int y=208+7*i;
            sa_tile(117,y-3,7,7,SI);
            if(light==i+1) sa_knot(120,y,SI_JADE,0);
            else if(next==i+1) {
                sa_knot(120,y,SI_JADE,0);
                sa_tile(119,y-1,3,3,SI);
            } else sa_tile(119,y-1,3,3,bank[i].weight?SI_AMBER:SI_SLATE);
        }
    }
    /* Keep the full two octaves of the played line in view. */
    int low=sg_tonic(&sg.dial,0)+(sa.player?6:0);
    if(!sg.restored) low+=12*sg_octave(sa.scene,sa.player);
    uint8_t order[]={sa.player==0?1:0,sa.player==2?1:2,sa.player};
    for(int column=0;column<2;column++) {
        int next=column-side,x=7+118*column;
        unsigned start=((sg.pos&48)+16*next)&63;
        if(start>=br_part[0].length) continue;
        for(int j=0;j<4;j++) {
            int a=x+j*28;
            int hit=!next && j==(sa.step>>2);
            int c=hit?SI_PAPER:next>0?SI_BLUE:SI_FOG;
            sa_tile(a-1,235,4,3,c);
            if(!hit && j) sa_tile(a,236,2,1,SI);
            for(int k=1;k<4;k++) {
                unsigned drums=br_part[3].step[start+4*j+k];
                sa_tile(a+7*k,236,drums?2:1,1,drums?SI_LILAC:SI_SLATE);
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
        unsigned reply=bar->bar&16?1:2;
        sa_path hand={0},answer={0};
        /* Paint accompaniment first so it never cuts across a melody. */
        for(unsigned part=0;part<3;part++) {
            unsigned p=order[part];
            if(part==2) sa_sustain(column,next,low,head);
            if((sa.mask&(1u<<p)) || !br_part[p].sound.level) continue;
            int offset=(sg.restored?0:12*sg_octave(sa.scene,p))-low;
            int lock=!sg.pressing && (sg.cued || sg_tracks[p].locked)?
                (sg_monitor[p] && !next?SA_REST:SA_LOCK):0;
            for(unsigned i=0;i<16;i++) {
                unsigned at=start+i, word=br_part[p].step[at];
                unsigned j=column*16+i;
                int fall=lock?0:sa_float[p][j].fall;
                if(!(word&BR_STEP_ON)) {
                    /* The first half can still be a live take, so read
                     * its heard attacks before consulting the forecast. */
                    unsigned raw=bar->pitch[i];
                    if(next<0 && bar->played && raw!=SG_BAND_STEP &&
                       sg_performer(raw)==p && bar->gate[i])
                        sa_mark(x+7*i+(bar->phase[i]*7+7)/15,x+112,
                                (raw<128?raw:24+(raw&63))+offset,bar->gate[i],
                                lock?lock:SA_HAND,head,0,0);
                    else if(fall) {
                        int y=230-br_clip(((sa_float[p][j].pitch&127)+offset)*3/4,0,24);
                        sa_tile(x+7*i,y-5+fall,fall,1,fall>2?SI_LILAC:SI_SLATE);
                    }
                    continue;
                }
                int rise=offset-(fall+1)/2;
                unsigned phase=sg_step_phase[p][at];
                if(phase&SG_EVENT) {
                    const volatile sg_hit *list=sg_hits[start>>4][p];
                    int traced=!sg.cued && !sg_tracks[p].count;
                    for(unsigned j=phase&31;j<SG_STRIKES && list[j].step==i;j++) {
                        unsigned raw=traced?sg_traces[start>>4][j]:0;
                        int original=sg_tonic(&bar->recipe,p)+sg_pitch(raw>>4);
                        int a=x+7*i+((list[j].phase*7+128)>>8);
                        int before=x+7*i+(raw&7);
                        if(traced && (sg_starts[start>>4]&(1u<<j))) hand.count=0;
                        sa_mark(a,x+112,list[j].note+rise,list[j].gate,lock?lock:SA_HAND,head,
                                traced?list[j].note-original:0,(raw&8) && sg_favourite()->gap[0]?&hand:0);
                        if(traced && next>0 && before!=a) sa_tile(before,232,2,2,SI_ORANGE);
                    }
                } else {
                    int role=SA_BED;
                    if(!sg.restored && bar->played) {
                        if(bar->pitch[i]!=SG_BAND_STEP && sg_performer(bar->pitch[i])==p) role=SA_HAND;
                        else if(p==reply && bar->twist[0]>=SG_SONG &&
                                (bar->twist[0]<SG_TURN || i>=(bar->twist[1]>>4))) role=SA_REPLY;
                    }
                    if(lock) role=lock;
                    else if(p==sa.player && role==SA_BED) role=SA_REPLY;
                    sa_mark(x+i*7+(phase*7+7)/15,x+112,BR_STEP_NOTE(word)+rise,
                            br_seq_synth_length[p][at],role,head,0,
                            role==SA_REPLY && (sg_shared(&bar->recipe) ||
                            (bar->twist[0]==SG_SONG && (bar->detail.tail.accent&SG_PERSONAL)))?&answer:0);
                }
            }
        }
        /* A live player owns the lane. Draw the actual fingers from
         * the raw history instead of inventing a backing note. */
        if(!next && !sg.pressing && sg.tape.on && sg.take.count && !sg_tracks[sg_kept()].cleared &&
           (sg.hand || sg.since<=sa.step)) {
            int last=sg.take.hit[sg.take.count-1].step;
            unsigned p=sg_kept();
            int base=sg_tonic(&sg.now.recipe,p)+12*sg_octave(sa.scene,p)-low;
            for(unsigned i=0;i<sg.take.count;i++) {
                const sg_hit *h=&sg.take.hit[i];
                int step=sa.step-sg.since-last+h->step;
                int held=sg.finger && i+1==sg.take.count;
                if(step<0 || step>15) continue;
                int a=x+step*7+((h->phase*7+128)>>8);
                if(sg_ear.starts&(1u<<i)) hand.count=0;
                sa_mark(a,x+112,base+sg_pitch(h->note),held?(head-a+1)*16/7:h->gate,
                        sg_tracks[p].locked?SA_LOCK:SA_HAND,head,0,
                        sg_ear.links&(1u<<i)?&hand:0);
            }
        }
    }
    if(!sg.pressing) for(unsigned p=0;p<3;p++) if(sg_tracks[p].locked) {
        sa_padlock(117,203+11*p,p==sa.player?SI_PINK:SI_LILAC);
    }
    if(sg_monitor[sa.player] && !sg.pressing) for(int n=0;n<16;n++) if(sg.note[n])
        sa_mark(head-2,240,sg.note[n]+12*sg_octave(sa.scene,sa.player)-low,10,SA_HAND,head,0,0);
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
                int x=121-3*bars+j*6;
                sa_tile(x-1,237,5,3,SI);
                sa_tile(x,238,3,2,j==now?SI_PAPER:j/2==now/2?
                        (t->locked || sg.cued?SI_PINK:SI_AMBER):SI_SLATE);
            }
        }
    }
    sa_tile(head-1,234,3,5,SI_ORANGE);
    sa_tile(head,234,1,4,SI_PAPER);
}
