/* SPDX-License-Identifier: GPL-3.0-only */
/* LOCAL instrument on Dinghy's platform. The device plumbing stays in platform.c. */
#include "../product.h"
#define APP_NAME BR_PRODUCT_APP_NAME
static void sg_restore_notice(void);
static void sg_factory_sound(unsigned part);
static void sg_memory_boot(void);
#ifdef FM1_DEVICE
static int sg_amb_boot(void);
static int sg_read_songs(void);
#endif
static void sg_repaint(void);
static unsigned char sg_cover;
#include "platform.c"
#include "instrument.h"
#include "instrument_drums.h"
#if BR_SHARED_INLINE_EXTERN
/* The one external copy of the shared helpers (br_shared_inline.h). */
extern inline uint32_t br_mod_target_active(uint32_t target);
/* LOCAL's size settings can leave this range check out of line. */
extern inline uint32_t br_target_is_arp(uint32_t target);
extern inline uint32_t br_mod_source_active(uint32_t source);
extern inline int br_is_kit(uint32_t preset);
extern inline int br_is_plaits(uint32_t preset);
extern inline uint32_t br_mod_target_supported(uint32_t preset, uint32_t target);
extern inline int br_preset_allowed_on_part(uint32_t part, uint32_t preset);
extern inline uint32_t br_drum_lane(uint32_t note);
extern inline uint32_t br_drum_lane_note(uint32_t lane);
#endif
#if defined(BR_SOURCE_QUEUE_TEST)
extern volatile uint32_t br_audio_source_worker_fault;
#endif
#ifndef RING_PUBLISH
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#endif

/* Foreground edits and project restores are transactions with respect to the
 * audio IRQ. A reset-ownership fault may be latched by that IRQ, so check the
 * sticky flag while interrupts are masked before touching shared DSP state. */
static volatile uint32_t br_diagnostic_restore_in_progress;

#if defined(BR_PATTERN_TEST_IRQ_TRACK)
static uint32_t br_test_irq_depth;
#endif
static uint32_t br_foreground_irq_save(void)
{
#if defined(BR_PATTERN_TEST_IRQ_TRACK)
    return br_test_irq_depth++;
#elif defined(FM1_DEVICE)
    return fm1_cpu1_worker_irq_save();
#else
    return 0u;
#endif
}

static void br_foreground_irq_restore(uint32_t state)
{
#if defined(BR_PATTERN_TEST_IRQ_TRACK)
    br_test_irq_depth = state;
#elif defined(FM1_DEVICE)
    fm1_cpu1_worker_irq_restore(state);
#else
    (void)state;
#endif
}

/* Long foreground transactions cannot keep audio interrupts masked. Claim
 * the transaction while masked. Keep the engines parked in both modes.
 * Only LOCAL travel can use the independent, read-only field recordings. */
enum { BR_QUIESCENT_SILENT=1, BR_QUIESCENT_TRAVEL };
static uint32_t br_quiescent_transaction_begin_mode(uint32_t mode)
{
    uint32_t irq_state = br_foreground_irq_save();
    if (br_engine_pipeline_uncontained_fault_get() || in_audio ||
        br_diagnostic_restore_in_progress) {
        br_foreground_irq_restore(irq_state);
        return 0u;
    }
#if BR_AUDIO_FOREGROUND_FIXED8_PLAN
    br_audio_fixed8_foreground_invalidate();
#endif
    br_diagnostic_restore_in_progress = mode;
    RING_PUBLISH();
    br_foreground_irq_restore(irq_state);
    return 1u;
}

static uint32_t br_quiescent_transaction_begin(void)
{
    return br_quiescent_transaction_begin_mode(BR_QUIESCENT_SILENT);
}

static void br_quiescent_transaction_end(void)
{
    uint32_t irq_state = br_foreground_irq_save();
#if BR_AUDIO_FOREGROUND_FIXED8_PLAN
    br_audio_fixed8_foreground_invalidate();
#endif
    RING_PUBLISH();
    br_diagnostic_restore_in_progress = 0u;
    br_foreground_irq_restore(irq_state);
}

static uint32_t br_foreground_mutation_begin(uint32_t *irq_state)
{
    if (!irq_state) return 0u;
#if defined(BR_DIAGNOSTIC_TEST) && defined(BR_SPLIT_AUDIO)
    extern uint32_t br_app_test_inject_fault_before_mutation;
    extern void br_engine_pipeline_test_uncontained_fault_latch(void);
    if (br_app_test_inject_fault_before_mutation) {
        br_app_test_inject_fault_before_mutation = 0u;
        br_engine_pipeline_test_uncontained_fault_latch();
    }
#endif
    *irq_state = br_foreground_irq_save();
    if (br_engine_pipeline_uncontained_fault_get() ||
        br_diagnostic_restore_in_progress) {
        br_foreground_irq_restore(*irq_state);
        return 0u;
    }
    return 1u;
}

static void br_foreground_mutation_end(uint32_t irq_state)
{
    RING_PUBLISH();
    br_foreground_irq_restore(irq_state);
}

#define BR_FOREGROUND_MUTATE(statement) do { \
    uint32_t br_mutation_irq_state; \
    if (!br_foreground_mutation_begin(&br_mutation_irq_state)) return; \
    statement; \
    br_foreground_mutation_end(br_mutation_irq_state); \
    if (br_engine_pipeline_uncontained_fault_get()) return; \
} while (0)

enum { BR_PAGE_HOME, BR_PAGE_ENV, BR_PAGE_FX, BR_PAGE_MIX, BR_PAGE_SEQ, BR_PAGE_PATTERN,
       BR_PAGE_SCALE, BR_PAGE_LFO, BR_PAGE_ROUTE, BR_PAGE_PUNCH,
       BR_PAGE_COUNT };
#include "instrument_punch.h"
#include "instrument_bank.h"
static uint32_t br_recording, br_hold_on;
/* The click track (metronome_click.h). br_click_on: the switch (GLO held + PLAY), not saved, off at
 * power-on. br_count_in: set by PLAY when the click is on, cleared by the audio block driver when the
 * bar of clicks is over and it starts the sequence, or by PLAY again to cancel. */
#include "metronome_click.h"
static volatile uint32_t br_click_on, br_count_in;
static br_click_t br_click;
/* Punch-in FX: the key state, saved settings, the effect now running, and the
 * page to return to when the shift key is released. */
static br_punch_keys_t br_punch_ks;
static br_punch_cfg_t br_punch_cfg = BR_PUNCH_CFG_DEFAULTS;
static br_punch_dsp_t br_punch_dsp;
static uint8_t br_punch_echo_asked;     /* ECHO is held, or ended with its line still to give back */
static uint32_t br_punch_return_page, br_punch_return_screen;
#define BR_PLAY_KEYS 27u
static struct {
    uint32_t page, part, cursor, lane, pattern, redraw, last_draw, message_until, message_start;
    uint32_t screen[BR_PAGE_COUNT];
    uint32_t step_bank, gate_bank;
    uint32_t seq_pressed, seq_turned, seq_was_active;
    uint32_t step_press_key, step_press_at, step_press_part, step_press_step;
    uint32_t step_press_lane, step_press_kit, step_press_active, step_edit_active;
    uint8_t step_pitch_keys; /* pitch keys pressed in the current step hold */
    /* EDIT (FM-1) / CHORD (SMK-37) during a step hold turns the four knobs into the step's chord (CHORD, EXTEND, VOICING, SPREAD),
     * built from step_chord_root (the step note when the page opened) with smk37_chord.h. */
    uint8_t step_chord_page, step_chord_root, step_chord_type, step_chord_ext, step_chord_spread;
    int8_t step_chord_voicing;
    uint8_t chord_entry, chord_entry_part, chord_entry_step;   /* FM-1 Chord Entry latched on a step */
    uint32_t chord_entry_ignore;                              /* keys down when it began: not notes */
    uint8_t step_press_created;   /* SMK-37: the held pad's step was placed by this press (its release keeps it) */
    uint32_t retrig_key, retrig_step, retrig_lane, retrig_part;
    uint32_t note[BR_PARTS];
    struct { uint16_t length; uint8_t note, velocity, condition; } seq_default[BR_PARTS][BR_DRUM_LANES];
    uint32_t previous_keys, edit_time, edit_key;
    uint32_t filter_cue_at; uint8_t filter_cue;   /* the deferred MASTER FILTER cue (br_filter_cue_tick) */
    uint32_t held_note[BR_PLAY_KEYS], held_part[BR_PLAY_KEYS];
    uint32_t glo_pending, glo_used, glo_snap, glo_start;   /* glo_snap: this GLO press began on the global filter page */
    /* Keys routed to the arpeggiator, and notes sustained by HOLD. */
    uint8_t held_arp[BR_PLAY_KEYS];
    uint8_t fx_snap_pending, fx_snap_used, fx_snap_screen, fx_snap_part;
    uint8_t midi_oct_pending; /* OCT- awaits release, note or navigation to allow OCT- + GLO */
    uint8_t seq_oct_up_pending; /* SEQ: defer OCT+ so OCT+ + REC can shift notes */
    uint8_t seq_shift_rec_active; /* allow repeated octave presses while REC remains held */
    uint32_t sustain_note[BR_PLAY_KEYS], sustain_part[BR_PLAY_KEYS];
    uint16_t sustain_gen[BR_PLAY_KEYS];
    /* HOME and ARP act on release; held 0.8 s they toggle HOLD and ARP. */
    uint32_t mode_pending, mode_fired, mode_start[2];
    int8_t octave;
    char message[40];
} br_ui;
#if defined(FM1_DEVICE)
/* Called only by the elected fatal owner after both core snapshots are ready.
 * Keep these as one-time reads of the live context, not inferred saved GPRs. */
void fm1_fault_diag_context_snapshot(uint32_t out[2])
{
    uint32_t audio = (uint32_t)in_audio;
    uint32_t part = br_ui.part;
    out[0] = audio;
    out[1] = part;
}
#endif
static void br_text_copy(char *out, const char *text, uint32_t cap)
{
    uint32_t i = 0;
    if (!cap) return;
    while (text[i] && i + 1u < cap) { out[i] = text[i]; i++; }
    out[i] = 0;
}
static void br_text_append(char *out, const char *text, uint32_t cap)
{
    uint32_t n = 0;
    while (n < cap && out[n]) n++;
    if (n < cap) br_text_copy(out + n, text, cap - n);
}
static void br_number(char *out, int32_t value)
{
    char rev[12]; uint32_t n = 0, i = 0, v = value < 0 ? (uint32_t)(-value) : (uint32_t)value;
    do { rev[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    if (value < 0) out[i++] = '-';
    while (n) out[i++] = rev[--n];
    out[i] = 0;
}
static void br_message(const char *text)
{
    uint32_t i;
    for (i = 0; text[i] && i + 1u < sizeof br_ui.message; i++) br_ui.message[i] = text[i];
    br_ui.message[i] = 0;
    br_ui.message_start = fm1_ms;
    br_ui.message_until = fm1_ms + 640u + 60000u / (br_bpm ? br_bpm : 120u);
    br_ui.redraw = 1;
}
/* Each track's signal for the block being rendered (after its level, before the effects): the mixer
 * meters read it. */
static int32_t bus[BR_PARTS][BR_BLOCK];
#ifndef BR_SPLIT_AUDIO
#include "instrument_presets.c"
#include "instrument_audio.c"
#include "instrument_fx.c"
#endif
static void br_midi_before_session_restore(void);
#include "instrument_session.c"
#if defined(FM1_DEVICE) && defined(FM1_PATTERN_TARGET) && FM1_PATTERN_TARGET && \
    defined(BR_MIDI_CLOCK) && BR_MIDI_CLOCK && \
    defined(FM1_PATTERN_TICK_CLAIM) && FM1_PATTERN_TICK_CLAIM && \
    defined(FM1_PATTERN_AUDIO_IRQ) && FM1_PATTERN_AUDIO_IRQ && defined(BR_SPLIT_AUDIO)
#define BR_UI_CLOCK_SUPPORT 1
static uint32_t br_ps_tick_claimed;
static void br_ui_clock_service(void);
#define BR_UI_CLOCK_SERVICE() br_ui_clock_service()
#else
#define BR_UI_CLOCK_SERVICE() ((void)0)
#endif
#include "instrument_ui.c"
void fm1_screen_restore(void)
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    sg_repaint();
}
#include "sequence_shift.h"
/* A played note's dispatch, stamped with when it was played: its sound is scheduled from that time,
 * not from when this loop got to it (instrument_ui.c br_note_played). */
#ifdef BR_NOTE_NOW
static __attribute__((noinline)) void br_key_played(uint32_t k, uint32_t down, int held)
{
    br_note_played(BR_NOTE_KEY_TICK(k), BR_NOTE_NOW());
    if (down) br_key_down(k, held);
    else br_key_up(k);
    br_note_played_end();
}
static __attribute__((noinline)) void br_midi_played(uint8_t status, uint8_t d1, uint8_t d2)
{
    br_note_played(BR_NOTE_MIDI_TICK(), BR_NOTE_NOW());
    br_midi(status, d1, d2);
    br_note_played_end();
}
#else
#define br_key_played(k, down, held) ((down) ? br_key_down((k), (held)) : br_key_up(k))
#define br_midi_played br_midi
#endif
/* Synthetic control edges for diagnostic 0x9D. FM1_DIAG_PANEL_EDGES selects whether to
 * include them. */
#ifndef FM1_DIAG_PANEL_EDGES
#if !defined(FM1_DEVELOPMENT_DIAGNOSTICS) || FM1_DEVELOPMENT_DIAGNOSTICS
#define FM1_DIAG_PANEL_EDGES 1
#else
#define FM1_DIAG_PANEL_EDGES 0
#endif
#endif
#if defined(FM1_DEVICE) && FM1_DIAG_PANEL_EDGES
static uint32_t br_project_diag_down,br_project_diag_up;
static int32_t br_project_diag_knob1,br_project_diag_knob2;
#endif
#if defined(FM1_PATTERN_PANEL_TEST) && FM1_PATTERN_PANEL_TEST
static uint32_t br_pattern_diag_key;
#endif
#if   defined(DINGHY_DEVICE_SAVE_TEST)
#include "../../tests/project_device_host.c"
#include "instrument_project_device.c"
#include "instrument_project_device_ui.c"
#elif defined(FM1_DEVICE)
#include "instrument_project_device.c"
#include "instrument_project_device_ui.c"
#endif
#include "instrument_reader.h"                  /* screen reader adapter: after the UI and SAVE menu */
#ifndef BR_CAP_JCP
#define BR_CAP_JCP 1                           /* JamesOS Control Protocol. */
#endif
#if BR_CAP_JCP
#include "instrument_jcp.h"                     /* JamesOS Control Protocol: after the UI and SAVE menu */
#endif

#if defined(FM1_DEVICE) && defined(FM1_PATTERN_TARGET) && FM1_PATTERN_TARGET
/* These checks apply to every project transaction, not only provisioning.
 * Pending control traffic is never consumed by the guard. */
static int br_ps_project_input_idle(void)
{
    /* Held/queued controls are handled after the synchronous transaction.
     * An already-requested boot/update takes priority before acquiring it. */
    return !recovery_active && !fm1_cpu1_early_reboot_pending &&
        !usb.uboot_req && !usb.ota_req && !br_playing && !br_recording &&
        !br_hold_on && !br_save_pending && !br_pattern_session_scratch_blocked();
}

#endif /* project runtime */

#ifndef BR_AUDIO_SOURCE_FX_FUSION_DEFAULT
#define BR_AUDIO_SOURCE_FX_FUSION_DEFAULT 1u
#endif

#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
static volatile uint32_t br_diagnostic_muted;
#if defined(FM1_DEVICE)
/* Set by the audio interrupt once CPU1 is lost (contained) and CPU0 renders alone. */
static volatile uint8_t br_cpu1_lost;
#endif
#include "instrument_diagnostic.c"
#else
#define br_half_timing_mark_failed(unconfirmed) ((void)(unconfirmed))
#define br_half_timing_mark_late_drop() ((void)0)
#endif

#if !BR_AUDIO_FUSION_ONLY_BUILD && defined(FM1_DEVICE)
static br_pipeline_frame_t br_audio_pipeline_frames[2]
    __attribute__((section(".pool"), aligned(4)));
#elif !BR_AUDIO_FUSION_ONLY_BUILD
static br_pipeline_frame_t br_audio_pipeline_frames[2];
#endif
#if !BR_AUDIO_FUSION_ONLY_BUILD
static uint32_t br_audio_pipeline_write_slot, br_audio_pipeline_valid;
static uint32_t br_audio_pipeline_generation;
#endif

/* The click track, once per finished block: the count-in, the beats of a playing sequence, and the
 * sound itself on top of the finished output. With the click off and none sounding this is a few
 * compares. */
#if defined(__GNUC__)
__attribute__((noinline))
#endif
static void br_click_block(int32_t *out, uint32_t frames)
{
    /* Local has no switch for the click. */
    (void)out; (void)frames;
}

#include "signe_ambience.h"
static void br_audio_commit_block(int32_t *out, uint32_t frames)
{
    /* CPU1 may have applied the volume already; the clip stays below USB's tap. */
#if defined(FM1_DEVICE)
    sg_ambience(out, frames, br_fx_output_prescaled ? (uint32_t)master_q12 : 4096u);
#else
    sg_ambience(out, frames, 4096u);
#endif
#if defined(FM1_DEVICE) && FM1_DEVELOPMENT_DIAGNOSTICS
    br_tail_stamp[BR_TAIL_COMMIT_START] = fm1_ticks();
#endif
#if FM1_RUNTIME_CHUNK_PROFILE
    fm1_runtime_trace_mark(FM1_RUNTIME_TRACE_MARK_COMMIT_BEGIN);
#endif
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
    br_half_timing_commit_block(out, frames);
#else
    platform_audio_block_done(out, frames);
#endif
    br_click_block(out, frames);
#if defined(FM1_DEVICE) && FM1_DEVELOPMENT_DIAGNOSTICS
    br_tail_stamp[BR_TAIL_COMMIT_END] = fm1_ticks();
#endif
#if FM1_RUNTIME_CHUNK_PROFILE
    fm1_runtime_trace_commit(fm1_ticks());
#endif
}

static uint32_t app_audio(int32_t *out, uint32_t n)
{
    uint32_t render_result = FM1_AUDIO_RENDER_OK;
    /* br_engine_init briefly lowers br_ready too. During a live change
     * CPU0 still owns the outgoing field and the last dry stereo pair. */
    unsigned travel = br_diagnostic_restore_in_progress == BR_QUIESCENT_TRAVEL;
    if (!br_ready && !travel) return FM1_AUDIO_RENDER_OK;
    if (br_engine_pipeline_uncontained_fault_get())
        return FM1_AUDIO_RENDER_UNCONTAINED;
    if (br_diagnostic_restore_in_progress) {
        if (travel && n) {
            /* The platform commits this precleared half. Follow the same
             * MASTER and USB tap convention without asking CPU1 for FX. */
            sg_join.left=SG_JOIN;
#if defined(FM1_DEVICE)
            br_fx_output_prescaled = !fm1_usb_audio_full_now();
            sg_ambience(out,n,br_fx_output_prescaled ? (uint32_t)master_q12 : 4096u);
#else
            sg_ambience(out,n,4096u);
#endif
        } else sg_join.l=sg_join.r=0;
        return FM1_AUDIO_RENDER_OK;
    }
#if defined(FM1_DEVICE)
    extern volatile uint32_t fm1_cpu1_worker_fault;
#if FM1_DEVELOPMENT_DIAGNOSTICS
    fm1_audio_cpu1_join_clear();
#endif
#endif
    uint32_t off;
#if !BR_AUDIO_FUSION_ONLY_BUILD
    uint32_t pipeline_mode = br_engine_pipeline_mode_get();
    uint32_t pipeline_generation = br_engine_pipeline_generation_get();
    if (pipeline_generation != br_audio_pipeline_generation) {
        br_audio_pipeline_generation = pipeline_generation;
        br_audio_pipeline_valid = 0u;
        br_audio_pipeline_write_slot = 0u;
    }
    if (!pipeline_mode || (n % BR_BLOCK) != 0u) br_audio_pipeline_valid = 0u;
#endif
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
#if FM1_DEVELOPMENT_DIAGNOSTICS
    uint32_t engine_ticks = 0, fx_ticks = 0, start;
#endif
    br_diagnostic_audio_guard();
#if defined(FM1_DEVICE)
    if (fm1_cpu1_worker_fault) {
        /* A contained fault (C1 confirmed and still held in reset) leaves CPU0
         * to render everything alone: no worker is submitted (available() is
         * false), master FX runs inline, polyphony is switched off. Until C1 is
         * seen held (a foreground abort may be half-way) this half is silent. */
        if (!fm1_cpu1_worker_contained()) {
            memset(out, 0, n * 2u * sizeof *out);
            return FM1_AUDIO_RENDER_OK;
        }
        if (!br_cpu1_lost) {
            br_cpu1_lost = 1u;
            /* polyphony stays: the load balancer gives fewer voices on one core */
            br_diagnostic_disarm();
            br_diagnostic_abort = 3u;
        }
    }
#if defined(BR_CPU1_AUDIO)
    /* Per half: a contained fault costs the half it happened in, not the session. */
    br_audio_source_worker_fault = 0u;
#endif
#endif
    if (br_diagnostic_muted) {
        if (br_engine_pipeline_uncontained_fault_get())
            return FM1_AUDIO_RENDER_UNCONTAINED;
        memset(out, 0, n * 2u * sizeof *out);
        return FM1_AUDIO_RENDER_OK;
    }
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
    /* The interval begins after ownership, restore, diagnostic guard, and
     * mute checks. Per-block platform scaling/UAC spans are subtracted below. */
    br_half_timing_begin();
#endif
#if defined(FM1_DEVICE) && FM1_DEVELOPMENT_DIAGNOSTICS
    br_diagnostic_synth_ticks = 0;
#endif
#endif
    for (off = 0; off < n; off += BR_BLOCK) {
        uint32_t size = n - off < BR_BLOCK ? n - off : BR_BLOCK;
#if !BR_AUDIO_FUSION_ONLY_BUILD
        uint32_t use_pipeline = pipeline_mode && size == BR_BLOCK && (n % BR_BLOCK) == 0u;
#endif
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
        uint32_t chunk_failed = 0u;
#endif
        int32_t (*render_bus)[BR_BLOCK] = bus;
#if BR_AUDIO_FUSION_ONLY_BUILD
        br_engine_pipeline_begin(0, 0, 0u);
#else
        br_pipeline_frame_t *current_frame = 0;
        br_pipeline_frame_t *previous_frame = 0;
        if (use_pipeline) {
            current_frame = &br_audio_pipeline_frames[br_audio_pipeline_write_slot];
            if (br_audio_pipeline_valid)
                previous_frame = &br_audio_pipeline_frames[br_audio_pipeline_write_slot ^ 1u];
            render_bus = current_frame->bus;
            memset(out + 2u * off, 0, size * 2u * sizeof *out);
            br_engine_pipeline_begin(previous_frame, out + 2u * off, size);
        } else {
            br_engine_pipeline_begin(0, 0, 0u);
        }
#endif
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
#if FM1_DEVELOPMENT_DIAGNOSTICS
        start = fm1_ticks();
#endif
        br_half_timing_attempt_chunk();
#endif
        br_engine_render(render_bus, size);
#if defined(BR_SPLIT_AUDIO)
        if (br_engine_late_drop_get()) {
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
#if FM1_DEVELOPMENT_DIAGNOSTICS
            engine_ticks += fm1_ticks() - start;
#endif
            br_half_timing_mark_late_drop();
#endif
#if defined(FM1_DEVICE) && FM1_DEVELOPMENT_DIAGNOSTICS
            fm1_audio_cpu1_join_clear();
#endif
            render_result = FM1_AUDIO_RENDER_DROP_LATE;
            goto br_audio_timing_finish;
        }
#endif
#if defined(BR_SOURCE_QUEUE_TEST)
        /* A failed worker batch ends this host-simulated DMA half at the same
         * first failed chunk as the target wrapper; do not launch later chunks. */
        if (br_audio_source_worker_fault) {
            uint32_t uncontained = br_engine_pipeline_uncontained_fault_get();
#if !BR_AUDIO_FUSION_ONLY_BUILD
            if (!uncontained && use_pipeline && pipeline_mode == 3u) {
                uint32_t finish_status = br_engine_pipeline_finish();
                if (finish_status == 2u) uncontained = 1u;
            }
#endif
            br_half_timing_mark_failed(uncontained);
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
            if (uncontained) br_diagnostic_muted = 1u;   /* contained: this half only */
            br_diagnostic_disarm();
            br_diagnostic_abort = 3u;
#endif
            render_result = uncontained ? FM1_AUDIO_RENDER_UNCONTAINED :
                                          FM1_AUDIO_RENDER_CONTAINED_FAULT;
            goto br_audio_timing_finish;
        }
#endif
#if (defined(FM1_DEVICE) && defined(BR_CPU1_AUDIO)) || defined(BR_SOURCE_QUEUE_TEST)
        if (br_audio_source_worker_fault) {
            uint32_t uncontained = br_engine_pipeline_uncontained_fault_get();
            br_half_timing_mark_failed(uncontained);
            if (uncontained) {
                br_diagnostic_muted = 1u;
                br_diagnostic_disarm();
                br_diagnostic_abort = 3u;
                goto br_audio_timing_finish; /* never touch a possibly owned buffer */
            }
            uint32_t finish_status = 1u;
#if !BR_AUDIO_FUSION_ONLY_BUILD
            if (use_pipeline && (pipeline_mode == 2u || pipeline_mode == 3u))
                finish_status = br_engine_pipeline_finish(); /* join or verified hold-reset before reuse */
#endif
            if (finish_status == 2u) {
                br_half_timing_mark_failed(1u);
#if !BR_AUDIO_FUSION_ONLY_BUILD
                /* In hybrid mode C1 may still own current_frame->bus. Do not
                 * write even its metadata until reset is confirmed. */
                if (current_frame && pipeline_mode != 3u) current_frame->valid = 0u;
#endif
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
                br_diagnostic_muted = 1u;
                br_diagnostic_disarm();
                br_diagnostic_abort = 3u;
#endif
                goto br_audio_timing_finish; /* do not touch an owned buffer */
            }
#if defined(FM1_DEVICE) && FM1_DEVELOPMENT_DIAGNOSTICS
            fm1_audio_cpu1_join_clear();
#endif
            /* Contained: drop this half only (no mute); C1 stays held and the
             * next half renders on CPU0 (see the start of this function). */
            br_diagnostic_disarm();
            br_diagnostic_abort = 3u;
            render_result = FM1_AUDIO_RENDER_CONTAINED_FAULT;
            goto br_audio_timing_finish;
        }
#endif
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
#if FM1_DEVELOPMENT_DIAGNOSTICS
        engine_ticks += fm1_ticks() - start;
        start = fm1_ticks();
#endif
#endif
#if defined(FM1_DEVICE)
#if FM1_DEVELOPMENT_DIAGNOSTICS
        br_tail_stamp[BR_TAIL_FX_START] = start;
#endif
        br_fx_output_gain_q12 = master_q12;
        br_fx_output_scale_request = !fm1_usb_audio_full_now();   /* FULL: CPU0 taps USB before the gain */
        br_fx_output_prescaled = 0u;
#endif
#if !BR_AUDIO_FUSION_ONLY_BUILD
        if (use_pipeline) {
            uint32_t finish_status = br_engine_pipeline_finish();
            if (finish_status == 2u) {
                br_half_timing_mark_failed(1u);
                /* Mode 3's fixed task can still own the current source bus. */
                if (pipeline_mode != 3u) current_frame->valid = 0u;
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
                br_diagnostic_muted = 1u;
                br_diagnostic_disarm();
                br_diagnostic_abort = 3u;
#endif
                goto br_audio_timing_finish; /* no reuse while CPU1 ownership is unknown */
            }
            if (!br_engine_pipeline_capture(current_frame, render_bus, size)) {
                br_audio_pipeline_valid = 0u;
                memset(out + 2u * off, 0, size * 2u * sizeof *out);
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
                chunk_failed = 1u;
#endif
                br_half_timing_mark_failed(0u);
            } else {
                br_audio_pipeline_valid = 1u;
                br_audio_pipeline_write_slot ^= 1u;
            }
        } else {
            BR_IDLE_OUT_ZERO_CLEAR();
            br_fx_process(bus, out + 2u * off, size);
        }
#else
        BR_IDLE_OUT_ZERO_CLEAR();
        br_fx_process(bus, out + 2u * off, size);
#endif
#if (defined(FM1_DEVICE) && defined(BR_CPU1_AUDIO)) || defined(BR_SOURCE_QUEUE_TEST)
        if (br_audio_source_worker_fault) {
            uint32_t uncontained = br_engine_pipeline_uncontained_fault_get();
            br_half_timing_mark_failed(uncontained);
            if (uncontained) {
                br_diagnostic_muted = 1u;
                br_diagnostic_disarm();
                br_diagnostic_abort = 3u;
                goto br_audio_timing_finish; /* the worker may still own this buffer */
            }
#if defined(FM1_DEVICE) && FM1_DEVELOPMENT_DIAGNOSTICS
            fm1_audio_cpu1_join_clear();
#endif
            /* Contained: drop this half only (no mute); C1 stays held and the
             * next half renders on CPU0 (see the start of this function). */
            br_diagnostic_disarm();
            br_diagnostic_abort = 3u;
            render_result = FM1_AUDIO_RENDER_CONTAINED_FAULT;
            goto br_audio_timing_finish;
        }
#endif
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
#if FM1_DEVELOPMENT_DIAGNOSTICS
        fx_ticks += fm1_ticks() - start;
#endif
#endif
#if defined(FM1_DEVICE) && FM1_DEVELOPMENT_DIAGNOSTICS
        br_tail_stamp[BR_TAIL_FX_END] = fm1_ticks();
#endif
        /* Punch-in filter and trem work on the finished mix; with no effect held
         * this only notes the state change and costs a few instructions. */
        {
            uint32_t effect = br_punch_effect;
            /* The engine's quarter note: the tempo, or the MIDI clock's when it leads. */
            uint32_t quarter = effect ? br_engine_quarter_frames() : 0u;
            if (effect == BR_PUNCH_ECHO) {
                /* Borrow a delay line no chord voice holds; when they hold every one, the engine has one
                 * given up and the echo starts when it comes (br_engine_punch_echo_line). */
                br_punch_echo_asked = 1u;
                if (!br_punch_dsp.line) br_punch_dsp.line = br_engine_punch_echo_line(&br_punch_dsp.line_len);
            }
            if (effect) BR_IDLE_OUT_ZERO_CLEAR();   /* the punch effect writes into the buffer */
            {   /* the running effect's mode is the live one, not the settings page's */
                br_punch_cfg_t live = br_punch_live_cfg(&br_punch_cfg, effect, br_punch_mode);
                /* Trem follows the sequencer's beat while it plays. */
                br_punch_dsp.beat_at = effect == BR_PUNCH_TREM && br_playing ?
                    br_punch_beat_at(br_engine_metro_frames(), quarter, size,
                                     br_engine_pipeline_mode_get() ? 1u : 0u) : 0u;
                br_punch_process(&br_punch_dsp, &live, effect,
                                 out + 2u * off, size, quarter);
            }
            if (effect != BR_PUNCH_ECHO && br_punch_echo_asked) {   /* the echo ended, its line zeroed above */
                br_punch_echo_asked = 0u; br_punch_dsp.line = 0;
                br_engine_punch_echo_end();
            }
        }
#if (defined(FM1_DEVICE) && defined(BR_CPU1_AUDIO)) || defined(BR_SOURCE_QUEUE_TEST)
        if (!br_audio_source_worker_fault)
#endif
            br_engine_post_join_finish();   /* no-op if CPU1 already ran it */
        br_audio_commit_block(out + 2u * off, size);
        BR_IDLE_STAMP(20);
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
        if (!chunk_failed) br_half_timing_complete_chunk();
#endif
    }
#if defined(BR_SPLIT_AUDIO) || !BR_AUDIO_FUSION_ONLY_BUILD || defined(BR_SOURCE_QUEUE_TEST) || \
    (defined(FM1_DEVICE) && defined(BR_CPU1_AUDIO))
br_audio_timing_finish:
#endif
    ;
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
#if defined(FM1_DEVICE) && FM1_DEVELOPMENT_DIAGNOSTICS
    br_diagnostic_detail[0] = br_diagnostic_synth_ticks;
    br_diagnostic_detail[2] = engine_ticks - br_diagnostic_synth_ticks;
    if (br_diagnostic_detail[0] > br_diagnostic_detail[1])
        br_diagnostic_detail[1] = br_diagnostic_detail[0];
    if (br_diagnostic_detail[2] > br_diagnostic_detail[3])
        br_diagnostic_detail[3] = br_diagnostic_detail[2];
#endif
#if FM1_DEVELOPMENT_DIAGNOSTICS
    br_diagnostic_profile[0] = engine_ticks;
    br_diagnostic_profile[1] = fx_ticks;
    if (engine_ticks > br_diagnostic_profile[2]) br_diagnostic_profile[2] = engine_ticks;
    if (fx_ticks > br_diagnostic_profile[3]) br_diagnostic_profile[3] = fx_ticks;
#endif
    br_half_timing_finish();
#endif
    return render_result;
}

static void br_part_defaults(uint32_t p)
{
    static const uint8_t startup[BR_PARTS] = {
        BR_FIRST_PLAITS, BR_FIRST_PLAITS, BR_FIRST_PLAITS, BR_KIT_PLAITS
    };
    br_sound_t sound;
    br_mod_config_t mod;
    br_fx_config_t fx;
    br_preset_sound(startup[p], &sound);
    br_module_defaults(&mod, &fx);
    br_part[p].sound = sound;
    br_part[p].mod = mod;
    br_part[p].fx = fx;
}

static void br_app_init(void)
{
    uint32_t p, i;
    /* Startup can follow a failed CPU1 park/reset attempt. Do not initialize
     * session, FX, or engine state unless ownership is known and the audio
     * ISR is excluded from the initialization window. */
    if (!br_quiescent_transaction_begin()) return;
    br_ui_recording_state_reset();
    memset(&br_ui, 0, sizeof br_ui);
    br_encoder_reset();
    br_ui.edit_key = 0xFFFFFFFFu;
    br_ui.step_press_key = 0xFFFFFFFFu;
    br_bpm = 120; br_playing = br_recording = br_hold_on = br_arp_on = 0; br_click_on = br_count_in = 0u; br_click_reset(&br_click); br_solo_mask = 0u; br_kit_mute_mask = br_kit_solo_mask = 0u;
    br_mpe_rest(); br_mpe_part = 0u;                 /* MPE off, every channel's expression at rest */
    memset(&br_punch_ks, 0, sizeof br_punch_ks); br_punch_effect = 0u; br_punch_mode = 0u;
    memset(&br_sel, 0, sizeof br_sel);
    { static const br_punch_cfg_t d = BR_PUNCH_CFG_DEFAULTS; br_punch_cfg = d; }
    memset(br_arp_keys, 0, sizeof br_arp_keys);
    br_master.revision = 0;
    br_master.fx = (br_master_fx_t){64, 0, BR_HEAT_BIT, 0, 0, 0, 0};
    br_master.comp = (br_compressor_config_t)BR_COMP_DEFAULTS;
    br_master.reverb_engine = BR_REVERB_ROOM; br_master.reverb_size = 0u; br_master.reverb_decay = 64u;
    { static const uint8_t x[5] = BR_REVERB_EXTRA_DEFAULTS; memcpy((void *)br_master.reverb_extra, x, sizeof x); }
    br_master.reverb_manual = 0u; br_leveler_on = 0u;
    { static const br_part_pending_t d = BR_PART_PENDING_DEFAULTS; for (p = 0; p < BR_PARTS; p++) br_part_pending[p] = d; }
    br_swing = 0u;
    br_save_pending = 0;
    for (p = 0; p < BR_PARTS; p++) {
        br_ui.note[p] = 60u;
        br_part_defaults(p);
        sg_factory_sound(p);
        br_part[p].revision = 0;
        br_part[p].length = BR_BANK_STEPS; br_part[p].division = 1;
        br_arp_part_defaults(&br_part[p]);
        for (i = 0; i < BR_STEPS; i++) br_part[p].step[i] = 0;
        for (i = 0; i < BR_DRUM_LANES; i++) {
            br_ui.seq_default[p][i].note = BR_STEP_PITCH_DEFAULT;
            br_ui.seq_default[p][i].length = p == BR_DRUM_PART ? 0u : BR_STEP_LENGTH_DEFAULT;
            br_ui.seq_default[p][i].velocity = 100u;
            br_ui.seq_default[p][i].condition = BR_STEP_COND_ALWAYS;
            br_part[p].lane_level[i] = 113;     /* (113/127)^2 = -2.0 dB, the old linear 100 */
        }
        br_step_pos[p] = 0;
    }
#if (defined(FM1_DEVICE) || defined(DINGHY_DEVICE_SAVE_TEST)) && !defined(DINGHY_EMULATOR_SAVE)
    memset(&es,0,sizeof es);es.current=-1;
    memset(es_directory,0,sizeof es_directory);
    br_step_metadata_clear();
    memset(br_band_crc, 0, sizeof br_band_crc);
#endif
#if (defined(FM1_DEVICE) || defined(DINGHY_DEVICE_SAVE_TEST)) && !defined(DINGHY_EMULATOR_SAVE)
#if (!defined(FM1_PATTERN_PROJECT_TARGET) || !FM1_PATTERN_PROJECT_TARGET)
    if(br_project_recover(&es.current)==PS_OK && es.current>=0)es_scan_slot(es.current);
#endif
#endif
    if (br_engine_pipeline_uncontained_fault_get()) {
        br_quiescent_transaction_end();
        return;
    }
    br_fx_init();
    br_engine_init();
#if defined(FM1_DEVICE) && defined(FM1_PATTERN_TARGET) && FM1_PATTERN_TARGET
#endif
#ifdef BR_SPLIT_AUDIO
    br_engine_source_fx_fusion_set(BR_AUDIO_SOURCE_FX_FUSION_DEFAULT);
#endif
    /* Effective controls are rebuilt by br_engine_init(); warm only while
     * startup still owns the quiescent transaction and audio is stopped. */
    if (!br_playing && br_engine_quiet() && br_fx_quiet())
        br_fx_warm_controls_quiescent();
#if defined(FM1_DEVICE) || defined(BR_DIAGNOSTIC_TEST)
    br_half_timing_reset();
#endif
    lcd_fill(0, 0, 240, 240, C_BLACK);
    sg_memory_boot();
    sg_repaint();
#if defined(FM1_DEVICE) || defined(SIGNE_FAST_HOST)
    sg_cover=1;
#endif
    br_quiescent_transaction_end();
}

#if defined(FM1_PATTERN_TICK_CLAIM) && FM1_PATTERN_TICK_CLAIM
/* The runtime bridge supplies these; a failed claim does not consume input.
 * Hardware bitsets can still coalesce repeated edges while processing waits. */
extern int br_pattern_irq_foreground_claim(void);
extern void br_pattern_irq_foreground_release(void);
extern uint32_t br_pattern_irq_late_count(void);
extern int br_ps_runtime_service(void);
extern int br_ps_runtime_reset_stopped(void);
extern int br_ps_runtime_idle_fault(void);
extern uint32_t br_pattern_irq_edits_blocked(void);
static uint32_t br_ps_tick_start, br_ps_tick_late_start;
static uint32_t br_ps_tick_claimed;
static uint32_t br_ps_tick_max_ms, br_ps_tick_late_blocks, br_ps_reset_pending, br_ps_last_playing;
static void br_ps_tick_release(void)
{
    if (br_ps_tick_claimed) {
        uint32_t elapsed=fm1_ms-br_ps_tick_start;
        uint32_t late=br_pattern_irq_late_count()-br_ps_tick_late_start;
        if (elapsed>br_ps_tick_max_ms) br_ps_tick_max_ms=elapsed;
        br_ps_tick_late_blocks+=late;
        br_pattern_irq_foreground_release(); br_ps_tick_claimed=0u;
    }
}
/* Called with the tick claim held, after panel and MIDI transport input. */
static void br_ps_tick_transport(void)
{
    if (!br_playing && br_ps_last_playing && br_ps_state.queued<FM1_PATTERN_COUNT) br_ps_reset_pending=1u;
    br_ps_last_playing=br_playing;
}
static int br_ps_tick_service(void)
{
    if (br_engine_pipeline_uncontained_fault_get() || br_diagnostic_restore_in_progress) return 0;
    if (br_ps_runtime_service() < 0 || br_ps_runtime_idle_fault()) br_ps_reset_pending=1u;


    if (br_ps_reset_pending) {
        int reset=0;
        if (!br_playing && br_quiescent_transaction_begin()) {
            uint32_t irq_state=br_foreground_irq_save();
            reset=br_ps_runtime_reset_stopped();
            br_foreground_irq_restore(irq_state);
            br_quiescent_transaction_end();
        }
        if (reset) { br_ps_reset_pending=0u; br_message("PATTERN STOPPED"); }
        else br_message("PATTERN SWITCH ERROR");
        return 1;
    }
    return 0;
}
#else
#define br_ps_tick_release() ((void)0)
#define br_ps_tick_service() ((void)0)
#define br_ps_tick_transport() ((void)0)
#endif

#if defined(FM1_DEVICE)          /* both products: the SMK-37 sets it after an update session (platform.c) */
#define BR_MIDI_IN_OVERFLOW() midi_in_overflow
#define BR_MIDI_IN_OVERFLOW_CLEAR() (midi_in_overflow = 0u)
#else
#define BR_MIDI_IN_OVERFLOW() 0u
#define BR_MIDI_IN_OVERFLOW_CLEAR() ((void)0)
#endif
/* Every waiting MIDI message, each under the foreground guard. The guard is taken before the message is:
 * taken first, a message was lost when the guard refused (audio halted, a restore under way). */
#define BR_FOREGROUND_MIDI(handler) for (;;) { \
    uint32_t br_midi_irq_state; \
    if (!br_foreground_mutation_begin(&br_midi_irq_state)) return; \
    if (!midi_get(&status, &d1, &d2)) { br_foreground_irq_restore(br_midi_irq_state); break; } \
    handler(status, d1, d2); \
    br_foreground_mutation_end(br_midi_irq_state); \
    if (br_engine_pipeline_uncontained_fault_get()) return; \
}
#include "signe_lettering.h"
#include "signe.h"
static void br_app_tick_inner(void)
{
    if (br_engine_pipeline_uncontained_fault_get() ||
        br_diagnostic_restore_in_progress) return;
#if defined(FM1_DEVICE)
    if (BR_MIDI_IN_OVERFLOW() || midi_in_stalled) {   /* the jack's input overflowed, an update session dropped
                                                       * input, or platform_poll dropped what waited (midi_in_stall.h) */
        uint32_t irq_state;
        if (!br_foreground_mutation_begin(&irq_state)) return;
        mi_r = mi_w; BR_MIDI_IN_OVERFLOW_CLEAR(); midi_in_stalled = 0u;
        /* Only the sync stream can have been interrupted. */
#if defined(BR_MIDI_CLOCK) && BR_MIDI_CLOCK
        br_engine_clock_source_changed(fm1_ticks());
#endif
        br_foreground_mutation_end(irq_state);
    }
#endif
#if BR_CAP_DIN_MIDI
#if !defined(FM1_DEVICE)
    br_midi_sensing_check(&br_midi_sensing, fm1_ms);   /* (the device checks in its jack poll) */
#endif
    if (br_midi_sensing.lost) {                      /* the jack's sender is gone: let go of its notes */
        uint32_t irq_state;
        if (br_foreground_mutation_begin(&irq_state)) {
            (void)br_midi_sensing_take(&br_midi_sensing);
            br_foreground_mutation_end(irq_state);
        }
    }
#endif
#if BR_CHORD_VOICE && defined(FM1_DEVICE)
    {   /* Chord voices: how many may start now, from a decaying peak of the half times (instrument.h). */
        static uint32_t peak;
        uint32_t last = fm1_audio_metrics.last_ticks, load = fm1_audio_metrics.load_q6 >> FM1_AUDIO_LOAD_SHIFT, room;
        if (last > peak) peak = last; else peak -= (peak - last) >> 7;
        if (peak > load) load = peak;
        room = load < BR_CHORD_VOICE_LOAD_MAX ? (BR_CHORD_VOICE_LOAD_MAX - load) / BR_CHORD_VOICE_COST : 0u;
        if (room > 7u) room = 7u;
        /* With the count of overrun blocks since boot (a block that ran over lets a chord voice go; not the
         * count 0x61 clears, whose fall would let one go too) and the time of this reading, never 0
         * (instrument.h). */
        br_chord_voice_room = BR_CHORD_ROOM(room, fm1_audio_metrics.overruns_boot, fm1_ms | 0x8000u);
    }
#endif
    uint32_t released, keys;
    uint32_t buttons = fm1_input_edges(&released);
#if defined(FM1_DEVICE) && FM1_DIAG_PANEL_EDGES
    buttons|=br_project_diag_down;released|=br_project_diag_up;
    br_project_diag_down=br_project_diag_up=0;
#endif
    uint32_t edges = fm1_input_note_snapshot(&keys);
#if defined(FM1_PATTERN_PANEL_TEST) && FM1_PATTERN_PANEL_TEST
    /* Test input joins the ordinary key scan; physical input cancels it. */
    if (br_pattern_diag_key && (keys || fm1_in.buttons || br_ui.page != BR_PAGE_PS || es.mode
#if defined(FM1_DEVICE)
        || !usb.up || usb.detached || usb.suspended
#endif
        )) {
        br_ui.ps_held_used = 1u;
        br_pattern_diag_key = 0u;
    }
    keys |= br_pattern_diag_key;
#endif
    uint32_t down = (keys & ~br_ui.previous_keys) | edges;
    /* One input path and one renderer, including project operations and
     * externally started transport. No page dispatch behind Local. */
    uint8_t status,d1,d2;
    br_ui.previous_keys=keys;
    sg_input(buttons,keys,down);
    sg_ambience_follow();
    BR_FOREGROUND_MIDI(sg_midi_dispatch)
#if defined(FM1_DEVICE) || defined(SIGNE_FAST_HOST)
    if(!sg_audition)
#endif
        sg_memory_tick();
    sg_draw();
}

static void br_app_tick(void)
{
#if defined(FM1_DEVICE)
#ifdef BR_SIGNE
    /* LOCAL draws its own cues. The JamesOS message buffer and CPU
     * overlay are never drawn here. Leave the fault and USB counters
     * intact, and tell the player when sound has fallen back to CPU0. */
    static uint8_t told;
    if (br_cpu1_lost && !told) { told = 1u; sg_hint("AUDIO LIMITED",-1); }
#else
    {   /* CPU1 was lost: sound continues on CPU0 (no polyphony), SAVE works. Say so once. */
        static uint8_t told;
        if (br_cpu1_lost && !told) { told = 1u; br_message("SAFE AUDIO: SAVE+RESTART"); }
    }
    br_cpu_warning_poll();
#endif
#endif
#if defined(FM1_DEVICE)
    /* Audio halted for good (a fault that is not contained, a polyphony change that could not be undone):
     * nothing below runs again, so nothing was ever drawn and the unit only seemed dead. Say it once. */
    static uint32_t halted_since;
    static uint8_t halted_said;
#endif
    if (br_engine_pipeline_uncontained_fault_get() || br_diagnostic_restore_in_progress) {
#if defined(BR_PATTERN_SONG) && defined(BR_PATTERN_OWNER_HOST) && \
    defined(FM1_PATTERN_TICK_CLAIM) && FM1_PATTERN_TICK_CLAIM
        br_ps_selection_pending=0u;
#endif
#if defined(FM1_DEVICE)
        if (!halted_since) halted_since = fm1_ms | 1u;
        else if (!halted_said && (uint32_t)(fm1_ms - halted_since) >= 2000u) {
            halted_said = 1u;
            es_storage_feedback("AUDIO OFF: RESTART");
        }
#endif
#if defined(FM1_PATTERN_PANEL_TEST) && FM1_PATTERN_PANEL_TEST
        if (br_pattern_diag_key) { br_ui.ps_held_used=1u; br_pattern_diag_key=0u; }
#endif
        return;
    }
#if defined(FM1_DEVICE)
    halted_since = 0u; halted_said = 0u;
#endif
#if defined(FM1_PATTERN_TICK_CLAIM) && FM1_PATTERN_TICK_CLAIM
    /* Retire completed pattern swaps before processing more input. */
    br_ps_tick_service();
    uint32_t irq_state=br_foreground_irq_save();
    int claimed=br_pattern_irq_foreground_claim();
    br_foreground_irq_restore(irq_state);
    if (!claimed) {
        if (!br_ps_tick_service()) br_message("PATTERN SWITCH BUSY");
        return;
    }
    br_ps_tick_claimed=1u; br_ps_tick_start=fm1_ms;
    br_ps_tick_late_start=br_pattern_irq_late_count();
#endif
    br_app_tick_inner();
    /* Also releases on every early return from the input path. */
    br_ps_tick_release();
    br_ps_tick_service();
    br_reader_tick();
}

static void app_main(void)
{
    for (;;) {
        if (!br_ready) br_app_init();
        platform_poll();
        if (br_ready) br_app_tick();
#if BR_AUDIO_FOREGROUND_FIXED8_PLAN
        if (br_ready) br_audio_fixed8_foreground_service();
#endif
    }
}
