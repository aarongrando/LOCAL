/* SPDX-License-Identifier: GPL-3.0-only */
/* One musical state. Fields are bytes except the extended note words, journal header
 * and commit word (little endian). Never persist transport or held keys. */
/* Format 1 leaves exactly two bytes per step of a recorded loop.
 * Untimed bars keep the original pitch/gate encoding. Timed bars store
 * a part and white key (6 bits), delay (4) and gate (6). Preserve every
 * short gate and use progressively wider intervals for long sustains.
 * The independent playing history keeps the full eight-bit gate.
 * The five unused bits in played preserve the rhythm section's reply. */
typedef struct {
    sg_recipe recipe;
    uint8_t played, pitch[16], gate[16];
} sg_clip;
enum { SG_TIMED=128 };
static unsigned sg_gate_code(unsigned v)
{
    if(v<=32) return v;
    if(v<=64) return 32+(v-32+1)/2;
    if(v<=128) return 48+(v-64+4)/8;
    return 56+(v-128+9)/18;
}
static unsigned sg_gate_time(unsigned code)
{
    if(code<=32) return code;
    if(code<=48) return 32+2*(code-32);
    if(code<=56) return 64+8*(code-48);
    return 128+18*(code-56);
}
/* The paired page holds the extra fields. The body keeps its format 1 offset. */
static void sg_pack_bar(sg_clip *out,sg_detail *detail,const sg_bar *b)
{
    *detail=b->detail;
    /* Invert the high accent bit for Porter and Undercity on disk. A clear bit preserves the
     * walking bass or four-on-the-floor score on playback. */
    if(b->scene==SG_PORTER || b->scene==SG_TRAIN) detail->tail.accent^=SG_LEGACY;
    out->recipe=b->recipe;
    out->played=b->played|(b->feel<<2);
    for(unsigned i=0;i<16;i++) if(b->played && b->phase[i]) out->played|=SG_TIMED;
    if(!(out->played&SG_TIMED)) {
        memcpy(out->pitch,b->pitch,16);
        memcpy(out->gate,b->gate,16);
        return;
    }
    for(unsigned i=0;i<16;i++) {
        unsigned raw=b->pitch[i],lane=sg_performer(raw),key=0;
        if(raw!=SG_BAND_STEP) {
            key=1+17*lane; /* First code on each part is its rest. */
            int tonic=sg_tonic(&b->recipe,lane);
            for(unsigned k=0;k<16;k++)
                if(sg_performance(lane,tonic+sg_pitch(k))==raw) { key+=k+1; break; }
        }
        out->pitch[i]=key|((b->phase[i]&3)<<6);
        out->gate[i]=sg_gate_code(b->gate[i])|((b->phase[i]>>2)<<6);
    }
}
static sg_bar sg_unpack_bar(const sg_clip *in,sg_detail detail)
{
    if(in->recipe.scene==SG_PORTER || in->recipe.scene==SG_TRAIN) detail.tail.accent^=SG_LEGACY;
    sg_bar b={.recipe=in->recipe,.played=in->played&3,.feel=(in->played>>2)&31,.detail=detail};
    if(!(in->played&SG_TIMED)) {
        memcpy(b.pitch,in->pitch,16);
        memcpy(b.gate,in->gate,16);
        return b;
    }
    for(unsigned i=0;i<16;i++) {
        unsigned key=in->pitch[i]&63;
        if(!key || key>51) { b.pitch[i]=SG_BAND_STEP; continue; }
        unsigned lane=(key-1)/17,degree=(key-1)%17;
        int note=degree?sg_tonic(&b.recipe,lane)+sg_pitch(degree-1):0;
        b.pitch[i]=sg_performance(lane,note);
        b.gate[i]=sg_gate_time(in->gate[i]&63);
        b.phase[i]=(in->pitch[i]>>6)|((in->gate[i]>>6)<<2);
    }
    return b;
}
typedef struct {
    sg_recipe dial, held; /* Held-bar fields have fixed offsets. See signe_tuning.h. */
    uint8_t mix[4], space[3], local, tempo, variant, repeat;
    sg_line line;
    uint8_t count;
    sg_clip loop[SG_BARS];
} sg_place_state;
typedef struct {
    sg_place_state place[SG_SCENES];
    uint8_t selected;
    /* Format 1 reserves four bytes. Zero means OPEN. */
    int8_t filter_offset[SG_SCENES];
    /* Zero selects Lead. A knob movement alone cannot move a kept phrase. */
    uint8_t voice[SG_SCENES], kept[SG_SCENES];
    /* Twelve sound selectors. Zero recalls the default sound for each part, including in
     * recorded loops. */
    uint8_t tone[SG_SCENES][3];
    uint8_t phase[SG_SCENES][8]; /* Two strikes per byte, zero for unshifted lines. */
    uint8_t octave[SG_SCENES]; /* One up bit and one down bit per part. */
    /* The first page is present on every save. Its old MIDI marker
     * was zero before routing, one after routing. Two also remembers
     * that the opening sounds have been set. */
    uint8_t midi[4], setup;
} sg_state;
static sg_state sg_user;
enum { SG_NOTES_OUT, SG_KIT_OUT, SG_CLOCK, SG_TRANSPORT };
enum { SG_IN, SG_OFF, SG_OUT };
static int sg_external(void)
{
    return sg_user.midi[SG_CLOCK]==SG_IN || sg_user.midi[SG_TRANSPORT]==SG_IN;
}
static unsigned sg_midi_max(unsigned k) { return !k?3:k==SG_KIT_OUT?1:2; }
/* Keep raw strikes at fixed byte offsets. One bit per strike in the second page records
 * whether the audible accent differs from the score. */
/* Three white keys and their two intervals. A zero first distance means no shared line. */
typedef struct { uint8_t note[3],gap[2]; } sg_idea;
enum { SG_THEMES=4 };
typedef struct { sg_idea head; uint8_t fourth, weight; } sg_theme;
typedef struct {
    sg_phrase phrase[SG_SCENES];
    uint8_t accents[SG_SCENES][4];
    sg_idea idea[SG_SCENES];
    /* A zero extension preserves the 255-unit sustain length. */
    uint8_t extra[SG_SCENES][SG_STRIKES];
    struct { uint8_t form,extra; } detail[SG_SCENES][SG_BARS];
    /* Keep the tail after the detail pairs to preserve all journal offsets. */
    sg_tail tail[SG_SCENES][SG_BARS];
    sg_theme bank[SG_SCENES][SG_THEMES];
    /* Format 1 zero-filled tail. Cast 0 plays the original arrangement.
     * A remembered level is one plus the setting, so mute is distinct
     * from a patch whose fader has never been moved. */
    uint8_t cast[SG_SCENES][SG_BARS], level[SG_SCENES][9];
    /* Store both forecast bass rhythms before playback. A zero recalls the recorded part
     * without resampling. */
    uint8_t bass[SG_SCENES][SG_BARS];
    /* Zero is the dry detent. */
    int8_t shape[SG_SCENES][9];
    /* Two bits per figure. The longest syllable carries the accent. Zero emphasizes the
     * downbeat. */
    uint8_t stress[SG_SCENES];
    /* Store the ambience offset as an XOR with the resting level. */
    uint8_t ambience; /* Reserved global trim. */
    uint8_t attenuation; /* Zero means full instrument level. */
} sg_history;
_Static_assert(__builtin_offsetof(sg_history,tail)==716 && __builtin_offsetof(sg_history,bass)==944 &&
               __builtin_offsetof(sg_history,shape)==960 &&
               sizeof(sg_history)<=sizeof(sg_state),
               "Local performance journal");
static sg_history sg_saved
#if defined(FM1_DEVICE)
    __attribute__((section(".pool"),aligned(4)))
#endif
;
static uint8_t *sg_extra(void) { return sg_saved.extra[sg_user.selected]; }
static sg_bar sg_loop(unsigned i)
{
    unsigned s=sg_user.selected;
    sg_detail d={sg_saved.detail[s][i].form,sg_saved.detail[s][i].extra,sg_saved.tail[s][i],
                 sg_saved.cast[s][i],sg_saved.bass[s][i]};
    return sg_unpack_bar(&sg_user.place[s].loop[i],d);
}
static sg_idea *sg_favourite(void) { return &sg_saved.idea[sg_user.selected]; }
static unsigned sg_lane(void) { return (sg_user.voice[sg_user.selected]+2u)%3u; }
static unsigned sg_kept(void) { return (sg_user.kept[sg_user.selected]+2u)%3u; }
static int sg_octave(unsigned scene,unsigned part)
{
    unsigned pair=sg_user.octave[scene]>>(2*part);
    return (int)(pair&1)-(int)((pair>>1)&1);
}
static sg_place_state *sg_current(void) { return &sg_user.place[sg_user.selected]; }

#include "signe_store_format.h"
typedef union {
    uint8_t bytes[SG_ENTRY];
    struct {
        uint32_t magic, format, serial, crc;
        union { sg_state data; sg_history history; };
        uint8_t reserved[SG_ENTRY-20-sizeof(sg_state)];
        uint32_t done;
    };
} sg_entry;
_Static_assert(__builtin_offsetof(sg_state,midi)==997 && sizeof(sg_entry)==SG_ENTRY &&
               __builtin_offsetof(sg_entry,done)==1020,"Local format 1");
static sg_entry sg_io;
enum { SG_LOADED, SG_LOAD, SG_LOAD_BEAT };
static struct {
    uint32_t serial, checksum, edited, quiet;
    uint8_t used, latest, valid, blocked, changed, waiting, recall, armed;
} sg_store;

#include "signe_archive.h"

/* Forget the performance, including the REC copy and the figures the
 * band learned here. Tuning, voices and their individual settings stay. */
static void sg_clear_notes(unsigned i)
{
    sg_archive.take[i]=0;
    for(unsigned p=6*i;p<6*i+6;p++) sg_file_track(p,0,0);
    sg_place_state *p=&sg_user.place[i];
    p->line=(sg_line){0};
    p->count=0;
    memset(p->loop,0,sizeof p->loop);
    sg_user.kept[i]=0;
    memset(sg_user.phase[i],0,sizeof sg_user.phase[i]);
    memset(&sg_saved.phrase[i],0,sizeof sg_saved.phrase[i]);
    memset(sg_saved.accents[i],0,4);
    memset(sg_saved.extra[i],0,SG_STRIKES);
    memset(sg_saved.detail[i],0,sizeof sg_saved.detail[i]);
    memset(sg_saved.tail[i],0,sizeof sg_saved.tail[i]);
    memset(sg_saved.bank[i],0,sizeof sg_saved.bank[i]);
    sg_saved.stress[i]=0;
    memset(sg_saved.cast[i],0,sizeof sg_saved.cast[i]);
    memset(sg_saved.bass[i],0,sizeof sg_saved.bass[i]);
    sg_saved.idea[i]=(sg_idea){0};
}
static void sg_defaults(unsigned i)
{
    sg_place_state *p=&sg_user.place[i];
    memset(p,0,sizeof *p);
    sg_clear_notes(i);
    memset(sg_saved.level[i],0,sizeof sg_saved.level[i]);
    memset(sg_saved.shape[i],0,sizeof sg_saved.shape[i]);
    p->dial=(sg_recipe){.scene=i,.weight=72,.drift=37,.key=6};
    sg_pattern(&p->dial,0);
    memset(sg_user.tone[i],0,sizeof sg_user.tone[i]);
    sg_user.filter_offset[i]=0;
    sg_user.octave[i]=0;
    sg_user.voice[i]=0;
    p->tempo=sg_records[i].tempo;
    p->mix[0]=p->mix[1]=p->mix[2]=92; p->mix[3]=110;
    static const uint8_t sends[SG_SCENES][3]={
        {36,57,9}, {41,68,4}, {33,57,12}, {38,56,12}
    };
    memcpy(p->space,sends[i],sizeof p->space);
}
static void sg_load_line(const sg_place_state *p)
{
    sg.tape=p->line;
    sg.tape.age=16;
    sg.take=sg_saved.phrase[sg_user.selected];
    memcpy(&sg.accents,sg_saved.accents[sg_user.selected],4);
    sg.cursor=sg.changed=sg.replan=0;
    sg.since=256; /* A new performance starts afresh after a restart. */
    for(unsigned i=0;i<8;i++) {
        unsigned pair=sg_user.phase[sg_user.selected][i];
        sg.phase[2*i]=pair&15;
        sg.phase[2*i+1]=pair>>4;
    }
}
static void sg_changed(void);
#include "signe_tuning.h"
static void sg_recall(void)
{
    const sg_place_state *p=sg_current();
    sg.dial=p->dial;
    sg_pattern(&sg.dial,p->variant);
    sg.tempo=p->tempo; sg.variant=p->variant;
    memcpy(sg.mix,p->mix,sizeof sg.mix);
    memcpy(sg.space,p->space,sizeof sg.space);
    sg.reverb=sg_recalled_reverb(p);
    /* A stored zero maps to the patch detent. */
    sg.local[p->dial.scene]=p->local^64;
    sg_recall_scale();
    sg_load_line(p);
}
static void sg_changed(void)
{
    sg_store.changed=1;
    sg_store.edited=fm1_ms;
}
static int sg_diff(const void *a,const void *b,unsigned n)
{
    const uint8_t *x=a,*y=b;
    while(n--) if(*x++!=*y++) return 1;
    return 0;
}
static void sg_sync(void)
{
    sg_place_state *p=sg_current();
    if(sg.pressing || p->dial.scene!=sg.dial.scene) return;
    /* Only an actual strike, gate or undo dirties the line. Borrowing
     * a locked part or starting a cued loop can turn off the working
     * tape without ever changing the last line in the journal. */
    int split=sg.reverb!=sg_recalled_reverb(p) || sg.space[1]!=p->space[1];
    if(!split && !sg_diff(&p->dial,&sg.dial,sizeof p->dial) &&
       !sg_diff(p->mix,sg.mix,sizeof p->mix) && !sg_diff(p->space,sg.space,sizeof p->space) &&
       p->tempo==sg.tempo && p->variant==sg.variant && p->local==(sg.local[sg.dial.scene]^64) &&
       !sg.changed) return;
    p->dial=sg.dial; p->tempo=sg.tempo; p->variant=sg.variant;
    memcpy(p->mix,sg.mix,sizeof sg.mix);
    memcpy(p->space,sg.space,sizeof sg.space);
    if(split) sg_pack_settings();
    p->local=sg.local[sg.dial.scene]^64;
    if(sg.changed) {
        sg.changed=0;
        p->line=sg.tape.on?sg.tape:(sg_line){0};
        sg_saved.phrase[sg_user.selected]=sg.tape.on?sg.take:(sg_phrase){0};
        if(!sg.tape.on) sg.accents=0;
        memcpy(sg_saved.accents[sg_user.selected],&sg.accents,4);
        p->line.round=0;
        for(unsigned i=0;i<8;i++)
            sg_user.phase[sg_user.selected][i]=p->line.on?sg.phase[2*i]|(sg.phase[2*i+1]<<4):0;
    }
    sg_changed();
}

#ifdef SIGNE_HOST
static uint8_t sg_flash[SG_ENTRIES*SG_ENTRY];
static int sg_cut=-1, sg_erase_cut=-1, sg_mark_cut=-1, sg_unread=-1;
static unsigned sg_erase_start;
static unsigned sg_erases;
static int sg_read(unsigned i)
{
    if((int)i==sg_unread) return 0;
    memcpy(sg_io.bytes,sg_flash+i*SG_ENTRY,SG_ENTRY);
    return 1;
}
static int sg_erase(unsigned i)
{
    ++sg_erases;
    if(sg_erase_cut>=0) {
        if(sg_erase_start+(unsigned)sg_erase_cut>4096) return 0;
        memset(sg_flash+i*SG_ENTRY+sg_erase_start,0xff,sg_erase_cut);
        return 0;
    }
    memset(sg_flash+i*SG_ENTRY,0xff,4096);
    return 1;
}
static int sg_write_mark(unsigned i,uint32_t word)
{
    uint8_t *dst=sg_flash+(i+1)*SG_ENTRY-4;
    for(unsigned j=0;j<4;j++) {
        if(!sg_mark_cut) return 0;
        if(sg_mark_cut>0) --sg_mark_cut;
        dst[j]&=(uint8_t)(word>>(j*8));
    }
    return 1;
}
static int sg_program(unsigned i)
{
    uint8_t *dst=sg_flash+i*SG_ENTRY;
    for(unsigned j=0;j<SG_ENTRY;j++) {
        if(sg_cut==0) return 0;
        if(sg_cut>0) --sg_cut;
        if((dst[j]&sg_io.bytes[j])!=sg_io.bytes[j]) return 0;
        dst[j]&=sg_io.bytes[j];
    }
    return 1;
}
static uint32_t sg_crc(const void *data,unsigned n)
{
    uint32_t c=0xffffffffu;
    const uint8_t *b=data;
    while(n--) {
        c^=*b++;
        for(unsigned k=0;k<8;k++) c=(c>>1)^((c&1)?0xedb88320u:0);
    }
    return ~c;
}
#else
_Static_assert(SG_MEMORY_AT>=FL_DATA_LO && SG_MEMORY_AT+SG_ENTRY*SG_ENTRIES==FL_DATA_HI,
               "Local memory must end before update staging");
static int sg_read(unsigned i)
{
    return flash_ok && !st_read(SG_MEMORY_AT+i*SG_ENTRY,sg_io.bytes,SG_ENTRY);
}
static int sg_erase(unsigned i)
{
    uint32_t off=SG_MEMORY_AT+i*SG_ENTRY,took;
    if(!flash_ok || !SG_RANGE_OK(off,4096) || flash_worker_park()) return 0;
    int rc=fl_erase4k(off,&took);
    return !flash_worker_resume() && !rc;
}
static int sg_write_mark(unsigned i,uint32_t word)
{
    uint32_t off=SG_MEMORY_AT+(i+1)*SG_ENTRY-4;
    if(!flash_ok || !SG_RANGE_OK(off,4) || flash_worker_park()) return 0;
    int rc=fl_write(off,(const uint8_t *)&word,4);
    return !flash_worker_resume() && !rc;
}
static int sg_program(unsigned i)
{
    uint32_t off=SG_MEMORY_AT+i*SG_ENTRY;
    if(!flash_ok || !SG_RANGE_OK(off,SG_ENTRY) || flash_worker_park()) return 0;
    int rc=fl_write(off,sg_io.bytes,8);
    /* Publish only after the complete body. Keep the preceding entry
     * in the other sector throughout a rollover. */
    if(!rc) rc=fl_write(off+8,sg_io.bytes+8,SG_ENTRY-12);
    if(!rc) rc=fl_write(off+SG_ENTRY-4,sg_io.bytes+SG_ENTRY-4,4);
    return !flash_worker_resume() && !rc;
}
static uint32_t sg_crc(const void *data,unsigned n) { return FL_FAR(crc32)(data,n); }
#endif

static int sg_recipe_ok(const sg_recipe *r,unsigned i)
{
    return r->scene==i && r->bar<32 && r->weight<=127 && r->drift<=127 && r->key<=12;
}
static int sg_valid(void)
{
    if(!sg_published(sg_io.done,sg_io.format)) return 0;
    uint32_t crc=sg_io.crc;
    sg_io.crc=0;
    int ok=crc==sg_crc(sg_io.bytes,SG_ENTRY-4);
    sg_io.crc=crc;
    if(!ok) return 0;
    if(sg_io.format==SG_EVENTS) return 1;
    if(sg_io.format==SG_INDEX) {
        const sg_index *a=(const sg_index *)(sg_io.bytes+16);
        unsigned total=0;
        for(unsigned j=0;j<24;j++) {
            if(a[j].count>SG_NOTES || a[j].bars>18 ||
               (a[j].count && !a[j].bars) || (a[j].bars && a[j].first>=a[j].bars)) return 0;
            total+=a[j].count;
        }
        return total<=SG_CAPACITY;
    }
    if(sg_io.format==SG_PERFORMANCES || sg_io.format==SG_HISTORY) {
        for(unsigned i=0;i<SG_SCENES;i++) {
            if(sg_io.history.attenuation>127) return 0;
            const sg_phrase *p=&sg_io.history.phrase[i];
            const sg_idea *a=&sg_io.history.idea[i];
            if(a->gap[0] && (!a->gap[1] || a->gap[0]+a->gap[1]>12 ||
                (a->note[0]|a->note[1]|a->note[2])>=16)) return 0;
            if(p->first>=16 || p->count>SG_STRIKES) return 0;
            for(unsigned j=0;j<9;j++) if(sg_io.history.level[i][j]>128 ||
                (unsigned)(sg_io.history.shape[i][j]+SG_SHAPE)>2*SG_SHAPE) return 0;
            for(unsigned j=0;j<SG_BARS;j++) {
                if(sg_io.history.cast[i][j]>81 || sg_io.history.bass[i][j]>36) return 0;
                if(sg_io.history.detail[i][j].form>=16 || sg_io.history.detail[i][j].extra>192) return 0;
            }
            for(unsigned j=0;j<SG_THEMES;j++) {
                const sg_theme *v=&sg_io.history.bank[i][j];
                const sg_idea *h=&v->head;
                if(!v->weight) continue;
                unsigned span=h->gap[0]+h->gap[1];
                if(v->weight>40 || !h->gap[0] || !h->gap[1] || span>12 || (h->note[0]|h->note[1]|h->note[2])>=16 ||
                   (v->fourth && (v->fourth>>4)<=span)) return 0;
            }
            for(unsigned j=0;j<p->count;j++) {
                const sg_hit *h=&p->hit[j];
                if(h->note>=16 || !h->gate || sg_io.history.extra[i][j]>192 ||
                   (!j?h->step!=0:h->step<p->hit[j-1].step)) return 0;
            }
        }
        return 1;
    }
    if(sg_io.data.selected>=SG_SCENES) return 0;
    if(sg_io.data.setup) for(unsigned k=0;k<4;k++)
        if(sg_io.data.midi[k]>sg_midi_max(k))return 0;
    for(unsigned i=0;i<SG_SCENES;i++) {
        const sg_place_state *p=&sg_io.data.place[i];
        if(sg_io.data.voice[i]>2 || sg_io.data.kept[i]>2) return 0;
        if(sg_io.data.filter_offset[i]<-64 || sg_io.data.filter_offset[i]>63) return 0;
        if(!sg_recipe_ok(&p->dial,i) || p->count>SG_BARS || p->tempo<60 || p->tempo>220 ||
           p->local>127 || p->variant>15 || p->repeat>1 || p->line.on>1 || p->line.last>=16 ||
           (p->repeat && !sg_recipe_ok(&p->held,i))) return 0;
        for(unsigned j=0;j<4;j++) if(p->mix[j]>127) return 0;
        for(unsigned j=0;j<3;j++) if(p->space[j]>127 || sg_io.data.tone[i][j]>=SG_TONES) return 0;
        for(unsigned j=0;j<16;j++) if(p->line.degree[j]>16) return 0;
        for(unsigned j=0;j<p->count;j++) if(!sg_recipe_ok(&p->loop[j].recipe,i)) return 0;
    }
    return 1;
}
static int sg_blank(void)
{
    for(unsigned j=0;j<SG_ENTRY;j++) if(sg_io.bytes[j]!=0xff) return 0;
    return 1;
}
static int sg_owned(void)
{
    return sg_known_format(sg_io.magic,sg_io.format);
}
static uint32_t sg_checksum(void)
{
    return sg_crc(&sg_user,sizeof sg_user)^sg_crc(&sg_saved,sizeof sg_saved)^
           sg_crc(&sg_archive,sizeof sg_archive);
}
/* Local opens in any of its four places. Nothing in the FM-1 is random when
 * it starts, so let the last bit or two of the battery and VOLUME readings,
 * and the moment each arrives, settle it. */
#ifdef FM1_DEVICE
static unsigned sg_draw_place(void)
{
    uint32_t x=0;
    for(unsigned i=0;i<32;i++)
        x=(x^(uint32_t)fm1_adc_read(i&1?FM1_ADC_MASTER:FM1_ADC_BATT)^fm1_ticks()<<10)*0x9e3779b1u+(x>>15);
    return x>>30;
}
#else
static int sg_drawn=-1; /* A host starts where it stopped unless told a place. */
static unsigned sg_draw_place(void) { return sg_drawn<0?sg_user.selected:(unsigned)sg_drawn; }
#endif
/* An unreadable or damaged completed save cannot turn into a fresh
 * instrument. In particular, a later edit must not erase the only copy.
 * The same test applies just before recycling an older sector. */
static int sg_scan_songs(sg_scan *scan)
{
    unsigned ours=0;
    for(unsigned i=0;i<SG_ENTRIES;i++) {
        if(!sg_read(i)) return 0; /* unread is never foreign */
        ours|=sg_trace(sg_io.magic,sg_io.done);
        if(sg_blank()) continue;
        scan->used|=1u<<i;
        if(sg_owned()) {
            if(sg_draft(sg_io.done)) continue;
            if(sg_valid()) {
                sg_consider(scan,i,sg_io.format,sg_io.serial,sg_io.done);
                continue;
            }
        } else if(sg_torn_header(sg_io.bytes,sg_io.magic,sg_io.format)) continue;
        scan->bad|=1u<<(i/SG_PER_SECTOR);
    }
    scan->foreign=!ours;
    return sg_admissible(scan);
}
/* The same readback guards recall, marker changes and every new page. */
static __attribute__((noinline)) int sg_read_record(unsigned i,uint32_t serial)
{
    return sg_read(i) && sg_io.serial==serial && sg_owned() && sg_valid();
}
static int sg_mark(unsigned i,uint32_t word,uint32_t serial)
{
    return sg_read_record(i,serial) && (word!=SG_SPENT || sg_io.done==SG_ARMED) &&
           sg_write_mark(i,word) && sg_read_record(i,serial) && sg_io.done==word;
}
static int sg_read_songs(void)
{
    sg_drop_tracks();
    memset(&sg_archive,0,sizeof sg_archive);
    memset(&sg_store,0,sizeof sg_store);
    sg_user.setup=0;
    sg_user.selected=0;
    sg_saved.ambience=sg_saved.attenuation=0;
    for(unsigned i=0;i<SG_SCENES;i++) sg_defaults(i);
    sg_scan scan={0};
    sg_store.blocked=!sg_scan_songs(&scan);
    sg_store.latest=scan.latest; sg_store.used=scan.used;
    sg_store.serial=scan.serial; sg_store.valid=scan.valid; sg_store.armed=scan.armed;
    if(sg_store.valid) {
        unsigned len=1;
        for(unsigned j=0;j<len;j++) {
            if(!sg_read_record(sg_store.latest+j,sg_store.serial) ||
               (j ? sg_io.format!=len+256u*(j+1) : sg_io.format>SG_FOUR)) {
                sg_store.blocked=1; break;
            }
            if(!j) { sg_user=sg_io.data; len=sg_io.format&255; }
            else if(j==1) sg_saved=sg_io.history;
            else memcpy(sg_archive.raw+(j-2)*SG_PAYLOAD,sg_io.bytes+16,SG_PAYLOAD);
        }
    }
    /* If power failed after publishing the replacement but before
     * retiring the earlier permission, retire it now. Never expose
     * a newer song while its sector still has an erase permission. */
    if(!sg_store.blocked && scan.pending && !scan.armed &&
       !sg_mark(scan.pending-1,SG_SPENT,scan.serial-1)) sg_store.blocked=1;
    /* Another firmware's bytes: play from the defaults, stay blocked. */
    return !sg_store.blocked ? 1 : scan.foreign ? 2 : 0;
}
/* The shared band trim belongs to this visit. Browsing, preparing
 * the same place and changing parts must leave it alone. */
static void sg_enter_place(unsigned scene)
{
    if(sg_user.selected!=scene) sg_saved.attenuation=0;
    sg_user.selected=scene;
}
/* Change sound the same way on first use and under ALGORITHM.
 * The fader goes with its sound. Character belongs to the lane. */
static int sg_pick_sound(unsigned scene,unsigned lane,unsigned choice,uint8_t *mix)
{
    /* Slot and signed percent of travel from the centre detent. */
#define SG_START(t,n) {t,((n)*SG_SHAPE+((n)<0?-50:50))/100}
    static const struct { uint8_t slot; int8_t character; } band[SG_SCENES][3]={
        [SG_PORTER]={ SG_START(0,-80), SG_START(1,-100), SG_START(0,-40) }, /* Finger, Reed, Wire */
        [SG_SURF]  ={ SG_START(0, 40), SG_START(1, -80), SG_START(1,-50) }, /* Deep, Velvet, Kalimba */
        [SG_WOODS] ={ SG_START(0, 75), SG_START(0, -60), SG_START(1,-15) }, /* Bow, Rosewood, Bronze */
        [SG_TRAIN] ={ SG_START(0,100), SG_START(1, -90), SG_START(1,100) }  /* Sub, Brass, Talkbox */
    };
#undef SG_START
    uint8_t *slot=&sg_user.tone[scene][lane];
    unsigned prior=*slot;
    int8_t *turn=sg_saved.shape[scene]+SG_TONES*lane;
    if(!mix) {
        choice=band[scene][lane].slot;
        turn[choice]=band[scene][lane].character;
        mix=&sg_user.place[scene].mix[lane];
    } else {
        turn[choice]=turn[prior];
    }
    if(prior==choice) return 0;
    uint8_t *levels=sg_saved.level[scene]+SG_TONES*lane;
    if(*mix!=92) levels[prior]=*mix+1;
    *mix=levels[choice]?levels[choice]-1:92;
    *slot=choice;
    return 1;
}
static void sg_opening_sounds(void)
{
    for(unsigned i=0;i<SG_SCENES;i++) for(unsigned p=0;p<3;p++)
        sg_pick_sound(i,p,0,0);
    /* Bronze starts one octave down. Keep the bass and keys registers. */
    sg_user.octave[SG_WOODS]=(sg_user.octave[SG_WOODS]&~(3u<<4))|(2u<<4);
}
static void sg_memory_boot(void)
{
#ifdef SIGNE_HOST
    (void)sg_read_songs();
#endif
    if(!sg_user.setup) {
        sg_user.midi[SG_NOTES_OUT]=SG_TX_KEYS|SG_TX_BAND;
        sg_user.midi[SG_KIT_OUT]=1;
        sg_user.midi[SG_CLOCK]=sg_user.midi[SG_TRANSPORT]=SG_OFF;
    }
    if(sg_user.setup<2) {
        sg_opening_sounds();
        sg_user.setup=2;
    }
    sg_enter_place(sg_draw_place()); /* Before the checksum: a start saves nothing. */
    sg_store.checksum=sg_checksum();
    /* Never start connected equipment by switching the FM-1 on. */
    sg_store.recall=sg_external() || sg_user.midi[SG_TRANSPORT]==SG_OUT?SG_LOAD:SG_LOAD_BEAT;
    sg_recall();
}
static int sg_commit(void)
{
    if(sg_store.blocked) return 0;
    uint32_t checksum=sg_checksum();
    if(checksum==sg_store.checksum) return 1;
    unsigned pair=!!sg_saved.attenuation;
    for(unsigned s=0;s<SG_SCENES;s++)
        for(unsigned j=0;j<9;j++) if(sg_saved.level[s][j] || sg_saved.shape[s][j]) pair=1;
    for(unsigned j=0;j<SG_SCENES;j++)
        if(sg_saved.phrase[j].count || sg_saved.idea[j].gap[0] || sg_user.place[j].count ||
           sg_saved.bank[j][0].weight) pair=1;
    /* A full archive is always written into the other sector. Retain
     * compact append-only writes for single and paired entries. */
    unsigned len=1+pair;
    for(unsigned k=0;k<24;k++) if(sg_archive.part[k].bars) len=4;
    unsigned i=sg_store.valid?(sg_store.latest+len)&(SG_ENTRIES-len):0;
    unsigned pages=(1u<<len)-1;
    /* Skip incomplete appends. Never erase the newest valid sector.
     * Check ownership again before recycling an entire sector. */
    while((sg_store.used&(pages<<i)) && i%SG_PER_SECTOR) i=(i+len)%SG_ENTRIES;
    /* No completed first save yet. Prefer a clean sector on retry. */
    if(!sg_store.valid)
        for(unsigned k=0;k<SG_ENTRIES;k+=len)
            if(!(sg_store.used&(pages<<k))) { i=k; break; }
    if(sg_store.armed) i=(sg_store.latest^SG_PER_SECTOR)&SG_PER_SECTOR;
    int erase=sg_store.armed || (sg_store.used&(pages<<i));
    if(erase) {
        if(sg_store.valid && i/SG_PER_SECTOR==sg_store.latest/SG_PER_SECTOR) return 0;
        sg_scan check={0};
        if(!sg_scan_songs(&check) || check.valid!=sg_store.valid || check.latest!=sg_store.latest ||
           check.serial!=sg_store.serial || check.armed!=sg_store.armed) return 0;
        if(sg_store.valid && !sg_store.armed && !sg_mark(sg_store.latest,SG_ARMED,sg_store.serial)) return 0;
        if(!sg_erase(i)) return 0;
    }
    for(unsigned j=i;j<i+(erase?SG_PER_SECTOR:len);j++) if(!sg_read(j) || !sg_blank()) return 0;
    for(unsigned j=0;j<len;j++) {
        memset(&sg_io,0,sizeof sg_io);
        sg_io.magic=SG_MAGIC; sg_io.serial=sg_store.serial+1;
        unsigned format=len==1?SG_SINGLE:len+256*(j+1);
        sg_io.format=format;
        unsigned size=!j?sizeof sg_user:j==1?sizeof sg_saved:SG_PAYLOAD;
        const void *src=!j?(const void *)&sg_user:j==1?(const void *)&sg_saved:
                       sg_archive.raw+(j-2)*SG_PAYLOAD;
        memcpy(sg_io.bytes+16,src,size);
        sg_io.crc=sg_crc(sg_io.bytes,SG_ENTRY-4);
        sg_io.done=SG_DONE;
        if(!sg_valid() || !sg_program(i+j) || !sg_read_record(i+j,sg_store.serial+1) ||
           sg_io.done!=SG_DONE || sg_io.format!=format ||
           sg_diff(sg_io.bytes+16,src,size)) return 0;
    }
    if(erase) {
        if(sg_store.valid && !sg_mark(sg_store.latest,SG_SPENT,sg_store.serial)) return 0;
        sg_store.armed=0;
        sg_store.used&=~(15u<<i);
    }
    sg_store.used|=pages<<i;
    sg_store.latest=i; sg_store.valid=1;
    ++sg_store.serial; sg_store.checksum=checksum;
    return 1;
}
static int sg_quiet(void)
{
#ifndef SIGNE_HOST
    if(!flash_ok || br_ps_project_quarantine || !br_ps_project_input_idle()) return 0;
#endif
    return !br_playing && !br_recording && !br_count_in && !br_hold_on && !br_save_pending &&
           !fm1_in.buttons && !fm1_in.notes && br_fx_quiet();
}
static void sg_memory_tick(void)
{
    if(sg_store.blocked) {
        if(!br_playing && !sg.cue) sg_hint("NOT SAVED",-1);
        return;
    }
    if(!sg_store.changed || sg_store.recall) return;
    if(!sg_quiet()) { sg_store.waiting=0; return; }
    /* Many clocks keep pulsing at STOP. An F8 in the event queue delays
     * the write until audio has consumed it, without cancelling all the
     * quiet time since the previous pulse. Never write over a voice. */
    if(!br_engine_quiet()) return;
    if(!sg_store.waiting) { sg_store.waiting=1; sg_store.quiet=fm1_ms; }
    if(fm1_ms-sg_store.edited<650 || fm1_ms-sg_store.quiet<250 ||
       !br_quiescent_transaction_begin()) return;
    if(sg_quiet() && br_engine_quiet()) {
        if(!sg_commit()) {
            sg_store.blocked=1;
#ifdef FM1_DEVICE
            fm1_start_note.storage=FM1_START_STORAGE_NONE;
#endif
            sg_hint("NOT SAVED",-1);
        }
        else sg_store.changed=0;
        sg_store.waiting=0;
    }
    br_quiescent_transaction_end();
}
