/* SPDX-License-Identifier: GPL-3.0-only */
/* Each place owns six entries, first its locks and then its REC parts.
 * The two extra journal pages share a dense array of complete note
 * words. No transport position, live key ownership or undo survives.
 * Only the foreground reads it. The audio thread sees printed bars. */
enum { SG_CAPACITY=241, SG_PAYLOAD=SG_ENTRY-20 };
typedef struct { uint8_t count,bars,first; } sg_index;
static union {
    struct {
        sg_index part[24];
        uint8_t take[4]; /* 1 + player, plus 4 if the first pickup was partial */
        sg_event note[SG_CAPACITY];
    };
    uint8_t raw[2*SG_PAYLOAD];
} sg_archive;
_Static_assert(sizeof sg_archive==2*SG_PAYLOAD,"LOCAL two-page note archive");
static unsigned sg_offset(unsigned id)
{
    unsigned n=0;
    for(unsigned i=0;i<id;i++) n+=sg_archive.part[i].count;
    return n;
}
static int sg_file_track(unsigned id,const sg_track *t,unsigned first)
{
    sg_index *a=&sg_archive.part[id];
    unsigned n=t?t->count:0,old=a->count;
    if(n!=old) {
        unsigned used=sg_offset(24);
        if(used-old+n>SG_CAPACITY) return 0;
        unsigned at=sg_offset(id);
        sg_event *dst=sg_archive.note+at;
        memmove(dst+n,dst+old,(used-at-old)*sizeof *dst);
        if(n<old) memset(sg_archive.note+used-old+n,0,(old-n)*sizeof *dst);
    }
    *a=(sg_index){n,t && (n || t->cleared)?t->bars:0,first};
    if(n) {
        sg_event *out=sg_archive.note+sg_offset(id);
        for(unsigned i=0;i<n;i++) {
            out[i]=t->note[i];
            out[i].fresh&=SG_PLAYED;
            out[i].group=out[i].down=0;
        }
    }
    return 1;
}
static void sg_restore_locks(void)
{
    for(unsigned p=0;p<3;p++) {
        unsigned id=6*sg_user.selected+p;
        const sg_index *a=&sg_archive.part[id];
        if(!a->count) continue;
        sg_track *t=sg_tracks+p;
        t->count=a->count; t->bars=a->bars; t->locked=1;
        memcpy(t->note,sg_archive.note+sg_offset(id),t->count*sizeof *t->note);
    }
}
