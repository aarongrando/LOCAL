/* SPDX-License-Identifier: GPL-3.0-only */
/* Enter at 360 MHz. The caller has verified the incoming clock
 * and committed its attempt record. JieLi's AC79 system_clock.html §7.35.2
 * specifies 1.38 V for 396 MHz. The selector map and upstream-first order
 * are documented in hugelton/felucca-bsp chip/fm1_sys.h; the existing V15
 * policy in this tree also finishes at VDC14=7 and SYSVDD=15.
 * Digital readback and a crystal delay do not measure either physical rail. */
#pragma once
#include "fm1_vendor360_policy.h"

enum { FM1_MBOOT_VDC14_INDEX = 4u, FM1_MBOOT_SYSVDD_INDEX = 7u };

static inline uint32_t fm1_mboot_prepare_rails(const fm1_vp_io_t *io,
                                                fm1_vp_report_t *out)
{
    const uint32_t domain = FM1_MBOOT_VDC14_INDEX, core = FM1_MBOOT_SYSVDD_INDEX;
    uint32_t i, mode, level, rc;
    if (!out) return FM1_VP_BAD_IO;
    out->status = FM1_VP_BAD_IO;
    out->write_count = out->last_step = out->timeouts = 0u;
    out->last_reg = out->last_confirmed = FM1_VP_UNKNOWN;
    for (i = 0; i < FM1_VP_COUNT; ++i)
        out->before.raw[i] = out->after.raw[i] = FM1_VP_UNKNOWN;

    if (!io || !io->read || !io->write || !io->core_held || !io->irq_disabled ||
        !io->timeouts || !io->handoff_loop || !io->timer_ready) return out->status;
    if (io->timeouts(io->ctx)) { rc = FM1_VP_PREVIOUS_TIMEOUT; goto done; }
    rc = fm1_vp_guard(io); if (rc) goto done;
    if (!io->timer_ready(io->ctx)) { rc = FM1_VP_WAIT_ERROR; goto done; }

    rc = fm1_vp_sample(io, &out->before); if (rc) goto done;
    mode = out->before.raw[0] & 0x0cu;
    if (mode != 0x04u && mode != 0x08u) { rc = FM1_VP_UNSAFE_MODE; goto done; }
    /* m-bootloader's documented 360 MHz entry uses levels 3 and 11. Also
     * accept already raised levels on warm entry. Lower levels are unknown. */
    if ((out->before.raw[domain] & 7u) < 3u || (out->before.raw[core] & 15u) < 11u) {
        rc = FM1_VP_INELIGIBLE;
        goto done;
    }
    for (i = 0; i < FM1_VP_COUNT; ++i) out->after.raw[i] = out->before.raw[i];
    for (level = out->before.raw[domain] & 7u; level < 7u; ++level) {
        rc = fm1_vp_step(io, out, &out->after, out->write_count + 1u, domain, 7u, level + 1u, 1u);
        if (rc) goto done;
    }
    for (level = out->before.raw[core] & 15u; level < 15u; ++level) {
        rc = fm1_vp_verify_read(io, out, &out->after, domain); if (rc) goto done;
        rc = fm1_vp_step(io, out, &out->after, out->write_count + 1u, core, 15u, level + 1u, 1u);
        if (rc) goto done;
    }
    rc = fm1_vp_verify_read(io, out, &out->after, domain); if (rc) goto done;
    rc = fm1_vp_verify_read(io, out, &out->after, core); if (rc) goto done;
    rc = fm1_vp_read(io, 0u, &mode); if (rc) goto done;
    if ((mode & 0x0cu) != (out->before.raw[0] & 0x0cu)) { rc = FM1_VP_STATE_CHANGED; goto done; }
    rc = fm1_vp_guard(io);
done:
    out->timeouts = io->timeouts(io->ctx);
    out->status = rc;
    return rc;
}
