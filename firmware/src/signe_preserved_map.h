/* SPDX-License-Identifier: GPL-3.0-only */
/* Only the 9386 return loader prepares this earlier layout. The
 * settings variant excludes the first 256 bytes from its checksum. */
#define SG_PREVIOUS_ID    0xaf142780u
#define SG_PREVIOUS_CRC_A 0xa6f63e68u
#define SG_PREVIOUS_CRC_B 0xf2d462f7u
#define SG_PRESERVE_BYTES 0x100u
#define SG_PRESERVE_ID    0x9eb97b63u
#define SG_PRESERVE_CRC_A 0x44d00a35u
#define SG_PRESERVE_CRC_B 0xf2cee30eu
