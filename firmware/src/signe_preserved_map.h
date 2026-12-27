/* SPDX-License-Identifier: GPL-3.0-only */
/* The same eighteen encoded streams, models, art and lettering with the
 * first 256 bytes reserved for settings left by early FM-1 firmware.
 * The checksum excludes that page. tests/run_signe_loader.py independently
 * lays out and verifies every stream against the packaged source file. */
#include "signe_ambience_map.h"
#if SG_AMB_ID != 0xaf142780u
#error "Recheck both LOCAL layouts against this new media file"
#endif
#define SG_PRESERVE_BYTES 0x100u
#define SG_PRESERVE_ID    0x9eb97b63u
#define SG_PRESERVE_CRC_A 0x44d00a35u
#define SG_PRESERVE_CRC_B 0xf2cee30eu
