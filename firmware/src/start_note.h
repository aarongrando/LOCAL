/* SPDX-License-Identifier: GPL-3.0-only */
/* Why this start went the way it did, in every build: the supply step's outcome, the reset
 * values, the 11 P33 supply registers it saw, and why the USB rescue was entered. The rescue
 * screen prints it and diagnostic 0xB1 returns it (read-only, in the app and in the rescue).
 * No device I/O in this file. */
#pragma once
#include <stdint.h>

#define FM1_START_NOTE_VERSION 3u
#define FM1_START_NOTE_REGS 11u
#define FM1_START_NOTE_BYTES 22u

enum {                                   /* the 396 MHz supply step on this start */
    FM1_START_STEP_NONE = 0u,            /* not evaluated (not a normal start, or not built) */
    FM1_START_STEP_RAN = 1u,             /* ran and verified */
    FM1_START_STEP_FAILED = 3u,          /* stopped (not at 396 MHz, unsafe mode, a write or readback): rescue */
    FM1_START_STEP_UNFINISHED = 4u,      /* an earlier attempt did not finish: rescue */
    FM1_START_STEP_UNRECORDED = 5u       /* its attempt record did not read back: rescue */
};
enum {                                   /* why the USB rescue was entered */
    FM1_START_RESCUE_NONE = 0u,
    FM1_START_RESCUE_POWER = 1u,
    FM1_START_RESCUE_STARTS = 2u,        /* the start failed twice in a row */
    FM1_START_RESCUE_KEY = 3u,           /* OCT- held at power-on */
    FM1_START_RESCUE_LOCAL = 4u,         /* couldn't verify LOCAL's sounds and art */
    FM1_START_RESCUE_SONGS = 5u          /* couldn't read LOCAL's saved songs safely */
};
enum {                                   /* project and settings storage after the start */
    FM1_START_STORAGE_UNKNOWN = 0u,      /* not reached (rescue, or not yet) */
    FM1_START_STORAGE_OK = 1u,           /* flash recognized and storage enabled; see save_verified for write/readback */
    FM1_START_STORAGE_NONE = 2u          /* not usable */
};

typedef struct {
    uint8_t version, rescue, step, status, last_step, writes, p3, rst;
    uint8_t regs[FM1_START_NOTE_REGS];   /* 0xff where not read */
    uint8_t clock_ok;                    /* 1 the 396 MHz clock fingerprint matched, 0 not, 0xff not read */
    uint8_t storage;                     /* FM1_START_STORAGE_* */
    uint8_t save_verified;               /* 1 = user saved a named project, verified this boot */
} fm1_start_note_t;

extern volatile fm1_start_note_t fm1_start_note;   /* defined in platform.c */

static inline uint8_t fm1_start_note_byte(uint32_t v) { return v > 0xffu ? 0xffu : (uint8_t)v; }

/* regs may be 0 (not read). status, last_step and writes come from the step's report when it ran. */
static inline void fm1_start_note_fill(volatile fm1_start_note_t *n, uint32_t step, uint32_t p3, uint32_t rst,
                                       const uint32_t *regs, uint32_t clock_ok,
                                       uint32_t status, uint32_t last_step, uint32_t writes)
{
    uint32_t i;
    n->version = FM1_START_NOTE_VERSION;
    n->rescue = FM1_START_RESCUE_NONE;
    n->step = (uint8_t)step;
    n->status = fm1_start_note_byte(status);
    n->last_step = fm1_start_note_byte(last_step);
    n->writes = fm1_start_note_byte(writes);
    n->p3 = fm1_start_note_byte(p3);
    n->rst = fm1_start_note_byte(rst);
    for (i = 0u; i < FM1_START_NOTE_REGS; ++i) n->regs[i] = regs ? fm1_start_note_byte(regs[i]) : 0xffu;
    n->clock_ok = clock_ok > 1u ? 0xffu : (uint8_t)clock_ok;
    n->storage = FM1_START_STORAGE_UNKNOWN;
    n->save_verified = 0u;
}

/* Only call after the user-facing named-project SAVE returns success. The save
 * backend reads the committed project back before reporting success. */
static inline void fm1_start_note_saved(volatile fm1_start_note_t *n)
{
    if (n->rescue == FM1_START_RESCUE_NONE && n->storage == FM1_START_STORAGE_OK)
        n->save_verified = 1u;
}

static inline void fm1_start_note_pack(const volatile fm1_start_note_t *n, uint8_t out[FM1_START_NOTE_BYTES])
{
    uint32_t i;
    out[0] = n->version; out[1] = n->rescue; out[2] = n->step; out[3] = n->status;
    out[4] = n->last_step; out[5] = n->writes; out[6] = n->p3; out[7] = n->rst;
    for (i = 0u; i < FM1_START_NOTE_REGS; ++i) out[8u + i] = n->regs[i];
    out[19] = n->clock_ok;
    out[20] = n->storage;
    out[21] = n->save_verified;
}

static inline char *fm1_start_note_put(char *p, char *end, const char *s)
{
    while (*s && p < end) *p++ = *s++;
    return p;
}
static inline char *fm1_start_note_hex(char *p, char *end, uint32_t v)
{
    static const char digits[] = "0123456789ABCDEF";
    if (p < end) *p++ = digits[(v >> 4) & 15u];
    if (p < end) *p++ = digits[v & 15u];
    return p;
}

/* step, status, last step, writes, reset values, clock match, storage */
static inline void fm1_start_note_codes(const volatile fm1_start_note_t *n, char line[40])
{
    char *p = line, *end = line + 39;
    p = fm1_start_note_put(p, end, "S"); p = fm1_start_note_hex(p, end, n->step);
    p = fm1_start_note_put(p, end, " E"); p = fm1_start_note_hex(p, end, n->status);
    p = fm1_start_note_put(p, end, " T"); p = fm1_start_note_hex(p, end, n->last_step);
    p = fm1_start_note_put(p, end, " W"); p = fm1_start_note_hex(p, end, n->writes);
    p = fm1_start_note_put(p, end, " R"); p = fm1_start_note_hex(p, end, n->p3);
    p = fm1_start_note_put(p, end, "/"); p = fm1_start_note_hex(p, end, n->rst);
    p = fm1_start_note_put(p, end, " C"); p = fm1_start_note_hex(p, end, n->clock_ok);
    *p = 0;
}

/* Three short lines for the rescue screen (each at most 40 characters with its terminator).
 * line1: the reason; line2: the codes; line3: the 11 supply registers. Not at 396 MHz: two plain
 * lines, then the codes. */
static inline void fm1_start_note_lines(const volatile fm1_start_note_t *n,
                                        char line1[40], char line2[40], char line3[40])
{
    char *p, *end;
    uint32_t i;
    if (n->rescue == FM1_START_RESCUE_POWER && n->clock_ok == 0u) {
#if FM1_MBOOT_RUNTIME_396
        p = line1; end = line1 + 39; p = fm1_start_note_put(p, end, "396 MHZ START CHECK FAILED"); *p = 0;
        p = line2; end = line2 + 39; p = fm1_start_note_put(p, end, "USE M-BOOTLOADER RECOVERY"); *p = 0;
#else
        /* Not at the 396 MHz clock profile: say so plainly; the codes go on the last line. */
        p = line1; end = line1 + 39; p = fm1_start_note_put(p, end, "REASON: NOT AT 396 MHZ"); *p = 0;
        p = line2; end = line2 + 39; p = fm1_start_note_put(p, end, "INSTALL AGAIN TO SET 396 MHZ"); *p = 0;
#endif
        fm1_start_note_codes(n, line3);
        return;
    }
    p = line1; end = line1 + 39;
    p = fm1_start_note_put(p, end,
#ifdef BR_SIGNE
        (n->rescue == FM1_START_RESCUE_LOCAL || n->rescue == FM1_START_RESCUE_SONGS) ?
            "GET HELP. DO NOT CLEAR STORAGE." :
#endif
        n->rescue == FM1_START_RESCUE_POWER ? "REASON: POWER STEP" :
        n->rescue == FM1_START_RESCUE_STARTS ? "REASON: START FAILED TWICE" :
        n->rescue == FM1_START_RESCUE_KEY ? "REASON: OCT- HELD" : "REASON: UNKNOWN");
    *p = 0;
    fm1_start_note_codes(n, line2);
    p = line3; end = line3 + 39;
    for (i = 0u; i < FM1_START_NOTE_REGS; ++i) {
        if (i) p = fm1_start_note_put(p, end, " ");
        p = fm1_start_note_hex(p, end, n->regs[i]);
    }
    *p = 0;
}
