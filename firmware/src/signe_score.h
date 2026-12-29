/* SPDX-License-Identifier: GPL-3.0-only */
/* A bar is a recipe. Keep the choices that produced it so a quotation
 * survives a key change or a different take. */
#include "signe_kits.h"

typedef struct {
    const char *name;
    uint8_t kit, tempo, swing, tonic;
    uint8_t changes[8];
    /* Resting low-pass for the three sounds on each melodic shelf.
     * The attack and LFO need room below filter bypass at 63. */
    uint8_t kit_trim, cutoff[3][3], voices;
    /* Relative scale degrees, four-note calls and answers. */
    int8_t melody[4][4];
    uint16_t bass, keys, lead[4], kick, rim, ride;
} sg_record;

enum { SG_PORTER, SG_SURF, SG_WOODS, SG_TRAIN, SG_SCENES };
typedef struct {
    uint8_t count;
    int8_t time[29], pitch[45];
} sg_role;
typedef sg_role sg_model[3];
#include "signe_weights.h"

/* The later calls and changes also decode pre-pattern REC and ARP takes. */
static const sg_record sg_records[SG_SCENES] = {
    /* Short piano shells. A walking pickup resolves by a semitone. */
    {"PORTER ST", 7,122,8,38, {0,3,1,4,2,5,1,4},
     110,{{36,54,38},{46,46,46},{55,55,55}},SG_KIT_PORTER,
     {{4,6,5,2},{1,2,4,3},{4,6,5,2},{3,1,-1,0}},
     0x1511,0x0481,{0x4488,0x0241,0x4488,0x0104},0x0441,0x1010,0x4545},
    /* A pedal point beneath two slow swells. */
    {"DOWNSHORE", 1, 82,4,38, {5,3,0,4,5,1,3,4},
     114,{{39,39,39},{60,60,60},{60,60,60}},SG_KIT_SURF,
     {{4,2,1,0},{0,1,4,2},{4,2,1,0},{6,4,2,1}},
     0x0401,0x0101,{0x0409,0x2100,0x0409,0x0041},0x0201,0x1010,0x4444},
    /* Three over four. Plucked wood and a muted reply take turns. */
    {"HUDSON", 3, 76,5,41, {0,3,5,2,3,0,1,4},
     72,{{47,44,40},{56,54,53},{57,56,55}},SG_KIT_WOODS,
     {{0,2,4,6},{5,4,2,1},{0,2,4,6},{1,4,2,0}},
     0x0249,0x0904,{0x1249,0x0482,0x1249,0x0409},0x0401,0x1010,0x2492},
    /* Preserve the recorded drum and lead masks for UNDERCITY. */
    {"UNDERCITY", 7,168,0,37, {5,5,3,3,1,2,3,4},
     126,{{41,44,42},{58,56,56},{58,58,57}},SG_KIT_TRAIN,
     {{4,2,1,0},{2,1,0,-1},{4,2,1,0},{1,-1,0,2}},
     0x4449,0x4084,{0x0908,0x0040,0x0908,0x0404},0x1111,0x1010,0x4444}
};
/* A twist byte tags the arrangement. Untagged ARP holds and REC loops use the same decoder
 * from bar 0. Keep the disk size and validated field ranges fixed. */
enum { SG_OLD_PATTERN=128, SG_FIRST_BAND=129, SG_PATTERN=130,
       SG_REPLY=1, SG_VOICING=2, SG_ENDING=4, SG_SYNCOPATE=8 };
/* 11ppgggg stores the gate and phase of a REC answer, including rests. Untagged patterns use
 * 128/129. */
/* A reply begun inside the current bar replaces only its own tail. Phase 3 is the tag,
 * leaving 0..2 as phase values. */
/* 10ppgggg with pp=1..3 keeps the full contour of a shared line.
 * Its phase is pp-1. The tag and its three notes survive REC. */
/* A live exchange can change its mind before the first attack.
 * 132..143 keep the same rhythm section and a zero onset offset. */
enum { SG_SONG=131, SG_NOW=132, SG_SHARED=144, SG_EXCHANGE=192, SG_TURN=240 };
/* A bar remembers its score and any line played over it. */
typedef struct { uint8_t scene, bar, weight, drift, key, twist[4]; } sg_recipe;
/* The single played line can have at most one note longer than a bar
 * starting in each bar. Keep its extension with the arrangement in REC. */
/* The first three notes of a lead fit in the original recipe. The
 * other three and the articulation mask go on the performance page. */
enum { SG_PERSONAL=64, SG_LEGACY=128, SG_WALK=SG_LEGACY };
typedef struct { uint8_t note[3], accent; } sg_tail;
typedef struct { uint8_t form, extra; sg_tail tail; uint8_t cast,bass; } sg_detail;
/* Move-to-front order, heard sections and voices, identities at section
 * entrances, repetitions and the last phrase offered by the player.
 * Only the forecast carries this state. REC already has the notes. */
typedef struct { uint8_t order, seen, theme, run, input, pitch, alternate, entry[4]; } sg_course;
static unsigned sg_duration(unsigned gate,unsigned extra)
{
    return gate>=254 && extra ? 255+4*extra : gate;
}
typedef struct {
    union {
        sg_recipe recipe;
        struct { uint8_t scene, bar, weight, drift, key, twist[4]; };
    };
    /* Keep the line with its bar. Empty steps are intentional rests, so
     * neither quotations nor a pressing can fill them with generated notes. */
    uint8_t played, feel, pitch[16], gate[16], phase[16];
    sg_detail detail;
    /* Only the live score needs the index of a generated ending.
     * A pressing already has the pitches, including the final one. */
    uint8_t clock, away, ending;
    uint8_t answered; /* First cell still available for a new call. */
    sg_course course;
    uint16_t fresh; /* Live strikes over a loop, never stored in REC. */
} sg_bar;
/* Store the pickup in the bar so a loop can start anywhere. The drum answers the preceding
 * beat even across a downbeat. Codes 1 and 8..15 identify solo openings and their first
 * pulse. */
enum { SG_DUET=1, SG_TIME=2, SG_CARRY=3, SG_SUPPORT=4, SG_PULSE=8, SG_GROUP=16 };
static int sg_opening(unsigned feel) { return feel==SG_TIME || feel==SG_CARRY; }
/* A take has one player per sixteenth. Keep format 1's lead pitches
 * and rests verbatim. The upper half of the byte holds bass and keys
 * in their playable range (31..85), with zero as a rest in each range.
 * A band step regenerates the exact chord and gate from its recipe. */
enum { SG_BAND_STEP=127 };
static uint8_t sg_performance(unsigned lane,unsigned pitch)
{
    if(lane==2) return pitch;
    return 128+lane*64+(pitch?pitch-24:0);
}
static unsigned sg_performer(unsigned value)
{
    return value<128?2:(value-128)>>6;
}
/* The Porter piano normally voices three notes. A played line has to
 * carry the same presence on its own, on both the attack and the echo.
 * Keep this accent out of the written chords and external MIDI input. */
static unsigned sg_play_velocity(unsigned scene,unsigned lane)
{
    return scene==SG_PORTER && lane==1?108:87;
}
static unsigned sg_roll(unsigned x)
{
    x=(x^(x>>16))*0x7feb352du;
    x=(x^(x>>15))*0x846ca68bu;
    return x^(x>>16);
}
static unsigned sg_seed(unsigned scene)
{
    static const uint16_t opening[]={6915,7280,7645,8375};
    return sg_roll(opening[scene]);
}
/* Adjacent Gray codes differ by exactly one choice. Each SEQ press
 * keeps the other three decisions intact, including across wraparound. */
static void sg_pattern(sg_recipe *b,unsigned variant)
{
    b->bar=0;
    b->twist[0]=SG_PATTERN;
    b->twist[1]=variant^(variant>>1);
    b->twist[2]=b->twist[3]=0;
}
static int sg_is_pattern(sg_recipe b)
{
    return b.twist[0]>=SG_OLD_PATTERN;
}
static int sg_shared(const sg_recipe *b)
{
    return b->twist[0]>=SG_NOW && b->twist[0]<SG_EXCHANGE;
}
/* A quotation of another theme can also use the three-note voice.
 * Only a return of the chosen favourite consumes its own invitation. */
static int sg_taught(const sg_bar *b)
{
    return sg_shared(&b->recipe) && !(b->detail.tail.accent&SG_PERSONAL);
}
static unsigned sg_chord_at(const sg_bar *b,unsigned step)
{
    static const uint8_t roots[]={5,3,0,4};
    if(b->scene==SG_TRAIN && !(b->detail.tail.accent&SG_LEGACY))
        return roots[b->detail.form&3];
    return b->scene==SG_PORTER && step>=8?3:sg_records[b->scene].changes[0];
}
static unsigned sg_harmony(sg_recipe b)
{
    const sg_record *r=&sg_records[b.scene];
    if(sg_is_pattern(b)) return r->changes[0];
    unsigned a=b.bar&7u;
    if (b.bar==31) return r->changes[0];
    if (b.bar==30) return 4;
    if (b.bar>=16 && b.bar<20) return r->changes[(a+4u)%8u];
    if (b.bar>=8 && b.bar<24 && a && a!=7 && (sg_seed(b.scene)>>(a*3)&7u)==0) return (r->changes[a]+2u)%6u;
    return r->changes[a];
}
static int sg_pitch(int degree)
{
    static const int scale[]={0,2,4,5,7,9,11};
    return (degree/7)*12+scale[degree%7];
}
/* Evenly distribute hits over sixteen steps, then rotate the result. The
 * downbeats and backbeats stay in the written part. Only the interlocking
 * decoration moves, usually once per pair of bars. */
static uint16_t sg_euclid(unsigned hits,unsigned turn)
{
    unsigned bits=0;
    for(unsigned i=0;i<16;i++) if(((hits*i)&15)<hits) bits|=1u<<((i+turn)&15);
    return (uint16_t)bits;
}
static void sg_note(unsigned p,unsigned at,int pitch,int v,unsigned length,unsigned chord)
{
    br_seq_synth_length[p][at]=length;
    br_part[p].step[at]=BR_NOTE_STEP(pitch,v)|chord;
}
/* Keep the bar writers separate on the FM-1. Folding all five into
 * sg_write costs more flash than calling them when a bar is prepared. */
#if defined(FM1_DEVICE) && defined(__clang__)
#define SG_SCORE_CALL __attribute__((noinline))
#else
#define SG_SCORE_CALL
#endif
#include "signe_nine.h"
#include "signe_bass.h"
/* PORTER ST. A Dmaj9 piano vamp opens out to Gmaj7. The new part
 * stays on a pedal. Only an earlier pressing can call the walking line.
 * Each row is one attack, relative to the player's tonic. */
static SG_SCORE_CALL void sg_porter_play(unsigned start,unsigned parts,int base,unsigned edits,const sg_detail *detail)
{
    unsigned walk=detail->tail.accent&SG_WALK;
    static const uint8_t walking[][4]={
        {0,0,99,48},{3,7,90,24},{6,12,81,16},{8,5,99,40},{11,9,80,20},{14,7,90,24}
    };
    static const uint8_t pedal[][4]={
        {0,0,96,76},{6,0,71,19},{8,0,94,52},{13,0,79,26}
    };
    static const uint8_t piano[][5]={
        {16,72,35,7,10},{28,63,24,0,0},{16,70,29,7,10},{28,62,24,0,0},
        {17,74,35,4,11},{28,61,18,0,0},{17,76,27,4,9},{24,61,16,0,0}
    };
    if((parts&1) && !detail->bass) for(unsigned i=0;i<(walk?6:4);i++) {
        const uint8_t *n=walk?walking[i]:pedal[i];
        /* Once per full statement let the third beat fall to low G.
         * The fourth bar answers on D. Never insert a passing tone. */
        int down=!walk && detail->form==2 && i==2;
        sg_note(0,start+n[0],base+n[1]-(down?7:0),n[2],n[3],0);
    }
    if(parts&2) for(unsigned i=0;i<8;i++) {
        const uint8_t *n=piano[i];
        int invert=!i && (edits&SG_VOICING);
        unsigned chord=invert?5|(9<<5):n[3]|(n[4]<<5);
        int note=invert?11:n[0];
        sg_note(1,start+2*i,base+note,n[1]-(i&1?7:5),n[2],chord);
    }
}
/* Try one neighbouring rest in the keys or lead. Never move a beat,
 * cross a beat line or crowd the next note. Only the word and gate
 * vary between generated steps. Start from the score on every pass. */
static void sg_reshape(unsigned p,unsigned start,unsigned shape)
{
    for(unsigned j=0;j<8;j++) {
        unsigned pair=(shape-1+j)&7u;
        unsigned a=start+4*(pair>>1)+1+(pair&1), b=a+1;
        unsigned src=br_part[p].step[a]?a:b, dst=src==a?b:a;
        if(!br_part[p].step[src] || br_part[p].step[dst]) continue;
        if((dst==a && br_part[p].step[a-1]) ||
           (dst==b && (b==start+15 || br_part[p].step[b+1]))) continue;
        br_part[p].step[dst]=br_part[p].step[src];
        br_seq_synth_length[p][dst]=br_seq_synth_length[p][src];
        br_part[p].step[src]=0;
        br_seq_synth_length[p][src]=0;
        return;
    }
}
/* A song line has up to six ascending step/degree pairs. A zero
 * degree ends it. Render from the printed pitches, never the current
 * bank. A long accent and a pickup need different note lengths. */
static unsigned sg_syllable(const sg_bar *b,unsigned i)
{
    if(!i) return (b->twist[1]&240)|(b->bar&15);
    if(i<3) return b->twist[i+1];
    return i<6?b->detail.tail.note[i-3]:0;
}
static int sg_woods_shade(unsigned n) { return (n&15)*2/3; }
static SG_SCORE_CALL void sg_print_lead(const sg_bar *b,unsigned start)
{
    for(unsigned i=start;i<start+16;i++) {
        br_part[2].step[i]=0;
        br_seq_synth_length[2][i]=0;
        sg_step_phase[2][i]=0;
    }
    int base=sg_records[b->scene].tonic+b->key-6;
    for(unsigned i=0;i<6;i++) {
        unsigned n=sg_syllable(b,i), next=sg_syllable(b,i+1);
        if(!(n&15)) break;
        unsigned t=n>>4,at=start+t;
        int gap=(next&15?next>>4:16)-t;
        int stress=b->detail.tail.accent>>i&1;
        static const uint8_t ceiling[]={80,85,144,27,48}, level[]={66,83,82,82,76};
        unsigned voice=b->scene+(b->scene==SG_TRAIN && !(b->detail.tail.accent&SG_LEGACY));
        /* The two-note UNDERCITY answer accents only the first syllable. Preserve the
         * written articulation for quotes and recorded lines. */
        int hold=voice==4 && b->detail.tail.accent==1 && b->twist[2];
        int length=br_clip(gap*16-(stress?3:8),7,hold?104:ceiling[voice]);
        int strength=level[voice]+(stress?5:-8);
        if(b->detail.tail.accent&SG_PERSONAL) {
            /* Keep the pickup recognisable. Vary the space after the
             * strike, leaving the generated pitch and clock intact. */
            if(!(b->detail.tail.accent&1)) {
                if(stress) strength+=5;
                else length=br_clip(gap*10,7,length);
            }
            if(b->scene==SG_TRAIN && !stress) length=br_clip(length,7,voice==SG_TRAIN?13:26);
            if(b->scene==SG_PORTER && (next&15)) length=br_clip(length,7,stress?38:17);
            if(b->scene==SG_WOODS) strength-=(stress?11:7)+sg_woods_shade(n);
            if(i && !(next&15) && (b->detail.form&1)) strength-=6;
        }
        if(b->feel==SG_SUPPORT || b->detail.form>>2==1) strength-=8;
        sg_note(2,at,base+sg_pitch(10+(n&15)),strength,length,0);
    }
}
/* Ordinary patterns use bar zero. A melodic answer replaces just one
 * accompaniment lane. Apply the hand last, including any mid-bar takeover. */
static void sg_print_answer(const sg_bar *take,unsigned start,unsigned parts)
{
    unsigned accent=take->detail.tail.accent;
    unsigned keys=take->bar>>4, lane=keys?1:2;
    if(!(parts&(1u<<lane))) return;
    unsigned from=take->twist[0]>=SG_TURN?take->twist[1]>>4:0;
    for(unsigned i=start+from;i<start+16;i++) {
        br_part[lane].step[i]=0;
        br_seq_synth_length[lane][i]=0;
        sg_step_phase[lane][i]=0;
    }
    static const uint8_t gate[2][SG_SCENES]={{46,86,39,27},{45,98,32,33}};
    int base=sg_records[take->scene].tonic+take->key-6;
    for(unsigned i=0;i<3;i++) {
        unsigned code=i?take->twist[1+i]&15:take->bar&15;
        if(!code) continue;
        int d=(keys?2:11)+code-1;
        unsigned at=start+(take->twist[1+i]>>4);
        unsigned chord=0;
        if(keys && take->scene!=SG_WOODS) {
            /* Place the third above the seventh or vice versa. */
            unsigned root=sg_chord_at(take,take->twist[0]>=SG_NOW?at&15:0);
            int interval=(d+7-(int)root)%7;
            int offset=interval==6?3:4;
            chord=sg_pitch(d+offset)-sg_pitch(d);
        }
        int length=gate[keys][take->scene],strength=(keys?72:79)-3*i;
        if(take->twist[0]>=SG_NOW) {
            length=8+6*(take->twist[0]<SG_SHARED?take->twist[0]-SG_NOW:take->twist[0]&15);
            sg_step_phase[lane][at]=take->twist[0]>=SG_TURN || take->twist[0]<SG_SHARED?0:
                ((take->twist[0]>>4)&3)-sg_shared(&take->recipe);
            strength+=6;
            if(keys && take->scene==SG_PORTER) {
                /* Play the upper voice on its own between the dyads. */
                if(!sg_shared(&take->recipe) && i==1 && (take->twist[3]&15)) { d+=chord<6?3:4; chord=0; }
                strength+=6;
            }
        }
        if(keys && (accent&SG_PERSONAL)) {
            /* Keep the line clear. A single inner note carries the
             * direction and the stressed key gets a little more weight. */
            if(i!=2) chord=0;
            strength+=(accent&(1u<<i))?17:5;
        }
        sg_note(lane,at,base+sg_pitch(d),strength,length,chord);
    }
}
/* The offbeat following the last accent cues the rhythm section. Keep
 * the written kick and the existing bass attacks. Move one passing note
 * within the chord, and let the keys turn over their first voicing. */
static void sg_rhythm(const sg_bar *take,unsigned start,unsigned parts)
{
    unsigned feel=take->feel;
    unsigned cue=2*(feel&7)+1;
    int shared=sg_shared(&take->recipe) && take->twist[0]>=SG_SHARED;
    if(shared) cue=((take->twist[1]>>4)+15)&15;
    if((parts&8) && take->weight>44) {
        unsigned at=start+cue, drum=take->scene==SG_TRAIN || take->scene==SG_PORTER?2:3;
        br_part[3].step[at]|=1u<<drum;
        br_seq_kit_velocity[at][drum]=take->scene==SG_WOODS?32:48+take->weight/5;
    }
    if(!(parts&1)) return;
    if(shared) {
        /* The bass picks up the middle syllable. Move a passing
         * note onto it, leaving both downbeats where they were. */
        unsigned t=take->twist[2]>>4;
        if(!(t&7)) return;
        unsigned at=start+t;
        for(int i=-1;i<=1;i+=2) if(((t+i)&7) && br_part[0].step[at+i]) {
            br_part[0].step[at+i]=0;
            br_seq_synth_length[0][at+i]=0;
            break;
        }
        int root=take->scene==SG_PORTER && t>=8?3:sg_harmony(take->recipe);
        int rise=feel&8;
        int note=sg_records[take->scene].tonic+take->key-6+sg_pitch(root+(rise?4:2));
        sg_note(0,at,note>52?note-12:note,85,22,0);
        return;
    }
    for(unsigned i=0;i<16;i++) {
        unsigned t=(cue+i)&15, at=start+t;
        if(!(t&7) || !br_part[0].step[at]) continue;
        unsigned root=take->scene==SG_PORTER && t>=8?3:sg_harmony(take->recipe);
        int note=sg_records[take->scene].tonic+take->key-6+sg_pitch(root+((feel&8)?4:2));
        sg_note(0,at,note>52?note-12:note,88,(feel&8)?27:41,0);
        break;
    }
}
static int sg_played_beat(const sg_bar *b,unsigned start)
{
    if(b->played) for(unsigned i=start;i<start+4;i++) {
        unsigned n=b->pitch[i];
        if(n!=SG_BAND_STEP && (n<128?n:n&63)) return 1;
    }
    return 0;
}
/* The kit owns the count. No tick sample, extra clock or level changes.
 * A light closed hat marks the quarters. One soft kick acknowledges a
 * played beat, whether it contained one touch, a chord or a fast run. */
static void sg_count_beat(unsigned scene,unsigned at,unsigned kick)
{
    static const uint8_t hat[]={46,55,74,44},low[]={24,36,48,23};
    br_seq_kit_velocity[at][2]=hat[scene]+(!(at&15)?13:0);
    br_seq_kit_velocity[at][0]=low[scene];
    br_part[3].step[at]=4u|kick;
}
#include "signe_form.h"
#include "signe_break.h"
#undef SG_SCORE_CALL
/* Print into a silent quarter of the 64-step pattern. No PRNG in audio,
 * allocation, project storage or MIDI timing changes. */
static void sg_parts(sg_recipe b,const sg_bar *take,unsigned block,unsigned parts)
{
    int pattern=sg_is_pattern(b),train=0;
    if(parts&8) sg_count_bar[block]=sg_opening(take->feel) || take->feel==SG_SUPPORT;
    if(take->feel==SG_DUET || sg_opening(take->feel)) {
        /* There is no score underneath the first notes. Clear the
         * previous use of this buffer, including any timed attacks. */
        for(unsigned p=0;p<4;p++) if(parts&(1u<<p)) {
            unsigned at=block*16;
            memset((void *)&br_part[p].step[at],0,16*sizeof br_part[p].step[0]);
            if(p<3) {
                memset((void *)&br_seq_synth_length[p][at],0,16*sizeof br_seq_synth_length[p][0]);
                memset((void *)&br_seq_synth_micro[p][at],0,16);
                memset((void *)&sg_step_phase[p][at],0,16);
            } else {
                memset((void *)&br_seq_kit_micro[at],0,16*sizeof br_seq_kit_micro[0]);
                memset((void *)&br_seq_kit_velocity[at],0,16*sizeof br_seq_kit_velocity[0]);
            }
        }
        if((parts&8) && take->feel!=SG_DUET)
            for(unsigned i=0;i<16;i+=4)
                sg_count_beat(b.scene,block*16+i,
                              i?sg_played_beat(take,i-4):take->feel==SG_CARRY);
        goto voices;
    }
    const sg_record *r=&sg_records[b.scene];
    int current=pattern && b.twist[0]!=SG_OLD_PATTERN;
    int porter=current && b.scene==SG_PORTER && b.twist[0]!=SG_FIRST_BAND;
    unsigned edits=pattern?b.twist[1]:0;
    if(take->feel>=SG_GROUP && (take->feel&8)) edits^=SG_VOICING;
    if(b.scene==SG_TRAIN && b.twist[0]>=SG_PATTERN && !(take->detail.tail.accent&SG_LEGACY) &&
       take->feel!=SG_SUPPORT) {
        train=1;
        sg_break(take,block*16,parts,r->tonic+b.key-6,edits);
        if(take->feel>=SG_PULSE && !(take->detail.form>>2))
            sg_rhythm(take,block*16,parts&8);
        goto voices;
    }
    if(pattern) b.bar=0;
    unsigned seed=sg_seed(b.scene), ch=sg_harmony(b);
    int base=r->tonic+b.key-6, root=base+sg_pitch(ch);
    int third=sg_pitch(ch+2)-sg_pitch(ch), seventh=sg_pitch(ch+6)-sg_pitch(ch);
    int hush=(b.bar>=16 && b.bar<20) || b.bar>=28;
    unsigned line=b.bar&3, lead=r->lead[line], bass=r->bass, piano=r->keys, j=0;
    unsigned answer=sg_roll(seed+11u*(b.bar>>1)), cell=(answer>>20)&15;
    unsigned extra=sg_euclid(2+(!pattern && b.drift>63),cell);
    /* Keep the written groove at 72. Thin subdivisions below
     * that point and introduce extra kit strokes above it. */
    unsigned density=b.weight<=72?b.weight*64/72:64+(b.weight-72)*63/55;
    int feel=32+density/2;
    unsigned fill=sg_euclid(3,cell+1);
    int solo=b.bar>=8 && b.bar<16;
    if(pattern) {
        /* Bring the rhythm section in on step one. On the stoop
         * leave space before the pickup back to the same root. */
        if(b.scene==SG_PORTER) bass&=~0x0400u;
        if(b.scene==SG_WOODS) lead=0x1248;
    } else {
        if(b.scene==SG_WOODS) lead=(lead<<(b.bar%3))&65535u;
        if(!hush) {
            if(b.scene==SG_PORTER) {
                /* Keep the first chord long, then start answering off the beat. */
                piano=line==1?0x2108:line==3?0x0081:piano;
                if(line!=2) bass&=~0x0400u;
            }
            if(b.scene==SG_WOODS && line%2) piano=0x0241;
            if(b.scene==SG_TRAIN && line%2) { bass=0x4484; piano=0x0420; }
            if(solo) {
                /* Leave the first two notes recognizable. Late entrances follow
                 * the rotation of the reply, with a rest before each new call. */
                if(line&1) lead|=extra&0x3c00;
            }
            if(line==3) { bass&=0x0fff; lead&=0x0fff; }
            if(b.scene==SG_TRAIN && b.bar%8==7) piano&=0xff;
        }
        if(b.bar==31) bass=piano=lead=1;
        /* Short solos, breathing room on the return and a pickup into the
         * last eight. Recalls reproduce the ornaments as well as the tune. */
        if(!hush && b.bar>=4 && b.bar!=24) {
            if((b.bar&7)==6) lead&=0x00ff;
            if((b.bar&7)==7) { lead=0; piano|=0x4000; }
            if(b.bar==23) lead=0x4800;
            if(b.scene==SG_TRAIN && (b.bar&7)==7) piano=0x0004;
            if(b.scene==SG_SURF && (b.bar&3)==1) piano=1;
        }
    }
    /* Recorded loops and the trainer share the masks for a moving piano part, broken pedal,
     * distant pulse and vocal cut. */
    if(current) {
        if(porter) { piano=bass=0; lead=0x0488; }
        else if(b.scene==SG_PORTER) { piano=0x4545; bass=0x1151; }
        if(b.scene==SG_SURF) bass=0x0481;
        if(b.scene==SG_WOODS) { bass=0x0201; piano=0x0804; }
        if(b.scene==SG_TRAIN) {
            lead=0x4948;
            if(take->detail.bass) bass=0;
        }
    }
    unsigned previous=0;
    for (unsigned s=0;s<16;s++) {
        unsigned at=block*16+s, mask=1u<<s, roll=sg_roll(seed+97u*b.bar+s);
        int human=(int)(roll%13)-6;
        int low=current?sg_accents[b.scene][0][s&3]:0;
        int mid=current?sg_accents[b.scene][1][s&3]:0;
        int high=current?sg_accents[b.scene][2][s&3]:0;
        int space=density<64 && (roll>>9)%64>=density;
        for(unsigned p=0;p<3;p++) if(parts&(1u<<p)) {
            br_part[p].step[at]=0;
            br_seq_synth_length[p][at]=0;
            br_seq_synth_micro[p][at]=0;
            sg_step_phase[p][at]=0;
        }
        if ((parts&1) && (bass&mask) && (!hush || !s)) {
            int note=root;
            if(pattern && s==12 && b.scene==SG_PORTER) note=root-1;
            else if (s==12 && !b.scene) {
                sg_recipe next=b;
                next.bar++;
                note=base+sg_pitch(sg_harmony(next))+(roll&1?1:-1);
            } else if (s) {
                if(b.scene==SG_TRAIN) note+=s==14 && line==3?7:s==6?12:0;
                else if(b.scene==SG_SURF) note+=7;
                else note+=(s==8?7:(int)(roll%3==0?12:third));
            }
            if(note>49 && b.scene!=SG_WOODS) note-=12;
            sg_note(0,at,note,94+human+low-(s>=10?6:0),b.bar==31?202:
                    b.scene==SG_TRAIN?25:b.scene==SG_SURF?91:s==10?19:50,0);
        }
        if ((parts&2) && (piano&mask) && (!hush || s<4)) {
            /* 3, 7, 9 with a bass root, octave folding keeps the shells close. */
            int lo=root+12+third-(ch>=4?12:0);
            unsigned offsets=(seventh-third)|((14-third)<<5);
            if (b.scene==SG_WOODS) {
                if(!hush && s!=2) { lo+=s%3==1?7:0; offsets=0; }
                else offsets=seventh-third;
            }
            if((edits&SG_VOICING) && !(piano&(mask-1))) {
                /* Keep the top voice near the melody. Drop the seventh
                 * below the third, preserving Hemlock's two-note shell. */
                lo+=seventh-third-12;
                offsets=12+third-seventh;
                if(b.scene!=SG_WOODS) offsets|=(19-seventh)<<5;
            } else if(b.scene==SG_PORTER && (line==1 || line==3)) {
                /* Invert the shell to keep its third on top and land
                 * within a step of the preceding ninth. */
                lo+=seventh-third-12;
                offsets=(14-seventh)|((12+third-seventh)<<5);
            }
            if (b.bar==31) {
                /* Chords are packed low to high without gaps, including
                 * the final fifth above a dyad or a single wooden note. */
                unsigned shift=!offsets?0:offsets<32?5:10;
                /* The last voicing has a fifth above its upper colour. */
                offsets|=(19-third)<<shift;
            }
            if(current && b.scene==SG_PORTER && (s&3)) {
                /* One bright top note between the chord strokes. */
                lo+=14-third;
                offsets=0;
            }
            sg_note(1,at,lo,74+human+mid-(s%4?6:0),hush?198:b.scene==SG_SURF?114:
                    current && b.scene==SG_PORTER?22:b.scene==SG_TRAIN?37:b.scene==SG_PORTER && !s?71:32,offsets);
        }
        if ((parts&4) && (lead&mask) && (!hush || s<9)) {
            int n=r->melody[line][j++&3u];
            if(current && b.scene==SG_TRAIN) {
                static const int8_t hook[]={0,0,2,-1,0};
                n=hook[j-1];
            }
            if(solo && (answer&1u)) n=4-n;
            if(pattern) {
                /* Two independent answers around a fixed opening. Drift
                 * opens the intervals without changing hits or clock. */
                static const int8_t reply[]={-1,2,-1,1}, ending[]={2,-1,-2,2};
                int dir=j==2?reply[b.scene]:ending[b.scene];
                if(j==2 && (edits&SG_REPLY)) n+=dir;
                if(!(lead>>(s+1)) && (edits&SG_ENDING)) n+=dir;
                if(!porter && j==2 && b.drift<20) n-=dir>0?1:-1;
                if(j>1 && b.drift>(j==2?49u:j==3?76u:94u))
                    n+=dir>0?1:-1;
                if(j==3 && b.drift>111) n+=dir>0?1:-1;
            } else if((j>1 || solo) && (roll>>16)%128u<b.drift) {
                int direction=roll&128?1:-1;
                n+=direction*(b.drift>96?2:1);
            }
            int degree=(int)ch+n+7;
            if (b.bar==31) degree=ch+7;
            int pitch=base+12+sg_pitch(degree);
            /* Fold large leaps towards the preceding line. */
            if(!pattern && previous && pitch>(int)previous+8) pitch-=12;
            if(!pattern && previous && pitch<(int)previous-8) pitch+=12;
            previous=pitch;
            unsigned gate=b.bar==31?204:27+roll%19;
            if(pattern) {
                static const uint8_t length[]={46,86,39,27};
                gate=length[b.scene]+roll%9;
            }
            if(current && b.scene==SG_TRAIN) gate=(j==1 || j==4)?19:11;
            if(current && b.scene==SG_WOODS) gate+=30;
            int velocity=79+human+mid-(j-1)*3;
            if(porter) {
                gate=j==1?48:j==2?28:64;
                velocity=j==1?73:j==2?67:74;
            }
            sg_note(2,at,pitch,velocity,gate,0);
        }
        if(!(parts&8)) continue;
        unsigned drums=0;
        if (!hush && b.weight && (pattern || b.bar>=2 || b.scene==SG_PORTER || b.scene==SG_TRAIN)) {
            if (r->kick&mask) drums|=1;
            if(solo && b.weight>53 && (s==15 || s==9) && (mask&extra)) drums|=2;
            if (b.scene==SG_PORTER && line==1 && s==6) drums=0;
            if (b.scene==SG_TRAIN && s%4==0 && b.weight>62) drums|=4;
            if (b.weight>25 && (r->rim&mask)) drums|=2;
            if (b.weight>44 && (r->ride&mask)) drums|=4;
            if (b.weight>85 && ((s%4==2 && roll%9u==0) || (s==15 && line==3))) drums|=2;
            if(b.weight>58 && line%2 && (mask&extra&0xaaaa)) drums|=8;
            if(b.weight>72 && (mask&extra&0xaaaa)) drums|=4;
            if(density>64 && b.weight>44 && (mask&(extra|fill)) &&
               (roll>>12)%63<density-64u) drums|=(s&1)?8u:4u;
            if(space) drums&=s%4?1u:3u;
            if(b.scene==SG_TRAIN && b.bar%8==7 && s>=12) drums=0;
            if(b.scene==SG_SURF && !(b.bar&1) && s>=10) drums&=~4u;
        }
        if(b.weight>47 && b.bar==19 && (mask&0x5400)) drums|=4;
        if(b.weight>47 && b.bar==19 && s==15) drums|=2;
        /* The hats alone lean into triplets. Division 1 gives eight
         * offset units per sixteenth. With swing 8, +2 and +5 land at
         * 1.3125 and 2.625 steps. Neither kick nor clock is displaced. */
        int triplet=current && b.scene==SG_PORTER && b.weight>=60 &&
                    (b.weight>=106 || (s&4));
        if(current && b.weight) {
            if(b.scene==SG_PORTER) {
                if(b.weight>=48) drums=(drums&~1u)|(!(s&3));
                if(triplet) drums=(drums&~4u)|((s&3)<3?4u:0u);
            }
            if(b.scene==SG_WOODS && b.weight<98) drums&=s==0?1u:s==9?4u:0u;
            if(b.scene==SG_SURF && b.weight>=65 && (s==7 || s==13)) drums|=8;
        }
        for(unsigned l=0;l<4;l++) {
            int strength=l==0?111:l==1?75:l==2?53:29;
            if(l==2 && b.scene==SG_TRAIN && s%4==0) strength-=28;
            if(l==0 && s%4) strength-=15;
            if(l==1 && s%4) strength-=29;
            if(l==2 && s%4==2) strength+=8;
            if(l>=2 && s%2) strength-=9;
            if(triplet && l==2 && (s&3)) strength-=10;
            strength+=l==0?low:l==1?mid:high;
            br_seq_kit_micro[at][l]=triplet && l==2?((s&3)==1?2:(s&3)==2?5:0):0;
            br_seq_kit_velocity[at][l]=(drums&(1u<<l))?
                (uint8_t)br_clip(strength+human*feel/64+(s%4?0:7),1,127):100;
        }
        br_part[3].step[at]=drums;
    }
    /* Vary the band first so a hand-played note never moves. */
    if(porter) sg_porter_play(block*16,parts,base,edits,&take->detail);
    if((parts&1) && take->detail.bass) sg_bass_play(take,block*16,base);
    if(pattern) {
        if((parts&4) && (edits&SG_SYNCOPATE)) sg_reshape(2,block*16,5);
    } else for(unsigned p=1;p<=2;p++)
        if((parts&(1u<<p)) && b.twist[p] && b.bar!=31)
            sg_reshape(p,block*16,b.twist[p]);
    if(take->feel>=SG_GROUP) {
        unsigned response=parts;
        if(take->detail.bass || (porter && !(take->detail.tail.accent&SG_WALK))) response&=~1u;
        sg_rhythm(take,block*16,response);
    }
    else if(take->feel>=SG_PULSE || take->feel==SG_SUPPORT) {
        /* Two anchors and a single quiet offbeat after the player's
         * accent. Keep the chosen player's voice and answer free. */
        unsigned cue=2*(take->feel&7)+1;
        for(unsigned i=0;i<16;i++) {
            unsigned at=block*16+i;
            if(i&7) for(unsigned p=0;p<3;p++) if(parts&(1u<<p)) {
                br_part[p].step[at]=0;
                br_seq_synth_length[p][at]=0;
            }
            if(!(parts&8)) continue;
            if(take->feel==SG_SUPPORT) {
                br_part[3].step[at]=0;
                if(!(i&3)) {
                    br_seq_kit_micro[at][2]=0;
                    sg_count_beat(b.scene,at,!(i&7));
                    br_seq_kit_velocity[at][0]=70;
                }
                continue;
            }
            br_part[3].step[at]&=(i&7)?0:1;
            br_seq_kit_velocity[at][0]=85;
            if(i==cue && b.weight>44) {
                br_part[3].step[at]=4;
                br_seq_kit_velocity[at][2]=46;
                br_seq_kit_micro[at][2]=0;
            }
        }
    }
    sg_arrange(take,block*16,parts);
voices:
    /* Vary stick position on the offbeats and let the last accent
     * fall lower. Pitch follows the step through the print buffers. */
    if(parts&8) for(unsigned i=0;i<16;i++) {
        unsigned at=block*16+i;
        int off=(i&3)==2 && (i==6 || i==14 || (take->detail.form&1));
        int surf=b.scene==SG_SURF;
        /* The distant Hudson kick recedes, resolves a fifth lower,
         * then leaves the room to decay before the next downbeat. */
        static const uint8_t floor_pitch[]={60,58,53,58};
        int wood=b.scene==SG_WOODS && !sg_count_bar[block];
        unsigned phase=take->detail.form&3;
        br_seq_kit_pitch[at][0]=wood?floor_pitch[phase]:60;
        if(wood && (phase&1) && (br_part[3].step[at]&1))
            br_seq_kit_velocity[at][0]=br_seq_kit_velocity[at][0]*(phase==1?4:3)/5;
        /* Only the new break puts the snare on beat three.
         * Let that stroke hang back and open up below the hook. */
        /* Raise the snare shell and keep the Porter hat above it.
         * The offbeat changes stick position by a few semitones. */
        int porter=b.scene==SG_PORTER;
        br_seq_kit_pitch[at][1]=train?(i==8?53:58):surf?53:porter?72:60;
        br_seq_kit_pitch[at][2]=porter?(off?80:(i&1)?82:84):off?51:(i&1)?56:60;
        if(surf && (br_part[3].step[at]&2))
            br_seq_kit_velocity[at][1]=br_seq_kit_velocity[at][1]*3/4;
        br_seq_kit_pitch[at][3]=surf?65:porter?81:60;
        if(!take->drift || sg_count_bar[block]) continue;
        unsigned section=take->detail.form>>2;
        /* Climb through the four bars of a lift, from half to full
         * strength. The return is then the loudest point. */
        if(section==SG_LIFT) for(unsigned l=0;l<4;l++)
            br_seq_kit_velocity[at][l]=br_seq_kit_velocity[at][l]*(48+16*phase+i)/112;
        /* End a build, or every full statement, on a rising fill. The
         * melody of the bar picks one of four, so they don't repeat. */
        static const uint8_t fill[]={0xb0,0x55,0xe0,0x3f};
        if(phase==3 && b.weight>44 && (section==SG_LIFT?i>=8 && i<14:!section && !wood && i>=12) &&
           (fill[(edits^take->twist[2]^take->twist[3])&3]>>(i-8)&1)) {
            br_part[3].step[at]|=8;
            br_seq_kit_velocity[at][3]=(wood?18:38)+4*i;
            br_seq_kit_pitch[at][3]=(porter?69:48)+i;
        }
    }
    if(take->twist[0]==SG_SONG) {
        if(parts&4) sg_print_lead(take,block*16);
        /* In the piano vamp the high interjections share the lead's
         * register. Keep only those between phrases. Played keys win. */
        if(b.scene==SG_PORTER && (parts&2)) for(unsigned j=0;j<6;j++) {
            unsigned n=sg_syllable(take,j);
            if(!(n&15)) break;
            unsigned at=block*16+((n>>4)&12)+2;
            br_part[1].step[at]=0;
            br_seq_synth_length[1][at]=0;
        }
    } else if(pattern && take->played && (take->bar || take->twist[0]>=SG_NOW))
        sg_print_answer(take,block*16,parts);
    if(b.scene==SG_TRAIN && take->detail.bass && (parts&2) &&
       take->bar>16 && take->twist[0]>=SG_EXCHANGE && take->twist[0]<SG_TURN &&
       take->feel!=SG_SUPPORT) {
        unsigned hit=take->twist[1]>>4,at=block*16+hit;
        int g=sg_records[SG_TRAIN].tonic+b.key-6;
        if(!(take->detail.tail.accent&SG_LEGACY)) {
            /* Open the first piano answer into the current chord. The
             * player's rhythm chooses its entry. Keep the later replies
             * and let a taught quotation keep every note of its own. */
            int next=(take->twist[2]&15)?take->twist[2]>>4:16;
            int span=br_clip(16*(next-(int)hit)-3,7,
                             (take->detail.form>>2)==SG_RHYTHM?182:126);
            sg_shell(at,take->detail.form&3,g,0,81,span);
        } else if(!(take->twist[2]&15) && !(take->twist[3]&15) &&
                  (take->detail.form>>2)!=SG_RHYTHM) {
            /* Preserve the clipped offbeat response in recorded loops. */
            if(br_seq_synth_length[1][at]>28) br_seq_synth_length[1][at]=28;
            for(unsigned k=0;k<4;k++) {
                unsigned t=2+4*((k+take->detail.form+take->detail.bass)&3);
                if(t+2>=hit && t<=hit+2) continue;
                if(take->gate[t] || take->gate[t-1]>16 || (t>=14 && (take->detail.form&3)==3)) continue;
                sg_note(1,block*16+t,g+19,59,14,5|(9<<5));
                break;
            }
        }
    }
    if(take->detail.cast) sg_nine_answer(take,block,parts);
    if(take->played) for(unsigned i=0;i<16;i++) {
        unsigned value=take->pitch[i],p=sg_performer(value),at=block*16+i;
        if(value==SG_BAND_STEP || !(parts&(1u<<p))) continue;
        unsigned note=value<128?value:value&63u;
        if(note) {
            sg_step_phase[p][at]=take->phase[i];
            sg_note(p,at,value<128?note:note+24,sg_play_velocity(b.scene,p),
                    sg_duration(take->gate[i],take->detail.extra),0);
        }
        else { br_part[p].step[at]=0; br_seq_synth_length[p][at]=0; }
    }
}

static void sg_write(const sg_bar *b,unsigned block)
{
    sg_parts(b->recipe,b,block,15);
}
