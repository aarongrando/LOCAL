/* SPDX-License-Identifier: GPL-3.0-only */
/* Local composes directly into the live pattern. */
#include "signe_score.h"
#include "signe_tones.h"
enum { SG_HOME, SG_MIX, SG_FX, SG_MIDI, SG_LFO, SG_EDIT, SG_BARS=4 };
enum { SG_STOPPED, SG_PLAYING, SG_COUNTING };
typedef struct { uint8_t degree[16], length[16], age, last, on, round; } sg_line;
/* Relative timestamps keep a pickup attached to its beat. Silence after
 * the last strike does not push the performance out of the history. */
typedef struct {
    uint8_t count, first;
    sg_hit hit[SG_STRIKES];
} sg_phrase;
static struct {
    sg_recipe dial;
    sg_bar now, next, ahead, memory[SG_BARS];
    uint32_t keys, buttons, flashes, taps, motion[7];
    uint16_t black;
    uint8_t hand, touched, finger, onset, stopping, cued, performing;
    sg_line tape;
    sg_phrase take;
    uint16_t since, written;
    uint8_t cursor, changed, replan;
    uint8_t phase[16], held_bars;
    uint32_t strike_clock, step_frames, accents;
    uint32_t pressed[16];
    uint16_t holding;
    uint32_t hold_since;
    /* The part that SEQ is held on, plus 4 once the count is on screen. */
    uint8_t clearing;
    uint8_t editing,undo,returning;
    /* STOP keeps the song. Holding SEQ then clears it. Its notes stay
     * where they are until the next PLAY, so that ARP can bring it back. */
    uint8_t song;
    uint8_t restored, pressing, live, strip, dirty, guide, page, slot, size;
    uint8_t browse, hidden, shelf; /* browse is one more than the highlighted place. */
    uint8_t pos, ready, variant, tempo, partial, right;
    uint8_t mix[4], space[3], reverb, local[SG_SCENES];
    uint8_t note[16];
    uint32_t names; /* When the names of the knobs leave SEL or FX. */
    uint32_t until, stamp, home_since, shelf_since, shelf_touch;
    const char *cue;
    int amount, meter;
} sg; /* sg_repaint requests the first frame at boot. */
/* The start screen: the next piece of it plus one, or 0 once it has left.
 * dinghy.c puts it up. */
static unsigned char sg_cover;
/* Leave a part with the notes the player heard. A track holds the full
 * chord word, substep and sustain, independently of the listening line. */
enum { SG_NOTES=48, SG_PLAYED=1, SG_FRESH=2 };
typedef struct {
    uint32_t word;
    /* At most a 15-step pickup plus a 255-step phrase.
     * A gate can extend up to 1,023 sixteenths of a step. */
    uint32_t at:9, gate:10, phase:8, fresh:2, group:1, down:1;
} sg_event;
_Static_assert(sizeof(sg_event)==8,"Two words per live event");
typedef struct {
    sg_event note[SG_NOTES];
    uint8_t count, bars, bar, locked, loop, cleared;
} sg_track;
static sg_track sg_tracks[3];
static unsigned sg_layers(void)
{
    return !!sg_tracks[0].count | (!!sg_tracks[1].count<<1) | (!!sg_tracks[2].count<<2);
}
enum { SG_KEPT=1, SG_CLEARED };
static void sg_drop_tracks(void)
{
    sg.undo=sg.song=0;
    memset(sg_tracks,0,sizeof sg_tracks);
    memset((void *)sg_monitor,0,sizeof sg_monitor);
}
/* A temporary performance effect. Keep the dial positions between
 * gestures, with no write to the patch, the loop or the journal. */
static uint8_t sg_wheel[4]={4,94,12,0};
static const uint8_t sg_pulses[]={1,2,4,6,8,12,16};
static unsigned sg_wheel_down;
static const char *const sg_controls[][4]={
    {"BPM","RHYTHM","DRIFT","FEELING"}, {"BASS","KEYS","LEAD","KIT"},
    {"ECHO","REVERB","DRIVE","AMBIANCE"}, {"NOTES","DRUMS","CLOCK","TRANSPORT"},
    {"RATE","DEPTH","EDGE","SHIFT"}, {"KEY","SCALE",0,0}
};
static unsigned sg_lane(void);
static const sg_tone *sg_sound(unsigned scene,unsigned part);
/* SEL, meters, MIDI part order and the first four black keys agree.
 * Changing the playing instrument never moves a strip. */
static const char *sg_label(unsigned page,unsigned k)
{
    if(page==SG_MIX && k<3) return sg_sound(sg.dial.scene,k)->bank.name;
    return sg_controls[page][k];
}
enum { SG_NAMES=2000 };
static void sg_hint(const char *cue,int amount)
{
    sg.cue=cue; sg.amount=amount; sg.meter=-1;
    sg.until=fm1_ms+1400; sg.dirty=1;
}
/* The name and marker belong to the same turn, even if the part
 * changes before the next LCD pass. One pixel per SELECT click. */
enum { SG_CENTRED=-2 };
static void sg_meter(const char *cue,int amount,int position)
{
    sg_hint(cue,amount);
    sg.meter=position;
}
static int sg_tonic(const sg_recipe *recipe,unsigned lane)
{
    return sg_records[recipe->scene].tonic+recipe->key-6+(lane?12:0);
}
#include "signe_memory.h"
static uint8_t *sg_control(unsigned page,unsigned k)
{
    if(page==SG_LFO) return sg_wheel+k;
    if(page==SG_EDIT) return sg_scale+k;
    if(page==SG_MIDI) return &sg_user.midi[k];
    if(page==SG_MIX) return &sg.mix[k];
    if(page==SG_FX) return k==3?&sg.space[1]:k==1?&sg.reverb:&sg.space[k];
    return !k?&sg.tempo:k==1?&sg.dial.weight:k==2?&sg.dial.drift:&sg.local[sg.dial.scene];
}
static const char *sg_midi_name(unsigned k,unsigned v)
{
    static const char *const sources[]={"OFF","KEYS","BAND","ALL"};
    static const char *const route[]={"IN","OFF","OUT"};
    return !k?sources[v]:k==SG_KIT_OUT?(v?"OUT":"OFF"):route[v];
}
/* MIDI and EDIT stand on their own, without the place, its shelf or score. */
static int sg_panel(unsigned page) { return page==SG_MIDI || page==SG_EDIT; }
static const char *sg_note_name(unsigned n)
{
    static const char *const note[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    return note[n];
}
static uint8_t sg_armed;
static uint8_t sg_received[2];
static void sg_routes(void)
{
    const uint8_t *m=sg_user.midi;
    int follow=m[SG_CLOCK]==SG_IN;
#if defined(BR_MIDI_CLOCK) && BR_MIDI_CLOCK
    if(follow!=br_midi_clock_enabled) br_engine_clock_source_changed(0);
#endif
    br_midi_clock_hand=follow && m[SG_TRANSPORT]!=SG_IN;
    br_midi_clock_enabled=follow;
    br_midi_clock_out=m[SG_CLOCK]==SG_OUT;
    sg_tx=m[SG_NOTES_OUT] | (m[SG_KIT_OUT]?SG_TX_KIT:0) |
          (m[SG_TRANSPORT]==SG_OUT?SG_TX_PLAY:0);
}
#if defined(FM1_DEVICE) || defined(SIGNE_FAST_HOST)
static uint8_t sg_audition;
static void sg_audition_end(void);
#endif
#include "signe_timing.h"
#include "signe_ear.h"
static unsigned sg_filter(void)
{
    return 64+sg_user.filter_offset[sg_user.selected];
}
static void sg_publish_filter(unsigned value)
{
    if(br_master.fx.filter==value) return;
    br_master.revision++;
    RING_PUBLISH();
    br_master.fx.filter=value;
    RING_PUBLISH();
    br_master.revision++;
}
/* SELECT is downstream of the whole band, even with a fixed loop.
 * Catch a fast sweep at dry so the player can find the centre by ear. */
static char sg_filter_cue[24];
static void sg_filter_turn(int delta)
{
    int old=sg_filter();
    int step=br_encoder_accel_step(&br_encoder_speed[4],delta,fm1_ms);
    int value=br_clip(old+step,0,127);
    if((old<63 && value>64) || (old>64 && value<63)) value=64;
    if(value!=(int)sg_filter()) {
        sg_user.filter_offset[sg_user.selected]=value-64;
        sg_changed();
    }
    sg_publish_filter(value);
    br_filter_text(sg_filter_cue,value);
    sg_meter(sg_filter_cue,SG_CENTRED,(value+1)/2);
}
/* The four strips keep their balance under the shared instrument level. */
static void sg_level_turn(int delta)
{
    int level=br_clip(127-sg_saved.attenuation+3*delta,0,127);
    if(sg_saved.attenuation!=127-level) {
        sg_saved.attenuation=127-level;
        sg_changed();
    }
    sg_meter("INSTRUMENT LEVEL",-1,(level+1)/2);
}
static unsigned sg_attacks(void);
/* The place that is sounding, not the one highlighted or on its way. */
static void sg_ambience_follow(void)
{
    sg_amb.place=sg.now.scene;
    sg_amb.weight=sg.space[1];
    sg_amb.air=sg.space[1];
    sg_amb.level=sg.space[1]>64?sg.space[1]:SG_AMB_LEVEL;
    sg_amb.attenuation=sg_saved.attenuation;
    /* A single tap may return to the count. Let the phrase that
     * invites the band bring the surroundings up with it. */
    int pickup=sg.performing==SG_PLAYING && sg_opening(sg.now.feel) &&
               !sg.cued && !sg_layers() && sg_attacks()<2;
    sg_amb.phase=sg.performing==SG_COUNTING?SG_AMB_COUNT:
                 pickup?SG_AMB_PICKUP:SG_AMB_BAND;
    int filter=sg_filter();
    sg_amb.filter=filter>64?filter-64:64-filter;
    sg_amb.on=br_playing!=0;
}
static const sg_tone *sg_sound(unsigned scene,unsigned part)
{
    return &sg_tones[scene][part][sg_user.tone[scene][part]];
}
static int8_t *sg_shape(unsigned scene,unsigned part)
{
    return &sg_saved.shape[scene][SG_TONES*part+sg_user.tone[scene][part]];
}
static unsigned sg_shaped(int base,int weight,int turn)
{
    return br_clip(base+((weight*turn+SG_SHAPE/2)>>5),0,127);
}
/* Use the same bank converter for startup and live selections.
 * Start with an open filter and a mono voice in both cases. */
static void sg_put_patch(unsigned p,const sg_patch *b)
{
    br_bank_t patch={
        .model=b->model, .h=b->h, .t=b->t, .m=b->m, .aux=b->aux,
        .f=127, .voice_mode=1,
        .a=b->a, .d=b->d, .s=b->s, .r=b->r,
        .lfo_target=b->lfo_target, .lfo_rate=b->lfo_rate, .lfo_depth=b->lfo_depth,
        .env_target=b->env_target, .env_amount=b->env_amount, .env_decay=b->env_decay
    };
    br_bank_state_t state;
    br_bank_state(&patch,&state);
    br_bank_put(&state,&br_part[p].sound,&br_part[p].mod);
    /* The bank converter leaves patch routes alone. Close the old
     * routes before connecting the new patch. */
    for(unsigned i=0;i<BR_ROUTES;i++) br_part[p].mod.route[i].enabled=0;
}
/* Use a real Local patch even while the journal is being scanned. */
static void sg_factory_sound(unsigned p)
{
    if (p==3) {
        br_kit_bank_apply(&br_kit_bank[sg_records[0].kit],&br_part[p].sound);
    } else {
        sg_put_patch(p,&sg_tones[0][p][0].bank);
    }
}
/* At the fader mark 92 the trim is exact. Quiet sounds with a
 * high trim still have the last third of the fader for headroom. */
static int sg_fader(unsigned v,unsigned trim)
{
    if(trim>92 && v>92) return trim+((127-trim)*(v-92)+17)/35;
    return v*trim/92;
}
/* Two end points per place. Blend the controls once per foreground
 * mix update. The audio engine slews the room and the send gains. */
static unsigned sg_between(const uint8_t ends[2],unsigned amount)
{
    return (ends[0]*(127-amount)+ends[1]*amount+63)/127;
}
static void sg_reverb(unsigned scene)
{
    /* Size, decay, pre-delay, tone, modulation, low cut and width.
     * Leave room for the attack. Thin the lows as the tail opens. */
    static const uint8_t rooms[][7][2]={
        {{43,105},{54,113},{15,62},{73,40},{50,112},{72,111},{74,125}}, /* close and warm */
        {{68,121},{56,116},{36,94},{62,26},{66,123},{71,109},{86,127}}, /* rolling swell */
        {{86,127},{59,123},{31,82},{54,21},{54,120},{77,108},{91,127}}, /* long, dark hall */
        {{71,118},{62,116},{22,92},{32,69},{66,118},{68,119},{62,127}}  /* bright tiles */
    };
    const uint8_t (*r)[2]=rooms[scene];
    br_master.revision++;
    RING_PUBLISH();
    br_master.reverb_size=sg_between(r[0],sg.reverb);
    br_master.reverb_decay=sg_between(r[1],sg.reverb);
    for(unsigned i=0;i<5;i++) br_master.reverb_extra[i]=sg_between(r[2+i],sg.reverb);
    RING_PUBLISH();
    br_master.revision++;
}
/* Install a changed patch and reapply its live controls under the same
 * even revision. The audio thread never sees the bank's dry defaults. */
static void sg_mix_parts(unsigned patches)
{
    if(!sg.live && !(sg.pressing && !sg.restored && sg_current()->count)) return;
    unsigned mask=sg.black;
    const uint8_t *space=sg.space;
    sg_reverb(sg.now.scene);
    unsigned weight=sg.dial.weight;
    int kit=0;
    for(unsigned p=0;p<4;p++) {
        volatile br_sound_t *s=&br_part[p].sound;
        unsigned scene=sg.now.scene;
        unsigned which=p<3?sg_user.tone[scene][p]:0;
#if defined(FM1_DEVICE) || defined(SIGNE_FAST_HOST)
        /* A temporary listening pass can ask for the same column
         * on all three shelves without writing a single choice. */
        if(sg_audition>1)which=sg_audition-2;
#endif
        const sg_tone *tone=p<3?&sg_tones[scene][p][which]:0;
        br_part[p].revision++;
        RING_PUBLISH();
        if(tone && (patches&(1u<<p))) {
            sg_put_patch(p,&tone->bank);
            s->voice_mode=p==1?2:1;
            /* The hammer speaks at the front of the note. The bow
             * reaches its brightest point inside the sustain. */
            static const uint8_t rise[][3]={{11,12,8},{10,5,15},{58,9,71},{7,12,15}};
            br_part[p].mod.attack=rise[sg.now.scene][p];
            /* Accented keys strike harder. Darken the written vamp
             * underneath the hand without riding the mix fader. */
            if(p==1) {
                static const uint8_t touch[]={16,14,18,12};
                br_part[p].mod.route[0]=(br_route_config_t){
                    BR_SOURCE_VELOCITY,BR_TARGET_TIMBRE,touch[sg.now.scene],
                    tone->bank.model==3 || tone->bank.model==1};
            }
            if(sg.now.scene==SG_TRAIN && p==2) {
                /* Let the vowel follow the key. The patch envelope
                 * moves COLOR and the filter together on each attack. */
                volatile br_mod_config_t *m=&br_part[p].mod;
                int vocal=tone->bank.model==15;
                m->route[0]=(br_route_config_t){BR_SOURCE_KEY,BR_TARGET_TIMBRE,26,vocal};
                if(vocal) m->attack=7;
            }
        }
        if(tone) {
            /* Always offset the unmodulated patch, including while a key
             * rings. The weights never become pitch or envelope edits. */
            unsigned id=p*SG_TONES+which;
            int turn=sg_saved.shape[scene][id];
            s->sg_colour=scene*(3*SG_TONES)+id;
            s->sg_layer=turn+SG_SHAPE;
            volatile br_fx_config_t *fx=&br_part[p].fx;
            /* Match every track to the same tape head so the
             * shared return never changes with SELECT.
             * Clock divisions are sixteenth, dotted eighth, quarter,
             * eighth. Bass stays centred and off the tape. */
            static const struct {
                uint8_t time, keys, lead, rate, depth;
                uint8_t feedback[2], tone[2], wow[2], width;
            } room[]={
                {23,52,39,21,26,{20,76},{61,26},{42,96},46},
                {68,69,62,21,32,{43,93},{83,37},{47,101},112},
                {78,68,56,16,32,{46,86},{62,21},{38,78},123},
                {50,64,60,24,27,{30,90},{35,76},{49,114},82}
            };
            fx->mod_mix=p?((p==1?room[scene].keys:room[scene].lead)+turn/2):0;
            fx->mod_rate=room[scene].rate;
            fx->mod_depth=room[scene].depth;
            fx->delay_engine=BR_DELAY_TAPE;
            fx->delay_feedback=sg_between(room[scene].feedback,space[0]);
            fx->delay_time=room[scene].time;
            /* Keep the original centred slap at the bottom. Open the
             * stereo return above halfway without retiming the tape. */
            unsigned e=space[0];
            br_part_pending[p].delay_width=e>64?(e-64)*room[scene].width/63:0;
            br_part_pending[p].delay_tone=sg_between(room[scene].tone,e);
            br_part_pending[p].delay_wow_rate=sg_between(room[scene].wow,e);
            kit+=turn;
            const sg_response *curve=turn<0?&tone->left:&tone->right;
            if(turn<0) turn=-turn;
            int level=sg_fader(sg.mix[p],tone->trim);
            /* Crossing two differently phased oscillators can leave a
             * dip between the bare voice and the layered voice. Match
             * that region too, with no change at either end. */
            int bend=curve->middle*(SG_SHAPE-turn);
            unsigned trim=tone->trim+(((8*curve->trim+bend)*turn+128)>>8);
            s->level=level;
            s->sg_match=sg_fader(sg.mix[p],trim)-level;
            s->timbre=sg_shaped(tone->bank.t,curve->timbre,turn);
            s->plaits_harmonics=sg_shaped(tone->bank.h,curve->harmonics,turn);
            s->color=sg_shaped(tone->bank.m,curve->morph,turn);
            s->plaits_aux=sg_shaped(tone->bank.aux,curve->mix,turn);
            s->tune=12*sg_octave(sg.now.scene,p);
            static const uint8_t edge[][3]={{8,9,4},{4,2,2},{5,5,5},{8,4,4}};
            s->filter_env_depth=tone->bank.env_target==BR_TARGET_FILTER?0:edge[scene][p];
        } else {
            /* A little of each loaded sound colours all four drums.
             * Following a different player cannot change the kit. */
            int base=scene==SG_TRAIN?78:scene==SG_PORTER?90:
                     br_kit_bank[sg_records[scene].kit].timbre;
            s->timbre=base+kit/4;
            unsigned level=sg.mix[p]*sg_records[sg.now.scene].kit_trim/110u;
            /* Keep the count audible at zero, then let Rhythm
             * close even a pickup or a recorded kit completely. */
            level=sg.performing==SG_COUNTING?level*(148u+72)/203u:
                  level*(weight<32?weight*5:148u+weight)/203u;
            s->level=level>127?127:level;
        }
        s->mute=!!((mask&(1u<<p)) || ((mask&16u)&&p!=sg_lane()));
        const sg_record *r=&sg_records[sg.now.scene];
        /* The mixer squares both sends. Give Keys and Lead the same
         * space at the middle of Reverb. A divisor of at least 127 keeps
         * the full turn monotone. The kit stays close and the count dry. */
        static const uint8_t curve[]={140,146,137,127};
        unsigned room=sg.reverb, echo=space[0];
        int melodic=p==1 || p==2;
        room+=room*(127-room)/(melodic?curve[sg.now.scene]:222);
        echo+=echo*(127-echo)/128;
        s->reverb=melodic?room:
                  p!=3 || sg.performing==SG_COUNTING?0:sg.now.scene==SG_SURF?room*2/3:
                  sg.now.scene==SG_WOODS?room*3/4:sg.now.scene==SG_PORTER?room/2:room/3;
        if(sg.now.scene==SG_SURF && p==2)
            echo+=echo*(127-echo)/222;
        s->delay=p==2?echo:p==1?echo*4/5:0;
        static const uint8_t spread[]={22,29,19,20};
        unsigned width=spread[scene];
        s->pan=p==1?64-width:p==2?64+width:64;
        s->drive=space[2]*space[2]/254u;
        s->filter_resonance=0;
        int cutoff=tone?r->cutoff[p][which]:70;
        if(scene!=SG_PORTER || !p || p==3) cutoff-=space[1]/16;
        /* Feeling uses the same envelope curve in every place. At 64
         * the patch plays as written. Keep bass tails shorter so the
         * next note still has a clear attack. */
        if(tone) {
            const sg_patch *b=&tone->bank;
            int feeling=sg.local[scene];
            int shorter=feeling<64?64-feeling:0, longer=feeling>64?feeling-64:0;
            s->attack=b->a*(64-shorter)/64+longer*(p?10:3)/64;
            s->decay=b->d-((b->d-64)*shorter>>6)+((122-b->d)*longer>>6);
            s->sustain=b->s*(64-shorter)/64+(127-b->s)*longer/128;
            s->release=b->r-((b->r-38)*shorter>>6)+((p?112-b->r:14)*longer>>6);
            if(scene==SG_TRAIN) s->filter_keytrack=p?20:30;
            if(scene==SG_PORTER && !p) {
                if(!which) {
                    s->filter_keytrack=23;
                    /* Keep the opening attack on Finger and fade the
                     * extra drive out at the bottom of the dial. */
                    s->drive+=br_clip(space[2]*5/4,0,11);
                }
                /* Pulse opens by 27 steps even with Ambiance down. */
                if(which==2 && cutoff>35) cutoff=35;
            }
        }
        s->filter=br_clip(cutoff,12,64);
        RING_PUBLISH();
        br_part[p].revision++;
    }
    br_punch_mode=(mask&((1u<<6)|(1u<<8)|(1u<<10)))?2:0;
    br_punch_effect=mask&0x60?BR_PUNCH_ECHO:mask&0x180?BR_PUNCH_FILTER:
                    mask&0x600?BR_PUNCH_TREM:BR_PUNCH_NONE;
    br_bpm=sg.tempo;
    br_swing=sg_records[sg.now.scene].swing;
}
static void sg_mix(void) { sg_mix_parts(0); }
static void sg_band(void)
{
    const sg_record *r=&sg_records[sg.now.scene];
    unsigned scene=sg.now.scene;
    br_master.revision++;
    RING_PUBLISH();
    br_master.fx.filter=sg_filter();
    br_master.reverb_engine=scene==SG_SURF || scene==SG_WOODS?BR_REVERB_HALL:BR_REVERB_ROOM;
    br_master.reverb_manual=(1<<BR_REVERB_X_PREDELAY)|(1<<BR_REVERB_X_TONE)|
        (1<<BR_REVERB_X_MOD)|(1<<BR_REVERB_X_LOW_CUT)|(1<<BR_REVERB_X_WIDTH);
    br_master.comp=scene==SG_WOODS || scene==SG_SURF?
        (br_compressor_config_t){BR_COMP_ALL,22,2,8,29,39,0,92}:
        (br_compressor_config_t){BR_COMP_DRUM_1,15,3,5,8,26,12,93};
    RING_PUBLISH();
    br_master.revision++;
    br_part[3].revision++;
    RING_PUBLISH();
    br_kit_bank_apply(&br_kit_bank[r->kit],&br_part[3].sound);
    br_part[3].sound.drum_voice_mask=r->voices;
    if(scene==SG_PORTER) {
        /* Tune the kit up five semitones. KICK3 drops five to keep
         * the original 55 Hz downbeat. Leave room for simultaneous hits. */
        volatile br_sound_t *s=&br_part[3].sound;
        s->plaits_harmonics=87; s->color=75; s->tune=2;
    }
    if(scene==SG_TRAIN) {
        volatile br_sound_t *s=&br_part[3].sound;
        /* sg_mix_parts sets timbre from the three Character dials. */
        s->color=75; s->plaits_harmonics=91;
        s->decay=55; s->drum_snap=78; s->tune=-4;
    }
    if(scene==SG_SURF) {
        volatile br_sound_t *s=&br_part[3].sound;
        s->color=74; s->plaits_harmonics=102; s->decay=70;
    }
    if(scene==SG_WOODS) {
        volatile br_sound_t *s=&br_part[3].sound;
        s->drum_snap=20; s->decay=79; s->color=26;
    }
    static const uint8_t levels[4][4]={{107,80,69,54},{127,89,84,53},
                                       {127,122,123,98},{127,119,123,70}};
    for(unsigned l=0;l<4;l++) br_part[3].lane_level[l]=levels[scene][l];
    RING_PUBLISH();
    br_part[3].revision++;
    sg_mix_parts(7);
}
#ifdef SIGNE_HOST
static void sg_print_loop(const sg_place_state *p)
{
    memset((void *)sg_count_bar,0,sizeof sg_count_bar);
    for(unsigned i=0;i<SG_BARS;i++) {
        if(i<p->count) {
            sg_bar bar=sg_loop(i);
            sg_write(&bar,i);
        }
        else for(unsigned part=0;part<4;part++) for(unsigned j=0;j<16;j++) {
            br_part[part].step[16*i+j]=0;
            if(part<3) {
                br_seq_synth_length[part][16*i+j]=0;
                sg_step_phase[part][16*i+j]=0;
            }
        }
        br_part[i].length=p->count*16;
    }
}
#endif
/* Only a cleared song takes its locked parts along. */
static void sg_forget(void)
{
    for(unsigned p=0;p<3;p++) {
        sg_track *t=&sg_tracks[p];
        if(sg.song==SG_CLEARED) t->locked=0;
        if(!t->locked) t->count=0;
        t->bar=t->cleared=0;
        sg_monitor[p]=SG_RING;
    }
    memset(&sg_ear,0,sizeof sg_ear);
    sg.undo=sg.song=sg.cued=sg.returning=sg.tape.on=0;
}
static void sg_empty(void)
{
    sg_forget();
    sg_armed=sg.pressing=0;
    sg_load_line(sg_current());
    sg.live=sg.dirty=1;
    sg.slot=sg.size=sg.pos=sg.ready=sg.right=0;
    memset(sg.note,0,sizeof sg.note);
    sg.holding=sg.hand=sg.touched=sg.finger=0;
    sg.now=(sg_bar){.recipe=sg.dial};
    sg.now.feel=SG_TIME;
    sg.restored=0; sg.cue=0;
    for(unsigned p=0;p<4;p++) {
        br_part[p].length=64; br_part[p].division=1;
        memset((void *)br_part[p].step,0,sizeof br_part[p].step);
        br_step_pos[p]=0;
    }
    memset((void *)sg_count_bar,0,sizeof sg_count_bar);
    memset((void *)sg_step_phase,0,sizeof sg_step_phase);
    sg.performing=SG_STOPPED;
}
/* One transport for the count, the player's pickup and the answer.
 * While counting, the stored phrase stays available but cannot sound,
 * advance, enter REC or contribute to the next performance. */
static void sg_count_in(int run)
{
    sg.now=(sg_bar){.recipe=sg.dial};
    sg.now.feel=SG_TIME;
    sg.hand=sg.touched=sg.ready=sg.slot=sg.size=sg.right=sg.returning=0;
    sg.pos=br_playing?br_step_pos[0]&63:0;
    sg.performing=SG_COUNTING;
    sg_mix(); /* A dry pulse leaves the count unambiguous. */
    for(unsigned i=0;i<SG_BARS;i++) sg_write(&sg.now,i);
    sg.dirty=1; sg.song=0;
    if(run) br_playing=1;
}
/* The first incoming Start can reach audio before another control scan.
 * Arm the four quiet hats in advance, without starting the sequencer. */
static void sg_standby(void)
{
    unsigned song=sg.song;
    if(!sg_external() || song==SG_KEPT) return;
    sg_count_in(0);
    sg.song=song;
    sg.performing=SG_STOPPED;
}
/* Load patches and clear the four print buffers while stopped. A key
 * must never restore a project, plan a score or restart the DSP. */
static int sg_prepare_place(unsigned travel)
{
#if defined(FM1_DEVICE)
    if(br_save_pending) return 0;
#endif
    if(br_playing || !br_quiescent_transaction_begin_mode(
            travel?BR_QUIESCENT_TRAVEL:BR_QUIESCENT_SILENT)) return 0;
    sg.live=0;
    /* Local owns its four sounds. Start with clean modulation and sends,
     * then install the scene directly, without a project codec round trip. */
    sg_restore_notice();
    sg_restore_locks();
    for(unsigned p=0;p<BR_PARTS;p++) br_part_defaults(p);
    br_solo_mask=br_kit_solo_mask=br_kit_mute_mask=0;
    br_recording=br_hold_on=br_arp_on=br_click_on=br_count_in=br_punch_effect=0;
    br_ui_recording_state_reset();
    br_ui.page=BR_PAGE_HOME; br_ui.part=sg_lane();
    br_ui.screen[BR_PAGE_HOME]=0;
    br_ui.mode_pending=br_ui.mode_fired=br_ui.glo_pending=br_ui.midi_oct_pending=0;
    br_ui.fx_snap_pending=br_ui.chord_entry=0;
    memset(&br_sel,0,sizeof br_sel);
    memset(&br_punch_ks,0,sizeof br_punch_ks);
    br_step_metadata_clear();
    sg_empty();
    sg_band();
    es.current=-1;
    br_engine_init(); br_fx_signe_init(travel);
    sg_routes();
    sg_standby();
    sg_store.recall=SG_LOADED;
    sg_join.left=SG_JOIN;
    br_quiescent_transaction_end();
    return 1;
}
static int sg_prepare(void) { return sg_prepare_place(0); }
/* Each finger owns its release time. A held root can outlive the
 * rest of a chord or several taps on the same part. Walk the written
 * notes backwards so a repeated key never changes an earlier strike. */
static void sg_finish_gate(unsigned n,unsigned units,int release);
static void sg_measure(unsigned release)
{
    if(!sg.hand || !sg.holding) return;
    unsigned pending=sg.holding;
    uint32_t now=br_engine_record_clock(0)-br_note_lag_frames;
    for(unsigned i=sg.take.count;i && pending;) {
        sg_hit *h=&sg.take.hit[--i];
        unsigned n=h->note, bit=1u<<n;
        if(!(pending&bit))continue;
        pending^=bit;
        uint32_t elapsed=now-sg.pressed[n];
        if((int32_t)elapsed<0) elapsed=0;
        unsigned units=elapsed>=64*sg.step_frames?1023:
            br_clip((elapsed*16+sg.step_frames/2)/sg.step_frames,1,1023);
        unsigned gate=units>255?255:units;
        h->gate=gate;
        sg_extra()[i]=(units-gate+2)>>2;
        if(sg_tracks[sg_kept()].count) sg_finish_gate(n,units,n==release);
        if(i+1==sg.take.count) {
            sg.tape.length[sg.onset]=gate;
            if(sg.held_bars<SG_BARS) {
                sg_bar *b=sg.held_bars?&sg.memory[(sg.slot-sg.held_bars)&3]:&sg.now;
                b->gate[sg.onset]=gate;
                b->detail.extra=sg_extra()[i];
            }
        }
        sg.changed=1;
    }
}
static void sg_measure_gate(void) { sg_measure(16); }
static void sg_note_off(unsigned n)
{
    BR_FOREGROUND_MUTATE(
        br_engine_note_off_tagged(sg_lane(),sg.note[n],n+1);
    );
    if(sg.holding&(1u<<n)) {
        sg_measure(n);
        sg.holding&=~(1u<<n);
    }
    if(sg.finger==n+1) sg.finger=0;
    if(!sg.finger && !sg_tracks[sg_lane()].locked) sg.replan=1;
    sg.note[n]=0;
}
static void sg_gather(int finish);
static void sg_rejoin(void);
static void sg_release(void)
{
    for(unsigned i=0;i<16;i++) if(sg.note[i]) {
        sg_note_off(i);
    }
    if(sg.finger) { sg_measure_gate(); sg.finger=0; }
    sg_rejoin();
    sg_gather(1);
}
static void sg_repaint(void)
{
    sg.dirty=1; sg.strip=0; sg.partial=0;
    sg_cover=0;
}
static void sg_pressing(void)
{
    sg.cue=0;
    sg.holding=sg.hand=sg.touched=sg.finger=sg.tape.on=0;
    sg.live=sg.guide=sg.page=sg.browse=sg.shelf=sg.black=0;
    sg.pressing=1; sg.pos=0;
    sg_repaint();
}
static void sg_restore_notice(void)
{
    sg.performing=SG_STOPPED;
    memset((void *)sg_count_bar,0,sizeof sg_count_bar);
    for(unsigned p=0;p<3;p++)
        for(unsigned i=0;i<64;i++) sg_step_phase[p][i]=0;
    /* The band must release its pattern before any other session
     * replaces the underlying notes, even if the transfer came from USB. */
    if(sg.stamp
#if defined(FM1_DEVICE)
       && es_project_boot_state==1
#endif
    ) {
        sg_drop_tracks();
        sg.holding=sg.hand=sg.touched=sg.finger=sg.tape.on=0;
        sg.restored=1;
        sg.live=sg.pressing=sg.cued=sg.black=0;
        memset(sg.note,0,sizeof sg.note);
        if(!sg_cover) sg_repaint(); /* A slow start may come here under the start screen. */
    }
}
static void sg_remember(void)
{
    sg.memory[sg.slot]=sg.now;
    sg.slot=(sg.slot+1)%SG_BARS;
    if(sg.size<SG_BARS) sg.size++;
}
static void sg_copy_track(unsigned p);
static int sg_down(unsigned p);
static int sg_capture(void)
{
    if(!sg.live || !br_playing || sg.performing!=SG_PLAYING) return 0;
    sg_measure_gate();
    sg_gather(1);
    sg_sync();
    /* Reserve space before touching the previous REC. Remove all three
     * old parts before inserting any new ones, even a very large first. */
    unsigned player=sg_kept(),base=6*sg_user.selected+3;
    int borrow=sg.tape.on && sg.take.count && !sg_tracks[player].count;
    if(borrow) sg_copy_track(player);
    unsigned needed=sg_offset(24)+sg_tracks[0].count+sg_tracks[1].count+sg_tracks[2].count;
    if(needed>SG_CAPACITY+sg_offset(base+3)-sg_offset(base)) {
        if(borrow) sg_tracks[player].count=0;
        sg_hint("LOOP FULL",-1);
        return 1;
    }
    for(unsigned p=0;p<3;p++) sg_file_track(base+p,0,0);
    /* The most recent completed bars, oldest first. A short performance
     * becomes a shorter loop. Before the first bar line keep the opening. */
    /* A REC just after a played phrase must keep the note under the
     * player's finger. Leave the unwritten tail of this bar quiet. */
    if(sg.touched && (sg.now.played==2 || sg_tracks[sg_kept()].count)) {
        /* The first pickup can already be queued in this bar. Keep
         * only the attacks the player actually heard before REC. */
        unsigned lane=sg_kept(),after=(sg.pos&15)+1;
        uint32_t step,elapsed,duration,unit;
        br_engine_record_position(lane,&step,&elapsed,&duration,&unit);
        unsigned phase=sg_step_phase[lane][sg.pos];
        if(step==sg.pos && br_part[lane].step[step] && (phase&SG_EVENT) &&
           elapsed<=(duration*sg_hits[step>>4][lane][phase&31].phase>>8)) --after;
        for(unsigned i=after;i<16;i++) {
            sg.now.pitch[i]=sg_performance(lane,0);
            sg.now.gate[i]=sg.now.phase[i]=0;
        }
    }
    /* The first bar with a bass is more useful than a loop containing
     * only the count-in. Keep it whole if the hand has already lifted.
     * Do not advance the history here. The downbeat owns that write. */
    unsigned joined=!sg.hand && !sg.touched && sg.tape.round && !sg_opening(sg.now.feel) &&
        sg.size && sg_opening(sg.memory[(sg.slot+3)&3].feel);
    unsigned include=joined || sg.touched || !sg.size || (sg.hand && sg.held_bars);
    sg_place_state *p=sg_current();
    p->count=joined?1:br_clip(sg.size+include,1,SG_BARS);
    for(unsigned i=0;i<p->count;i++) {
        const sg_bar *b=(include && i+1==p->count)?&sg.now:
            &sg.memory[(sg.slot+SG_BARS+include-p->count+i)%SG_BARS];
        unsigned s=sg_user.selected;
        sg_detail d;
        sg_pack_bar(&p->loop[i],&d,b);
        sg_saved.detail[s][i].form=d.form;
        sg_saved.detail[s][i].extra=d.extra;
        sg_saved.tail[s][i]=d.tail;
        sg_saved.cast[s][i]=d.cast;
        sg_saved.bass[s][i]=d.bass;
    }
    sg_archive.take[sg_user.selected]=1+player+4*(borrow && sg.tape.round<=1 &&
                                                 sg_tracks[player].bars<p->count);
    for(unsigned i=0;i<3;i++) {
        sg_track *t=&sg_tracks[i];
        unsigned first=t->count?(t->bar+4*t->bars+include-p->count)%t->bars:0;
        sg_file_track(base+i,t,first);
    }
    if(borrow) sg_tracks[player].count=0;
    /* REC never steals a key which was already sounding. Its live
     * voice owns the downbeat until the player's last release. */
    if(sg_down(player)) sg_monitor[player]=SG_SOLO;
    sg.holding=sg.hand=sg.touched=sg.finger=0;
    sg.cued=sg.replan=1;
    sg_hint("LOOP",-1);
    sg_changed();
    return 1;
}
static void sg_blank_line(sg_bar *b,unsigned lane)
{
    b->played=1;
    b->fresh=0;
    memset(b->pitch,sg_performance(lane,0),sizeof b->pitch);
    memset(b->gate,0,sizeof b->gate);
    memset(b->phase,0,sizeof b->phase);
}
/* Count strikes, not occupied sixteenths. Store the time from the
 * oldest key in the history, with its beat kept separately. Idle bars
 * only age the phrase when the player starts another note. */
static void sg_append(unsigned step,unsigned key,unsigned phase)
{
    sg_phrase *p=&sg.take;
    unsigned time=p->count?p->hit[p->count-1].step+sg.since:0;
    unsigned drop=p->count==SG_STRIKES;
    while(drop<p->count && time-p->hit[drop].step>=256) ++drop;
    if(drop) {
        p->count-=drop;
        if(p->count) {
            unsigned shift=p->hit[drop].step;
            p->first=(p->first+shift)&15;
            time-=shift;
            for(unsigned i=0;i<p->count;i++) {
                p->hit[i]=p->hit[i+drop];
                sg_extra()[i]=sg_extra()[i+drop];
                p->hit[i].step-=shift;
            }
        }
    }
    if(!p->count) {
        p->first=step; time=sg.written=0; sg.accents=0;
        sg_ear.starts=sg_ear.links=0;
        sg_ear.first=0;
    } else if(drop) {
        sg.accents>>=drop;
        sg_ear.links>>=drop;
        sg_ear.starts>>=drop;
        sg_ear.first=sg_ear.first>drop?sg_ear.first-drop:0;
    }
    sg_extra()[p->count]=0;
    p->hit[p->count++]=(sg_hit){time,phase,key,1};
    sg.since=sg.cursor=sg.tape.round=0;
    sg.changed=sg.replan=1;
}
static void sg_strike(unsigned step,unsigned key)
{
    for(unsigned j=1;j<=sg.since && j<=16;j++)
        sg.phase[(sg.tape.last+j)&15]=sg.tape.degree[(sg.tape.last+j)&15]=0;
    sg.tape.last=step;
    sg.tape.age=0;
    sg.tape.degree[step]=key+1;
    uint32_t pos,elapsed,duration,unit;
    br_engine_record_position(0,&pos,&elapsed,&duration,&unit);
    /* The audio block may have crossed an edge since sg_tick. Keep
     * the old cell and land on its last frame in that case. */
    if(!duration) duration=1;
    if((pos&15)!=step) elapsed=duration;
    elapsed=elapsed>br_note_lag_frames?elapsed-br_note_lag_frames:0;
    if(!br_playing) pos=elapsed=0; /* A key before the first pulse is beat one. */
    unsigned phase=br_clip((elapsed*256+duration/2)/duration,0,255);
    /* A hand landing on a chord can span several scans. Keep a
     * deliberate roll or a re-strike separate, even in the same step. */
    if(sg_lane()==1 && !sg.since && sg.take.count) {
        const sg_hit *h=&sg.take.hit[sg.take.count-1];
        if(key!=h->note && sg.note[h->note] && phase-h->phase<=40) phase=h->phase;
    }
    sg_append(step,key,phase);
    sg_ear.pending=1;
    sg_ear.unscored=1;
    sg.phase[step]=(elapsed*15+duration/2)/duration;
    unsigned i=sg.take.count-1;
    unsigned at=(sg.pos+(sg.take.hit[i].phase>=128))&63;
    if(sg_accent(at,sg_lane())!=sg_written(sg.dial.scene,sg_lane(),at&15)) sg.accents|=1u<<i;
    sg.now.phase[step]=sg.phase[step];
    sg.strike_clock=br_engine_record_clock(0)-br_note_lag_frames;
    sg.step_frames=br_engine_step_duration(0,pos);
    sg.pressed[key]=sg.strike_clock;
    sg.holding|=1u<<key;
    sg.held_bars=0;
    sg.tape.length[step]=1;
}
#include "signe_duet.h"
#include "signe_return.h"
#include "signe_phrasing.h"
static int sg_keys_held(void);
static void sg_stop(void);
static void sg_rewind(void);
#include "signe_listen.h"
#include "signe_bank.h"
#include "signe_tracks.h"
/* Read intent after the touch model. One means a passing touch, two
 * invites a duet, three brings support. A beat is 64 gate units.
 * Holding harmony, placing a repeated pulse and letting one note
 * bloom can be as deliberate as playing a run. */
static unsigned sg_attacks(void)
{
    unsigned count=0,last=0,held=0;
    for(unsigned i=0;i<sg_heard.count;i++) {
        const sg_hit *h=&sg_heard.hit[i];
        unsigned time=256*h->step+h->phase;
        if(!count || time>=last+128) { ++count; last=time; }
        if(held<h->gate) held=h->gate;
    }
    if(!count || count>=3) return count;
    /* A handover can happen before the first downbeat. A single
     * bass note under a line already played on Lead is a second
     * part, even when the new hand alone looks like a passing tap. */
    if(sg_layers()&~(1u<<sg_kept())) return 3;
    unsigned chord=sg_heard.count>count;
    if(held>=(sg.dial.scene==SG_WOODS?64:96) || (chord && held>=32))return 3;
    const sg_hit *first=sg_heard.hit;
    if(count==2) {
        unsigned gap=last-(256*first->step+first->phase);
        unsigned pulse=(gap+128)&511;
        if(held>=48 || (first->note==sg_heard.hit[sg_heard.count-1].note &&
                        gap>=400 && pulse<=256))return 3;
    }
    if(held>=56 || (chord && held>=16))return 2;
    return count;
}
/* Keep the bar behind the head intact for the left half of the page.
 * Stage in the far forecast, then rebuild it after publishing the near one. */
static void sg_publish_bar(unsigned from,unsigned to)
{
    sg_count_bar[to]=sg_count_bar[from];
    memcpy((void *)sg_hits[to],(const void *)sg_hits[from],sizeof sg_hits[0]);
    memcpy((void *)sg_key_extra[to],(const void *)sg_key_extra[from],SG_STRIKES);
    from*=16;
    to*=16;
#define SG_COPY_ROW(a) memcpy((void *)&(a)[to],(const void *)&(a)[from],16*sizeof (a)[0])
    for(unsigned p=0;p<4;p++) {
        SG_COPY_ROW(br_part[p].step);
        if(p<3) {
            SG_COPY_ROW(br_seq_synth_length[p]);
            SG_COPY_ROW(br_seq_synth_micro[p]);
            SG_COPY_ROW(sg_step_phase[p]);
        }
    }
    SG_COPY_ROW(br_seq_kit_velocity);
    SG_COPY_ROW(br_seq_kit_micro);
    SG_COPY_ROW(br_seq_kit_pitch);
#undef SG_COPY_ROW
}

static void sg_forecast(unsigned ahead)
{
    const sg_bar *previous=ahead?&sg.next:&sg.now;
    unsigned here=sg.pos>>4, block=(here+2)&3;
    unsigned cursor=sg.cursor, round=sg.tape.round;
    sg_bar b=(sg_bar){.recipe=sg.dial};
    unsigned texture=sg.variant;
    if(sg.cued) {
        const sg_place_state *place=sg_current();
        b=sg_loop((sg.cued-1+ahead)%place->count);
        if(b.played) b.played=1;
    } else if(sg.tape.on) {
        /* Advance only the projection. Pressing a key or turning a knob
         * twice cannot spend a turn or feed a reply back into the SMM. */
        if(ahead && previous->played==2) {
            cursor=(cursor+1)%sg_phrase_bars();
            round=sg_next_round(round);
        }
        if(sg.take.count) {
            const sg_hit *last=&sg.take.hit[sg.take.count-1];
            const sg_track *t=&sg_tracks[sg_kept()];
            unsigned count=t->count?t->count:sg.take.count;
            sg_section(&b,previous,(count+sg_phrase_bars()-1)/sg_phrase_bars(),
                       last->gate,17*last->note+sg.take.hit[0].note);
            /* Where the form model leaves the full band it also takes
             * the next of the sixteen variations. A return to the full
             * band is the original again, so the song stays familiar. */
            if(b.detail.form>>2) {
                texture=1+(texture+((b.clock-1)>>2))%15;
                b.twist[1]=texture^(texture>>1);
            }
            if(b.clock)
                sg_choose_theme(&b,previous,sg_saved.bank[b.scene],sg_ear.input,
                                sg_seed(b.scene)+b.clock*29u+17*last->note+sg.take.hit[0].note);
        }
        sg_follow(&b,0,cursor,round,previous);
        if(sg_opening(previous->feel)) {
            unsigned attacks=sg_attacks();
            if(attacks<2) {
                /* A lone key never becomes an ostinato. Retain just
                 * the SMM's one-shot answer to a last-beat pickup. */
                if(b.twist[0]<SG_TURN) b=(sg_bar){.recipe=sg.dial};
                sg_blank_line(&b,sg_kept());
            }
            b.feel=attacks>=3?SG_SUPPORT:sg_played_beat(previous,12)?SG_CARRY:SG_TIME;
        }
        /* The band can answer on the next beat. A first repeat waits
         * for the whole pair, including the space left after a run. */
        if(sg.take.count && !round && !sg_tracks[sg_kept()].count &&
           sg_live_bar()+1+ahead<sg_bars) sg_blank_line(&b,sg_kept());
        if(b.feel>=SG_PULSE) {
            const uint8_t *which=sg_user.tone[b.scene];
            b.detail.cast=1+which[0]+3*which[1]+9*which[2]+27*sg_kept();
        }
        if(!sg_opening(b.feel) && sg_kept()!=0)
            sg_bass_plan(&b,previous,texture);
    } else b.feel=SG_TIME;
    sg_write(&b,block);
    if(b.played==2 && !sg_tracks[sg_kept()].count) sg_stage(block,&b.recipe,cursor);
    if(!sg.cued || sg_archive.take[sg_user.selected]) sg_print_tracks(block,1+ahead,&b);
    if(ahead) {
        sg.ahead=b;
        sg.ready=2;
    } else {
        BR_FOREGROUND_MUTATE(
            if((br_step_pos[0]>>4)==here) {
                sg_publish_bar(block,(here+1)&3);
                sg.next=b;
                sg.ready=1;
            } else sg.replan=1;
        );
    }
}
static void sg_plan(void)
{
    sg_forecast(0);
    if(sg.ready==1 && (sg.tape.on || sg.cued || sg_layers())) sg_forecast(1);
}
static int sg_keys_held(void)
{
    unsigned p=sg_kept();
    return !sg_tracks[p].locked && sg_down(p);
}
/* A pickup can already be due later in the very bar where the hand
 * lifts. For example, 14, 18, 34 plays back at 46, 50, 66. Publish
 * only future steps of the empty lane. Earlier hits, the backing and
 * its clock stay intact. A new key still cancels this offer. */
static void sg_pickup(void)
{
    unsigned first=sg.take.first, pos=sg.pos, n=sg.take.count;
    if(!sg.hand || sg.finger || !n || sg.cued ||
       (pos&15)>first+1 || sg_keys_held() ||
       sg_live_bar()!=sg_phrase_bars()) return;
    sg_phrase_view(sg.now.drift,0);
    if(sg_attacks()<2) return;
    unsigned block=pos>>4, lane=sg_kept();
    if(sg_tracks[lane].count) {
        /* The layer has already scheduled its own pickup. Do not stage
         * the same attack twice or overwrite a different part's roll. */
        unsigned at=16*block+first;
        if((sg_step_phase[lane][at]&SG_EVENT) && br_part[lane].step[at]) {
            sg.hand=0;
            sg.now.played=2;
            sg_advance();
        }
        return;
    }
    sg_first_turn=1;
    sg_stage(block,&sg.now.recipe,0);
    const volatile sg_hit *h=sg_hits[block][lane];
    BR_FOREGROUND_MUTATE(
        if(br_step_pos[0]==pos) {
            /* A release can cover the first strike. Keep any later
             * strikes on their beats even if this one has passed. */
            if((pos&15)==first) br_engine_signe_join(lane,pos);
            for(unsigned j=0;j<SG_STRIKES && h[j].step<16;j++) {
                unsigned i=h[j].step;
                sg.now.pitch[i]=sg_performance(lane,h[j].note);
                sg.now.phase[i]=(h[j].phase*15+128)>>8;
                sg.now.gate[i]=h[j].gate;
                if(sg_heard_extra[j]) sg.now.detail.extra=sg_heard_extra[j];
                sg_note(lane,16*block+i,h[j].note,sg_play_velocity(sg.now.scene,lane),
                        sg_duration(h[j].gate,sg_heard_extra[j]),0);
            }
            sg.hand=0;
            sg.now.played=2;
        }
    );
    if(!sg.hand) sg_advance();
}
/* The forecast becomes the bar being played. */
static void sg_next_bar(void)
{
    sg.touched=0;
    if(sg.hand && sg.finger && sg.held_bars<SG_BARS) ++sg.held_bars;
    sg_remember();
    if(sg.undo) ++sg_before.bars;
    sg.right^=1;
    for(unsigned p=0;p<3;p++) {
        sg_track *t=&sg_tracks[p];
        if(!t->count) continue;
        if(++t->bar>=t->bars) t->bar=0;
        if(!sg.holding || p!=sg_kept())
            for(unsigned i=0;i<t->count;i++) t->note[i].fresh&=~SG_FRESH;
    }
    if(sg.ready) {
        sg.now=sg.next;
        if(!sg.cued) sg_listening_bar();
        if(--sg.ready) sg.next=sg.ahead;
        if(sg.cued) sg.cued=1+sg.cued%sg_current()->count;
        else if(sg.tape.on && sg.now.played==2) {
            /* A key may arrive between the final scan and the
             * audio wrap. Discard the stale echo in that case. */
            if(sg.hand && (sg.finger || sg_keys_held() || sg.replan))
                sg_blank_line(&sg.now,sg_kept());
            else {
                sg.hand=0;
                sg_advance();
            }
        }
    }
}
/* STOP winds the song back to the first bar of its loop. That bar and the
 * next are printed already, so PLAY only has to start the clock. The band
 * comes in with its first full statement. */
static void sg_rewind(void)
{
    for(unsigned p=0;p<3;p++) {
        sg_track *t=&sg_tracks[p];
        t->bar=t->bars?t->bars-1:0;
        sg_monitor[p]=SG_RING;
    }
    if(!sg_opening(sg.now.feel)) {
        sg.now.clock=4;
        sg.now.away=0;
        sg.now.detail.form=(SG_LIFT<<2)|3;
    }
    if(sg.cued) sg.cued=1;
    if(!sg.tape.round) sg.tape.round=1;
    sg.since=sg.written=256;
    sg.tape.age=16;
    sg.cursor=sg.returning=sg.replan=0;
    sg.holding=sg.hand=sg.finger=0;
    sg.pos=br_step_pos[0]=48;
    sg_forecast(0);
    sg.right=1;
    sg_next_bar();
    sg.pos=sg.size=0;
    for(unsigned p=0;p<4;p++) br_step_pos[p]=0;
    sg_plan();
    sg.dirty=1;
}
/* PLAY, or the first pulse of another machine. */
static void sg_go(int run)
{
    int kept=sg.song==SG_KEPT;
    if(!kept && sg.song) sg_forget();
    sg.song=0;
    if(!kept && !br_playing) { sg_count_in(run); return; }
    sg.performing=kept?SG_PLAYING:SG_COUNTING;
    sg_mix();
    sg.dirty=1;
    if(run) br_playing=1;
}
static void sg_tick(void)
{
    if(!sg.live || !br_playing) return;
    unsigned s=br_step_pos[0]&63u;
    if(s==sg.pos) return;
    if(sg.performing==SG_COUNTING) {
        sg.pos=s;
        sg.dirty=1;
        return;
    }
    if(sg.tape.on) {
        unsigned elapsed=(s-sg.pos)&63;
        sg.since=br_clip(sg.since+elapsed,0,256);
        sg.written=br_clip(sg.written+elapsed,0,256);
        if(!sg.holding) sg.tape.age=br_clip(sg.tape.age+elapsed,0,16);
    }
    sg_measure_gate();
    if((s>>4)!=(sg.pos>>4)) {
        /* Releasing a recalled loop with no live take goes back to
         * counting. A second REC can cue it again without recording
         * the count over the only copy of the loop. */
        if(sg.returning || (!sg.cued && !sg_layers() && sg_opening(sg.now.feel) && sg.ready &&
           sg_opening(sg.next.feel) && sg.next.played==1 && !sg.finger &&
           sg.since>=16 && !sg_keys_held() && sg_attacks()<2)) {
            sg_count_in(1);
            return;
        }
        sg_next_bar();
    }
    sg.pos=s;
    sg_overhear(s);
    if(sg.hand && (sg.finger || sg_keys_held())) sg_make_room();
    else sg_breath();
    if((sg.tape.on || sg.cued || sg_layers()) && (!sg.ready || (sg.hand && sg.finger)))
        sg_plan();
    else if(sg.ready==1 && (sg.tape.on || sg.cued || sg_layers())) sg_forecast(1);
    else if(!sg.ready && (s&15)>=12) sg_plan();
    sg.dirty=1;
}
/* PRESETS and ALGORITHM bring the playing lane's shelf up from the bottom
 * edge, over the score. It leaves 1.5 s after the last turn. The view
 * behind it never moves. Travel is linear here and eased by the display. */
enum { SG_RISE=160, SG_HOLD=1500, SG_FALL=220 };
static int sg_shelves(void)
{
    return sg.shelf && !sg.guide && !sg.pressing && !sg.browse && !sg_panel(sg.page);
}
static unsigned sg_shelf_travel(void)
{
    if(!sg_shelves()) return 0;
    unsigned idle=fm1_ms-sg.shelf_touch;
    if(idle<SG_HOLD) return br_clip(fm1_ms-sg.shelf_since,0,SG_RISE);
    unsigned down=(idle-SG_HOLD)*SG_RISE/SG_FALL;
    return down<SG_RISE?SG_RISE-down:0;
}
static void sg_raise_shelf(void)
{
    unsigned at=sg_shelf_travel();
    sg.shelf=1;
    sg.shelf_touch=fm1_ms;
    sg.shelf_since=fm1_ms-at;
    sg.dirty=1;
}
/* The place on screen. ENV can look at another one before travelling. */
static unsigned sg_view(void)
{
    return sg.browse?sg.browse-1u:sg.dial.scene;
}
static unsigned sg_instrument(void)
{
    unsigned lane=sg_lane();
    return SG_TONES*lane+sg_user.tone[sg_user.selected][lane];
}
static void sg_select_instrument(unsigned id)
{
    unsigned scene=sg_user.selected,old=sg_lane(),lane=id/SG_TONES;
    unsigned choice=id%SG_TONES;
    if(lane!=old) {
        sg_release();
        sg.hand=0;
        sg_user.voice[scene]=(lane+1)%3;
        br_ui.part=lane;
        sg_changed();
    }
    if(sg_pick_sound(scene,lane,choice,&sg.mix[lane])) {
        sg.replan=1;
        sg_mix_parts(1u<<lane);
        sg_changed();
    } else if(sg.black&16u) sg_mix();
    /* The MIDI deck keeps its sockets. Name the sound there instead. */
    if(sg_panel(sg.page)) sg_hint(sg_sound(scene,lane)->bank.name,-1);
    else sg_raise_shelf();
}
static void sg_turn_lane(int delta)
{
    unsigned p=((int)sg_lane()+3+delta%3)%3;
    sg_select_instrument(SG_TONES*p+sg_user.tone[sg_user.selected][p]);
}
static void sg_turn_tone(int delta)
{
    unsigned lane=sg_lane();
    int choice=(sg_user.tone[sg_user.selected][lane]+SG_TONES+delta%SG_TONES)%SG_TONES;
    sg_select_instrument(lane*SG_TONES+choice);
}
/* Transpose at the voice so keys, stored phrases, chord voices and
 * generated notes share one register without changing any note data. */
static void sg_shift_octave(int direction)
{
    unsigned scene=sg_user.selected,lane=sg_lane(),shift=2*lane;
    int old=sg_octave(scene,lane),value=br_clip(old+direction,-1,1);
    if(old!=value) {
        unsigned code=value<0?2:value>0?1:0;
        sg_user.octave[scene]=(sg_user.octave[scene]&~(3u<<shift))|(code<<shift);
        sg_mix();
        sg_changed();
    }
    static char cue[18];
    br_text_copy(cue,sg_sound(scene,lane)->bank.name,sizeof cue);
    br_text_append(cue,value<0?" OCT -1":value>0?" OCT +1":" OCT 0",sizeof cue);
    sg_hint(cue,-1);
}
static void sg_turn_shape(int delta)
{
    int8_t *dial=sg_shape(sg_user.selected,sg_lane());
    int value=br_clip(*dial+delta,-SG_SHAPE,SG_SHAPE);
    if(*dial*value<0) value=0;
    if(*dial!=value) {
        *dial=value;
        sg_mix();
        sg_changed();
    }
    static const char *const cue[]={"BASS CHARACTER","KEYS CHARACTER","LEAD CHARACTER"};
    sg_meter(cue[sg_lane()],SG_CENTRED,value+32);
}
/* PLAY alone starts the beat. With an external clock it joins the next
 * pulse. When transport is also external only Start or Continue can roll. */
static int sg_start(void)
{
    if(sg_user.midi[SG_TRANSPORT]==SG_IN) {
        if(sg.page!=SG_MIDI) sg_hint("WAIT START",-1);
        return 0;
    }
    if(br_midi_clock_enabled) {
        sg_armed=1;
        sg.dirty=1;
        return 1;
    }
    return 1;
}
static void sg_play_line(unsigned n)
{
    sg.returning=0;
    unsigned finger=n+1,lane=sg_lane();
    int pitch=sg_tonic(&sg.dial,lane)+sg_pitch(n);
    if(!br_playing) {
        /* From a stop a key is only itself: heard and sent, never kept.
         * Once PLAY waits for a clock, a key is already the pickup. */
        if(!sg_armed) goto sound;
        if(sg.performing!=SG_PLAYING) sg_count_in(0);
    }
    if(sg.performing==SG_COUNTING) {
        /* Keep the running beat and its fractional phase. A pickup must
         * not retrigger the drum or echo a phrase from the journal. */
        sg.now=(sg_bar){.recipe=sg.dial};
        sg.now.feel=SG_TIME;
        sg.tape.on=0;
        sg.performing=SG_PLAYING;
        sg_mix();
    }
    unsigned step=sg.pos&15;
    int locked=sg_tracks[lane].locked || sg.cued;
    if(locked) {
        /* Borrow the voice, leaving the phrase and the SMM untouched. */
        if(!sg_monitor[lane]) BR_FOREGROUND_MUTATE(br_engine_part_off(lane););
        sg_monitor[lane]=SG_SOLO;
        if(!sg.ready) sg.replan=1;
        goto sound;
    }
    sg_measure_gate();
    unsigned old=sg_kept();
    sg_track *t=&sg_tracks[lane];
    int reset=!sg.tape.on || lane!=old || t->cleared;
    int start=reset || sg.tape.age>=3 || sg.undo!=lane+1;
    if(start) sg_checkpoint(lane+1);
    if(!reset && sg.take.count) {
        unsigned span=16*sg_phrase_bars();
        const sg_hit *last=sg.take.hit+sg.take.count-1;
        /* A pulse or run still on its first traversal may keep going.
         * A later punch, regardless of length, edits the existing loop. */
        int pulse=sg.take.count>1 && sg.since<=16 && sg.since==last->step-last[-1].step;
        int through=span<256 && sg.written>=span && sg.written<span+4 && (sg.tape.age<=4 || pulse);
        reset=(sg.written>=span && !through) || (t->count && sg.tape.age>=16 && !pulse);
        if(!reset) {
            if(!t->count && sg.take.count==SG_STRIKES) sg_copy_track(lane);
            if(t->count && through && t->bars<16) sg_extend(t);
            if(through || (!t->count && sg.tape.round)) {
                /* Cancel the remaining forecast of the premature repeat. */
                for(unsigned i=sg.pos+1;i<=(sg.pos|15u);i++) {
                    br_part[lane].step[i]=0;
                    sg.now.gate[i&15]=0;
                    sg.now.pitch[i&15]=sg_performance(lane,0);
                }
            }
        }
    }
    if(reset) {
        if(lane!=old && sg.tape.on && sg.take.count) sg_copy_track(old);
        sg_copy_track(lane);
        t->cleared=0;
        sg.hand=0;
        memset(&sg.tape,0,sizeof sg.tape);
        memset(&sg.take,0,sizeof sg.take);
        memset(sg_extra(),0,SG_STRIKES);
        memset(sg.phase,0,sizeof sg.phase);
        sg_user.kept[sg_user.selected]=sg_user.voice[sg_user.selected];
        sg.tape.on=1;
    }
    if(!sg.hand) {
        sg.hand=1;
        if(sg.now.played==2 && sg_opening(sg.now.feel)) {
            for(unsigned at=(sg.pos|3u)+1;at<(sg.pos&48)+16;at+=4)
                br_part[3].step[at]=4;
        }
        if(!sg.now.played) memset(sg.now.pitch,SG_BAND_STEP,16);
        sg.now.played=1;
        /* Keep BPM and transport visible while playing on GLO. */
        if((!sg.cue || sg.meter<0) && (sg.page==SG_MIX || sg.page==SG_FX))
            sg_hint(sg_sound(sg.dial.scene,lane)->bank.name,-1);
        if(br_playing) BR_FOREGROUND_MUTATE(br_engine_part_off(lane););
    }
    sg_strike(step,n);
    if(sg_tracks[lane].count) {
        sg_insert(lane,pitch,step,sg.take.hit[sg.take.count-1].phase,start);
        sg_monitor[lane]=SG_SOLO;
    }
    sg.finger=finger;
    sg.onset=step;
    sg.touched=1;
    sg.now.fresh|=1u<<step;
    sg.now.pitch[step]=sg_performance(lane,pitch);
    sg.now.gate[step]=1;
    /* The last beat of a bar goes through sg_plan, including late edits.
     * The other three can answer on the next quarter without waiting. */
    if(sg_opening(sg.now.feel) && step<12) {
        unsigned beat=(sg.pos|3u)+1;
        BR_FOREGROUND_MUTATE(
            if(!br_playing || (br_step_pos[0]>>2)==(sg.pos>>2))
                sg_count_beat(sg.now.scene,beat,1);
        );
    }
    sg_make_room();
sound:
    sg.note[n]=pitch;
    BR_FOREGROUND_MUTATE(
        br_engine_note_on_tagged(lane,pitch,sg_play_velocity(sg.now.scene,lane),finger);
    );
}
/* Clock and transport are the only musical inputs. Maintenance SysEx
 * is handled separately by the platform, before this queue. */
static void sg_midi_dispatch(uint8_t status,uint8_t key,uint8_t velocity)
{
    (void)key; (void)velocity;
#if defined(FM1_DEVICE) || defined(SIGNE_FAST_HOST)
    if(sg_audition) return;
#endif
    int control=sg_user.midi[SG_TRANSPORT]==SG_IN;
    /* The band has no DAW timeline. In particular a song-position
     * pointer before Continue must neither cancel nor restart a phrase. */
    if(status!=0xf8 && (!control || (status!=0xfa && status!=0xfb && status!=0xfc))) return;
    if(sg.stopping && status!=0xf8 && status!=0xfc) return;
    if(status==0xf8) {
        if(!br_midi_clock_enabled) return;
        ++sg_received[0];
    } else ++sg_received[1];
#if defined(BR_MIDI_CLOCK) && BR_MIDI_CLOCK
    if(br_midi_clock_enabled) {
#ifdef FM1_DEVICE
        uint32_t generation=midi_last_generation;
#else
        uint32_t generation=br_midi_clock_generation;
#endif
        /* In clock-only mode external Start/Stop never reach this point.
         * Pair our own Start with the incoming pulse, even the first one
         * after silence. Remapping a previous pulse through a later DMA
         * anchor can put that old timestamp a sample out of order. */
        if(sg_armed && !control && status==0xf8 && generation==br_midi_clock_generation) {
            sg_armed=0;
            br_engine_clock_midi_event(0xfa,midi_last_timestamp,generation);
        }
        br_engine_clock_midi_event(status,midi_last_timestamp,generation);
        return;
    }
#endif
    if(control && status!=0xf8) br_engine_midi_transport(status);
}
static void sg_keys(unsigned down,unsigned keys)
{
    /* Commit an ending after the handover. A recognition on beat one
     * can revise the forecasts but cannot invalidate the live repeat. */
    sg_gather(0);
    static const char *const names[]={"NO BASS","NO KEYS","NO LEAD","NO KIT","LIFT","ECHO","LONG ECHO","SHADE","SUN","FLICKER","CHOP"};
    unsigned mask=0;
    for(unsigned k=0;k<27;k++) {
        unsigned bit=1u<<k, n=br_key_place(k);
        if(br_black_key(k)) {
            if(keys&bit) mask|=1u<<n;
            if((down&bit) && (!sg.cue || sg.meter<0))
                sg_hint(names[n],-1);
        } else {
            if(!(down&bit) && ((keys&bit) || !sg.note[n])) continue;
#ifdef BR_NOTE_NOW
            br_note_played(BR_NOTE_KEY_TICK(k),BR_NOTE_NOW());
#endif
            if(!(keys&bit) && sg.note[n]) sg_note_off(n);
            if((down&bit) && sg.live) sg_play_line(n);
#ifdef BR_NOTE_NOW
            br_note_played_end();
#endif
        }
    }
    sg_rejoin();
    if(sg.replan && sg.song==SG_KEPT) sg_rewind();
    if(sg.replan && sg.performing==SG_PLAYING && br_playing &&
       (br_step_pos[0]>>4)==(sg.pos>>4)) {
        sg.replan=0;
        sg_pickup();
        sg_plan();
    }
    if(sg.black!=mask) { sg.black=mask; sg_mix(); sg.dirty=1; }
}
static void sg_keep_part(void)
{
    if(sg.clearing>3) { sg.cue=0; sg.dirty=1; }
    sg.clearing=0;
}
static const char sg_reset_cue[]="RESET NOTES";
static void sg_cancel_edit(void)
{
    if(sg.cue==sg_reset_cue) { sg.cue=0; sg.dirty=1; }
    sg.editing=0;
}
static int sg_turn(unsigned k)
{
    int d=fm1_enc_take(k);
    if(d) {
        sg.motion[k]+=d; sg.dirty=1; sg_cancel_edit();
        if(sg_cover) sg_repaint();
        if(sg.clearing) sg_keep_part();
    }
    return d;
}
static const char *sg_root(void) { return sg_note_name(sg_scale_root()); }
static void sg_home(void)
{
    sg.page=sg.guide=sg.editing=sg.browse=sg.shelf=0;
    sg.cue=0;
    /* Every page opens with the names of its knobs. */
    sg.names=(fm1_ms+SG_NAMES)|1;
    sg_repaint();
}
/* HOME on HOME has nowhere to go. A whole new picture for every press
 * would never finish under a quick thumb. Clear the label, let the shelf
 * slide away from where it is and leave the room alone. */
static void sg_home_key(void)
{
    if(sg.page || sg.guide || sg.browse) { sg_home(); return; }
    sg.editing=0;
    sg.cue=0;
    sg.dirty=1;
    if(sg_shelves() && fm1_ms-sg.shelf_touch<SG_HOLD)
        sg.shelf_touch=fm1_ms-SG_HOLD-(SG_RISE-sg_shelf_travel())*SG_FALL/SG_RISE;
}
static void sg_stop(void)
{
    /* A Start can still be waiting for its first clock while the
     * sequencer is stopped. Cancel it on the same ordered audio queue. */
    sg_armed=0;
    if(br_midi_clock_enabled && !br_playing) br_engine_midi_transport(0xFCu);
    if(!br_playing && !sg.pressing && !sg.cued && !sg.performing) return;
    if(!br_stop_for_storage()) { sg_hint("STOP MIDI CLOCK",-1); return; }
    sg_release();
    sg_sync();
    sg.black=0;
    if(sg.pressing && (!sg_current()->count || sg.restored)) {
        if(!sg_prepare()) sg_store.recall=SG_LOAD;
    } else {
        /* Drop pending events in order, keep the tails of the voices
         * and effects. A new note can follow in the very next scan. */
        BR_FOREGROUND_MUTATE(br_engine_all_off(););
        br_step_metadata_clear();
        sg_armed=0;
        if(sg.performing==SG_PLAYING) sg.song=SG_KEPT;
        sg.performing=SG_STOPPED;
        if(sg.song==SG_KEPT) sg_rewind();
        else if(!sg.song) { sg_empty(); sg_standby(); }
        sg_publish_filter(sg_filter());
        sg_mix();
    }
    sg_repaint();
}
static void sg_scene(int d)
{
    if(!(d%4)) return;
    int counting=br_playing && !sg_external();
    unsigned scene=(sg.dial.scene+4+d%4)%4;
    if(!br_stop_for_storage()) { sg_hint("STOP MIDI CLOCK",-1); return; }
    sg_release();
    sg_sync();
    sg.black=0;
    sg_drop_tracks();
    sg_enter_place(scene);
    sg_recall();
    sg_repaint();
    sg_changed();
    if(!sg_prepare_place(counting)) { sg_store.recall=counting?SG_LOAD_BEAT:SG_LOAD; sg_hint("BUSY",-1); return; }
    if(counting) sg_count_in(1);
    sg_hint(sg_records[sg.dial.scene].name,-1);
}
static void sg_midi_turn(unsigned k,int delta)
{
    uint8_t *v=&sg_user.midi[k];
    int next=br_clip(*v+delta,0,sg_midi_max(k));
    if(*v==next) return;
    /* Switching clock domains or handing transport to another machine
     * ends the old performance. Sending alone never interrupts a bar. */
    int switch_source=k>=SG_CLOCK && (next==SG_IN || *v==SG_IN);
    if(switch_source) sg_stop();
    *v=next;
    BR_FOREGROUND_MUTATE(sg_routes(););
    if(switch_source && !br_playing) sg_standby();
    sg_changed();
    sg.cue=0;
    sg.dirty=1;
}
static void sg_controls_tick(unsigned buttons)
{
    /* SEL on the mixer stays there. HOME leaves. */
    if(sg.page==SG_MIX)buttons&=~(1u<<BTN_SEL);
    if(buttons&((1u<<BTN_SEL)|(1u<<BTN_GLO)|(1u<<BTN_FX)|(1u<<BTN_LFO))) {
        int page=buttons&(1u<<BTN_SEL)?SG_MIX:buttons&(1u<<BTN_GLO)?SG_MIDI:
            buttons&(1u<<BTN_FX)?SG_FX:SG_LFO;
        int close=page==sg.page;
        sg_home();
        if(!close) sg.page=page;
        if(sg.page==SG_LFO) {
            sg_wheel_down=fm1_ms;
            sg_hint("TREMOLO",-1);
        }
    }
    int reprint=0;
    if(sg.cued && (buttons&((1u<<BTN_ARP)|(1u<<BTN_SAVE)))) sg_hint("REC TO RELEASE",-1);
    else if(buttons&(1u<<BTN_ARP)) sg_undo();
    int lane=sg_turn(ENC_PRESETS);
    if(lane) sg_turn_lane(lane);
    int tone=sg_turn(ENC_ALGORITHM);
    if(tone) sg_turn_tone(tone);
    int select=sg_turn(ENC_SELECT);
    if(select) {
        if(sg.page==SG_FX) sg_filter_turn(select);
        else if(sg.page==SG_MIX) sg_level_turn(select);
        else if(sg.page==SG_HOME) sg_turn_shape(select);
        else sg_turn_lane(select);
    }
    int octave=(int)((buttons>>BTN_OCT_UP)&1u)-(int)((buttons>>BTN_OCT_DOWN)&1u);
    if(octave) sg_shift_octave(octave);
    if(!sg.cued && (buttons&(1u<<BTN_SAVE))) sg_lock();
    for(unsigned k=0;k<4;k++) {
        int d=sg_turn(ENC_KNOB1+k);
        if(!d) continue;
        uint8_t *v=sg_control(sg.page,k);
        if(sg.page==SG_EDIT) {
            static char key[8];
            if(k>1) continue;
            unsigned last=k?SG_SCALE_COUNT-1:SG_KEYS-1,now=br_clip(*v+d,0,last);
            if(now!=*v) { *v=now; sg_keep_scale(); }
            br_text_copy(key,"KEY ",sizeof key);
            br_text_append(key,sg_root(),sizeof key);
            sg_meter(k?sg_scales[now].name:key,-1,now*64/last);
            continue;
        }
        if(sg.page==SG_MIDI) {
            static char route[24];
            sg_midi_turn(k,d);
            br_text_copy(route,sg_label(SG_MIDI,k),sizeof route);
            br_text_append(route," ",sizeof route);
            br_text_append(route,sg_midi_name(k,*v),sizeof route);
            sg_meter(route,-1,*v*64/sg_midi_max(k));
            continue;
        }
        if(sg.page==SG_LFO) {
            static const char *const rate[]={"1/1","1/2","1/4","1/4 T","1/8","1/8 T","1/16"};
            *v=k?br_clip(*v+4*d,0,127):br_clip(*v+d,0,6);
            sg_meter(k?sg_label(SG_LFO,k):rate[*v],k?*v:-1,k?(*v+1)/2:*v*64/6);
            continue;
        }
        if(v==&sg.tempo) {
            if(br_midi_clock_enabled) {
                int bpm=br_midi_clock_active?(int)br_midi_clock_bpm:-1;
                sg_meter("CLOCK IN",bpm,br_clip(bpm-60,0,160)*64/160);
                continue;
            }
            *v=br_clip(*v+d,60,220);
        } else *v=br_clip(*v+3*d,0,127);
        if(sg.page==SG_MIX && k<3) {
            unsigned p=k,s=sg.dial.scene;
            sg_saved.level[s][3*p+sg_user.tone[s][p]]=*v==92?0:*v+1;
            sg_changed();
        }
        if(!sg.page && (k==1 || k==2)) reprint=1;
        if(v==&sg.tempo)sg_meter("BPM",*v,(*v-60)*64/160);
        else sg_meter(sg_label(sg.page,k),-1,(*v+1)/2);
        /* HOME shows them when it opens, not on a turn. */
        if(sg.page) sg.names=sg.until=(fm1_ms+SG_NAMES)|1;
        sg_mix();
    }
    /* Reconsider the two waiting bars together after a control change. */
    if(reprint && sg.ready) {
        if(!br_playing) sg.replan=1;
        else if((br_step_pos[0]>>4)==(sg.pos>>4)) sg_plan();
    }
}
/* ENV opens the four places. KNOB 1 or SELECT moves the highlight and
 * ENV travels there. The band stays where it is until then. HOME leaves. */
static unsigned sg_places(unsigned buttons)
{
    if(buttons&(1u<<BTN_ENV)) {
        int open=!sg.browse,move=open?0:(int)sg.browse-1-(int)sg.dial.scene;
        sg_home();
        if(open) sg.browse=1+sg.dial.scene;
        else if(move) sg_scene(move);
    }
    if(sg.browse) {
        int d=sg_turn(ENC_KNOB1)+sg_turn(ENC_SELECT);
        unsigned at=br_clip((int)sg.browse-1+d,0,SG_SCENES-1)+1;
        if(at!=sg.browse) {
            /* Do not finish a window that nobody stopped at. */
            sg.browse=at;
            if(sg.strip)sg_repaint();
            sg.dirty=1;
        }
        for(unsigned k=0;k<7;k++) (void)fm1_enc_take(k);
    }
    return buttons&~(1u<<BTN_ENV);
}
#include "signe_press.h"
#include "signe_art.h"
#ifdef SA_RETAINED
#include "signe_trial.h"
#endif
/* HOME owns the whole scan, before storage, transport or page dispatch.
 * Accept both a short edge between scans and the physical button level.
 * The guide exists only while the button is down. No timeout or second
 * gesture is needed to get out of a view, even after a project restore. */
enum { SG_GUIDE_MS=500 };
static void sg_home_input(unsigned pressed,unsigned keys)
{
    if(pressed) {
        sg_home_key();
        sg.home_since=fm1_ms;
    }
    int peek=sg.buttons==(1u<<BTN_HOME) && fm1_ms-sg.home_since>=SG_GUIDE_MS;
    if(sg.guide!=peek) { sg.guide=peek; sg_repaint(); }
    /* Never reinterpret the last turn on a page as a HOME edit.
     * Playback and key releases still run during a long look at the guide. */
    for(unsigned k=0;k<7;k++) (void)fm1_enc_take(k);
    sg_tick();
    if(!sg.pressing) sg_keys(0,keys);
}
/* A tap of EDIT opens its page or closes it, also while playing. Only an
 * uninterrupted hold at rest clears the notes in this place. */
enum { SG_EDIT_HINT=450, SG_EDIT_MS=2000 };
static unsigned sg_edit(unsigned buttons,unsigned held,unsigned keys)
{
    const unsigned edit=1u<<BTN_EDIT;
    if(buttons&edit) { sg.editing=1; sg.hold_since=fm1_ms; }
    unsigned elapsed=fm1_ms-sg.hold_since;
    if((buttons|held)&~edit) sg_cancel_edit();
    else if(sg.editing && !(held&edit)) {
        int tap=elapsed<SG_EDIT_HINT,open=sg.page!=SG_EDIT;
        sg_cancel_edit();
        if(tap && sg.live && !sg.pressing) {
            sg_home();
            if(open) sg.page=SG_EDIT;
        }
    } else if(sg.editing && (br_playing || keys || sg_armed || sg.browse ||
                              !sg.live || sg.pressing || sg_store.recall)) {
        sg_cancel_edit();
        sg.editing=3; /* A tap may still open EDIT, but this hold can never reset. */
    } else if(sg.editing && sg.editing!=3 && elapsed>=SG_EDIT_HINT) {
        int progress=br_clip((elapsed-SG_EDIT_HINT)*64/(SG_EDIT_MS-SG_EDIT_HINT),0,64);
        sg.editing=2;
        if(sg.cue!=sg_reset_cue || sg.meter!=progress) sg_meter(sg_reset_cue,-1,progress);
    }
    return buttons&~edit;
}
/* Examine turns before committing a reset, even on the last scan. */
static void sg_finish_edit(void)
{
    if(sg.editing!=2 || fm1_ms-sg.hold_since<SG_EDIT_MS || br_playing) return;
    sg_cancel_edit();
    sg_release();
    sg_sync();
    sg_drop_tracks();
    sg_clear_notes(sg_user.selected);
    /* A busy engine can defer preparation to a later scan. A pending
     * edit must never write the old line back while we wait. */
    sg_forget();
    sg_load_line(sg_current());
    sg_changed();
    sg_home();
    if(!sg_prepare()) sg_store.recall=SG_LOAD;
    sg_hint("NOTES RESET",-1);
}
/* A tap of SEQ shows or hides the roll. Holding it alone counts down on
 * screen and clears this part, or the whole song while it is stopped.
 * Anything else the player touches ends the count. A count that has
 * begun no longer toggles the roll. */
enum { SG_CLEAR_TAP=300, SG_CLEAR_MS=3000 };
static unsigned sg_seq(unsigned buttons,unsigned held,unsigned keys)
{
    static const char *const part[]={"CLEAR BASS","CLEAR KEYS","CLEAR LEAD","CLEAR SONG"};
    const unsigned seq=1u<<BTN_SEQ;
    unsigned lane=sg_lane();
    if(buttons&seq) { sg.clearing=1+lane; sg.hold_since=fm1_ms; }
    if(sg.clearing) {
        unsigned elapsed=fm1_ms-sg.hold_since;
        /* ENV has no room for the count, so nothing is cleared there. */
        if(!(held&seq) || ((buttons|held)&~seq) || keys || sg.browse || (sg.clearing&3)!=1+lane) {
            if(sg.clearing<4 && !((buttons|held)&((1u<<BTN_HOME)|(1u<<BTN_PLAY)))) {
                sg.hidden=!sg.hidden; sg.dirty=1;
            }
            sg_keep_part();
        } else if(elapsed>=SG_CLEAR_TAP) {
            sg.clearing|=4;
            const char *refused=sg_part_refused(),*what=part[br_playing?lane:3];
            int left=(SG_CLEAR_MS+999-elapsed)/1000;
            if(refused || elapsed>=SG_CLEAR_MS) {
                sg.clearing=0;
                if(refused) sg_hint(refused,-1);
                else sg_clear_part();
            } else if(sg.cue!=what || sg.amount!=left) sg_hint(what,left);
        }
    }
    return buttons&~seq;
}
static void sg_input(unsigned buttons,unsigned keys,unsigned down)
{
#ifdef SA_RETAINED
    if(sg_audition) {
        if(sg_audition_tick(buttons|keys|down|fm1_in.buttons))goto indicators;
        if(buttons&(1u<<BTN_PLAY))return;
    }
#endif
    const unsigned home=1u<<BTN_HOME;
    unsigned previous=sg.buttons;
    unsigned held=fm1_in.buttons;
    /* External Stop retains the line and the engine's pause position.
     * Continue can then resume a held phrase at the original step. */
    if(!br_playing && sg.performing && !sg_external()) sg_stop();
    if(br_playing && sg.live && !sg.performing && sg_external()) {
        sg_go(0);
    }
    if(sg_store.recall && !br_playing) {
        int counting=sg_store.recall==SG_LOAD_BEAT;
        if(sg_prepare()) {
            if(counting) sg_count_in(1);
        } else if(buttons || down) sg_hint("BUSY",-1);
    }
    if(sg.keys!=keys || previous!=held || buttons || down) { sg.dirty=1; sg.stamp-=4; }
    if(sg_cover && (keys | held | buttons | down)) sg_repaint();
    sg.flashes|=down; sg.taps|=buttons;
    sg.keys=keys; sg.buttons=held;
    if(!sg.live && !sg.pressing && (br_playing || (sg.restored && !sg_store.recall))) sg_pressing();
    if(sg.live && !sg.pressing) buttons=sg_seq(buttons,held,keys|down);
    else sg.clearing=0;
    /* STOP wins even over HOME, a loop, or a note arriving in the
     * same scan. Releasing it never retriggers a key still held. */
    sg.stopping=!!((buttons|held)&(1u<<BTN_PLAY));
    if(sg.stopping) {
        if(sg_store.recall) sg_store.recall=SG_LOAD;
        else if((buttons | (held&~previous))&(1u<<BTN_PLAY)) {
            /* Keys already down ring on into the count, and a cued loop waits
             * there for its lead-in. */
            if(!br_playing && sg.live && !down && (buttons|held)==(1u<<BTN_PLAY)) {
                if(sg_armed || !sg_start()) sg_stop();
                else sg_go(!br_midi_clock_enabled);
            }
            else sg_stop();
        }
        sg_cancel_edit();
        if((buttons|held)&home) sg_home_key();
        for(unsigned k=0;k<7;k++) (void)fm1_enc_take(k);
    }
    else if(((buttons|held)&home) || sg.guide) {
        sg_home_input((buttons&home) || ((held&home) && !(previous&home)),keys);
    }
    else {
        buttons=sg_places(buttons);
        buttons=sg_edit(buttons,held,keys|down);
        if(sg.pressing) sg_press_input(buttons,down);
        else {
            if(sg.song==SG_CLEARED && (buttons&((1u<<BTN_REC)|(1u<<BTN_SAVE)))) sg_forget();
            if(buttons&(1u<<BTN_REC)) {
                if(sg.cued || sg.returning || ((!br_playing || sg.performing==SG_COUNTING) && sg_current()->count)) {
                    sg.cued=!sg.cued;
                    sg.returning=!sg.cued && sg.performing==SG_PLAYING && !sg.tape.on && !sg_layers();
                    sg.replan=1;
                    sg_hint(sg.cued?"LOOP CUED":"LIVE",-1);
                } else if(br_playing && sg.performing==SG_PLAYING) {
                    if(!sg_capture()) sg_hint("BUSY",-1);
                } else sg_hint(br_playing?"PLAY WHITE KEYS":"PRESS PLAY",-1);
            }
            if(!sg.pressing && sg.live) {
                sg_controls_tick(buttons);
                sg_finish_edit();
                if(sg.dirty) sg_sync();
                sg_tick();
                sg_keys(down,keys);
            }
        }
    }
    if(sg.page==SG_LFO && (previous&~held&(1u<<BTN_LFO)) && fm1_ms-sg_wheel_down>=300)
        sg_home();
    if(buttons || down || sg.changed || sg.guide || (held&home)) sg_sync();
#ifdef SA_RETAINED
indicators:
#endif
    sg_shutter=sg.page==SG_LFO && sg.live?
        sg_pulses[sg_wheel[0]] | (sg_wheel[1]<<8) | (sg_wheel[2]<<15) |
        (sg_wheel[3]<<23) | (sg_lane()<<30) : 0;
    /* A key or button lights at once. Everything else can wait 4 ms. */
    if(fm1_ms-sg.stamp<4) return;
    sg.stamp=fm1_ms;
    int octave=sg.pressing?0:sg_octave(sg_user.selected,sg_lane());
    for(unsigned k=0;k<14;k++) fm1_led_level(k,
        (k==BTN_OCT_UP && octave>0) || (k==BTN_OCT_DOWN && octave<0) ||
        (k==BTN_HOME && !sg.page && !sg.browse) ||
        (k==BTN_PLAY && br_playing) ||
        (k==BTN_SEL && sg.page==SG_MIX) || (k==BTN_GLO && sg.page==SG_MIDI) ||
        (k==BTN_FX && sg.page==SG_FX) || (k==BTN_LFO && sg.page==SG_LFO) ||
        (k==BTN_EDIT && sg.page==SG_EDIT) ||
        (k==BTN_ENV && sg.browse) ||
        (k==BTN_SAVE && !sg.pressing && sg_tracks[sg_lane()].locked) ||
        (k==BTN_ARP && sg_undo_ready()) ||
        (k==BTN_SEQ && !sg.pressing && !sg.hidden) ||
        (k==BTN_REC && (sg.pressing || sg.cued)) ? FM1_LED_BRIGHT:
        k==BTN_ARP ||
        (sg.pressing && (k==BTN_SAVE || k==BTN_SEL))?FM1_LED_OFF:FM1_LED_DIM);
    /* While stopped the lock key breathes until the tails have
     * cleared and the complete journal has been read back. */
    if(!br_playing && sg_store.changed && !sg_store.blocked)
        fm1_led_level(BTN_SAVE,(fm1_ms&128)?FM1_LED_BRIGHT:FM1_LED_OFF);
    fm1_led_level(FM1_LED_PLAY_GREEN,FM1_LED_OFF);
    unsigned lamp=sg_lamp();
    for(unsigned k=0;k<27;k++) {
        unsigned n=br_key_place(k);
        fm1_led_level(KEY_LED(k),(keys>>k)&1?FM1_LED_BRIGHT:br_black_key(k)?FM1_LED_DIM:
            lamp?(n+1==lamp?FM1_LED_BRIGHT:FM1_LED_DIM):n%7==0?FM1_LED_BRIGHT:FM1_LED_DIM);
    }
}
