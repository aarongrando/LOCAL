/* SPDX-License-Identifier: GPL-3.0-only */
#include "signe_form_weights.h"
enum { SG_FULL, SG_RHYTHM, SG_VOICES, SG_LIFT };

/* Four bars per state. The clock rides on the two forecasts, separately
 * from the player's pass count. A replan with the same evidence makes
 * the same choice. Never advance the song just because a key arrived. */
static void sg_section(sg_bar *b,const sg_bar *prev,unsigned strikes,unsigned held,
                       unsigned colour)
{
    unsigned t=prev->clock;
    if(sg_opening(prev->feel)) return;
    if(!b->drift) {
        /* Hold the written arrangement. In UNDERCITY its unit of
         * repetition is the four chords, even with no replies. */
        if(b->scene==SG_TRAIN && prev->feel!=SG_SUPPORT)
            b->detail.form=(prev->detail.form+1)&3;
        return;
    }
    /* The quiet support bar started the lift. If Drift has come
     * back up, keep the next chord on the same four-bar clock. */
    if(!t) t=b->scene==SG_TRAIN?1+(prev->detail.form&3):1;
    unsigned from=prev->detail.form>>2, next=t<4?SG_LIFT:from;
    b->clock=t==255?128:t+1;
    b->away=prev->away;
    if(!(t&3)) {
        const uint8_t *row=sg_transitions[b->scene][from];
        unsigned prefer=held>=48?SG_VOICES:
            strikes>=4?SG_RHYTHM:SG_FULL;
        unsigned total=0, w[4];
        for(unsigned i=0;i<4;i++) {
            /* After the first statement leave some room. Later the
             * full band can stay for eight bars. Land each build. */
            w[i]=row[i]*(i==prefer?3:1);
            if(i==from && (t==8 || prev->away)) w[i]=0;
            total+=w[i];
        }
        unsigned draw=sg_roll(sg_seed(b->scene)+t*29+colour)%total;
        for(next=0;draw>=w[next];next++) draw-=w[next];
        if(prev->away==2) next=row[SG_LIFT]?SG_LIFT:SG_FULL;
        b->away=next==SG_FULL?(from==SG_FULL?3:0):from==SG_FULL?1:prev->away+1;
    }
    b->detail.form=(next<<2)|(t&3);
}

/* Work on written attacks only. The hand and the actual answer are
 * printed afterwards. Leave the patch, mixer, tempo and swing alone.
 * Even four consecutive lift bars are different orchestrations. */
static SG_SCORE_CALL void sg_arrange(const sg_bar *b,unsigned start,unsigned parts)
{
    unsigned section=b->detail.form>>2, phase=b->detail.form&3;
    /* The same section comes back in a different orchestration. The
     * choice travels in the recipe, so REC gives back the same one. */
    unsigned other=b->twist[1]^(b->twist[1]>>2);
    if(!section && b->scene!=SG_SURF && b->scene!=SG_WOODS) return;
    for(unsigned i=0;i<16;i++) {
        unsigned at=start+i,keep=7;
        unsigned drums=br_part[3].step[at];
        if(section==SG_RHYTHM) {
            /* Drop to half time for two bars, then let the moving
             * bass lead the kit back in. Each drummer leaves a
             * different pocket. Keep the player's bass out of it. */
            static const uint16_t foot[]={0x0401,0x0881,0x0001,0x0040};
            static const uint16_t hat[]={0x4444,0x4024,0x0200,0x4444};
            keep=1;
            if(phase<2) {
                if(i && (!phase || i<8)) keep=0;
                if(!i && (parts&1) && br_part[0].step[at])
                    br_seq_synth_length[0][at]=phase?72:106;
                if(parts&8) {
                    /* Borrow another drummer's pocket. */
                    drums=b->weight && (foot[(b->scene+other)&3]>>i&1);
                    if(i==8 && b->scene!=SG_WOODS && b->weight>25) drums|=2;
                    if(b->weight>44 && (hat[b->scene]>>i&1)) drums|=4;
                    br_seq_kit_velocity[at][0]=i?86:100;
                    br_seq_kit_velocity[at][1]=68;
                    br_seq_kit_velocity[at][2]=46;
                    br_seq_kit_micro[at][2]=0;
                }
            } else if(phase==2) drums&=3;
            else if(i>=14) keep=drums=0;
        } else if(section==SG_VOICES) {
            /* Leave the chord and the answer hanging in the room.
             * The bass holds its root or drops out for two bars. A few
             * hats mark time, or the whole kit waits for the return. */
            if(i || ((other&2) && phase<2)) keep=6;
            else if((parts&1) && br_part[0].step[at]) br_seq_synth_length[0][at]=106;
            drums&=(other&1) && phase?0:i?(phase>1 && !(i&3)?4:0):phase&1?0:1;
        } else if(section==SG_LIFT) {
            /* Start with the downbeats. Restore the passing bass,
             * then the top of the kit. Breathe before the return. */
            if(phase<2 && (i&7)) keep=0;
            if(phase==2 && (i&3)) keep=1;
            if(phase==3 && i>=14) keep=drums=0;
            else if(phase<3) drums&=phase<2?1:3;
        }
        /* Sustain each place's own time through a change of scene in
         * the song. These are written parts. Live takes and locks still
         * replace them below. No added events in the quiet count. */
        if((section || b->feel>=SG_PULSE || b->twist[0]==SG_SONG) &&
           b->feel!=SG_SUPPORT && !sg_opening(b->feel)) {
            if(b->scene==SG_TRAIN && section!=SG_VOICES) {
                if(!(i&3) && (phase!=3 || i!=12 || section==SG_RHYTHM)) {
                    drums|=1;
                    if(parts&8) br_seq_kit_velocity[at][0]=i?108:118;
                }
                if(b->weight>48 && (i&3)==2 && (phase || section==SG_RHYTHM) &&
                   !(i==14 && phase==3)) {
                    drums|=4;
                    if(parts&8) br_seq_kit_velocity[at][2]=i==6?55:42;
                }
                if(phase>1 && b->weight>25 && (i==4 || i==12)) drums|=2;
                /* A syncopated low piano answer. The middle hit
                 * steps back under the clap. The bass is still free. */
                if(section==SG_RHYTHM) {
                    if(phase<2 && i==8) drums&=~2u;
                    if(b->weight>40 && (i==4 || i==12)) drums|=2;
                    if((parts&2) && ((phase<2 && i==6) || (!(phase&1) && (i==10 || i==14)))) {
                        int base=sg_records[SG_TRAIN].tonic+b->key-6;
                        sg_note(1,at,base+(i==14?19:12),i==10?61:63,i==14?9:18,0);
                        keep|=2;
                    }
                }
                if(phase==3 && i==14 && b->weight>48) {
                    drums|=8;
                    if(parts&8) br_seq_kit_velocity[at][3]=67;
                }
            } else if(b->scene==SG_PORTER && section==SG_RHYTHM && !(i&1)) {
                if((parts&2) && (i<14 || phase!=3)) {
                    int base=sg_records[SG_PORTER].tonic+b->key-6;
                    /* A single damped fifth. Leave the second half
                     * of the beat to the changing bass underneath. */
                    sg_note(1,at,base+31,(i&3)?38:i==12?71:57,(i&3)?7:12,0);
                    keep|=2;
                }
                if(b->weight>47 && !(i&3)) drums|=1;
            } else if(b->scene==SG_SURF && !section && b->weight>53) {
                /* A quiet answer on the fourth kit voice. Shift its
                 * second attack through the cycle, then sit out. */
                static const uint16_t skips[]={0x0808,0x2008,0x0840,0};
                if(skips[phase]&(1u<<i)) {
                    drums|=8;
                    if(parts&8) br_seq_kit_velocity[at][3]=i<8?33:51;
                }
            } else if(b->scene==SG_WOODS) {
                if(b->weight<98 && i==9 && (phase&1)) drums&=~4u;
                /* Let the previous chord decay. On alternate bars a
                 * low single key carries just the bass of the voicing. */
                if((parts&2) && (phase&1) && br_part[1].step[at]) {
                    if(i || section==SG_VOICES) keep&=~2u;
                    else sg_note(1,at,BR_STEP_NOTE(br_part[1].step[at])-12,48,72,0);
                }
            }
        }
        if(parts&8) br_part[3].step[at]=b->weight?drums:0;
        for(unsigned p=0;p<3;p++) if((parts&~keep)&(1u<<p)) {
            br_part[p].step[at]=0;
            br_seq_synth_length[p][at]=0;
        }
    }
}
