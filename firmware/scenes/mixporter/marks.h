/* SPDX-License-Identifier: GPL-3.0-only */
/* Signed offsets around the centre of a dial or a meter. */
#define MP_D(op,x,y,a,b,c) MP_D_##op((x)+128,(y)+128,a,b,c)
#define MP_D_BOX DX_BOX
#define MP_D_OVAL DX_OVAL
#define MP_D_RING DX_RING
#define MP_D_LINE(x,y,a,b,c) DX_LINE(x,y,(a)+128,(b)+128,c)
#define MP_DRAW(x,y,...) DX_PAINT((x)-128,(y)-128,__VA_ARGS__)
