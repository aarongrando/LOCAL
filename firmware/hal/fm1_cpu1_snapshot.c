/* SPDX-License-Identifier: GPL-3.0-only
 * Read-only CPU1 snapshot. Application startup does not invoke it. */
#include "fm1_cpu1_snapshot.h"

/* The diagnostic entry point is available for disassembly. */
__attribute__((section(".text.cpu1_snapshot"), noinline, used))
void fm1_cpu1_snapshot_target(fm1_cpu1_snapshot_t *out)
{
    fm1_cpu1_snapshot_readonly(out);
}
