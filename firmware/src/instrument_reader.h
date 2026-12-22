/* SPDX-License-Identifier: GPL-3.0-only */
/* Screen reader adapter: tells a screen reader program on the
 * computer what the screen shows, over USB-MIDI SysEx, in the community protocol version 1
 * ("F0 7D 53 52"). Written for JamesOS from the protocol's description;
 * it shares no code with other implementations.
 *
 * Included once by dinghy.c, after the UI and the SAVE menu, so it reads their own strings:
 *   br_reader_frame(p, n)  a received SysEx (the bytes between F0 and F7); 1 = it was ours
 *                          (platform.c, before the updater looks at the frame)
 *   br_reader_tick()       once per UI pass (br_app_tick); one flag test while nobody listens
 *
 * What is said, always from the strings the screen draws:
 *   a new screen   its title, then the selected item (list row, mixer strip, sequencer step,
 *                  SAVE menu choice), the four knobs "LABEL VALUE", then the OCT-/+ hint
 *   the selection  the item (a list row with its place, "4 OF 128"; a step with its knobs)
 *   a knob         "LABEL VALUE" of the knob being turned
 *   a message      the transient message line, at once
 * Pages and knobs are said once they have been still for 200 / 120 ms, and at least every
 * 500 ms while they keep changing. Sends are at least 50 ms apart and never wait: with no
 * room in the USB SysEx queue the announcement stays pending and is tried again. */
#define RD_TEXT_MAX 170u                /* a SAY frame is at most 177 bytes: 59 USB-MIDI packets */
#define RD_SILENT_MS 5000u              /* no HELLO for this long: stop */
enum { RD_SCREEN = 1u, RD_FOCUS = 2u, RD_KNOB = 4u };
enum { RD_HELLO = 1u, RD_BYE = 2u, RD_WHERE = 3u, RD_SAY = 16u };
enum { RD_NOW = 1u };
#if defined(DINGHY_EMULATOR_SAVE) || defined(FM1_DEVICE) || defined(DINGHY_DEVICE_SAVE_TEST)
#define RD_SAVE_MENU 1                  /* this build has the SAVE menu (es) */
#else
#define RD_SAVE_MENU 0
#endif

static struct {
    uint32_t heard, due, first, sent, said_msg;   /* fm1_ms of the last HELLO, pending send, ... */
    uint32_t ctx, focus, knob, msg;               /* what was last seen (knob: its edit time) */
    uint8_t on, pend, knob_k;
} br_reader
#if defined(__ELF__) && !defined(DINGHY_HOST) && !defined(DINGHY_WEB)
__attribute__((section(".pool"), aligned(4), used))   /* zeroed spare pool (as br_sel): .data/.bss */
#endif                                          /* stay as they were; kept whole (used): base + offset */
;

/* ---- the wire ---- */
#if !defined(DINGHY_HOST) && !defined(DINGHY_WEB)
static int rd_wire(const uint8_t *p, uint32_t n)       /* never waits: no room, not sent */
{
    if (!usb.config || usb.suspended || SXQ - (so_w - so_r) < (n + 2u) / 3u + 1u)
        return -1;                                      /* (+1: a cut-off frame's F7 may go first) */
    return ota_wire_send(p, n);
}
#else
/* Host and web builds: the frames sent, for tests (rd_host_full simulates a full queue). */
static uint8_t rd_host_out[4096];
static uint32_t rd_host_len, rd_host_full;
static int rd_wire(const uint8_t *p, uint32_t n)
{
    if (rd_host_full || rd_host_len + n > sizeof rd_host_out) return -1;
    memcpy(rd_host_out + rd_host_len, p, n);
    rd_host_len += n;
    return 0;
}
#endif

/* ---- text ---- */
typedef struct { uint8_t b[6u + RD_TEXT_MAX + 2u]; uint32_t n; const char *gap; } rd_msg_t;  /* header, text, (0,) F7 */

static void rd_begin(rd_msg_t *m) { m->n = 6u; m->gap = 0; }
static void rd_put(rd_msg_t *m, const char *s)          /* printable 7-bit ASCII only, cut at the limit */
{
    if (*s && m->gap) { const char *g = m->gap; m->gap = 0; rd_put(m, g); }
    while (*s && m->n < 6u + RD_TEXT_MAX) {
        uint8_t c = (uint8_t)*s++;
        m->b[m->n++] = c >= 0x20u && c < 0x7Fu ? c : ' ';
    }
}
static void rd_sep(rd_msg_t *m, const char *s)          /* a separator, written only if more text follows; */
{                                                       /* one already waiting stays (". " before ", ") */
    if (m->n > 6u && !m->gap) m->gap = s;
}
static void rd_trim(rd_msg_t *m)                         /* drop trailing spaces (the padded SAVE name) */
{
    while (m->n > 6u && m->b[m->n - 1u] == ' ') --m->n;
}
static void rd_num(rd_msg_t *m, int32_t v)
{
    char t[12];
    br_number(t, v); rd_put(m, t);
}
static uint32_t rd_hash(const rd_msg_t *m)
{
    uint32_t i, h = 2166136261u;
    for (i = 6u; i < m->n; ++i) h = (h ^ m->b[i]) * 16777619u;
    return h;
}

/* ---- sending ---- */
static int rd_send(rd_msg_t *m, uint32_t cmd, uint32_t flags)   /* text is already in m->b[6..] */
{
    m->b[0] = 0xF0; m->b[1] = 0x7D; m->b[2] = 0x53; m->b[3] = 0x52;
    m->b[4] = (uint8_t)cmd; m->b[5] = (uint8_t)flags;
    m->b[m->n++] = 0xF7;
    if (rd_wire(m->b, m->n)) return 0;
    br_reader.sent = fm1_ms;
    return 1;
}
static void rd_hello(void)
{
    rd_msg_t m;
    rd_begin(&m);
#if defined(BR_SIGNE) && defined(FELUCCA_ID)
    rd_put(&m, APP_NAME " " FELUCCA_ID);
#elif defined(FELUCCA_ID)
    rd_put(&m, APP_NAME " " APP_VER " " FELUCCA_ID);   /* e.g. "JAMESOS 1.1 PTR FM-1_9673576" */
#else
    rd_put(&m, APP_NAME " HOST");
#endif
    m.b[m.n++] = 0;                                     /* then the words file link: none */
    rd_send(&m, RD_HELLO, 1u);
}
static void rd_raise(uint32_t kind, uint32_t delay)
{
    if (!br_reader.pend) br_reader.first = fm1_ms;
    br_reader.pend |= (uint8_t)kind;
    br_reader.due = fm1_ms + delay;
    if (br_reader.due - br_reader.first > 500u) br_reader.due = br_reader.first + 500u;
}

static int br_reader_frame(const uint8_t *p, uint32_t n)
{
    if (n < 4u || p[0] != 0x7D || p[1] != 0x53 || p[2] != 0x52) return 0;
    if (p[3] == RD_HELLO) {
        if (!br_reader.on) {                                   /* a new listener: the whole screen */
            br_reader.on = 1u; br_reader.pend = 0u; br_reader.msg = br_ui.message_start; br_reader.ctx = ~0u;
            br_reader.said_msg = fm1_ms - 1000u;
        }
        br_reader.heard = fm1_ms;
        rd_hello();
    } else if (p[3] == RD_BYE) br_reader.on = 0u;
    else if (p[3] == RD_WHERE && br_reader.on) { br_reader.ctx = ~0u; br_reader.said_msg = fm1_ms - 1000u; }
    return 1;
}

static void sg_say(rd_msg_t *m);
static void br_reader_tick(void)
{
    if (!br_reader.on) return;
    if (fm1_ms-br_reader.heard > RD_SILENT_MS) { br_reader.on=0; return; }
    if (fm1_ms-br_reader.sent < 100u) return;
    rd_msg_t m;
    rd_begin(&m);
    sg_say(&m);
    uint32_t key=rd_hash(&m);
    if(key!=br_reader.ctx && rd_send(&m,RD_SAY,RD_NOW)) br_reader.ctx=key;
}
