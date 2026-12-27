/* SPDX-License-Identifier: GPL-3.0-only */
/* The loader may inspect these eight pages but must never write or erase them. */
enum { SG_ENTRY=1024, SG_ENTRIES=8, SG_PER_SECTOR=4 };
/* A format 1 page remains sufficient for older lines. A new performance
 * uses an aligned pair in the same sector. Publish the second page last
 * and recover a pair only when both CRCs and serials agree. */
/* Low byte is the format version. In version two the next byte
 * identifies the first (settings) or second (strikes) page. */
enum { SG_SINGLE=1, SG_PAIR=0x0102, SG_PERFORMANCES=0x0202,
       SG_FOUR=0x0104, SG_HISTORY=0x0204, SG_INDEX=0x0304, SG_EVENTS=0x0404 };
#define SG_MAGIC 0x314e4753u /* SGN1 */
#define SG_DONE  0x454e4f44u
/* A rollover can erase only the other sector of a verified song.
 * Arm its leading page before erasing. Retire that permission only
 * after the replacement has been read back, before acknowledging it.
 * Each transition only clears bits outside the song and its CRC.
 * A partially cleared low half is still a song, never permission. */
#define SG_ARMED 0x454e0000u
#define SG_SPENT 0x454c0000u
static int sg_known_format(uint32_t magic, uint32_t format)
{
    return magic==SG_MAGIC && (format==SG_SINGLE || format==SG_PAIR || format==SG_PERFORMANCES ||
        ((format&255)==4 && format>=SG_FOUR && format<=SG_EVENTS));
}
/* The first eight bytes are a separate program. A torn command
 * can leave any subset of the requested bits, in any order. */
static int sg_torn_header(const uint8_t *p,uint32_t magic,uint32_t format)
{
    if((magic&SG_MAGIC)!=SG_MAGIC || !(format&7u)) return 0;
    for(unsigned j=8;j<SG_ENTRY;j++) if(p[j]!=255) return 0;
    return (format&1u) || (format&SG_PAIR)==SG_PAIR || (format&SG_PERFORMANCES)==SG_PERFORMANCES ||
           (format&SG_FOUR)==SG_FOUR || (format&SG_HISTORY)==SG_HISTORY || (format&SG_EVENTS)==SG_EVENTS;
}
/* A blank marker or clean byte prefix has never been published. For
 * mixed final bits retain a fully checksummed body. This also protects
 * a completed song whose marker alone has lost a programmed bit. */
static int sg_draft(uint32_t done)
{
    return done==0xffffffffu || done==0xffffff44u || done==0xffff4f44u || done==0xff4e4f44u;
}
static int sg_published(uint32_t done,unsigned format)
{
    uint32_t keep=format<=SG_FOUR ? SG_ARMED : SG_DONE;
    return !sg_draft(done) && ((done&keep)==keep || (format<=SG_FOUR && done==SG_SPENT));
}
/* Both installer and instrument scan all eight pages in order. The
 * installer checks CRCs, the app also checks the musical fields. Only
 * the newest COMPLETE group can vouch for the opposite sector. */
typedef struct {
    uint32_t serial, candidate;
    uint8_t next, length, used, bad, valid, latest, armed, first, mark, pending;
} sg_scan;
static void sg_consider(sg_scan *s,unsigned i,uint32_t format,uint32_t serial,uint32_t done)
{
    unsigned len=format&255u;
    if(format<=SG_FOUR && !(i%len)) {
        s->first=i; s->candidate=serial; s->length=len; s->mark=done==SG_ARMED;
    } else if(i!=s->next || len!=s->length || serial!=s->candidate ||
              format!=len+256u*(i+1-s->first)) return;
    s->next=i+1;
    if(i+1-s->first!=len) return;
    s->next=SG_ENTRIES;
    if(s->mark) {
        if(s->pending) s->bad=3;
        s->pending=s->first+1;
    }
    if(s->valid && (int32_t)(serial-s->serial)<=0) return;
    s->valid=1; s->serial=serial; s->latest=s->first; s->armed=s->mark;
}
static int sg_admissible(const sg_scan *s)
{
    return !s->bad || (s->armed && !(s->bad&(1u<<(s->latest/SG_PER_SECTOR))));
}
