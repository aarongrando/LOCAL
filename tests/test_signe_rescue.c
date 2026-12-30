/* SPDX-License-Identifier: GPL-3.0-only */
/* LOCAL's USB rescue on the host; never hardware. Real code: recovery.c, ota.c, start_note.h, gfx.c, the
 * lettering, bootguard.h, and (cut out by run_signe_rescue.py) usb.c's SysEx receive and send plus platform.c's
 * start gate and rescue commands. Mocked: LCD transfers, flash, clock, worker, USB registers and the result of
 * sg_amb_boot (its checks of the sound bank are not tested here). */
#include "product.h"
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if !defined(BR_SIGNE) || !BR_PRODUCT_FM1
#error "LOCAL on FM-1 only"
#endif
#define CHECK(x, why) do { if (!(x)) { printf("FAIL: %s [%s, line %d]\n", why, #x, __LINE__); exit(1); } } while (0)
#define BR_CAP_JCP 1
#define FELUCCA_OTA 1
#define FELUCCA_ID "FM-1_990"
#define APP_NAME BR_PRODUCT_APP_NAME
#define FM1_TICKS_PER_US 24u
#define FL_FAR(fn) fn
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#define SETTINGS_AT 0x000FC000u
#include "start_note.h"
#include "bootguard.h"
volatile fm1_start_note_t fm1_start_note;
static bootguard_t bootguard;
static volatile uint32_t fm1_ms;
static uint8_t flash_ok;

/* ---- a 240 x 240 panel ---- */
static uint16_t panel[240][240];                 /* native RGB565 */
static unsigned lcd_inits;
static void lcd_sync(void) {}
static void lcd_init(void) { ++lcd_inits; memset(panel, 0x55, sizeof panel); }
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    CHECK(x + w <= 240u && y + h <= 240u, "fill inside the panel");
    for (uint32_t j = 0; j < h; j++) for (uint32_t i = 0; i < w; i++) panel[y + j][x + i] = c;
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    CHECK(x + w <= 240u && y + h <= 240u, "blit inside the panel");
    for (uint32_t j = 0; j < h; j++) for (uint32_t i = 0; i < w; i++) {
        uint16_t v = px[j * w + i];
        panel[y + j][x + i] = (uint16_t)(v >> 8 | v << 8);
    }
}
#include "gfx.c"
static int32_t bw_sine(uint32_t phase) { (void)phase; CHECK(0, "rescue draws text only"); return 0; }
#include "signe_media_probe.h"                   /* sg_amb_flash stays 0: no bank, as in this rescue */
#include "signe_lettering.h"

/* ---- every line the rescue draws ---- */
typedef struct { uint32_t y, scale; char text[48]; int width; } line_t;
static line_t lines[12];
static unsigned nlines;
static void spy_text_box(uint32_t x, uint32_t y, uint32_t w, uint32_t scale, const char *s, uint16_t c, int align)
{
    CHECK(nlines < 12u && strlen(s) < sizeof lines[0].text && x == 0u && w == 240u, "line recorded");
    line_t *l = &lines[nlines++];
    l->y = y; l->scale = scale; strcpy(l->text, s); l->width = sa_system_type(0, s, c, scale, 0);
    draw_text_box(x, y, w, scale, s, c, align);
}

/* ---- clock, input, flash, worker ---- */
static struct { uint32_t buttons; } fm1_in;
static uint32_t tick;
static int fail_park, fail_resume, chip_known, bank_ok, songs_ok, song_calls;
static unsigned parked, bank_calls, erases, progs, freads, commits;
static uint32_t fm1_ticks(void) { return tick += 1000u * FM1_TICKS_PER_US; }     /* 1 ms a look */
static void fm1_wdt_feed(void) {}
static void fm1_input_init(void) {}
static void fm1_input_scan(void) {}
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static void fm1_enter_uboot(void) { CHECK(0, "no jump to UBOOT"); }
static int flash_worker_park(void) { if (fail_park) return -9; CHECK(!parked, "parked once"); parked = 1; return 0; }
static int flash_worker_resume(void) { CHECK(parked, "resume follows park"); parked = 0; return fail_resume ? -9 : 0; }
static int fl_jedec_ram(void) { CHECK(parked, "chip read while parked"); return chip_known; }
static int fl_jedec_known(int id) { return id; }
static int sg_amb_boot(void) { CHECK(parked, "bank read while parked"); ++bank_calls; return bank_ok; }
static int sg_read_songs(void) { CHECK(!parked && bank_ok && flash_ok, "songs after the media gate"); ++song_calls; return songs_ok; }
static int st_read(uint32_t off, void *p, uint32_t n) { (void)off; memset(p, 0xA5, n); return 0; }
static struct { uint32_t magic, count, vec, pc, dbg, uptime_ms; } fm1_crash;
static int fm1_fault_bundle;
static uint32_t fm1_fault_bundle_chunk(const void *b, uint32_t o, uint32_t n, uint8_t *r) { (void)b; (void)o; (void)n; (void)r; return 0; }
static uint32_t fm1_cpu1_worker_irq_save(void) { return 0; }
static void fm1_cpu1_worker_irq_restore(uint32_t v) { (void)v; }

static uint32_t ota_now_ms(void);
static void ota_idle(void);
#include "signe_rescue_usb.h"                    /* usb.c: state, rings, sysex_byte .. ep1_take, send, frame slot */
#include "signe_rescue_commands.h"               /* platform.c: identities, command hooks, fm1_rescue_command */
static unsigned app_commands;
static int fm1_app_command(uint32_t cmd, const uint8_t *body, uint32_t n, uint8_t reply[128], uint32_t *reply_n)
{ (void)cmd; (void)body; (void)n; (void)reply; ++app_commands; *reply_n = 0; return 0; }
#include "signe_rescue_ota.h"                    /* ota.c, whole */
static int32_t session_code;
static unsigned session_ends;
static void recovery_poll(void);
static uint32_t ota_now_ms(void) { return fm1_ms; }
static void ota_idle(void) { if (recovery_active) recovery_poll(); }
static int ota_erase(uint32_t off) { (void)off; ++erases; return 0; }
static int ota_prog(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; ++progs; return 0; }
static int ota_fread(uint32_t off, void *p, uint32_t n) { (void)off; ++freads; memset(p, 0xFF, n); return 0; }
static void ota_show(uint32_t step, int32_t code) { if (step == 9u) { session_code = code; ++session_ends; } }
static int ota_commit(const uint8_t *parm) { (void)parm; ++commits; return -9; }

/* ---- the computer on the other end of the cable ---- */
static const uint8_t JCP[] = { 0xF0, 0x7D, 0x4A, 0x43, 0x01, 0x02, 0x03, 0xF7 };
static uint8_t got[256], msg[256];               /* the last message from the unit, decoded */
static uint32_t got_n, msg_n, messages;
static uint8_t queued[700];
static uint32_t queued_n, reads, read_at[8], jcp_in_session;
static int jcp_first;
static void host_send(const uint8_t *p, uint32_t n)     /* F0..F7 through the real receive path, 16 events a packet */
{
    uint8_t b[64]; uint32_t i = 0, k = 0;
    while (i < n) {
        uint32_t left = n - i, c = left >= 3u ? 3u : left;
        b[k] = (uint8_t)(left > 3u ? 4u : 4u + c);
        for (uint32_t j = 0; j < 3u; j++) b[k + 1u + j] = j < c ? p[i + j] : 0;
        i += c; k += 4u;
        if (k == 64u || i == n) { CHECK(ep1_take(b, k), "endpoint takes the packet"); k = 0; }
    }
}
static uint32_t wrap(uint32_t cmd, const uint8_t *body, uint32_t n, uint8_t *out)
{
    uint8_t m[600]; uint32_t s = 0, w;
    m[0] = 0; m[1] = 0x59; m[2] = (uint8_t)cmd; m[3] = (uint8_t)n; m[4] = (uint8_t)(n >> 8); m[5] = 0;
    for (uint32_t i = 0; i < n; i++) { m[6 + i] = body[i]; s += body[i]; }
    m[6 + n] = (uint8_t)~s;
    out[0] = 0xF0; w = 1u + ota_pack7(m, 7u + n, out + 1); out[w++] = 0xF7;
    return w;
}
static void host_command(uint32_t cmd) { uint8_t b[32]; uint32_t n = wrap(cmd, 0, 0, b); host_send(b, n); }
static void host_message(void)
{
    ++messages;
    msg_n = ota_unpack7(got + 1, got_n - 2u, msg, sizeof msg);
    CHECK(msg_n >= 7u && msg[1] == 0x59 && ota_rd24(msg + 3) + 7u == msg_n, "a well-formed reply");
    if (msg[2] == 0x30) {                        /* the updater asks for part of the package: junk, so it is refused */
        uint32_t len = ota_rd24(msg + 11);
        uint8_t body[8 + 512];
        CHECK(reads < 8u && len == 512u, "package read");
        read_at[reads++] = ota_rd32(msg + 7);
        body[0] = 0; memcpy(body + 1, msg + 7, 7); memset(body + 8, 0x5A, 512);
        queued_n = wrap(0x30, body, sizeof body, queued);
        jcp_first = 1;
    }
}
static void usb_poll(void)
{
    if (queued_n) {
        if (jcp_first) { jcp_first = 0; ++jcp_in_session; host_send(JCP, sizeof JCP); }
        else { host_send(queued, queued_n); queued_n = 0; }
    }
    while (so_r != so_w) {
        uint32_t e = sx_out_q[so_r++ % SXQ], cin = e & 15u, k = cin == 4u || cin == 7u ? 3u : cin - 4u;
        for (uint32_t i = 0; i < k; i++) {
            uint8_t b = (uint8_t)(e >> (8u * (i + 1u)));
            if (b == 0xF0) got_n = 0;
            CHECK(got_n < sizeof got, "reply length");
            got[got_n++] = b;
            if (b == 0xF7) host_message();
        }
    }
}
static void usb_retry(uint32_t t) { (void)t; }
static void usb_detach(void) {}
static jmp_buf entered;
static unsigned usb_starts;
static void usb_start(void) { ++usb_starts; usb.up = usb.config = 1; longjmp(entered, 1); }   /* recovery_main then loops forever */
#define draw_text_box spy_text_box
#include "recovery.c"
#undef draw_text_box

static int app_started;
static void start_gate(void)                     /* platform.c, fm1_cstart */
{
#include "signe_rescue_gate.h"
    app_started = 1;
}

/* ---- helpers ---- */
static void power_on(void)                       /* everything as .bss leaves it; the start note as cstart fills it */
{
    static const uint32_t regs[11] = { 0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0, 0x11, 0x22, 0x33 };
    memset(&usb, 0, sizeof usb); memset(&bootguard, 0, sizeof bootguard); memset(lines, 0, sizeof lines);
    memset(pal, 0, sizeof pal); memset(cv_px, 0xAA, sizeof cv_px);
    cv_w = cv_h = 0; cv_oy = 7; cv_ox = -9;      /* a stale strip offset must not move the text */
    sx_ready = sx_collect = sx_busy = sx_open = 0; so_w = so_r = mi_w = mi_r = 0;
    recovery_active = flash_ok = 0; fm1_ms = 0;
    nlines = lcd_inits = usb_starts = parked = bank_calls = erases = progs = freads = commits = 0;
    fail_park = fail_resume = app_started = song_calls = 0; chip_known = bank_ok = songs_ok = 1;
    messages = reads = queued_n = jcp_in_session = session_ends = app_commands = 0; session_code = 0;
    fm1_start_note_fill(&fm1_start_note, FM1_START_STEP_RAN, 0x01, 0x02, regs, 1u, 0u, 0x0B, 0x09);
}
static void steps(unsigned n) { while (n--) recovery_step(); }
static void expect_identity(const char *id, const char *why)
{
    char s[28] = { 0 };
    CHECK(messages == 1u && msg[2] == 0x11 && msg_n == 34u, why);
    memcpy(s, msg + 6, 27);
    CHECK(!strcmp(s, id), why);
}
static unsigned coverage(const char *s, unsigned from, unsigned to)      /* inked font pixels in glyph rows from..to-1 */
{
    unsigned n = 0;
    for (; *s; s++) {
        unsigned code = sa_glyph(sa_regular, (unsigned char)*s), w = code & 15u;
        const uint8_t *g = sa_regular + 192 + (code >> 4);
        for (unsigned k = from * w; k < to * w; k++) n += ((g[k >> 2] >> (2u * (k & 3u))) & 3u) != 0u;
    }
    return n;
}
static int bad_fit;
static void inspect(const char *scene, const char *dir)
{
    char path[1024]; FILE *f;
    printf("%s\n", scene);
    for (unsigned i = 0; i < nlines; i++) {
        line_t *l = &lines[i];
        int x0 = 240, x1 = -1; unsigned ink = 0, lost;
        for (const char *p = l->text; *p; p++) CHECK(sa_glyph(sa_regular, (unsigned char)*p) & 15u, "every letter is in the built-in font");
        for (unsigned y = l->y; y < l->y + 8u * l->scale; y++) for (int x = 0; x < 240; x++) if (panel[y][x]) {
            ++ink; if (x < x0) x0 = x; if (x > x1) x1 = x;
        }
        lost = coverage(l->text, 8u, sa_regular[0]);
        int fits = l->width <= 240 && ink == coverage(l->text, 0u, 8u) * l->scale * l->scale;
        printf("  y %3u  %ux  width %3d/240  ink %3d..%3d  %s%s  \"%s\"\n", l->y, l->scale, l->width, x0, x1,
               fits ? "fits" : "CUT AT THE SIDES", lost ? "  LOSES INK BELOW" : "", l->text);
        if (!fits || lost) ++bad_fit;
        for (unsigned j = 0; j < i; j++) CHECK(lines[j].y + 8u * lines[j].scale <= l->y, "lines do not overlap");
    }
    if (!dir) return;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, scene);
    f = fopen(path, "wb"); CHECK(f, "proof file");
    fprintf(f, "P6\n240 240\n255\n");
    for (int y = 0; y < 240; y++) for (int x = 0; x < 240; x++) {
        unsigned v = panel[y][x], r = v >> 11, g = (v >> 5) & 63u, b = v & 31u;
        fputc((int)(r << 3 | r >> 2), f); fputc((int)(g << 2 | g >> 4), f); fputc((int)(b << 3 | b >> 2), f);
    }
    fclose(f);
}
static int drawn(const char *s) { for (unsigned i = 0; i < nlines; i++) if (!strcmp(lines[i].text, s)) return 1; return 0; }
static void in_rescue(void)
{
    CHECK(!app_started && recovery_active && fm1_start_note.rescue == FM1_START_RESCUE_LOCAL, "start stops in LOCAL's rescue");
    CHECK(lcd_inits == 1u && usb_starts == 1u && bootguard.pending == 2u, "rescue starts its own display and USB");
    CHECK(!erases && !progs && !freads && !commits, "rescue leaves the staging area alone");
    CHECK(fm1_start_note.storage == FM1_START_STORAGE_UNKNOWN, "storage is never claimed");
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : 0;

    /* 1. The start gate: only a verified bank reaches the app. */
    power_on();
    if (!setjmp(entered)) start_gate();
    CHECK(app_started && !recovery_active && !nlines && bank_calls == 1u && song_calls == 1 && freads, "a good bank and journal start the app");
    CHECK(fm1_start_note.storage == FM1_START_STORAGE_OK, "songs can be saved");
    power_on(); songs_ok=2;              /* another firmware's bytes: play, but write nothing */
    if (!setjmp(entered)) start_gate();
    CHECK(app_started && !recovery_active && !nlines && fm1_start_note.storage == FM1_START_STORAGE_NONE,
          "other data in the song area starts the app without storage");
    CHECK(!erases && !progs && !commits, "that start leaves the staging area alone");
    power_on(); songs_ok=0;
    if (!setjmp(entered)) start_gate();
    CHECK(!app_started && recovery_active && song_calls==1 && !erases && !progs && !freads && !commits,
          "a suspect song goes to rescue with no cleanup or writes");
    CHECK(drawn("SAVED SONGS") && drawn("GET HELP. DO NOT CLEAR STORAGE.") && !drawn("LOCATION SOUNDS"),
          "rescue distinguishes saved songs from media");
    inspect("local-rescue-songs", dir);
    host_command(0xB1); steps(2);
    CHECK(msg[2]==0xB1 && msg_n==7u+FM1_START_NOTE_BYTES && msg[7]==FM1_START_RESCUE_SONGS,
          "the check page can identify the song warning");
    for (int bad = 0; bad < 4; bad++) {
        power_on();
        bank_ok = bad != 0; chip_known = bad != 1; fail_park = bad == 2; fail_resume = bad == 3;
        if (!setjmp(entered)) start_gate();
        in_rescue();
        CHECK(flash_ok == (bad == 0), "rescue probes the chip itself");
        CHECK(drawn("LOCAL USB RESCUE") && nlines == 7u, "the rescue screen is drawn");
        if (bad == 0) {
            CHECK(drawn("CAN'T VERIFY") && drawn("LOCATION SOUNDS") && drawn("GJELLY.COM/LOCAL/INSTALL") &&
                  drawn("GET HELP. DO NOT CLEAR STORAGE.") && !drawn("AUDIO OFF"), "LOCAL's own words");
            inspect("local-rescue", dir);
        }
        if (bad == 1) {
            inspect("local-rescue-unknown-flash", dir);
            /* The updater must stay shut without a recognised chip; the unit still says who it is. */
            host_send((const uint8_t[]){ 0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7 }, 6); steps(4);
            CHECK(!usb.ota_req && !reads && !session_ends, "no update on an unknown chip");
            host_command(0x11); steps(2);
            expect_identity("FM-1_000", "identity on an unknown chip");
            CHECK(drawn("FM-1 STORAGE") && !drawn("LOCATION SOUNDS"), "storage failure is distinct");
        }
    }

    /* 2. Rescue: a JCP probe is dropped, then identity, the reason, and the update request all work. */
    power_on(); bank_ok = 0;
    if (!setjmp(entered)) start_gate();
    in_rescue();
    host_send(JCP, sizeof JCP);
    CHECK(sx_ready, "the JCP probe takes the only receive slot");
    steps(1);
    CHECK(!sx_ready, "JCP in rescue: receive slot released");
    CHECK(!messages, "JCP in rescue: no answer");
    host_command(0x11); steps(2);
    expect_identity("FM-1_000", "identity after JCP in rescue");
    messages = 0; host_command(0xB1); steps(2);
    CHECK(messages == 1u && msg[2] == 0xB1 && msg_n == 7u + FM1_START_NOTE_BYTES && msg[7] == FM1_START_RESCUE_LOCAL,
          "diagnostic 0xB1 names LOCAL's rescue");
    host_send(JCP, sizeof JCP);                  /* a probe right before the update request */
    host_send((const uint8_t[]){ 0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7 }, 6);
    CHECK(usb.ota_req, "update request seen beside a held JCP frame");
    steps(1);
    CHECK(!usb.ota_req && session_ends == 1u, "the update session ran");
    CHECK(reads == 2u && read_at[0] == 0u && read_at[1] == 512u && jcp_in_session == 2u,
          "both package reads answered first time, with JCP frames between");
    CHECK(session_code == -2, "the junk package is refused by its header check");
    CHECK(!erases && !progs && !commits, "a refused package writes nothing");
    messages = 0; host_command(0x11); steps(2);
    expect_identity("FM-1_000", "identity after a refused package");
    CHECK(!app_commands, "no app command in rescue");

    /* 3. The app: the updater leaves a JCP frame for its owner. */
    power_on(); usb.up = usb.config = 1;
    {
        const uint8_t *p; uint32_t n;
        host_send(JCP, sizeof JCP); ota_service(); ota_service();
        CHECK(ota_frame_get(&p, &n) && n == sizeof JCP - 2u && !memcmp(p, JCP + 1, n), "JCP in the app: frame kept intact");
        usb_poll(); CHECK(!messages && !app_commands, "JCP in the app: no updater answer");
        ota_frame_done();                        /* what the JCP reader does once it has decoded it */
        host_command(0x11); ota_service(); usb_poll();
        expect_identity(FELUCCA_ID, "app identity after JCP");
    }

    /* 4. The other rescue reasons keep their words. */
    static const struct { uint8_t why; const char *scene, *words; } other[] = {
        { FM1_START_RESCUE_POWER, "power-rescue", "REASON: POWER STEP" },
        { FM1_START_RESCUE_STARTS, "failed-twice-rescue", "REASON: START FAILED TWICE" },
        { FM1_START_RESCUE_KEY, "key-rescue", "REASON: OCT- HELD" } };
    for (unsigned i = 0; i < 3u; i++) {
        power_on(); fm1_start_note.rescue = other[i].why;
        if (!setjmp(entered)) recovery_main();
        CHECK(drawn("CONNECT USB") && drawn("OPEN THE INSTALLER") && drawn("AUDIO OFF") && drawn(other[i].words) &&
              !drawn("CAN'T VERIFY"), "other rescues unchanged");
        inspect(other[i].scene, dir);
    }
    if (bad_fit) { printf("FAIL: %d line(s) do not fit\n", bad_fit); return 1; }
    puts("PASS: LOCAL rescue gate, screen, JCP release, identity and update request; app JCP kept");
    return 0;
}
